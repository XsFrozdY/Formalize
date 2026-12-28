// The store pages' model (see Pages.h).
#include <windows.h>
#include "Core/Clock.h"
#include "Store/Pages.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/Meta.h"
#include "Upload/common.h"
#include <algorithm>
#include <atomic>
#include <ctime>
#include <cwctype>
#include <deque>
#include <thread>

namespace fz::store::pages {

std::vector<std::string> SectionChoices() {
    FZ_TRACE();
    std::vector<std::string> s = { "All" };
    for (auto& x : Sections()) s.push_back(x);
    return s;
}

const std::vector<std::string>& SortChoices() {
    FZ_TRACE();
    static const std::vector<std::string> s = { "Recent", "A-Z", "Top Today", "Top Week", "Top Month", "Top Year", "Allstars" };
    return s;
}

namespace {
std::wstring Lower(std::wstring s) { FZ_TRACE(); for (auto& c : s) c = (wchar_t)std::towlower(c); return s; }

long long Secs(const std::string& t) {
    FZ_TRACE();
    std::tm tm{};
    if (t.size() < 19 || std::sscanf(t.c_str(), "%4d-%2d-%2d%*c%2d:%2d:%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) return 0;
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    return (long long)_mkgmtime(&tm);
}

// Every word of the search must appear somewhere (plain text, case ignored).
bool Matches(const std::wstring& hay, const std::wstring& search) {
    FZ_TRACE();
    std::wstring h = Lower(hay), w;
    std::wstring q = Lower(search) + L" ";
    for (wchar_t c : q) {
        if (c == L' ' || c == L'\t') { if (!w.empty() && h.find(w) == std::wstring::npos) return false; w.clear(); }
        else if (c >= 32) w += c;
    }
    return true;
}
} // namespace

std::vector<Entry> Browse(const std::vector<Entry>& all, const std::string& section, const std::string& sort, const std::wstring& search,
                          const std::string& now) {
    FZ_TRACE();
    std::vector<Entry> out;
    long long n = Secs(now), window = 0;
    if (sort == "Top Today") window = 86400;
    else if (sort == "Top Week") window = 7 * 86400;
    else if (sort == "Top Month") window = 31 * 86400;
    else if (sort == "Top Year") window = 366 * 86400;
    std::wstring q = search.size() > 200 ? search.substr(0, 200) : search;
    for (auto& e : all) {
        // Addition.md: every upload's Components are in the Component section too, not only Component uploads
        if (section != "All" && !section.empty() && e.section != section && !(section == "Components" && !e.components.empty())) continue;
        std::string comps;
        for (auto& c : e.components) comps += " " + c.name;
        if (!q.empty() && !Matches(Widen(e.name + " " + e.description + " " + e.login + " " + e.section + comps), q)) continue;
        // "Top <period>": entries made or updated in that time (likes and downloads have no dates)
        if (window && n && Secs(e.updated) < n - window) continue;
        out.push_back(e);
    }
    auto score = [](const Entry& e) { return e.likes * 3 + e.downloads + e.comments; };
    if (sort == "A-Z") std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return Lower(Widen(a.name)) < Lower(Widen(b.name)); });
    else if (sort == "Recent") std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.updated > b.updated; });
    else std::stable_sort(out.begin(), out.end(), [&](const Entry& a, const Entry& b) { return score(a) > score(b); });
    return out;
}

std::vector<UserRow> Users(const std::vector<Entry>& all, const std::wstring& search, const std::string& section, const std::string& sort,
                           const std::string& now) {
    FZ_TRACE();
    // the same Section and period rules as entries
    std::vector<Entry> shown = Browse(all, section, sort, L"", now);
    std::map<std::string, UserRow> m;
    for (auto& e : shown) {
        if (e.login.empty()) continue;
        UserRow& u = m[e.login];
        u.login = e.login;
        ++u.entries;
        u.likes += e.likes;
        u.comments += e.comments;
        u.downloads += e.downloads;
        if (e.updated > u.updated) u.updated = e.updated;
    }
    std::vector<UserRow> out;
    for (auto& kv : m) if (search.empty() || Matches(Widen(kv.first), search)) out.push_back(kv.second);
    if (sort == "Recent") std::stable_sort(out.begin(), out.end(), [](const UserRow& a, const UserRow& b) { return a.updated > b.updated; });
    else if (sort != "A-Z") std::stable_sort(out.begin(), out.end(), [](const UserRow& a, const UserRow& b) {
        return a.likes * 3 + a.downloads + a.comments > b.likes * 3 + b.downloads + b.comments; });
    return out;
}

