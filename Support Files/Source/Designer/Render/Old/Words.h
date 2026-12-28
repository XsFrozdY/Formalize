// Text without DirectWrite: the same interfaces, with the letters' outlines and widths asked from the old font functions.
#pragma once
#include "Render/Old/Raster.h"
#include <d2d1.h>
#include <dwrite.h>

namespace fz::old {

IDWriteFactory* NewWords();
// The outlines of a text laid out by the factory above, in its own units, from the box's top left corner.
Lines Letters(IDWriteTextLayout* layout);

} // namespace fz::old
