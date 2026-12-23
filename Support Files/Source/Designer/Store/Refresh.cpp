// The store's scheduled policy refresh (see Refresh.h).
#include "Store/Refresh.h"
#include "Core/Json.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/Batch.h"
#include "Store/Signing.h"
#include "Upload/policy.h"
#include "Upload/sha512.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <set>

namespace fz::store {

namespace fs = std::filesystem;

namespace {

std::string ReadAll(const fs::path& p) {
    FZ_TRACE();
    std::string s;
    paths::ReadFile(p.wstring(), s);
    return s;
}

std::string Trim(std::string l) {
    FZ_TRACE();
    while (!l.empty() && (l.back() == '\r' || l.back() == '\n' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
    size_t a = l.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : l.substr(a);
}

bool IsHex(const std::string& s, size_t n) {
    FZ_TRACE();
    if (s.size() != n) return false;
    for (char c : s) if (!std::isxdigit((unsigned char)c)) return false;
    return true;
}

bool NetFetch(const std::string& url, std::string& body, std::string& error) {
    FZ_TRACE();
    net::Response r = net::Get(url);
    if (!r.Ok()) { error = r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error; return false; }
    body = r.body;
    return true;
}

} // namespace

std::string PolicyMessage(const std::string& sha) { FZ_TRACE(); return "fz-policy-v1\n" + sha; }

RefreshResult RefreshPolicy(const std::string& storeDir, const std::string& adminDir, const std::string& baseText, const std::string& now,
                            FetchFn fetch) {
    FZ_TRACE();
    RefreshResult out;
    if (!fetch) fetch = NetFetch;
    const fs::path store = fs::u8path(storeDir), admin = fs::u8path(adminDir);
    Json base;
    upload::Policy check;
    std::string err;
    if (!Json::Parse(baseText, base) || !upload::ParsePolicy(baseText, check, err)) { out.log += "the shipped policy can't be read: " + err + "\n"; return out; }
    std::set<std::string> names, text, hashes;
    // the store's own additions
    {
        Json extra;
        if (Json::Parse(ReadAll(admin / "policy_extra.json"), extra)) {
            for (auto& v : extra.Get("denied_names").Items()) if (v.IsString() && !Trim(v.Str()).empty()) names.insert(Trim(v.Str()));
            for (auto& v : extra.Get("denied_text").Items()) if (v.IsString() && !Trim(v.Str()).empty()) text.insert(Trim(v.Str()));
        }
    }
    // the sources: verified before anything is used
    Json feeds;
    Json::Parse(ReadAll(admin / "feeds.json"), feeds);
    for (auto& src : feeds.Get("sources").Items()) {
        const std::string name = src.Get("name").Str("unnamed"), url = src.Get("url").Str(), kind = src.Get("kind").Str();
        auto skip = [&](const std::string& why) { ++out.sourcesSkipped; out.log += "skipped " + name + ": " + why + "\n"; };
        if (url.rfind("https://", 0) != 0 && url.rfind("http://127.0.0.1", 0) != 0) { skip("not an https address"); continue; }
        if (kind != "bad_hashes" && kind != "denied_names" && kind != "denied_text") { skip("unknown kind \"" + kind + "\""); continue; }
        std::string body, e;
        if (!fetch(url, body, e)) { skip("couldn't be fetched (" + e + ")"); continue; }
        if (body.size() > 8u << 20) { skip("too big"); continue; }
        const std::string got = upload::Sha512Hex(upload::Bytes(body.begin(), body.end()));
        bool verified = false;
        std::string how;
        if (src.Has("sha512")) {
            verified = ToLower(src.Get("sha512").Str()) == got;
            how = "pinned SHA-512";
        } else if (src.Has("sha512_url")) {
            std::string sum, e2;
            if (fetch(src.Get("sha512_url").Str(), sum, e2)) {
                std::string first = ToLower(Trim(sum.substr(0, sum.find_first_of(" \t\r\n"))));
                verified = first == got;
            }
            how = "published SHA-512";
        } else if (src.Has("pub") && src.Has("sig_url")) {
            std::string sig, e2;
            upload::Bytes pub;
            if (fetch(src.Get("sig_url").Str(), sig, e2) && upload::FromHex(src.Get("pub").Str(), pub) && pub.size() == 32)
                verified = sign::VerifyHex(pub, body, Trim(sig));
            how = "Ed25519 signature";
        } else {
            skip("no checksum or signature to verify it with");
            continue;
        }
        if (!verified) { skip("its " + how + " doesn't match, so it wasn't trusted"); continue; }
        ++out.sourcesUsed;
        int added = 0;
        for (std::string l : Split(body, '\n')) {
            l = Trim(l);
            if (l.empty() || l[0] == '#') continue;
            if (kind == "bad_hashes") { l = ToLower(l.substr(0, l.find_first_of(" \t"))); if (IsHex(l, 128)) { hashes.insert(l); ++added; } }
            else if (kind == "denied_names") {
                bool ident = !l.empty() && l.size() <= 64 && (std::isalpha((unsigned char)l[0]) || l[0] == '_');
                for (char c : l) if (!std::isalnum((unsigned char)c) && c != '_') ident = false;
                if (ident) { names.insert(l); ++added; }
            } else if (l.size() <= 64) { text.insert(l); ++added; }
        }
        out.log += "used " + name + " (" + how + "): " + std::to_string(added) + " entries\n";
    }
    // bad hashes join the gate's known-malicious list
    {
        std::string list = ReadAll(admin / "malicious.txt");
        std::set<std::string> have;
        for (std::string l : Split(list, '\n')) have.insert(ToLower(Trim(l)));
        std::string add;
        for (auto& h : hashes) if (!have.count(h)) { add += h + "\n"; ++out.newBadHashes; }
        if (!add.empty()) {
            if (!list.empty() && list.back() != '\n') list += "\n";
            paths::WriteFileAtomic((admin / "malicious.txt").wstring(), list + add);
        }
    }
    // the live policy: the shipped one plus the additions
    Json code = base.Get("custom_code");
    std::string added;
    auto merge = [&](const char* key, const std::set<std::string>& more) {
        std::set<std::string> all;
        for (auto& v : code.Get(key).Items()) if (v.IsString()) all.insert(v.Str());
        for (auto& m : more) if (!all.count(m)) { all.insert(m); added += std::string(key) + ":" + m + "\n"; }
        Json arr = Json::Array();
        for (auto& v : all) arr.Push(v);
        code.Set(key, arr);
    };
    merge("denied_names", names);
    merge("denied_text", text);
    base.Set("custom_code", code);
    const std::string baseVersion = base.Get("policy_version").Str();
    out.version = added.empty() ? baseVersion : baseVersion + "+" + upload::Sha512Hex(upload::Bytes(added.begin(), added.end())).substr(0, 12);
    base.Set("policy_version", out.version);
    base.Set("comment", "The store's live policy: the shipped policy (" + baseVersion + ") plus the scheduled refresh's verified additions, " + now + ".");
    const std::string text2 = base.Dump(true) + "\n";
    upload::Policy live;
    if (!upload::ParsePolicy(text2, live, err)) { out.log += "the merged policy doesn't read back: " + err + "\n"; return out; }
    Json old;
    Json::Parse(ReadAll(store / "policy.json"), old);
    if (old.Get("policy_version").Str() != out.version) {
        paths::EnsureDir(store.wstring());
        paths::WriteFileAtomic((store / "policy.json").wstring(), text2);
        out.changed = true;
        upload::Bytes seed, pub;
        const std::string sha = upload::Sha512Hex(upload::Bytes(text2.begin(), text2.end()));
        if (sign::GateKey(seed, pub)) paths::WriteFileAtomic((store / "policy.sig").wstring(), sign::SignHex(seed, pub, PolicyMessage(sha)) + "\n");
        else {
            std::error_code ec;
            fs::remove(store / "policy.sig", ec);
        }
        out.log += "the live policy is now " + out.version + "\n";
    } else {
        out.log += "the live policy is still " + out.version + "\n";
    }
    out.ok = true;
    return out;
}

int RunRefreshCli(const std::vector<std::string>& args, std::string& log) {
    FZ_TRACE();
    if (args.size() < 2) { log += "usage: --store-refresh <store folder> <admin folder> [entries per run]\n"; return 2; }
    std::string baseText;
    if (!paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), baseText)) { log += "the shipped policy is missing\n"; return 2; }
    std::time_t t = std::time(nullptr);
    std::tm g{};
    gmtime_s(&g, &t);
    char now[32];
    std::strftime(now, sizeof(now), "%Y-%m-%dT%H:%M:%SZ", &g);
    RefreshResult r = RefreshPolicy(args[0], args[1], baseText, now);
    log += r.log;
    if (!r.ok) return 1;
    upload::Policy live;
    std::string err;
    if (!upload::LoadPolicy((fs::u8path(args[0]) / "policy.json").u8string(), live, err)) { log += "policy: " + err + "\n"; return 1; }
    int per = args.size() >= 3 ? std::max(1, std::atoi(args[2].c_str())) : 400;
    SweepResult s = Sweep(args[0], args[1], live, now, per);
    log += "sweep " + live.version + ": " + std::to_string(s.checked) + " checked, " + std::to_string(s.malicious) + " malicious, " +
           std::to_string(s.pulled) + " pulled, " + std::to_string(s.total) + " in the store\n";
    log += s.done ? "sweep: done\n" : "sweep: more\n";
    return 0;
}

} // namespace fz::store
