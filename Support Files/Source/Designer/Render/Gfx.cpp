#include "Render/Gfx.h"
#include "Core/Trace.h"
#include "Render/Card.h"
#include "Render/FxRender.h"
#include "Render/Old/Draw.h"
#include "Render/Old/Pictures.h"
#include "Render/Old/Words.h"
#include "Render/SvgIcon.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <tuple>
#include <unordered_map>

namespace fz {

namespace {
ID2D1Factory* g_d2d = nullptr;
IDWriteFactory* g_dw = nullptr;
IWICImagingFactory* g_wic = nullptr;
ID2D1StrokeStyle* g_dashed = nullptr;
ID2D1StrokeStyle* g_round = nullptr;
std::map<std::tuple<int, bool, int, bool>, IDWriteTextFormat*> g_formats;
const wchar_t* kFont = L"Segoe UI";

// Texts laid out before: the same words in the same box and face are laid out once, wherever and in whatever colour
// they are drawn (an outlined text is drawn nine times, and most stay the same from one picture to the next).
struct LaidOut { IDWriteTextLayout* lay = nullptr; DWRITE_TEXT_METRICS m{}; unsigned long long used = 0; };
std::unordered_map<std::wstring, LaidOut> g_laid;
unsigned long long g_laidTurn = 0;
constexpr size_t kLaidMost = 3000;

void ForgetLaid(size_t keep) {
    if (g_laid.size() <= keep) return;
    std::vector<unsigned long long> age;
    age.reserve(g_laid.size());
    for (const auto& e : g_laid) age.push_back(e.second.used);
    const size_t drop = age.size() - keep;
    std::nth_element(age.begin(), age.begin() + (ptrdiff_t)(drop - 1), age.end());
    const unsigned long long upTo = age[drop - 1];
    for (auto it = g_laid.begin(); it != g_laid.end();) {
        if (it->second.used > upTo) { ++it; continue; }
        it->second.lay->Release();
        it = g_laid.erase(it);
    }
}

// (the picture's own copy: valid until the next call)
const LaidOut* LayOut(const std::wstring& s, IDWriteTextFormat* f, float w, float h, bool vcenter) {
    static std::wstring key;
    key.clear();
    const auto add = [](const void* p, size_t bytes) { wchar_t c[4] = {}; std::memcpy(c, p, bytes); key.append(c, (bytes + 1) / 2); };
    add(&f, sizeof f); add(&w, sizeof w); add(&h, sizeof h);
    key += vcenter ? L'1' : L'0';
    key += s;
    if (const auto it = g_laid.find(key); it != g_laid.end()) { it->second.used = ++g_laidTurn; return &it->second; }
    LaidOut made;
    g_dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, w, h, &made.lay);
    if (!made.lay) return nullptr;
    made.lay->SetParagraphAlignment(vcenter ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    made.lay->GetMetrics(&made.m);
    made.used = ++g_laidTurn;
    if (g_laid.size() >= kLaidMost) ForgetLaid(kLaidMost * 2 / 3);
    return &(g_laid[key] = made);
}
} // namespace

namespace {
// Direct2D and DirectWrite came with Windows 7 (and an update of Vista): asked for by name, so the program starts without.
bool Begin() {
    FZ_TRACE();
    wchar_t old[4] = {};
    if (GetEnvironmentVariableW(L"FZ_OLD_DRAWING", old, 4) && old[0] == L'1') return false;
    const HMODULE d2 = LoadLibraryW(L"d2d1.dll"), dw = LoadLibraryW(L"dwrite.dll");
    using D2 = HRESULT(WINAPI*)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
    using Dw = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
    const D2 make = d2 ? (D2)(void*)GetProcAddress(d2, "D2D1CreateFactory") : nullptr;
    const Dw words = dw ? (Dw)(void*)GetProcAddress(dw, "DWriteCreateFactory") : nullptr;
    if (!make || !words) return false;
    const D2D1_FACTORY_OPTIONS opt{};
    // 1.1 (Windows 8, 7 with its update) can add and darken; 1.0 does all the rest
    if (FAILED(make(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opt, (void**)&g_d2d))
        && FAILED(make(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), &opt, (void**)&g_d2d))) g_d2d = nullptr;
    if (g_d2d && SUCCEEDED(words(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&g_dw)) && g_dw) return true;
    SafeRelease(g_d2d);
    SafeRelease(g_dw);
    return false;
}
} // namespace

