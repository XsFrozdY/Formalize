// The store's gate (see Batch.h).
#include "Data/PresetCopies.h"
#include "Core/Clock.h"
#include "Store/Batch.h"
#include "Data/UploadRules.h"
#include "Core/Json.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Store/Badge.h"
#include "Store/Standing.h"
#include "Store/Meta.h"
#include "Store/Protocol.h"
#include "Store/Signing.h"
#include "Upload/sha512.h"
#include "Upload/validate.h"
#include "Upload/zip.h"
#include <algorithm>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <set>

namespace fz::store {

namespace fs = std::filesystem;

upload::Bytes ToBytesOf(const std::string& s) { FZ_TRACE(); return upload::Bytes(s.begin(), s.end()); }

namespace {

// The member object k of o, made when missing.
Json& Sub(Json& o, const std::string& k) {
    FZ_TRACE();
    if (!o.Get(k).IsObject()) o.Set(k, Json::Object());
    for (auto& kv : o.Members()) if (kv.first == k) return kv.second;
    return o;   // not reached
}

std::string ReadText(const fs::path& p) {
    FZ_TRACE();
    upload::Bytes b;
    std::string err;
    if (!upload::ReadFileLimited(p.u8string(), 64ull * 1024 * 1024, b, err)) return "";
    return std::string(b.begin(), b.end());
}

bool WriteText(const fs::path& p, const std::string& s) {
    FZ_TRACE();
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::string err;
    return upload::WriteFileAtomic(p.u8string(), upload::Bytes(s.begin(), s.end()), err);
}

Json ReadJson(const fs::path& p, Json fallback) {
    FZ_TRACE();
    Json j;
    std::string t = ReadText(p);
    if (t.empty() || !Json::Parse(t, j) || j.type() != fallback.type()) return fallback;
    return j;
}

using standing::Seconds;

struct State {
    fs::path store, admin;
    Json parts, keys, bans, index, renames, verified, people;   // renames: the Formalize Manager's forced name changes
    std::set<std::string> trusted;                      // Designer IDs whose uploads carry the badge
    std::set<std::string> nonces, malicious, removed;   // removed: content the Formalize Manager took out
    std::string now;
    long long nowS = 0, atS = 0;                        // the run; when the request in hand was opened (bans are judged by that)
    bool storeChanged = false, adminChanged = false;
    std::string newNonces, review, log;
    bool trusting = false;   // this upload comes from a trusted Designer
    int approving = 0;   // the Formalize Manager approves this quarantined issue: its native plugins may go in
    upload::Bytes signSeed, signPub;   // the store's signing key (FZ_STORE_SIGN_KEY), when set up
    bool canSign = false;
};

// A ban that is still in force ("until" empty = for good).
const Json* Banned(const State& s, const char* list, const std::string& who) {
    FZ_TRACE();
    const Json& b = s.bans.Get(list).Get(who);
    if (!b.IsObject()) return nullptr;
    std::string until = b.Get("until").Str();
    if (!until.empty() && Seconds(until) >= 0 && Seconds(until) <= s.atS) return nullptr;   // a temporary ban that ended
    return &b;
}

void Ban(State& s, const char* list, const std::string& who, const std::string& reason, bool appeal, const std::string& until = "") {
    FZ_TRACE();
    if (who.empty()) return;
    Json& l = Sub(s.bans, list);
    Json b = Json::Object();
    b.Set("reason", reason);
    b.Set("until", until);
    b.Set("appeal", appeal);
    b.Set("since", s.now);
    l.Set(who, b);
    s.adminChanged = true;
}

std::string EntryOf(const Json& meta) { FZ_TRACE(); return meta.Get("id").Str(); }

fs::path EntryDir(const State& s, const std::string& id) { FZ_TRACE(); return s.store / "entries" / fs::u8path(id); }

// GitHub logins: letters, digits and single hyphens, at most 39.
bool SafeLogin(const std::string& l) {
    FZ_TRACE();
    if (l.empty() || l.size() > 39) return false;
    for (char c : l) if (!(std::isalnum((unsigned char)c) || c == '-')) return false;
    return true;
}

// store/users/<login>.json: the About page's facts (public, like everything in the store).
Json User(const State& s, const std::string& login) {
    FZ_TRACE();
    Json u = ReadJson(s.store / "users" / fs::u8path(login + ".json"), Json::Object());
    u.Set("login", login);
    for (const char* k : { "likes_given", "comments_given", "mentions", "inbox", "sent" }) if (!u.Get(k).IsArray()) u.Set(k, Json::Array());
    if (!u.Get("profile").IsObject()) u.Set("profile", Json::Object());
    return u;
}

void SaveUser(State& s, const Json& u) {
    FZ_TRACE();
    std::string login = u.Get("login").Str();
    if (!SafeLogin(login)) return;
    WriteText(s.store / "users" / fs::u8path(login + ".json"), u.Dump(true) + "\n");
    s.storeChanged = true;
}

// Appends to a user's list, keeping the newest 500.
void Append(Json& u, const char* list, Json item) {
    FZ_TRACE();
    for (auto& kv : u.Members())
        if (kv.first == list) {
            kv.second.Push(std::move(item));
            auto& it = kv.second.Items();
            if (it.size() > 500) it.erase(it.begin(), it.begin() + (long)(it.size() - 500));
        }
}

bool SafeId(const std::string& id) {
    FZ_TRACE();
    if (id.empty() || id.size() > 24) return false;
    for (char c : id) if (!(std::isalnum((unsigned char)c) || c == '-')) return false;
    return true;
}

Json Meta(const State& s, const std::string& id) {
    FZ_TRACE();
    if (!SafeId(id)) return Json();
    Json m = ReadJson(EntryDir(s, id) / "meta.json", Json::Object());
    return m.Has("id") ? m : Json();
}

void SaveMeta(State& s, const Json& meta) {
    FZ_TRACE();
    WriteText(EntryDir(s, EntryOf(meta)) / "meta.json", meta.Dump(true) + "\n");
    s.storeChanged = true;
}

// The package after the store's checks: its design and the parts it holds, with content hashes.
struct Checked {
    upload::Bytes canonical;
    std::string sha512, infoText;
    upload::Bytes thumbnail;
    Document doc;
    std::vector<std::pair<std::string, std::string>> parts;   // "level:ID" -> hash
};

std::string CheckPackage(const State& s, const upload::Policy& policy, const std::string& b64, const std::string& sha, Checked& out,
                         bool& malicious, bool& review, std::string& why) {
    FZ_TRACE();
    malicious = review = false;
    upload::Bytes raw;
    if (!FromBase64(b64, raw) || raw.empty()) return "the package couldn't be read from the gist";
    std::string got = upload::Sha512Hex(raw);
    if (got != sha) return "the package in the gist isn't the one that was signed";
    if (s.malicious.count(got)) { malicious = true; return "the package is a known malicious file"; }
    if (s.removed.count(got)) return "this exact content was taken out of the store and can't be uploaded again";
    // Native plugins (Windows DLLs) can't be read like Lua: never approved automatically. The
    // request is signed by its Designer (who built it); the package waits in quarantine for the
    // Formalize Manager. Once approved, the rest of the package is still checked as usual.
    std::vector<std::pair<std::string, upload::Bytes>> natives;
    {
        std::vector<upload::ZipEntry> names;
        upload::Report nr;
        upload::ReadZipDirectory(raw, policy.pack, names, nr);
        std::vector<std::pair<std::string, upload::Bytes>> rest;
        for (auto& e : names) {
            std::string n = ToLower(e.name);
            auto ends = [&](const char* x) { size_t k = std::strlen(x); return n.size() >= k && n.compare(n.size() - k, k, x) == 0; };
            upload::Bytes b;
            upload::ExtractZipEntry(raw, e, b, nr);
            if (ends(".fdpi") || ends(".fbpi") || ends(".dll")) {
                if (!s.approving && !s.trusting) {
                    review = true;
                    why = "\n- NATIVE_PLUGIN: " + e.name + " (native plugins wait in quarantine for review)";
                    return "native plugins are never approved automatically; it was sent for review";
                }
                if (e.name.find('/') != std::string::npos || e.name.find('\\') != std::string::npos || e.name.size() > 64) return "a plugin's file name isn't allowed";
                natives.push_back({ e.name, b });
            } else rest.push_back({ e.name, b });
        }
        if (!natives.empty()) raw = upload::WriteStoredZip(rest);
    }
    upload::ValidationResult v = upload::ValidateUpload(raw, policy);
    if (!v.Accepted()) {
        std::string reasons;
        for (auto& f : v.report.Findings()) {
            reasons += "\n- " + f.code + ": " + f.detail + (f.where.empty() ? "" : " (" + f.where + ")");
            if (f.severity == upload::Severity::Malicious) review = true;
        }
        why = reasons;
        return review ? "the package looks dangerous and was sent for review" : "the package didn't pass the store's checks";
    }
    out.canonical = v.canonical;
    if (!natives.empty()) {
        // the approved native plugins go back into the checked package
        std::vector<upload::ZipEntry> ce;
        upload::Report cr;
        std::vector<std::pair<std::string, upload::Bytes>> all;
        if (upload::ReadZipDirectory(v.canonical, policy.pack, ce, cr))
            for (auto& e : ce) { upload::Bytes b; if (upload::ExtractZipEntry(v.canonical, e, b, cr)) all.push_back({ e.name, b }); }
        for (auto& n : natives) all.push_back(n);
        out.canonical = upload::WriteStoredZip(all);
    }
    out.sha512 = upload::Sha512Hex(out.canonical);
    if (s.malicious.count(out.sha512)) { malicious = true; return "the package is a known malicious file"; }
    if (s.removed.count(out.sha512)) return "this exact content was taken out of the store and can't be uploaded again";
    std::vector<upload::ZipEntry> entries;
    upload::Report rep;
    if (!upload::ReadZipDirectory(v.canonical, policy.pack, entries, rep)) return "the checked package couldn't be opened";
    std::string design;
    for (auto& e : entries) {
        upload::Bytes b;
        if (!upload::ExtractZipEntry(v.canonical, e, b, rep)) continue;
        if (e.name == "design.fpf") design.assign(b.begin(), b.end());
        else if (e.name == "info.txt") out.infoText.assign(b.begin(), b.end());
        else if (e.name == "thumbnail.png") out.thumbnail = b;
    }
    Json j;
    std::string err;
    if (design.empty() || !Json::Parse(design, j) || !out.doc.FromJson(j, err)) return "the design couldn't be read";
    out.doc.Walk([&](const Node* n) {
        // Components are parts too (Addition.md): each is listed in the store's Component section and
        // can be used, unchanged, in someone else's package
        const char* lv = n->level == Level::UI ? "ui" : n->level == Level::Window ? "window" : n->level == Level::Widget ? "widget"
                       : n->level == Level::Component ? "component" : nullptr;
        if (lv) out.parts.push_back({ std::string(lv) + ":" + n->id, upload::Sha512Hex(ToBytesOf(n->ToJson().Dump(false))) });
    });
    return "";
}


// Own parts (Part 6, Part 7 answer "store or own only"): every part is the uploader's own, or a
// part already in the store used unchanged (same content hash).
std::string CheckParts(const State& s, const std::string& login, const std::string& entry, const Checked& c, bool* storeMade = nullptr,
                       std::vector<std::string>* madeFrom = nullptr) {
    FZ_TRACE();
    int own = 0, ownComponents = 0, components = 0;
    std::set<std::string> from;
    for (auto& p : c.parts) {
        if (p.first.rfind("component:", 0) != 0) continue;
        ++components;
        const Json& owner = s.parts.Get(p.first);
        if (!owner.IsObject() || owner.Get("login").Str() == login || owner.Get("entry").Str() == entry || owner.Get("hash").Str() != p.second) ++ownComponents;
        else from.insert(owner.Get("entry").Str());
    }
    // a Store-Made Package (Addition.md): every Component taken unchanged from others' entries; it
    // isn't an upload of new work, so the upload requirements don't apply, and it credits its sources
    const bool made = components > 0 && ownComponents == 0;
    if (storeMade) *storeMade = made;
    if (madeFrom) madeFrom->assign(from.begin(), from.end());
    for (auto& p : c.parts) {
        const Json& owner = s.parts.Get(p.first);
        if (!owner.IsObject() || owner.Get("login").Str() == login || owner.Get("entry").Str() == entry) { ++own; continue; }   // new, or theirs
        if (owner.Get("hash").Str() == p.second && p.first.rfind("ui:", 0) != 0) continue;   // another's Window/Widget/Component, unchanged from the store
        if (owner.Get("hash").Str() == p.second)
            return "the UI " + p.first + " is " + owner.Get("login").Str() + "'s (entry " + owner.Get("entry").Str() + "); a UI you upload must be your own";
        return "the part " + p.first + " belongs to " + owner.Get("login").Str() + " (entry " + owner.Get("entry").Str() +
               ") and was changed; use it unchanged from the store or make your own";
    }
    if (made && from.size() == 1) {
        bool whole = true;
        for (auto& p : c.parts) {
            const Json& owner = s.parts.Get(p.first);
            if (!owner.IsObject() || owner.Get("hash").Str() != p.second) whole = false;
        }
        if (whole) return "this is entry " + *from.begin() + " as it is in the store; download it instead";
    }
    if (own == 0 && !c.parts.empty() && !made) return "every part of this package is someone else's; add something of your own";
    return "";
}

void ClaimParts(State& s, const std::string& login, const std::string& entry, const Checked& c) {
    FZ_TRACE();
    for (auto& p : c.parts) {
        const Json& owner = s.parts.Get(p.first);
        if (owner.IsObject() && owner.Get("login").Str() != login) continue;   // someone else's, used unchanged
        Json o = Json::Object();
        o.Set("entry", entry);
        o.Set("login", login);
        o.Set("hash", p.second);
        s.parts.Set(p.first, o);
    }
    s.storeChanged = true;
}

void FreeParts(State& s, const std::string& entry) {
    FZ_TRACE();
    auto& m = s.parts.Members();
    m.erase(std::remove_if(m.begin(), m.end(), [&](const std::pair<std::string, Json>& kv) { return kv.second.Get("entry").Str() == entry; }), m.end());
    s.storeChanged = true;
}

void WritePackage(State& s, const std::string& id, const Checked& c) {
    FZ_TRACE();
    fs::path d = EntryDir(s, id);
    std::string err;
    std::error_code ec;
    fs::create_directories(d, ec);
    upload::WriteFileAtomic((d / "package.zip").u8string(), c.canonical, err);
    if (!c.thumbnail.empty()) upload::WriteFileAtomic((d / "thumbnail.png").u8string(), c.thumbnail, err);
    WriteText(d / "info.txt", c.infoText);
    // the store's signature (Signing.h): the package, every Custom Code layer and every plugin
    fs::remove(d / "signature.json", ec);
    if (!s.canSign) return;
    Json sig = Json::Object();
    sig.Set("format", "formalize-store-signature-1");
    sig.Set("key", upload::Hex(s.signPub));
    sig.Set("package", sign::SignHex(s.signSeed, s.signPub, sign::EntryMessage(id, c.sha512)));
    Json code = Json::Object();
    c.doc.Walk([&](const Node* n) {
        for (const char* k : { "code", "custom.code" }) {
            const std::string v = n->Prop(k);
            if (v.empty()) continue;
            const std::string h = sign::CodeSha(v);
            code.Set(h, sign::SignHex(s.signSeed, s.signPub, sign::CodeMessage(id, h)));
        }
    });
    sig.Set("code", code);
    Json plugins = Json::Object();
    std::vector<upload::ZipEntry> entries;
    upload::Report rep;
    upload::PackPolicy any;
    any.maxEntries = 64; any.maxEntryBytes = 64u << 20; any.maxTotalBytes = 128u << 20; any.maxRatio = 1000; any.maxNameChars = 255;
    if (upload::ReadZipDirectory(c.canonical, any, entries, rep)) {
        for (auto& e : entries) {
            std::string n = ToLower(e.name);
            auto ends = [&](const char* x) { size_t k = std::strlen(x); return n.size() >= k && n.compare(n.size() - k, k, x) == 0; };
            if (!ends(".fapi") && !ends(".fdpi") && !ends(".fbpi")) continue;
            upload::Bytes b;
            if (!upload::ExtractZipEntry(c.canonical, e, b, rep)) continue;
            Json p = Json::Object();
            const std::string h = upload::Sha512Hex(b);
            p.Set("sha512", h);
            p.Set("sig", sign::SignHex(s.signSeed, s.signPub, sign::PluginMessage(id, e.name, h)));
            plugins.Set(e.name, p);
        }
    }
    sig.Set("plugins", plugins);
    WriteText(d / "signature.json", sig.Dump(true) + "\n");
}

void Remove(State& s, const std::string& id) {
    FZ_TRACE();
    std::error_code ec;
    fs::remove_all(EntryDir(s, id), ec);
    FreeParts(s, id);
    s.storeChanged = true;
}

std::string OneLine(std::string v, size_t max) {
    FZ_TRACE();
    for (char& c : v) if ((unsigned char)c < 32) c = ' ';
    return v.size() > max ? v.substr(0, max) : v;
}

void Review(State& s, int number, const std::string& login, const std::string& what, const std::string& detail) {
    FZ_TRACE();
    Json r = Json::Object();
    r.Set("issue", number);
    r.Set("login", login);
    r.Set("what", what);
    r.Set("detail", detail);
    r.Set("time", s.now);
    s.review += r.Dump(false) + "\n";
    s.adminChanged = true;
}

// A vote on an entry or a comment (`on`): the same one again takes it back, the other one turns it round.
std::string Vote(Json& on, const std::string& login, bool up) {
    FZ_TRACE();
    bool had = false;
    for (const char* list : { "likes", "dislikes" }) {
        Json l = on.Get(list).IsArray() ? on.Get(list) : Json::Array();
        auto& it = l.Items();
        const auto f = std::find_if(it.begin(), it.end(), [&](const Json& x) { return x.Str() == login; });
        const bool mine = up == (std::string(list) == "likes");
        if (f != it.end()) { it.erase(f); if (mine) had = true; }
        else if (mine) l.Push(login);
        on.Set(list, l);
    }
    return up ? (had ? "Like removed." : "Liked.") : (had ? "Downvote removed." : "Downvoted.");
}

// The user's own list of what they like.
void Given(Json& user, const std::string& entry, bool liked) {
    FZ_TRACE();
    for (auto& kv : user.Members())
        if (kv.first == "likes_given") {
            auto& g = kv.second.Items();
            g.erase(std::remove_if(g.begin(), g.end(), [&](const Json& x) { return x.Str() == entry; }), g.end());
            if (liked) kv.second.Push(entry);
        }
}

bool Likes(const Json& on, const std::string& login) {
    FZ_TRACE();
    for (auto& l : on.Get("likes").Items()) if (l.Str() == login) return true;
    return false;
}

// Bug reports, feature requests and plain messages: into the receiver's Inbox and the sender's Sent. These
// files are public (the Designer says so wherever something is written).
Outcome SendMessage(State& s, const Issue& is, const Action& a, const Json& m) {
    FZ_TRACE();
    Outcome o;
    o.number = is.number;
    auto F = [&](const char* k) { auto it = a.fields.find(k); return it == a.fields.end() ? std::string() : it->second; };
    auto reject = [&](const std::string& why) { o.comment = "Not accepted: " + why; o.label = "rejected"; return o; };
    const std::string type = F("type"), id = F("entry"), text = OneLine(F("reason"), 1000);
    const std::string kind = type == "bug" ? "bug report" : type == "request" ? "feature request" : "message";
    const std::string to = m.IsObject() ? m.Get("login").Str() : F("user");
    if (!id.empty() && !m.IsObject()) return reject("there is no entry " + upload::Quote(id));
    std::error_code ec;
    if (!SafeLogin(to) || (!m.IsObject() && !fs::exists(s.store / "users" / fs::u8path(to + ".json"), ec))) return reject("there is no such user in the store");
    if (text.size() < 3) return reject("there is nothing in it");
    Json msg = Json::Object();
    msg.Set("id", is.number);
    msg.Set("kind", kind);
    msg.Set("from", is.login);
    msg.Set("to", to);
    msg.Set("entry", id);
    msg.Set("text", text);
    msg.Set("element", OneLine(F("element"), 200));
    msg.Set("element_id", OneLine(F("element_id"), 8));
    std::string att = F("attached");   // an attached Formalize report keeps its lines (plain text, at most 4000 characters)
    for (char& c : att) if ((unsigned char)c < 32 && c != '\n') c = ' ';
    if (att.size() > 4000 || !upload::ValidUtf8(att)) att.clear();
    msg.Set("attached", att);
    msg.Set("name", m.IsObject() ? m.Get("name").Str() : "");
    msg.Set("time", s.now);
    if (!F("answers").empty() && F("answers").size() < 12) msg.Set("answers", std::atoi(F("answers").c_str()));
    Json owner = User(s, to);
    Append(owner, "inbox", msg);
    SaveUser(s, owner);
    Json me = User(s, is.login);
    Append(me, "sent", msg);
    SaveUser(s, me);
    // the Formalize Manager gets reports and requests, not what people write each other
    if (type != "message") Review(s, is.number, is.login, kind + (id.empty() ? " user " + to : " entry " + id), text);
    o.accepted = true; o.label = "accepted"; o.comment = m.IsObject() ? "Sent to the uploader." : "Sent.";
    return o;
}

// About one message of your own Inbox or Sent: a report, or "the Designer can't do this yet" on a request.
Outcome AboutMessage(State& s, const Issue& is, const Action& a) {
    FZ_TRACE();
    Outcome o;
    o.number = is.number;
    auto F = [&](const char* k) { auto it = a.fields.find(k); return it == a.fields.end() ? std::string() : it->second; };
    auto reject = [&](const std::string& why) { o.comment = "Not accepted: " + why; o.label = "rejected"; return o; };
    Json me = User(s, is.login);
    const std::string number = F("message"), why = OneLine(F("reason"), 1000);
    const bool cant = F("type") == "cant";
    Json msg;
    for (const char* list : { "inbox", "sent" })
        for (auto& x : me.Get(list).Items()) if (std::to_string(x.Get("id").AsInt()) == number && (!cant || std::string(list) == "inbox")) msg = x;
    if (!msg.IsObject()) return reject("that message isn't one of yours");
    const std::string from = msg.Get("from").Str(), entry = msg.Get("entry").Str(), quote = "\"" + msg.Get("text").Str() + "\"";
    const std::string at = entry.empty() ? " user " + from : " entry " + entry;
    if (!cant) {
        if (why.size() < 3) return reject("a report needs a reason");
        Review(s, is.number, is.login, "report message " + number + " of " + from + at, quote + "\n" + why);
        o.accepted = true; o.label = "accepted"; o.comment = "Reported. Thank you.";
        return o;
    }
    if (msg.Get("kind").Str() != "feature request") return reject("only a feature request can wait for the Designer");
    if (!msg.Get("state").Str().empty()) return reject("this request is already waiting for the Designer");
    // both sides see that it waits for the Designer
    auto mark = [&](Json u, const char* list) {
        for (auto& kv : u.Members())
            if (kv.first == list) for (auto& x : kv.second.Items()) if (std::to_string(x.Get("id").AsInt()) == number) x.Set("state", "waits for the Designer");
        SaveUser(s, u);
    };
    mark(me, "inbox");
    mark(User(s, from), "sent");
    Review(s, is.number, is.login, "designer request " + number + " of " + from + at, quote + "\n" + why);
    o.accepted = true; o.label = "accepted"; o.comment = "Sent to Formalize's author. You get a message once the Designer can do it.";
    return o;
}

Outcome Handle(State& s, const upload::Policy& policy, const Issue& is) {
    FZ_TRACE();
    Outcome o;
    o.number = is.number;
    auto reject = [&](const std::string& why, const char* label = "rejected") { o.comment = "Not accepted: " + why; o.label = label; return o; };
    Action a;
    std::string err;
    // Bans are judged by when GitHub says it was sent: waiting in line helps nobody, and neither does a changed clock.
    struct At { State& s; ~At() { s.atS = s.nowS; } } at{ s };
    if (const long long c = Seconds(is.created); c >= 0) s.atS = std::min(c, s.nowS);
    if (is.login.empty()) return reject("no GitHub account");
    if (!ParseAndVerify(is.body, a, err)) return reject(err);
    // The Designer ID and the GitHub account are linked: a ban on one bans the other.
    const Json* bl = Banned(s, "logins", is.login);
    const Json* bi = Banned(s, "ids", a.designerId);
    if (bl || bi) {
        if (bl && !bi) Ban(s, "ids", a.designerId, "linked to banned account " + is.login, bl->Get("appeal").AsBool(true), bl->Get("until").Str());
        if (bi && !bl) Ban(s, "logins", is.login, "linked to banned Designer " + a.designerId, bi->Get("appeal").AsBool(true), bi->Get("until").Str());
        if (a.kind != "appeal") return reject("this account or Designer is banned", "banned");
    }
    const Json& key = s.keys.Get(a.designerId);
    if (key.IsObject() && key.Get("login").Str() != is.login) {
        Ban(s, "logins", is.login, "used Designer " + a.designerId + " registered to another account", true);
        Ban(s, "ids", a.designerId, "used by a second account (" + is.login + ")", true);
        return reject("this Designer is registered to another GitHub account; both are now banned (you may appeal)", "banned");
    }
    // (A second Designer for the same account is fine, a new PC: keys.json records each.)
    long long t = Seconds(a.timestamp);
    const bool approving = s.approving == is.number;   // checked for age and replay when it first came in
    if (!approving && (t < 0 || t > s.nowS + 600 || t < s.nowS - 7 * 86400)) return reject("the request is too old or from the future (check the PC's clock)");
    if (!approving && (a.nonce.size() != 32 || s.nonces.count(a.nonce))) return reject("the request was already used");
    s.nonces.insert(a.nonce);
    s.newNonces += a.nonce + "\n";
    s.adminChanged = true;
    if (!key.IsObject()) {
        Json k = Json::Object();
        k.Set("public_key", a.publicKey);
        k.Set("login", is.login);
        k.Set("first_seen", s.now);
        s.keys.Set(a.designerId, k);
        s.storeChanged = true;
    }
    auto F = [&](const char* k) { auto it = a.fields.find(k); return it == a.fields.end() ? std::string() : it->second; };

    // A name change the Formalize Manager asked for comes first (Part 6): until the user has a new
    // name, nothing else is accepted (appeals still are).
    const bool mustRename = s.renames.Get("logins").Get(is.login).IsObject();
    if (a.kind == "rename") {
        std::string name = OneLine(F("name"), 40);
        bool printable = name.size() >= 2 && upload::ValidUtf8(name);
        for (unsigned char c : name) if (c < 32 || c == '<' || c == '>') printable = false;
        if (!printable) return reject("a name is 2 to 40 characters, no < or >");
        if (F("entry").empty()) {
            Json u = User(s, is.login);
            const std::string old = u.Get("display").Str(is.login);
            if (old == name) return reject("that is your name already");
            Review(s, is.number, is.login, "name change user " + is.login, old + "\n" + name);
            u.Set("display", name);
            SaveUser(s, u);
            for (auto& kv : s.renames.Members()) if (kv.first == "logins") kv.second.Erase(is.login);
            s.storeChanged = true;
            o.accepted = true; o.label = "accepted"; o.comment = "You are now shown as " + upload::Quote(name) + ".";
            return o;
        }
        Json m = Meta(s, F("entry"));
        if (!m.IsObject()) return reject("there is no entry " + upload::Quote(F("entry")));
        if (m.Get("login").Str() != is.login) return reject("only the uploader can rename an entry");
        if (m.Get("name").Str() == name) return reject("that is its name already");
        Review(s, is.number, is.login, "name change entry " + F("entry"), m.Get("name").Str() + "\n" + name);
        m.Set("name", name);
        SaveMeta(s, m);
        for (auto& kv : s.renames.Members()) if (kv.first == "entries") kv.second.Erase(F("entry"));
        s.storeChanged = true;
        o.accepted = true; o.label = "accepted"; o.comment = "The entry is now called " + upload::Quote(name) + ".";
        return o;
    }
    if (mustRename && a.kind != "appeal") return reject("the store's admin asks you to change your name first (Account page)");
    // what was taken from them (one right or several, without a ban)
    if (const std::string right = standing::RightOf(a.kind, a.fields); !right.empty()) {
        const auto taken = standing::Restricted(s.bans, is.login, clock::Iso(s.atS));
        const std::string until = s.bans.Get("restricted").Get(is.login).Get("until").Str();
        if (std::find(taken.begin(), taken.end(), right) != taken.end())
            return reject(standing::RightName(right) + " is restricted for you" + (until.empty() ? std::string(" (you may appeal)") : " until " + until.substr(0, 16)), "restricted");
    }

    if (a.kind == "profile") {
        // About the user: all optional, plain text
        Json u = User(s, is.login);
        Json p = Json::Object();
        p.Set("name", OneLine(F("name"), 60));
        p.Set("age", OneLine(F("age"), 3));
        p.Set("country", OneLine(F("country"), 60));
        p.Set("languages", OneLine(F("languages"), 120));
        p.Set("note", OneLine(F("note"), 300));
        u.Set("profile", p);
        SaveUser(s, u);
        o.accepted = true; o.label = "accepted"; o.comment = "Your About page was updated.";
        return o;
    }
    if (a.kind == "visit") {
        // a day in the store, and the News posts opened since the last one
        Json& p = Sub(s.people, is.login);
        const std::string signedOn = (is.created.empty() ? a.timestamp : is.created).substr(0, 10), day = F("day");   // (days in a row can't be made up with the PC's clock)
        if (!day.empty()) standing::Visit(p, day == signedOn || Seconds(day + "T00:00:00Z") == Seconds(signedOn + "T00:00:00Z") - 86400 ? day : signedOn);
        const Json posts = ReadJson(s.store / ".." / "posts" / "index.json", Json::Object());
        std::vector<std::string> read;
        for (auto& id : Split(F("posts"), ','))
            for (auto& x : posts.Get("posts").Items()) if (x.Get("id").Str() == id && x.Get("tree").Str() == "News") { read.push_back(id); break; }
        const int n = standing::ReadNews(p, read);
        s.adminChanged = true;
        o.accepted = true; o.label = "accepted"; o.comment = "Welcome back. " + std::to_string(n) + " News post(s) counted.";
        return o;
    }
    if (a.kind == "appeal") {
        const Json* b = !F("entry").empty() ? Banned(s, "entries", F("entry")) : bl ? bl : bi;
        if (!b && F("entry").empty() && !standing::Restricted(s.bans, is.login, clock::Iso(s.atS)).empty()) b = &s.bans.Get("restricted").Get(is.login);
        if (!b) return reject("there is no ban to appeal");
        if (!F("entry").empty()) { Json m = Meta(s, F("entry")); if (!m.IsObject() || m.Get("login").Str() != is.login) return reject("only the uploader can appeal for an entry"); }
        // a full "Ban" and temporary bans can't be appealed
        if (!b->Get("appeal").AsBool(true) || !b->Get("until").Str().empty()) return reject("this ban can't be appealed");
        Review(s, is.number, is.login, "appeal" + (F("entry").empty() ? std::string() : " for entry " + F("entry")), OneLine(F("text"), 2000));
        o.accepted = true; o.label = "review"; o.comment = "Your appeal was sent to the store's admin.";
        return o;
    }
    if (a.kind == "upload" || a.kind == "update") {
        if (is.gistOwner != is.login) return reject("the package must be in a gist of your own account");
        std::string id = a.kind == "upload" ? "e" + std::to_string(is.number) : F("entry");
        Json old;
        if (a.kind == "update") {
            old = Meta(s, id);
            if (!old.IsObject()) return reject("there is no entry " + upload::Quote(id));
            if (old.Get("login").Str() != is.login) return reject("only the uploader can update an entry");
        }
        if (Banned(s, "entries", id)) return reject("this entry is banned", "banned");
        Checked c;
        s.trusting = s.trusted.count(a.designerId) > 0;   // (the request is signed by it: nobody else can say so)
        bool malicious = false, review = false;
        std::string why;
        std::string bad = CheckPackage(s, policy, is.packageBase64, F("sha512"), c, malicious, review, why);
        if (malicious) {
            // A definitive match: no appeal. The account and the Designer are banned for good.
            Ban(s, "logins", is.login, "uploaded a known malicious file", false);
            Ban(s, "ids", a.designerId, "uploaded a known malicious file", false);
            if (a.kind == "update") Remove(s, id);
            return reject(bad + ". The account and Designer are banned for good.", "banned");
        }
        if (review) {
            Review(s, is.number, is.login, "upload pulled", why);
            {
                // kept in quarantine for the Formalize Manager (the native plugin approval reads it)
                Json q = Json::Object();
                q.Set("number", is.number);
                q.Set("login", is.login);
                q.Set("body", is.body);
                q.Set("gist_owner", is.gistOwner);
                q.Set("package_b64", is.packageBase64);
                q.Set("native", why.find("NATIVE_PLUGIN") != std::string::npos);
                WriteText(s.admin / "quarantine" / (std::to_string(is.number) + ".json"), q.Dump(true) + "\n");
            }
            if (a.kind == "update") { Ban(s, "entries", id, "pulled for review", true); }
            return reject(bad + why, "review");
        }
        if (!bad.empty()) return reject(bad + why);
        bool storeMade = false;
        std::vector<std::string> madeFrom;
        if (std::string p = CheckParts(s, is.login, id, c, &storeMade, &madeFrom); !p.empty()) return reject(p);
        // Addition.md: what the Designer supplies is never uploaded, and a Widget or UI is only taken
        // once its whole list is there (a Store-Made Package only repackages parts already in the store)
        if (std::string where; !rules::IsStripped(c.doc, rules::Rules(), where))
            return reject("UPLOAD_SUPPLIED_PART: " + where + " is supplied by the Designer and must not be uploaded");
        if (!storeMade) {
            rules::Result need = rules::Check(c.doc);
            if (!need.Ok()) return reject("UPLOAD_INCOMPLETE: " + need.Text(12));
            if (const std::string no = copies::Refusal(c.doc); !no.empty()) return reject("UPLOAD_NOT_OWN: " + no);
        }
        store::Meta info = FromInfo(c.infoText);
        Json m = old.IsObject() ? old : Json::Object();
        m.Set("id", id);
        m.Set("login", is.login);
        m.Set("designer_id", a.designerId);
        m.Set("name", OneLine(info.name.empty() ? F("name") : info.name, 80));
        std::string section = info.section;
        if (std::find(Sections().begin(), Sections().end(), section) == Sections().end()) section = GuessSection(c.doc);
        m.Set("section", section);
        m.Set("description", OneLine(info.description, 1000));
        m.Set("version", old.IsObject() ? old.Get("version").AsInt(1) + 1 : 1);
        if (!old.IsObject()) { m.Set("created", s.now); m.Set("likes", Json::Array()); m.Set("comments", Json::Array()); m.Set("downloads", 0); }
        m.Set("updated", s.now);
        m.Set("sha512", c.sha512);
        m.Set("bytes", (long long)c.canonical.size());
        Json parts = Json::Array();
        for (auto& p : c.parts) parts.Push(p.first);
        m.Set("parts", parts);
        // the store's Component section: every Component of the upload, available on its own
        Json comps = Json::Array();
        c.doc.Walk([&](Node* n) {
            if (n->level != Level::Component) return;
            Json x = Json::Object();
            x.Set("id", n->id);
            x.Set("name", OneLine(n->name, 80));
            x.Set("kind", n->action ? "action" : "visual");
            x.Set("in", OneLine(c.doc.PathOf(n), 200));
            comps.Push(x);
        });
        m.Set("components", comps);
        // its Widgets and Windows with their types, for the Designer's UI builder
        Json frames = Json::Array();
        c.doc.Walk([&](Node* n) {
            if ((n->level != Level::Widget && n->level != Level::Window) || n->frameType.empty() || n->frameType == "Group") return;
            Json x = Json::Object();
            x.Set("id", n->id);
            x.Set("name", OneLine(n->name, 80));
            x.Set("type", OneLine(n->frameType, 60));
            frames.Push(x);
        });
        m.Set("frames", frames);
        m.Set("store_made", storeMade);
        Json from = Json::Array();
        for (auto& e : madeFrom) from.Push(e);
        m.Set("made_from", from);
        m.Set("issue", is.number);
        m.Set("verified", s.trusting);
        if (a.kind == "update") FreeParts(s, id);
        ClaimParts(s, is.login, id, c);
        WritePackage(s, id, c);
        SaveMeta(s, m);
        o.accepted = true; o.label = "accepted";
        o.comment = (a.kind == "upload" ? "Accepted as entry " : "Updated entry ") + id + " (version " + std::to_string(m.Get("version").AsInt(1)) + ").";
        return o;
    }
    if (a.kind == "view" || a.kind == "download") {
        // counted once per GitHub login and entry; several come bundled ("e1,e2")
        std::vector<std::string> ids = Split(F("entry"), ',');
        if (ids.empty() || ids.size() > 200) return reject("1 to 200 entries per request");
        const std::string list = a.kind == "view" ? "viewers" : "downloaders";
        int n = 0;
        for (auto& id : ids) {
            Json m = Meta(s, id);
            if (!m.IsObject()) continue;
            Json who = m.Get(list).IsArray() ? m.Get(list) : Json::Array();
            auto& it = who.Items();
            if (std::any_of(it.begin(), it.end(), [&](const Json& x) { return x.Str() == is.login; })) continue;
            who.Push(is.login);
            m.Set(list, who);
            SaveMeta(s, m);
            ++n;
        }
        o.accepted = true; o.label = "accepted"; o.comment = std::to_string(n) + " " + a.kind + "(s) counted.";
        return o;
    }
    if ((a.kind == "like" || a.kind == "dislike") && F("entry").find(',') != std::string::npos) {
        // bundled votes (the outbox sends several as one issue): each toggles
        int n = 0;
        std::vector<std::string> ids = Split(F("entry"), ',');
        if (ids.size() > 50) return reject("too many likes in one request");
        Json u = User(s, is.login);
        for (auto& id : ids) {
            Json m = Meta(s, id);
            if (!m.IsObject()) continue;
            Vote(m, is.login, a.kind == "like");
            SaveMeta(s, m);
            Given(u, id, Likes(m, is.login));
            ++n;
        }
        if (n > 0) SaveUser(s, u);
        o.accepted = n > 0; o.label = n > 0 ? "accepted" : "rejected";
        o.comment = n > 0 ? std::to_string(n) + " like(s) changed." : "Not accepted: none of those entries exist";
        return o;
    }
    std::string id = F("entry");
    Json m = id.empty() ? Json() : Meta(s, id);
    if (a.kind == "report" && (F("type") == "bug" || F("type") == "request" || F("type") == "message")) return SendMessage(s, is, a, m);
    if (a.kind == "report" && !F("message").empty()) return AboutMessage(s, is, a);
    if (a.kind == "report" && !F("comment").empty()) {
        if (!m.IsObject()) return reject("there is no entry " + upload::Quote(id));
        if (OneLine(F("reason"), 1000).size() < 3) return reject("a report needs a reason");
        for (auto& c : m.Get("comments").Items()) {
            if (std::to_string(c.Get("issue").AsInt()) != F("comment")) continue;
            Review(s, is.number, is.login, "report comment " + F("comment") + " of " + c.Get("login").Str() + " on entry " + id,
                   "\"" + OneLine(c.Get("text").Str(), 600) + "\"\n" + OneLine(F("reason"), 1000));
            o.accepted = true; o.label = "accepted"; o.comment = "Reported. Thank you.";
            return o;
        }
        return reject("that comment isn't there (any more)");
    }
    if (a.kind == "report") {
        if (!m.IsObject() && F("user").empty()) return reject("nothing to report");
        if (OneLine(F("reason"), 1000).size() < 3) return reject("a report needs a reason");
        Review(s, is.number, is.login, "report " + (id.empty() ? "user " + OneLine(F("user"), 40) : "entry " + id), OneLine(F("reason"), 1000));
        o.accepted = true; o.label = "accepted"; o.comment = "Reported. Thank you.";
        return o;
    }
    if (!m.IsObject()) return reject("there is no entry " + upload::Quote(id));
    if (a.kind == "delete") {
        if (m.Get("login").Str() != is.login) return reject("only the uploader can delete an entry");
        Remove(s, id);
        o.accepted = true; o.label = "accepted"; o.comment = "Entry " + id + " was deleted.";
        return o;
    }
    if (a.kind == "like" || a.kind == "dislike") {
        const bool up = a.kind == "like";
        if (!F("comment").empty()) {   // a vote on one comment
            for (auto& kv : m.Members())
                if (kv.first == "comments") for (auto& c : kv.second.Items()) if (std::to_string(c.Get("issue").AsInt()) == F("comment")) {
                    o.comment = Vote(c, is.login, up);
                    o.accepted = true;
                }
            if (!o.accepted) return reject("that comment isn't there (any more)");
            SaveMeta(s, m);
            o.label = "accepted";
            return o;
        }
        o.comment = Vote(m, is.login, up);
        SaveMeta(s, m);
        Json u = User(s, is.login);
        Given(u, id, Likes(m, is.login));
        SaveUser(s, u);
        o.accepted = true; o.label = "accepted";
        return o;
    }
    if (a.kind == "comment") {
        std::string text = F("text");
        for (char& c : text) if ((unsigned char)c < 32 && c != '\n') c = ' ';
        if (text.size() < 1 || text.size() > 2000 || !upload::ValidUtf8(text)) return reject("a comment is 1 to 2000 characters");
        Json c = Json::Object();
        c.Set("login", is.login);
        c.Set("time", s.now);
        c.Set("text", text);
        c.Set("issue", is.number);
        Json list = m.Get("comments").IsArray() ? m.Get("comments") : Json::Array();
        list.Push(c);
        m.Set("comments", list);
        SaveMeta(s, m);
        Json me = User(s, is.login);
        Json given = Json::Object();
        given.Set("entry", id);
        given.Set("time", s.now);
        given.Set("text", text.size() > 200 ? text.substr(0, 200) : text);
        Append(me, "comments_given", given);
        SaveUser(s, me);
        // @login mentions reach that user's Mentions
        std::set<std::string> named;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] != '@' || (i > 0 && std::isalnum((unsigned char)text[i - 1]))) continue;
            size_t j = i + 1;
            while (j < text.size() && (std::isalnum((unsigned char)text[j]) || text[j] == '-')) ++j;
            std::string who = text.substr(i + 1, j - i - 1);
            if (SafeLogin(who) && who != is.login && named.size() < 10) named.insert(who);
        }
        for (auto& who : named) {
            Json u = User(s, who);
            Json men = Json::Object();
            men.Set("entry", id);
            men.Set("by", is.login);
            men.Set("time", s.now);
            Append(u, "mentions", men);
            SaveUser(s, u);
        }
        o.accepted = true; o.label = "accepted"; o.comment = "Comment added.";
        return o;
    }
    return reject("unknown action");
}

