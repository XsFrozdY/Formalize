#include "Export/Faf.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <vector>
#include <windows.h>

namespace fz::faf {

namespace {

struct Item { std::string group, name, type, author; };   // group: UI, Widgets, Windows

std::wstring DesignsDir(const std::wstring& addon) { return paths::Join(addon, L"Slots\\designs"); }

std::vector<std::wstring> List(const std::wstring& dir, const wchar_t* pattern) {
    FZ_TRACE();
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, pattern).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do out.push_back(fd.cFileName); while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

// The design names the game has switched on, from every saved settings file in WTF.
std::set<std::string> ActiveDesigns(const std::wstring& wowRoot) {
    FZ_TRACE();
    std::set<std::string> on;
    if (wowRoot.empty()) return on;
    std::function<void(const std::wstring&, int)> walk = [&](const std::wstring& dir, int depth) {
        if (depth > 6) return;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring p = paths::Join(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) walk(p, depth + 1);
            } else if (_wcsicmp(n.c_str(), L"Formalize_Addon.lua") == 0) {
                std::string text;
                if (!paths::ReadFile(p, text)) continue;
                size_t at = text.find("[\"activeSet\"]");
                if (at == std::string::npos) continue;
                size_t open = text.find('{', at), close = open;
                int level = 0;
                for (size_t i = open; i < text.size(); ++i) {
                    if (text[i] == '{') ++level;
                    else if (text[i] == '}' && --level == 0) { close = i; break; }
                }
                std::string block = text.substr(open, close - open);
                const std::string key = "[\"Formalize_Addon:";
                for (size_t k = block.find(key); k != std::string::npos; k = block.find(key, k + 1)) {
                    size_t s = k + key.size(), e = block.find("\"]", s);
                    if (e == std::string::npos) break;
                    size_t eq = block.find_first_not_of(" \t=", e + 2);
                    if (eq != std::string::npos && block.compare(eq, 4, "true") == 0) on.insert(block.substr(s, e - s));
                }
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    };
    std::wstring wtf = paths::Join(wowRoot, L"WTF");
    if (paths::IsDir(wtf)) walk(wtf, 0);
    return on;
}

} // namespace

bool SaveItems(const Document& doc, const std::wstring& addonFolder, const std::wstring& safeName) {
    FZ_TRACE();
    std::string author = settings::Str("share.author", "");
    if (author.empty()) author = "Unknown";
    std::string out;
    doc.Walk([&](Node* n) {
        const char* group = n->level == Level::UI ? "UI" : n->level == Level::Window ? "Windows"
                          : n->level == Level::Widget ? "Widgets" : nullptr;
        if (!group) return;
        std::string type = n->level == Level::UI ? "UI" : (n->frameType.empty() ? LevelName(n->level) : n->frameType);
        out += std::string(group) + "|" + n->name + "|" + type + "|" + author + "\n";
    });
    return paths::WriteFileAtomic(paths::Join(DesignsDir(addonFolder), safeName + L".items"), out);
}

std::string Text(const std::wstring& addonFolder, const std::wstring& wowRoot) {
    FZ_TRACE();
    std::set<std::string> active = ActiveDesigns(wowRoot);
    std::map<std::string, std::vector<std::string>> avail, act;   // group -> lines
    for (const std::wstring& f : List(DesignsDir(addonFolder), L"*.items")) {
        std::string design = Narrow(f.substr(0, f.size() - 6));
        std::string text;
        if (!paths::ReadFile(paths::Join(DesignsDir(addonFolder), f), text)) continue;
        bool on = active.count(design) > 0;
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(pos, end - pos);
            pos = end + 1;
            std::vector<std::string> v;
            size_t a = 0;
            for (size_t b; (b = line.find('|', a)) != std::string::npos; a = b + 1) v.push_back(line.substr(a, b - a));
            v.push_back(line.substr(a));
            if (v.size() < 4) continue;
            // Each entry sits in exactly one place: Active when the game switched its design on.
            (on ? act : avail)[v[0]].push_back("* [" + v[1] + "] | " + v[2] + " | by " + v[3] + " | design " + design);
        }
    }
    auto section = [](const char* title, std::map<std::string, std::vector<std::string>>& m) {
        std::string s = std::string("# ") + title + "\n";
        for (const char* g : { "UI", "Widgets", "Windows" }) {
            s += std::string("## ") + g + "\n";
            if (m[g].empty()) s += "* None\n";
            for (auto& l : m[g]) s += l + "\n";
        }
        return s;
    };
    return "# Formalize Addon File: what is Available and what is Active. Written by Formalize Designer.\n\n" +
           section("Available", avail) + "\n" + section("Active", act);
}

bool Rebuild(const std::wstring& addonFolder, const std::wstring& wowRoot) {
    FZ_TRACE();
    return paths::WriteFileAtomic(paths::Join(addonFolder, L"Formalize.faf"), Text(addonFolder, wowRoot));
}

} // namespace fz::faf