D2D1_PRIMITIVE_BLEND gfx::SetBlend(ID2D1RenderTarget* rt, D2D1_PRIMITIVE_BLEND mode) {
    FZ_TRACE();
    if (old::Mine(rt)) return old::Blend(rt, mode);
    ID2D1DeviceContext* dc = nullptr;
    if (FAILED(rt->QueryInterface(__uuidof(ID2D1DeviceContext), (void**)&dc)) || !dc) return D2D1_PRIMITIVE_BLEND_SOURCE_OVER;
    const D2D1_PRIMITIVE_BLEND was = dc->GetPrimitiveBlend();
    dc->SetPrimitiveBlend(mode);
    dc->Release();
    return was;
}

bool gfx::Init() {
    FZ_TRACE();
    if (Begin()) CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic));
    else { g_d2d = old::NewDrawing(); g_dw = old::NewWords(); }
    float dashes[] = { 4.f, 3.f };
    g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                         D2D1_LINE_JOIN_MITER, 10.f, D2D1_DASH_STYLE_CUSTOM, 0.f),
                             dashes, 2, &g_dashed);
    g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                         D2D1_LINE_JOIN_ROUND),
                             nullptr, 0, &g_round);
    return true;
}

void gfx::Shutdown() {
    FZ_TRACE();
    ForgetLaid(0);
    fxr::FreeSheets();
    card::End();
    for (auto& kv : g_formats) kv.second->Release();
    g_formats.clear();
    svg::ClearCache();
    SafeRelease(g_dashed);
    SafeRelease(g_round);
    SafeRelease(g_wic);
    SafeRelease(g_dw);
    SafeRelease(g_d2d);
}

ID2D1Factory* gfx::Factory() { return g_d2d; }
IDWriteFactory* gfx::Write() { return g_dw; }
IWICImagingFactory* gfx::Wic() { return g_wic; }
IWICBitmap* gfx::NewSheet(int w, int h) {
    if (!g_wic) return old::NewSheet(w, h);
    IWICBitmap* b = nullptr;
    return w > 0 && h > 0 && SUCCEEDED(g_wic->CreateBitmap((UINT)w, (UINT)h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &b)) ? b : nullptr;
}
ID2D1StrokeStyle* Gfx::Dashed() { return g_dashed; }
ID2D1StrokeStyle* Gfx::RoundCaps() { return g_round; }

