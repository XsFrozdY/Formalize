---------------------------------------------------------------------- the looks: panels with depth, gloss, effects, five more styles
-- Every look has a base (which of the shapes below it is drawn with), an accent and the two tones of its panels.
-- S.animated: 3D portraits, effects and keyframes; otherwise 2D portraits and still pictures.
Style = {}
Style.__index = Style
FRAME = {}
function look(name, base, accent, desc, animated)
    local a = rgb(accent)
    return setmetatable({ name = name, base = base, accent = a, desc = desc, animated = animated or false,
        top = mix(rgb("#282C33"), a, 0.06), bot = mix(rgb("#0D0F13"), a, 0.03), edge = mix(rgb("#4A505A"), a, 0.18) }, Style)
end
function fx(L, name, kind, props)
    L.fx = copy(L.fx or {})
    L.fx[#L.fx + 1] = { name = name, props = upd({ ["effect.kind"] = kind }, props or {}) }
    return L
end
function does(L, what) L.props["ui.part"] = what; return L end
-- a panel: lighter at the top, a thin edge
function glass(S, name, nodes, o, props)
    local x0, y0, x1, y1 = box_of(nodes)
    return does(shape(name, nodes, mix(S.top, S.bot, 0.5), S.edge, 1, VISUAL, props, grad_v(S.top, S.bot, y0, y1, (x0 + x1) / 2, o or 0.96, o or 0.96)), "panel")
end
-- a second, fainter line inside a panel's edge
function inner_line(S, name, nodes, d)
    local x0, y0, x1, y1 = box_of(nodes)
    local cx, cy, kx, ky = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0 - 2 * d) / (x1 - x0), (y1 - y0 - 2 * d) / (y1 - y0)
    local c = mix(S.top, WHITE, 0.10)
    return does(shape(name, map_nodes(nodes, function(x, y) return cx + (x - cx) * kx, cy + (y - cy) * ky end), c, c, 1, VISUAL, nil, nil, true, false), "decor")
end
-- the light on the upper half of a bar
function gloss(L)
    local x0, y0, x1, y1 = box_of(L.obj.nodes)
    return does(shape(L.name .. " Gloss", L.obj.nodes, WHITE, WHITE, 0, VISUAL, nil,
        { 1, { (x0 + x1) / 2, y0 }, { (x0 + x1) / 2, y1 }, { { 0, WHITE, 0.34 }, { 0.48, WHITE, 0.08 }, { 0.52, WHITE, 0 }, { 1, rgb("#000000"), 0.16 } } }), "decor")
end
-- a line of light that fades out at both ends
function beam(name, x0, x1, y, h, color, o)
    return does(shape(name, rect(x0, y - h / 2, x1, y + h / 2), color, color, 0, VISUAL, nil,
        { 1, { x0, y }, { x1, y }, { { 0, color, 0 }, { 0.5, color, o or 1 }, { 1, color, 0 } } }), "accent")
end
function pvp_icon(x, y, s, unit)
    return shape("PvP Icon", make_shape("circle", x, y, x + s, y + s), RAISED, EDGE, 0, VISUAL, { role = "pvpicon", ["pvpicon.unit"] = unit }, see(RAISED, 0.01))
end
function rested_icon(x, y, s)
    return shape("Rested Icon", make_shape("circle", x, y, x + s, y + s), RAISED, EDGE, 0, VISUAL, { role = "restedicon", ["restedicon.unit"] = "player" }, see(RAISED, 0.01))
end
function spell_icon(x, y, s, unit) return cast_icon("Cast Icon", rounded(x, y, x + s, y + s, 2), unit) end
function chamfer(x0, y0, x1, y1, c)
    return poly({ x0 + c, y0 }, { x1 - c, y0 }, { x1, y0 + c }, { x1, y1 - c }, { x1 - c, y1 }, { x0 + c, y1 }, { x0, y1 - c }, { x0, y0 + c })
end
function hexagon(cx, cy, r) local h = r * 0.866; return poly({ cx - r / 2, cy - h }, { cx + r / 2, cy - h }, { cx + r, cy }, { cx + r / 2, cy + h }, { cx - r / 2, cy + h }, { cx - r, cy }) end
function diamond(cx, cy, r) return poly({ cx, cy - r }, { cx + r, cy }, { cx, cy + r }, { cx - r, cy }) end
function shield(x0, y0, x1, y1)
    local cx, h = (x0 + x1) / 2, y1 - y0
    return newPath():pt(x0, y0 + h * 0.07):curve({ x0 + (cx - x0) * 0.4, y0 + h * 0.07 }, { cx - (cx - x0) * 0.3, y0 + h * 0.03 }, { cx, y0 })
        :curve({ cx + (cx - x0) * 0.3, y0 + h * 0.03 }, { x1 - (cx - x0) * 0.4, y0 + h * 0.07 }, { x1, y0 + h * 0.07 })
        :pt(x1, y0 + h * 0.55):curve({ x1, y0 + h * 0.78 }, { cx + (cx - x0) * 0.45, y0 + h * 0.92 }, { cx, y1 })
        :curve({ cx - (cx - x0) * 0.45, y0 + h * 0.92 }, { x0, y0 + h * 0.78 }, { x0, y0 + h * 0.55 }):nodes()
end
-- half circle to the left, half square to the right
function half_square(cx, cy, r)
    local q = r * 0.74
    return newPath():arc(cx, cy, r, r, 90, 270):curve({ cx + q * 0.45, cy - r }, { cx + q * 0.8, cy - r * 0.86 }, { cx + q, cy - r * 0.62 })
        :pt(cx + q, cy + r * 0.62):curve({ cx + q * 0.8, cy + r * 0.86 }, { cx + q * 0.45, cy + r }, { cx, cy + r }):nodes()
end
