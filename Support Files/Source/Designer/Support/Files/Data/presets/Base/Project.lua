---------------------------------------------------------------------- writing a Formalize project
-- the exporter's keys -> the Designer's (Export\Layout\FromDocument.cpp maps them back)
KEY = { ["bar.absorb"] = "bar.shield", ["quest.bars"] = "quests.bars", ["actionbar.bar"] = "ab.bar", ["actionbar.buttons"] = "ab.buttons", ["actionbar.rows"] = "ab.rows",
    ["aura.count"] = "auras.count", ["aura.style"] = "auras.look", ["aura.filter"] = "auras.filter", code = "custom.code",
    ["button.action"] = "button.does", ["portrait.unit"] = "unit", ["elite.unit"] = "unit", ["casticon.unit"] = "unit" }
VALUE = { ["aura.filter"] = { HELPFUL = "buffs", HARMFUL = "debuffs" }, ["button.action"] = { settings = "formalize" } }
function fprops(P)
    local out = {}
    for k, v in pairs(P) do
        local fk = KEY[k] or k
        local fv = (VALUE[k] and VALUE[k][v]) or v
        if k == "bar.preview" then fv = num(tonumber(v) * 100) end
        if k == "shape.kind" then fv = fkind(v) end
        -- controls (Settings Window): what a control binds to is the Setting, the List or, for a tab, page
        -- or scroll area, the Page name; control.page (the page it sits on) is "Shown on page"
        if k == "control.bind" then
            local kind = P["control.kind"]
            fk = kind == "list" and "control.list" or (kind == "tab" or kind == "page" or kind == "scroll") and "control.page" or "control.setting"
        end
        if k == "control.page" then fk = "control.shownon" end
        if k == "control.options" then fk, fv = "control.choices", (v:gsub("|", ",")) end
        if fv ~= nil then out[fk] = fv end
    end
    if P["control.kind"] and not P.role then out.role = "control" end
    return out
end

function jstr(s)
    s = tostring(s):gsub('[%c"\\]', function(c)
        if c == '"' then return '\\"' elseif c == "\\" then return "\\\\" elseif c == "\n" then return "\\n"
        elseif c == "\r" then return "\\r" elseif c == "\t" then return "\\t" end
        return ("\\u%04x"):format(c:byte())
    end)
    return '"' .. s .. '"'