void RebuildIndex(State& s) {
    FZ_TRACE();
    Json list = Json::Array();
    std::error_code ec;
    std::vector<Json> metas;
    if (fs::is_directory(s.store / "entries", ec))
        for (auto& d : fs::directory_iterator(s.store / "entries", ec)) {
            Json m = ReadJson(d.path() / "meta.json", Json::Object());
            if (!m.Has("id") || Banned(s, "entries", m.Get("id").Str()) || Banned(s, "logins", m.Get("login").Str())) continue;
            if (s.renames.Get("entries").Get(m.Get("id").Str()).IsObject()) continue;   // hidden until its uploader renames it
            metas.push_back(m);
        }
    std::sort(metas.begin(), metas.end(), [](const Json& a, const Json& b) { return a.Get("issue").AsInt() < b.Get("issue").AsInt(); });
    for (auto& m : metas) {
        Json e = Json::Object();
        for (const char* k : { "id", "name", "section", "login", "designer_id", "description", "version", "created", "updated", "sha512", "bytes",
                               "components", "frames", "store_made", "made_from" })
            e.Set(k, m.Get(k));
        e.Set("views", (int)m.Get("viewers").size());
        e.Set("verified", m.Get("verified").AsBool(false) || badge::Has(s.verified, m.Get("login").Str()));
        std::string display = User(s, m.Get("login").Str()).Get("display").Str();
        e.Set("author", display.empty() ? m.Get("login").Str() : display);
        e.Set("downloads", (int)m.Get("downloaders").size());
        e.Set("likes", (int)m.Get("likes").size());
        e.Set("dislikes", (int)m.Get("dislikes").size());
        e.Set("comments", (int)m.Get("comments").size());
        // from the repository's root: the gate's public folder is its store/ folder
        e.Set("package", "store/entries/" + m.Get("id").Str() + "/package.zip");
        e.Set("preview", "store/entries/" + m.Get("id").Str() + "/thumbnail.png");
        list.Push(e);
    }
    Json idx = Json::Object();
    idx.Set("format", "formalize-store-index-1");
    idx.Set("updated", s.now);
    // the live scan policy's version: a Designer that has another fetches store/policy.json
    idx.Set("policy_version", ReadJson(s.store / "policy.json", Json::Object()).Get("policy_version").Str());
    Json have = Json::Array();
    for (auto& kv : s.verified.Get("logins").Members()) have.Push(kv.first);
    idx.Set("verified", have);
    idx.Set("entries", list);
    WriteText(s.store / "index.json", idx.Dump(true) + "\n");
}

} // namespace

