function FRAME.Vesper(S, unit, W, H, o)
    if o.small then return small_frame(S, unit, W, H, o) end
    local P = H * 0.78
    local py = (H - P) / 2
    local L = { flat("Backdrop", rounded(P * 0.42, 0, W, H, 18), BG, nil, EDGE, 0.94) }
    L[#L + 1] = param("Portrait Rim", "squircle", 0, py - 4, P + 8, py + P + 4, S.accent, S.accent, 0)
    L[#L].obj.grad = grad_v(S.accent, mix(S.accent, BG, 0.75), py - 4, py + P + 4, P / 2)
    L[#L + 1] = pic(make_shape("squircle", 4, py, 4 + P, py + P), unit, "squircle")
    local b0, b1 = P + 16, W - 13
    local top = header(L, unit, straight, b0, b1, 5, o)
    lanes(L, S, unit, o, top + 1, H - 8, 11, function() return b0, b1 end, function(...) return S:run(...) end)
    L[#L + 1] = beam("Accent Line", P * 0.6, W - 24, H - 1.5, 2.5, S.accent)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", 12, py + 7, 9, unit) end
    return L
end
