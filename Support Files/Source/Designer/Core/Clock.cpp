#include "Core/Clock.h"
#include "Core/Net.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <windows.h>

namespace fz::clock {

namespace {
constexpr long long kSlow = 10000;            // an answer that took longer says too little about now
constexpr long long kBack = 60000;            // the counter may run this much too fast between two answers
std::mutex g_lock;
Trusted g_clock;
bool g_test = false;                          // the self-tests set the time
std::string g_source;
HANDLE g_wake = nullptr;

long long Days(int y, int m, int d) {         // since 1970
    FZ_TRACE();
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = (int)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

DWORD WINAPI Work(void*) {
    long long wait = 0, slept = Slept();
    int misses = 0;
    for (;;) {
        // looked at every few seconds, so that waking up is noticed
        long long left = wait;
        while (left > 0) {
            if (WaitForSingleObject(g_wake, (DWORD)std::min(left, 3000ll)) == WAIT_OBJECT_0) break;
            left -= 3000;
            if (Slept() - slept > 2000) break;
        }
        slept = Slept();
        const bool ok = Sync();
        misses = ok ? 0 : misses + 1;
        wait = ok ? 15 * 60000 : std::min(60000, 5000 << std::min(4, misses - 1));
    }
}
} // namespace

bool Trusted::Learn(long long utc, long long asked, long long answered) {
    FZ_TRACE();
    if (utc < 1700000000 || answered < asked || answered - asked > kSlow) return false;
    // (the header has whole seconds and was written somewhere between asking and answering)
    const long long now = utc * 1000 + 500, at = asked + (answered - asked) / 2, base = now - at;
    if (synced_ && base < base_) {
        if (base_ - base > kBack) return false;   // an old answer out of some cache: time doesn't go back
        if (base_ - base < 1500) return true;     // the same time, as exact as this gets
    }
    if (synced_ && base - base_ < 1500 && base > base_) return true;
    base_ = base;
    synced_ = true;
    return true;
}

long long Trusted::Now(long long tick) {
    FZ_TRACE();
    if (!synced_) return -1;
    said_ = std::max(said_, base_ + tick);
    return said_ / 1000;
}

long long Ticks() { FZ_TRACE(); return (long long)GetTickCount64(); }

long long Slept() {
    FZ_TRACE();
    ULONGLONG awake = 0;
    return QueryUnbiasedInterruptTime(&awake) ? std::max(0ll, Ticks() - (long long)(awake / 10000)) : 0;   // (the two are read a moment apart)
}

bool Synced() { FZ_TRACE(); std::lock_guard<std::mutex> l(g_lock); return g_clock.Synced(); }
long long Seconds() { FZ_TRACE(); std::lock_guard<std::mutex> l(g_lock); return g_clock.Now(Ticks()); }
long long SecondsOrPc() { FZ_TRACE(); const long long s = Seconds(); return s >= 0 ? s : (long long)std::time(nullptr); }
std::string Utc() { FZ_TRACE(); return Iso(Seconds()); }

std::string Iso(long long utc) {
    FZ_TRACE();
    if (utc < 0) return "";
    const long long z = utc / 86400 + 719468, s = utc % 86400;   // the calendar, without the C library's clock
    const long long era = z / 146097;
    const int doe = (int)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    const int d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    char b[40];
    std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02dZ", (int)(yoe + era * 400 + (m <= 2)), m, d, (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
    return b;
}

long long Parse(const std::string& t) {
    FZ_TRACE();
    int d = 0, y = 0, h = 0, mi = 0, s = 0;
    char mon[4] = {}, zone[4] = {};
    const size_t from = t.find(", ");
    if (from == std::string::npos || std::sscanf(t.c_str() + from + 2, "%2d %3s %4d %2d:%2d:%2d %3s", &d, mon, &y, &h, &mi, &s, zone) != 7 || std::string(zone) != "GMT") return -1;
    static const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* at = std::strlen(mon) == 3 ? std::strstr(months, mon) : nullptr;
    if (!at || (at - months) % 3 || d < 1 || d > 31 || y < 1970 || h > 23 || mi > 59 || s > 60 || h < 0 || mi < 0 || s < 0) return -1;
    return Days(y, (int)(at - months) / 3 + 1, d) * 86400 + h * 3600 + mi * 60 + s;
}

void Heard(const std::string& date, const std::string& age, const std::string& cache, long long asked, long long answered) {
    FZ_TRACE();
    if (std::atoi(age.c_str()) > 0 || cache.find("HIT") != std::string::npos) return;   // kept from earlier
    const long long utc = Parse(date);
    std::lock_guard<std::mutex> l(g_lock);
    if (utc > 0 && !g_test) g_clock.Learn(utc, asked, answered);
}

bool Sync() {
    FZ_TRACE();
    {
        std::lock_guard<std::mutex> l(g_lock);
        if (g_test) return g_clock.Synced();
    }
    net::Request r;
    r.method = "HEAD";
    r.url = g_source.empty() ? "https://api.github.com/rate_limit" : g_source;   // (costs nothing of the hourly requests; any answer carries the time, a refusal too)
    r.headers = { { "Cache-Control", "no-cache" } };
    r.retries = 0;
    const long long asked = Ticks();
    const net::Response a = net::Send(r);
    const long long answered = Ticks();
    if (a.status == 0) return false;
    if (std::atoi(a.Header("age").c_str()) > 0 || a.Header("x-cache").find("HIT") != std::string::npos) return false;
    const long long utc = Parse(a.Header("date"));
    std::lock_guard<std::mutex> l(g_lock);
    return utc > 0 && g_clock.Learn(utc, asked, answered);
}

void Retry() { FZ_TRACE(); if (g_wake) SetEvent(g_wake); }

void Keep() {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_lock);
    if (g_test || g_wake) return;
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE t = CreateThread(nullptr, 0, Work, nullptr, 0, nullptr)) CloseHandle(t);
}

void SetForTest(long long utc) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_lock);
    g_test = true;
    g_clock = Trusted{};
    if (utc >= 0) { const long long t = Ticks(); g_clock.Learn(utc, t, t); }
}

void SetSourceForTest(const std::string& url) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_lock);
    g_source = url;
    g_test = false;
    g_clock = Trusted{};
}

} // namespace fz::clock
