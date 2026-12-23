function FRAME.Bastion(S, unit, W, H, o)
    if o.small then return small_frame(S, unit, W, H, o) end
    local P = H * 0.66
    local L = { flat("Backdrop", chamfer(0, 0, W, H, 12), BG, nil, EDGE, 0.96) }
    L[#L + 1] = does(shape("Shield Plate", shield(10, 8, 18 + P, H - 8), S.accent, darker(S.accent, 0.5), 1, VISUAL, nil, grad_v(S.accent, darker(S.accent, 0.72), 8, H - 8, P / 2)), "accent")
    L[#L + 1] = pic(shield(15, 14, 13 + P, H - 15), unit)
    local b0, b1 = P + 28, W - 14
    local top = header(L, unit, straight, b0, b1, 5, o)
    L[#L + 1] = does(flat("Header Line", rect(b0, top - 1, b1, top), S.edge), "decor")
    lanes(L, S, unit, o, top + 3, H - 7, 11, function() return b0, b1 end, function(...) return S:run(...) end)
    for i, q in ipairs({ { 7, 7 }, { W - 7, 7 }, { 7, H - 7 }, { W - 7, H - 7 } }) do L[#L + 1] = does(flat("Rivet " .. i, diamond(q[1], q[2], 2.5), S.accent), "accent") end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", 20, 17, 9, unit) end
    return L
end
