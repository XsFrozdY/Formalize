// The Designer's side of the store (see Client.h).
#include <windows.h>
#include <wincrypt.h>
#include "Store/Client.h"
#include "Store/Fetch.h"
#include "Data/UploadRules.h"
#include "Store/Signing.h"
#include <cstring>
#include "Core/Installed.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/Package.h"
#include "Store/Protocol.h"
#include "Store/Refresh.h"
#include "Upload/LocalScan.h"
#include "Upload/identity.h"
#include "Upload/ed25519.h"
#include "Upload/sha512.h"
#include "Upload/validate.h"
#include "Upload/zip.h"
#include <algorithm>
#include <ctime>
#include <mutex>
#include <thread>

namespace fz::store {

namespace {
const Config* g_test = nullptr;
std::recursive_mutex g_lock;   // the outbox file is shared by the UI and the sender

std::string Read(const std::wstring& p) { FZ_TRACE(); std::string s; paths::ReadFile(p, s); return s; }
long long Now() { FZ_TRACE(); return (long long)std::time(nullptr); }

std::string UrlEncode(const std::string& s) {
    FZ_TRACE();
    std::string o;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else { char b[4]; std::snprintf(b, sizeof(b), "%%%02X", c); o += b; }
    }
    return o;
}

net::Request Api(const std::string& method, const std::string& path, const std::string& body = "") {
    FZ_TRACE();
    net::Request r;
    r.method = method;
    r.url = GetConfig().apiBase + path;
    r.body = body;
    r.headers.push_back({ "Accept", "application/vnd.github+json" });
    r.headers.push_back({ "X-GitHub-Api-Version", "2022-11-28" });
    if (!body.empty()) r.headers.push_back({ "Content-Type", "application/json" });
    std::string t = Token();
    if (!t.empty()) r.headers.push_back({ "Authorization", "Bearer " + t });
    r.retries = 1;
    r.firstWaitMs = 200;
    return r;
}

// GitHub's "too many requests": 429, or 403 with no requests left.
bool RateLimited(const net::Response& r) {
    FZ_TRACE();
    return r.status == 429 || (r.status == 403 && (r.Header("x-ratelimit-remaining") == "0" || r.body.find("rate limit") != std::string::npos));
}

std::wstring TokenFile() { FZ_TRACE(); return paths::Support(L"Settings\\github.bin"); }
std::wstring OutboxFile() { FZ_TRACE(); return paths::Support(L"Outbox\\outbox.json"); }

bool Protect(const std::string& plain, std::string& out) {
    FZ_TRACE();
    DATA_BLOB in{ (DWORD)plain.size(), (BYTE*)plain.data() }, res{};
    if (!CryptProtectData(&in, L"Formalize GitHub sign-in", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &res)) return false;
    out.assign((const char*)res.pbData, res.cbData);
    LocalFree(res.pbData);
    return true;
}

bool Unprotect(const std::string& blob, std::string& out) {
    FZ_TRACE();
    DATA_BLOB in{ (DWORD)blob.size(), (BYTE*)blob.data() }, res{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &res)) return false;
    out.assign((const char*)res.pbData, res.cbData);
    SecureZeroMemory(res.pbData, res.cbData);
    LocalFree(res.pbData);
    return true;
}

// The token file holds "login\ntoken\nrefresh token\nwhen the token ends (unix seconds)", protected; the last
// two only when GitHub gave a sign-in that ends (it is renewed on its own, see Token()).
struct SignIn { std::string login, token, renew; long long ends = 0; };
std::mutex g_signIn;

bool SaveSignIn(const SignIn& s) {
    FZ_TRACE();
    std::string blob;
    if (!Protect(s.login + "\n" + s.token + (s.renew.empty() ? "" : "\n" + s.renew + "\n" + std::to_string(s.ends)), blob)) return false;
    paths::EnsureDir(paths::Support(L"Settings"));
    return paths::WriteFileAtomic(TokenFile(), blob);
}

