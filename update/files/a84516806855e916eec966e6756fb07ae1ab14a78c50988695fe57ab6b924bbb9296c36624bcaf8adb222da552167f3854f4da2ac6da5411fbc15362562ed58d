---------------------------------------------------------------------- bars on their own (Bars menu)
function bar_shape(kind, W, H)
    if STYLES[kind] then return STYLES[kind]:run(0, 0, W, H) end
    if kind == "Straight" then return rect(0, 0, W, H), { 0, H / 2 }, { W, H / 2 } end
    if kind == "Chevron" then
        local a = H / 2
        return poly({ 0, 0 }, { W - a, 0 }, { W, a }, { W - a, H }, { 0, H }, { a, a }), { a, a }, { W, a }
    end
    if kind == "Ring" or kind == "Half Ring" then
        local R = W / 2
        if kind == "Ring" then return arc_band(R, R, R - H, R, 130, 410, "round", "round") end
        return arc_band(R, R, R - H, R, 180, 360)
    end
    if kind == "Ring and Straight" then
        local R = H * 2.4
        local n, line = orbit_run(R, R, R - H, R, 40, W, 0, H)
        return n, line[1], line[#line], line
    end
    error("bar kind " .. tostring(kind))
end
function make_bar(name, kind, W, H, source, color, props)
    local n, s, e, line = bar_shape(kind, W, H)
    local L = bar(name, n, s, e, source, color, nil, 0, nil, upd({ ["bar.bg"] = "1" }, props or {}))
    if line then L.line = line end
    return L
end