// ------------------------------------------------------------------ posts

const std::vector<std::string>& Trees() { FZ_TRACE(); static const std::vector<std::string> t = { "News", "Guide", "Wiki", "Change Log" }; return t; }
std::vector<std::string> Parts(const std::string& tree) {
    FZ_TRACE();
    std::vector<std::string> p = { "Designer", "Addon" };
    if (tree == "News") p.push_back("Author Projects");
    return p;
}

namespace {
void ReadPosts(const std::string& text, bool shipped, std::vector<Post>& out) {
    FZ_TRACE();
    Json j;
    if (!Json::Parse(text, j)) return;
    for (auto& p : j.Get("posts").Items()) {
        Post x;
        x.id = p.Get("id").Str(); x.tree = p.Get("tree").Str(); x.part = p.Get("part").Str(); x.title = p.Get("title").Str();
        x.time = p.Get("time").Str(); x.chapter = p.Get("chapter").Str(); x.file = p.Get("file").Str(); x.hash = p.Get("hash").Str();
        x.summary = p.Get("summary").Str(); x.banner = p.Get("banner").Str(); x.code = p.Get("code").Str();
        x.shipped = shipped;
        if (x.id.empty() || x.file.rfind("posts/", 0) != 0 || x.file.find("..") != std::string::npos) continue;
        const auto had = std::find_if(out.begin(), out.end(), [&](const Post& o) { return o.id == x.id; });
        if (had == out.end()) out.push_back(x);
        else if (had->hash != x.hash) *had = x;   // (the store has a newer text of it)
    }
}
} // namespace

std::vector<Post> ShippedPosts() {
    FZ_TRACE();
    std::vector<Post> out;
    std::string text;
    if (paths::ReadFile(paths::Support(L"Data\\posts\\index.json"), text)) ReadPosts(text, true, out);
    return out;
}

bool FetchPostFile(const Post& p, const std::string& file, size_t most, std::string& data, std::string& error) {
    FZ_TRACE();
    // only what lies in the posts' own folder, by its plain name
    if (file.rfind("posts/", 0) != 0 || file.find("..") != std::string::npos || file.find_first_of(":\\?#%") != std::string::npos) { error = "not a post's file"; return false; }
    if (p.shipped) {
        std::wstring path = paths::Support(L"Data\\" + Widen(file));
        std::replace(path.begin(), path.end(), L'/', L'\\');
        if (paths::ReadFile(path, data) && data.size() <= most) return true;
        error = "it isn't in Support Files";
        return false;
    }
    net::Request r;
    r.url = FileUrl(file);
    r.maxBytes = most;
    net::Response res = net::Send(r);
    if (!res.Ok()) { error = res.error; return false; }
    data = res.body;
    return true;
}

bool FetchPosts(std::vector<Post>& out, std::string& error) {
    FZ_TRACE();
    out = ShippedPosts();
    net::Response r = net::Get(FileUrl("posts/index.json"));
    if (!r.Ok()) { error = "The posts couldn't be loaded: " + r.error; return false; }
    Json j;
    if (!Json::Parse(r.body, j)) { error = "The posts' list isn't readable."; return false; }
    ReadPosts(r.body, false, out);
    return true;
}

bool FetchPostText(const Post& p, std::string& text, std::string& error) {
    FZ_TRACE();
    return FetchPostFile(p, p.file, 256 * 1024, text, error);
}

namespace {
std::mutex g_readLock;
std::wstring ReadFile() { FZ_TRACE(); return paths::Support(L"Settings\\store_read.json"); }
Json LoadRead() {
    FZ_TRACE();
    std::string s;
    paths::ReadFile(ReadFile(), s);
    Json j;
    if (!Json::Parse(s, j) || !j.IsObject()) j = Json::Object();
    return j;
}
} // namespace

