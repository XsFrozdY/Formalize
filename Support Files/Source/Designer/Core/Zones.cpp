#include "Core/Zones.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <map>
#include <mutex>
#include <windows.h>

namespace fz::zones {

namespace {
// The few of ICU's C functions this needs (UChar = wchar_t on Windows).
struct Icu {
    void* (__cdecl* calOpen)(const wchar_t*, int32_t, const char*, int, int*) = nullptr;
    void (__cdecl* calClose)(void*) = nullptr;
    void (__cdecl* calSet)(void*, double, int*) = nullptr;
    int32_t (__cdecl* calGet)(const void*, int, int*) = nullptr;
    void* (__cdecl* zonesOf)(int, const char*, const int32_t*, int*) = nullptr;
    const wchar_t* (__cdecl* next)(void*, int32_t*, int*) = nullptr;
    void (__cdecl* enumClose)(void*) = nullptr;
    int32_t (__cdecl* windowsId)(const wchar_t*, int32_t, wchar_t*, int32_t, int*) = nullptr;
    const char* const* (__cdecl* countries)() = nullptr;
    int32_t (__cdecl* countryName)(const char*, const char*, wchar_t*, int32_t, int*) = nullptr;
    const char* (__cdecl* iso3)(const char*) = nullptr;
    int32_t (__cdecl* likely)(const char*, char*, int32_t, int*) = nullptr;   // und_SE -> sv_Latn_SE
    bool ok = false;
};

const Icu& Lib() {
    FZ_TRACE();
    static const Icu lib = [] {
        Icu i;
        HMODULE a = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), b = a;
        if (!a) { b = LoadLibraryExW(L"icuuc.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); a = LoadLibraryExW(L"icuin.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); }
        if (!a || !b) return i;
        bool all = true;
        auto get = [&](auto& f, const char* name) {
            FARPROC p = GetProcAddress(a, name);
            if (!p) p = GetProcAddress(b, name);
            f = reinterpret_cast<std::decay_t<decltype(f)>>(reinterpret_cast<void*>(p));
            all = all && p;
        };
        get(i.calOpen, "ucal_open"); get(i.calClose, "ucal_close"); get(i.calSet, "ucal_setMillis"); get(i.calGet, "ucal_get");
        get(i.zonesOf, "ucal_openTimeZoneIDEnumeration"); get(i.next, "uenum_unext"); get(i.enumClose, "uenum_close");
        get(i.windowsId, "ucal_getWindowsTimeZoneID"); get(i.countries, "uloc_getISOCountries"); get(i.countryName, "uloc_getDisplayCountry"); get(i.iso3, "uloc_getISO3Country"); get(i.likely, "uloc_addLikelySubtags");
        i.ok = all;
        return i;
    }();
    return lib;
}

std::string Plain(const std::string& s) {   // small letters and digits only
    FZ_TRACE();
    std::string out;
    for (wchar_t c : Widen(s)) if (iswalnum(c)) out += Narrow(std::wstring(1, (wchar_t)towlower(c)));
    return out;
}
} // namespace

bool Ready() { FZ_TRACE(); return Lib().ok; }

