function FRAME.Halo(S, unit, W, H, o)
    local L = {}
    if o.small then
        local R = H / 2
        L[1] = flat("Backdrop", newPath():arc(R, R, R, R, 90, 270):arc(W - 12, 15, 12, 12, 270, 360):arc(W - 12, H - 15, 12, 12, 0, 90):nodes(), BG, nil, EDGE, 0.96)
        for i, q in ipairs({ { "health", 0.92, 0.68 }, { "power", 0.62, 0.50 } }) do
            local n, s, e = arc_band(R, R, R * q[3], R * q[2], 130, 410, "round", "round")
            L[#L + 1] = ubar(q[1], unit, n, s, e)
        end
        L[#L + 1] = pic(make_shape("circle", R * 0.56, R * 0.56, R * 1.44, R * 1.44), unit, "circle")
        local x0, x1 = 2 * R + 4, W - 9
        L[#L + 1] = label("Name Text", x0, 6, x1 - 24, H / 2, tok(unit, "name"), 11, "LEFT")
        L[#L + 1] = label("Level Text", x1 - 24, 6, x1, H / 2, tok(unit, "level"), 10, "RIGHT", LEVEL)
        L[#L + 1] = label("Health Percent", x0, H / 2, x0 + 46, H - 6, tok(unit, "health.percent"), 11, "LEFT", HEALTH)
        L[#L + 1] = label("Resource Percent", x1 - 46, H / 2, x1, H - 6, tok(unit, "power.percent"), 10, "RIGHT", MANA)
        if o.elite then L[#L + 1] = rank_icon("Elite Icon", R * 0.32, R * 0.32, 7, unit) end
        return L
    end
    -- the rings stand at the left, open at the bottom; who it is and the numbers stand in the panel beside them
    local R, arm = H / 2, 77
    local cx, cy = R, R
    local j1, j2 = arc_point(cx, cy, R, 326), arc_point(cx, cy, R, 392)
    L[1] = flat("Backdrop", newPath():arc(cx, cy, R, R, 32, 326):curve({ j1[1] + 6, j1[2] - 12 }, { j1[1] + 12, 2 }, { j1[1] + 24, 2 }):arc(W - 14, 16, 14, 14, 270, 360)
        :arc(W - 14, arm - 14, 14, 14, 0, 90):curve({ j2[1] + 12, arm }, { j2[1] + 5, arm }, j2):nodes(), BG, nil, EDGE, 0.96)
    if S.animated then
        L[#L + 1] = does(param("Orbit", "star", cx - R + 0.5, cy - R + 0.5, cx + R - 0.5, cy + R - 0.5, S.accent, S.accent, 0, nil, see(S.accent, 0.38), 40, 0.965), "decor")
        keys(L[#L], nil, nil, { rotation = "0:0;24000:360" })
    end
    local function ring(what, ro, ri)
        local n, s, e = arc_band(cx, cy, R * ri, R * ro, 128, 412, "round", "round")
        L[#L + 1] = ubar(what, unit, n, s, e)
    end
    ring("cast", 0.965, 0.885)
    ring("health", 0.855, 0.65)
    ring("power", 0.62, 0.50)
    local pr = R * 0.47
    L[#L + 1] = pic(make_shape("circle", cx - pr, cy - pr, cx + pr, cy + pr), unit, "circle")
    L[#L + 1] = label("Health Percent", cx - 24, cy + R * 0.58, cx + 24, cy + R * 0.58 + 15, tok(unit, "health.percent"), 12, "CENTER", HEALTH)
    local x0, x1 = H + 8, W - 11
    header(L, unit, straight, x0, x1, 5, o)
    L[#L + 1] = label("Health Text", x0, 35, x0 + 100, 50, (health_texts(unit)), 12, "LEFT", HEALTH)
    L[#L + 1] = label("Resource Text", x0 + 92, 35, x1 - 36, 50, (power_texts(unit)), 10, "RIGHT", MANA)
    L[#L + 1] = label("Resource Percent", x1 - 34, 35, x1, 50, tok(unit, "power.percent"), 10, "RIGHT", MANA)
    L[#L + 1] = spell_icon(x0, 55, 14, unit)
    L[#L + 1] = label("Cast Name Text", x0 + 19, 55, x1 - 42, 69, tok(unit, "cast"), 10, "LEFT", CAST)
    L[#L + 1] = label("Cast Time Text", x1 - 40, 55, x1, 69, tok(unit, "cast.time"), 10, "RIGHT", CAST)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", cx - R * 0.72, cy - R * 0.72, 9, unit) end
    return L
end
