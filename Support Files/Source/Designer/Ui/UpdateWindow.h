// The update button and the "Updating" window (Store/Update.h does the work).
#pragma once
#include <string>
#include <windows.h>

namespace fz::update {
// The button: looks for something new, says what it is, and on Yes closes the Designer and starts the window.
void Ask(HWND owner);
// Looks quietly a little after the start; the button then shows a dot.
void LookLater(HWND main);
bool Available();
// --update <process id> [project]: waits for the Designer to close, updates, and opens the new one.
int RunWindow(unsigned long designer, const std::wstring& project);
// Draws the window to a picture, for checking: how many parts (1 to 3).
int Picture(const std::wstring& png, int parts, bool failed);
} // namespace fz::update
