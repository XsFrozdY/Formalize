-- the mini map in the look's own shape
function minimap(S, x, y, s)
    local L, cx = {}, x + s / 2
    if S.base == "Plume" or S.base == "Halo" or S.base == "Regal" or S.base == "Vesper" then
        local cy = y + s / 2
        local R = s / 2
        L[1] = param("Map Plate", "circle", x, y, x + s, y + s, S.bot, S.edge, 1)
        L[1].obj.grad = grad_v(S.top, S.bot, y, y + s, cx)
        does(L[1], "panel")
        if S.animated then
            L[2] = does(param("Map Orbit", "star", x + 2, y + 2, x + s - 2, y + s - 2, S.accent, S.accent, 0, nil, see(S.accent, 0.45), 60, 0.985), "decor")
            fx(L[2], "Turn", "spin", { ["effect.speed"] = "5" })
        end
        local band = S.base == "Plume" and { { R - 10, R - 5, 150, 390, S.accent } } or { { R - 10, R - 6, 125, 415, S.accent }, { R - 16, R - 13, 215, 325, MANA } }
        for i, b in ipairs(band) do L[#L + 1] = flat("Map Ring " .. i, (arc_band(cx, cy, b[1], b[2], b[3], b[4], "round", "round")), b[5]) end
        local r = R - 20
        L[#L + 1] = param("Mini Map", "circle", cx - r, cy - r, cx + r, cy + r, rgb("#3A5A40"), EDGE, 1, { role = "minimap", ["map.shape"] = "circle" })
        L[#L + 1] = flat("Zone Plate", S:outline(cx - 76, y, cx + 76, y + 23), BG, nil, EDGE)
        L[#L + 1] = label("Zone Text", cx - 68, y + 1, cx + 68, y + 22, "{minimap.zone}", 12, "CENTER")
        L[#L + 1] = flat("Clock Plate", S:outline(cx - 76, y + s - 23, cx + 76, y + s), BG, nil, EDGE)
        L[#L + 1] = label("Clock Text", cx - 68, y + s - 22, cx - 12, y + s - 1, "{clock.time}", 12, "LEFT")
        L[#L + 1] = label("Coordinates Text", cx - 10, y + s - 22, cx + 66, y + s - 1, "{map.coords}", 11, "RIGHT", SUB)
        append(L, settings_button(S, x + s - 26, y + 4, 22))
    else
        append(L, S:plate("Map Plate", x, y, x + s, y + s, 0.96))
        local d = s - 56
        L[#L + 1] = label("Zone Text", x + 40, y + 8, x + s - 40, y + 27, "{minimap.zone}", 12, "CENTER")
        if S.base == "Bastion" or S.base == "Rift" then
            L[#L + 1] = shape("Mini Map", S.base == "Bastion" and chamfer(cx - d / 2, y + 29, cx + d / 2, y + 29 + d, d * 0.16)
                or poly({ cx - d / 2 + d * 0.2, y + 29 }, { cx + d / 2, y + 29 }, { cx + d / 2, y + 29 + d * 0.8 }, { cx + d / 2 - d * 0.2, y + 29 + d }, { cx - d / 2, y + 29 + d }, { cx - d / 2, y + 29 + d * 0.2 }),
                rgb("#3A5A40"), S.accent, 1.5, VISUAL, { role = "minimap", ["map.shape"] = "custom" })
        else L[#L + 1] = shape("Mini Map", S:outline(cx - d / 2, y + 29, cx + d / 2, y + 29 + d), rgb("#3A5A40"), S.accent, 1.5, VISUAL, { role = "minimap", ["map.shape"] = "custom" }) end
        L[#L + 1] = label("Clock Text", cx - d / 2, y + s - 25, cx - 10, y + s - 5, "{clock.time}", 12, "LEFT")
        L[#L + 1] = label("Coordinates Text", cx - 10, y + s - 25, cx + d / 2, y + s - 5, "{map.coords}", 11, "RIGHT", SUB)
        append(L, settings_button(S, x + s - 27, y + s - 26, 20))
    end
    return L
end
