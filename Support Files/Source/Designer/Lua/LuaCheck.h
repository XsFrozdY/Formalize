// Checks for custom Lua code (checklist 1.8 Custom Element, 0.10): blocked names
// and syntax, using the built-in Lua 5.1.
#pragma once
#include <string>

namespace fz::lua {

// Empty when fine; otherwise "Line 3: 'loadstring' is not allowed ..." for the first problem.
std::string CheckBlocked(const std::string& code);
// Empty when the code compiles; otherwise Lua's message with the line.
std::string CheckSyntax(const std::string& code, const std::string& chunkName = "custom code");

} // namespace fz::lua
