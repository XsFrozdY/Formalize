---------------------------------------------------------------------- what the frames share
LEVELW = 30
function straight(b) return b end
-- name, PvP and rested icons, level; guild and place (or class) under them. x(base, y) follows a slant.
function header(L, unit, x, b0, b1, y, o, big)
    local s1, s2 = big or 13, 10
    local xa, xb = x(b0, y), x(b1, y + s1 + 3)
    local icons = unit == "player" and 36 or 19
    L[#L + 1] = label("Name Text", xa, y, xb - LEVELW - icons, y + s1 + 3, tok(unit, "name"), s1, "LEFT")
    L[#L + 1] = pvp_icon(xb - LEVELW - icons + 1, y, 16, unit)
    if unit == "player" then L[#L + 1] = rested_icon(xb - LEVELW - 17, y, 16) end
    L[#L + 1] = label("Level Text", xb - LEVELW, y, xb, y + s1 + 3, tok(unit, "level"), s1, "RIGHT", LEVEL)
    local y2 = y + s1 + 3
    local xm = (x(b0, y2) + x(b1, y2 + 13)) / 2
    L[#L + 1] = does(label("Guild Text", x(b0, y2), y2, xm, y2 + 13, tok(unit, "guild"), s2, "LEFT", SUB), "details")
    L[#L + 1] = does(label(unit == "player" and "Place Text" or "Class Text", xm, y2, x(b1, y2 + 13), y2 + 13, unit == "player" and "{map.zone}" or tok(unit, "class"), s2, "RIGHT", SUB), "details")
    return y2 + 15
end
PCT = { health = { "Health Percent", "health.percent" }, power = { "Resource Percent", "power.percent" }, xp = { "XP Percent", "xp.percent" }, cast = { "Cast Time Text", "cast.time" } }
function bar_text(what, unit)
    if what == "health" then return "Health Text", (health_texts(unit)) elseif what == "power" then return "Resource Text", (power_texts(unit)) end
    if what == "xp" then return "XP Text", "{uf.player.xp} {uf.player.xp.rested}" end
    return "Cast Name Text", tok(unit, "cast")
end
function bar_list() return { "health", "power", "cast" } end
-- the player's experience: a slim plate of its own under the frame
function xp_strip(S, L, x0, y0, x1, y1)
    if S.base ~= "Thin" then L[#L + 1] = glass(S, "XP Plate", S:box(x0, y0, x1, y1), 0.95) end
    local n, a, e = S:run(x0 + 7, y0 + 3, x1 - 46, y1 - 3)
    if S.base == "Thin" then n, a, e = rect(x0 + 6, y1 - 4, x1 - 6, y1 - 1), { x0 + 6, y1 - 2.5 }, { x1 - 6, y1 - 2.5 } end
    L[#L + 1] = ubar("xp", "player", n, a, e)
    local ty1 = S.base == "Thin" and y1 - 4 or y1
    L[#L + 1] = label("XP Text", x0 + 12, y0, x1 - 50, ty1, "{uf.player.xp} {uf.player.xp.rested}", 9, S.base == "Thin" and "LEFT" or "CENTER")
    L[#L + 1] = label("XP Percent", x1 - 45, y0, x1 - 7, ty1, tok("player", "xp.percent"), 9, "RIGHT", XP)
end
-- bars under each other, the numbers in them, the percentage at their end, the spell's icon before the cast bar.
-- make(y0, y1) -> x0, x1 of the lane; draw(x0, y0, x1, y1) -> nodes, start, end
function lanes(L, S, unit, o, top, bottom, size, make, draw, pw)
    local list, weight, gap, total = bar_list(o), { health = 1.75, power = 1, xp = 0.8, cast = 1 }, 3, 0
    pw = pw or 38
    for _, w in ipairs(list) do total = total + weight[w] end
    local u, y = (bottom - top - gap * (#list - 1)) / total, top
    for _, what in ipairs(list) do
        local y1 = y + u * weight[what]
        local xa, xb = make(y, y1)
        if what == "cast" then
            local s = y1 - y
            L[#L + 1] = spell_icon(xa + 1, y, s, unit)
            xa = xa + s + 4
        end
        local n, a, e = draw(xa, y, xb - pw, y1)
        L[#L + 1] = ubar(what, unit, n, a, e)
        local nm, v = bar_text(what, unit)
        local fs = math.max(9, math.min(size + (what == "health" and 2 or -1), y1 - y - 2))
        L[#L + 1] = label(nm, xa + 10, y, xb - pw - 10, y1, v, fs, "CENTER")
        L[#L + 1] = label(PCT[what][1], xb - pw + 3, y, xb, y1, tok(unit, PCT[what][2]), math.max(9, size - 1), "RIGHT", BARS[what][3]())
        y = y1 + gap
    end
end
