function FRAME.Thin(S, unit, W, H, o)
    local small = o.small
    if small then
        local L = { flat("Backdrop", rect(0, 0, W, H), BG, nil, nil, 0.01) }
        L[#L + 1] = label("Name Text", 4, 4, W - 48, 20, tok(unit, "name"), 11, "LEFT")
        L[#L + 1] = label("Health Percent", W - 48, 4, W - 4, 20, tok(unit, "health.percent"), 11, "RIGHT", HEALTH)
        local n, a, b = rect(4, 23, W - 4, 30), { 4, 26.5 }, { W - 4, 26.5 }
        L[#L + 1] = ubar("health", unit, n, a, b)
        L[#L + 1] = ubar("power", unit, rect(4, 33, W - 4, 36), { 4, 34.5 }, { W - 4, 34.5 })
        if o.elite then L[#L + 1] = rank_icon("Elite Icon", W - 58, 12, 6, unit) end
        return L
    end
    local L = { flat("Backdrop", rect(0, 0, W, H), BG, nil, nil, 0.01) }
    local top = header(L, unit, straight, 6, W - 6, 1, o, 14)
    local y = top + 16
    local rows = { health = { 8, 12 }, power = { 4, 10 }, cast = { 4, 10 } }
    for _, what in ipairs(bar_list(o)) do
        local h, fs = rows[what][1], rows[what][2]
        local nm, v = bar_text(what, unit)
        local xa = what == "cast" and 6 + fs + 8 or 6
        if what == "cast" then L[#L + 1] = spell_icon(6, y - fs - 4, fs + 4 + h, unit) end
        L[#L + 1] = label(nm, xa, y - fs - 4, W - 60, y - 1, v, fs, "LEFT", what == "health" and WHITE or BARS[what][3]())
        L[#L + 1] = label(PCT[what][1], W - 60, y - fs - 4, W - 6, y - 1, tok(unit, PCT[what][2]), fs, "RIGHT", BARS[what][3]())
        L[#L + 1] = ubar(what, unit, rect(xa, y, W - 6, y + h), { xa, y + h / 2 }, { W - 6, y + h / 2 })
        y = y + h + 14
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", W - 70, 10, 8, unit) end
    return L
end
