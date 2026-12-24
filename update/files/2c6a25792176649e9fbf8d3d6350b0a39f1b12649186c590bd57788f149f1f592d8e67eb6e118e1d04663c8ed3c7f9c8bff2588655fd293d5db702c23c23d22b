function meter(S, x0, y0, x1, y1, rows)
    local L = S:plate("Backdrop", x0, y0, x1, y1, 0.88)
    L[#L + 1] = label("Title Text", x0 + 14, y0 + 9, x1 - 90, y0 + 27, "{meter.title}", 12, "LEFT")
    L[#L + 1] = label("My DPS Text", x1 - 90, y0 + 9, x1 - 16, y0 + 27, "{meter.dps}", 11, "RIGHT", S.accent)
    local my0, my1 = y0 + 31, y1 - 14
    L[#L + 1] = shape("Meter", rect(x0 + 14, my0, x1 - 10, my1), WELL, WELL, 0, VISUAL, { role = "meter", ["meter.mode"] = "damage", ["meter.rows"] = tostring(rows) }, see(WELL, 0.35))
    local rh = (my1 - my0) / rows
    L[#L + 1] = S:tbar("Meter Row Bar", x0 + 16 + (x1 - x0) * 0.42, my0 + 1, x1 - 62, my0 + rh - 1, "meter.row", mix(S.accent, BG, 0.3))
    return L
end
