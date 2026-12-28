// Direct2D's interfaces, drawn by ourselves: for Windows XP and Vista, which don't have it. Only what the programs use
// is there; the rest answers "not implemented". FZ_OLD_DRAWING=1 uses it on any Windows, to try it out.
#pragma once
#include <d2d1_1.h>

namespace fz::old {

ID2D1Factory* NewDrawing();
bool Mine(ID2D1RenderTarget* rt);
// How colours meet what lies below them (Direct2D 1.1 has it on its device context). The mode it was before.
D2D1_PRIMITIVE_BLEND Blend(ID2D1RenderTarget* rt, D2D1_PRIMITIVE_BLEND mode);

} // namespace fz::old
