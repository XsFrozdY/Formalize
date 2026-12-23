// Colour picking (Windows' colour dialog, with Formalize's custom colours remembered).
#pragma once
#include "Doc/Color.h"
#include <windows.h>

namespace fz {
bool PickColor(HWND owner, Color start, Color& out);

// Self-test only: when g_colorTestOn is set, the next PickColor answers g_colorTestPick at once
// (without showing the dialog) and clears the flag.
inline bool g_colorTestOn = false;
inline Color g_colorTestPick;
}
