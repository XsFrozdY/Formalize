function menu_bars()
UNIT_TYPE = { player = "Player Frame", target = "Target Frame", targettarget = "Target of Target Frame", focus = "Focus Frame",
    focustarget = "Focus Target Frame", pet = "Pet Frame" }
UNIT_LABEL = { player = "Player", target = "Target", focus = "Focus", pet = "Pet" }

-- 2 Bars (Components into the selected Widget)
sizes = { Health = { 260, 26 }, Resource = { 260, 16 }, Cast = { 260, 18 }, Threat = { 160, 10 }, XP = { 400, 10 }, Reputation = { 400, 8 } }
ringsz = { Health = { 110, 12 }, Resource = { 110, 10 }, Threat = { 90, 9 } }
MOST = { "Straight", "Plume", "Facet", "Crest", "Slant", "Chevron" }
ALLK = { "Straight", "Plume", "Halo", "Facet", "Crest", "Slant", "Chevron", "Ring and Straight", "Ring", "Half Ring" }
plan = {
    player = { { "Health", HEALTH_BAR, "health", ALLK }, { "Resource", MANA_BAR, "power", ALLK }, { "Cast", CAST, "cast", MOST }, { "Threat", THREAT, "threat", { "Straight", "Ring" } },
        { "XP", XP_BAR, "xp", { "Straight", "Halo", "Facet", "Crest" } }, { "Reputation", REP, "reputation", { "Straight", "Crest" } } },
    target = { { "Health", HEALTH_BAR, "health", ALLK }, { "Resource", MANA_BAR, "power", ALLK }, { "Cast", CAST, "cast", MOST }, { "Threat", THREAT, "threat", { "Straight", "Ring" } } },
    focus = { { "Health", HEALTH_BAR, "health", MOST }, { "Resource", MANA_BAR, "power", MOST }, { "Cast", CAST, "cast", MOST } },
    pet = { { "Health", HEALTH_BAR, "health", MOST }, { "Resource", MANA_BAR, "power", MOST } },
}
for ui, unit in ipairs({ "player", "target", "focus", "pet" }) do
    local k = 0
    for _, row in ipairs(plan[unit]) do
        local what, color, src, kinds = row[1], row[2], row[3], row[4]
        for _, kind in ipairs(kinds) do
            k = k + 1
            local W, H
            if kind == "Ring" or kind == "Half Ring" then
                local rs = ringsz[what] or { 110, 10 }
                W, H = rs[1], rs[2]
                if kind ~= "Ring" then W = W * 1.3 end
            else
                W, H = sizes[what][1], sizes[what][2]
            end
            local label = what .. ((what == "Resource" and kind == "Straight") and " (mana, rage, energy)" or "")
            local L = { make_bar(what .. " Bar", kind, W, H, ("uf.%s.%s"):format(unit, src), color, ({ Health = HP_PROPS, Cast = CAST_PROPS, XP = XP_PROPS })[what]) }
            if unit == "target" and kind ~= "Ring" and kind ~= "Half Ring" and kind ~= "Straight" then L = mirrored(L, W / 2) end
            add(("2 Bars/%d %s/%02d %s - %s"):format(ui, UNIT_LABEL[unit], k, label, kind), UNIT_LABEL[unit], UNIT_TYPE[unit], at(L, 100, 100), "layers")
        end
    end
end
end