namespace {
BatchResult RunBatchWith(const std::vector<Issue>& issuesIn, const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy,
                         const std::string& now, int approving);
void LoadState(State& s, const std::string& storeDir, const std::string& adminDir, const std::string& now);
void SaveState(State& s);
} // namespace

BatchResult RunBatch(const std::vector<Issue>& issuesIn, const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy,
                     const std::string& now) {
    FZ_TRACE();
    return RunBatchWith(issuesIn, storeDir, adminDir, policy, now, 0);
}

bool ApproveQuarantined(int number, const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy, const std::string& now,
                        std::string& message) {
    FZ_TRACE();
    const fs::path qf = fs::u8path(adminDir) / "quarantine" / (std::to_string(number) + ".json");
    Json q = ReadJson(qf, Json::Object());
    if (!q.Has("body")) { message = "issue #" + std::to_string(number) + " isn't in quarantine"; return false; }
    if (!q.Get("native").AsBool(false)) { message = "only native plugin uploads can be approved; other pulled uploads stay out"; return false; }
    Issue is;
    is.number = number;
    is.login = q.Get("login").Str();
    is.body = q.Get("body").Str();
    is.gistOwner = q.Get("gist_owner").Str();
    is.packageBase64 = q.Get("package_b64").Str();
    BatchResult r = RunBatchWith({ is }, storeDir, adminDir, policy, now, number);
    message = r.outcomes.empty() ? "nothing happened" : r.outcomes[0].comment;
    if (r.outcomes.empty() || !r.outcomes[0].accepted) return false;
    std::error_code ec;
    fs::remove(qf, ec);
    return true;
}

