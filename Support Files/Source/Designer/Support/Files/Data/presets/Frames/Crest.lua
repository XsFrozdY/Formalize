function FRAME.Crest(S, unit, W, H, o)
    local small = o.small
    local pw = H * (small and 0.72 or 0.62)
    local L, x, s, m = slanted_panel(S, unit, W, H, pw)
    local b0, b1 = s + m + pw + (small and 6 or 10), W - (small and 5 or 9)
    if small then
        head_texts(L, x, b0, b1, unit, 2, 14, nil, 10)
        local n, a, e = para(x, b0, b1 - 34, 18, 33)
        L[#L + 1] = ubar("health", unit, n, a, e)
        n, a, e = para(x, b0, b1, 36, H - 3)
        L[#L + 1] = ubar("power", unit, n, a, e)
        L[#L + 1] = label("Health Percent", x(b1 - 34, 18) + 2, 18, x(b1, 33), 33, tok(unit, "health.percent"), 11, "RIGHT")
    else
        header(L, unit, x, b0, b1, 4, o)
        lanes(L, S, unit, o, 37, H - 6, 11, function(y0, y1) return x(b0, y1), x(b1, y1) end,
            function(xa, y0, xb, y1) local d = s * (y1 - y0) / H; return para(straight_slant(d, y0, y1), xa, xb, y0, y1) end)
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", s + m + (small and 6 or 10), m + (small and 6 or 10), small and 7 or 11, unit) end
    return L
end
