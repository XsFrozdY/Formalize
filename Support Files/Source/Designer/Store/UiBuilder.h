// The UI builder (checklist 1.12): a complete UI put together from parts that are already in the store,
// everyone's and your own uploaded ones. Its checklist is what a UI needs before the store takes it
// (Data/UploadRules.h): every line gets one Widget or Window, and only a full list can be saved or shared.
#pragma once
#include "Store/Client.h"
#include <string>
#include <vector>

namespace fz::store::builder {

struct Slot {
    std::string key;                    // "widget:Player Frame Widget", "window:Bag Window"
    std::string label, group;           // "Bag Window"; "Widgets" or "Windows"
    std::vector<std::string> types;     // the frame types that fill it
};
// One line of the checklist each, from the store's own rules.
std::vector<Slot> Slots();

struct Choice { std::string slot, entry, part, name, by; };   // a part of a store entry: its 8-character ID, name and uploader
std::vector<Choice> Choices();          // kept in Support Files\Settings\store_builder.json
const Choice* Of(const std::vector<Choice>& all, const std::string& slot);
void Choose(const Choice& c);           // replaces what the line had
void Clear(const std::string& slot);    // "" = every line
// What the entry pages add: a Widget or Window goes to the first line it fits that is still free (or one of its
// own when a UI doesn't need that kind), a Component to one of its own. Returns the lines it took.
int Add(const Choice& part, const std::string& type, bool component);
bool Added(const std::string& entry, const std::string& part);
void Remove(const std::string& entry, const std::string& part);
int Filled();                           // how many lines have a part
bool Full();

// What the store has for a line: only parts the store lists, never files from this PC.
std::vector<Choice> Offers(const Slot& s, const std::vector<Entry>& index);

// Builds Support Files\Shared\<name>\ (design.fpf + info.txt) from a full checklist; every entry it uses must
// be downloaded. The parts keep their IDs and contents, so the store sees they are the ones it checked.
// Returns the folder, or "" with the reason.
std::wstring Make(const std::wstring& name, std::string& error);
// The entries the checklist uses that aren't on this PC yet.
std::vector<std::string> Missing();

} // namespace fz::store::builder