namespace {
BatchResult RunBatchWith(const std::vector<Issue>& issuesIn, const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy,
                         const std::string& now, int approving) {
    FZ_TRACE();
    State s;
    s.approving = approving;
    LoadState(s, storeDir, adminDir, now);
    std::vector<Issue> issues = issuesIn;
    std::sort(issues.begin(), issues.end(), [](const Issue& a, const Issue& b) { return a.number < b.number; });
    BatchResult r;
    for (auto& is : issues) {
        Outcome o = Handle(s, policy, is);
        Json l = Json::Object();
        l.Set("issue", is.number);
        l.Set("login", is.login);
        l.Set("label", o.label);
        l.Set("comment", o.comment);
        l.Set("time", now);
        s.log += l.Dump(false) + "\n";
        r.outcomes.push_back(o);
    }
    SaveState(s);
    r.storeChanged = s.storeChanged;
    r.adminChanged = s.adminChanged;
    return r;
}

void LoadState(State& s, const std::string& storeDir, const std::string& adminDir, const std::string& now) {
    FZ_TRACE();
    s.canSign = sign::GateKey(s.signSeed, s.signPub);
    s.store = fs::u8path(storeDir);
    s.admin = fs::u8path(adminDir);
    s.now = now;
    s.nowS = s.atS = Seconds(now);
    s.parts = ReadJson(s.store / "parts.json", Json::Object());
    s.keys = ReadJson(s.store / "keys.json", Json::Object());
    s.bans = ReadJson(s.admin / "bans.json", Json::Object());
    s.renames = ReadJson(s.store / "renames.json", Json::Object());
    s.verified = ReadJson(s.store / "verified.json", Json::Object());
    s.people = ReadJson(s.admin / "people.json", Json::Object());
    const Json trusted = ReadJson(s.admin / "trusted.json", Json::Object());
    for (auto& id : trusted.Get("ids").Items()) s.trusted.insert(id.Str());
    for (const std::string& l : Split(ReadText(s.admin / "nonces.txt"), '\n')) if (!l.empty()) s.nonces.insert(l);
    for (std::string l : Split(ReadText(s.admin / "malicious.txt"), '\n')) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (!l.empty() && l[0] != '#') s.malicious.insert(l);
    }
    for (std::string l : Split(ReadText(s.admin / "removed.txt"), '\n')) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (!l.empty() && l[0] != '#') s.removed.insert(l.substr(0, l.find(' ')));   // "<sha512>  <entry>"
    }
}

