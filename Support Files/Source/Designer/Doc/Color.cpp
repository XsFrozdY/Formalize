#include "Doc/Color.h"
#include "Core/Trace.h"
#include <cstdio>
#include <cstdlib>

namespace fz {

Color Color::Hex(const std::string& s, Color fallback) {
    FZ_TRACE();
    std::string t = s;
    if (!t.empty() && t[0] == '#') t = t.substr(1);
    if (t.size() != 6 && t.size() != 8) return fallback;
    for (char c : t)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return fallback;
    unsigned long v = strtoul(t.c_str(), nullptr, 16);
    if (t.size() == 6) return Rgb((unsigned)v);
    return { ((v >> 24) & 255) / 255.f, ((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f };
}

std::string Color::ToHex(bool withAlpha) const {
    FZ_TRACE();
    auto c = [](float f) { int v = (int)(f * 255.f + 0.5f); return v < 0 ? 0 : (v > 255 ? 255 : v); };
    char buf[16];
    if (withAlpha) snprintf(buf, sizeof buf, "#%02X%02X%02X%02X", c(r), c(g), c(b), c(a));
    else snprintf(buf, sizeof buf, "#%02X%02X%02X", c(r), c(g), c(b));
    return buf;
}

} // namespace fz
