// Store-Made Packages (Addition.md): pick Components from entries in the store and package them
// together as your own package. It isn't an upload of new work: the store sees every Component is
// unchanged from an entry already there, skips the upload requirements and credits the entries.
#pragma once
#include <string>
#include <vector>

namespace fz::store {

struct Pick {
    std::string entry;       // store entry ID ("e12")
    std::string component;   // the Component's 8-character ID
    std::string name;        // shown in the list
};

// The current picks (kept in Support Files\Settings\store_picks.json).
std::vector<Pick> Picks();
void SetPicks(const std::vector<Pick>& p);
bool IsPicked(const std::string& entry, const std::string& component);
void TogglePick(const Pick& p);

// Builds Support Files\Shared\<name>\ (design.fpf + info.txt + store_made.json) from the picks;
// every picked entry must be downloaded. Returns the folder, or "" with the reason in `error`.
std::wstring MakeStoreMadePackage(const std::vector<Pick>& picks, const std::wstring& name, std::string& error);
// True for a package folder made by MakeStoreMadePackage.
bool IsStoreMadeFolder(const std::wstring& folder);

} // namespace fz::store
