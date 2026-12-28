// Which tool works in which of the canvas' three modes: one table, used by the toolbar's icons,
// the shortcuts, the canvas' input and the panels.
#pragma once
#include "App.h"
#include <string>

namespace fz::modes {

enum class Mode { Edit, Preview, Live };

Mode Now();
const wchar_t* Name(Mode m);
const char* IdOf(ToolId t);                              // "draw", ... (the icon's and the shortcut's id)
bool Allowed(const std::string& id, Mode m);             // what the table doesn't name works everywhere
inline bool Allowed(ToolId t, Mode m) { return Allowed(IdOf(t), m); }
// The same for the mode the canvas is in; when it isn't allowed, the status bar says why.
bool May(const std::string& id);
std::wstring Why(const std::string& id, Mode m);         // why not ("" when it is allowed)
std::wstring WorksIn(const std::string& id);             // "Works in Edit and Preview."
std::wstring Letters(const std::string& id);             // "E P", for the mark on its icon

} // namespace fz::modes
