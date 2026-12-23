function cast_bar(S, x, y, w, h, unit)
    local L = S:plate("Plate", x - 14, y - 6, x + w + 14, y + h + 6, 0.92)
    local t = math.max(14, h * 0.48)   -- the words over the bar, never on it
    L[#L + 1] = S:tbar("Cast Bar", x, y + t + 1, x + w, y + h, ("uf.%s.cast"):format(unit), CAST, CAST_PROPS)
    L[#L + 1] = label("Spell Name Text", x + 4, y - 3, x + w - 60, y + t - 1, tok(unit, "cast"), 13, "LEFT")
    L[#L + 1] = label("Cast Time Text", x + w - 60, y - 3, x + w - 4, y + t - 1, tok(unit, "cast.time"), 12, "RIGHT")
    return L
end
