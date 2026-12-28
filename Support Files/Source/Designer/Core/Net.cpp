// The network layer (see Net.h).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <wincrypt.h>
#include "Core/Net.h"
#include "Core/Clock.h"
#include "Core/NetCurl.h"
#include "Core/Text.h"
#include "Core/Tls.h"
#include "Core/Trace.h"
#include <algorithm>
#include <chrono>
#include <cctype>

namespace fz::net {

std::string Response::Header(const std::string& lowerName) const {
    FZ_TRACE();
    for (auto& h : headers) if (h.first == lowerName) return h.second;
    return "";
}

int WindowsVersion() {
    FZ_TRACE();
    using Get = LONG(WINAPI*)(OSVERSIONINFOW*);
    const Get get = (Get)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    OSVERSIONINFOW v{};
    v.dwOSVersionInfoSize = sizeof v;
    return !get || get(&v) ? 1000 : (int)(v.dwMajorVersion * 100 + v.dwMinorVersion);
}
namespace {
// Windows 7 and 8 know TLS 1.2 but don't use it unless told to; from 8.1 on Windows picks the best itself.
void Newest(HINTERNET session) {
    FZ_TRACE();
    if (WindowsVersion() >= 603) return;
    DWORD use = 0x80 | 0x200 | 0x800;   // (1.0, 1.1, 1.2)
    WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &use, sizeof use);
}
HINTERNET Session() {
    FZ_TRACE();
    HINTERNET s = WinHttpOpen(L"Formalize-Designer/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(L"Formalize-Designer/1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);   // (before 8.1)
    if (s) Newest(s);
    return s;
}


struct Handle {
    HINTERNET h = nullptr;
    explicit Handle(HINTERNET x) : h(x) {}
    ~Handle() { if (h) WinHttpCloseHandle(h); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

std::string LastError(const char* what) {
    FZ_TRACE();
    DWORD e = GetLastError();
    std::string why;
    switch (e) {
    case ERROR_WINHTTP_NAME_NOT_RESOLVED: why = "the address wasn't found (no internet?)"; break;
    case ERROR_WINHTTP_CANNOT_CONNECT: why = "couldn't connect"; break;
    case ERROR_WINHTTP_TIMEOUT: why = "it took too long"; break;
    case ERROR_WINHTTP_SECURE_FAILURE: why = "the secure connection failed"; break;
    case ERROR_WINHTTP_OPERATION_CANCELLED: why = "cancelled"; break;
    default: why = "error " + std::to_string(e); break;
    }
    if ((e == ERROR_WINHTTP_SECURE_FAILURE || e == ERROR_WINHTTP_CONNECTION_ERROR) && WindowsVersion() < 601)
        why += " - Windows XP and Vista don't have the encryption (TLS 1.2) that GitHub and the store ask for; everything on this PC works without it";
    return std::string(what) + ": " + why;
}

// Whether the certificate of an open connection is good for `host` at that time (seconds since 1970, UTC).
bool GoodAt(HINTERNET req, const std::wstring& host, long long utc) {
    FZ_TRACE();
    PCCERT_CONTEXT cert = nullptr;
    DWORD size = sizeof cert;
    if (utc < 0 || !WinHttpQueryOption(req, WINHTTP_OPTION_SERVER_CERT_CONTEXT, &cert, &size) || !cert) return false;
    const unsigned long long ft = ((unsigned long long)utc + 11644473600ull) * 10000000ull;
    FILETIME at{ (DWORD)ft, (DWORD)(ft >> 32) };
    char usage[] = szOID_PKIX_KP_SERVER_AUTH;
    LPSTR usages[] = { usage };
    CERT_CHAIN_PARA para{};
    para.cbSize = sizeof para;
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_OR;
    para.RequestedUsage.Usage.cUsageIdentifier = 1;
    para.RequestedUsage.Usage.rgpszUsageIdentifier = usages;
    PCCERT_CHAIN_CONTEXT chain = nullptr;
    bool good = false;
    if (CertGetCertificateChain(nullptr, cert, &at, cert->hCertStore, &para, 0, nullptr, &chain)) {
        SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl{};
        ssl.cbSize = sizeof ssl;
        ssl.dwAuthType = AUTHTYPE_SERVER;
        std::wstring name = host;
        ssl.pwszServerName = name.data();
        CERT_CHAIN_POLICY_PARA pp{};
        pp.cbSize = sizeof pp;
        pp.pvExtraPolicyPara = &ssl;
        CERT_CHAIN_POLICY_STATUS st{};
        st.cbSize = sizeof st;
        good = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &st) && st.dwError == 0;
        CertFreeCertificateChain(chain);
    }
    CertFreeCertificateContext(cert);
    return good;
}

const wchar_t kTimeHost[] = L"api.github.com";   // whose word on the time counts (Core/Clock.h)

std::string HeaderOf(HINTERNET req, const wchar_t* name) {
    FZ_TRACE();
    wchar_t v[256];
    DWORD n = sizeof v;
    return WinHttpQueryHeaders(req, WINHTTP_QUERY_CUSTOM, name, v, &n, WINHTTP_NO_HEADER_INDEX) ? Narrow(v) : "";
}

// Windows judges certificates by this PC's date. With a wrong date every secure connection fails, so the
// certificate is judged by the real time instead: an empty request first (nothing of the user's in it), whose
// certificate must be good for that server at GitHub's time. True: only this PC's date was the trouble.
bool OnlyTheDate(HINTERNET conn, const std::wstring& host, long long at = -1) {
    FZ_TRACE();
    Handle req(WinHttpOpenRequest(conn, L"HEAD", L"/", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    DWORD flags = SECURITY_FLAG_IGNORE_CERT_DATE_INVALID, stay = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!req.h || !WinHttpSetOption(req.h, WINHTTP_OPTION_SECURITY_FLAGS, &flags, sizeof flags)) return false;
    WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &stay, sizeof stay);
    if (!WinHttpSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(req.h, nullptr)) return false;
    long long now = at >= 0 ? at : clock::Seconds();
    if (now < 0 && _wcsicmp(host.c_str(), kTimeHost) == 0) now = clock::Parse(HeaderOf(req.h, L"Date"));   // (it says the time itself, and its certificate has to be good at that very time)
    return GoodAt(req.h, host, now);
}

// One try. Returns false only for a failure worth retrying (no answer at all).
Response Once(const Request& r, bool byRealTime = false) {
    FZ_TRACE();
    Response out;
    std::wstring url = Widen(r.url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    wchar_t extra[2048] = {};
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc) || (uc.nScheme != INTERNET_SCHEME_HTTPS && uc.nScheme != INTERNET_SCHEME_HTTP)) {
        out.error = "not a web address: " + r.url;
        return out;
    }
    Handle session(Session());
    if (!session.h) { out.error = LastError("network"); return out; }
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 30000);
    Handle conn(WinHttpConnect(session.h, host, uc.nPort, 0));
    if (!conn.h) { out.error = LastError("connect"); return out; }
    std::wstring object = std::wstring(path) + extra;
    if (object.empty()) object = L"/";
    Handle req(WinHttpOpenRequest(conn.h, Widen(r.method).c_str(), object.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0));
    if (!req.h) { out.error = LastError("request"); return out; }
    const bool secure = uc.nScheme == INTERNET_SCHEME_HTTPS;
    if (byRealTime) {
        DWORD flags = SECURITY_FLAG_IGNORE_CERT_DATE_INVALID, stay = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;   // (only this server was looked at)
        WinHttpSetOption(req.h, WINHTTP_OPTION_SECURITY_FLAGS, &flags, sizeof flags);
        WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &stay, sizeof stay);
    }
    // the certificate's dates are judged by this PC's clock, which may be wrong
    const auto wrongDate = [&] {
        const DWORD e = GetLastError();
        const bool may = secure && !byRealTime && (e == ERROR_WINHTTP_SECURE_FAILURE || e == ERROR_WINHTTP_SECURE_CERT_DATE_INVALID) && OnlyTheDate(conn.h, host);
        SetLastError(e);
        return may;
    };
    const long long asked = clock::Ticks();
    std::wstring hdrs;
    for (auto& h : r.headers) {
        // no line breaks may sneak into a header
        if (h.first.find_first_of("\r\n:") != std::string::npos || h.second.find_first_of("\r\n") != std::string::npos) continue;
        hdrs += Widen(h.first) + L": " + Widen(h.second) + L"\r\n";
    }
    // A long body goes up in pieces: the time limit is one piece's, not the whole file's, so a slow line only takes longer.
    constexpr size_t kPiece = 64 * 1024;
    const bool pieces = r.body.size() > kPiece;
    if (pieces) WinHttpSetTimeouts(req.h, 10000, 10000, 60000, 180000);   // (the server also takes a while to put a big file away)
    if (!WinHttpSendRequest(req.h, hdrs.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdrs.c_str(), hdrs.empty() ? 0 : (DWORD)-1L,
                            r.body.empty() || pieces ? WINHTTP_NO_REQUEST_DATA : (LPVOID)r.body.data(), pieces ? 0 : (DWORD)r.body.size(), (DWORD)r.body.size(), 0)) {
        if (wrongDate()) return Once(r, true);
        out.error = LastError("send");
        return out;
    }
    Progress up;
    up.total = (long long)r.body.size();
    const auto began = std::chrono::steady_clock::now();
    for (size_t at = 0; pieces && at < r.body.size();) {
        if (r.cancel && r.cancel->load()) { out.error = "cancelled"; return out; }
        DWORD put = 0;
        if (!WinHttpWriteData(req.h, r.body.data() + at, (DWORD)std::min(kPiece, r.body.size() - at), &put) || put == 0) { out.error = LastError("send"); return out; }
        at += put;
        up.done = (long long)at;
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        up.bytesPerSecond = secs > 0 ? (double)at / secs : 0;
        if (r.onSent) r.onSent(up);
    }
    if (!WinHttpReceiveResponse(req.h, nullptr)) {
        if (!pieces && wrongDate()) return Once(r, true);
        out.error = LastError("send");
        return out;
    }
    if (secure && _wcsicmp(host, kTimeHost) == 0)
        clock::Heard(HeaderOf(req.h, L"Date"), HeaderOf(req.h, L"Age"), HeaderOf(req.h, L"X-Cache"), asked, clock::Ticks());
    if (byRealTime && !GoodAt(req.h, host, clock::Seconds())) { out.error = "send: the secure connection failed"; return out; }
    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    out.status = (int)status;
    DWORD hlen = 0;
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &hlen, WINHTTP_NO_HEADER_INDEX);
    if (hlen) {
        std::wstring raw(hlen / sizeof(wchar_t) + 1, L'\0');
        if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, raw.data(), &hlen, WINHTTP_NO_HEADER_INDEX)) {
            for (const std::string& line : Split(Narrow(raw.c_str()), '\n')) {
                size_t c = line.find(':');
                if (c == std::string::npos) continue;
                std::string k = line.substr(0, c), v = line.substr(c + 1);
                std::transform(k.begin(), k.end(), k.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
                while (!v.empty() && (v[0] == ' ')) v.erase(0, 1);
                while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
                out.headers.push_back({ k, v });
            }
        }
    }
    Progress p;
    if (std::string cl = out.Header("content-length"); !cl.empty()) p.total = std::atoll(cl.c_str());
    if (p.total > r.maxBytes) { out.error = "the reply is too big"; return out; }
    auto t0 = std::chrono::steady_clock::now();
    for (;;) {
        if (r.cancel && r.cancel->load()) { out.error = "cancelled"; return out; }
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req.h, &avail)) { out.error = LastError("download"); return out; }
        if (avail == 0) break;
        std::string chunk(avail, '\0');
        DWORD got = 0;
        if (!WinHttpReadData(req.h, chunk.data(), avail, &got)) { out.error = LastError("download"); return out; }
        out.body.append(chunk.data(), got);
        if ((long long)out.body.size() > r.maxBytes) { out.error = "the reply is too big"; return out; }
        p.done = (long long)out.body.size();
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        p.bytesPerSecond = secs > 0 ? p.done / secs : 0;
        if (r.onProgress) r.onProgress(p);
    }
    if (r.onProgress) { p.total = p.total < 0 ? p.done : p.total; r.onProgress(p); }
    return out;
}

} // namespace

