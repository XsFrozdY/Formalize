// Go to ID (checklist 0.7): Ctrl+G asks for an ID and jumps to the design element that has
// it, or says where a function ID is in the code: 1-... Designer, 3-... Addon (also the bare
// 8 characters, as reports and the Structure tree show them).
#pragma once
#include <string>
#include <windows.h>

namespace fz {
struct Node;

namespace gotoid {
// What the ID is, in plain words; `element` is set when it is a design element.
std::wstring Describe(const std::string& input, Node*& element);
// Asks for an ID, selects and centres the element, or shows the function's place.
void Run(HWND owner);
} // namespace gotoid

} // namespace fz