void SaveState(State& s) {
    FZ_TRACE();
    // Always written: the index also drops entries whose owner was banned since the last batch.
    WriteText(s.store / "parts.json", s.parts.Dump(true) + "\n");
    WriteText(s.store / "keys.json", s.keys.Dump(true) + "\n");
    WriteText(s.store / "renames.json", s.renames.Dump(true) + "\n");
    RebuildIndex(s);
    {
        Json pub = Json::Object();
        for (const char* list : { "logins", "entries" }) {
            Json l = Json::Object();
            for (auto& kv : s.bans.Get(list).Members()) {
                if (!Banned(s, list, kv.first)) continue;   // ended
                Json b = Json::Object();
                b.Set("until", kv.second.Get("until").Str());
                // a full ban (no appeal) and a temporary ban can't be appealed
                b.Set("appeal", kv.second.Get("appeal").AsBool(true) && kv.second.Get("until").Str().empty());
                l.Set(kv.first, b);
            }
            pub.Set(list, l);
        }
        Json less = Json::Object();   // who may not do what (the Designer says so before anything is sent)
        for (auto& kv : s.bans.Get("restricted").Members()) {
            const auto what = standing::Restricted(s.bans, kv.first, s.now);
            if (what.empty()) continue;
            Json r = Json::Object(), w = Json::Array();
            for (auto& x : what) w.Push(x);
            r.Set("what", w);
            r.Set("until", kv.second.Get("until").Str());
            less.Set(kv.first, r);
        }
        pub.Set("restricted", less);
        WriteText(s.store / "bans.json", pub.Dump(true) + "\n");
    }
    std::string e;
    WriteText(s.admin / "bans.json", s.bans.Dump(true) + "\n");
    WriteText(s.admin / "people.json", s.people.Dump(true) + "\n");
    // how far everybody is on the badge's list (their own file, so their Designer can show it)
    for (auto& kv : standing::Gather(s.store.u8string(), s.admin.u8string(), s.now)) {
        std::error_code ec;
        if (!SafeLogin(kv.first)) continue;
        const Json p = standing::ToJson(kv.second);
        Json u = User(s, kv.first);
        if (u.Get("progress").Dump(false) == p.Dump(false)) continue;
        u.Set("progress", p);
        SaveUser(s, u);
    }
    if (!s.newNonces.empty()) upload::AppendLine((s.admin / "nonces.txt").u8string(), s.newNonces.substr(0, s.newNonces.size() - 1), e);
    if (!s.review.empty()) upload::AppendLine((s.admin / "review.jsonl").u8string(), s.review.substr(0, s.review.size() - 1), e);
    if (!s.log.empty()) upload::AppendLine((s.admin / "log.jsonl").u8string(), s.log.substr(0, s.log.size() - 1), e);
}

} // namespace

