// Per-line stretch modes -> nine-slice corners for the game (see LineStretch.cpp).
#pragma once
#include "Doc/Node.h"
#include <string>

namespace sx {
// "L,T,R,B" from the Component's stretch.lines; false when it has none (or set its corners by hand).
bool LineStretchMargins(const fz::Node& n, std::wstring& margin);
}
