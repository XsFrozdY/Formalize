function small_frame(S, unit, W, H, o)
    local s = H - 8
    local L = { flat("Backdrop", S:outline(0, 0, W, H), BG, nil, EDGE, 0.96) }
    local n, kind = S:face(4, 4, s)
    L[2] = pic(n, unit, kind)
    local x0, x1 = s + 10, W - (S.base == "Rift" and 8 or 7)
    L[#L + 1] = label("Name Text", x0, 3, x1 - 26, 17, tok(unit, "name"), 11, "LEFT")
    L[#L + 1] = label("Level Text", x1 - 26, 3, x1, 17, tok(unit, "level"), 10, "RIGHT", LEVEL)
    local a, b
    n, a, b = S:run(x0, 18, x1 - 33, H - 12)
    L[#L + 1] = ubar("health", unit, n, a, b)
    L[#L + 1] = label("Health Percent", x1 - 31, 18, x1, H - 12, tok(unit, "health.percent"), 10, "RIGHT")
    n, a, b = S:run(x0, H - 10, x1 - (S.base == "Rift" and 8 or 0), H - 5)
    L[#L + 1] = ubar("power", unit, n, a, b)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", 9, 9, 7, unit) end
    return L
end