bool IsNew(const Post& p) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    const Json all = LoadRead();   // kept: r points into it
    const Json& r = all.Get(p.id);
    return !r.IsObject() || r.Get("hash").Str() != p.hash;
}

void MarkRead(const Post& p) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    Json j = LoadRead();
    Json r = Json::Object();
    r.Set("hash", p.hash);
    r.Set("at", (double)clock::SecondsOrPc());
    j.Set(p.id, r);
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(ReadFile(), j.Dump(true));
}

void MarkRead(const std::vector<Post>& posts) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    Json j = LoadRead();
    for (auto& p : posts) {
        if (j.Get(p.id).IsObject() && j.Get(p.id).Get("hash").Str() == p.hash) continue;
        Json r = Json::Object();
        r.Set("cleared", true);
        r.Set("hash", p.hash);
        r.Set("at", (double)clock::SecondsOrPc());
        j.Set(p.id, r);
    }
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(ReadFile(), j.Dump(true));
}

namespace {
bool Has(const Json& list, const std::string& id) { FZ_TRACE(); for (auto& x : list.Items()) if (x.Str() == id) return true; return false; }
Json VisitsOf(const Json& all, const std::string& login) { FZ_TRACE(); const Json& v = all.Get("visits").Get(login); return v.IsArray() ? v : Json::Array(); }
void Keep(Json& all, const std::string& login, const Json& list) {
    FZ_TRACE();
    Json v = all.Get("visits").IsObject() ? all.Get("visits") : Json::Object(), at = all.Get("visits_at").IsObject() ? all.Get("visits_at") : Json::Object();
    v.Set(login, list);
    at.Set(login, (double)clock::SecondsOrPc());
    all.Set("visits", v);
    all.Set("visits_at", at);
}
bool SaveRead(const Json& all) { FZ_TRACE(); paths::EnsureDir(paths::Support(L"Settings")); return paths::WriteFileAtomic(ReadFile(), all.Dump(true)); }
} // namespace

bool Opened(const Post& p, const std::string& login) {
    FZ_TRACE();
    if (p.tree != "News") return false;
    std::lock_guard<std::mutex> l(g_readLock);
    Json all = LoadRead(), mine = VisitsOf(all, login);
    if (Has(mine, p.id)) return false;
    mine.Push(p.id);
    // One more than was known, whoever's PC the others were opened on (see NotCountedYet).
    Json know = all.Get("visits_known").IsObject() ? all.Get("visits_known") : Json::Object(), k = Json::Object();
    const Json was = know.Get(login);
    const bool soon = (double)clock::SecondsOrPc() - all.Get("visits_at").Get(login).AsNumber() < 24 * 3600;
    k.Set("counted", was.Get("counted").AsInt());
    k.Set("expect", std::max({ was.Get("counted").AsInt(), (int)mine.size() - 1, soon ? was.Get("expect").AsInt() : 0 }) + 1);
    know.Set(login, k);
    all.Set("visits_known", know);
    Keep(all, login, mine);
    return SaveRead(all);
}

std::vector<std::string> Adopt(const std::vector<Post>& posts, const std::string& login) {
    FZ_TRACE();
    std::vector<std::string> fresh;
    if (login.empty() || posts.empty()) return fresh;
    std::lock_guard<std::mutex> l(g_readLock);
    Json all = LoadRead(), mine = VisitsOf(all, login);
    const Json nobody = VisitsOf(all, "");
    const bool first = !all.Get("visits_from_marks").AsBool(false);   // older Designers only kept when a post was read
    for (auto& p : posts) {
        if (p.tree != "News" || Has(mine, p.id)) continue;
        const Json r = all.Get(p.id);
        if (!Has(nobody, p.id) && !(first && r.IsObject() && !r.Get("cleared").AsBool(false))) continue;
        mine.Push(p.id);
        fresh.push_back(p.id);
    }
    if (fresh.empty() && !first) return fresh;
    if (nobody.size()) Keep(all, "", Json::Array());
    if (!fresh.empty()) Keep(all, login, mine);
    all.Set("visits_from_marks", true);
    if (!SaveRead(all)) fresh.clear();
    return fresh;
}

