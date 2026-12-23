// What the store pages show, without the drawing (checklist Part 6): browsing (Section, Sort,
// Search), users, posts with their read state, and the jobs that fetch from the store in the
// background so the Designer never waits on the internet.
#pragma once
#include "Store/Client.h"
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace fz::store::pages {

// "All" plus the store's sections.
std::vector<std::string> SectionChoices();
const std::vector<std::string>& SortChoices();   // Recent, A-Z, Top Today, Top Week, Top Month, Top Year, Allstars

// Search is text only: it is matched as plain words against names, descriptions and users,
// never run or turned into a query.
std::vector<Entry> Browse(const std::vector<Entry>& all, const std::string& section, const std::string& sort, const std::wstring& search,
                          const std::string& nowUtc);
struct UserRow { std::string login, updated; int entries = 0, likes = 0, comments = 0; long long downloads = 0; };
// Users with entries in the section ("All": any), sorted like entries (A-Z, Recent, Top ...).
std::vector<UserRow> Users(const std::vector<Entry>& all, const std::wstring& search, const std::string& section = "All",
                           const std::string& sort = "A-Z", const std::string& nowUtc = "");

// ------------------------------------------------------------------ posts (Home)
struct Post {
    std::string id, tree, part, title, time, chapter, file, hash;   // tree: News / Guide / Wiki / Change Log
};
bool FetchPosts(std::vector<Post>& out, std::string& error);
bool FetchPostText(const Post& p, std::string& text, std::string& error);
const std::vector<std::string>& Trees();          // News, Guide, Wiki, Change Log
const std::vector<std::string>& Parts();          // Designer, Addon, Bridge, Author Projects
// Read state, kept in Support Files\Settings\store_read.json: a post is new until read, and
// again when its hash changes.
bool IsNew(const Post& p);
void MarkRead(const Post& p);
std::wstring ReadAgo(const Post& p, long long nowUnix);   // "Read just now", "Read 3 days ago", "" (unread)
bool AnyNew(const std::vector<Post>& posts, const std::string& tree, const std::string& part = "");

// ------------------------------------------------------------------ background jobs
// Runs fn on a worker thread; done() runs later on the UI thread through Pump().
void Run(std::function<void()> fn, std::function<void()> done = {});
// Called by the store window when the worker posts (and by the self-test to wait).
void Pump();
bool Busy();
void SetNotify(void* hwnd, unsigned msg);   // where to post when something finished

} // namespace fz::store::pages
