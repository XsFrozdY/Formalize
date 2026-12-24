-- one ring that starts at angle a0, goes round to the top and runs out to the right as a straight bar between y0 and y1
function orbit_run(cx, cy, ri, ro, a0, xe, y0, y1)
    local rm, hw, lane = (ri + ro) / 2, (ro - ri) / 2, (y1 - y0) / 2
    local ym, xb = (y0 + y1) / 2, cx + ro * 0.95
    local h = (xb - cx) * 0.5
    local p = newPath():arc(cx, cy, ro, ro, a0, 270):curve({ cx + h, cy - ro }, { xb - h, y0 }, { xb, y0 })
    p:arc(xe - lane, ym, lane, lane, 270, 450):pt(xb, y1):curve({ xb - h, y1 }, { cx + h, cy - ri }, { cx, cy - ri }):arc(cx, cy, ri, ri, 270, a0)
    local c = arc_point(cx, cy, rm, a0)
    p:arc(c[1], c[2], hw, hw, a0 + 180, a0 + 360)
    local line = { arc_point(cx, cy, rm, a0 - deg(hw / rm)) }
    for a = a0, 269, 8 do line[#line + 1] = arc_point(cx, cy, rm, a) end
    for i = 0, 10 do
        local t, u = i / 10, 1 - i / 10
        line[#line + 1] = { u ^ 3 * cx + 3 * u * u * t * (cx + h) + 3 * u * t * t * (xb - h) + t ^ 3 * xb,
            (u ^ 3 + 3 * u * u * t) * (cy - rm) + (3 * u * t * t + t ^ 3) * ym }
    end
    line[#line + 1] = { xe, ym }
    return p:nodes(), line
end
