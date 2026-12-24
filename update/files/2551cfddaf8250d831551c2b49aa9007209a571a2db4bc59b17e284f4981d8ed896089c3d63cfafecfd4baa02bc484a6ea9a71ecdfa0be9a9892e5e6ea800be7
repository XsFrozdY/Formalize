---------------------------------------------------------------------- shapes
-- short names -> the Designer's shape kinds (Doc/ShapeGen.cpp)
KIND = { rect = "rectangle", ["circlesquare.dr"] = "cs.dr", ["circlesquare.dl"] = "cs.dl", ["circlesquare.ur"] = "cs.ur",
    ["circlesquare.ul"] = "cs.ul" }
function fkind(kind) return KIND[kind] or kind end

-- nodes: { type, x, y, inx, iny, outx, outy } with absolute handle positions
function make_shape(kind, l, t, r, b, points, inner, radius, more)
    local P = { points = points or 5, inner = inner or 0.5, radius = radius or 8 }
    for k, v in pairs(more or {}) do P[k] = v end
    local pts = host_make_shape(fkind(kind), l, t, r, b, P)
    local out = {}
    for i, q in ipairs(pts) do
        local typ = q[7]
        if typ == 1 then typ = EXCL end   -- (the Designer's "smooth")
        out[i] = { typ, q[1], q[2], q[1] + q[3], q[2] + q[4], q[1] + q[5], q[2] + q[6] }
    end
    return out
end

Path = {}
Path.__index = Path
function newPath() return setmetatable({ n = {} }, Path) end
function Path:_add(x, y, i, o)
    local last = self.n[#self.n]
    if last and abs(last.x - x) < 1e-6 and abs(last.y - y) < 1e-6 then
        if i then last.i = i end
        if o then last.o = o end
        return self
    end
    self.n[#self.n + 1] = { x = x, y = y, i = i, o = o }
    return self
end
function Path:pt(x, y) return self:_add(x, y) end
function Path:pts(...)
    for _, p in ipairs({ ... }) do self:_add(p[1], p[2]) end
    return self
end
function Path:curve(c1, c2, p)
    self.n[#self.n].o = c1
    return self:_add(p[1], p[2], c2)
end
-- an arc of the ellipse (cx, cy, rx, ry) from a0 to a1 in degrees (0 = right, 90 = down)
function Path:arc(cx, cy, rx, ry, a0, a1)
    local n = math.max(1, math.ceil(abs(a1 - a0) / 90.0 - 1e-9))
    local step = (a1 - a0) / n
    local k = 4.0 / 3.0 * tan(rad(step) / 4)
    for j = 0, n - 1 do
        local t0, t1 = rad(a0 + j * step), rad(a0 + (j + 1) * step)
        local p0 = { cx + rx * cos(t0), cy + ry * sin(t0) }
        local p1 = { cx + rx * cos(t1), cy + ry * sin(t1) }
        local d0 = { -rx * sin(t0), ry * cos(t0) }
        local d1 = { -rx * sin(t1), ry * cos(t1) }
        self:_add(p0[1], p0[2])
        self.n[#self.n].o = { p0[1] + k * d0[1], p0[2] + k * d0[2] }
        self:_add(p1[1], p1[2], { p1[1] - k * d1[1], p1[2] - k * d1[2] })
    end
    return self
end
function Path:nodes(closed)
    if closed == nil then closed = true end
    local n = {}
    for i, d in ipairs(self.n) do n[i] = { x = d.x, y = d.y, i = d.i, o = d.o } end
    if closed and #n > 1 and abs(n[1].x - n[#n].x) < 1e-6 and abs(n[1].y - n[#n].y) < 1e-6 then
        if n[#n].i then n[1].i = n[#n].i end
        n[#n] = nil
    end
    local out = {}
    for _, d in ipairs(n) do
        local x, y, i, o = d.x, d.y, d.i, d.o
        local typ
        if i and o then
            local ax, ay, bx, by = x - i[1], y - i[2], o[1] - x, o[2] - y
            local la, lb = hypot(ax, ay), hypot(bx, by)
            local smooth = la > 1e-9 and lb > 1e-9 and abs(ax * by - ay * bx) / (la * lb) < 1e-3 and ax * bx + ay * by > 0
            typ = smooth and EXCL or NONEXCL
        elseif i then typ = PREV
        elseif o then typ = NEXT
        else typ = STRAIGHT end
        i = i or { x, y }
        o = o or { x, y }
        out[#out + 1] = { typ, x, y, i[1], i[2], o[1], o[2] }
    end
    return out
end

function poly(...) return newPath():pts(...):nodes() end
function rect(x0, y0, x1, y1) return poly({ x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 }) end
function arc_point(cx, cy, r, a) return { cx + r * cos(rad(a)), cy + r * sin(rad(a)) } end

-- A bent bar: the ring between r_in and r_out from a0 to a1. Caps: flat, point, round.
-- Returns nodes, start, end (for the Pathing line).
function arc_band(cx, cy, r_in, r_out, a0, a1, cap0, cap1, tip)
    cap0, cap1 = cap0 or "flat", cap1 or "flat"
    local rm, hw = (r_in + r_out) / 2, (r_out - r_in) / 2
    tip = tip or hw * 1.6
    local p = newPath():arc(cx, cy, r_out, r_out, a0, a1)
    local sgn = a1 > a0 and 1 or -1
    local function cap(a, kind, outward)
        if kind == "point" then
            local q = arc_point(cx, cy, rm, a + sgn * outward * deg(tip / rm))
            p:pt(q[1], q[2])
        elseif kind == "round" then
            local c = arc_point(cx, cy, rm, a)
            local s0 = outward > 0 and a or a + 180
            p:arc(c[1], c[2], hw, hw, s0, s0 + 180 * sgn)
        end
    end
    cap(a1, cap1, 1)
    p:arc(cx, cy, r_in, r_in, a1, a0)
    cap(a0, cap0, -1)
    local nodes = p:nodes()
    local function endpoint(a, kind, outward)
        if kind == "point" then return arc_point(cx, cy, rm, a + sgn * outward * deg(tip / rm)) end
        if kind == "round" then return arc_point(cx, cy, rm, a + sgn * outward * deg(hw / rm)) end
        return arc_point(cx, cy, rm, a)
    end
    return nodes, endpoint(a0, cap0, -1), endpoint(a1, cap1, 1)
end
