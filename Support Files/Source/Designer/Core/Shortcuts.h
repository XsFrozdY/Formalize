// The Designer's keys, all changeable in Options (Shortcuts). Kept in the settings as "keys.<id>" = "Ctrl+S".
#pragma once
#include <string>
#include <vector>
#include <windows.h>

namespace fz::shortcuts {

struct Command { const char* id; const wchar_t* label; const char* start; };   // start: the key it comes with, "" = none
const std::vector<Command>& All();
std::string Key(const std::string& id);                  // "Ctrl+Shift+S", "" = none
std::wstring Hint(const std::string& id);                // " (Ctrl+S)" for a help text, "" without a key
void Set(const std::string& id, const std::string& key); // takes the key from the command that had it
void Reset();
std::string Of(UINT vk, int mods);                       // the key just pressed, by its name; "" for Ctrl, Shift or Alt alone
std::string Find(UINT vk, int mods);                     // the command it belongs to, or ""

} // namespace fz::shortcuts
