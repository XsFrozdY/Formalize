#include "Render/Old/Words.h"
#include "Core/Trace.h"
#include "Render/Old/Com.h"
// (these are Windows' interfaces: how they are written isn't up to us)
#pragma clang diagnostic ignored "-Wmicrosoft-exception-spec"
#pragma clang diagnostic ignored "-Woverloaded-virtual"
#pragma clang diagnostic ignored "-Winconsistent-missing-override"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace fz::old {

namespace {
constexpr int kEm = 2048;   // letters are asked for this large and made smaller by us, so they are the same at any size

struct Letter { double wide = 0; Lines shape; bool drawn = false; HFONT from = nullptr; };
struct Face {
    std::vector<HFONT> fonts;   // the wanted one, then those that have what it lacks
    double up = 0, down = 0, gap = 0;
    std::map<wchar_t, Letter> letters;
};
struct Screen { HDC dc = CreateCompatibleDC(nullptr); ~Screen() { DeleteDC(dc); } };
HDC Dc() { static Screen s; return s.dc; }
std::recursive_mutex& Lock() { static std::recursive_mutex m; return m; }   // (Live measures on a thread of its own)

double Fixed(FIXED f) { return f.value + f.fract / 65536.0; }

HFONT Make(const wchar_t* name, int weight, bool slanted) {
    return CreateFontW(-kEm, 0, 0, 0, weight, slanted, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, name);
}
bool There(const wchar_t* name) {   // (CreateFont gives something else without a word when a font is missing)
    LOGFONTW f{};
    f.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(f.lfFaceName, name, LF_FACESIZE);
    bool found = false;
    EnumFontFamiliesExW(Dc(), &f, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) -> int { *(bool*)p = true; return 0; }, (LPARAM)&found, 0);
    return found;
}

Face& FaceOf(const std::wstring& name, int weight, bool slanted) {
    FZ_TRACE();
    static std::map<std::wstring, std::unique_ptr<Face>> known;
    auto& f = known[name + L"|" + std::to_wstring(weight) + (slanted ? L"i" : L"")];
    if (f) return *f;
    f = std::make_unique<Face>();
    const bool fixedWidth = name == L"Consolas";
    const std::vector<const wchar_t*> rest = fixedWidth ? std::vector<const wchar_t*>{ L"Lucida Console", L"Courier New", L"Segoe UI Symbol", L"Arial Unicode MS", L"MS Gothic" }
                                                        : std::vector<const wchar_t*>{ L"Tahoma", L"Arial", L"Segoe UI Symbol", L"Lucida Sans Unicode", L"Arial Unicode MS", L"MS Gothic", L"SimSun", L"Gulim" };
    if (There(name.c_str())) f->fonts.push_back(Make(name.c_str(), weight, slanted));
    for (const wchar_t* r : rest) if (There(r)) f->fonts.push_back(Make(r, weight >= 600 ? FW_BOLD : weight, slanted));
    if (f->fonts.empty()) f->fonts.push_back(Make(L"", weight, slanted));
    SelectObject(Dc(), f->fonts[0]);
    TEXTMETRICW m{};
    GetTextMetricsW(Dc(), &m);
    f->up = (double)m.tmAscent / kEm; f->down = (double)m.tmDescent / kEm; f->gap = (double)m.tmExternalLeading / kEm;
    return *f;
}

