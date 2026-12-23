// Builds the ready-made UIs with the Designer's own tools. The generator script hands over a plan (what
// goes where, as a project); this opens the Designer without showing it and works through the plan the
// way a person would: the Draw tool is clicked and dragged point by point, the Shape list and its
// settings make the parametric shapes, the Text tool places texts, the Pathing tool gets its two clicks,
// Effects come from the effect library, keyframes go into the timeline's channels, and the UI's Layouts
// arrange the Widgets. What is saved is what the tools made.
#pragma once
#include <string>
#include <vector>

namespace fz { class MainWindow; }

namespace fz::uimaker {

// Reads `plan` (.fpf), builds it with the tools and saves it as `out` (.fpf). 0 = everything was made and
// matches the plan. The log says how many clicks and drags it took and what differs.
int Make(MainWindow& win, const std::wstring& plan, const std::wstring& out, std::string& log);

} // namespace fz::uimaker
