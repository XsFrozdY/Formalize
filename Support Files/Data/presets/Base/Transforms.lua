---------------------------------------------------------------------- transforms
function map_nodes(nodes, f)
    local out = {}
    for i, n in ipairs(nodes) do
        local ax, ay = f(n[2], n[3])
        local bx, by = f(n[4], n[5])
        local cx, cy = f(n[6], n[7])
        out[i] = { n[1], ax, ay, bx, by, cx, cy }
    end
    return out
end
MIRROR_KIND = { ["circlesquare.dr"] = "circlesquare.dl", ["circlesquare.dl"] = "circlesquare.dr",
    ["circlesquare.ur"] = "circlesquare.ul", ["circlesquare.ul"] = "circlesquare.ur" }
function transform_layers(layers, f, mirror, size)
    local out = {}
    for _, L0 in ipairs(layers) do
        local L = copy(L0)
        L.props = copy(L0.props)
        local o = copy(L0.obj)
        o.nodes = map_nodes(o.nodes, f)
        if o.grad then
            local g = o.grad
            local ax, ay = f(g[2][1], g[2][2])
            local bx, by = f(g[3][1], g[3][2])
            o.grad = { g[1], { ax, ay }, { bx, by }, g[4] }
        end
        L.obj = o
        if L0.line then
            L.line = {}
            for i, p in ipairs(L0.line) do local x, y = f(p[1], p[2]); L.line[i] = { x, y } end
        end
        local P = L.props
        if mirror and P.role == "text" then
            local al = P["text.align"] or "CENTER"
            P["text.align"] = ({ LEFT = "RIGHT", RIGHT = "LEFT" })[al] or al
        end
        if P["shape.kind"] then
            local kind = P["shape.kind"]
            if mirror then kind = MIRROR_KIND[kind] or kind; P["shape.kind"] = kind end
            if P["shape.radius"] then P["shape.radius"] = num(tonumber(P["shape.radius"]) * (size or 1)) end
        end
        out[#out + 1] = L
    end
    return out
end
function moved(layers, dx, dy) return transform_layers(layers, function(x, y) return x + dx, y + dy end) end
function scaled(layers, s, ox, oy)
    ox, oy = ox or 0, oy or 0
    local out = transform_layers(layers, function(x, y) return ox + (x - ox) * s, oy + (y - oy) * s end, false, s)
    for _, L in ipairs(out) do
        if L.props["text.size"] then L.props["text.size"] = num(math.max(9.0, round(tonumber(L.props["text.size"]) * s))) end
        if L.props.role ~= "text" then L.obj.width = floor(L.obj.width * math.max(0.75, s) * 100 + 0.5) / 100 end
    end
    return out
end
function mirrored(layers, axis_x) return transform_layers(layers, function(x, y) return 2 * axis_x - x, y end, true) end
function bounds(layers)
    local x0, y0, x1, y1 = math.huge, math.huge, -math.huge, -math.huge
    for _, L in ipairs(layers) do
        for _, n in ipairs(L.obj.nodes) do
            x0 = math.min(x0, n[2]); x1 = math.max(x1, n[2]); y0 = math.min(y0, n[3]); y1 = math.max(y1, n[3])
        end
    end
    return x0, y0, x1, y1
end
function retarget(layers, old, new)
    local out = {}
    for _, L0 in ipairs(layers) do
        local L = copy(L0)
        local P = {}
        for k, v in pairs(L0.props) do
            if k == "text.value" or k == "text.source" or k == "bar.source" then
                v = v:gsub("uf%." .. old .. "%.", "uf." .. new .. ".")
            end
            if (k == "portrait.unit" or k == "elite.unit" or k == "casticon.unit") and v == old then v = new end
            P[k] = v
        end
        L.props = P
        out[#out + 1] = L
    end
    return out
end
function at(layers, x, y)
    local l, t = bounds(layers)
    return moved(layers, x - l, y - t)
end
function target_of(layers, unit)
    local l, _, r = bounds(layers)
    return retarget(mirrored(layers, (l + r) / 2), "player", unit or "target")
end
function drop(layers, ...)
    local gone = {}
    for _, n in ipairs({ ... }) do gone[n] = true end
    local out = {}
    for _, L in ipairs(layers) do if not gone[L.name] then out[#out + 1] = L end end
    return out
end
