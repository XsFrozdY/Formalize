// The Effect "Burst" (effect.kind burst) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Burst() {
    FZ_TRACE();
    Emit(true, false);   // every now and then, all at once and all round
}

} // namespace fz::fxr
