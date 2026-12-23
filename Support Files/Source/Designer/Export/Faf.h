// Formalize.faf, the addon's list of designs (checklist 0.5): what is Available and
// what is Active, grouped as UI, Widgets and Windows, each entry with its name, its
// type and who made it. An entry is in exactly one place: Export adds a design's
// entries to Available, and the Active choices read back from the game's saved
// settings (FormalizeDB.activeSet) move them to Active.
#pragma once
#include <string>

namespace fz {
class Document;

namespace faf {

// Writes <addon>\Slots\designs\<safe>.items for this export (one line per entry).
bool SaveItems(const Document& doc, const std::wstring& addonFolder, const std::wstring& safeName);
// Rebuilds <addon>\Formalize.faf from every design's .items and the saved Active choices.
// wowRoot is the folder holding WTF (may be empty: then nothing counts as Active).
bool Rebuild(const std::wstring& addonFolder, const std::wstring& wowRoot);
// The text of the list (also used by tests).
std::string Text(const std::wstring& addonFolder, const std::wstring& wowRoot);

} // namespace faf
} // namespace fz
