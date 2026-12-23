function FRAME.Rift(S, unit, W, H, o)
    if o.small then return small_frame(S, unit, W, H, o) end
    local R, m = H * 0.46, H / 2
    local L = { flat("Backdrop", poly({ R * 0.9, 0 }, { W - 22, 0 }, { W, m }, { W - 22, H }, { R * 0.9, H }, { R * 0.42, m }), BG, nil, EDGE, 0.95) }
    L[#L + 1] = does(flat("Portrait Rim", hexagon(R + 2, m, R + 2), S.accent), "accent")
    L[#L].obj.grad = grad_v(S.accent, darker(S.accent, 0.75), m - R, m + R, R)
    L[#L + 1] = pic(hexagon(R + 2, m, R - 3), unit)
    for i = 0, 2 do   -- slashes on the point
        local x = W - 48 + i * 8
        L[#L + 1] = does(flat("Slash " .. (i + 1), poly({ x, 0 }, { x + 5, 0 }, { x + 7, 5 }, { x + 2, 5 }), i == 0 and S.accent or mix(S.accent, BG, 0.3 * i)), "accent")
    end
    local b0 = 2 * R + 12
    local top = header(L, unit, straight, b0, W - 26, 6, o)
    lanes(L, S, unit, o, top + 1, H - 6, 11, function(y0, y1)
        local d = math.abs((y0 + y1) / 2 - m) / m
        return b0 - 4, W - 10 - d * 18
    end, function(...) return S:run(...) end)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", R * 0.6, 11, 9, unit) end
    return L
end
