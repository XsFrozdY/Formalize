---------------------------------------------------------------------- layers
function copy(t)
    local o = {}
    for k, v in pairs(t) do o[k] = v end
    return o
end

function grad_v(top, bottom, y0, y1, x, o0, o1, mid)
    local stops = { { 0.0, top, o0 or 1.0 } }
    if mid then stops[#stops + 1] = mid end
    stops[#stops + 1] = { 1.0, bottom, o1 or 1.0 }
    return { 1, { x or 0, y0 }, { x or 0, y1 }, stops }
end
function grad_h(left, right, x0, x1, y, o0, o1)
    return { 1, { x0, y or 0 }, { x1, y or 0 }, { { 0.0, left, o0 or 1.0 }, { 1.0, right, o1 or 1.0 } } }
end

-- a layer: { name, kind, props, obj = { closed, filled, fill, stroke, width, nodes, grad, cap }, line }
function shape(name, nodes, fill, stroke, width, kind, props, grad, closed, filled, cap)
    if closed == nil then closed = true end
    if filled == nil then filled = closed end
    return { name = name, kind = kind or VISUAL, props = copy(props or {}),
        obj = { closed = closed, filled = filled, fill = fill, stroke = stroke or darker(fill), width = width or 1.5, nodes = nodes,
            grad = grad, cap = cap or 0 } }
end
function stroke(name, nodes, color, width, cap, props)
    return shape(name, nodes, color, color, width or 2.0, VISUAL, props, nil, false, false, cap or 0)
end
function param(name, kind, l, t, r, b, fill, stroke_c, width, props, grad, points, inner, radius, lkind)
    local P = { ["shape.kind"] = kind }
    if kind == "star" then P["shape.points"] = tostring(points or 5); P["shape.inner"] = num(inner or 0.5) end
    if kind == "rounded" then P["shape.radius"] = num(radius or 8) end
    for k, v in pairs(props or {}) do P[k] = v end
    return shape(name, make_shape(kind, l, t, r, b, points, inner, radius), fill, stroke_c, width, lkind, P, grad)
end

function bar(name, nodes, start, finish, source, color, stroke_c, width, grad, props, preview)
    local P = { ["bar.source"] = source }
    if preview then P["bar.preview"] = num(preview) end
    for k, v in pairs(props or {}) do P[k] = v end
    local L = shape(name, nodes, color, stroke_c or INK, width or 1.5, ACTION, P, grad)
    L.line = { start, finish }
    return L
end

TEXTBOX = rgb("#8A8A8A")
function text(name, x0, y0, x1, y1, value, size, align, color, source, outline)
    if not source then
        local toks = {}
        for t in value:gmatch("{([^}]*)}") do toks[#toks + 1] = t end
        source = toks[#toks] or "text"
    end
    local P = { role = "text", ["text.value"] = value, ["text.source"] = source, ["text.size"] = num(size or 14),
        ["text.align"] = align or "CENTER", ["text.color"] = hexc(color or WHITE) }
    if outline and outline ~= "OUTLINE" then P["text.outline"] = outline end
    local L = shape(name, rect(x0, y0, x1, y1), rgb("#12161C"), TEXTBOX, 1.0, VISUAL, P)
    L.obj.filled = false
    L.obj.text = true
    return L
end

function find(layers, name)
    for _, L in ipairs(layers) do if L.name == name then return L end end
    error("no layer " .. name)
end
function append(L, items) for _, x in ipairs(items) do L[#L + 1] = x end; return L end
