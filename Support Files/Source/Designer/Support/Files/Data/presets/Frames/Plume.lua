function FRAME.Plume(S, unit, W, H, o)
    local small = o.small
    local R = H / 2
    local cx, cy, k, L = R, R, H / 156, {}
    local arm, r = small and H - 1 or 78, small and 12 or 18
    local a = small and 80 or 28
    local j = arc_point(cx, cy, R, a)
    local b = newPath():arc(cx, cy, R, R, a, 270):arc(W - r, r, r, r, 270, 360):arc(W - r, arm - r, r, r, 0, 90)
    if small then b:pt(j[1] + 2, arm) else b:pt(cx + R * 1.25, arm):curve({ cx + R * 1.06, arm }, { j[1] + 4 * k, j[2] - 9 * k }, j) end
    L[1] = flat("Backdrop", b:nodes(), BG, nil, EDGE, 0.96)
    local function run(what, ro, ri, a0, xe, y0, y1)
        local n, line = orbit_run(cx, cy, R * ri, R * ro, a0, xe, y0, y1)
        L[#L + 1] = ubar(what, unit, n, line[1], line[#line], line)
    end
    if small then
        run("health", 0.92, 0.66, 40, W - 42, 3, 17)
        local n, s, e = S:run(cx + R + 2, 20, W - 6, 25)
        L[#L + 1] = ubar("power", unit, n, s, e)
        L[#L + 1] = pic(make_shape("circle", cx - R * 0.58, cy - R * 0.58, cx + R * 0.58, cy + R * 0.58), unit, "circle")
        L[#L + 1] = label("Health Percent", W - 40, 3, W - 8, 17, tok(unit, "health.percent"), 10, "RIGHT")
        L[#L + 1] = label("Name Text", cx + R + 2, 27, W - 34, H - 3, tok(unit, "name"), 10, "LEFT")
        L[#L + 1] = label("Level Text", W - 34, 27, W - 9, H - 3, tok(unit, "level"), 10, "RIGHT", LEVEL)
    else
        run("cast", 0.97, 0.885, 38, W - 92, 3, 7.5)
        run("health", 0.855, 0.63, 33, W - 92, 10, 23)
        run("power", 0.60, 0.46, 27, W - 92, 26, 35)
        local pr = R * 0.43
        L[#L + 1] = pic(half_square(cx, cy, pr), unit)
        L[#L + 1] = label("Health Percent", W - 88, 2, W - 12, 13, tok(unit, "health.percent"), 11, "RIGHT", HEALTH)
        L[#L + 1] = label("Resource Percent", W - 33, 25, W - 6, 36, tok(unit, "power.percent"), 9, "RIGHT", MANA)
        L[#L + 1] = label("Health Text", W - 88, 13, W - 6, 25, (health_texts(unit)), 10, "RIGHT")
        L[#L + 1] = label("Resource Text", W - 88, 25, W - 34, 36, (power_texts(unit)), 9, "RIGHT")
        local x0, x1 = cx + R + 3, W - 12
        L[#L + 1] = label("Name Text", x0, 37, x1 - 66, 51, tok(unit, "name"), 12, "LEFT")
        L[#L + 1] = pvp_icon(x1 - 64, 37, 14, unit)
        if unit == "player" then L[#L + 1] = rested_icon(x1 - 47, 37, 14) end
        L[#L + 1] = label("Level Text", x1 - 30, 37, x1, 51, tok(unit, "level"), 12, "RIGHT", LEVEL)
        local xm = (x0 + x1) / 2
        L[#L + 1] = does(label("Guild Text", x0, 51, xm, 63, tok(unit, "guild"), 9, "LEFT", SUB), "details")
        L[#L + 1] = does(label(unit == "player" and "Place Text" or "Class Text", xm, 51, x1, 63, unit == "player" and "{map.zone}" or tok(unit, "class"), 9, "RIGHT", SUB), "details")
        L[#L + 1] = spell_icon(x0, 64, 11, unit)
        L[#L + 1] = label("Cast Name Text", x0 + 15, 63, x1 - 40, 76, tok(unit, "cast"), 9, "LEFT", CAST)
        L[#L + 1] = label("Cast Time Text", x1 - 40, 63, x1, 76, tok(unit, "cast.time"), 9, "RIGHT", CAST)
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", cx - R * 0.68, cy - R * 0.68, small and 7 or 9, unit) end
    return L
end