bool LoadSignIn(SignIn& s) {
    FZ_TRACE();
    std::string plain;
    if (!Unprotect(Read(TokenFile()), plain)) return false;
    const std::vector<std::string> p = Split(plain, '\n');
    if (p.size() < 2) return false;
    s.login = p[0];
    s.token = p[1];
    if (p.size() > 3) { s.renew = p[2]; s.ends = std::atoll(p[3].c_str()); }
    return !s.login.empty() && !s.token.empty();
}

void ReadToken(const Json& j, SignIn& s) {
    FZ_TRACE();
    s.token = j.Get("access_token").Str();
    s.renew = j.Get("refresh_token").Str();
    s.ends = s.renew.empty() ? 0 : (long long)std::time(nullptr) + (long long)j.Get("expires_in").AsNumber(28800);
}
} // namespace

namespace { bool g_loaded = false; }
void ReadConfigAgain() { FZ_TRACE(); g_loaded = false; GetConfig(); }

const Config& GetConfig() {
    FZ_TRACE();
    if (g_test) return *g_test;
    static Config c;
    if (!g_loaded) {
        g_loaded = true;
        c = Config();
        Json j;
        if (Json::Parse(Read(paths::Support(L"Data\\store.json")), j) && j.IsObject()) {
            auto take = [&](const char* k, std::string& v) { if (j.Get(k).IsString() && !j.Get(k).Str().empty()) v = j.Get(k).Str(); };
            take("repo", c.repo); take("branch", c.branch); take("raw_base", c.rawBase); take("api_base", c.apiBase); take("web_base", c.webBase);
            c.clientId = j.Get("client_id").Str();
        }
    }
    return c;
}

void SetConfigForTest(const Config* c) { FZ_TRACE(); g_test = c; }

std::string FileUrl(const std::string& p) {
    FZ_TRACE();
    const Config& c = GetConfig();
    return c.rawBase + "/" + c.repo + "/" + c.branch + "/" + p;
}

// ------------------------------------------------------------------ the Designer's ID

bool DevState() {
    FZ_TRACE();
#if defined(FZ_USER_STATE) && FZ_USER_STATE
    return false;   // built with --user
#else
    return paths::Exists(paths::Support(L"Settings\\dev.state"));
#endif
}

void IdentityOnStart() {
    FZ_TRACE();
    if (DevState()) return;
    std::thread([] {
        upload::InstallIdentity id;
        std::string err;
        upload::LoadOrCreateIdentity("", id, err);   // made once; later starts only load it
        SecureZeroMemory(id.seed.data(), id.seed.size());
    }).detach();
}

// ------------------------------------------------------------------ reading

bool UpdatePolicy(const std::string& version) {
    FZ_TRACE();
    const upload::Policy* now = upload::LocalPolicy();
    if (version.empty() || !now || version == now->version) return false;
    // only a policy the store signed, built on the one this Designer shipped with (it only adds rules)
    upload::Bytes key;
    if (!sign::StoreKey(key)) return false;
    upload::Policy shipped;
    std::string shippedText, err;
    if (!paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), shippedText) || !upload::ParsePolicy(shippedText, shipped, err)) return false;
    if (version.rfind(shipped.version + "+", 0) != 0) return false;
    net::Response p = net::Get(FileUrl("store/policy.json")), s = net::Get(FileUrl("store/policy.sig"));
    if (!p.Ok() || !s.Ok()) return false;
    std::string sig = s.body;
    while (!sig.empty() && (sig.back() == '\n' || sig.back() == '\r' || sig.back() == ' ')) sig.pop_back();
    const std::string sha = upload::Sha512Hex(upload::Bytes(p.body.begin(), p.body.end()));
    upload::Policy live;
    if (!sign::VerifyHex(key, PolicyMessage(sha), sig) || !upload::ParsePolicy(p.body, live, err) || live.version != version) return false;
    paths::EnsureDir(paths::Support(L"Settings"));
    if (!paths::WriteFileAtomic(paths::Support(L"Settings\\store_policy.json"), p.body)) return false;
    upload::ReloadLocalPolicy();
    return true;
}

