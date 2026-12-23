#pragma once
// The built-in preset generator (checklist 1.15):
//   "Formalize Designer.exe" --make-presets <Elements folder>
// Runs Support Files\Data\preset_gen.lua with the built-in Lua 5.1. The script builds each Element as a
// small project and hands it over with emit(); this side gives every bar its Pathing line with the
// Designer's own code (MakeBarPath), checks the file loads as a project, and writes it. Files written
// last time (listed in generated_by_formalize.txt) are removed first; the user's own files stay.
#include <string>
#include <vector>

namespace fz::presetgen {

// Returns 0 when everything was written, 1 when some Elements failed, 2 when the script didn't run.
// The report goes to Support Files\Logs\preset_gen.log and into `log`.
// The complete UIs go to <outFolder>\..\Store\<Name>\ (design.fpf, info.txt); their design files are listed in
// uiDesigns, so the caller can draw thumbnail.png for each.
struct UiPlan { std::wstring plan, out; };   // a complete UI: the plan of it, and the file it becomes (Ui/UiMaker.h)
int Run(const std::wstring& outFolder, std::string& log, std::vector<UiPlan>* uiPlans = nullptr, const std::wstring& plansFolder = L"");

} // namespace fz::presetgen
