#include "Core/NetCurl.h"
#include "Core/Clock.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace fz::net::curl {

namespace {

// (curl's own numbers: they never change, see curl/curl.h)
enum : int {
    kWriteData = 10001, kUrl = 10002, kErrorBuffer = 10010, kLowSpeed = 19, kLowTime = 20, kPostFields = 10015, kUserAgent = 10018, kHeaders = 10023,
    kHeaderData = 10029, kSslVersion = 32, kCustomRequest = 10036, kNoProgress = 43, kNoBody = 44, kPost = 47, kFollow = 52, kProgressData = 10057,
    kVerifyPeer = 64, kCaInfo = 10065, kMaxRedirects = 68, kVerifyHost = 81, kNoSignal = 99, kConnectMs = 156, kProtocols = 181, kRedirectTo = 182,
    kPostSize = 30120, kWriteTo = 20011, kHeaderTo = 20079, kProgressTo = 20219, kStatus = 0x200002
};
struct List;
struct Lib {
    int(__cdecl* start)(long) = nullptr;
    void*(__cdecl* init)() = nullptr;
    int(__cdecl* set)(void*, int, ...) = nullptr;
    int(__cdecl* perform)(void*) = nullptr;
    int(__cdecl* info)(void*, int, ...) = nullptr;
    void(__cdecl* cleanup)(void*) = nullptr;
    List*(__cdecl* append)(List*, const char*) = nullptr;
    void(__cdecl* freeList)(List*) = nullptr;
    const char*(__cdecl* error)(int) = nullptr;
    char*(__cdecl* version)() = nullptr;
    std::string certificates;
    std::wstring from;
    bool ready = false;
} g;

struct Job {
    const Request* r;
    Response out;
    bool tooBig = false, cancelled = false;
    unsigned long long began = 0;
};
size_t __cdecl OnBody(char* p, size_t size, size_t n, void* to) {
    Job& j = *(Job*)to;
    if ((long long)(j.out.body.size() + size * n) > j.r->maxBytes) { j.tooBig = true; return 0; }
    j.out.body.append(p, size * n);
    return size * n;
}
size_t __cdecl OnHeader(char* p, size_t size, size_t n, void* to) {
    Job& j = *(Job*)to;
    std::string line(p, size * n);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
    if (line.rfind("HTTP/", 0) == 0) { j.out.headers.clear(); return size * n; }   // (after a redirect: the last answer's count)
    const size_t c = line.find(':');
    if (c == std::string::npos) return size * n;
    std::string k = line.substr(0, c), v = line.substr(c + 1);
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
    while (!v.empty() && v[0] == ' ') v.erase(0, 1);
    j.out.headers.push_back({ k, v });
    return size * n;
}
int __cdecl OnProgress(void* to, long long total, long long now, long long upTotal, long long up) {
    Job& j = *(Job*)to;
    if (j.r->cancel && j.r->cancel->load()) { j.cancelled = true; return 1; }
    const double secs = (double)((unsigned long long)clock::Ticks() - j.began) / 1000.0;
    Progress p;
    if (j.r->onSent && upTotal > 0 && now == 0) { p.done = up; p.total = upTotal; p.bytesPerSecond = secs > 0 ? (double)up / secs : 0; j.r->onSent(p); }
    if (j.r->onProgress && now > 0) { p.done = now; p.total = total > 0 ? total : -1; p.bytesPerSecond = secs > 0 ? (double)now / secs : 0; j.r->onProgress(p); }
    return 0;
}

// A path for a library that only knows 8-bit names: the short one where the name has other letters.
std::string PathFor(const std::wstring& p) {
    FZ_TRACE();
    wchar_t s[MAX_PATH] = {};
    const bool plain = std::all_of(p.begin(), p.end(), [](wchar_t c) { return c < 128; });
    return Narrow(!plain && GetShortPathNameW(p.c_str(), s, MAX_PATH) ? std::wstring(s) : p);
}

} // namespace

