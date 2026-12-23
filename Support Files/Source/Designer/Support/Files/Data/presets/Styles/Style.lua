---------------------------------------------------------------------- the five styles
-- Based on the templates this project was started from (flat panels, bright flat bars, dim empty bars):
--   Plume  (after "Circle Straight")      rings that leave the portrait and run out as straight bars
--   Halo   (after "Circle")               rings round the portrait, open to the right, the numbers in a panel
--   Facet   (after "Shaped skew")          slanted panel, every bar goes up one step
--   Crest  (after "Skewed")               slanted panel, slanted bars with the numbers in them
--   Slant   (after "Skewed Minimalistic")  no portrait: a level block and flat bars
-- A style draws its plates, bars, buttons and unit frames itself; the Widgets below are laid out once and
-- drawn by whichever style asks for them.
function box_of(nodes)
    local x0, y0, x1, y1 = math.huge, math.huge, -math.huge, -math.huge
    for _, n in ipairs(nodes) do x0 = math.min(x0, n[2]); x1 = math.max(x1, n[2]); y0 = math.min(y0, n[3]); y1 = math.max(y1, n[3]) end
    return x0, y0, x1, y1
end
function rounded(x0, y0, x1, y1, r) return make_shape("rounded", x0, y0, x1, y1, nil, nil, math.min(r, (x1 - x0) / 2, (y1 - y0) / 2)) end
-- a flat, partly see-through fill
function see(color, o) if not o or o >= 1 then return nil end return grad_v(color, color, 0, 1, 0, o, o) end
function flat(name, nodes, color, props, edge, o)
    return shape(name, nodes, color, edge or color, edge and 1 or 0, VISUAL, props, see(color, o))
end
-- a text; its box is never lower than its font needs
function label(name, x0, y0, x1, y1, value, size, align, color, outline)
    if y1 - y0 < size + 3 then local c = (y0 + y1) / 2; y0, y1 = c - (size + 3) / 2, c + (size + 3) / 2 end
    return text(name, x0, y0, x1, y1, value, size, align, color, nil, outline)
end

