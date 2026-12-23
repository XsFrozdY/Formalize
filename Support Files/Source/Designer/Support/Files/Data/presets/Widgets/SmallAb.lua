function small_ab(S, name, id, x, y, size, when)
    local w = 10 * size
    local L = { flat(name .. " Plate", S:outline(x, y, x + w + 20, y + size + 6), BG, nil, EDGE, 0.9), actionbar_layer(name, x + 10, y + 3, x + 10 + w, y + 3 + size, id, 10, 1) }
    for _, q in ipairs(L) do with_collapse(q, when) end
    return L
end
