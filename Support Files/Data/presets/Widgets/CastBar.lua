function cast_bar(S, x, y, w, h, unit)
    local L = S:plate("Plate", x - 14, y - 6, x + w + 14, y + h + 6, 0.92)
    L[#L + 1] = S:tbar("Cast Bar", x, y, x + w, y + h, ("uf.%s.cast"):format(unit), CAST, CAST_PROPS)
    L[#L + 1] = label("Spell Name Text", x + 14, y, x + w - 70, y + h, tok(unit, "cast"), 13, "LEFT")
    L[#L + 1] = label("Cast Time Text", x + w - 70, y, x + w - 14, y + h, tok(unit, "cast.time"), 12, "RIGHT")
    return L
end