bool Load(const std::wstring& dll, const std::wstring& certificates, std::string& why) {
    FZ_TRACE();
    g.certificates = PathFor(certificates);
    if (g.ready && (dll.empty() || dll == g.from)) return true;
    g.ready = false;
    HMODULE m = LoadLibraryExW(dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);   // (its own libraries lie beside it)
    if (!m) { why = "the library couldn't be loaded (error " + std::to_string(GetLastError()) + ")"; return false; }
    bool all = true;
    const auto get = [&](auto& f, const char* n) { f = (std::decay_t<decltype(f)>)(void*)GetProcAddress(m, n); if (!f) { all = false; why = std::string("the library has no ") + n; } };
    get(g.start, "curl_global_init");
    get(g.init, "curl_easy_init");
    get(g.set, "curl_easy_setopt");
    get(g.perform, "curl_easy_perform");
    get(g.info, "curl_easy_getinfo");
    get(g.cleanup, "curl_easy_cleanup");
    get(g.append, "curl_slist_append");
    get(g.freeList, "curl_slist_free_all");
    get(g.error, "curl_easy_strerror");
    get(g.version, "curl_version");
    if (!all) return false;
    if (g.start(3)) { why = "the library didn't start"; return false; }
    g.ready = true;
    g.from = dll;
    return true;
}

bool WindowsKind() { FZ_TRACE(); return Name().find(" Schannel") != std::string::npos; }   // (one in brackets is only a spare)

std::string Name() {
    FZ_TRACE();
    const std::string v = g.ready ? g.version() : "";
    size_t end = v.find(' ');
    if (end != std::string::npos) end = v.find(' ', end + 1);
    return v.substr(0, end);
}

Response Once(const Request& r) {
    FZ_TRACE();
    Job j;
    j.r = &r;
    void* h = g.ready ? g.init() : nullptr;
    if (!h) { j.out.error = "network: libcurl didn't start"; return j.out; }
    j.began = (unsigned long long)clock::Ticks();
    char error[512] = {};
    List* list = nullptr;
    for (auto& kv : r.headers) {
        if (kv.first.find_first_of("\r\n:") != std::string::npos || kv.second.find_first_of("\r\n") != std::string::npos) continue;
        list = g.append(list, (kv.first + ": " + kv.second).c_str());
    }
    list = g.append(list, "Expect:");
    g.set(h, kUrl, r.url.c_str());
    g.set(h, kErrorBuffer, error);
    g.set(h, kUserAgent, "Formalize-Designer/1");
    g.set(h, kHeaders, list);
    g.set(h, kNoSignal, 1L);
    g.set(h, kProtocols, 1L | 2L);      // http and https; from there only to https
    g.set(h, kRedirectTo, 2L);
    g.set(h, kFollow, 1L);
    g.set(h, kMaxRedirects, 8L);
    const bool secure = g.set(h, kSslVersion, 6L) == 0 && g.set(h, kVerifyPeer, 1L) == 0 && g.set(h, kVerifyHost, 2L) == 0 && g.set(h, kCaInfo, g.certificates.c_str()) == 0;
    g.set(h, kConnectMs, 15000L);
    g.set(h, kLowSpeed, 1L);
    g.set(h, kLowTime, 60L);
    g.set(h, kWriteTo, &OnBody);
    g.set(h, kWriteData, &j);
    g.set(h, kHeaderTo, &OnHeader);
    g.set(h, kHeaderData, &j);
    g.set(h, kNoProgress, 0L);
    g.set(h, kProgressTo, &OnProgress);
    g.set(h, kProgressData, &j);
    if (r.method == "HEAD") g.set(h, kNoBody, 1L);
    else if (r.method != "GET" || !r.body.empty()) {
        g.set(h, kPost, 1L);
        g.set(h, kPostSize, (long long)r.body.size());
        g.set(h, kPostFields, r.body.data());
        g.set(h, kCustomRequest, r.method.c_str());
    }
    const long long asked = clock::Ticks();
    const int rc = secure ? g.perform(h) : -1;
    long status = 0;
    g.info(h, kStatus, &status);
    g.freeList(list);
    g.cleanup(h);
    if (j.cancelled) j.out.error = "cancelled";
    else if (j.tooBig) j.out.error = "the reply is too big";
    else if (!secure) j.out.error = "network: this libcurl can't be held to TLS 1.2";
    else if (rc) j.out.error = std::string("connect: ") + (error[0] ? error : g.error(rc));
    else j.out.status = (int)status;
    if (!rc && r.url.rfind("https://api.github.com/", 0) == 0) clock::Heard(j.out.Header("date"), j.out.Header("age"), j.out.Header("x-cache"), asked, clock::Ticks());
    if (!rc && r.onProgress) { Progress p; p.done = p.total = (long long)j.out.body.size(); r.onProgress(p); }
    return j.out;
}

bool Proof(std::string& why) {
    FZ_TRACE();
    Request r;
    r.method = "HEAD";
    r.url = "https://api.github.com/rate_limit";
    const Response a = Once(r);
    if (a.status == 0) why = a.error;
    return a.status != 0;
}

} // namespace fz::net::curl
