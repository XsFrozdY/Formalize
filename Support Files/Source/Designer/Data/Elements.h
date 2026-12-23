// The Element menu (checklist 1.10): ready-made parts from
// Support Files\Presets\Elements (category / sub-category / entry, re-read every
// time the menu opens), and the VFX menu (ready-made effects).
#pragma once
#include <string>
#include <windows.h>
#include "Doc/Vec.h"

namespace fz { struct Node; }

namespace fz::elements {

void ShowElementMenu(HWND owner, const Rect& anchorScreen);
void ShowVfxMenu(HWND owner, const Rect& anchorScreen);
// The effect library, "Group/Label|kind,..." (the upload policy reads its kinds).
const char* EffectLibrary();
// The whole effect library as a menu; `current` is ticked.
bool PickEffect(HWND owner, const Rect& anchorScreen, const std::wstring& title, const std::string& current, std::string& pick);
// The Component a new Effect goes to: the selected one, or the one that holds the selected Effect.
Node* EffectHome();
// Adds an Effect there, beside the ones it has, and selects it.
Node* AddEffect(const std::string& kind);
// Inserts a part from an .fpf file; the inserted items are selected and one undo removes all of it.
bool Insert(const std::wstring& file);
// Saves the selection as an Element entry the user can insert again.
bool SaveSelectionAsElement(HWND owner);

} // namespace fz::elements
