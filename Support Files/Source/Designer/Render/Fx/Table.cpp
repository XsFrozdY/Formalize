// Which Effect a kind is.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

bool Run(Fx& f, const std::string& kind) {
    FZ_TRACE();
    static const std::pair<const char*, void (Fx::*)()> kAll[] = {
        { "blur.box", &Fx::BoxBlur },
        { "blur.gaussian", &Fx::GaussianBlur },
        { "blur.fast", &Fx::FastBlur },
        { "blur.directional", &Fx::DirectionalBlur },
        { "blur.radial", &Fx::RadialBlur },
        { "blur.radialfast", &Fx::RadialFastBlur },
        { "glow", &Fx::Glow },
        { "shadow", &Fx::DropShadow },
        { "tint", &Fx::Tint },
        { "huesat", &Fx::HueSaturation },
        { "levels", &Fx::Levels },
        { "gradientmap", &Fx::GradientMap },
        { "wave", &Fx::WaveWarp },
        { "displace", &Fx::TurbulentDisplace },
        { "twirl", &Fx::Twirl },
        { "bulge", &Fx::Bulge },
        { "ripple", &Fx::Ripple },
        { "gen.gradient", &Fx::GradientRamp },
        { "noise", &Fx::Noise },
        { "fractal", &Fx::FractalNoise },
        { "gen.stroke", &Fx::Stroke },
        { "trail", &Fx::Trail },
        { "beam", &Fx::Beam },
        { "lightning", &Fx::Lightning },
        { "particles", &Fx::Particles },
        { "burst", &Fx::Burst },
        { "sparks", &Fx::Sparks },
        { "rain", &Fx::Rain },
        { "wipe", &Fx::LinearWipe },
        { "dissolve", &Fx::BlockDissolve },
        { "iris", &Fx::IrisWipe },
        { "blinds", &Fx::VenetianBlinds },
        { "mosaic", &Fx::Mosaic },
        { "posterize", &Fx::Posterize },
        { "edges", &Fx::FindEdges },
        { "emboss", &Fx::Emboss },
        { "shine", &Fx::Shine },
    };
    for (auto& [name, run] : kAll) if (kind == name) { (f.*run)(); return true; }
    return false;
}

} // namespace fz::fxr