IDWriteTextFormat* TextFormat(float size, bool bold, Align a, bool wrap) {
    FZ_TRACE();
    auto key = std::make_tuple((int)(size * 10), bold, (int)a, wrap);
    auto it = g_formats.find(key);
    if (it != g_formats.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    g_dw->CreateTextFormat(kFont, nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                           DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
    if (!f) return nullptr;
    f->SetTextAlignment(a == Align::Left ? DWRITE_TEXT_ALIGNMENT_LEADING : a == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
    f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        IDWriteInlineObject* ellipsis = nullptr;
        g_dw->CreateEllipsisTrimmingSign(f, &ellipsis);
        f->SetTrimming(&trim, ellipsis);
        SafeRelease(ellipsis);
    }
    g_formats[key] = f;
    return f;
}

Gfx::Gfx(ID2D1RenderTarget* rt) : rt_(rt) { rt_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush_); }
Gfx::~Gfx() { SafeRelease(brush_); }

ID2D1SolidColorBrush* Gfx::Brush(Color c, float m) { brush_->SetColor(gfx::C(c, m)); return brush_; }

void Gfx::Clear(Color c) { rt_->Clear(gfx::C(c)); }
void Gfx::FillRect(const Rect& r, Color c) { rt_->FillRectangle(gfx::R(r), Brush(c)); }
void Gfx::DrawRect(const Rect& r, Color c, float w) {
    FZ_TRACE();
    Rect q{ r.l + w / 2, r.t + w / 2, r.r - w / 2, r.b - w / 2 };
    rt_->DrawRectangle(gfx::R(q), Brush(c), w);
}
void Gfx::FillRound(const Rect& r, float rad, Color c) { rt_->FillRoundedRectangle(D2D1::RoundedRect(gfx::R(r), rad, rad), Brush(c)); }
void Gfx::DrawRound(const Rect& r, float rad, Color c, float w) {
    FZ_TRACE();
    Rect q{ r.l + w / 2, r.t + w / 2, r.r - w / 2, r.b - w / 2 };
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(gfx::R(q), rad, rad), Brush(c), w);
}
void Gfx::Line(Vec2 a, Vec2 b, Color c, float w, ID2D1StrokeStyle* s) { rt_->DrawLine(gfx::P(a), gfx::P(b), Brush(c), w, s); }
void Gfx::FillCircle(Vec2 c, float r, Color col) { rt_->FillEllipse(D2D1::Ellipse(gfx::P(c), r, r), Brush(col)); }
void Gfx::DrawCircle(Vec2 c, float r, Color col, float w) { rt_->DrawEllipse(D2D1::Ellipse(gfx::P(c), r, r), Brush(col), w); }
void Gfx::FillGeometry(ID2D1Geometry* g, Color c) { rt_->FillGeometry(g, Brush(c)); }
void Gfx::DrawGeometry(ID2D1Geometry* g, Color c, float w, ID2D1StrokeStyle* s) { rt_->DrawGeometry(g, Brush(c), w, s); }

float Gfx::Text(const std::wstring& s, const Rect& r, float size, Color c, Align a, bool bold, bool vcenter, bool wrap) {
    FZ_TRACE();
    if (s.empty()) return 0;
    IDWriteTextFormat* f = TextFormat(size, bold, a, wrap);
    if (!f) return 0;
    const LaidOut* laid = LayOut(s, f, (float)std::max(1.0, r.W()), (float)std::max(1.0, r.H()), vcenter);
    if (!laid) return 0;
    const DWRITE_TEXT_METRICS m = laid->m;
    rt_->DrawTextLayout(D2D1::Point2F((float)r.l, (float)r.t), laid->lay, Brush(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    if (runs) Keep(s, r, { r.l + m.left, r.t + m.top, r.l + m.left + m.width, r.t + m.top + m.height }, size, a, bold, vcenter, wrap, false, goesOn, true);
    return m.widthIncludingTrailingWhitespace;
}

namespace {
IDWriteTextFormat* CodeFormat(bool right) {
    FZ_TRACE();
    static IDWriteTextFormat* f[2] = {};
    if (!f[right] && g_dw) {
        g_dw->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.f, L"en-us", &f[right]);
        if (f[right]) { f[right]->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); f[right]->SetTextAlignment(right ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); }
    }
    return f[right];
}
} // namespace

