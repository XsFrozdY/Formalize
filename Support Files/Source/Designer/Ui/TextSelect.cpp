// Selecting text (see TextSelect.h).
#include "Ui/TextSelect.h"
#include "Core/Trace.h"
#include "Ui/Theme.h"
#include <algorithm>
#include <cmath>
#include <cwctype>

namespace fz {

namespace {
bool Same(const Rect& a, const Rect& b) { FZ_TRACE(); return a.l == b.l && a.t == b.t && a.r == b.r && a.b == b.b; }

int Letter(const TextRun& r, Vec2 p) {
    FZ_TRACE();
    IDWriteTextLayout* lay = r.Layout();
    if (!lay) return 0;
    BOOL behind = FALSE, inside = FALSE;
    DWRITE_HIT_TEST_METRICS m{};
    lay->HitTestPoint((float)(p.x - r.r.l), (float)(p.y - r.r.t), &behind, &inside, &m);
    lay->Release();
    return std::clamp((int)m.textPosition + (behind ? (int)m.length : 0), 0, (int)r.text.size());
}
} // namespace

bool TextSelect::Together(int a, int b) const {
    FZ_TRACE();
    const TextRun &x = runs[(size_t)a], &y = runs[(size_t)b];
    return y.pick && Same(x.clip, y.clip) && (!x.code || (y.code && std::fabs(x.r.l - y.r.l) < 0.5));
}

int TextSelect::At(Vec2 p) const {
    FZ_TRACE();
    for (size_t i = runs.size(); i-- > 0;) if (runs[i].pick && runs[i].seen && runs[i].ink.Contains(p) && runs[i].clip.Contains(p)) return (int)i;
    return -1;
}

TextSelect::Spot TextSelect::Near(Vec2 p, int like) const {
    FZ_TRACE();
    int best = -1;
    double least = 1e18;
    for (size_t i = 0; i < runs.size(); ++i) {
        const TextRun& r = runs[i];
        if (!r.pick || !r.seen || (like >= 0 ? !Together(like, (int)i) : !r.clip.Contains(p))) continue;
        // the line counts more than how far along it is
        const double dy = p.y < r.ink.t ? r.ink.t - p.y : p.y > r.ink.b ? p.y - r.ink.b : 0, dx = p.x < r.ink.l ? r.ink.l - p.x : p.x > r.ink.r ? p.x - r.ink.r : 0;
        const double d = dy * 1000 + dx;
        if (d < least) { least = d; best = (int)i; }
    }
    if (best < 0) return {};
    const TextRun& r = runs[(size_t)best];
    if (p.y < r.ink.t) return { best, 0 };
    if (p.y > r.ink.b) return { best, (int)r.text.size() };
    return { best, Letter(r, p) };
}

void TextSelect::Set(Spot from, Spot to) {
    FZ_TRACE();
    from_ = from;
    to_ = to;
    fromText_ = from.run >= 0 ? runs[(size_t)from.run].text : L"";
    toText_ = to.run >= 0 ? runs[(size_t)to.run].text : L"";
    fromLeft_ = from.run >= 0 ? runs[(size_t)from.run].r.l : 0;
    toLeft_ = to.run >= 0 ? runs[(size_t)to.run].r.l : 0;
}

bool TextSelect::Find(Spot& s, const std::wstring& text, double left) const {
    FZ_TRACE();
    auto is = [&](int i) { return i >= 0 && i < (int)runs.size() && runs[(size_t)i].text == text && std::fabs(runs[(size_t)i].r.l - left) < 0.5; };
    for (int d = 0; d < 400; ++d) for (int i : { s.run - d, s.run + d }) if (is(i)) { s.run = i; return true; }
    return false;
}

bool TextSelect::Down(Vec2 p, bool anywhere) {
    FZ_TRACE();
    Clear();
    const int i = At(p);
    if (i < 0 && !anywhere) return false;
    const Spot s = i >= 0 ? Spot{ i, Letter(runs[(size_t)i], p) } : Near(p, -1);
    if (s.run < 0) return false;
    Set(s, s);
    down_ = p;
    return armed_ = true;
}

bool TextSelect::Move(Vec2 p) {
    FZ_TRACE();
    if (!armed_ || from_.run >= (int)runs.size()) return false;
    if (!marking_ && std::hypot(p.x - down_.x, p.y - down_.y) < 5) return false;
    marking_ = true;
    if (const Spot s = Near(p, from_.run); s.run >= 0) Set(from_, s);
    return true;
}

bool TextSelect::Up() {
    FZ_TRACE();
    const bool was = marking_;
    armed_ = marking_ = false;
    return was;
}

bool TextSelect::Word(Vec2 p) {
    FZ_TRACE();
    const int i = At(p);
    if (i < 0) return false;
    const std::wstring& s = runs[(size_t)i].text;
    int a = std::min(Letter(runs[(size_t)i], p), (int)s.size() - 1), b;
    if (a < 0) return false;
    if (std::iswspace(s[(size_t)a]) && a > 0) --a;   // (the right half of a word's last letter)
    for (b = a; b < (int)s.size() && !std::iswspace(s[(size_t)b]); ++b) {}
    while (a > 0 && !std::iswspace(s[(size_t)a - 1])) --a;
    Set({ i, a }, { i, b });
    return Any();
}

void TextSelect::All() {
    FZ_TRACE();
    int like = from_.run >= 0 && from_.run < (int)runs.size() ? from_.run : -1;
    if (like < 0) {
        // the part with the most text (the page, not its list or the title)
        size_t most = 0;
        for (size_t i = 0; i < runs.size(); ++i) {
            if (!runs[i].pick || (i > 0 && Same(runs[i].clip, runs[i - 1].clip))) continue;
            size_t n = 0;
            for (auto& r : runs) if (r.pick && Same(r.clip, runs[i].clip)) n += r.text.size();
            if (n > most) { most = n; like = (int)i; }
        }
    }
    if (like < 0) return;
    int first = -1, last = -1;
    for (int i = 0; i < (int)runs.size(); ++i) if (Together(like, i)) { if (first < 0) first = i; last = i; }
    if (first >= 0) Set({ first, 0 }, { last, (int)runs[(size_t)last].text.size() });
}

bool TextSelect::Range(int i, int& a, int& b) const {
    FZ_TRACE();
    Spot x = from_, y = to_;
    if (y.run < x.run || (y.run == x.run && y.at < x.at)) std::swap(x, y);
    if (i < x.run || i > y.run || !Together(from_.run, i)) return false;
    a = i == x.run ? x.at : 0;
    b = i == y.run ? y.at : (int)runs[(size_t)i].text.size();
    return a < b || (runs[(size_t)i].code && a == b && x.run != y.run);   // (an empty line of code is a line too)
}

std::wstring TextSelect::Text() const {
    FZ_TRACE();
    std::wstring out;
    if (!Any()) return out;
    const TextRun* before = nullptr;
    for (int i = std::max(0, std::min(from_.run, to_.run)); i <= std::max(from_.run, to_.run) && i < (int)runs.size(); ++i) {
        int a, b;
        if (!Range(i, a, b)) continue;
        const TextRun& r = runs[(size_t)i];
        if (before && !r.goesOn) {
            const bool line = std::min(before->ink.b, r.ink.b) - std::max(before->ink.t, r.ink.t) > 0.5 * std::min(before->ink.H(), r.ink.H());
            const double gap = r.ink.l - before->ink.r;
            if (!line || r.code) out += L"\r\n";
            else if ((gap > 1.5 || gap < -1.5) && !out.empty() && !std::iswspace(out.back())) out += L" ";
        }
        for (const wchar_t c : r.text.substr((size_t)a, (size_t)(b - a))) {
            if (c == L'\r') continue;
            if (c == L'\n') out += L'\r';
            out += c;
        }
        before = &r;
    }
    return out;
}

std::wstring TextSelect::Piece(Vec2 p) const { FZ_TRACE();     int i = At(p);
    if (i < 0) return L"";
    while (i > 0 && runs[(size_t)i].goesOn) --i;
    std::wstring s = runs[(size_t)i].text;
    while (++i < (int)runs.size() && runs[(size_t)i].goesOn) s += runs[(size_t)i].text;
    while (!s.empty() && std::iswspace(s.back())) s.pop_back();
    return s;
}

void TextSelect::Paint(Gfx& g) {
    FZ_TRACE();
    if (from_.run < 0) return;
    // gone: another page, or what stood here changed
    if (!Find(from_, fromText_, fromLeft_) || !Find(to_, toText_, toLeft_)) { Clear(); return; }
    if (!Any()) return;
    const Color c = T().accent.WithAlpha(0.38f);
    g.PushClip(runs[(size_t)from_.run].clip);
    for (int i = std::min(from_.run, to_.run); i <= std::max(from_.run, to_.run); ++i) {
        int a, b;
        const TextRun& r = runs[(size_t)i];
        if (!r.seen || r.ink.b < r.clip.t || r.ink.t > r.clip.b || !Range(i, a, b) || a == b) continue;
        IDWriteTextLayout* lay = r.Layout();
        if (!lay) continue;
        UINT32 n = 0;
        lay->HitTestTextRange((UINT32)a, (UINT32)(b - a), (float)r.r.l, (float)r.r.t, nullptr, 0, &n);
        std::vector<DWRITE_HIT_TEST_METRICS> m(n);
        if (n && SUCCEEDED(lay->HitTestTextRange((UINT32)a, (UINT32)(b - a), (float)r.r.l, (float)r.r.t, m.data(), n, &n)))
            for (auto& x : m) {
                const Rect q{ x.left, std::max((double)x.top, r.r.t), std::min((double)x.left + x.width, r.r.r), std::min((double)x.top + x.height, r.wrap ? r.ink.b + 2 : r.r.b) };
                if (q.r > q.l && q.b > q.t) g.FillRect(q, c);
            }
        lay->Release();
    }
    g.PopClip();
}

bool CopyText(HWND owner, const std::wstring& text) {
    FZ_TRACE();
    if (text.empty()) return false;
    for (int tries = 0; !OpenClipboard(owner); ++tries) { if (tries == 5) return false; Sleep(20); }   // (another program has it for a moment)
    EmptyClipboard();
    bool ok = false;
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        memcpy(GlobalLock(m), text.c_str(), bytes);
        GlobalUnlock(m);
        ok = SetClipboardData(CF_UNICODETEXT, m) != nullptr;
        if (!ok) GlobalFree(m);
    }
    CloseClipboard();
    return ok;
}

} // namespace fz
