// Title bars (the window frame Windows draws: minimise / maximise / close) in Formalize's
// colours on every top-level window of the Designer: the main window, undocked panels, the
// Formalize dialogs, the text prompt, the store window and the system's file dialogs.
// Made for Windows 10: a dark Formalize theme gets Windows' dark frame (DWM's immersive dark mode,
// Windows 10 1809 and later), a light theme the light one. Applied as each window activates (a
// thread hook) and again to every window when the theme changes.
#pragma once
#include <windows.h>

namespace fz::frame {
void Install();          // once, at start (the UI thread)
void Apply(HWND h);      // one window now (top-level windows with a caption)
void ApplyAll();         // every window of this thread (after a theme change)
bool IsDark();           // the active theme wants a dark frame
bool Applied(HWND h);    // h's title bar has the active theme's frame
}