STYLES = {}
for _, s in ipairs({
    { "Plume", "#4AFFFF", "Rings leave the portrait and run out as straight bars that carry the numbers." },
    { "Halo", "#E04AFF", "Health, resource, XP and cast rings round the portrait, open to the right, with the numbers in a round panel." },
    { "Facet", "#4DFF82", "One slanted panel; every bar goes up a step, with its percentage and its numbers in the corners the step leaves." },
    { "Crest", "#4ABBFF", "One slanted panel with a slanted portrait and slanted bars, the numbers in the bars and the percentages at their ends." },
    { "Slant", "#8A6BFF", "No portrait: a level block and flat bars with a cut end." },
    { "Vesper", "#8FD3FF", "Soft glass panels, a squircle portrait and capsule bars over a line of light." },
    { "Bastion", "#FFB347", "Cut-corner plates with rivets and a shield round the portrait." },
    { "Rift", "#FF4D6A", "A blade that points at the enemy: hexagon portrait and arrowhead bars." },
    { "Regal", "#FFD24A", "The familiar round portrait and stacked bars, with a metal ring and a name plate." },
    { "Thin", "#E8EEF5", "No panel at all: text over hairline bars." } }) do
    local S = look(s[1], s[1], s[2], s[3])
    STYLES[#STYLES + 1] = S
    STYLES[s[1]] = S
end

-- the outline of a plate
function Style:outline(x0, y0, x1, y1)
    if OWN[self.base] then return own_outline(self, x0, y0, x1, y1) end
    local w, h = x1 - x0, y1 - y0
    if self.base == "Plume" then   -- flat to the left, round to the right
        local a, r = math.min(4, h * 0.2), math.min(h / 2, w / 2, 22)
        return newPath():arc(x0 + a, y0 + a, a, a, 180, 270):arc(x1 - r, y0 + r, r, r, 270, 360):arc(x1 - r, y1 - r, r, r, 0, 90)
            :arc(x0 + a, y1 - a, a, a, 90, 180):nodes()
    elseif self.base == "Halo" then
        return rounded(x0, y0, x1, y1, 16)
    elseif self.base == "Facet" then   -- the right part stands a step higher
        local st = math.min(8, h * 0.22)
        local m = x0 + w * 0.36
        return poly({ x0, y0 + st }, { m, y0 + st }, { m + st, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 })
    elseif self.base == "Crest" then
        local s = math.min(12, h * 0.28)
        return poly({ x0 + s, y0 }, { x1, y0 }, { x1 - s, y1 }, { x0, y1 })
    end
    local c = math.min(12, h * 0.35)
    return poly({ x0, y0 }, { x1 - c, y0 }, { x1, y0 + c }, { x1, y1 }, { x0, y1 })
end
-- the accent mark of a plate
function Style:mark(name, x0, y0, x1, y1)
    if OWN[self.base] then return own_mark(self, name, x0, y0, x1, y1) end
    local h, w, c = y1 - y0, x1 - x0, self.accent
    if self.base == "Plume" then return stroke(name, newPath():pt(x0 + 5, y0 + math.min(8, h * 0.28)):pt(x0 + 5, y1 - math.min(8, h * 0.28)):nodes(false), c, 3, 0)
    elseif self.base == "Halo" then return stroke(name, newPath():pt(x0 + w / 2 - math.min(30, w / 5), y1 - 3):pt(x0 + w / 2 + math.min(30, w / 5), y1 - 3):nodes(false), c, 2.5, 0)
    elseif self.base == "Facet" then
        local st = math.min(8, h * 0.22)
        return stroke(name, newPath():pt(x0 + w * 0.36, y0 + st):pt(x0 + w * 0.36 + st, y0 + 1):pt(x1, y0 + 1):nodes(false), c, 2, 1)
    elseif self.base == "Crest" then
        local s = math.min(12, h * 0.28)
        return stroke(name, newPath():pt(x0 + s, y0):pt(x0, y1):nodes(false), c, 3, 1)
    end
    return flat(name, rect(x0, y0, x0 + 3, y1), c)
end
function Style:plate(name, x0, y0, x1, y1, o, marked)
    local L = { glass(self, name, self:outline(x0, y0, x1, y1), o or 0.94) }
    if y1 - y0 > 60 and x1 - x0 > 60 then L[2] = inner_line(self, name .. " Line", L[1].obj.nodes, 3) end
    if marked ~= false then L[#L + 1] = does(self:mark(name .. " Mark", x0, y0, x1, y1), "accent") end
    return L
end
-- a small box: check boxes, slots, icons
function Style:box(x0, y0, x1, y1)
    if OWN[self.base] then return own_box(self, x0, y0, x1, y1) end
    if self.base == "Plume" or self.base == "Halo" then return rounded(x0, y0, x1, y1, self.base == "Halo" and 8 or 5) end
    if self.base == "Crest" then return self:outline(x0, y0, x1, y1) end
    if self.base == "Slant" then return self:outline(x0, y0, x1, y1) end
    return rect(x0, y0, x1, y1)
end
function Style:knob(cx, cy, r)
    if OWN[self.base] then return own_knob(self, cx, cy, r) end
    if self.base == "Plume" or self.base == "Halo" then return make_shape("circle", cx - r, cy - r, cx + r, cy + r) end
    if self.base == "Crest" then return poly({ cx - r * 0.4, cy - r }, { cx + r, cy - r }, { cx + r * 0.4, cy + r }, { cx - r, cy + r }) end
    return rect(cx - r * 0.7, cy - r, cx + r * 0.7, cy + r)
end
function Style:tab(name, x0, y0, x1, y1, color, props)
    return flat(name, self:box(x0, y0, x1, y1), color or mix(self.accent, BG, 0.78), props)
end
function Style:button(name, x0, y0, x1, y1, color, caption, size, props)
    return { flat(name, self:box(x0, y0, x1, y1), color, props, lighter(color, 0.2)), label(name .. " Text", x0, y0, x1, y1, caption, size or 12, "CENTER") }
end

-- the shape of a straight bar: outline and the two ends of its Pathing line
function Style:run(x0, y0, x1, y1)
    if OWN[self.base] then return own_run(self, x0, y0, x1, y1) end
    local h, ym = y1 - y0, (y0 + y1) / 2
    if self.base == "Plume" then
        local r = math.min(h / 2, (x1 - x0) / 2)
        return newPath():pt(x0, y0):arc(x1 - r, ym, r, r, 270, 450):pt(x0, y1):nodes(), { x0, ym }, { x1, ym }
    elseif self.base == "Halo" then
        local r = math.min(h / 2, (x1 - x0) / 2)
        return newPath():arc(x1 - r, ym, r, r, 270, 450):arc(x0 + r, ym, r, r, 90, 270):nodes(), { x0, ym }, { x1, ym }
    elseif self.base == "Facet" then
        local st, w = h * 0.3, x1 - x0
        local m = x0 + w * 0.34
        return poly({ x0, y0 + st }, { m, y0 + st }, { m + st, y0 }, { x1, y0 }, { x1, y1 - st }, { m + st * 2 + h * 0.3, y1 - st }, { m + st + h * 0.3, y1 }, { x0, y1 }),
            { x0, ym + st / 2 }, { x1, ym - st / 2 }
    elseif self.base == "Crest" then
        local s = h * 0.45
        return poly({ x0 + s, y0 }, { x1, y0 }, { x1 - s, y1 }, { x0, y1 }), { x0 + s / 2, ym }, { x1 - s / 2, ym }
    end
    local c = math.min(h * 0.6, 10)
    return poly({ x0, y0 }, { x1, y0 }, { x1 - c, y1 }, { x0, y1 }), { x0, ym }, { x1 - c / 2, ym }
end
function Style:tbar(name, x0, y0, x1, y1, source, color, props)
    local n, s, e = self:run(x0, y0, x1, y1)
    return bar(name, n, s, e, source, color, nil, 0, nil, upd({ ["bar.bg"] = "1" }, props or {}))
end
