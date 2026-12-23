---------------------------------------------------------------------- particles that say what is going on
-- Healing, damage over time, resource and XP, all able to play at the same time. The shape of a particle is a
-- Support Effect of the same Component (a plus, a skull, a sparkle): change that layer and the particles follow.
local function sized(nodes, x, y, k)   -- a shape drawn in 100 x 100, put at x, y and k high
    local out = {}
    for i, n in ipairs(nodes) do
        out[i] = { n[1] }
        for j = 2, 6, 2 do out[i][j], out[i][j + 1] = x + n[j] * k / 100, y + n[j + 1] * k / 100 end
    end
    return out
end
local function plus()
    return poly({ 34, 4 }, { 66, 4 }, { 66, 34 }, { 96, 34 }, { 96, 66 }, { 66, 66 }, { 66, 96 }, { 34, 96 }, { 34, 66 }, { 4, 66 }, { 4, 34 }, { 34, 34 })
end
local function sparkle()   -- four long points, drawn in towards the middle
    local p = newPath():pt(50, 0)
    p:curve({ 53, 34 }, { 66, 47 }, { 100, 50 }):curve({ 66, 53 }, { 53, 66 }, { 50, 100 }):curve({ 47, 66 }, { 34, 53 }, { 0, 50 }):curve({ 34, 47 }, { 47, 34 }, { 50, 0 })
    return p:nodes()
end
local function skull()   -- one outline: the eyes and the nose are cut out of it by going round them the other way
    local p = newPath():pt(29, 96):pt(29, 78)
    p:curve({ 12, 76 }, { 4, 62 }, { 4, 44 }):curve({ 4, 16 }, { 24, 3 }, { 50, 3 }):curve({ 76, 3 }, { 96, 16 }, { 96, 44 }):curve({ 96, 62 }, { 88, 76 }, { 71, 78 })
    p:pts({ 71, 96 }, { 61, 96 }, { 61, 86 }, { 56, 86 }, { 56, 96 }, { 50, 96 }, { 50, 73 }, { 57, 73 }, { 50, 57 })
    p:arc(70, 47, 13, 14, 150, -210)
    p:pts({ 50, 57 })
    p:arc(30, 47, 13, 14, 30, -330)
    p:pts({ 50, 57 }, { 43, 73 }, { 50, 73 }, { 50, 96 }, { 44, 96 }, { 44, 86 }, { 39, 86 }, { 39, 96 })
    return p:nodes()
end
local PICTURE = { Plus = plus, Skull = skull, Sparkle = sparkle }

