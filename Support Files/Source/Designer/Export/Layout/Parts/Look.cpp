// The addon export. What a Component looks like: opacity, path lines, colours by value.
#include "Parts.h"
#include "Core/Text.h"
#include "Data/DamageTypes.h"

namespace sx {

bool IsPathLine(const Shape& s, const TreeItem& layer) {
    FZ_TRACE();
    return layer.kind == 4 && s.type == 2 && !s.closed;
}

// "opacity" (0-100, default 100) as 0..1.
double Opacity(const TreeItem& it) {
    FZ_TRACE();
    double v = ToNumber(Trim(it.Prop(L"opacity")), 100);
    return std::max(0.0, std::min(100.0, v)) / 100.0;
}

// 2.4.0: colour variants of power bars (colorMode auto): WoW's PowerBarColor table for the main power types, keyed by a
// short name (MANA -> mana, RAGE -> rage, FOCUS -> focus, ENERGY -> energy, RUNIC_POWER -> runic, LUNAR_POWER -> lunar,
// MAELSTROM -> maelstrom, INSANITY -> insanity, FURY -> fury, PAIN -> pain). Colours are COLORREF (0x00BBGGRR).
uint32_t Rgb(double r, double g, double b) {
    FZ_TRACE();
    auto c = [](double v) { return static_cast<uint32_t>(std::lround(std::max(0.0, std::min(1.0, v)) * 255)); };
    return c(r) | (c(g) << 8) | (c(b) << 16);
}

std::vector<std::pair<std::wstring, uint32_t>> PowerVariants() {
    FZ_TRACE();
    return {{L"mana", Rgb(0.00, 0.00, 1.00)},   {L"rage", Rgb(1.00, 0.00, 0.00)},     {L"focus", Rgb(1.00, 0.50, 0.25)},
            {L"energy", Rgb(1.00, 1.00, 0.00)}, {L"runic", Rgb(0.00, 0.82, 1.00)},    {L"lunar", Rgb(0.30, 0.52, 0.90)},
            {L"maelstrom", Rgb(0.00, 0.50, 1.00)}, {L"insanity", Rgb(0.40, 0.00, 0.80)}, {L"fury", Rgb(0.788, 0.259, 0.992)},
            {L"pain", Rgb(1.00, 156.0 / 255, 0.00)}};
}

// Health bars (colorMode auto): green -> lime -> yellow -> orange -> red at 100/75/50/25/0 % health.
std::vector<std::pair<std::wstring, uint32_t>> HealthVariants() {
    FZ_TRACE();
    return {{L"green", 0x3FBF3Fu}, {L"lime", 0x3AD99Fu}, {L"yellow", 0x19C6E6u}, {L"orange", 0x1F8AE6u}, {L"red", 0x2B3AD9u}};
    // #3FBF3F, #9FD93A, #E6C619, #E68A1F, #D93A2B
}

std::vector<std::pair<std::wstring, uint32_t>> DamageVariants() {
    FZ_TRACE();
    std::vector<std::pair<std::wstring, uint32_t>> v;
    const double z = fz::damage::kBarShade / 255;
    for (const auto& t : fz::damage::kTypes) v.push_back({ fz::Widen(t.id), Rgb((t.rgb >> 16 & 0xFF) * z, (t.rgb >> 8 & 0xFF) * z, (t.rgb & 0xFF) * z) });
    v.push_back({ L"none", Rgb(0.37, 0.39, 0.44) });
    return v;
}

// Bars that are only a template: the quest list / aura row / meter of the same parent clones them per row.
bool TemplateSource(const std::wstring& source) {
    FZ_TRACE();
    return source == L"quest.progress" || source == L"aura.time" || source == L"meter.row";
}

}  // namespace sx