bool FetchIndex(std::vector<Entry>& out, std::string& error, std::atomic<bool>* cancel, std::vector<std::string>* verified) {
    FZ_TRACE();
    out.clear();
    net::Response r = net::Get(FileUrl("store/index.json"), cancel);
    if (!r.Ok()) { error = r.status == 404 ? "The store isn't open yet." : "The store couldn't be reached: " + r.error; return false; }
    Json j;
    if (!Json::Parse(r.body, j) || j.Get("format").Str() != "formalize-store-index-1") { error = "The store's index isn't readable."; return false; }
    UpdatePolicy(j.Get("policy_version").Str());
    if (verified) { verified->clear(); for (auto& l : j.Get("verified").Items()) verified->push_back(l.Str()); }
    for (auto& e : j.Get("entries").Items()) {
        Entry x;
        x.id = e.Get("id").Str(); x.name = e.Get("name").Str(); x.author = e.Get("author").Str(); x.section = e.Get("section").Str(); x.login = e.Get("login").Str();
        x.designerId = e.Get("designer_id").Str(); x.description = e.Get("description").Str(); x.created = e.Get("created").Str();
        x.updated = e.Get("updated").Str(); x.sha512 = e.Get("sha512").Str(); x.package = e.Get("package").Str(); x.preview = e.Get("preview").Str();
        x.version = e.Get("version").AsInt(1); x.likes = e.Get("likes").AsInt(); x.dislikes = e.Get("dislikes").AsInt(); x.comments = e.Get("comments").AsInt();
        x.bytes = (long long)e.Get("bytes").AsNumber(); x.downloads = (long long)e.Get("downloads").AsNumber(); x.views = (long long)e.Get("views").AsNumber();
        if (x.author.empty()) x.author = x.login;
        x.verified = e.Get("verified").AsBool(false);
        x.storeMade = e.Get("store_made").AsBool(false);
        for (auto& f : e.Get("made_from").Items()) x.madeFrom.push_back(f.Str());
        for (auto& c : e.Get("components").Items()) {
            Entry::Component k;
            k.id = c.Get("id").Str(); k.name = c.Get("name").Str(); k.kind = c.Get("kind").Str(); k.in = c.Get("in").Str();
            if (!k.id.empty()) x.components.push_back(k);
        }
        for (auto& f : e.Get("frames").Items()) if (!f.Get("id").Str().empty()) x.frames.push_back({ f.Get("id").Str(), f.Get("name").Str(), f.Get("type").Str() });
        // only plain store paths
        auto safe = [](const std::string& p) { return p.rfind("store/entries/", 0) == 0 && p.find("..") == std::string::npos && p.find('\\') == std::string::npos; };
        if (x.id.empty() || !safe(x.package)) continue;
        if (!safe(x.preview)) x.preview.clear();
        out.push_back(x);
    }
    return true;
}

