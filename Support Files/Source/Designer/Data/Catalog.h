// Editable data catalogues in Support Files\Data (checklist 1.16): bar sources,
// text sources, frame types, setting keys, settings sections.
// Line format: Menu/Path/Label|id|extra   ("#" starts a comment)
#pragma once
#include "Ui/PopupMenu.h"
#include <string>
#include <vector>

namespace fz {

struct CatalogEntry {
    std::string path;    // "UF/Player/Player Name"
    std::string id;      // "uf.player.name"
    std::string extra;   // sample value, or setting spec
    std::string Label() const;   // last part of the path
};

class Catalog {
public:
    static const Catalog& Get(const std::string& name);   // "bar_sources", ...
    static void ReloadAll();
    const std::vector<CatalogEntry>& Entries() const { return entries_; }
    const CatalogEntry* Find(const std::string& id) const;
    std::vector<MenuItem> Menu(const std::string& current = "") const;
private:
    std::vector<CatalogEntry> entries_;
};

} // namespace fz
