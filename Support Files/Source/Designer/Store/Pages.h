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
    std::string summary, banner, code;   // two lines for the list; a picture; what changed in the code (Store/CodeLog.h)
    bool shipped = false;                // came with this Designer (Support Files\Data\posts); the store adds the newer ones
};
// The posts that came with this Designer: there without the internet too.
std::vector<Post> ShippedPosts();
bool FetchPosts(std::vector<Post>& out, std::string& error);
bool FetchPostText(const Post& p, std::string& text, std::string& error);
const std::vector<std::string>& Trees();          // News, Guide, Wiki, Change Log
// Designer and Addon; News also has the Author Projects.
std::vector<std::string> Parts(const std::string& tree);
// A file a post names (its text, pictures, code), from this Designer or from the store.
bool FetchPostFile(const Post& p, const std::string& file, size_t most, std::string& data, std::string& error);
// Read state, kept in Support Files\Settings\store_read.json: a post is new until read, and
// again when its hash changes.
bool IsNew(const Post& p);
void MarkRead(const Post& p);
void MarkRead(const std::vector<Post>& posts);   // all of them at once (the button); what was read keeps its time
// News somebody opened counts for the Verified badge: each post once for each account, however often it is
// opened. Clearing the stars with the button opens nothing. Kept here until the store has counted it.
bool Opened(const Post& p, const std::string& login);     // true: the first time (login "": nobody is signed in; it waits for who signs in next)
std::vector<std::string> Adopt(const std::vector<Post>& posts, const std::string& login);   // opened while signed out, or by an older Designer: now this account's
int NotCountedYet(const std::string& login, int counted); // opened here, and not among the `counted` the store knows of
std::vector<std::string> OpenedAgain(const std::string& login, int counted);   // the store counted this many (kept); it still lacks some after a day: all of them, to be told once more
bool FirstToday();                        // true once a day: the store was opened
std::wstring ReadAgo(const Post& p, long long nowUnix);   // "Read just now", "Read 3 days ago", "" (unread)
bool AnyNew(const std::vector<Post>& posts, const std::string& tree, const std::string& part = "");

// ------------------------------------------------------------------ background jobs
// Runs fn on a worker thread; done() runs later on the UI thread through Pump().
void Run(std::function<void()> fn, std::function<void()> done = {});
// Called by the store window when the worker posts (and by the self-test to wait).
void Pump();
// From a worker thread: runs fn on the UI thread, through Pump().
void Later(std::function<void()> fn);
bool Busy();
void SetNotify(void* hwnd, unsigned msg);   // where to post when something finished

} // namespace fz::store::pages