bool Download(const Entry& e, std::string& error, std::function<void(const net::Progress&)> progress, std::atomic<bool>* cancel) {
    FZ_TRACE();
    for (char c : e.id) if (!std::isalnum((unsigned char)c) && c != '-') { error = "a bad entry name"; return false; }
    std::string got, whyNot;
    if (!GetFile(FileUrl(e.package), e.bytes, 64ll * 1024 * 1024, got, whyNot, progress, cancel)) { error = "The download failed: " + whyNot; return false; }
    upload::Bytes zip(got.begin(), got.end());
    if (upload::Sha512Hex(zip) != e.sha512) { error = "The download isn't the package the store lists; it was not installed."; return false; }
    const upload::Policy* pol = upload::LocalPolicy();
    if (!pol) { error = "The local checks aren't available."; return false; }
    // The store's signature (0.10): once the store's key ships, nothing unsigned is installed.
    upload::Bytes storeKey;
    const bool keyed = sign::StoreKey(storeKey);
    Json sig;
    if (keyed) {
        std::string why;
        if (!FetchJson("store/entries/" + e.id + "/signature.json", sig, why) || !sign::CheckEntry(sig, storeKey, e.id, e.sha512, why)) {
            error = "The store's signature didn't check (" + why + "); it was not installed.";
            return false;
        }
    }
    // Plugins: each must carry the store's signature; native ones (Windows code) can't be checked
    // like the rest, so the local checks see the package without them.
    std::vector<std::pair<std::string, upload::Bytes>> plugins, rest;
    {
        std::vector<upload::ZipEntry> all;
        upload::Report r0;
        upload::PackPolicy any;
        any.maxEntries = 64; any.maxEntryBytes = 64u << 20; any.maxTotalBytes = 128u << 20; any.maxRatio = 1000; any.maxNameChars = 255;
        if (upload::ReadZipDirectory(zip, any, all, r0)) {
            for (auto& z : all) {
                upload::Bytes b;
                if (!upload::ExtractZipEntry(zip, z, b, r0)) continue;
                std::string n = ToLower(z.name);
                auto ends = [&](const char* x) { size_t k = std::strlen(x); return n.size() >= k && n.compare(n.size() - k, k, x) == 0; };
                if (ends(".fdpi") || ends(".fbpi") || ends(".fapi")) plugins.push_back({ z.name, b });
                if (!ends(".fdpi") && !ends(".fbpi")) rest.push_back({ z.name, b });
            }
        }
    }
    for (auto& p : plugins) {
        const std::string h = upload::Sha512Hex(p.second);
        const Json& ps = sig.Get("plugins").Get(p.first);
        if (!keyed || ps.Get("sha512").Str() != h || !sign::VerifyHex(storeKey, sign::PluginMessage(e.id, p.first, h), ps.Get("sig").Str())) {
            error = "The plugin " + p.first + " doesn't carry the store's signature; nothing was installed.";
            return false;
        }
    }
    upload::ValidationResult v = upload::ValidateUpload(plugins.empty() ? zip : upload::WriteStoredZip(rest), *pol);
    if (!v.Accepted()) { error = "The package didn't pass the local checks: " + (v.report.Findings().empty() ? std::string("?") : v.report.Findings()[0].code); return false; }
    std::vector<upload::ZipEntry> entries;
    upload::Report rep;
    if (!upload::ReadZipDirectory(v.canonical, pol->pack, entries, rep)) { error = "The package couldn't be opened."; return false; }
    const std::wstring dir = paths::Support(L"Downloads\\" + Widen(e.id));
    paths::EnsureDir(dir);
    for (auto& z : entries) {
        upload::Bytes b;
        if (!upload::ExtractZipEntry(v.canonical, z, b, rep)) continue;
        if (z.name.find('/') != std::string::npos || z.name.find('\\') != std::string::npos || z.name.find("..") != std::string::npos) continue;
        std::string text(b.begin(), b.end());
        // Addition.md: the Designer fills in what it supplies itself (Action Text wording)
        if (EndsWith(ToLower(z.name), ".fpf")) rules::RefillFile(text);
        paths::WriteFileAtomic(paths::Join(dir, Widen(z.name)), text);
    }
    // signed plugins go where the Designer (and the addon export) look for them
    for (auto& p : plugins) {
        if (p.first.find('/') != std::string::npos || p.first.find('\\') != std::string::npos || p.first.find("..") != std::string::npos) continue;
        std::string n = ToLower(p.first);
        const wchar_t* where = n.size() > 5 && n.substr(n.size() - 5) == ".fapi" ? L"Addon" : n.substr(n.size() - 5) == ".fdpi" ? L"Designer" : L"Bridge";
        paths::EnsureDir(paths::Plugins(where));
        paths::WriteFileAtomic(paths::Join(paths::Plugins(where), Widen(p.first)), std::string(p.second.begin(), p.second.end()));
        paths::WriteFileAtomic(paths::Join(dir, Widen(p.first)), std::string(p.second.begin(), p.second.end()));
    }
    if (keyed) paths::WriteFileAtomic(paths::Join(dir, L"signature.json"), sig.Dump(true) + "\n");
    else DeleteFileW(paths::Join(dir, L"signature.json").c_str());
    installed::Item x;
    x.kind = "store"; x.id = e.id; x.name = e.name; x.section = e.section; x.version = std::to_string(e.version); x.sha512 = e.sha512;
    x.folder = Narrow(dir);
    installed::Put(x);
    return true;
}