SweepResult Sweep(const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy, const std::string& now, int maxEntries) {
    FZ_TRACE();
    SweepResult out;
    State s;
    LoadState(s, storeDir, adminDir, now);
    Json sw = ReadJson(s.admin / "sweep.json", Json::Object());
    int next = sw.Get("version").Str() == policy.version ? sw.Get("next").AsInt() : 0;   // a new policy starts over
    if (sw.Get("version").Str() == policy.version && sw.Get("done").AsBool(false)) {
        out.done = true;
        out.total = sw.Get("total").AsInt();
        return out;
    }
    std::vector<std::string> ids;
    std::error_code ec;
    for (auto& d : fs::directory_iterator(s.store / "entries", ec)) if (d.is_directory()) ids.push_back(d.path().filename().u8string());
    std::sort(ids.begin(), ids.end(), [](const std::string& a, const std::string& b) {
        return a.size() != b.size() ? a.size() < b.size() : a < b;   // e2 before e10
    });
    out.total = (int)ids.size();
    int i = next;
    for (; i < (int)ids.size() && out.checked < maxEntries; ++i) {
        const std::string& id = ids[i];
        upload::Bytes zip;
        std::string err;
        if (!upload::ReadFileLimited((EntryDir(s, id) / "package.zip").u8string(), 128u << 20, zip, err)) continue;
        ++out.checked;
        Json meta = ReadJson(EntryDir(s, id) / "meta.json", Json::Object());
        const std::string login = meta.Get("login").Str(), designer = meta.Get("designer_id").Str();
        const std::string sha = upload::Sha512Hex(zip);
        Json l = Json::Object();
        l.Set("sweep", policy.version);
        l.Set("entry", id);
        l.Set("time", now);
        if (s.malicious.count(sha)) {
            // definitive: deleted, the login and the Designer ID banned for good, no appeal
            Remove(s, id);
            if (!login.empty()) Ban(s, "logins", login, "uploaded a known malicious file (found by the store's sweep)", false);
            if (!designer.empty()) Ban(s, "ids", designer, "uploaded a known malicious file (found by the store's sweep)", false);
            Review(s, meta.Get("issue").AsInt(), login, "malicious (sweep) entry " + id, "known malicious SHA-512 " + sha.substr(0, 16));
            l.Set("result", "malicious");
            ++out.malicious;
        } else {
            // the package as the policy reads it: approved native plugins were judged by a person
            std::vector<upload::ZipEntry> names;
            upload::Report nr;
            upload::PackPolicy any;
            any.maxEntries = 64; any.maxEntryBytes = 64u << 20; any.maxTotalBytes = 128u << 20; any.maxRatio = 1000; any.maxNameChars = 255;
            std::vector<std::pair<std::string, upload::Bytes>> rest;
            bool natives = false;
            if (upload::ReadZipDirectory(zip, any, names, nr)) {
                for (auto& e : names) {
                    std::string n = ToLower(e.name);
                    auto ends = [&](const char* x) { size_t k = std::strlen(x); return n.size() >= k && n.compare(n.size() - k, k, x) == 0; };
                    upload::Bytes b;
                    upload::ExtractZipEntry(zip, e, b, nr);
                    if (ends(".fdpi") || ends(".fbpi")) natives = true;
                    else rest.push_back({ e.name, b });
                }
            }
            upload::ValidationResult v = upload::ValidateUpload(natives ? upload::WriteStoredZip(rest) : zip, policy);
            if (!v.Accepted()) {
                // a heuristic flag: pulled for the Formalize Manager, never an automatic ban
                std::string why;
                for (auto& f : v.report.Findings()) why += "\n- " + f.code + ": " + f.detail;
                if (!Banned(s, "entries", id)) Ban(s, "entries", id, "pulled for review by the store's sweep", true);
                Review(s, meta.Get("issue").AsInt(), login, "pulled (sweep) entry " + id, why);
                l.Set("result", "pulled");
                ++out.pulled;
            } else {
                l.Set("result", "ok");
            }
        }
        s.log += l.Dump(false) + "\n";
    }
    out.done = i >= (int)ids.size();
    sw = Json::Object();
    sw.Set("version", policy.version);
    sw.Set("next", i);
    sw.Set("total", (int)ids.size());
    sw.Set("done", out.done);
    sw.Set("updated", now);
    WriteText(s.admin / "sweep.json", sw.Dump(true) + "\n");
    s.adminChanged = true;
    SaveState(s);
    return out;
}

