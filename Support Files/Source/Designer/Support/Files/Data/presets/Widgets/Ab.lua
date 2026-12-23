-- one action bar on its plate, filling the box
function ab(S, id, x0, y0, x1, y1, name)
    local tall = y1 - y0 > x1 - x0
    local L = { flat(name .. " Plate", tall and (S.base == "Crest" and rect or function(...) return S:box(...) end)(x0, y0, x1, y1) or S:outline(x0, y0, x1, y1), BG, nil, EDGE, 0.9) }
    L[1] = glass(S, L[1].name, L[1].obj.nodes, 0.9)
    if tall then
        local w = math.min(x1 - x0 - 8, (y1 - y0 - 8) / 12)
        local cx = (x0 + x1) / 2
        L[2] = actionbar_layer(name, cx - w / 2, y0 + 4, cx + w / 2, y1 - 4, id, 12, 12)
    else
        local h, cy = math.min(y1 - y0 - 6, (x1 - x0 - 24) / 12), (y0 + y1) / 2
        L[2] = actionbar_layer(name, x0 + 12, cy - h / 2, x1 - 12, cy + h / 2, id, 12, 1)
    end
    return L
end
