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
    if what == "xp" then return "XP Text", "{uf.player.xp} {uf.player.xp.turnin} {uf.player.xp.rested}" end
    return "Cast Name Text", tok(unit, "cast")
end
function bar_list() return { "health", "power", "cast" } end
-- the player's experience: a slim plate of its own under the frame
function xp_strip(S, L, x0, y0, x1, y1)
    if S.base ~= "Thin" then L[#L + 1] = glass(S, "XP Plate", S:box(x0, y0, x1, y1), 0.95) end
    -- the bar across the whole plate, its numbers and percentage under it
    local n, a, e = S:run(x0 + 8, y0 + 3, x1 - 8, y0 + 12)
    if S.base == "Thin" then n, a, e = rect(x0 + 6, y0 + 4, x1 - 6, y0 + 11), { x0 + 6, y0 + 7.5 }, { x1 - 6, y0 + 7.5 } end
    L[#L + 1] = ubar("xp", "player", n, a, e)
    local t0, t1 = y0 + 13, y1 - 1
    L[#L + 1] = label("XP Text", x0 + 12, t0, x1 - 50, t1, "{uf.player.xp} {uf.player.xp.turnin} {uf.player.xp.rested}", 9, S.base == "Thin" and "LEFT" or "CENTER")
    L[#L + 1] = label("XP Percent", x1 - 45, t0, x1 - 13, t1, tok("player", "xp.percent"), 9, "RIGHT", XP)
end
-- the target's buffs, where the player has the experience: icons in a row, those you cast ringed in the accent
-- (Auras.lua). No plate: it is only as long as there are buffs.
function buff_strip(L, x0, y0, x1, size)
    local n = floor((x1 - x0 + 3) / (size + 3))
    L[#L + 1] = aura_icons("Target Buffs", x0, y0, n, size)[1]
end
-- bars under each other, what they say in a column beside them (never on them), the spell's icon before the cast bar.
-- make(y0, y1) -> x0, x1 of the lane; draw(x0, y0, x1, y1) -> nodes, start, end
function lanes(L, S, unit, o, top, bottom, size, make, draw, pw)
    local list, weight, gap, total = bar_list(o), { health = 1.75, power = 1, xp = 0.8, cast = 1 }, 3, 0
    local cols = { health = pw or 80, power = pw or 80, cast = pw or 112 }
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
        local pw = cols[what]
        local n, a, e = draw(xa, y, xb - pw, y1)
        L[#L + 1] = ubar(what, unit, n, a, e)
        local nm, v = bar_text(what, unit)
        local t0, t1 = xb - pw + 4, xb
        if what == "health" and y1 - y >= 20 then   -- the percentage over the numbers
            local ym = y + (y1 - y) * 0.52
            L[#L + 1] = label(PCT[what][1], t0, y - 1, t1, ym, tok(unit, PCT[what][2]), size, "RIGHT", BARS[what][5]())
            L[#L + 1] = label(nm, t0, ym, t1, y1 + 1, v, size - 2, "RIGHT")
        else
            local pct = what == "cast" and 24 or 27
            L[#L + 1] = label(nm, t0, y, t1 - pct, y1, v, 9, what == "cast" and "LEFT" or "RIGHT")
            L[#L + 1] = label(PCT[what][1], t1 - pct, y, t1, y1, tok(unit, PCT[what][2]), 9, "RIGHT", BARS[what][5]())
        end
        y = y1 + gap
    end
end