int RunBatchCli(const std::vector<std::string>& args, std::string& log) {
    FZ_TRACE();
    if (args.size() < 4) { log += "usage: --store-batch <issues.json> <store folder> <admin folder> <outcomes.json> [policy.json]\n"; return 2; }
    upload::Policy policy;
    std::string err;
    std::string polPath = args.size() > 4 ? args[4] : "";
    if (polPath.empty() || !upload::LoadPolicy(polPath, policy, err)) { log += "policy: " + err + "\n"; return 2; }
    {
        // the live policy (the scheduled refresh's, store/policy.json) is the shipped one made stricter
        upload::Policy live;
        std::string e2;
        const std::string livePath = (fs::u8path(args[1]) / "policy.json").u8string();
        if (fs::exists(fs::u8path(livePath)) && upload::LoadPolicy(livePath, live, e2) && live.version.rfind(policy.version, 0) == 0) {
            policy = live;
            log += "using the live policy " + live.version + "\n";
        }
    }
    Json in;
    if (!Json::Parse(ReadText(fs::u8path(args[0])), in) || !in.IsArray()) { log += "issues.json isn't a list\n"; return 2; }
    std::vector<Issue> issues;
    for (auto& i : in.Items()) {
        Issue is;
        is.number = i.Get("number").AsInt();
        is.login = i.Get("login").Str();
        is.body = i.Get("body").Str();
        is.gistOwner = i.Get("gist_owner").Str();
        is.packageBase64 = i.Get("package_b64").Str();
        is.created = i.Get("created").Str();
        issues.push_back(is);
    }
    std::time_t t = std::time(nullptr);
    std::tm g{};
    gmtime_s(&g, &t);
    char now[32];
    std::strftime(now, sizeof(now), "%Y-%m-%dT%H:%M:%SZ", &g);
    BatchResult r = RunBatch(issues, args[1], args[2], policy, now);
    Json out = Json::Array();
    for (auto& o : r.outcomes) {
        Json j = Json::Object();
        j.Set("number", o.number);
        j.Set("accepted", o.accepted);
        j.Set("label", o.label);
        j.Set("comment", o.comment);
        out.Push(j);
        log += "#" + std::to_string(o.number) + " " + o.label + ": " + o.comment + "\n";
    }
    WriteText(fs::u8path(args[3]), out.Dump(true) + "\n");
    return 0;
}

} // namespace fz::store
