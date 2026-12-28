#include "Core/Tls.h"
#include "Core/Net.h"
#include "Core/NetCurl.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace fz::tls {

namespace {

namespace fs = std::filesystem;
enum Way { kNot, kWindows, kCurl };
std::atomic<int> g_way{ -1 }, g_test{ 0 };   // -1: the remembered folder wasn't looked at yet
std::mutex g_lock;
const char* const kKey = "tls.folder";
const char* const kLibrary = "tls.library";

std::wstring LowerName(std::wstring s) { std::transform(s.begin(), s.end(), s.begin(), ::towlower); return s; }
bool Ends(const std::wstring& s, const wchar_t* e) { const size_t n = wcslen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }

// What a 64-bit library asks for; false when it isn't one.
bool Imports(const std::wstring& file, std::vector<std::string>& out) {
    FZ_TRACE();
    std::string b;
    if (!paths::ReadFile(file, b) || b.size() < 0x200 || b[0] != 'M' || b[1] != 'Z') return false;
    const auto at = [&b](size_t o, int n) { unsigned v = 0; for (int i = 0; i < n && o + (size_t)i < b.size(); ++i) v |= (unsigned)(unsigned char)b[o + (size_t)i] << (8 * i); return v; };
    const size_t pe = at(0x3C, 4);
    if (pe + 0x108 > b.size() || at(pe, 4) != 0x4550 || at(pe + 4, 2) != 0x8664 || at(pe + 24, 2) != 0x20B) return false;
    const unsigned sections = at(pe + 6, 2), table = at(pe + 24 + 112 + 8, 4);
    const size_t first = pe + 24 + at(pe + 20, 2);
    const auto file_of = [&](unsigned rva) -> size_t {
        for (unsigned i = 0; i < sections && i < 96; ++i) {
            const size_t s = first + i * 40;
            const unsigned va = at(s + 12, 4), size = std::max(at(s + 8, 4), at(s + 16, 4));
            if (rva >= va && rva < va + size) return (size_t)(rva - va) + at(s + 20, 4);
        }
        return 0;
    };
    size_t d = table ? file_of(table) : 0;
    for (int i = 0; d && i < 200 && d + 20 <= b.size(); ++i, d += 20) {
        const unsigned name = at(d + 12, 4);
        if (!name) break;
        std::string s;
        for (size_t p = file_of(name); p && p < b.size() && b[p] && s.size() < 120; ++p) s += b[p];
        if (!s.empty()) out.push_back(s);
    }
    return true;
}

std::wstring System() {
    FZ_TRACE();
    wchar_t s[MAX_PATH] = {};
    GetSystemDirectoryW(s, MAX_PATH);
    return s;
}

// The library and everything it was built with, down to Windows' own files.
void Needs(const std::wstring& file, std::set<std::wstring>& seen, std::vector<std::wstring>& missing) {
    FZ_TRACE();
    std::vector<std::string> in;
    if (!Imports(file, in)) { missing.push_back(paths::FileName(file) + L" (64-bit)"); return; }
    for (const std::string& n : in) {
        const std::wstring name = LowerName(Widen(n)), beside = paths::Join(paths::Parent(file), name);
        if (!seen.insert(name).second) continue;
        if (paths::Exists(beside)) { Needs(beside, seen, missing); continue; }
        if (paths::Exists(paths::Join(System(), name))) continue;
        // (Windows 8 and later have these without a file)
        if ((name.rfind(L"api-ms-", 0) == 0 || name.rfind(L"ext-ms-", 0) == 0) && net::WindowsVersion() >= 602) continue;
        missing.push_back(name);
    }
}

int Remembered() {
    FZ_TRACE();
    const std::wstring folder = Widen(settings::Str(kKey));
    if (folder.empty()) return kNot;
    const Found f = Scan(folder);
    std::string why;
    const std::wstring curl = Widen(settings::Str(kLibrary));
    if (std::find(f.curls.begin(), f.curls.end(), curl) != f.curls.end() && net::curl::Load(curl, f.certificates, why)) return kCurl;
    return f.windows ? kWindows : kNot;
}

int Now() {
    FZ_TRACE();
    if (g_way < 0) {
        std::lock_guard<std::mutex> l(g_lock);
        if (g_way < 0) g_way = Remembered();
    }
    return g_way;
}

} // namespace

bool Old() {
    static const bool old = net::WindowsVersion() < 601 || GetEnvironmentVariableW(L"FZ_NO_TLS", nullptr, 0) > 0;
    return g_test > 0 || old;
}
bool Locked() { return Old() && Now() == kNot; }
bool ByCurl() { return Old() && Now() == kCurl; }

void SetOldForTest(int old) {
    FZ_TRACE();
    g_test = old;
    g_way = old == 1 ? (int)kNot : -1;
}

