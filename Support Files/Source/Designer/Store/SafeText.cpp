// The safe text renderer (see SafeText.h).
#include "Store/SafeText.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Ui/Dialogs.h"
#include <shellapi.h>
#include <windows.h>
#include <algorithm>
#include <cctype>

namespace fz::store::safetext {

namespace {

// Drops what could hide or reorder text: control characters (but tab), bidi overrides,
// zero-width characters. WoW escapes stay visible as typed.
std::wstring Clean(const std::wstring& s) {
    FZ_TRACE();
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (c == L'\t') { out += L"    "; continue; }
        if (c < 32 || c == 0x7F || (c >= 0x80 && c < 0xA0)) continue;
        if ((c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0xFEFF) continue;
        out += c;
    }
    return out;
}

// Inline: **bold** and [text](url).
std::vector<Span> Inline(const std::wstring& s) {
    FZ_TRACE();
    std::vector<Span> out;
    std::wstring cur;
    bool bold = false;
    auto flush = [&] { if (!cur.empty()) { out.push_back({ cur, bold, "" }); cur.clear(); } };
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 2, L"**") == 0) { flush(); bold = !bold; i += 2; continue; }
        if (s[i] == L'[') {
            size_t close = s.find(L"](", i + 1), end = close == std::wstring::npos ? close : s.find(L')', close + 2);
            if (close != std::wstring::npos && end != std::wstring::npos && close > i + 1) {
                std::wstring label = s.substr(i + 1, close - i - 1);
                std::string url = Narrow(s.substr(close + 2, end - close - 2));
                flush();
                if (AllowedLink(url)) out.push_back({ label, bold, url });
                else out.push_back({ label + L" (" + Widen(url) + L")", bold, "" });   // shown, not clickable
                i = end + 1;
                continue;
            }
        }
        cur += s[i++];
    }
    flush();
    return out;
}

bool StartsNumber(const std::wstring& s, int& n, size_t& after) {
    FZ_TRACE();
    size_t i = 0;
    while (i < s.size() && i < 4 && iswdigit(s[i])) ++i;
    if (i == 0 || i + 1 >= s.size() || s[i] != L'.' || s[i + 1] != L' ') return false;
    n = std::stoi(s.substr(0, i));
    after = i + 2;
    return true;
}

} // namespace