bool FetchJson(const std::string& p, Json& out, std::string& error) {
    FZ_TRACE();
    if (p.find("..") != std::string::npos || p.find('\\') != std::string::npos) { error = "a bad store path"; return false; }
    net::Request r;
    r.url = FileUrl(p);
    r.maxBytes = 8 * 1024 * 1024;
    r.retries = 1;
    net::Response res = net::Send(r);
    if (res.status == 404) { out = Json::Object(); return true; }   // not there yet: empty
    if (!res.Ok()) { error = res.error; return false; }
    if (!Json::Parse(res.body, out)) { error = "not readable"; return false; }
    return true;
}

std::vector<Installed> InstalledList() {
    FZ_TRACE();
    std::vector<Installed> out;
    for (auto& x : installed::List("store")) out.push_back({ x.id, x.name, x.section, x.sha512, x.folder, std::atoi(x.version.c_str()) });
    return out;
}

bool RemoveInstalled(const std::string& id) {
    FZ_TRACE();
    if (!installed::Remove("store", id)) return false;
    const std::wstring dir = paths::Support(L"Downloads\\" + Widen(id));
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(paths::Join(dir, fd.cFileName).c_str()); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
    return true;
}

// ------------------------------------------------------------------ signing in

bool StartLogin(DeviceCode& out, std::string& error, const std::string& scope) {
    FZ_TRACE();
    const Config& c = GetConfig();
    if (c.clientId.empty()) { error = "Signing in to the store isn't set up yet (no GitHub app in store.json)."; return false; }
    net::Request r;
    r.method = "POST";
    r.url = c.webBase + "/login/device/code";
    r.body = "client_id=" + UrlEncode(c.clientId) + "&scope=" + UrlEncode(scope);
    r.headers = { { "Accept", "application/json" }, { "Content-Type", "application/x-www-form-urlencoded" } };
    net::Response res = net::Send(r);
    Json j;
    if (!res.Ok() || !Json::Parse(res.body, j) || j.Get("device_code").Str().empty()) { error = "GitHub didn't answer: " + res.error; return false; }
    out.deviceCode = j.Get("device_code").Str();
    out.userCode = j.Get("user_code").Str();
    out.verificationUri = j.Get("verification_uri").Str();
    out.interval = std::max(1, j.Get("interval").AsInt(5));
    out.expiresIn = j.Get("expires_in").AsInt(900);
    return true;
}

bool PollLogin(const DeviceCode& dc, std::string& login, std::string& error) {
    FZ_TRACE();
    const Config& c = GetConfig();
    net::Request r;
    r.method = "POST";
    r.url = c.webBase + "/login/oauth/access_token";
    r.body = "client_id=" + UrlEncode(c.clientId) + "&device_code=" + UrlEncode(dc.deviceCode) + "&grant_type=" + UrlEncode("urn:ietf:params:oauth:grant-type:device_code");
    r.headers = { { "Accept", "application/json" }, { "Content-Type", "application/x-www-form-urlencoded" } };
    net::Response res = net::Send(r);
    Json j;
    if (!res.Ok() || !Json::Parse(res.body, j)) { error = "GitHub didn't answer: " + res.error; return false; }
    std::string e = j.Get("error").Str();
    if (e == "authorization_pending" || e == "slow_down") { error = "pending"; return false; }
    if (!e.empty()) { error = e == "expired_token" ? "The code ran out; start again." : e == "access_denied" ? "Signing in was cancelled on GitHub." : e; return false; }
    SignIn s;
    ReadToken(j, s);
    if (s.token.empty()) { error = "GitHub gave no sign-in."; return false; }
    // who is it (only the login name is kept)
    net::Request u;
    u.url = c.apiBase + "/user";
    u.headers = { { "Accept", "application/vnd.github+json" }, { "Authorization", "Bearer " + s.token } };
    net::Response ur = net::Send(u);
    Json uj;
    if (!ur.Ok() || !Json::Parse(ur.body, uj) || uj.Get("login").Str().empty()) { error = "GitHub didn't say who you are."; return false; }
    s.login = uj.Get("login").Str();
    std::lock_guard<std::mutex> l(g_signIn);
    if (!SaveSignIn(s)) { error = "Windows couldn't protect the sign-in."; return false; }
    login = s.login;
    return true;
}