Found Scan(const std::wstring& folder) {
    FZ_TRACE();
    Found out;
    std::map<std::wstring, std::vector<std::wstring>> have;
    int left = 20000;
    const auto look = [&](const std::wstring& dir, int deep) {
        std::error_code ec;
        fs::recursive_directory_iterator it(fs::path(dir), fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end && --left > 0; it.increment(ec)) {
            std::error_code e2;
            if (it->is_directory(e2)) { if (it.depth() >= deep) it.disable_recursion_pending(); continue; }
            const std::wstring n = LowerName(it->path().filename().wstring());
            if (Ends(n, L".dll") || Ends(n, L".crt") || Ends(n, L".pem")) have[n].push_back(it->path().wstring());
        }
    };
    wchar_t a[MAX_PATH] = {}, b[MAX_PATH] = {};
    GetFullPathNameW(folder.c_str(), MAX_PATH, a, nullptr);
    GetFullPathNameW(System().c_str(), MAX_PATH, b, nullptr);
    std::wstring at = LowerName(a);
    while (at.size() > 3 && at.back() == L'\\') at.pop_back();
    const std::wstring sys = LowerName(b);
    const bool system = at == sys || at + L"\\system32" == sys;
    look(system ? sys : at, system ? 0 : 3);
    // 1. libcurl
    std::vector<std::wstring> least;
    bool any = false;
    for (auto& kv : have) {
        if (kv.first.rfind(L"libcurl", 0) != 0 || !Ends(kv.first, L".dll")) continue;
        for (const std::wstring& f : kv.second) {
            std::set<std::wstring> seen;
            std::vector<std::wstring> missing;
            Needs(f, seen, missing);
            if (missing.empty()) out.curls.push_back(f);
            if (!any || missing.size() < least.size()) { out.curl = f; least = missing; any = true; }
        }
    }
    if (any) {
        out.missing = least;
        // its certificates: in the folder, or where they are beside a "bin" folder
        const std::wstring up = paths::Parent(paths::Parent(out.curl));
        for (const wchar_t* sub : { L"etc\\ssl", L"etc\\pki", L"ssl" }) if (const std::wstring d = paths::Join(up, sub); paths::IsDir(d)) look(d, 4);
        for (const wchar_t* n : { L"curl-ca-bundle.crt", L"ca-bundle.crt", L"cacert.pem", L"cert.pem" })
            if (const auto f = have.find(n); f != have.end() && out.certificates.empty()) out.certificates = f->second.front();
        if (out.certificates.empty()) { out.curls.clear(); out.missing.push_back(L"curl-ca-bundle.crt, ca-bundle.crt, cacert.pem or cert.pem"); }
    }
    // 2. Windows' own: it only ever uses the ones in its system folder
    if (system) {
        out.windows = true;
        for (const wchar_t* n : { L"schannel.dll", L"secur32.dll", L"crypt32.dll", L"winhttp.dll" })
            if (!have.count(n)) { out.windows = false; if (!any) out.missing.push_back(n); }
    }
    return out;
}

bool Unlock(const std::wstring& folder, std::wstring& say) {
    FZ_TRACE();
    const Found f = Scan(folder);
    if (f.curl.empty() && !f.windows) {
        say = L"TLS 1.2 wasn't found in that folder. It takes one of these:\n\n"
              L"\u2022 libcurl (a 64-bit libcurl*.dll) with the libraries that belong to it and its list of certificates (curl-ca-bundle.crt, ca-bundle.crt, cacert.pem or cert.pem)\n"
              L"\u2022 an updated Windows: its System32 folder, with schannel.dll, secur32.dll, crypt32.dll and winhttp.dll";
        return false;
    }
    std::string why;
    if (!f.curl.empty()) {
        if (!f.missing.empty()) {
            say = paths::FileName(f.curl) + L" is there, but these files are missing:\n";
            for (auto& m : f.missing) say += L"\n\u2022 " + m;
            if (!f.windows) return false;
        } else {
            // (one that brings its own encryption first; one that uses Windows' only helps where Windows has it)
            for (const bool own : { true, false }) for (const std::wstring& c : f.curls) {
                if (!net::curl::Load(c, f.certificates, why) || net::curl::WindowsKind() == own || !net::curl::Proof(why)) continue;
                settings::Set(kKey, Narrow(folder));
                settings::Set(kLibrary, Narrow(c));
                settings::Save();
                g_way = kCurl;
                say = L"TLS 1.2 works (" + Widen(net::curl::Name()) + L"). Everything online is unlocked.";
                return true;
            }
            say = L"All files are there, but no TLS 1.2 connection came about: " + Widen(why) + L".";
        }
        if (!f.windows) return false;
    }
    if (net::WindowsProof(why)) {
        settings::Set(kKey, Narrow(folder));
        settings::Save();
        g_way = kWindows;
        say = L"This Windows has TLS 1.2. Everything online is unlocked.";
        return true;
    }
    say = L"The files are there, but Windows can't connect with TLS 1.2: " + Widen(why) + L".";
    return false;
}

void Forget() {
    FZ_TRACE();
    settings::Set(kKey, "");
    settings::Save();
    g_way = kNot;
}

} // namespace fz::tls
