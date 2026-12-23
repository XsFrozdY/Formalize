// The cursor shows what the next click will do (checklist 1.3). Every cursor is
// drawn from vector shapes at the monitor's size, in the Formalize style. They are
// only set over Formalize's own windows (WM_SETCURSOR), so Windows' cursors stay
// untouched everywhere else.
#pragma once
#include <windows.h>

namespace fz {

enum class CursorKind {
    Arrow, Select, Move, ResizeNS, ResizeEW, ResizeNWSE, ResizeNESW, Rotate,
    AddPoint, ClosePath, Continue, MovePoint, ConvertPoint, DeletePoint, Draw,
    PathStart, PathEnd, Stretch, Pan, PanGrab, Text, No, Busy, Count
};

namespace cursors {
HCURSOR Get(CursorKind k);
void Reset();   // after a DPI or theme change
} // namespace cursors

} // namespace fz
