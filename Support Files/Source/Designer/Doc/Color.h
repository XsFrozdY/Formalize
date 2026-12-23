// Colours: stored as "#RRGGBB" or "#RRGGBBAA" text in the project file.
#pragma once
#include <string>

namespace fz {

struct Color {
    float r = 1, g = 1, b = 1, a = 1;
    static Color Hex(const std::string& s, Color fallback);
    static Color Hex(const std::string& s) { return Hex(s, Color{ 1, 1, 1, 1 }); }
    static Color Rgb(unsigned rgb, float alpha = 1.f) {
        return { ((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, alpha };
    }
    std::string ToHex(bool withAlpha = false) const;
    Color WithAlpha(float na) const { return { r, g, b, na }; }
    Color Mix(Color o, float t) const { return { r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t, a + (o.a - a) * t }; }
    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
};

} // namespace fz