IDWriteTextLayout* TextRun::Layout() const {
    FZ_TRACE();
    IDWriteTextLayout* lay = nullptr;
    IDWriteTextFormat* f = code ? CodeFormat(false) : TextFormat(size, bold, align, wrap);
    if (!f || !g_dw) return nullptr;
    g_dw->CreateTextLayout(text.c_str(), (UINT32)text.size(), f, (float)std::max(1.0, r.W()), (float)std::max(1.0, r.H()), &lay);
    if (lay && !code) lay->SetParagraphAlignment(vcenter ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    return lay;
}

void Gfx::Keep(const std::wstring& s, const Rect& r, const Rect& ink, float size, Align a, bool bold, bool vcenter, bool wrap, bool code, bool goesOn, bool seen) {
    FZ_TRACE();
    D2D1_MATRIX_3X2_F m;
    rt_->GetTransform(&m);
    if (m._11 != 1 || m._12 != 0 || m._31 != 0 || m._32 != 0) return;   // turned or moved: a picture, not something to read
    TextRun t;
    t.text = s; t.r = r; t.ink = ink; t.clip = clips_.empty() ? Rect{ -1e9, -1e9, 1e9, 1e9 } : clips_.back();
    t.size = size; t.align = a; t.bold = bold; t.vcenter = vcenter; t.wrap = wrap; t.code = code; t.goesOn = goesOn; t.seen = seen; t.pick = pick;
    runs->push_back(std::move(t));
}

void Gfx::Unseen(const std::wstring& s, const Rect& r, bool goesOn) { FZ_TRACE(); if (runs) Keep(s, r, r, 12, Align::Left, false, false, false, true, goesOn, false); }

void Gfx::Code(const std::wstring& s, const Rect& r, Color c, bool right, bool goesOn) {
    FZ_TRACE();
    if (runs && !right) Keep(s, r, r, 12, Align::Left, false, false, false, true, goesOn, true);
    if (IDWriteTextFormat* f = CodeFormat(right); f && !s.empty()) rt_->DrawText(s.c_str(), (UINT32)s.size(), f, gfx::R(r), Brush(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

double Gfx::CodeWidth() {
    FZ_TRACE();
    static double w = 0;
    if (w > 0) return w;
    IDWriteTextLayout* lay = nullptr;
    if (IDWriteTextFormat* f = CodeFormat(false)) g_dw->CreateTextLayout(L"0000000000", 10, f, 1000.f, 100.f, &lay);
    if (!lay) return 6.6;
    DWRITE_TEXT_METRICS m{};
    lay->GetMetrics(&m);
    lay->Release();
    return w = m.width / 10;
}

float Gfx::TextWidth(const std::wstring& s, float size, bool bold) {
    FZ_TRACE();
    if (s.empty()) return 0;
    IDWriteTextFormat* f = TextFormat(size, bold, Align::Left, false);
    const LaidOut* laid = f ? LayOut(s, f, 100000.f, 1000.f, false) : nullptr;
    return laid ? laid->m.widthIncludingTrailingWhitespace : 0;
}

float gfx::MeasureTextHeight(const std::wstring& s, float width, float size, bool bold) {
    FZ_TRACE();
    if (s.empty() || !g_dw) return 0;
    IDWriteTextLayout* lay = nullptr;
    g_dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), TextFormat(size, bold, Align::Left, true), width, 100000.f, &lay);
    if (!lay) return 0;
    DWRITE_TEXT_METRICS m{};
    lay->GetMetrics(&m);
    lay->Release();
    return m.height;
}

float Gfx::TextHeight(const std::wstring& s, float width, float size, bool bold) {
    FZ_TRACE();
    if (s.empty()) return 0;
    IDWriteTextLayout* lay = nullptr;
    g_dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), TextFormat(size, bold, Align::Left, true), width, 100000.f, &lay);
    if (!lay) return 0;
    DWRITE_TEXT_METRICS m{};
    lay->GetMetrics(&m);
    lay->Release();
    return m.height;
}

bool Gfx::Icon(const std::string& name, const Rect& r, float alpha) { return svg::Draw(rt_, name, r, alpha); }

void Gfx::PushClip(const Rect& r) { clips_.push_back(r); rt_->PushAxisAlignedClip(gfx::R(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); }
void Gfx::PopClip() { if (!clips_.empty()) clips_.pop_back(); rt_->PopAxisAlignedClip(); }

} // namespace fz
