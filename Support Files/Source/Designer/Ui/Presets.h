// Presets and Share (checklist 1.12). A package is a folder with design.fpf,
// thumbnail.png (960 x 540, Preview mode) and info.txt. Downloaded packages live in
// Support Files\Downloads\<id>, your own in Support Files\Shared\<Name>, the ones that
// come with Formalize in Support Files\Presets\Store\<Name>: always listed in that order.
#pragma once
#include "Doc/Vec.h"
#include "Ui/PopupMenu.h"
#include <string>
#include <vector>
#include <windows.h>

namespace fz::presets {

// The packages (<name>\design.fpf) in a folder, by name; value = the file.
std::vector<MenuItem> Packages(const std::wstring& dir);

void ShowPresetsMenu(HWND owner, const Rect& anchorScreen);
bool Share(HWND owner);
bool WriteThumbnail(const std::wstring& png, int w = 960, int h = 540);

} // namespace fz::presets
