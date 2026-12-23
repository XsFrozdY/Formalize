function FRAME.Facet(S, unit, W, H, o)
    local small = o.small
    local L, x, s, m = slanted_panel(S, unit, W, H, H * (small and 0.72 or 0.60))
    local b0, b1 = s + m + H * (small and 0.72 or 0.60) + (small and 6 or 10), W - (small and 5 or 8)
    local mid = b0 + (b1 - b0) * 0.32
    if small then
        head_texts(L, x, b0, b1, unit, 2, 14, nil, 10)
        local n, a, e = stepped(x, b0, b1, mid, 17, 11, 5)
        L[#L + 1] = ubar("health", unit, n, a, e)
        n, a, e = para(x, b0, b1, H - 9, H - 4)
        L[#L + 1] = ubar("power", unit, n, a, e)
        L[#L + 1] = label("Health Percent", x(b1, 22) - 46, 16, x(b1, 28) - 3, 29, tok(unit, "health.percent"), 10, "RIGHT")
    else
        header(L, unit, x, b0, b1, 4, o)
        local list = bar_list()
        local top = 34
        local lane = (H - 3 - top) / #list
        local values = { health = { tok(unit, "health.percent"), (health_texts(unit)), HEALTH }, power = { tok(unit, "power.percent"), (power_texts(unit)), MANA },
            cast = { tok(unit, "cast.time"), tok(unit, "cast"), CAST } }
        local names = { health = "Health", power = "Resource", cast = "Cast" }
        for i, what in ipairs(list) do
            local y0 = top + (i - 1) * lane
            if what == "cast" then L[#L + 1] = spell_icon(x(b0, y0) + 6, y0 - 1, lane * 0.40, unit) end
            local st, bt = lane * 0.38, lane * 0.46
            local n, a, e = stepped(x, b0, b1, mid, y0, bt, st)
            L[#L + 1] = ubar(what, unit, n, a, e)
            local v = values[what]
            L[#L + 1] = label(names[what] .. (what == "cast" and " Time Text" or " Percent"), x(b0, y0) + 2, y0, x(mid, y0) - 3, y0 + st, v[1], 9, "RIGHT", v[3])
            L[#L + 1] = label(names[what] .. (what == "cast" and " Name Text" or " Text"), x(mid, y0 + lane) + bt, y0 + bt + 1, x(b1, y0 + lane), y0 + lane, v[2], 10, "RIGHT", v[3])
        end
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", s + m + (small and 6 or 10), m + (small and 6 or 10), small and 7 or 11, unit) end
    return L
end