std::string SignedInAs() { FZ_TRACE(); SignIn s; return LoadSignIn(s) ? s.login : ""; }

std::string Token() {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_signIn);   // (a refresh token works once: never two renewals at a time)
    SignIn s;
    if (!LoadSignIn(s)) return "";
    if (s.renew.empty() || (long long)std::time(nullptr) < s.ends - 300) return s.token;
    const Config& c = GetConfig();
    net::Request r;
    r.method = "POST";
    r.url = c.webBase + "/login/oauth/access_token";
    r.body = "client_id=" + UrlEncode(c.clientId) + "&grant_type=refresh_token&refresh_token=" + UrlEncode(s.renew);
    r.headers = { { "Accept", "application/json" }, { "Content-Type", "application/x-www-form-urlencoded" } };
    r.retries = 1;
    const net::Response res = net::Send(r);
    Json j;
    if (!res.Ok() || !Json::Parse(res.body, j)) return s.token;   // GitHub isn't there: try again next time
    if (!j.Get("error").Str().empty()) { DeleteFileW(TokenFile().c_str()); return ""; }   // over: sign in again
    ReadToken(j, s);
    if (s.token.empty()) return "";
    SaveSignIn(s);
    return s.token;
}
void SignOut() { FZ_TRACE(); DeleteFileW(TokenFile().c_str()); }

// ------------------------------------------------------------------ the outbox

namespace {
std::vector<OutboxItem> LoadOutbox() {
    FZ_TRACE();
    std::vector<OutboxItem> out;
    Json j;
    if (!Json::Parse(Read(OutboxFile()), j) || !j.IsArray()) return out;
    for (auto& x : j.Items()) {
        OutboxItem o;
        o.id = x.Get("id").Str(); o.kind = x.Get("kind").Str(); o.packageFolder = x.Get("package").Str(); o.state = x.Get("state").Str("waiting");
        o.issue = x.Get("issue").AsInt(); o.attempts = x.Get("attempts").AsInt(); o.nextTry = (long long)x.Get("next_try").AsNumber(); o.note = x.Get("note").Str();
        for (auto& f : x.Get("fields").Members()) o.fields[f.first] = f.second.Str();
        out.push_back(o);
    }
    return out;
}

void SaveOutbox(const std::vector<OutboxItem>& items) {
    FZ_TRACE();
    Json j = Json::Array();
    for (auto& o : items) {
        Json x = Json::Object();
        x.Set("id", o.id); x.Set("kind", o.kind); x.Set("package", o.packageFolder); x.Set("state", o.state); x.Set("issue", o.issue);
        x.Set("attempts", o.attempts); x.Set("next_try", (double)o.nextTry); x.Set("note", o.note);
        Json f = Json::Object();
        for (auto& kv : o.fields) f.Set(kv.first, kv.second);
        x.Set("fields", f);
        j.Push(x);
    }
    paths::EnsureDir(paths::Support(L"Outbox"));
    paths::WriteFileAtomic(OutboxFile(), j.Dump(true));
}

// Sends one item; "" when sent, "wait" when rate limited, otherwise the error.
std::string SendOne(OutboxItem& o) {
    FZ_TRACE();
    if (SignedInAs().empty()) return "sign in to the store first";
    upload::InstallIdentity me;
    std::string err;
    if (!upload::LoadOrCreateIdentity("", me, err)) return "no Designer identity: " + err;
    Action a;
    a.kind = o.kind;
    a.fields = o.fields;
    a.fields.erase("queued");
    a.fields.erase("by");
    if (o.kind == "upload" || o.kind == "update") {
        upload::Bytes zip = ZipPackage(Widen(o.packageFolder));
        if (zip.empty()) return "the package folder has no design.fpf";
        // the package goes into a secret gist of the user's own account; the issue names it
        Json files = Json::Object(), f = Json::Object(), g = Json::Object();
        f.Set("content", Base64(zip));
        files.Set("package.zip.b64", f);
        g.Set("description", "Formalize store package: " + (o.fields.count("name") ? o.fields.at("name") : o.fields["entry"]));
        g.Set("public", false);
        g.Set("files", files);
        net::Response gr = net::Send(Api("POST", "/gists", g.Dump(false)));
        if (RateLimited(gr)) return "wait";
        Json gj;
        if (!gr.Ok() || !Json::Parse(gr.body, gj) || gj.Get("id").Str().empty()) return "the package couldn't be put on GitHub: " + gr.error;
        a.fields["gist"] = gj.Get("id").Str();
        a.fields["sha512"] = upload::Sha512Hex(zip);
        a.fields["bytes"] = std::to_string(zip.size());
    }
    if (!Sign(me, a, err)) return err;
    Json issue = Json::Object();
    issue.Set("title", IssueTitle(a));
    issue.Set("body", IssueBody(a));
    net::Response ir = net::Send(Api("POST", "/repos/" + GetConfig().repo + "/issues", issue.Dump(false)));
    if (RateLimited(ir)) return "wait";
    Json ij;
    if (!ir.Ok() || !Json::Parse(ir.body, ij) || ij.Get("number").AsInt() <= 0) return "the request couldn't be sent: " + ir.error;
    o.issue = ij.Get("number").AsInt();
    o.fields = a.fields;
    return "";
}
} // namespace

