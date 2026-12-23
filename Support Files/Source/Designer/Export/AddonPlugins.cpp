// Addon plugins (see AddonPlugins.h).
#include "Export/AddonPlugins.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Upload/LocalScan.h"
#include "Upload/luascan.h"
#include "Upload/policy.h"
#include <set>
#include <windows.h>

namespace fz::exporter {

namespace {
const char* kHeader = "-- Formalize addon plugin (made by the Designer from Plugins\\Addon; changes are lost on the next Export)";

std::string SafeName(const std::string& s) {
    FZ_TRACE();
    std::string out;
    for (char c : s)
        if (std::isalnum((unsigned char)c) || c == '_' || c == '-') out += c;
        else if (c == ' ' || c == '.') out += '_';
    if (out.size() > 60) out.resize(60);
    return out.empty() ? "plugin" : out;
}

std::wstring ToLowerW(std::wstring s) {
    FZ_TRACE();
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

std::vector<std::string> Lines(const std::string& t) {
    FZ_TRACE();
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= t.size()) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        std::string l = t.substr(a, b - a);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        out.push_back(l);
        a = b + 1;
    }
    return out;
}
} // namespace

std::vector<PluginFile> UnpackFapi(const std::string& stem, const std::string& text) {
    FZ_TRACE();
    std::vector<PluginFile> out;
    PluginFile cur{ SafeName(stem) + ".lua", "" };
    bool any = false;
    for (const std::string& l : Lines(text)) {
        if (l.rfind("--@file ", 0) == 0) {
            if (any || !Trim(cur.code).empty()) out.push_back(cur);
            std::string n = Trim(l.substr(8));
            if (EndsWith(ToLower(n), ".lua")) n.resize(n.size() - 4);
            cur = { SafeName(n) + ".lua", "" };
            any = true;
            continue;
        }
        cur.code += l + "\n";
    }
    if (!Trim(cur.code).empty()) out.push_back(cur);
    return out;
}

std::string PluginLua(const std::string& plugin, const PluginFile& f) {
    FZ_TRACE();
    // a long bracket the code can't close early
    std::string eq;
    while (f.code.find("]" + eq + "]") != std::string::npos) eq += "=";
    auto quote = [](const std::string& s) {
        std::string q = "\"";
        for (char c : s) { if (c == '"' || c == '\\') q += '\\'; q += c; }
        return q + "\"";
    };
    return std::string(kHeader) + "\r\nFormalize.Sandbox.Plugin(" + quote(plugin) + ", " + quote(f.name) + ", [" + eq + "[\n" + f.code + "]" + eq + "])\r\n";
}

std::string TocWithoutPlugins(const std::string& toc) {
    FZ_TRACE();
    std::string out;
    for (const std::string& l : Lines(toc)) {
        if (l.rfind("Plugins\\", 0) == 0 || l.rfind("Plugins/", 0) == 0 || l == "# Formalize addon plugins") continue;
        out += l + "\n";
    }
    while (out.size() >= 2 && out[out.size() - 1] == '\n' && out[out.size() - 2] == '\n') out.pop_back();
    return out;
}

std::wstring InstallAddonPlugins(const std::wstring& addonDir, bool& changed) {
    FZ_TRACE();
    changed = false;
    std::wstring report;
    const upload::Policy* pol = upload::LocalPolicy();
    std::vector<std::pair<std::wstring, std::string>> files;   // Plugins\x.lua -> content
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(paths::Plugins(L"Addon"), L"*.fapi").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring file = fd.cFileName;
            const std::string stem = Narrow(paths::Stem(file));
            std::string text;
            if (!paths::ReadFile(paths::Join(paths::Plugins(L"Addon"), file), text)) { report += file + L": couldn't be read\n"; continue; }
            auto parts = UnpackFapi(stem, text);
            // the same blocked-name check as Custom Code, before anything of it is installed
            std::string problem;
            for (auto& p : parts) {
                upload::Report r;
                if (pol) upload::ScanLuaCode(p.code, pol->code, r, stem + "/" + p.name);
                else r.Add("NO_POLICY", upload::Severity::Policy, "the scan policy is missing");
                if (!r.Ok()) { problem = r.Findings()[0].code + ": " + r.Findings()[0].detail + " (" + p.name + ")"; break; }
            }
            if (parts.empty()) problem = "it has no code";
            if (!problem.empty()) { report += file + L": not installed, " + Widen(problem) + L"\n"; continue; }
            for (auto& p : parts) files.push_back({ L"Plugins\\" + Widen(SafeName(stem)) + L"__" + Widen(p.name), PluginLua(stem, p) });
            report += file + L": installed (" + std::to_wstring(parts.size()) + L" file" + (parts.size() == 1 ? L"" : L"s") + L")\n";
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // write what changed; remove our old files that are gone
    std::set<std::wstring> keep;
    if (!files.empty()) paths::EnsureDir(paths::Join(addonDir, L"Plugins"));
    for (auto& f : files) {
        keep.insert(ToLowerW(f.first));
        std::string have;
        const std::wstring path = paths::Join(addonDir, f.first);
        if (!paths::ReadFile(path, have) || have != f.second) { paths::WriteFileAtomic(path, f.second); changed = true; }
    }
    h = FindFirstFileW(paths::Join(addonDir, L"Plugins\\*.lua").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring rel = L"Plugins\\" + std::wstring(fd.cFileName);
            std::string have;
            paths::ReadFile(paths::Join(addonDir, rel), have);
            if (!keep.count(ToLowerW(rel)) && have.rfind(kHeader, 0) == 0) { DeleteFileW(paths::Join(addonDir, rel).c_str()); changed = true; }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // the .toc lists them after the addon's own files (so the plugin interface is there)
    const std::wstring tocPath = paths::Join(addonDir, L"Formalize_Addon.toc");
    std::string toc;
    if (paths::ReadFile(tocPath, toc)) {
        const bool crlf = toc.find("\r\n") != std::string::npos;
        std::string want = TocWithoutPlugins(toc);
        if (!files.empty()) {
            if (!want.empty() && want.back() != '\n') want += "\n";
            want += "# Formalize addon plugins\n";
            for (auto& f : files) want += Narrow(f.first) + "\n";
        }
        if (crlf) {
            std::string c;
            for (char ch : want) { if (ch == '\n') c += '\r'; c += ch; }
            want = c;
        }
        if (want != toc) { paths::WriteFileAtomic(tocPath, want); changed = true; }
    }
    return report;
}

} // namespace fz::exporter
