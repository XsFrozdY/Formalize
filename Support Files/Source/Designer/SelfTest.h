// Scripted self-test (`--selftest <folder> [project.fpf]`): drives the running
// Designer with real mouse and key messages, checks the results, saves a
// screenshot after each step and writes results.txt. Used to check features
// without anyone at the screen.
#pragma once
#include <string>
#include <windows.h>

namespace fz {

class MainWindow;

namespace selftest {

// Saves a picture of one window (also floating panels) as PNG.
bool CaptureWindow(HWND h, const std::wstring& pngPath);

// Starts the script; the Designer closes itself at the end.
void Start(MainWindow& win, const std::wstring& folder);

} // namespace selftest
} // namespace fz
