// Export (checklist 1.11): finds Interface\AddOns, installs or updates the addon,
// asks about hidden items, shows what everything becomes, and writes the design
// into the addon's one export file so /reload picks it up.
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::exporter {

// Searches below a WoW Forever folder for Interface\AddOns (any letter case,
// skipping Data, Cache, Logs and WTF, up to 7 levels deep).
bool FindAddOns(const std::wstring& root, std::wstring& addons);

// "Installed", "Updated" or "Up to date" (or an error text).
std::wstring InstallAddon(const std::wstring& addons, bool& ok);
// Takes an exported design out of that WoW folder (and out of Available and the installed registry).
bool RemoveFromGame(const std::string& designId, const std::string& addonFolder, std::wstring& report);

// The design as a Lua table (the addon reads it).
std::string DesignToLua(const Document& doc, const std::string& name, bool deactivateHidden);

// What every item becomes, for the list before exporting.
std::vector<std::wstring> Describe(const Document& doc);

// Writes the design and rebuilds the export file. Returns false with a reason.
bool Write(const Document& doc, const std::wstring& addons, const std::string& name, bool deactivateHidden, std::wstring& message);

// Command line: --export <project.fpf> <wow folder> [design name]. Never meant for the real game folder in tests.
int Silent(const std::wstring& project, const std::wstring& wowFolder, const std::wstring& name);

// An export only for the live preview (Lua/LiveGame.h): nothing is put on the list of what is installed.
void SetPrivate(bool on);

bool Diagnostics();          // writes everything read to the log
void SetDiagnostics(bool on);

} // namespace fz::exporter