bool AllowedLink(const std::string& url) {
    FZ_TRACE();
    if (url.rfind("https://", 0) != 0 || url.size() > 512) return false;
    for (unsigned char c : url) if (c <= 32 || c >= 127 || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\' || c == '`') return false;
    std::string rest = url.substr(8);
    size_t slash = rest.find('/');
    std::string host = rest.substr(0, slash);
    if (host.find('@') != std::string::npos || host.find(':') != std::string::npos) return false;   // no user@ or :port tricks
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    auto ends = [&](const std::string& suf) { return host.size() > suf.size() && host.compare(host.size() - suf.size(), suf.size(), suf) == 0; };
    return host == "github.com" || host == "raw.githubusercontent.com" || host == "objects.githubusercontent.com" || ends(".github.io");
}

std::vector<Block> Parse(const std::string& utf8) {
    FZ_TRACE();
    std::string text = utf8.size() > 65536 ? utf8.substr(0, 65536) : utf8;
    std::vector<Block> out;
    std::wstring para;
    auto flushPara = [&] {
        if (!para.empty()) { Block b; b.spans = Inline(para); out.push_back(b); para.clear(); }
    };
    for (std::string raw : Split(text, '\n')) {
        if (out.size() >= 2000) break;
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        std::wstring line = Clean(Widen(raw));
        size_t lead = line.find_first_not_of(L' ');
        std::wstring t = lead == std::wstring::npos ? L"" : line.substr(lead);
        if (t.empty()) { flushPara(); continue; }
        Block b;
        int n = 0;
        size_t after = 0;
        if (t == L"---" || t == L"***") { flushPara(); b.kind = Kind::Rule; out.push_back(b); continue; }
        if (t.rfind(L"### ", 0) == 0) { b.kind = Kind::H3; t = t.substr(4); }
        else if (t.rfind(L"## ", 0) == 0) { b.kind = Kind::H2; t = t.substr(3); }
        else if (t.rfind(L"# ", 0) == 0) { b.kind = Kind::H1; t = t.substr(2); }
        else if (t.rfind(L"- ", 0) == 0 || t.rfind(L"* ", 0) == 0) { b.kind = Kind::Bullet; t = t.substr(2); }
        else if (StartsNumber(t, n, after)) { b.kind = Kind::Numbered; b.number = n; t = t.substr(after); }
        else { para += (para.empty() ? L"" : L" ") + t; continue; }
        flushPara();
        b.spans = Inline(t);
        out.push_back(b);
    }
    flushPara();
    return out;
}

std::wstring PlainText(const std::vector<Block>& blocks) {
    FZ_TRACE();
    std::wstring s;
    for (auto& b : blocks) {
        if (b.kind == Kind::Rule) { s += L"\n"; continue; }
        if (b.kind == Kind::Bullet) s += L"\u2022 ";
        if (b.kind == Kind::Numbered) s += std::to_wstring(b.number) + L". ";
        for (auto& sp : b.spans) s += sp.text;
        s += L"\n";
    }
    return s;
}

double Draw(Gfx* g, const std::vector<Block>& blocks, double x, double y, double w, Color text, Color link, std::vector<LinkHit>* hits) {
    FZ_TRACE();
    double cy = y;
    for (auto& b : blocks) {
        float size = b.kind == Kind::H1 ? 20.f : b.kind == Kind::H2 ? 16.f : b.kind == Kind::H3 ? 14.f : 12.f;
        bool head = b.kind == Kind::H1 || b.kind == Kind::H2 || b.kind == Kind::H3;
        double lineH = size * 1.45;
        if (b.kind == Kind::Rule) {
            if (g) g->Line({ x, cy + 6 }, { x + w, cy + 6 }, Color{ text.r, text.g, text.b, text.a * 0.35f });
            cy += 12;
            continue;
        }
        if (head && cy > y) cy += size * 0.5;
        double indent = 0;
        if (b.kind == Kind::Bullet || b.kind == Kind::Numbered) {
            std::wstring mark = b.kind == Kind::Bullet ? L"\u2022" : std::to_wstring(b.number) + L".";
            if (g) g->Text(mark, Rect{ x, cy, x + 22, cy + lineH }, size, text);
            indent = 22;
        }
        double cx = x + indent;
        // word by word, wrapping at w
        for (auto& sp : b.spans) {
            bool bold = sp.bold || head;
            Color col = sp.link.empty() ? text : link;
            size_t i = 0;
            while (i < sp.text.size()) {
                size_t j = sp.text.find(L' ', i);
                std::wstring word = sp.text.substr(i, j == std::wstring::npos ? std::wstring::npos : j - i + 1);
                i = j == std::wstring::npos ? sp.text.size() : j + 1;
                double ww = g ? g->TextWidth(word, size, bold) : word.size() * size * 0.55;
                if (cx + ww > x + w && cx > x + indent) { cx = x + indent; cy += lineH; }
                Rect r{ cx, cy, cx + ww, cy + lineH };
                if (g) {
                    g->Text(word, r, size, col, Align::Left, bold);
                    g->goesOn = true;   // (a line that ends at the edge isn't the paragraph's end)
                    if (!sp.link.empty()) g->Line({ r.l, r.b - 3 }, { r.r, r.b - 3 }, col);
                }
                if (hits && !sp.link.empty()) hits->push_back({ r, sp.link });
                cx += ww;
            }
        }
        if (g) g->goesOn = false;
        cy += lineH + (head ? size * 0.25 : 4);
    }
    return cy - y;
}

bool OpenLink(void* ownerHwnd, const std::string& url) {
    FZ_TRACE();
    if (!AllowedLink(url)) return false;
    if (!dialogs::Confirm((HWND)ownerHwnd, L"Open link", L"Open this address in your web browser?\n\n" + Widen(url))) return false;
    if (dialogs::g_testNoOpen) return true;
    ShellExecuteW(nullptr, L"open", Widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return true;
}

} // namespace fz::store::safetext
