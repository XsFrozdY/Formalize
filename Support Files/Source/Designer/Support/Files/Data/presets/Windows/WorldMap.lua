function world_map(S, x, y, w, h)
    local L = chrome(S, x, y, w, h, "{map.zone}", 28, nil, 15, { x + 14, y + 44, x + w - 14, y + h - 36 })
    find(L, "Title Text").obj.nodes = rect(x + 26, y + 6, x + 400, y + 32)
    L[#L + 1] = label("Subzone Text", x + 400, y + 6, x + w - 56, y + 32, "{map.subzone}", 12, "RIGHT", SUB)
    L[#L + 1] = flat("World Map", rect(x + 18, y + 48, x + w - 18, y + h - 40), rgb("#3A5A40"), { role = "map", ["map.shape"] = "square" })
    L[#L + 1] = label("Coordinates Text", x + 18, y + h - 32, x + w - 24, y + h - 10, "{map.coords}", 12, "RIGHT", SUB)
    return L
end
