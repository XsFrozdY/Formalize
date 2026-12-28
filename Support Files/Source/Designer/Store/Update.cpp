#include <windows.h>
#include "Store/Update.h"
#include "Core/Json.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/Client.h"
#include "Store/Meta.h"
#include "Store/Signing.h"
#include "Upload/common.h"
#include "Upload/sha512.h"
#include <algorithm>
#include <filesystem>
#include <set>

namespace fz::update {

namespace {
const char* kFormat = "formalize-update-1";
struct Known { const char* key; const wchar_t* name; };
const Known kParts[] = { { "designer", L"Designer" }, { "addon", L"Addon" }, { "store", L"Store" } };

std::string Message(const std::string& sha) { FZ_TRACE(); return "fz-update-v1\n" + sha; }
std::string Sha(const std::string& s) { FZ_TRACE(); return upload::Sha512Hex(upload::Bytes(s.begin(), s.end())); }
bool Starts(const std::string& s, const char* with) { FZ_TRACE(); return s.rfind(with, 0) == 0; }

std::wstring Here(const std::string& path) {
    FZ_TRACE();
    std::wstring p = Widen(path);
    std::replace(p.begin(), p.end(), L'/', L'\\');
    return paths::Join(paths::ExeDir(), p);
}

// Data\version.json: when the files here were released.
std::wstring VersionFile() { FZ_TRACE(); return paths::Support(L"Data\\version.json"); }
std::string VersionText(const std::string& time) { FZ_TRACE(); Json j = Json::Object(); j.Set("released", time); return j.Dump(true); }
} // namespace

std::string PartOf(const std::string& p) {
    FZ_TRACE();
    if (p.empty() || p.size() > 240 || p.find("..") != std::string::npos || p.find_first_of(":\\*?\"<>|") != std::string::npos || p.find("//") != std::string::npos) return "";
    for (unsigned char c : p) if (c < 32) return "";
    if (Starts(p, "Support Files/Addon/Formalize_Addon/")) return "addon";
    if (Starts(p, "Support Files/Data/posts/")) return "store";
    for (const char* f : { "store.json", "store_sign.pub", "upload_policy.json", "upload_requirements.json", "preset_prints.json" }) if (p == std::string("Support Files/Data/") + f) return "store";
    if (p == "Formalize Designer.exe" || p == "LICENSE" || p == "README.md") return "designer";
    if (p == "Support Files/Data/version.json") return "";   // (written by the update itself)
    for (const char* d : { "Data/", "Icons/", "Licenses/", "Presets/Elements/", "Presets/Store/" }) if (Starts(p, (std::string("Support Files/") + d).c_str())) return "designer";
    return "";
}

std::string InstalledTime() {
    FZ_TRACE();
    std::string s;
    Json j;
    return paths::ReadFile(VersionFile(), s) && Json::Parse(s, j) ? j.Get("released").Str() : "";
}

bool Check(Plan& out, std::string& error, std::atomic<bool>* cancel) {
    FZ_TRACE();
    out = {};
    net::Response r = net::Get(store::FileUrl("update/update.json"), cancel);
    if (!r.Ok()) { error = r.status == 404 ? "no update has been released in the store yet" : r.error; return false; }
    upload::Bytes key;
    if (store::sign::StoreKey(key)) {
        net::Response s = net::Get(store::FileUrl("update/update.sig"), cancel);
        while (!s.body.empty() && (unsigned char)s.body.back() <= ' ') s.body.pop_back();
        if (!s.Ok() || !store::sign::VerifyHex(key, Message(Sha(r.body)), s.body)) { error = "the update doesn't carry the store's signature, so it was left alone"; return false; }
    }
    Json j;
    if (!Json::Parse(r.body, j) || j.Get("format").Str() != kFormat) { error = "the update list isn't readable"; return false; }
    out.time = j.Get("time").Str();
    const std::string have = InstalledTime();
    if (!have.empty() && out.time <= have) return true;   // never back to an older one
    std::set<std::string> addon;
    for (auto& k : kParts) {
        Part p;
        p.key = k.key; p.name = k.name; p.now = L"Waiting";
        for (auto& f : j.Get("parts").Get(k.key).Items()) {
            File x{ f.Get("path").Str(), f.Get("sha512").Str(), (long long)f.Get("bytes").AsNumber() };
            if (PartOf(x.path) != k.key || x.sha512.size() != 128 || x.sha512.find_first_not_of("0123456789abcdef") != std::string::npos || x.bytes < 0) { error = "the update list names a file it may not change (" + x.path + ")"; return false; }
            if (p.key == "addon") addon.insert(ToLower(x.path));
            std::string mine;
            if (paths::ReadFile(Here(x.path), mine) && (long long)mine.size() == x.bytes && Sha(mine) == x.sha512) continue;
            p.bytes += x.bytes;
            p.files.push_back(x);
        }
        if (!p.files.empty()) out.parts.push_back(p);
    }
    // the addon's own folder holds nothing but the addon: what it no longer has goes
    std::error_code ec;
    if (!addon.empty())
        for (std::filesystem::recursive_directory_iterator it(paths::Support(L"Addon\\Formalize_Addon"), ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            std::string rel = Narrow(it->path().wstring().substr(paths::ExeDir().size() + 1));
            std::replace(rel.begin(), rel.end(), '\\', '/');
            if (!addon.count(ToLower(rel)) && PartOf(rel) == "addon") out.gone.push_back(rel);
        }
    if (out.parts.empty()) out.gone.clear();
    return true;
}

bool Apply(Plan& plan, const std::function<void()>& changed, std::string& error, std::atomic<bool>* cancel) {
    FZ_TRACE();
    const std::wstring stage = paths::Support(L"Cache\\update"), fresh = paths::Join(stage, L"new"), aside = paths::Join(stage, L"old");
    paths::EnsureDir(fresh);
    paths::EnsureDir(aside);
    // 1. everything arrives and is checked first (a file already fetched by a broken-off update is used again)
    for (auto& part : plan.parts) {
        long long before = 0;
        for (auto& f : part.files) {
            const std::wstring to = paths::Join(fresh, Widen(f.sha512.substr(0, 40)));
            part.now = Widen(f.path.substr(f.path.rfind('/') + 1));
            changed();
            std::string had;
            if (!paths::ReadFile(to, had) || Sha(had) != f.sha512) {
                net::Request r;
                r.url = store::FileUrl("update/files/" + f.sha512);
                r.maxBytes = f.bytes + 1;
                r.cancel = cancel;
                r.onProgress = [&](const net::Progress& p) { part.done = before + std::min(p.done, f.bytes); part.speed = p.bytesPerSecond; changed(); };
                net::Response res = net::Send(r);
                if (cancel && *cancel) { error = "Stopped. Nothing was changed."; return false; }
                if (!res.Ok()) { error = Narrow(part.now) + " couldn't be fetched (" + res.error + "). Nothing was changed."; return false; }
                if (Sha(res.body) != f.sha512) { error = Narrow(part.now) + " arrived damaged. Nothing was changed."; return false; }
                if (!paths::WriteFileAtomic(to, res.body)) { error = Narrow(part.now) + " couldn't be written. Nothing was changed."; return false; }
            }
            part.done = before += f.bytes;
        }
        part.speed = 0;
        part.now = L"Ready";
        changed();
    }
    // 2. swapped in, each old file kept aside until all are in place
    struct Swap { std::wstring at, old; bool was; };
    std::vector<Swap> done;
    auto back = [&] {
        for (size_t i = done.size(); i-- > 0;) {
            DeleteFileW(done[i].at.c_str());
            if (done[i].was) MoveFileExW(done[i].old.c_str(), done[i].at.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    };
    auto swap = [&](const std::string& path, const std::wstring& from) {
        Swap s{ Here(path), paths::Join(aside, std::to_wstring(done.size()) + L".old"), false };
        s.was = paths::Exists(s.at);
        paths::EnsureDir(paths::Parent(s.at));
        DeleteFileW(s.old.c_str());
        bool ok = false;
        for (int i = 0; i < 20 && !ok; ++i) {   // (a virus scanner may hold a file for a moment)
            if (i) Sleep(150);
            ok = !s.was || MoveFileExW(s.at.c_str(), s.old.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
        if (!ok) return false;
        done.push_back(s);
        return from.empty() || CopyFileW(from.c_str(), s.at.c_str(), FALSE) != 0;
    };
    for (auto& part : plan.parts) {
        for (auto& f : part.files)
            if (!swap(f.path, paths::Join(fresh, Widen(f.sha512.substr(0, 40))))) { back(); error = f.path + " is in use, so the old files were put back."; return false; }
        part.now = L"Done";
        changed();
    }
    for (auto& g : plan.gone) if (!swap(g, L"")) { back(); error = g + " is in use, so the old files were put back."; return false; }
    paths::WriteFileAtomic(VersionFile(), VersionText(plan.time));
    return true;
}

void CleanUp() {
    FZ_TRACE();
    std::error_code ec;
    if (paths::IsDir(paths::Support(L"Cache\\update"))) std::filesystem::remove_all(paths::Support(L"Cache\\update"), ec);
}

bool Make(const std::wstring& root, const std::wstring& repo, std::string& log) {
    FZ_TRACE();
    // what the build brought into the two folders the user also keeps things in
    auto lines = [&](const wchar_t* file) {
        std::set<std::string> s;
        std::string text;
        paths::ReadFile(paths::Join(root, file), text);
        for (std::string l : Split(text, '\n')) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); std::replace(l.begin(), l.end(), '\\', '/'); if (!l.empty()) s.insert(ToLower(l)); }
        return s;
    };
    const auto elements = lines(L"Support Files\\Presets\\Elements\\generated_by_formalize.txt"), uis = lines(L"Support Files\\Presets\\Store\\shipped_by_formalize.txt");
    const std::string e = "Support Files/Presets/Elements/", s = "Support Files/Presets/Store/";
    const std::wstring out = paths::Join(repo, L"update"), files = paths::Join(out, L"files");
    paths::EnsureDir(files);
    Json parts = Json::Object();
    std::map<std::string, Json> lists;
    std::vector<std::string> all;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        std::string rel = Narrow(it->path().wstring().substr(root.size() + (root.back() == L'\\' ? 0 : 1)));
        std::replace(rel.begin(), rel.end(), '\\', '/');
        if (it->is_directory(ec)) { if (rel == "Support Files/Source" || rel == "Plugins" || rel[0] == '.') it.disable_recursion_pending(); continue; }
        if (ToLower(rel.substr(rel.rfind('/') + 1)).rfind("agent_ignore", 0) == 0 || PartOf(rel).empty()) continue;
        if (Starts(rel, e.c_str()) && !Starts(rel, (e + "generated_by_").c_str()) && !elements.count(ToLower(rel.substr(e.size())))) continue;
        if (Starts(rel, s.c_str()) && !Starts(rel, (s + "shipped_by_").c_str()) && !uis.count(ToLower(rel.substr(s.size(), rel.find('/', s.size()) - s.size())))) continue;
        all.push_back(rel);
    }
    std::sort(all.begin(), all.end());
    std::set<std::string> used;
    long long bytes = 0;
    for (auto& rel : all) {
        std::string data;
        std::wstring from = Widen(rel);
        std::replace(from.begin(), from.end(), L'/', L'\\');
        if (!paths::ReadFile(paths::Join(root, from), data)) { log += "couldn't read " + rel + "\n"; return false; }
        Json f = Json::Object();
        const std::string sha = Sha(data);
        f.Set("path", rel); f.Set("sha512", sha); f.Set("bytes", (double)data.size());
        auto l = lists.emplace(PartOf(rel), Json::Array()).first;
        l->second.Push(f);
        if (used.insert(sha).second) {
            bytes += (long long)data.size();
            if (!paths::Exists(paths::Join(files, Widen(sha))) && !paths::WriteFileAtomic(paths::Join(files, Widen(sha)), data)) { log += "couldn't write " + rel + "\n"; return false; }
        }
    }
    // files no list names any more
    for (std::filesystem::directory_iterator it(files, ec), end; !ec && it != end; it.increment(ec)) if (!used.count(Narrow(it->path().filename().wstring()))) DeleteFileW(it->path().c_str());
    for (auto& k : kParts) parts.Set(k.key, lists.count(k.key) ? lists.at(k.key) : Json::Array());
    Json j = Json::Object();
    const std::string time = store::NowUtc();
    j.Set("format", kFormat); j.Set("time", time); j.Set("parts", parts);
    const std::string text = j.Dump(true);
    if (!paths::WriteFileAtomic(paths::Join(out, L"update.json"), text)) { log += "couldn't write update.json\n"; return false; }
    upload::Bytes seed, pub;
    const bool sign = store::sign::GateKey(seed, pub);
    if (sign) paths::WriteFileAtomic(paths::Join(out, L"update.sig"), store::sign::SignHex(seed, pub, Message(Sha(text))));
    paths::WriteFileAtomic(paths::Join(root, L"Support Files\\Data\\version.json"), VersionText(time));
    log += std::to_string(all.size()) + " files, " + std::to_string(bytes / 1024) + " KB" + (sign ? ", signed" : ", not signed (no store key set)") + "\n";
    return true;
}

} // namespace fz::update
