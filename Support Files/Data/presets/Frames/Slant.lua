function FRAME.Slant(S, unit, W, H, o)
    local small, s = o.small, H * 0.24
    local function x(base, y) return base - s * y / H end
    local L = { flat("Backdrop", poly({ s, 0 }, { W, 0 }, { W - s, H }, { 0, H }), BG, nil, EDGE, 0.96) }
    if small then
        L[#L + 1] = does(flat("Accent Edge", para(x, s, s + 4, 0, H), S.accent), "accent")
        L[#L + 1] = label("Name Text", s + 8, 2, W - 56, 16, tok(unit, "name"), 11, "LEFT")
        L[#L + 1] = label("Level Text", W - 56, 2, W - 8, 16, tok(unit, "level"), 11, "RIGHT", LEVEL)
        local n, a, e = para(x, s + 7, W - 5, 18, 32)
        L[#L + 1] = ubar("health", unit, n, a, e)
        n, a, e = para(x, s + 7, W - 5, 35, H - 4)
        L[#L + 1] = ubar("power", unit, n, a, e)
        L[#L + 1] = label("Health Percent", x(s + 7, 32) + 10, 18, x(W - 5, 32) - 6, 32, tok(unit, "health.percent"), 10, "RIGHT")
    else
        -- two leaning stripes run down the left edge
        L[#L + 1] = does(flat("Accent Edge", para(x, s, s + 7, 0, H), S.accent), "accent")
        L[#L + 1] = does(flat("Accent Edge 2", para(x, s + 10, s + 13, 0, H), mix(S.accent, BG, 0.45)), "accent")
        local b0, b1 = s + 22, W - 9
        header(L, unit, x, b0, b1, 5, o, 14)
        lanes(L, S, unit, o, 38, H - 6, 11, function(y0, y1) return x(b0, y1), x(b1, y1) end,
            function(xa, y0, xb, y1) local d = s * (y1 - y0) / H; return para(straight_slant(d, y0, y1), xa, xb, y0, y1) end)
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", small and W - 62 or W - 92, small and 9 or 13, small and 6 or 9, unit) end
    return L
end
