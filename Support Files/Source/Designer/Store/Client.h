// The Designer's side of the store (checklist Part 6, 1.12): read the store's files, sign in
// with GitHub, and send requests through a local outbox that survives restarts and waits when
// GitHub says "too many requests". Every address comes from Support Files\Data\store.json, so
// the store can move without a rebuild (and the self-test can point it at a local server).
#pragma once
#include "Core/Json.h"
#include "Core/Net.h"
#include <atomic>
#include <map>
#include <string>
#include <vector>

namespace fz::store {

struct Config {
    std::string repo = "XsFrozdY/Formalize";   // owner/name of the repository the store is read from
    std::string branch = "store";     // (the workflow puts the approved files there)
    std::string rawBase = "https://raw.githubusercontent.com";
    std::string apiBase = "https://api.github.com";
    std::string webBase = "https://github.com";
    std::string clientId;                                    // the GitHub OAuth App (device flow); empty = sign-in not set up
};
const Config& GetConfig();
void ReadConfigAgain();                                      // after store.json changed
void SetConfigForTest(const Config* c);                      // null = back to store.json
std::string FileUrl(const std::string& pathInRepo);          // a store file's raw address

// ------------------------------------------------------------------ the Designer's ID
// Dev state (a build made by build.bat: Support Files\Settings\dev.state) skips making the ID
// on start; User state (the copy pushed to GitHub) makes it once, on its first start, in the
// background. The ID is the install identity's (Upload/identity.h): made from the system's random
// source in C++, and only the finished key and ID are kept.
bool DevState();
void IdentityOnStart();

// ------------------------------------------------------------------ reading
struct Entry {
    std::string id, name, section, login, designerId, description, created, updated, sha512, package, preview;
    std::string author;   // the shown name: the login, or the name it was changed to
    bool verified = false;   // it carries the Verified badge
    int version = 1, likes = 0, dislikes = 0, comments = 0;
    long long bytes = 0, downloads = 0, views = 0;
    // Addition.md: every Component of the entry (the store's Component section), and whether it is a
    // Store-Made Package (only parts already in the store, crediting the entries they came from)
    struct Component { std::string id, name, kind, in; };
    std::vector<Component> components;
    struct Frame { std::string id, name, type; };
    std::vector<Frame> frames;   // its Widgets and Windows, for the UI builder (Store/UiBuilder.h)
    bool storeMade = false;
    std::vector<std::string> madeFrom;
};
// verified: the logins with the badge.
bool FetchIndex(std::vector<Entry>& out, std::string& error, std::atomic<bool>* cancel = nullptr, std::vector<std::string>* verified = nullptr);
// Fetches an entry's package with the background script (Store/Fetch.h), checks it is the one the store lists (SHA-512) and passes the
// local checks, and unpacks it into Support Files\Downloads\<id>. Recorded for My Stuff.
bool Download(const Entry& e, std::string& error, std::function<void(const net::Progress&)> progress = {}, std::atomic<bool>* cancel = nullptr);

struct Installed { std::string id, name, section, sha512, folder; int version = 0; };

// A store file as JSON (users/<login>.json, bans.json, entries/<id>/meta.json).
// When the store's index names another live policy version: fetches store/policy.json, checks the
// store's signature (policy.sig) and that it builds on the shipped policy, and uses it from then on.
bool UpdatePolicy(const std::string& version);
bool FetchJson(const std::string& pathInRepo, Json& out, std::string& error);
std::vector<Installed> InstalledList();
bool RemoveInstalled(const std::string& id);                 // only the local copy

// ------------------------------------------------------------------ signing in
// GitHub's sign-in for desktop programs: the Designer shows the code, the user confirms it on
// github.com. Only the login name is kept (never the e-mail); the token is kept with Windows'
// DPAPI for this Windows user.
struct DeviceCode { std::string deviceCode, userCode, verificationUri; int interval = 5, expiresIn = 900; };
bool StartLogin(DeviceCode& out, std::string& error, const std::string& scope = "public_repo gist");
// One check: true and login set when done; false with error "pending" while waiting.
bool PollLogin(const DeviceCode& dc, std::string& login, std::string& error);
std::string SignedInAs();                                    // "" when signed out
void SignOut();
std::string Token();                                         // for GitHub's own address only

// ------------------------------------------------------------------ the outbox
struct OutboxItem {
    std::string id;                                          // local, for the list
    std::string kind;                                        // upload, update, delete, like, dislike, comment, report, appeal, visit
    std::map<std::string, std::string> fields;
    std::string packageFolder;                               // upload / update: the Shared package folder
    std::string state = "waiting";                           // waiting, sent, accepted, rejected
    int issue = 0, attempts = 0;
    long long nextTry = 0;                                   // unix seconds
    std::string note;                                        // the last error, or the store's answer
};
std::vector<OutboxItem> Outbox();
std::string Queue(const OutboxItem& item);                   // adds; returns its id
// Sends what is due, in order. Stops at the first "too many requests" (it waits, growing).
// Returns how many were sent.
int SendDue(std::string& log, bool visitsNow = false);   // visitsNow: opened News doesn't wait for more
// "Queued as #4812, 3 ahead of you" for a sent item, from the open store issues.
std::string PlaceInLine(int issue, std::string& error);
// Reads the answers of sent items: accepted / rejected with the store's reason.
int RefreshStatus(std::string& log);

} // namespace fz::store
