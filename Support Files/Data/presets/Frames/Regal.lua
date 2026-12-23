function FRAME.Regal(S, unit, W, H, o)
    if o.small then return small_frame(S, unit, W, H, o) end
    local R = H * 0.44
    local cx, cy = R + 4, H * 0.5
    local L = { flat("Backdrop", rounded(cx, 3, W, H - 3, 8), BG, nil, EDGE, 0.96) }
    L[#L + 1] = does(shape("Name Plate", rounded(cx + R * 0.5, 6, W - 5, 22, 4), mix(S.accent, BG, 0.7), mix(S.accent, BG, 0.45), 1, VISUAL, nil, grad_h(mix(S.accent, BG, 0.45), mix(S.accent, BG, 0.88), cx + R * 0.5, W - 5, 14)), "decor")
    L[#L + 1] = does(param("Portrait Ring", "circle", cx - R - 3, cy - R - 3, cx + R + 3, cy + R + 3, S.accent, darker(S.accent, 0.6), 1.5), "accent")
    L[#L].obj.grad = grad_v(lighter(S.accent, 0.45), darker(S.accent, 0.55), cy - R - 3, cy + R + 3, cx)
    L[#L + 1] = param("Portrait Bed", "circle", cx - R + 2, cy - R + 2, cx + R - 2, cy + R - 2, INK, INK, 0)
    L[#L + 1] = pic(make_shape("circle", cx - R + 4, cy - R + 4, cx + R - 4, cy + R - 4), unit, "circle")
    local b0, b1 = cx + R + 9, W - 10
    local icons = unit == "player" and 36 or 19
    L[#L + 1] = label("Name Text", b0, 6, b1 - icons, 22, tok(unit, "name"), 13, "LEFT")
    L[#L + 1] = pvp_icon(b1 - icons + 2, 6, 16, unit)
    if unit == "player" then L[#L + 1] = rested_icon(b1 - 17, 6, 16) end
    local xm = (b0 + b1) / 2
    L[#L + 1] = does(label("Guild Text", b0, 23, xm, 35, tok(unit, "guild"), 10, "LEFT", SUB), "details")
    L[#L + 1] = does(label(unit == "player" and "Place Text" or "Class Text", xm, 23, b1, 35, unit == "player" and "{map.zone}" or tok(unit, "class"), 10, "RIGHT", SUB), "details")
    lanes(L, S, unit, o, 38, H - 8, 11, function(y0, y1)
        local d = math.abs((y0 + y1) / 2 - cy)
        return cx + math.sqrt(math.max(0, (R + 8) ^ 2 - d * d)), b1
    end, function(...) return S:run(...) end)
    L[#L + 1] = param("Level Disc", "circle", cx - R * 0.95, cy + R * 0.42, cx - R * 0.95 + 24, cy + R * 0.42 + 24, INK, S.accent, 2)
    L[#L + 1] = label("Level Text", cx - R * 0.95, cy + R * 0.42 + 4, cx - R * 0.95 + 24, cy + R * 0.42 + 20, tok(unit, "level"), 11, "CENTER", LEVEL)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", cx - R * 0.6, cy - R * 0.72, 9, unit) end
    return L
end