Letter& LetterOf(Face& f, wchar_t c, bool shape) {
    Letter& l = f.letters[c];
    if (!l.from) {
        l.from = f.fonts[0];
        for (HFONT h : f.fonts) {
            SelectObject(Dc(), h);
            WORD g = 0;
            if (GetGlyphIndicesW(Dc(), &c, 1, &g, GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR && g != 0xFFFF) { l.from = h; break; }
        }
        SelectObject(Dc(), l.from);
        SIZE s{};
        GetTextExtentPoint32W(Dc(), &c, 1, &s);
        l.wide = (double)s.cx / kEm;
        if (c < 32) l.wide = 0;
        if (c == L'\t') { SIZE t{}; GetTextExtentPoint32W(Dc(), L"    ", 4, &t); l.wide = (double)t.cx / kEm; }
    }
    if (!shape || l.drawn) return l;
    l.drawn = true;
    if (c <= 32) return l;
    SelectObject(Dc(), l.from);
    const MAT2 same{ { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    GLYPHMETRICS gm{};
    const DWORD size = GetGlyphOutlineW(Dc(), c, GGO_NATIVE | GGO_UNHINTED, &gm, 0, nullptr, &same);
    if (size == GDI_ERROR || !size) return l;
    std::vector<BYTE> raw(size);
    if (GetGlyphOutlineW(Dc(), c, GGO_NATIVE | GGO_UNHINTED, &gm, size, raw.data(), &same) == GDI_ERROR) return l;
    const auto pt = [](POINTFX p) { return Pt{ Fixed(p.x) / kEm, -Fixed(p.y) / kEm }; };
    for (DWORD at = 0; at + sizeof(TTPOLYGONHEADER) <= size;) {
        const TTPOLYGONHEADER* h = (const TTPOLYGONHEADER*)&raw[at];
        const DWORD end = at + h->cb;
        Line line;
        line.p.push_back(pt(h->pfxStart));
        for (DWORD q = at + sizeof(TTPOLYGONHEADER); q + sizeof(WORD) * 2 <= end;) {
            const TTPOLYCURVE* k = (const TTPOLYCURVE*)&raw[q];
            if (k->wType == TT_PRIM_LINE) for (int i = 0; i < k->cpfx; ++i) line.p.push_back(pt(k->apfx[i]));
            else if (k->wType == TT_PRIM_QSPLINE) for (int i = 0; i + 1 < k->cpfx; ++i) {
                const Pt a = line.p.back(), b = pt(k->apfx[i]);
                Pt c1 = pt(k->apfx[i + 1]);
                if (i + 2 < k->cpfx) c1 = { (b.x + c1.x) / 2, (b.y + c1.y) / 2 };
                Curve(line.p, a, { a.x + (b.x - a.x) * 2 / 3, a.y + (b.y - a.y) * 2 / 3 }, { c1.x + (b.x - c1.x) * 2 / 3, c1.y + (b.y - c1.y) * 2 / 3 }, c1, 0.0008);
            }
            q += (DWORD)(sizeof(WORD) * 2 + sizeof(POINTFX) * k->cpfx);
        }
        l.shape.push_back(std::move(line));
        if (!h->cb) break;
        at = end;
    }
    return l;
}

struct Settings {
    std::wstring family = L"Segoe UI";
    int weight = 400;
    bool slanted = false, trim = false;
    float size = 12;
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING;
    DWRITE_PARAGRAPH_ALIGNMENT along = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
    DWRITE_WORD_WRAPPING wrap = DWRITE_WORD_WRAPPING_WRAP;
};

template <class I> class Format : public Com<I> {
public:
    Settings s;
    virtual void Changed() {}
    HRESULT STDMETHODCALLTYPE SetTextAlignment(DWRITE_TEXT_ALIGNMENT a) override { s.align = a; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT a) override { s.along = a; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetWordWrapping(DWRITE_WORD_WRAPPING w) override { s.wrap = w; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetReadingDirection(DWRITE_READING_DIRECTION) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFlowDirection(DWRITE_FLOW_DIRECTION) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetIncrementalTabStop(FLOAT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetTrimming(const DWRITE_TRIMMING* t, IDWriteInlineObject*) override { s.trim = t && t->granularity != DWRITE_TRIMMING_GRANULARITY_NONE; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetLineSpacing(DWRITE_LINE_SPACING_METHOD, FLOAT, FLOAT) override { return S_OK; }
    DWRITE_TEXT_ALIGNMENT STDMETHODCALLTYPE GetTextAlignment() override { return s.align; }
    DWRITE_PARAGRAPH_ALIGNMENT STDMETHODCALLTYPE GetParagraphAlignment() override { return s.along; }
    DWRITE_WORD_WRAPPING STDMETHODCALLTYPE GetWordWrapping() override { return s.wrap; }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetReadingDirection() override { return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; }
    DWRITE_FLOW_DIRECTION STDMETHODCALLTYPE GetFlowDirection() override { return DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM; }
    FLOAT STDMETHODCALLTYPE GetIncrementalTabStop() override { return s.size * 4; }
    HRESULT STDMETHODCALLTYPE GetTrimming(DWRITE_TRIMMING*, IDWriteInlineObject**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetLineSpacing(DWRITE_LINE_SPACING_METHOD*, FLOAT*, FLOAT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontCollection(IDWriteFontCollection**) override { return E_NOTIMPL; }
    UINT32 STDMETHODCALLTYPE GetFontFamilyNameLength() override { return (UINT32)s.family.size(); }
    HRESULT STDMETHODCALLTYPE GetFontFamilyName(WCHAR* n, UINT32 room) override { lstrcpynW(n, s.family.c_str(), (int)room); return S_OK; }
    DWRITE_FONT_WEIGHT STDMETHODCALLTYPE GetFontWeight() override { return (DWRITE_FONT_WEIGHT)s.weight; }
    DWRITE_FONT_STYLE STDMETHODCALLTYPE GetFontStyle() override { return s.slanted ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL; }
    DWRITE_FONT_STRETCH STDMETHODCALLTYPE GetFontStretch() override { return DWRITE_FONT_STRETCH_NORMAL; }
    FLOAT STDMETHODCALLTYPE GetFontSize() override { return s.size; }
    UINT32 STDMETHODCALLTYPE GetLocaleNameLength() override { return 5; }
    HRESULT STDMETHODCALLTYPE GetLocaleName(WCHAR* n, UINT32 room) override { lstrcpynW(n, L"en-us", (int)room); return S_OK; }
};

class Layout final : public Format<IDWriteTextLayout> {
public:
    std::wstring text;
    float w = 0, h = 0;
    struct Row { size_t from = 0, to = 0, next = 0; double left = 0, wide = 0, whole = 0; bool dots = false; };   // [from, to): drawn; next: where the row below begins

    void Changed() override { rows_.clear(); }
    const std::vector<Row>& Rows() {
        std::lock_guard<std::recursive_mutex> k(Lock());
        if (rows_.empty()) Lay();
        return rows_;
    }
    double High() { Face& f = FaceOf(s.family, s.weight, s.slanted); return (f.up + f.down + f.gap) * s.size; }
    double Top() {
        const double all = High() * (double)Rows().size();
        return s.along == DWRITE_PARAGRAPH_ALIGNMENT_CENTER ? (h - all) / 2 : s.along == DWRITE_PARAGRAPH_ALIGNMENT_FAR ? h - all : 0;
    }
    double Wide(size_t from, size_t to) {
        Face& f = FaceOf(s.family, s.weight, s.slanted);
        double x = 0;
        for (size_t i = from; i < to && i < text.size(); ++i) x += LetterOf(f, text[i], false).wide * s.size;
        return x;
    }
    Lines Shape() {
        FZ_TRACE();
        std::lock_guard<std::recursive_mutex> k(Lock());
        Lines out;
        Face& f = FaceOf(s.family, s.weight, s.slanted);
        double y = Top() + f.up * s.size + f.gap * s.size / 2;
        for (const Row& r : Rows()) {
            double x = r.left;
            const auto put = [&](wchar_t c) {
                const Letter& l = LetterOf(f, c, true);
                for (const Line& q : l.shape) { Line z = q; for (Pt& p : z.p) p = { p.x * s.size + x, p.y * s.size + y }; out.push_back(std::move(z)); }
                x += l.wide * s.size;
            };
            for (size_t i = r.from; i < r.to; ++i) put(text[i]);
            if (r.dots) put(L'\x2026');
            y += High();
        }
        return out;
    }

    HRESULT STDMETHODCALLTYPE SetMaxWidth(FLOAT v) override { w = v; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetMaxHeight(FLOAT v) override { h = v; Changed(); return S_OK; }
    using Format<IDWriteTextLayout>::GetFontCollection;
    using Format<IDWriteTextLayout>::GetFontFamilyNameLength;
    using Format<IDWriteTextLayout>::GetFontFamilyName;
    using Format<IDWriteTextLayout>::GetFontWeight;
    using Format<IDWriteTextLayout>::GetFontStyle;
    using Format<IDWriteTextLayout>::GetFontStretch;
    using Format<IDWriteTextLayout>::GetFontSize;
    using Format<IDWriteTextLayout>::GetLocaleNameLength;
    using Format<IDWriteTextLayout>::GetLocaleName;
    HRESULT STDMETHODCALLTYPE SetFontCollection(IDWriteFontCollection*, DWRITE_TEXT_RANGE) override { return S_OK; }
    // (the Designer only ever changes a whole text)
    HRESULT STDMETHODCALLTYPE SetFontFamilyName(const WCHAR* n, DWRITE_TEXT_RANGE) override { s.family = n; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFontWeight(DWRITE_FONT_WEIGHT v, DWRITE_TEXT_RANGE) override { s.weight = v; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFontStyle(DWRITE_FONT_STYLE v, DWRITE_TEXT_RANGE) override { s.slanted = v != DWRITE_FONT_STYLE_NORMAL; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFontStretch(DWRITE_FONT_STRETCH, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFontSize(FLOAT v, DWRITE_TEXT_RANGE) override { s.size = v; Changed(); return S_OK; }
    HRESULT STDMETHODCALLTYPE SetUnderline(WINBOOL, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetStrikethrough(WINBOOL, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetDrawingEffect(IUnknown*, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetInlineObject(IDWriteInlineObject*, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetTypography(IDWriteTypography*, DWRITE_TEXT_RANGE) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetLocaleName(const WCHAR*, DWRITE_TEXT_RANGE) override { return S_OK; }
    FLOAT STDMETHODCALLTYPE GetMaxWidth() override { return w; }
    FLOAT STDMETHODCALLTYPE GetMaxHeight() override { return h; }
    HRESULT STDMETHODCALLTYPE GetFontCollection(UINT32, IDWriteFontCollection**, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontFamilyNameLength(UINT32, UINT32*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontFamilyName(UINT32, WCHAR*, UINT32, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontWeight(UINT32, DWRITE_FONT_WEIGHT*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontStyle(UINT32, DWRITE_FONT_STYLE*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontStretch(UINT32, DWRITE_FONT_STRETCH*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFontSize(UINT32, FLOAT*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetUnderline(UINT32, WINBOOL*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetStrikethrough(UINT32, WINBOOL*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDrawingEffect(UINT32, IUnknown**, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetInlineObject(UINT32, IDWriteInlineObject**, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetTypography(UINT32, IDWriteTypography**, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetLocaleNameLength(UINT32, UINT32*, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32, WCHAR*, UINT32, DWRITE_TEXT_RANGE*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Draw(void*, IDWriteTextRenderer*, FLOAT, FLOAT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetLineMetrics(DWRITE_LINE_METRICS*, UINT32, UINT32*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetMetrics(DWRITE_TEXT_METRICS* m) override {
        FZ_TRACE();
        std::lock_guard<std::recursive_mutex> k(Lock());
        *m = {};
        double l = 1e9, wide = 0, whole = 0;
        for (const Row& r : Rows()) { l = std::min(l, r.left); wide = std::max(wide, r.wide); whole = std::max(whole, r.whole); }
        m->left = (float)l; m->top = (float)Top(); m->width = (float)wide; m->widthIncludingTrailingWhitespace = (float)whole;
        m->height = (float)(High() * (double)Rows().size()); m->layoutWidth = w; m->layoutHeight = h; m->maxBidiReorderingDepth = 1; m->lineCount = (UINT32)Rows().size();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetOverhangMetrics(DWRITE_OVERHANG_METRICS*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetClusterMetrics(DWRITE_CLUSTER_METRICS*, UINT32, UINT32*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DetermineMinWidth(FLOAT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE HitTestPoint(FLOAT px, FLOAT py, WINBOOL* behind, WINBOOL* inside, DWRITE_HIT_TEST_METRICS* m) override {
        FZ_TRACE();
        std::lock_guard<std::recursive_mutex> k(Lock());
        const std::vector<Row>& rows = Rows();
        const double top = Top(), high = High();
        const size_t n = (size_t)std::clamp((int)std::floor((py - top) / high), 0, (int)rows.size() - 1);
        const Row& r = rows[n];
        *m = {};
        m->top = (float)(top + high * (double)n); m->height = (float)high; m->length = 1;
        *behind = FALSE;
        *inside = px >= r.left && px < r.left + r.whole && py >= top && py < top + high * (double)rows.size();
        double x = r.left;
        size_t i = r.from;
        for (; i < r.next && i < text.size(); ++i) {
            const double wide = Wide(i, i + 1);
            if (px < x + wide || i + 1 >= std::min(r.next, text.size())) { m->textPosition = (UINT32)i; m->left = (float)x; m->width = (float)wide; *behind = px >= x + wide / 2; return S_OK; }
            x += wide;
        }
        m->textPosition = (UINT32)i; m->left = (float)x;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE HitTestTextPosition(UINT32, WINBOOL, FLOAT*, FLOAT*, DWRITE_HIT_TEST_METRICS*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE HitTestTextRange(UINT32 from, UINT32 length, FLOAT ox, FLOAT oy, DWRITE_HIT_TEST_METRICS* m, UINT32 room, UINT32* count) override {
        FZ_TRACE();
        std::lock_guard<std::recursive_mutex> k(Lock());
        UINT32 n = 0;
        double y = Top();
        for (const Row& r : Rows()) {
            const size_t a = std::max<size_t>(from, r.from), b = std::min<size_t>((size_t)from + length, r.next);
            if (a < b) {
                if (n < room) {
                    m[n] = {};
                    m[n].textPosition = (UINT32)a; m[n].length = (UINT32)(b - a);
                    m[n].left = (float)(ox + r.left + Wide(r.from, a)); m[n].top = (float)(oy + y); m[n].width = (float)Wide(a, b); m[n].height = (float)High();
                }
                ++n;
            }
            y += High();
        }
        *count = n;
        return n > room ? HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) : S_OK;
    }

private:
    std::vector<Row> rows_;
    void Lay() {
        FZ_TRACE();
        const bool wraps = s.wrap != DWRITE_WORD_WRAPPING_NO_WRAP;
        const size_t n = text.size();
        size_t i = 0;
        do {
            Row r;
            r.from = i;
            double x = 0;
            size_t space = 0;   // where the row may end
            for (; i < n && text[i] != L'\n'; ++i) {
                const double wide = Wide(i, i + 1);
                if (wraps && text[i] != L' ' && x + wide > w + 0.01 && i > r.from) { if (space > r.from) i = space; break; }
                x += wide;
                if (text[i] == L' ' || text[i] == L'-') space = i + 1;
            }
            r.to = i;
            r.next = i < n && text[i] == L'\n' ? ++i : i;
            r.whole = Wide(r.from, r.to);
            while (r.to > r.from && (text[r.to - 1] == L' ' || text[r.to - 1] == L'\r')) --r.to;
            r.wide = Wide(r.from, r.to);
            if (!wraps && s.trim && r.wide > w + 0.01) {
                const double dots = LetterOf(FaceOf(s.family, s.weight, s.slanted), L'\x2026', false).wide * s.size;
                while (r.to > r.from && Wide(r.from, r.to) + dots > w) --r.to;
                r.dots = true;
                r.wide = r.whole = Wide(r.from, r.to) + dots;
            }
            r.left = s.align == DWRITE_TEXT_ALIGNMENT_CENTER ? (w - r.wide) / 2 : s.align == DWRITE_TEXT_ALIGNMENT_TRAILING ? w - r.wide : 0;
            rows_.push_back(r);
            if (i >= n && !(r.next == n && r.next > r.to && n && text[n - 1] == L'\n' && r.next != r.from)) break;
            if (i >= n) { Row last; last.from = last.to = last.next = n; rows_.push_back(last); break; }   // (it ends with a new line)
        } while (true);
    }
};

class Sign final : public Com<IDWriteInlineObject> {
public:
    HRESULT STDMETHODCALLTYPE Draw(void*, IDWriteTextRenderer*, FLOAT, FLOAT, WINBOOL, WINBOOL, IUnknown*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetMetrics(DWRITE_INLINE_OBJECT_METRICS* m) override { *m = {}; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetOverhangMetrics(DWRITE_OVERHANG_METRICS* m) override { *m = {}; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetBreakConditions(DWRITE_BREAK_CONDITION* a, DWRITE_BREAK_CONDITION* b) override { *a = *b = DWRITE_BREAK_CONDITION_NEUTRAL; return S_OK; }
};

class Words final : public Com<IDWriteFactory> {
public:
    HRESULT STDMETHODCALLTYPE GetSystemFontCollection(IDWriteFontCollection**, WINBOOL) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateCustomFontCollection(IDWriteFontCollectionLoader*, const void*, UINT32, IDWriteFontCollection**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RegisterFontCollectionLoader(IDWriteFontCollectionLoader*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnregisterFontCollectionLoader(IDWriteFontCollectionLoader*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateFontFileReference(const WCHAR*, const FILETIME*, IDWriteFontFile**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateCustomFontFileReference(const void*, UINT32, IDWriteFontFileLoader*, IDWriteFontFile**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateFontFace(DWRITE_FONT_FACE_TYPE, UINT32, IDWriteFontFile* const*, UINT32, DWRITE_FONT_SIMULATIONS, IDWriteFontFace**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateRenderingParams(IDWriteRenderingParams**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateMonitorRenderingParams(HMONITOR, IDWriteRenderingParams**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateCustomRenderingParams(FLOAT, FLOAT, FLOAT, DWRITE_PIXEL_GEOMETRY, DWRITE_RENDERING_MODE, IDWriteRenderingParams**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RegisterFontFileLoader(IDWriteFontFileLoader*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnregisterFontFileLoader(IDWriteFontFileLoader*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateTextFormat(const WCHAR* family, IDWriteFontCollection*, DWRITE_FONT_WEIGHT weight, DWRITE_FONT_STYLE style, DWRITE_FONT_STRETCH, FLOAT size, const WCHAR*, IDWriteTextFormat** out) override {
        auto* f = new Format<IDWriteTextFormat>;
        f->s.family = family; f->s.weight = weight; f->s.slanted = style != DWRITE_FONT_STYLE_NORMAL; f->s.size = size;
        *out = f;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateTypography(IDWriteTypography**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetGdiInterop(IDWriteGdiInterop**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateTextLayout(const WCHAR* text, UINT32 length, IDWriteTextFormat* format, FLOAT w, FLOAT h, IDWriteTextLayout** out) override {
        if (!format) return E_INVALIDARG;
        auto* l = new Layout;
        l->s = static_cast<Format<IDWriteTextFormat>*>(format)->s;   // (only this factory makes them)
        l->text.assign(text, length);
        l->w = w; l->h = h;
        *out = l;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateGdiCompatibleTextLayout(const WCHAR* t, UINT32 n, IDWriteTextFormat* f, FLOAT w, FLOAT h, FLOAT, const DWRITE_MATRIX*, WINBOOL, IDWriteTextLayout** out) override { return CreateTextLayout(t, n, f, w, h, out); }
    HRESULT STDMETHODCALLTYPE CreateEllipsisTrimmingSign(IDWriteTextFormat*, IDWriteInlineObject** out) override { *out = new Sign; return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateTextAnalyzer(IDWriteTextAnalyzer**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateNumberSubstitution(DWRITE_NUMBER_SUBSTITUTION_METHOD, const WCHAR*, WINBOOL, IDWriteNumberSubstitution**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateGlyphRunAnalysis(const DWRITE_GLYPH_RUN*, FLOAT, const DWRITE_MATRIX*, DWRITE_RENDERING_MODE, DWRITE_MEASURING_MODE, FLOAT, FLOAT, IDWriteGlyphRunAnalysis**) override { return E_NOTIMPL; }
};
} // namespace

IDWriteFactory* NewWords() { return new Words; }
Lines Letters(IDWriteTextLayout* layout) { return static_cast<Layout*>(layout)->Shape(); }

} // namespace fz::old
