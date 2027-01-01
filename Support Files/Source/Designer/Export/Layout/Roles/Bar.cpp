// The addon export: a bar: what it tracks, how it fills, what shows on top of it.
#include "Role.h"

namespace sx {

// "#RRGGBB" as the exporter's 0x00BBGGRR.
static uint32_t HexColor(const std::wstring& s) {
    const unsigned long v = std::wcstoul(s.c_str() + (s[0] == L'#' ? 1 : 0), nullptr, 16);
    return static_cast<uint32_t>((v >> 16 & 0xFF) | (v & 0xFF00) | (v & 0xFF) << 16);
}

bool RoleIn::Bar() {
    FZ_TRACE();
    l.source = Trim(li.Prop(L"bar.source"));
    if (l.source.empty()) l.source = guessed.empty() ? L"uf." + partUnit + L".health" : guessed;
    if (cat.loaded && !cat.bars.empty() && !cat.bars.count(Listed(l.source))) {
        d.warnings.push_back(label + L" tracks '" + l.source + L"', which is not in bar_sources.txt.");
    }
    bool health = l.source.size() > 7 && l.source.compare(l.source.size() - 7, 7, L".health") == 0;
    l.heal = li.Prop(L"bar.heal", health ? L"1" : L"0") == L"1";
    l.absorb = li.Prop(L"bar.absorb", health ? L"1" : L"0") == L"1";
    l.bg = li.Prop(L"bar.bg", L"1") != L"0";
    std::wstring hc = li.Prop(L"bar.heal.color"), ac = li.Prop(L"bar.absorb.color");
    if (IsColor(hc)) l.healColor = hc;
    if (IsColor(ac)) l.absorbColor = ac;
    // Cast bars: Lag Bar (latency zone) and spark. XP bars: rested XP after the fill.
    const bool cast = EndsWith(l.source, L".cast");
    const bool xp = l.source == L"uf.player.xp" || l.source == L"uf.pet.xp" || l.source == L"pet.xp";
    if (l.source == L"uf.player.xp") {   // what finished quests give on turning in: green, over the rested XP
        l.heal = true;
        l.healColor = L"#2FD05A";
    }
    l.lag = li.Prop(L"bar.lag", cast ? L"1" : L"0") == L"1";
    l.spark = li.Prop(L"bar.spark", cast ? L"1" : L"0") == L"1";
    l.rested = li.Prop(L"bar.rested", xp ? L"1" : L"0") == L"1";
    std::wstring lc = li.Prop(L"bar.lag.color"), rc = li.Prop(L"bar.rested.color");
    if (IsColor(lc)) l.lagColor = lc;
    if (IsColor(rc)) l.restedColor = rc;
    if (l.lag && !cast) {
        d.warnings.push_back(label + L" has a Lag Bar, but only cast bars have one; it was left out.");
        l.lag = false;
    }
    if (l.rested && !xp) {
        d.warnings.push_back(label + L" shows rested XP, but only the player's XP bar can; it was left out.");
        l.rested = false;
    }
    double sample = 0.7;
    auto bs = cat.bars.find(l.source);
    if (bs != cat.bars.end()) sample = ToNumber(bs->second.sample, 0.7);
    l.preview = std::max(0.0, std::min(1.0, ToNumber(li.Prop(L"bar.preview"), sample)));
    std::vector<const Shape*> regions;
    for (const Shape* s : l.shapes) {
        if (s->closed) regions.push_back(s);
    }
    if (regions.empty()) {
        d.warnings.push_back(label + L" is a bar without a closed region, so it was exported as a picture.");
        l.role = Role::Picture;
        line = L"  " + lname + L": picture (a bar needs a closed region)";
        return true;
    }
    l.shapes = regions;
    line += L" " + SourceLabel(l.source) + L" (" + l.source + L")";
    if (l.pathLine) {
        std::wstring note;
        if (SliceAlongPath(regions, *l.pathLine, l.slices, l.pathLength, note)) {
            line += L", fills along its path in " + std::to_wstring(l.slices.size()) + L" slices";
            if (!note.empty()) d.warnings.push_back(label + L": " + note + L".");
        } else {
            d.warnings.push_back(label + L" can't fill along its Pathing line (" + note +
                                 L"), so it fills in a straight direction.");
        }
        const Node& a = l.pathLine->nodes.front();
        const Node& b = l.pathLine->nodes.back();
        double dx = b.x - a.x, dy = b.y - a.y;
        if (std::fabs(dx) >= std::fabs(dy)) l.direction = dx >= 0 ? L"RIGHT" : L"LEFT";
        else l.direction = dy >= 0 ? L"DOWN" : L"UP";
    } else {
        line += L", no Pathing line: fills to the right";
        // A plain upright rectangle filling to the right needs no path; anything else gets a hint.
        bool plainBox = regions.size() == 1 && regions[0]->nodes.size() == 4;
        for (const Node& nd : regions.empty() ? std::vector<Node>() : regions[0]->nodes) {
            bool corner = (nd.x == regions[0]->box.x0 || nd.x == regions[0]->box.x1) &&
                          (nd.y == regions[0]->box.y0 || nd.y == regions[0]->box.y1);
            if (!corner) plainBox = false;
        }
        if (!plainBox) d.warnings.push_back(label + L" has no Pathing line, so it fills from left to right. "
                             L"Use the Pathing tool to draw where it should fill.");
    }
    // Addition.md: only XP bars (the player's and the pet's) have segments, and only 20 or none:
    // the "bars" players count (20 to a level). Any other bar never has them.
    l.segments = xp && ToNumber(Trim(li.Prop(L"bar.segments", L"1")), 1) > 0 ? 20 : 0;
    if (!xp && ToNumber(Trim(li.Prop(L"bar.segments")), 0) > 0)
        d.warnings.push_back(label + L" isn't an XP bar; only XP bars have segments, so they were left out.");
    if (l.segments) {
        const std::wstring mc = li.Prop(L"bar.segments.color"), m5 = li.Prop(L"bar.segments.fifth");
        if (IsColor(mc)) l.markColor = HexColor(mc);
        if (IsColor(m5)) l.markFifth = HexColor(m5);
    }
    const bool power = EndsWith(l.source, L".power") || EndsWith(l.source, L".mana") || EndsWith(l.source, L".energy") || EndsWith(l.source, L".rage");
    // Extras: a flashing glow at low health or when a mob turns on you; the tick spark.
    if (li.Prop(L"bar.lowglow") == L"1") l.lowGlow = std::max(1, std::min(90, static_cast<int>(ToNumber(li.Prop(L"bar.lowglow.at"), 25))));
    l.threatGlow = li.Prop(L"bar.threatglow") == L"1";
    l.tickSpark = li.Prop(L"bar.tickspark") == L"1";
    l.ease = std::clamp(static_cast<int>(ToNumber(li.Prop(L"bar.ease"), xp ? 1000 : 0)), 0, 5000);
    if (l.lowGlow && !health) { d.warnings.push_back(label + L" has a low-health glow, but it isn't a health bar; it was left out."); l.lowGlow = 0; }
    if (l.tickSpark && !power) { d.warnings.push_back(label + L" has a tick spark, but it isn't a resource bar; it was left out."); l.tickSpark = false; }
    if (l.threatGlow && !EndsWith(l.source, L".threat")) { d.warnings.push_back(label + L" has a threat glow, but it isn't a threat bar; it was left out."); l.threatGlow = false; }
    // 2.4.0: power and health bars colour themselves (bar.color auto|static, default auto)
    {
        const bool ufPower = l.source.compare(0, 3, L"uf.") == 0 && EndsWith(l.source, L".power");
        const bool hp = l.source.compare(0, 3, L"uf.") == 0 && EndsWith(l.source, L".health");
        const bool timer = l.source == L"timer.quest";   // timer bars: green to red as time runs out
        std::wstring cm = Lower(Trim(li.Prop(L"bar.color")));
        if (!cm.empty() && cm != L"auto" && cm != L"static") {
            d.warnings.push_back(label + L" has the colour '" + cm + L"' (auto or static); it is auto.");
            cm.clear();
        }
        if (ufPower || hp || timer) {
            l.colorMode = cm.empty() ? L"auto" : cm;
            if (l.colorMode == L"auto") l.variants = ufPower ? PowerVariants() : HealthVariants();
        } else if (cm == L"auto") {
            d.warnings.push_back(label + L" colours itself automatically, but only power, health and timer bars can; it keeps its colour.");
        }
    }
    if (l.source == L"aura.time" && li.Prop(L"aura.debuffs") == L"1") l.variants = DamageVariants();
    // (a white picture of a list's row: the addon paints it in a class's, a threat's or a cooldown's colour)
    if (l.source == L"meter.row" || (l.source == L"aura.time" && l.variants.empty())) l.variants.push_back({ L"white", 0xFFFFFFu });
    if (l.segments > 0) line += L", " + std::to_wstring(l.segments) + L" segments";
    if (!l.colorMode.empty()) line += l.colorMode == L"auto" ? L", colour by " + std::wstring(l.variants.size() > 3 ? L"power type" : L"health") : L", static colour";
    if (TemplateSource(l.source)) line += L" (template: cloned per row, not drawn itself)";
    if (l.heal) line += l.source == L"uf.player.xp" ? L" + turn-in XP" : L" + heals";
    if (l.absorb) line += L" + shields";
    if (l.rested) line += L" + rested XP";
    if (l.lag) line += L" + lag";
    if (l.spark) line += L" + spark";
    return true;
}

}  // namespace sx
