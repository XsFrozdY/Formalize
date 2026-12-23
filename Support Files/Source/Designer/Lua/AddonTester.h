// The addon tester (checklist 1.15): runs Support Files\Data\addon_tester.lua in the
// built-in Lua 5.1 against an addon folder (and optionally an Export.lua), with stand-in
// WoW functions. Output goes to Support Files\Logs\addon_test.log.
#pragma once
#include <string>

namespace fz::addontest {

// Returns 0 when the addon loaded and ran with no Lua errors, 1 when it had errors,
// 2 when the tester itself could not run. `output` gets the report.
int Run(const std::wstring& addonFolder, const std::wstring& exportLua, std::string& output);

} // namespace fz::addontest
