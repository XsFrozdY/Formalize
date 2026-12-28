// The network layer (checklist Part 6 "Prepare now"): everything online goes through here.
// Windows' WinHTTP; progress with speed, cancel, and automatic retries with growing waits when
// the server says "too many requests" (429) or is briefly down (5xx).
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace fz::net {

struct Progress {
    long long done = 0;        // bytes so far
    long long total = -1;      // -1 when the server didn't say
    double bytesPerSecond = 0;
    int Percent() const { return total > 0 ? (int)(done * 100 / total) : -1; }
};

struct Request {
    std::string method = "GET";
    std::string url;                                    // http:// or https:// only
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    int retries = 3;                                    // for 429 and 5xx
    int firstWaitMs = 1000;                             // doubles each retry (Retry-After wins)
    long long maxBytes = 64ll * 1024 * 1024;            // a reply larger than this is refused
    std::atomic<bool>* cancel = nullptr;                // set true from anywhere to stop
    std::function<void(const Progress&)> onProgress;
    std::function<void(const Progress&)> onSent;        // the same for `body` on its way up
};

struct Response {
    int status = 0;            // HTTP status; 0 = no answer
    std::string body;
    std::string error;         // why it failed, in words
    std::vector<std::pair<std::string, std::string>> headers;   // lower-case names
    int attempts = 0;
    bool Ok() const { return status >= 200 && status < 300 && error.empty(); }
    std::string Header(const std::string& lowerName) const;
};

int WindowsVersion();   // 502: XP (64-bit), 600: Vista, 601: 7, 602: 8, 603: 8.1, 1000: 10 and 11
bool WindowsProof(std::string& why);   // whether Windows itself connects to GitHub with TLS 1.2 (Core/Tls.h)
Response Send(const Request& r);
Response Get(const std::string& url, std::atomic<bool>* cancel = nullptr, std::function<void(const Progress&)> onProgress = {});

// Whether a server's certificate is good for it at that time (seconds since 1970, UTC), whatever this PC's date.
bool CertificateGood(const std::string& host, long long utc);

// For the self-test only: a tiny HTTP server on 127.0.0.1 that answers from a callback, one
// request per connection. Returns the port; Stop() ends it.
class TestServer {
public:
    using Handler = std::function<void(const std::string& method, const std::string& path, const std::string& body,
                                       int& status, std::string& reply, std::vector<std::pair<std::string, std::string>>& headers)>;
    explicit TestServer(Handler h);
    ~TestServer();
    int Port() const { return port_; }
    void Stop();
private:
    Handler h_;
    int port_ = 0;
    uintptr_t sock_ = ~(uintptr_t)0;
    std::atomic<bool> stop_{ false };
    void* thread_ = nullptr;
    static unsigned long __stdcall Run(void* self);
};

} // namespace fz::net