-- A Support Effect on a Component: its shape is what the particles look like.
function support(L, name)
    for _, e in ipairs(L.fx or {}) do if e.support and e.name == name then return L end end
    L.fx = copy(L.fx or {})
    L.fx[#L.fx + 1] = { name = name, support = true, props = {} }
    return L
end
-- Its dark edge keeps it apart from any bar, whatever that bar's colour is.
-- (its shape stands at the top left of its Component, wherever that is when it is written)
function support_layer(L, name)
    local x0, y0 = box_of(L.obj.nodes)
    return { obj = { closed = true, filled = true, fill = rgb("#FFFFFF"), stroke = rgb("#0A0F08"), width = name == "Sparkle" and 0.8 or 1.7, cap = 0, nodes = sized(PICTURE[name](), x0, y0, 16) } }
end
-- how wide the bar itself is across, how long it is, and whether it bends (a ring): from its area and its outline
local function across(L)
    local n, area, round_ = L.obj.nodes, 0, 0
    local pts = {}
    for i = 1, #n do
        local a, b = n[i], n[i % #n + 1]
        for s = 0, 7 do
            local t, u = s / 8, 1 - s / 8
            pts[#pts + 1] = { u * u * u * a[2] + 3 * u * u * t * a[6] + 3 * u * t * t * b[4] + t * t * t * b[2], u * u * u * a[3] + 3 * u * u * t * a[7] + 3 * u * t * t * b[5] + t * t * t * b[3] }
        end
    end
    for i, p in ipairs(pts) do
        local q = pts[i % #pts + 1]
        area, round_ = area + (p[1] * q[2] - q[1] * p[2]) / 2, round_ + math.sqrt((q[1] - p[1]) ^ 2 + (q[2] - p[2]) ^ 2)
    end
    area = math.abs(area)
    local h = round_ / 2   -- the length and the width together
    local w = (h - math.sqrt(math.max(0, h * h - 4 * area))) / 2
    local x0, y0, x1, y1 = box_of(n)
    return w, h - w, area < 0.55 * (x1 - x0) * (y1 - y0)
end
local function emit_on(L, name, picture, when, o)
    support(L, picture)
    local _, _, bent = across(L)
    fx(L, name, "particles", upd(upd({ ["effect.clip"] = "1", ["effect.on"] = bent and "both" or "bar", ["fx.area"] = "shape", ["fx.graphic"] = "@" .. picture, ["fx.graphictint"] = "tint",
        ["fx.gravity"] = "0", ["fx.drag"] = "0", ["fx.spread"] = "30", ["fx.turnspeed"] = "0", ["fx.tilt"] = "0", ["fx.fadein"] = "25", ["fx.fadeout"] = "45", ["fx.vary"] = "55" }, when), o))
end
local function rule(trigger) return { ["anim.trigger"] = "logic", ["anim.logic"] = "if~this~" .. trigger .. "~~loop~1000~combat" } end
local function during(event) return { ["anim.trigger"] = "during", ["anim.event"] = event } end
local function n1(v) return num(math.floor(v * 10 + 0.5) / 10) end
local function per(long, each) return n1(math.max(1.5, long / 100 * each)) end   -- a rate for so many on every 100 px

DOTS = { { "Disease", "dotdisease", "#FFC24A", "#F09A1E" }, { "Bane and Curse", "dotcurse", "#D38BFF", "#B04CFF" }, { "Poison", "dotpoison", "#B4FF3C", "#7DFF1A" },
    { "Bleed", "dotbleed", "#E0203A", "#B00A22" }, { "Spell", "dotspell", "#9BF6FF", "#4FD8F0" }, { "Undispellable", "dotother", "#FF5A3C", "#FF3030" } }

-- A health bar: plus signs while healing works over time or is on its way (they turn into red crosses when that
-- heal is interrupted), skulls in the colour of every damage over time. Only health bars have these.
function health_particles(L)
    local w, long = across(L)
    local k = math.max(7, math.min(w, 26))
    -- (the skulls first: what heals lies on top of them)
    for i, d in ipairs(DOTS) do
        emit_on(L, d[1], "Skull", rule(d[2]), { ["fx.rate"] = per(long, 1.2), ["fx.life"] = "1.9", ["fx.velocity"] = n1(k * 0.2), ["fx.spread"] = "360", ["fx.size0"] = n1(k * 0.62), ["fx.size1"] = n1(k * 0.76),
            ["fx.fadein"] = "12", ["fx.fadeout"] = "25", ["fx.vary"] = "22", ["fx.tilt"] = "34", ["effect.color"] = d[3], ["fx.colorb"] = d[4], ["fx.halo"] = "0", ["fx.blend"] = "opaque", ["fx.seed"] = tostring(20 + i * 7) })
    end
    emit_on(L, "Healing over time", "Plus", rule("hot"), { ["fx.rate"] = per(long, 4), ["fx.life"] = "1.6", ["fx.velocity"] = n1(k * 0.6), ["fx.size0"] = n1(k * 0.8), ["fx.size1"] = n1(k * 0.55),
        ["effect.color"] = "#FFFF6A", ["fx.colorb"] = "#D2FF2A", ["fx.halo"] = "0", ["fx.vary"] = "40", ["fx.fadeout"] = "30", ["fx.blend"] = "opaque", ["fx.seed"] = "11" })
    emit_on(L, "Incoming heal", "Plus", rule("healing"), { ["fx.rate"] = per(long, 3.4), ["fx.life"] = "1", ["fx.velocity"] = n1(k * 0.9), ["fx.size0"] = n1(k * 0.5), ["fx.size1"] = n1(k * 0.85),
        ["effect.color"] = "#FFFFFF", ["fx.colorb"] = "#D2FFC2", ["fx.halo"] = "0", ["fx.vary"] = "35", ["fx.fadeout"] = "30", ["fx.blend"] = "opaque", ["fx.seed"] = "12" })
    emit_on(L, "Heal interrupted", "Plus", rule("healbroken"), { ["fx.rate"] = per(long, 9), ["fx.life"] = "0.9", ["fx.velocity"] = "0", ["fx.size0"] = n1(k * 0.8), ["fx.size1"] = n1(k * 0.8),
        ["effect.color"] = "#FF8A5A", ["fx.colorb"] = "#FF1E1E", ["fx.turnspeed"] = "100", ["fx.fadein"] = "5", ["fx.halo"] = "0", ["fx.vary"] = "35", ["fx.fadeout"] = "40", ["fx.blend"] = "opaque", ["fx.seed"] = "13" })
end
-- A resource bar: sparkles that run with it while it fills (a drink, a potion, Innervate, energy coming back). An XP bar does the same for the second of a gain.
function gain_particles(L, event, light, deep)
    local w, long = across(L)
    local k = math.max(6, math.min(w, 24))
    local each = event == "xpgain" and 14 or 17
    emit_on(L, event == "xpgain" and "XP gained" or "Resource gained", "Sparkle", during(event), { ["fx.rate"] = per(long, each), ["fx.life"] = "0.9", ["fx.velocity"] = n1(k * 2.4), ["fx.dir"] = "90", ["fx.spread"] = "24",
        ["fx.size0"] = n1(k * 1.45), ["fx.size1"] = n1(k * 0.8), ["fx.vary"] = "60", ["fx.twinkle"] = "25", ["fx.halo"] = "40", ["fx.tilt"] = "20", ["effect.color"] = light, ["fx.colorb"] = deep, ["fx.blend"] = "opaque", ["fx.seed"] = "31" })
end
