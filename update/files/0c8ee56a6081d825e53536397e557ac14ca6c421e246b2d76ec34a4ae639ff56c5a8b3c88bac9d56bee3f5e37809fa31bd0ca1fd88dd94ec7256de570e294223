function menu_widgets()
-- 5 Widgets (the ones of a style come from families())
Wg = "5 Widgets/"
B = Wg .. "4 Bars/"
add(B .. "10 Buffs as icons (row of 12)", "Buffs", "Buff Bar", aura_icons("Buffs", 1320, 8, 12, 24))
add(B .. "11 Debuffs as icons (row of 8)", "Debuffs", "Debuff Bar", aura_icons("Debuffs", 1396, 40, 8, 28, true))
add(Wg .. "5 Meters/11 Threat Gauge", "Threat Gauge", "Threat Meter", threat_gauge(1260, 640), "parent", { ["show.when"] = "target" })
end
