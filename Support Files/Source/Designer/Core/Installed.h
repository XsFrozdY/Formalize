// The local "installed" registry (checklist Part 6): one list in Support Files of everything
// Formalize has put somewhere — store downloads, designs exported into a WoW folder, and the
// addon itself. My Stuff lists it, the .faf Available list follows it (a design taken out of
// the game leaves Available), and the addon installer records what it installed where.
#pragma once
#include <string>
#include <vector>

namespace fz::installed {

struct Item {
    std::string kind;      // "store" (a download), "design" (exported into a WoW folder), "addon"
    std::string id;        // store: entry id; design: its safe name; addon: Formalize_Addon
    std::string name, section, version, sha512;
    std::string folder;    // where it is (UTF-8): the download folder, or the addon folder in WoW
    std::string wow;       // design / addon: the WoW folder
    std::string when;      // last installed or exported (UTC)
};

std::vector<Item> List(const std::string& kind = "");
void Put(const Item& item);                                   // adds or replaces (same kind, id and folder)
bool Remove(const std::string& kind, const std::string& id, const std::string& folder = "");

} // namespace fz::installed