int NotCountedYet(const std::string& login, int counted) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    const Json all = LoadRead();
    const bool soon = (double)clock::SecondsOrPc() - all.Get("visits_at").Get(login).AsNumber() < 24 * 3600;   // later the store's own number is the truth
    return std::max({ 0, (int)VisitsOf(all, login).size() - counted, soon ? all.Get("visits_known").Get(login).Get("expect").AsInt() - counted : 0 });
}

std::vector<std::string> OpenedAgain(const std::string& login, int counted) {
    FZ_TRACE();
    std::vector<std::string> out;
    std::lock_guard<std::mutex> l(g_readLock);
    Json all = LoadRead();
    const Json mine = VisitsOf(all, login);
    if (!login.empty() && all.Get("visits_known").Get(login).Get("counted").AsInt() != counted) {
        Json know = all.Get("visits_known").IsObject() ? all.Get("visits_known") : Json::Object(), k = know.Get(login).IsObject() ? know.Get(login) : Json::Object();
        k.Set("counted", counted);
        know.Set(login, k);
        all.Set("visits_known", know);
        SaveRead(all);
    }
    if (login.empty() || (int)mine.size() <= counted || (double)clock::SecondsOrPc() - all.Get("visits_at").Get(login).AsNumber() < 24 * 3600) return out;
    for (auto& x : mine.Items()) out.push_back(x.Str());
    Keep(all, login, mine);   // (once a day at most)
    if (!SaveRead(all)) out.clear();
    return out;
}

bool FirstToday() {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    Json j = LoadRead();
    const std::string today = (clock::Synced() ? clock::Utc() : upload::UtcNow()).substr(0, 10);
    if (j.Get("visited").Str() == today) return false;
    j.Set("visited", today);
    paths::EnsureDir(paths::Support(L"Settings"));
    return paths::WriteFileAtomic(ReadFile(), j.Dump(true));
}

std::wstring ReadAgo(const Post& p, long long now) {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_readLock);
    const Json all = LoadRead();   // kept: r points into it
    const Json& r = all.Get(p.id);
    if (!r.IsObject()) return L"";
    long long d = now - (long long)r.Get("at").AsNumber();
    if (d < 60) return L"Read just now";
    if (d < 3600) return L"Read " + std::to_wstring(d / 60) + (d / 60 == 1 ? L" minute ago" : L" minutes ago");
    if (d < 86400) return L"Read " + std::to_wstring(d / 3600) + (d / 3600 == 1 ? L" hour ago" : L" hours ago");
    return L"Read " + std::to_wstring(d / 86400) + (d / 86400 == 1 ? L" day ago" : L" days ago");
}

bool AnyNew(const std::vector<Post>& posts, const std::string& tree, const std::string& part) {
    FZ_TRACE();
    for (auto& p : posts) if (p.tree == tree && (part.empty() || p.part == part) && IsNew(p)) return true;
    return false;
}

// ------------------------------------------------------------------ background jobs

namespace {
std::mutex g_jobs;
std::deque<std::function<void()>> g_done;
std::atomic<int> g_running{ 0 };
HWND g_notify = nullptr;
UINT g_msg = 0;
} // namespace

void SetNotify(void* hwnd, unsigned msg) { FZ_TRACE(); g_notify = (HWND)hwnd; g_msg = msg; }

void Run(std::function<void()> fn, std::function<void()> done) {
    FZ_TRACE();
    ++g_running;
    std::thread([fn, done] {
        try { fn(); } catch (...) {}
        {
            std::lock_guard<std::mutex> l(g_jobs);
            g_done.push_back(done ? done : [] {});
        }
        --g_running;
        if (g_notify) PostMessageW(g_notify, g_msg, 0, 0);
    }).detach();
}

void Later(std::function<void()> fn) {
    FZ_TRACE();
    { std::lock_guard<std::mutex> l(g_jobs); g_done.push_back(std::move(fn)); }
    if (g_notify) PostMessageW(g_notify, g_msg, 0, 0);
}

void Pump() {
    FZ_TRACE();
    std::deque<std::function<void()>> todo;
    {
        std::lock_guard<std::mutex> l(g_jobs);
        todo.swap(g_done);
    }
    for (auto& f : todo) f();
}

bool Busy() {
    FZ_TRACE();
    std::lock_guard<std::mutex> l(g_jobs);
    return g_running > 0 || !g_done.empty();
}

} // namespace fz::store::pages