bool CertificateGood(const std::string& host, long long utc) {
    FZ_TRACE();
    Handle session(Session());
    if (!session.h) return false;
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 15000);
    Handle conn(WinHttpConnect(session.h, Widen(host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    return conn.h && utc >= 0 && OnlyTheDate(conn.h, Widen(host), utc);
}

bool WindowsProof(std::string& why) {
    FZ_TRACE();
    Request r;
    r.method = "HEAD";
    r.url = "https://api.github.com/rate_limit";   // (it takes nothing older than TLS 1.2)
    const Response a = Once(r);
    if (a.status == 0) why = a.error;
    return a.status != 0;
}

Response Send(const Request& r) {
    FZ_TRACE();
    Response res;
    if (r.url.rfind("https://", 0) == 0 && tls::Locked()) { res.error = "this needs TLS 1.2, which this Windows doesn't have"; return res; }
    const bool byCurl = r.url.rfind("https://", 0) == 0 && tls::ByCurl();
    int wait = std::max(1, r.firstWaitMs);
    for (int attempt = 0;; ++attempt) {
        res = byCurl ? curl::Once(r) : Once(r);
        res.attempts = attempt + 1;
        bool retry = (res.status == 429 || res.status >= 500 || (res.status == 0 && res.error != "cancelled" && res.error.rfind("not a web", 0) != 0));
        if (!retry || attempt >= r.retries) break;
        int ms = wait;
        if (std::string ra = res.Header("retry-after"); !ra.empty()) ms = std::min(120000, std::max(0, std::atoi(ra.c_str())) * 1000);
        for (int slept = 0; slept < ms; slept += 50) {
            if (r.cancel && r.cancel->load()) { res.error = "cancelled"; return res; }
            Sleep(50);
        }
        wait = std::min(60000, wait * 2);
    }
    if (res.error.empty() && !(res.status >= 200 && res.status < 300)) res.error = "the server answered " + std::to_string(res.status);
    return res;
}

Response Get(const std::string& url, std::atomic<bool>* cancel, std::function<void(const Progress&)> onProgress) {
    FZ_TRACE();
    Request r;
    r.url = url;
    r.cancel = cancel;
    r.onProgress = std::move(onProgress);
    return Send(r);
}

// ---------------------------------------------------------------- test server

TestServer::TestServer(Handler h) : h_(std::move(h)) {
    FZ_TRACE();
    WSADATA wd;
    WSAStartup(MAKEWORD(2, 2), &wd);
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = 0;
    if (s == INVALID_SOCKET || bind(s, (sockaddr*)&a, sizeof(a)) != 0 || listen(s, 8) != 0) { if (s != INVALID_SOCKET) closesocket(s); return; }
    int len = sizeof(a);
    getsockname(s, (sockaddr*)&a, &len);
    port_ = ntohs(a.sin_port);
    sock_ = (uintptr_t)s;
    thread_ = CreateThread(nullptr, 0, &TestServer::Run, this, 0, nullptr);
}

TestServer::~TestServer() { FZ_TRACE(); Stop(); }

void TestServer::Stop() {
    FZ_TRACE();
    if (stop_.exchange(true)) return;
    if (sock_ != ~(uintptr_t)0) closesocket((SOCKET)sock_);
    if (thread_) { WaitForSingleObject((HANDLE)thread_, 3000); CloseHandle((HANDLE)thread_); thread_ = nullptr; }
}

unsigned long __stdcall TestServer::Run(void* self) {
    FZ_TRACE();
    TestServer* t = (TestServer*)self;
    while (!t->stop_) {
        SOCKET c = accept((SOCKET)t->sock_, nullptr, nullptr);
        if (c == INVALID_SOCKET) break;
        std::string in;
        char buf[4096];
        size_t headEnd = std::string::npos, need = 0;
        for (;;) {
            int n = recv(c, buf, sizeof(buf), 0);
            if (n <= 0) break;
            in.append(buf, n);
            if (headEnd == std::string::npos && (headEnd = in.find("\r\n\r\n")) != std::string::npos) {
                std::string low = in.substr(0, headEnd);
                std::transform(low.begin(), low.end(), low.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
                size_t cl = low.find("content-length:");
                need = cl == std::string::npos ? 0 : (size_t)std::atoll(low.c_str() + cl + 15);
            }
            if (headEnd != std::string::npos && in.size() >= headEnd + 4 + need) break;
        }
        std::string method, path, body;
        if (headEnd != std::string::npos) {
            size_t sp1 = in.find(' '), sp2 = in.find(' ', sp1 + 1);
            method = in.substr(0, sp1);
            path = in.substr(sp1 + 1, sp2 - sp1 - 1);
            body = in.substr(headEnd + 4);
        }
        int status = 404;
        std::string reply;
        std::vector<std::pair<std::string, std::string>> hdrs;
        if (t->h_) t->h_(method, path, body, status, reply, hdrs);
        std::string out = "HTTP/1.1 " + std::to_string(status) + " X\r\nContent-Length: " + std::to_string(reply.size()) + "\r\nConnection: close\r\n";
        for (auto& h : hdrs) out += h.first + ": " + h.second + "\r\n";
        out += "\r\n" + reply;
        send(c, out.data(), (int)out.size(), 0);
        shutdown(c, SD_SEND);
        closesocket(c);
    }
    return 0;
}

} // namespace fz::net
