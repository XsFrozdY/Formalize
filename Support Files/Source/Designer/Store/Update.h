// Updating Formalize itself: the Designer, the addon and what the store shows. The store repository keeps
//   update/update.json        { format, time, parts: { designer: [ { path, sha512, bytes } ], addon: [...], store: [...] } }
//   update/update.sig         the store's signature of it (needed as soon as the store's key ships)
//   update/files/<sha512>     every file once, by its content
// Only files that differ from this folder's are fetched. They are swapped in after every one of them has
// arrived and matches its SHA-512; anything that goes wrong puts the old files back.
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace fz::update {

struct File { std::string path, sha512; long long bytes = 0; };
struct Part {
    std::string key;            // designer, addon, store
    std::wstring name;          // Designer, Addon, Store
    std::vector<File> files;    // only the ones to fetch
    long long bytes = 0, done = 0;
    double speed = 0;
    std::wstring now;           // "Waiting", a file's name, "Done"
};
struct Plan { std::string time; std::vector<Part> parts; std::vector<std::string> gone; };   // parts: only those with something new

// The part a file belongs to ("" = no update may write it). path: from the program's folder, with '/'.
std::string PartOf(const std::string& path);
// What is new in the store. error = why it couldn't be found out; an empty plan = everything is up to date.
bool Check(Plan& out, std::string& error, std::atomic<bool>* cancel = nullptr);
// Fetches and swaps in. changed() after every step (from the calling thread).
bool Apply(Plan& plan, const std::function<void()>& changed, std::string& error, std::atomic<bool>* cancel = nullptr);
std::string InstalledTime();    // when this folder's files were released ("" = never said)
void CleanUp();                 // the replaced files of the last update, at the next start

// --make-update <program folder> <store repository folder>: writes update\ from a finished build.
bool Make(const std::wstring& root, const std::wstring& repo, std::string& log);

} // namespace fz::update