std::vector<OutboxItem> Outbox() { FZ_TRACE(); std::lock_guard<std::recursive_mutex> l(g_lock); return LoadOutbox(); }

std::string Queue(const OutboxItem& item) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    auto items = LoadOutbox();
    OutboxItem o = item;
    uint8_t r[6];
    upload::SecureRandom(r, 6);
    o.id = upload::Hex(r, 6);
    o.state = "waiting";
    o.nextTry = 0;
    if (o.kind == "view" || o.kind == "download") {
        // one count per entry is enough: a second view of the same entry isn't queued
        for (auto& x : items) if (x.kind == o.kind && x.fields["entry"] == o.fields["entry"]) return x.id;
        o.fields["queued"] = std::to_string(Now());
    }
    if (o.kind == "visit") {
        // one visit an account waits at a time and collects: the day, and the News opened
        if (o.fields["by"].empty()) o.fields["by"] = SignedInAs();
        for (auto& x : items) {
            if (x.kind != "visit" || x.state != "waiting" || x.fields["by"] != o.fields["by"]) continue;
            if (!o.fields["day"].empty()) x.fields["day"] = o.fields["day"];
            if (!o.fields["posts"].empty()) x.fields["posts"] += (x.fields["posts"].empty() ? "" : ",") + o.fields["posts"];
            SaveOutbox(items);
            return x.id;
        }
        o.fields["queued"] = std::to_string(Now());
    }
    items.push_back(o);
    SaveOutbox(items);
    return o.id;
}

