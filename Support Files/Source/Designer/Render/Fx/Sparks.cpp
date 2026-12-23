// The Effect "Sparks" (effect.kind sparks) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Sparks() {
    FZ_TRACE();
    Emit(false, true);   // a streak each, no size over time
}

} // namespace fz::fxr
