// What a window shows on a Windows without TLS 1.2 (Core/Tls.h): why everything online is switched off, and the
// button to choose the folder TLS 1.2 is installed in.
#pragma once
#include <functional>

namespace fz {
class Gfx;
class Panel;
struct Rect;

namespace tlsnotice {

double Height();                                   // 0 when nothing is locked
void Paint(Panel& p, Gfx& g, const Rect& r, std::function<void()> unlocked);
void Choose(Panel& p, std::function<void()> unlocked);

} // namespace tlsnotice
} // namespace fz
