function stepped(x, b0, b1, m, y0, bt, st)
    local m2 = m + bt * 0.9
    return poly({ x(m, y0), y0 }, { x(b1, y0), y0 }, { x(b1, y0 + bt), y0 + bt }, { x(m2, y0 + bt), y0 + bt }, { x(m2, y0 + st + bt), y0 + st + bt },
        { x(b0, y0 + st + bt), y0 + st + bt }, { x(b0, y0 + st), y0 + st }, { x(m, y0 + st), y0 + st }),
        { x(b0, y0 + st + bt / 2), y0 + st + bt / 2 }, { x(b1, y0 + bt / 2), y0 + bt / 2 }
end
