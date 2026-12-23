// "Import from game" (checklist 0.7): brings the addon's reports (FormalizeDB.reports in the game's
// saved settings, WTF\Account\...\SavedVariables\Formalize_Addon.lua) into the Designer, adds new
// ones to Support Files\Logs\game_reports.log, and shows each one: the element it names is
// selected, centred and outlined in red on the canvas.
//
// It also brings back what the player changed in game (Part 3): FormalizeDB.forDesigner holds one
// line per moved / resized / adjusted frame under its permanent ID, FormalizeDB.forDesignerSettings
// the settings they chose; applied to the open design as one undo step.
#pragma once
#include <map>
#include <string>
#include <vector>
#include <windows.h>

namespace fz::gamereports {

struct GameReport {
    std::string text;        // the whole report, as the addon wrote it
    std::string title;       // its first line
    std::string code;        // "3-Ab12Cd34" (the function's ID)
    std::string elementId;   // the design element it names ("Design element: ... (ID)"), or ""
    std::string elementPath;
};

// The strings of the ["reports"] list in one saved-variables file's text.
std::vector<GameReport> Parse(const std::string& savedVariables);
// Every report in every account's saved settings under the WoW folder, oldest first, no repeats.
std::vector<GameReport> Read(const std::wstring& wowRoot);
// Adds the ones the log hasn't got yet; returns how many were new.
int Log(const std::vector<GameReport>& reports);
// Marks the element of a report on the canvas (true when the open project has it).
bool Show(const GameReport& r);
// What the player changed in game: { ID -> "dx=..;dy=..;scale=..;alpha=..;stack=..;shown=.." },
// and the chosen settings "key=value;key=value".
struct GameChanges {
    std::map<std::string, std::string> frames;
    std::string settings;
};
GameChanges ParseChanges(const std::string& savedVariables);
// From the newest saved-settings file under the WoW folder (FormalizeDB is account-wide).
GameChanges ReadChanges(const std::wstring& wowRoot);
// How many of the changed frames are in the open project.
int CountChanges(const GameChanges& c);
// Moves / scales each frame's shapes, sets its opacity, Stack level and "shown when", and merges
// the chosen settings into every UI's starting settings. Returns how many items changed (no undo
// step: the caller makes it).
int ApplyChanges(const GameChanges& c);
// The toolbar button / menu entry.
void Run(HWND owner);

} // namespace fz::gamereports
