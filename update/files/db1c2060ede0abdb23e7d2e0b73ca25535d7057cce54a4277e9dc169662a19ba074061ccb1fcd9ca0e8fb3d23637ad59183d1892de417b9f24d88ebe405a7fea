function FRAME.Facet(S, unit, W, H, o)
    local small = o.small
    local L, x, s, m = slanted_panel(S, unit, W, H, H * (small and 0.72 or 0.60))
    local b0, b1 = s + m + H * (small and 0.72 or 0.60) + (small and 6 or 10), W - (small and 5 or 8)
    local mid = b0 + (b1 - b0) * 0.32
    if small then
        head_texts(L, x, b0, b1, unit, 2, 14, nil, 10)
        local n, a, e = stepped(x, b0, b1 - 34, mid, 17, 11, 5)
        L[#L + 1] = ubar("health", unit, n, a, e)
        n, a, e = para(x, b0, b1, H - 9, H - 4)
        L[#L + 1] = ubar("power", unit, n, a, e)
        L[#L + 1] = label("Health Percent", x(b1 - 34, 17) + 2, 16, x(b1, 28), 30, tok(unit, "health.percent"), 10, "RIGHT")
    else
        header(L, unit, x, b0, b1, 4, o)
        lanes(L, S, unit, o, 37, H - 6, 11, function(y0, y1) return x(b0, y1), x(b1, y1) end, function(xa, y0, xb, y1)
            local h = y1 - y0
            local function sx(base, y) return base - s * (y - y1) / H end
            return stepped(sx, xa, xb, xa + (xb - xa) * 0.34, y0, h * 0.68, h * 0.32)
        end)
    end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", s + m + (small and 6 or 10), m + (small and 6 or 10), small and 7 or 11, unit) end
    return L
end
