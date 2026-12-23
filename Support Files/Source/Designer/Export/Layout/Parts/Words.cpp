// The addon export. Small text helpers.
#include "Parts.h"

namespace sx {

std::wstring Lower(std::wstring s) {
    FZ_TRACE();
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

std::wstring Trim(const std::wstring& s) {
    FZ_TRACE();
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::vector<std::wstring> Split(const std::wstring& s, wchar_t sep) {
    FZ_TRACE();
    std::vector<std::wstring> out;
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t e = s.find(sep, pos);
        if (e == std::wstring::npos) e = s.size();
        std::wstring part = Trim(s.substr(pos, e - pos));
        if (!part.empty()) out.push_back(part);
        pos = e + 1;
    }
    return out;
}

double ToNumber(const std::wstring& s, double fallback) {
    FZ_TRACE();
    if (s.empty()) return fallback;
    // Always '.' as the decimal point, whatever the system's locale says.
    double v = 0, frac = 0, scale = 1;
    bool neg = false, any = false, dot = false;
    for (size_t i = 0; i < s.size(); ++i) {
        wchar_t c = s[i];
        if (i == 0 && (c == L'-' || c == L'+')) { neg = c == L'-'; continue; }
        if (c == L'.' && !dot) { dot = true; continue; }
        if (c < L'0' || c > L'9') break;
        any = true;
        if (dot) { scale /= 10; frac += (c - L'0') * scale; }
        else v = v * 10 + (c - L'0');
    }
    if (!any) return fallback;
    v += frac;
    return neg ? -v : v;
}

bool IsColor(const std::wstring& s) {
    FZ_TRACE();
    if (s.size() != 7 || s[0] != L'#') return false;
    for (size_t i = 1; i < 7; ++i) {
        if (!std::iswxdigit(s[i])) return false;
    }
    return true;
}

std::wstring IdFrom(const std::wstring& name, const wchar_t* fallback) {
    FZ_TRACE();
    std::wstring id;
    for (wchar_t c : name) {
        if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9')) id.push_back(c);
        else if (c >= L'A' && c <= L'Z') id.push_back(static_cast<wchar_t>(c - L'A' + L'a'));
        else if (!id.empty() && id.back() != L'_') id.push_back(L'_');
    }
    while (!id.empty() && id.back() == L'_') id.pop_back();
    if (id.size() > 40) id.resize(40);
    return id.empty() ? fallback : id;
}

std::wstring Unique(const std::wstring& base, std::set<std::wstring>& used) {
    FZ_TRACE();
    std::wstring id = base;
    for (int n = 2; used.count(id); ++n) id = base + L"_" + std::to_wstring(n);
    used.insert(id);
    return id;
}

bool Has(const std::wstring& lowerText, std::initializer_list<const wchar_t*> parts) {
    FZ_TRACE();
    for (const wchar_t* p : parts) {
        if (lowerText.find(p) != std::wstring::npos) return true;
    }
    return false;
}

bool EndsWith(const std::wstring& s, const std::wstring& tail) {
    FZ_TRACE();
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

std::wstring Percent(double alpha) {
    FZ_TRACE();
    return std::to_wstring(static_cast<int>(std::lround(alpha * 100))) + L"%";
}

std::wstring SafeName(const std::wstring& name) {
    FZ_TRACE();
    std::wstring safe;
    for (wchar_t c : name) {
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_' || c == L'-') {
            safe.push_back(c);
        } else if ((c == L' ' || c == L'.') && !safe.empty() && safe.back() != L'_') {
            safe.push_back(L'_');
        } else if (c == 0xE5 || c == 0xE4) {
            safe.push_back(L'a');   // å ä
        } else if (c == 0xF6) {
            safe.push_back(L'o');   // ö
        } else if (c == 0xC5 || c == 0xC4) {
            safe.push_back(L'A');
        } else if (c == 0xD6) {
            safe.push_back(L'O');
        }
    }
    while (!safe.empty() && (safe.back() == L'_' || safe.back() == L'-')) safe.pop_back();
    if (safe.size() > 48) safe.resize(48);
    if (safe.empty() || Lower(safe) == L"designs") safe = L"MyDesign";
    return safe;
}

}  // namespace sx
