function ubar(what, unit, nodes, s, e, line)
    local B = BARS[what]
    local L = bar(B[1], nodes, s, e, ("uf.%s.%s"):format(unit, B[2]), B[3](), nil, 0, nil, B[4]())
    L.props["bar.preview"] = num(({ health = 0.9, power = 0.7, xp = 0.27, cast = 0.6 })[what])
    if line then L.line = line end
    return L
end