const std::vector<Country>& Countries() {
    FZ_TRACE();
    static const std::vector<Country> all = [] {
        std::vector<Country> out;
        const Icu& u = Lib();
        if (!u.ok) return out;
        for (const char* const* c = u.countries(); c && *c; ++c) {
            wchar_t name[128];
            int e = 0;
            const int32_t n = u.countryName((std::string("und_") + *c).c_str(), "en", name, 127, &e);
            if (e > 0 || n <= 0 || Of(*c).empty()) continue;   // (uninhabited: no clock there)
            out.push_back({ *c, std::wstring(name, n) });
        }
        std::sort(out.begin(), out.end(), [](const Country& a, const Country& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
        return out;
    }();
    return all;
}

std::wstring NameOf(const std::string& code) { FZ_TRACE(); for (auto& c : Countries()) if (c.code == code) return c.name; return L""; }

std::string CountryFrom(const std::string& text) {
    FZ_TRACE();
    const std::string want = Plain(text);
    if (want.size() < 2) return "";
    static std::mutex lock;
    static std::map<std::string, std::string> known = { { "uk", "GB" }, { "england", "GB" }, { "scotland", "GB" }, { "wales", "GB" }, { "northernireland", "GB" }, { "greatbritain", "GB" },
        { "america", "US" }, { "unitedstatesofamerica", "US" }, { "holland", "NL" }, { "thenetherlands", "NL" }, { "czechrepublic", "CZ" }, { "turkey", "TR" }, { "korea", "KR" }, { "uae", "AE" } };
    std::lock_guard<std::mutex> l(lock);
    if (const auto k = known.find(want); k != known.end()) return k->second;
    const Icu& u = Lib();
    std::string found;
    for (auto& c : Countries()) {
        const std::string any = "und_" + c.code;
        if (want == Plain(c.code) || want == Plain(Narrow(c.name)) || want == Plain(u.iso3(any.c_str()))) { found = c.code; break; }
        // in its own language too: Sverige, Deutschland
        char local[64];
        wchar_t name[128];
        int e = 0;
        if (u.likely(any.c_str(), local, 63, &e) <= 0 || e > 0) continue;
        const int32_t n = u.countryName(local, local, name, 127, &e);
        if (e <= 0 && n > 0 && want == Plain(Narrow(std::wstring(name, n)))) { found = c.code; break; }
    }
    return known[want] = found;
}

std::vector<Zone> Of(const std::string& code) {
    FZ_TRACE();
    static std::mutex lock;
    static std::map<std::string, std::vector<Zone>> kept;
    std::lock_guard<std::mutex> l(lock);
    if (const auto k = kept.find(code); k != kept.end()) return k->second;
    std::vector<Zone> out;
    const Icu& u = Lib();
    if (!u.ok || code.size() != 2) return out;
    int e = 0;
    void* list = u.zonesOf(2 /* canonical places */, code.c_str(), nullptr, &e);
    std::map<std::wstring, std::wstring> best;   // Windows' name of the zone -> the place it is called after
    int32_t n = 0;
    while (list && e <= 0) {
        const wchar_t* id = u.next(list, &n, &e);
        if (!id || e > 0) break;
        const std::wstring place(id, n);
        wchar_t win[128];
        int we = 0;
        const int32_t wn = u.windowsId(place.c_str(), n, win, 127, &we);
        const std::wstring key = we <= 0 && wn > 0 ? std::wstring(win, wn) : place;
        std::wstring& b = best[key];
        // the well known place of each: the one Windows' own table names for this country
        if (b.empty()) b = place;
        static const wchar_t* known[] = { L"America/New_York", L"America/Chicago", L"America/Denver", L"America/Los_Angeles", L"America/Toronto", L"America/Winnipeg", L"America/Edmonton", L"America/Vancouver", L"America/Halifax",
                                          L"America/Sao_Paulo", L"America/Mexico_City", L"America/Argentina/Buenos_Aires", L"Europe/Berlin", L"Europe/Moscow", L"Australia/Sydney", L"Asia/Shanghai", L"Asia/Jakarta" };
        for (auto* k : known) if (place == k) b = place;
    }
    if (list) u.enumClose(list);
    for (auto& b : best) {
        std::wstring name = b.second.substr(b.second.find_last_of(L'/') + 1);
        std::replace(name.begin(), name.end(), L'_', L' ');
        out.push_back({ Narrow(b.second), name });
    }
    kept[code] = out;
    return out;
}

int Offset(const std::string& zone, long long utc, bool* summer) {
    FZ_TRACE();
    if (summer) *summer = false;
    const Icu& u = Lib();
    if (!u.ok || zone.empty()) return 0;
    static std::mutex lock;
    static std::map<std::string, void*> open;   // (opening one is slow; there are only ever a few)
    std::lock_guard<std::mutex> l(lock);
    void*& cal = open[zone];
    int e = 0;
    if (!cal) { const std::wstring id = Widen(zone); cal = u.calOpen(id.c_str(), (int32_t)id.size(), "en", 0, &e); }
    if (!cal || e > 0) return 0;
    u.calSet(cal, (double)utc * 1000.0, &e);
    const int base = u.calGet(cal, 15 /* zone offset */, &e), dst = u.calGet(cal, 16 /* daylight saving */, &e);
    if (e > 0) return 0;
    if (summer) *summer = dst != 0;
    return (base + dst) / 1000;
}

} // namespace fz::zones