int SendDue(std::string& log, bool visitsNow) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    auto items = LoadOutbox();
    int sent = 0;
    // Small actions of the same kind are bundled: every due like goes out in one issue; views and
    // downloads wait until there are 10, or the oldest is a day old, then go out together.
    // A visit goes out with its day; News opened later waits two minutes, so several posts make one request.
    // It belongs to the account that opened them.
    for (auto& o : items) {
        if (o.kind != "visit" || o.state != "waiting") continue;
        const std::string by = o.fields.count("by") ? o.fields["by"] : "";
        const bool full = !o.fields["day"].empty() || Split(o.fields["posts"], ',').size() >= 20;
        if ((!by.empty() && by != SignedInAs()) || (!visitsNow && !full && Now() - std::atoll(o.fields["queued"].c_str()) < 120)) o.state = "holding";
    }
    for (const char* kind : { "like", "dislike", "view", "download" }) {
        const std::string k = kind;
        const bool vote = k == "like" || k == "dislike";
        if (!vote) {
            int waiting = 0;
            long long oldest = Now();
            for (auto& o : items)
                if (o.kind == k && o.state == "waiting") { ++waiting; oldest = std::min(oldest, std::atoll(o.fields["queued"].c_str())); }
            bool due = waiting >= 10 || (waiting > 0 && Now() - oldest >= 24 * 3600);
            if (!due) {
                for (auto& o : items) if (o.kind == k && o.state == "waiting") o.state = "holding";
            }
        }
        OutboxItem* first = nullptr;
        std::string list;
        int count = 0;
        for (auto& o : items) {
            if (o.kind != k || o.state != "waiting" || o.nextTry > Now() || o.fields["entry"].find(',') != std::string::npos || o.fields.count("comment")) continue;
            if (count >= (vote ? 50 : 200)) break;
            if (!first) first = &o;
            else o.state = "bundled:" + first->id;
            list += (list.empty() ? "" : ",") + o.fields["entry"];
            ++count;
        }
        if (first && count > 1) first->fields["entry"] = list;
        if (first) first->fields.erase("queued");
    }
    for (auto& o : items) {
        if (o.state != "waiting" || o.nextTry > Now()) continue;
        std::string r = SendOne(o);
        ++o.attempts;
        if (r.empty()) {
            o.state = "sent";
            o.note = "Queued as #" + std::to_string(o.issue);
            for (auto& b : items)
                if (b.state == "bundled:" + o.id) { b.state = "sent"; b.issue = o.issue; b.note = o.note + " (with other likes)"; }
            ++sent;
            log += o.kind + " sent as #" + std::to_string(o.issue) + "\n";
            continue;
        }
        // waits grow: 30 s, 1 min, 2 min ... up to an hour; a rate limit stops this round
        o.nextTry = Now() + std::min(3600, 30 << std::min(7, o.attempts - 1));
        o.note = r == "wait" ? "GitHub says too many requests; trying again later" : r;
        // a bundle that didn't go out comes apart again; each like waits on its own
        for (auto& b : items) if (b.state == "bundled:" + o.id) b.state = "waiting";
        if (o.kind == "like" || o.kind == "dislike" || o.kind == "view" || o.kind == "download") { auto c = o.fields["entry"].find(','); if (c != std::string::npos) o.fields["entry"].resize(c); }
        log += o.kind + ": " + o.note + "\n";
        if (r == "wait") break;
    }
    for (auto& h : items) if (h.state == "holding") h.state = "waiting";
    SaveOutbox(items);
    return sent;
}

std::string PlaceInLine(int issue, std::string& error) {
    FZ_TRACE();
    net::Response r = net::Send(Api("GET", "/repos/" + GetConfig().repo + "/issues?state=open&sort=created&direction=asc&per_page=100"));
    Json j;
    if (!r.Ok() || !Json::Parse(r.body, j) || !j.IsArray()) { error = "The queue couldn't be read: " + r.error; return ""; }
    int ahead = 0;
    bool open = false;
    for (auto& i : j.Items()) {
        int n = i.Get("number").AsInt();
        if (i.Get("title").Str().rfind("[formalize]", 0) != 0) continue;
        if (n < issue) ++ahead;
        if (n == issue) open = true;
    }
    if (!open) return "#" + std::to_string(issue) + " has been handled";
    return "Queued as #" + std::to_string(issue) + ", " + std::to_string(ahead) + (ahead == 1 ? " ahead of you" : " ahead of you");
}

int RefreshStatus(std::string& log) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    auto items = LoadOutbox();
    int changed = 0;
    for (auto& o : items) {
        if (o.state != "sent" || o.issue <= 0) continue;
        const std::string base = "/repos/" + GetConfig().repo + "/issues/" + std::to_string(o.issue);
        net::Response r = net::Send(Api("GET", base));
        Json j;
        if (!r.Ok() || !Json::Parse(r.body, j) || j.Get("state").Str() != "closed") continue;
        bool accepted = false;
        for (auto& lab : j.Get("labels").Items()) if (lab.Get("name").Str() == "accepted") accepted = true;
        net::Response c = net::Send(Api("GET", base + "/comments?per_page=100"));
        Json cj;
        std::string answer;
        if (c.Ok() && Json::Parse(c.body, cj) && cj.IsArray() && cj.size() > 0) answer = cj.Items().back().Get("body").Str();
        o.state = accepted ? "accepted" : "rejected";
        o.note = answer.size() > 2000 ? answer.substr(0, 2000) : answer;
        ++changed;
        log += "#" + std::to_string(o.issue) + " " + o.state + ": " + o.note + "\n";
    }
    SaveOutbox(items);
    return changed;
}

} // namespace fz::store
