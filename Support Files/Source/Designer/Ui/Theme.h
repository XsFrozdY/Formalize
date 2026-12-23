// Colour schemes (checklist 1.5). Dark is the default and leans blue, not teal:
// the accent sits between blue-blue and blue-teal.
#pragma once
#include "Doc/Color.h"
#include <string>
#include <vector>

namespace fz {

struct Theme {
    std::string id, label;
    Color bg, panel, panel2, header, border, text, muted, accent, accentHot, accentDim,
          toolbar, status, canvasBg, page, grid, bounds, boundsText, danger, ok, warn, selection, handle;
};

const Theme& T();                              // the active theme
void SetTheme(const std::string& id);
const std::vector<Theme>& Themes();            // dark, light, vivid, muted, faded, custom
void SetCustomAccent(Color c);                 // "custom" scheme

} // namespace fz