end
function jprops(P)
    local keys = {}
    for k in pairs(P) do keys[#keys + 1] = k end
    table.sort(keys)
    local out = {}
    for _, k in ipairs(keys) do out[#out + 1] = jstr(k) .. ":" .. jstr(P[k]) end
    return "{" .. table.concat(out, ",") .. "}"
end
function jxy(x, y) return "[" .. num(x) .. "," .. num(y) .. "]" end
CAPS = { [0] = "rounded", [1] = "flat", [2] = "squared", [3] = "pointed" }
function jshape(L)
    local o = L.obj
    local pts = {}
    for i, n in ipairs(o.nodes) do
        local s = '{"p":' .. jxy(n[2], n[3])
        local ix, iy, ox, oy = n[4] - n[2], n[5] - n[3], n[6] - n[2], n[7] - n[3]
        if abs(ix) > 1e-9 or abs(iy) > 1e-9 then s = s .. ',"in":' .. jxy(ix, iy) end
        if abs(ox) > 1e-9 or abs(oy) > 1e-9 then s = s .. ',"out":' .. jxy(ox, oy) end
        local typ = n[1] == PREV and 2 or n[1] == NEXT and 2 or n[1]
        if typ ~= 0 then s = s .. ',"type":' .. typ end
        pts[i] = s .. "}"
    end
    local text = o.text
    local s = '{"closed":' .. tostring(o.closed) .. ',"fillOn":' .. tostring(o.filled and not text) .. ',"fill":' .. jstr(hexc(o.fill))
        .. ',"strokeOn":' .. tostring(o.width > 0 and not text) .. ',"stroke":' .. jstr(hexc(o.stroke)) .. ',"strokeWidth":' .. num(o.width)
        .. ',"cap":' .. jstr(CAPS[o.cap] or "rounded") .. ',"points":[' .. table.concat(pts, ",") .. "]"
    if o.grad then
        local g = o.grad
        local bx0, by0, bx1, by1 = math.huge, math.huge, -math.huge, -math.huge
        for _, n in ipairs(o.nodes) do bx0 = math.min(bx0, n[2]); bx1 = math.max(bx1, n[2]); by0 = math.min(by0, n[3]); by1 = math.max(by1, n[3]) end
        local plain = true   -- one colour and one opacity: the ends don't matter
        for _, q in ipairs(g[4]) do plain = plain and hexc(q[2]) == hexc(g[4][1][2]) and q[3] == g[4][1][3] end
        local function part_of(p)
            local x, y = (p[1] - bx0) / math.max(0.01, bx1 - bx0), (p[2] - by0) / math.max(0.01, by1 - by0)
            return { math.max(-4, math.min(5, x)), math.max(-4, math.min(5, y)) }
        end
        g = plain and { g[1], { 0, 0 }, { 0, 1 }, g[4] } or { g[1], part_of(g[2]), part_of(g[3]), g[4] }
        local st = {}
        for i, q in ipairs(g[4]) do
            st[i] = '{"offset":' .. num(q[1]) .. ',"color":' .. jstr(hexc(q[2])) .. ',"opacity":' .. num(q[3]) .. "}"
        end
        s = s .. ',"gradient":{"type":' .. jstr(g[1] == 2 and "radial" or "linear") .. ',"from":' .. jxy(g[2][1], g[2][2])
            .. ',"to":' .. jxy(g[3][1], g[3][2]) .. ',"stops":[' .. table.concat(st, ",") .. "]}"
    end
    if L.kind == ACTION then
        assert(L.line and #L.line >= 2, L.name .. ": a bar without a Pathing line")
        local a, b = L.line[1], L.line[#L.line]
        s = s .. ',"barEnds":[' .. num(a[1]) .. "," .. num(a[2]) .. "," .. num(b[1]) .. "," .. num(b[2]) .. "]"
        if #L.line > 2 then
            local ln = {}
            for i, p in ipairs(L.line) do ln[i] = jxy(p[1], p[2]) end
            s = s .. ',"barLine":[' .. table.concat(ln, ",") .. "]"
        end
    end
    return s .. "}"
end

ids = 0
function id(prefix) ids = ids + 1; return ("%s%06d"):format(prefix, ids) end
-- a Component's Effects: { name, props }
function jfx(L)
    if not L.fx then return "" end
    local out, made = {}, {}
    for i, e in ipairs(L.fx) do
        local own = id("Fx")
        if e.support then made["@" .. e.name] = own end   -- (its particles name it: fx.graphic = "@Skull")
        local props = e.props
        if made[props["fx.graphic"]] then props = upd(copy(props), { ["fx.graphic"] = made[props["fx.graphic"]] }) end
        out[i] = '{"id":' .. jstr(own) .. ',"level":"effect"' .. (e.support and ',"kind":"support"' or "") .. ',"name":' .. jstr(e.name) .. ',"props":' .. jprops(props)
            .. (e.support and ',"shape":' .. jshape(support_layer(L, e.name)) or "") .. '}'
    end
    return ',"children":[' .. table.concat(out, ",") .. "]"
end
function jcomp(L)
    return '{"id":' .. jstr(id("Cp")) .. ',"level":"component","kind":' .. jstr(L.kind) .. ',"name":' .. jstr(L.name)
        .. ',"props":' .. jprops(fprops(L.props)) .. ',"shape":' .. jshape(L) .. jfx(L) .. "}"
end
function jcomps(layers)
    local out = {}
    for i, L in ipairs(layers) do out[i] = jcomp(L) end
    return table.concat(out, ",")
end
function jnode(level, prefix, name, ftype, props, stack, children)
    return '{"id":' .. jstr(id(prefix)) .. ',"level":' .. jstr(level) .. ',"name":' .. jstr(name) .. ',"frameType":' .. jstr(ftype)
        .. ',"props":' .. jprops(props) .. (stack and (',"stack":' .. stack) or "") .. ',"children":[' .. children .. "]}"
end
HEAD = '{"format":"Formalize Project File","version":1,"screen":{"res":1080,"aspect":"16:9","width":1920,"height":1080},"tree":['

-- Window types: the entry is a Window (its type, size and stack level) holding one Widget with the parts.
WINDOW_TYPES = { ["Settings Window"] = true, ["Bag Window"] = true, ["Custom Window"] = true }
for _, s in ipairs(WINDOW_SKINS) do WINDOW_TYPES[s[1]] = true end

-- The Element presets move (checklist 1.13 "All presets rebuilt with animations"): what each part does follows from
-- what it shows. Everything here but the sweeps is played by the game itself, so it costs next to nothing.
-- (The complete UIs have their own animations, and only in their Animated version.)
local WHOM = { player = "player", target = "target", focus = "focus", pet = "pet", targettarget = "targettarget", tot = "targettarget" }
function enliven(layers)
    local out = {}
    for i, L0 in ipairs(layers) do
        local L = {}
        for k, v in pairs(L0) do L[k] = v end
        out[i] = L
        local src, role, name = L.props["bar.source"] or "", L.props.role or "", L.name or ""
        local unit, what = src:match("^uf%.([a-z0-9]+)%.([a-z]+)$")
        what = what or src:match("([a-z]+)$") or ""
        -- while something is true of the unit the bar shows
        local function when(trigger)
            if unit == "player" then return trigger == "casting" and { ["anim.trigger"] = "during", ["anim.event"] = "casting" } or { ["anim.trigger"] = "during", ["anim.event"] = trigger } end
            if WHOM[unit] then return { ["anim.trigger"] = "logic", ["anim.logic"] = "if~" .. WHOM[unit] .. "~" .. trigger .. "~~loop~1000~combat" } end
        end
        local function put(label, kind, w, o) if w then for k, v in pairs(o) do w[k] = v end fx(L, label, kind, w) end end
        if not L.fx or #L.fx == 0 then
            if what == "health" and unit and not WHOM[unit] then put("In Combat", "fade", { ["anim.trigger"] = "during", ["anim.event"] = "combat" }, { ["fx.low"] = "88", ["effect.speed"] = "50" })
            elseif what == "health" and unit == "player" then put("Low Health", "flash", {}, { ["fx.low"] = "45", ["effect.speed"] = "80", ["fx.follow"] = "health", ["fx.fstart"] = "100", ["fx.ffull"] = "20" })
            elseif what == "power" then put("Full", "pulse", when("fullpower"), { ["fx.amount"] = "3", ["effect.speed"] = "60" })
            elseif what == "cast" then put("Sweep", "shine", when("casting"), { ["fx.pause"] = "0.4", ["fx.width"] = "24", ["fx.intensity"] = "60" })
            elseif what == "xp" then put("Level Up", "flash", { ["anim.trigger"] = "event", ["anim.event"] = "levelup" }, { ["fx.low"] = "20" })
            elseif what == "reputation" then put("Sweep", "shine", {}, { ["fx.pause"] = "5", ["fx.width"] = "24", ["fx.intensity"] = "40" })
            elseif what == "threat" then put("In Combat", "pulse", { ["anim.trigger"] = "during", ["anim.event"] = "combat" }, { ["fx.amount"] = "3" })
            elseif what == "progress" or what == "time" or what == "row" or what == "percent" then put("Breathe", "fade", {}, { ["fx.low"] = "86", ["effect.speed"] = "45" })
            elseif role == "portrait" then put("In Combat", "pulse", { ["anim.trigger"] = "during", ["anim.event"] = "combat" }, { ["fx.amount"] = "3", ["effect.speed"] = "70" })
            elseif role == "elite" then put("Breathe", "pulse", {}, { ["fx.amount"] = "4", ["effect.speed"] = "40" })
            elseif role == "restedicon" then put("Breathe", "fade", {}, { ["fx.low"] = "45", ["effect.speed"] = "50" })
            elseif role == "" and name == "Title Bar" then put("Sweep", "shine", {}, { ["fx.pause"] = "6", ["fx.width"] = "40", ["fx.intensity"] = "25" })
            elseif role == "" and name ~= "Curved Line" and (name:find("Accent", 1, true) or name:find(" Line", 1, true) or name:find(" Mark", 1, true) or name == "Portrait Rim" or name == "Portrait Ring") then
                put("Breathe", "fade", {}, { ["fx.low"] = "55", ["effect.speed"] = "40" })
            elseif role == "" and name:find(" Plate$") then put("In Combat", "fade", { ["anim.trigger"] = "during", ["anim.event"] = "combat" }, { ["fx.low"] = "78", ["effect.speed"] = "50" }) end
        end
        if what == "health" and (unit == "player" or unit == "target") then health_particles(L)
        elseif what == "power" and unit == "player" then gain_particles(L, "powergain", "#E8FBFF", "#4ABBFF")
        elseif what == "xp" and unit == "player" then gain_particles(L, "xpgain", "#FFE9FF", "#E04AFF")
        elseif src == "aura.time" and L.props["aura.debuffs"] == "1" then debuff_particles(L) end
        L.props["aura.debuffs"] = nil
    end
    return out
end

-- A ready-made look of one or more Effects; it goes onto the selected Component.
function add_fx(path, list)
    local out = {}
    if list.obj then   -- a Component's own Effects, with the Support Effects their particles look like
        emit(path .. ".fpf", HEAD .. jfx(list):gsub('^,"children":%[', ""):gsub("%]$", "") .. "]}\n")
        count = count + 1
        return
    end
    for i, e in ipairs(list) do
        out[i] = '{"id":' .. jstr(id("Fx")) .. ',"level":"effect","name":' .. jstr(e[1]) .. ',"stack":' .. (i - 1) .. ',"props":' .. jprops(upd({ ["effect.kind"] = e[2], ["effect.region"] = "bound" }, e[3] or {})) .. "}"
    end
    emit(path .. ".fpf", HEAD .. table.concat(out, ",") .. "]}\n")
    count = count + 1
end

count = 0
-- add(path, name, frame type, layers, insert ("parent" or "layers"), parent props)
function add(path, name, ftype, layers, insert, props)
    assert(not path:find('[:*?"<>|\\]'), path .. ": a character Windows can't use in a file name")
    layers = enliven(color_auto(layers))
    local body
    if insert == "layers" then body = jcomps(layers) else body = parent_json(name, ftype, layers, props) end
    emit(path .. ".fpf", HEAD .. body .. "]}\n")
    count = count + 1
end
-- One parent (a Widget, or a Window holding one Widget) as JSON.
function parent_json(name, ftype, layers, props)
    local body
    do
        local P, wprops, stack = {}, {}, nil
        for k, v in pairs(props or {}) do
            if k == "stack.level" then stack = v
            elseif k == "stretch" then wprops["window.size"] = v
            elseif k == "show.when" then P.shown = v
            elseif k == "group.when" then P["raid.when"] = v
            elseif k == "group.count" then
                if ftype == "Raid Frames" then P["raid.groups"] = tostring(math.max(1, math.floor(tonumber(v) / 5))) else P[k] = v end
            elseif k == "settings.links" then if v ~= "" then P["settings.controls"] = v end
            else P[k] = v end
        end
        if WINDOW_TYPES[ftype] then
            local inner = ftype == "Bag Window" and "Bags" or "Custom"
            for k, v in pairs(P) do wprops[k] = v end
            local widget = jnode("widget", "Wd", name, inner, {}, nil, jcomps(layers))
            body = jnode("window", "Wn", name, ftype, wprops, stack, widget)
        else
            body = jnode("widget", "Wd", name, ftype, P, stack, jcomps(layers))
        end
    end
    return body
end
