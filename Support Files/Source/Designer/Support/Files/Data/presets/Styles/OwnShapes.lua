---------------------------------------------------------------------- the shapes of the five own styles
OWN = { Vesper = true, Bastion = true, Rift = true, Regal = true, Thin = true }
function own_outline(S, x0, y0, x1, y1)
    local w, h = x1 - x0, y1 - y0
    if S.base == "Vesper" then return rounded(x0, y0, x1, y1, math.min(18, h / 2, w / 2)) end
    if S.base == "Bastion" then return chamfer(x0, y0, x1, y1, math.min(10, h * 0.26, w * 0.26)) end
    if S.base == "Rift" then
        local c = math.min(16, h * 0.32, w * 0.32)
        return poly({ x0 + c, y0 }, { x1, y0 }, { x1, y1 - c }, { x1 - c, y1 }, { x0, y1 }, { x0, y0 + c })
    end
    return rounded(x0, y0, x1, y1, math.min(S.base == "Regal" and 8 or 4, h / 2, w / 2))
end
function own_mark(S, name, x0, y0, x1, y1)
    local h, w, c = y1 - y0, x1 - x0, S.accent
    if S.base == "Vesper" then return beam(name, x0 + math.min(18, w * 0.2), x1 - math.min(18, w * 0.2), y1 - 1, 2, c)
    elseif S.base == "Bastion" then
        local q = math.min(10, h * 0.26, w * 0.26)
        return does(stroke(name, newPath():pt(x0 + 0.5, y0 + q + 8):pt(x0 + 0.5, y0 + q):pt(x0 + q, y0 + 0.5):pt(x0 + q + math.min(26, w * 0.2), y0 + 0.5):nodes(false), c, 2.5, 1), "accent")
    elseif S.base == "Rift" then
        local q = math.min(16, h * 0.32, w * 0.32)
        return does(flat(name, poly({ x0 + q, y0 }, { x0 + q + math.min(60, w * 0.3), y0 }, { x0 + q + math.min(56, w * 0.28), y0 + 3 }, { x0 + q + 1, y0 + 3 }, { x0 + 3, y0 + q + 1 }, { x0, y0 + q }), c), "accent")
    elseif S.base == "Regal" then return beam(name, x0 + 6, x1 - 6, y0 + 1.5, 2, c) end
    return does(flat(name, rect(x0 + 6, y1 - 2, x0 + 6 + math.min(28, w * 0.25), y1), c), "accent")
end
function own_box(S, x0, y0, x1, y1)
    local h, w = y1 - y0, x1 - x0
    if S.base == "Bastion" then return chamfer(x0, y0, x1, y1, math.min(4, h * 0.25, w * 0.25)) end
    if S.base == "Rift" then
        local c = math.min(7, h * 0.35, w * 0.35)
        return poly({ x0 + c, y0 }, { x1, y0 }, { x1, y1 - c }, { x1 - c, y1 }, { x0, y1 }, { x0, y0 + c })
    end
    return rounded(x0, y0, x1, y1, math.min(S.base == "Vesper" and 8 or S.base == "Regal" and 4 or 3, h / 2, w / 2))
end
function own_knob(S, cx, cy, r)
    if S.base == "Bastion" then return chamfer(cx - r * 0.7, cy - r, cx + r * 0.7, cy + r, r * 0.35) end
    if S.base == "Rift" then return diamond(cx, cy, r) end
    return make_shape("circle", cx - r, cy - r, cx + r, cy + r)
end
function own_run(S, x0, y0, x1, y1)
    local h, ym = y1 - y0, (y0 + y1) / 2
    if S.base == "Vesper" then
        local r = math.min(h / 2, (x1 - x0) / 2)
        return newPath():arc(x1 - r, ym, r, r, 270, 450):arc(x0 + r, ym, r, r, 90, 270):nodes(), { x0, ym }, { x1, ym }
    elseif S.base == "Bastion" then return chamfer(x0, y0, x1, y1, h * 0.28), { x0, ym }, { x1, ym }
    elseif S.base == "Rift" then
        local a = h * 0.42
        return poly({ x0, y0 }, { x1 - a, y0 }, { x1, ym }, { x1 - a, y1 }, { x0, y1 }, { x0 + a, ym }), { x0 + a, ym }, { x1, ym }
    elseif S.base == "Regal" then
        local r = math.min(3, h * 0.3)
        return newPath():arc(x1 - r, y0 + r, r, r, 270, 360):arc(x1 - r, y1 - r, r, r, 0, 90):arc(x0 + r, y1 - r, r, r, 90, 180):arc(x0 + r, y0 + r, r, r, 180, 270):nodes(), { x0, ym }, { x1, ym }
    end
    return rect(x0, y0, x1, y1), { x0, ym }, { x1, ym }
end
-- the outline of a portrait in a box s high; returns nodes, shape kind
function Style:face(x, y, s)
    local b = self.base
    if b == "Vesper" then return make_shape("squircle", x, y, x + s, y + s), "squircle" end
    if b == "Bastion" then return shield(x + s * 0.04, y, x + s * 0.96, y + s) end
    if b == "Rift" then return hexagon(x + s / 2, y + s / 2, s / 2) end
    if b == "Crest" or b == "Facet" or b == "Slant" then local k = s * 0.22; return poly({ x + k, y }, { x + s, y }, { x + s - k, y + s }, { x, y + s }) end
    if b == "Plume" then return half_square(x + s / 2, y + s / 2, s / 2) end
    if b == "Thin" then return rounded(x, y, x + s, y + s, 4) end
    return make_shape("circle", x, y, x + s, y + s), "circle"
end
