---------------------------------------------------------------------- Crescent: bars that curve round the character
-- The player and the pet stand to the left of the character, the target, its target and the focus to the right
-- (the same drawing, mirrored). Every bar fills from the bottom to the top. Groups keep their frames, with bars
-- that bow upwards.

-- bars side by side on circles round one point, `h` high between their ends; the first is the nearest to the character
local function curve(L, S, unit, x1, y0, h, half, widths, gap)
    local n0 = #L + 1
    local sum = 0
    for _, w in ipairs(widths) do sum = sum + w[2] + gap end
    local R = h / 2 / math.sin(rad(half))          -- the radius of the outermost edge
    local cx, cy = x1 + (R - sum) * math.cos(rad(half)), y0 + h / 2
    local r = R - sum + gap
    -- one plate behind them all
    local n = arc_band(cx, cy, r - 4, R + 4, 180 - half - deg(h / 22 / R), 180 + half + deg(h / 22 / R))
    L[n0] = glass(S, "Crescent Plate", n, 0.82)
    if h > 200 then fx(L[n0], "Shadow", "shadow", { ["effect.color"] = "#000000", ["fx.opacity"] = "60", ["fx.size"] = "8", ["fx.distance"] = "0" }) end
    for _, w in ipairs(widths) do
        local nodes, s, e = arc_band(cx, cy, r, r + w[2], 180 - half, 180 + half, "round", "round")
        local q = ubar(w[1], unit, nodes, s, e)
        q.upright = true
        L[#L + 1] = q
        r = r + w[2] + gap
    end
    return cx - R   -- how far to the left it bows
end

-- the player's or the target's: 190 x 358
function crescent(S, unit, o)
    local W, L = 190, {}
    local y = header(L, unit, straight, 2, W - 2, 0, o)
    local bars = { { "health", 21 }, { "power", 11 }, { "cast", 7 } }
    if o.xp then bars[4] = { "xp", 6 } end
    local left = curve(L, S, unit, W - 10, y + 16, 290, 33, bars, 4)
    -- the numbers stand in the bow's back, right against it
    local m, x = y + 16 + 145, left - 9
    L[#L + 1] = label("Health Percent", 0, m - 44, x, m - 20, tok(unit, "health.percent"), 20, "RIGHT", HEALTH)
    L[#L + 1] = label("Health Text", 0, m - 20, x, m - 5, (health_texts(unit)), 11, "RIGHT")
    L[#L + 1] = label("Resource Percent", 0, m + 1, x, m + 17, tok(unit, "power.percent"), 13, "RIGHT", MANA)
    L[#L + 1] = label("Resource Text", 0, m + 17, x, m + 31, (power_texts(unit)), 10, "RIGHT")
    if o.xp then
        L[#L + 1] = label("XP Percent", 0, m + 35, x, m + 49, tok("player", "xp.percent"), 10, "RIGHT", XP)
        -- (one under the other: there is no room beside the bow for all of it in one line)
        L[#L + 1] = label("XP Text", 0, m + 49, x, m + 62, tok("player", "xp"), 9, "RIGHT")
        L[#L + 1] = label("XP Turn-in Text", 0, m + 62, x, m + 75, tok("player", "xp.turnin"), 9, "RIGHT")
        L[#L + 1] = label("XP Rested Text", 0, m + 75, x, m + 88, tok("player", "xp.rested"), 9, "RIGHT")
    end
    local b = y + 16 + 290 + 18
    L[#L + 1] = spell_icon(W - 126, b, 16, unit)
    L[#L + 1] = label("Cast Name Text", W - 106, b, W - 34, b + 16, tok(unit, "cast"), 11, "LEFT", CAST)
    L[#L + 1] = label("Cast Time Text", W - 34, b, W - 2, b + 16, tok(unit, "cast.time"), 11, "RIGHT", CAST)
    if unit == "target" then buff_strip(L, W - 155, b + 20, W - 2, 19) end
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", left + 14, y + 26, 9, unit) end
    L = finish(S, L, unit, o)
    return o.flip and mirrored(L, W / 2) or L
end
-- the pet's, the target's target's and the focus': 92 x 150
function small_crescent(S, unit, o)
    local W, L = 92, {}
    L[1] = label("Name Text", 0, 0, W - 18, 14, tok(unit, "name"), 11, "LEFT")
    L[2] = label("Level Text", W - 18, 0, W, 14, tok(unit, "level"), 10, "RIGHT", LEVEL)
    local left = curve(L, S, unit, W - 6, 24, 112, 33, { { "health", 11 }, { "power", 6 }, { "cast", 4 } }, 3)
    L[#L + 1] = label("Health Percent", 0, 66, left - 7, 81, tok(unit, "health.percent"), 11, "RIGHT", HEALTH)
    L[#L + 1] = label("Resource Percent", 0, 81, left - 7, 94, tok(unit, "power.percent"), 10, "RIGHT", MANA)
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", left + 5, 32, 6, unit) end
    o.small = true
    L = finish(S, L, unit, o)
    return o.flip and mirrored(L, W / 2) or L
end

-- a bar that bows upwards in the box x0, y0, x1: t thick, its ends s lower than its middle, d further in than the first
local function bow(x0, y0, x1, t, s, d)
    d = d or 0
    local l = x1 - x0
    local R = (l * l / 4 + s * s) / (2 * s)
    local half = deg(math.asin((l / 2 - t / 2) / R))
    return arc_band((x0 + x1) / 2, y0 + R, R - d - t, R - d, 270 - half, 270 + half, "round", "round")
end
-- a group's member, a boss or an opponent
function FRAME.Crescent(S, unit, W, H, o)
    local s = H - 8
    local L = { flat("Backdrop", S:outline(0, 0, W, H), BG, nil, EDGE, 0.96) }
    local n, kind = S:face(4, 4, s)
    L[2] = pic(n, unit, kind)
    local x0, x1 = s + 10, W - 7
    L[#L + 1] = label("Name Text", x0, 2, x1 - 20, 16, tok(unit, "name"), 11, "LEFT")
    L[#L + 1] = label("Level Text", x1 - 20, 2, x1, 16, tok(unit, "level"), 10, "RIGHT", LEVEL)
    local a, b
    n, a, b = bow(x0, 18, x1 - 33, 11, 6)
    L[#L + 1] = ubar("health", unit, n, a, b)
    n, a, b = bow(x0, 18, x1 - 33, 4, 6, 13)
    L[#L + 1] = ubar("power", unit, n, a, b)
    L[#L + 1] = label("Health Percent", x1 - 31, 18, x1, 32, tok(unit, "health.percent"), 10, "RIGHT")
    if o.elite then L[#L + 1] = rank_icon("Elite Icon", 9, 9, 7, unit) end
    return L
end
function crescent_raid(S, unit)
    local W, H = 84, 36
    local n, a, b = bow(5, 18, W - 32, 8, 4)
    local m, c, d = bow(5, 18, W - 32, 3, 4, 9.5)
    return { flat("Backdrop", S:outline(0, 0, W, H), BG, nil, EDGE, 0.95), ubar("health", unit, n, a, b), ubar("power", unit, m, c, d),
        label("Name Text", 7, 2, W - 7, 15, tok(unit, "name"), 9, "LEFT"), label("Health Percent", W - 31, 17, W - 5, 30, tok(unit, "health.percent"), 9, "RIGHT") }
end
