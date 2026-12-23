// Drop shadow, outer and inner glow in an exported layer's SVG (checklist 1.7), built from plain
// shapes only, exactly as the canvas draws them (Doc/LookFx.h): soft stacked strokes behind the
// shape for the shadow and the outer glow, and clipped strokes on top for the inner glow.
#include "Model.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <cstdio>

namespace sx {

namespace {

std::wstring N(double v) {
    wchar_t b[32];
    swprintf(b, 32, L"%.2f", v);
    std::wstring s = b;
    while (!s.empty() && s.back() == L'0') s.pop_back();
    if (!s.empty() && s.back() == L'.') s.pop_back();
    return s.empty() ? L"0" : s;
}

std::wstring Hex(const fz::Color& c) { return fz::Widen(c.ToHex(false)); }

// kSteps soft strokes (and, for a shadow, a fill under the narrowest), widest first.
std::wstring Soft(const std::wstring& d, const fz::Color& c, double size, bool fill, const std::wstring& extra) {
    std::wstring out;
    for (int k = fz::look::kSteps; k >= 1; --k) {
        std::wstring a = N(fz::look::StepAlpha(c.a, k));
        out += L"  <path d=\"" + d + L"\" fill=\"" + (fill && k == 1 ? Hex(c) : L"none") + L"\" fill-opacity=\"" + a +
               L"\" stroke=\"" + Hex(c) + L"\" stroke-opacity=\"" + a + L"\" stroke-width=\"" + N(fz::look::StepWidth(size, k)) +
               L"\" stroke-linejoin=\"round\" stroke-linecap=\"round\"" + extra + L"/>\n";
    }
    return out;
}

} // namespace

fz::look::Fx LayerLook(const TreeItem* item) {
    FZ_TRACE();
    if (!item) return {};
    return fz::look::Read([item](const std::string& k) { return fz::Narrow(item->Prop(fz::Widen(k))); });
}

std::wstring LookBehind(const fz::look::Fx& fx, const Shape& s, double ox, double oy) {
    FZ_TRACE();
    if (s.nodes.size() < 2) return L"";
    std::wstring d = PathDataOf(s, ox, oy), out;
    if (fx.shadow) {
        fz::Vec2 o = fx.ShadowOffset();
        out += Soft(d, fx.shadowColor, fx.shadowSize, s.closed, L" transform=\"translate(" + N(o.x) + L" " + N(o.y) + L")\"");
    }
    if (fx.outer) out += Soft(d, fx.outerColor, fx.outerSize, false, L"");
    return out;
}

std::wstring LookOnTop(const fz::look::Fx& fx, const Shape& s, double ox, double oy, std::wstring& defs, int& counter) {
    FZ_TRACE();
    if (!fx.inner || !s.closed || s.nodes.size() < 3) return L"";
    std::wstring d = PathDataOf(s, ox, oy), id = L"fzclip" + std::to_wstring(++counter);
    defs += L"<clipPath id=\"" + id + L"\"><path d=\"" + d + L"\"/></clipPath>";
    return L"  <g clip-path=\"url(#" + id + L")\">\n" + Soft(d, fx.innerColor, fx.innerSize, false, L"") + L"  </g>\n";
}

} // namespace sx
