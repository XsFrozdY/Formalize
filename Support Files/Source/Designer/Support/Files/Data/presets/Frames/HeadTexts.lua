function head_texts(L, x, b0, b1, unit, y0, h1, h2, s1, s2)
    L[#L + 1] = label("Name Text", x(b0, y0) , y0, x(b1, y0 + h1) - 28, y0 + h1, tok(unit, "name"), s1, "LEFT")
    L[#L + 1] = label("Level Text", x(b1, y0 + h1) - 26, y0, x(b1, y0 + h1), y0 + h1, tok(unit, "level"), s1, "RIGHT", LEVEL)
    if h2 then L[#L + 1] = label("Guild Text", x(b0, y0 + h1), y0 + h1, x(b1, y0 + h1 + h2) - 60, y0 + h1 + h2, tok(unit, "guild"), s2, "LEFT", SUB) end
end
