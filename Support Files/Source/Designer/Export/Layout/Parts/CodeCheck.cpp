// The addon export. Custom code: what it may not use.
#include "Parts.h"

namespace sx {

std::wstring CheckCustomCode(const std::wstring& code) {
    FZ_TRACE();
    static const std::set<std::wstring> blocked = {
        L"loadstring", L"load", L"dofile", L"require", L"getfenv", L"setfenv", L"rawset", L"rawget", L"debug",
        L"io", L"os", L"_G", L"RunScript", L"SendAddonMessage", L"SendChatMessage", L"ChatThrottleLib",
        // keep in step with BLOCKED_NAMES in AddOns/Formalize_Addon/Sandbox.lua
        L"getmetatable", L"hooksecurefunc", L"securecall", L"issecure", L"CreateMacro", L"EditMacro",
        L"SetBinding", L"SetBindingClick", L"SetOverrideBinding", L"SetOverrideBindingClick", L"C_ChatInfo",
        L"BNSendWhisper", L"BNSendGameData", L"GuildRoster", L"InviteUnit",
    };
    static const wchar_t* const patterns[] = {L"://", L"www.", L".exe", L".dll", L"..\\", L"c:\\"};
    int line = 1;
    size_t i = 0, n = code.size();
    auto checkText = [&](const std::wstring& text, int atLine) -> std::wstring {
        std::wstring low = Lower(text);
        for (const wchar_t* p : patterns) {
            size_t f = low.find(p);
            if (f != std::wstring::npos) {
                int l = atLine;
                for (size_t k = 0; k < f; ++k) {
                    if (text[k] == L'\n') ++l;
                }
                return L"line " + std::to_wstring(l) + L" contains \"" + p +
                       L"\" (web addresses and file paths are blocked in custom code)";
            }
        }
        return L"";
    };
    auto longBracket = [&](size_t at, int& level) {   // at points to '['; returns true for [[ or [=[
        size_t k = at + 1;
        level = 0;
        while (k < n && code[k] == L'=') { ++level; ++k; }
        return k < n && code[k] == L'[';
    };
    auto skipLong = [&](size_t& k, int level, std::wstring* text) {   // k after the opening bracket
        std::wstring close = L"]" + std::wstring(static_cast<size_t>(level), L'=') + L"]";
        size_t e = code.find(close, k);
        if (e == std::wstring::npos) e = n;
        if (text) *text = code.substr(k, e - k);
        for (size_t q = k; q < e; ++q) {
            if (code[q] == L'\n') ++line;
        }
        k = std::min(n, e + close.size());
    };
    while (i < n) {
        wchar_t c = code[i];
        if (c == L'\n') { ++line; ++i; continue; }
        if (c == L'-' && i + 1 < n && code[i + 1] == L'-') {   // comment
            int level = 0;
            if (i + 2 < n && code[i + 2] == L'[' && longBracket(i + 2, level)) {
                size_t k = i + 4 + static_cast<size_t>(level);
                skipLong(k, level, nullptr);
                i = k;
            } else {
                while (i < n && code[i] != L'\n') ++i;
            }
            continue;
        }
        if (c == L'"' || c == L'\'') {   // short string
            int startLine = line;
            std::wstring text;
            size_t k = i + 1;
            while (k < n && code[k] != c && code[k] != L'\n') {
                if (code[k] == L'\\' && k + 1 < n) { text.push_back(code[k]); ++k; }
                text.push_back(code[k]);
                ++k;
            }
            i = k + 1;
            std::wstring why = checkText(text, startLine);
            if (!why.empty()) return why;
            continue;
        }
        int level = 0;
        if (c == L'[' && longBracket(i, level)) {   // long string
            int startLine = line;
            size_t k = i + 2 + static_cast<size_t>(level);
            std::wstring text;
            skipLong(k, level, &text);
            i = k;
            std::wstring why = checkText(text, startLine);
            if (!why.empty()) return why;
            continue;
        }
        if (std::iswalpha(c) || c == L'_') {
            size_t k = i;
            while (k < n && (std::iswalnum(code[k]) || code[k] == L'_')) ++k;
            std::wstring word = code.substr(i, k - i);
            std::wstring low = Lower(word);
            if (blocked.count(word) || low == L"http" || low == L"https") {
                return L"line " + std::to_wstring(line) + L" uses \"" + word + L"\", which is blocked in custom code";
            }
            i = k;
            continue;
        }
        // code outside strings: the path and address patterns are blocked there too
        if (c == L':' || c == L'.' || c == L'w' || c == L'W' || c == L'c' || c == L'C') {
            std::wstring why = checkText(code.substr(i, 4), line);
            if (!why.empty()) return why;
        }
        ++i;
    }
    return L"";
}

}  // namespace sx
