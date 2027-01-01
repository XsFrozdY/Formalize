-- Formalize: the settings of each UI in use, on the UI tab (Tabs.lua):
--   layout     which of its layouts is used (Blizzard, Stacked Narrow, ...), from a drop-down; every
--              Widget goes to its place at once (after combat, when chosen in combat)
--   auto       changes the layout by itself: by where you are (in_world, in_dungeon, in_raid, in_pvp)
--              or by your role (role_tank, role_healer, role_damage), each with a layout of its own
--   accent     the colour of the parts the design marks as its accent
--   panel      how solid its backgrounds are          fade     its opacity out of combat
--   unitscale  the size of its unit frames            bars     how many action bars it shows
--   self       you as the first member of your party frames
--   textalpha, baralpha  how solid its texts and its bars are
--   portrait, percent, numbers, details, decor        parts it shows or leaves out
--   anim, animspeed                                    its animations
--   x, y, turn, scale, alpha    the whole UI moved, turned about the middle of the screen (its Widgets
--              stay upright), sized and seen through
-- A setting is there only when the design has something it changes. The keys are
-- "ui.<design>.<setting>"; a design's own controls and starting values write "ui.<setting>".
--
-- What the Designer exports for it: layout.ui = { name =, start = { [key] = value }, fixed = { key } },
-- layout.layouts = { { id =, name = }, ... }, layout.layoutActive = id, a parent's
-- places = { [id] = { x =, y =, s =, off = } } and a layer's part = "accent" | "panel" | ...

local S = Formalize
local U = {}
S.UiTab = U
local C = S.Config

local owner = setmetatable({}, { __mode = "k" })   -- parent table -> its layout

U.ACCENTS = {
    { value = "design", label = "The design's own" }, { value = "class", label = "Your class" },
    { value = "teal", label = "Teal", 0.29, 0.9, 0.85 }, { value = "blue", label = "Blue", 0.29, 0.6, 1 },
    { value = "violet", label = "Violet", 0.62, 0.45, 1 }, { value = "pink", label = "Pink", 1, 0.4, 0.75 },
    { value = "red", label = "Red", 0.95, 0.27, 0.25 }, { value = "orange", label = "Orange", 1, 0.58, 0.18 },
    { value = "gold", label = "Gold", 1, 0.82, 0.29 }, { value = "green", label = "Green", 0.35, 0.95, 0.45 },
    { value = "white", label = "White", 0.95, 0.96, 0.98 },
}

local function Name(layout) return tostring(layout.designName or layout.name or layout.key or "design") end
function U.Key(layout, what) return "ui." .. Name(layout) .. "." .. what end
-- "Halo Static" -> "Halo Static UI"
function U.Title(layout)
    local n = tostring(type(layout.ui) == "table" and layout.ui.name or Name(layout))
    if n:upper():match("%f[%w]UI$") then return n end
    return n .. " UI"
end
function U.Get(layout, what)
    local key = U.Key(layout, what)
    if not (C and C.Def(key)) then return nil end
    return C.Get(key)
end

local function Layers(p) return ipairs(type(p) == "table" and type(p.layers) == "table" and p.layers or {}) end
local function Parents(layout) return ipairs(type(layout.parents) == "table" and layout.parents or {}) end

-- The one action bar a parent shows (1-8), or nil.
local function BarOf(p)
    local bar
    for _, l in Layers(p) do
        if tostring(l.kind or ""):lower() == "actionbar" then
            if bar then return nil end
            bar = tonumber(l.bar)
        end
    end
    return bar and bar >= 1 and bar <= 8 and bar or nil
end

---------------------------------------------------------------------------
-- Which settings a design has
---------------------------------------------------------------------------
-- "ui.<setting>" in a design is its own setting: written in full when it is registered.
local function Full(layout, key)
    if type(key) == "string" and key:sub(1, 3) == "ui." then
        local what = key:sub(4)
        if not what:find(".", 1, true) then return U.Key(layout, what) end
    end
    return key
end

U.WHEN = {
    { "in_world", "place", "Layout in the world" }, { "in_dungeon", "place", "Layout in a dungeon" },
    { "in_raid", "place", "Layout in a raid" }, { "in_pvp", "place", "Layout in PvP" },
    { "role_tank", "role", "Layout as a tank" }, { "role_healer", "role", "Layout as a healer" }, { "role_damage", "role", "Layout as a damage dealer" },
}

local COMBAT = { accent = true, panel = true, textalpha = true, baralpha = true, fade = true, portrait = true, percent = true, numbers = true, details = true,
    decor = true, anim = true, animspeed = true, alpha = true }

local function Define(layout, what, spec)
    spec.section = "ui:" .. Name(layout)
    spec.sectionTitle = U.Title(layout)
    spec.uiLayout = layout
    spec.combat = COMBAT[what]
    local key = U.Key(layout, what)
    C.Define(key, spec)
    C.OnChange(key, function() U.Changed(layout, what) end)
end

function U.Prepare(layout)
    if layout.FormalizeUiReady or not C then return end
    layout.FormalizeUiReady = true
    local has, anim, units, party, bars = {}, false, false, false, 0
    for _, p in Parents(layout) do
        owner[p] = layout
        if (p.unit or p.group) and not p.offscreen then units = true end
        if p.group == "party" then party = true end
        local bar = BarOf(p)
        if bar then bars = math.max(bars, bar) end
        if p.anim then anim = true end
        for _, l in Layers(p) do
            if type(l.part) == "string" then has[l.part] = true end
            if l.anim or l.fx then anim = true end
            local c = type(l.control) == "table" and l.control
            if c then c.bind = Full(layout, c.bind) end
            if type(l.text) == "string" and l.text:find("{setting:ui.", 1, true) then
                l.text = l.text:gsub("{setting:(ui%.[^}]+)}", function(k) return "{setting:" .. Full(layout, k) .. "}" end)
            end
        end
        if type(p.startValues) == "table" then
            local t = {}
            for k, v in pairs(p.startValues) do t[Full(layout, k)] = v end
            p.startValues = t
        end
        if type(p.fixed) == "table" then for i, k in ipairs(p.fixed) do p.fixed[i] = Full(layout, k) end end
    end
    local function move()
        Define(layout, "x", { kind = "number", default = 0, min = -500, max = 500, step = 1, label = "Move the whole UI right (left: less than 0)" })
        Define(layout, "y", { kind = "number", default = 0, min = -500, max = 500, step = 1, label = "Move the whole UI down (up: less than 0)" })
        Define(layout, "scale", { kind = "number", default = 1, min = 0.5, max = 2, step = 0.01, format = "percent", label = "Size of the whole UI" })
        Define(layout, "turn", { kind = "number", default = 0, min = -180, max = 180, step = 1, label = "Turn the whole UI round the middle of the screen (°)" })
        Define(layout, "alpha", { kind = "number", default = 1, min = 0.1, max = 1, step = 0.01, format = "percent", label = "Opacity of the whole UI" })
    end
    if type(layout.ui) ~= "table" then move() return end
    local ui = layout.ui
    local start, fixed = {}, {}
    for k, v in pairs(type(ui.start) == "table" and ui.start or {}) do start[Full(layout, k)] = v end
    for _, k in ipairs(type(ui.fixed) == "table" and ui.fixed or {}) do fixed[#fixed + 1] = Full(layout, k) end
    ui.start, ui.fixed = start, fixed

    if type(layout.layouts) == "table" and #layout.layouts > 0 then
        local list = {}
        for _, e in ipairs(layout.layouts) do list[#list + 1] = { value = tostring(e.id), label = tostring(e.name or e.id) } end
        Define(layout, "layout", { kind = "choice", default = tostring(layout.layoutActive or list[1].value), choices = list, label = "Layout" })
        if #list > 1 then
            Define(layout, "auto", { kind = "choice", default = "off", label = "Change the layout by itself",
                choices = { { value = "off", label = "No" }, { value = "place", label = "By where you are" }, { value = "role", label = "By your role" } } })
            for _, e in ipairs(U.WHEN) do
                Define(layout, e[1], { kind = "choice", default = tostring(layout.layoutActive or list[1].value), choices = list, label = e[3],
                    shown = function() return U.Get(layout, "auto") == e[2] end })
            end
        end
    end
    do
        local list = {}
        for i, a in ipairs(U.ACCENTS) do list[i] = { value = a.value, label = a.label } end
        Define(layout, "accent", { kind = "choice", default = "design", choices = list, label = "Accent colour" })
    end
    Define(layout, "panel", { kind = "number", default = 1, min = 0, max = 1, step = 0.05, format = "percent", label = "Background opacity" })
    Define(layout, "textalpha", { kind = "number", default = 1, min = 0, max = 1, step = 0.05, format = "percent", label = "Text opacity" })
    Define(layout, "baralpha", { kind = "number", default = 1, min = 0, max = 1, step = 0.05, format = "percent", label = "Bar opacity" })
    Define(layout, "fade", { kind = "number", default = 1, min = 0, max = 1, step = 0.05, format = "percent", label = "Opacity out of combat" })
    if units then Define(layout, "unitscale", { kind = "number", default = 1, min = 0.7, max = 1.4, step = 0.05, format = "percent", label = "Size of the unit frames" }) end
    if bars > 1 then Define(layout, "bars", { kind = "number", default = bars, min = 1, max = bars, step = 1, label = "Action bars shown" }) end
    if party then Define(layout, "self", { kind = "bool", default = true, label = "You in the party frames (at the top)" }) end
    if has.portrait then Define(layout, "portrait", { kind = "bool", default = true, label = "Portraits" }) end
    if has.percent then Define(layout, "percent", { kind = "bool", default = true, label = "Percentages" }) end
    if has.numbers then Define(layout, "numbers", { kind = "bool", default = true, label = "Numbers" }) end
    if has.details then Define(layout, "details", { kind = "bool", default = true, label = "Guild and place" }) end
    if has.decor then Define(layout, "decor", { kind = "bool", default = true, label = "Decoration" }) end
    if anim then
        Define(layout, "anim", { kind = "bool", default = true, label = "Animations" })
        Define(layout, "animspeed", { kind = "number", default = 1, min = 0.25, max = 2, step = 0.25, format = "percent", label = "Animation speed" })
    end
    move()
end

---------------------------------------------------------------------------
-- Layouts: where a parent sits
---------------------------------------------------------------------------
function U.LayoutId(layout)
    return U.Get(layout, "layout") or (layout.layoutActive and tostring(layout.layoutActive)) or nil
end

local function Raw(p, id)
    local at = type(p.places) == "table" and id and p.places[id]
    if type(at) ~= "table" then return tonumber(p.x) or 0, tonumber(p.y) or 0, 1, false end
    return tonumber(at.x) or 0, tonumber(at.y) or 0, tonumber(at.s) or 1, at.off == true
end

local function BarParent(layout, n)
    for _, p in Parents(layout) do if BarOf(p) == n then return p end end
end
-- Is action bar n on the screen: within the number of bars shown, and in this layout (or turned on by the player)?
local function BarShown(layout, n, id)
    local p = BarParent(layout, n)
    if not p or U.BarOff(p) then return false end
    return not S.IsParentOff(layout.key .. "/" .. tostring(p.id or p.name), p)
end

function U.BarOff(p)
    local layout = p and owner[p]
    local n = layout and BarOf(p)
    if not n then return false end
    local most = tonumber(U.Get(layout, "bars"))
    return most ~= nil and n > most
end

-- x, y (of the page), scale, off: a parent's place in the layout in use.
function U.Place(p)
    if type(p) ~= "table" then return 0, 0, 1, false end
    local layout = owner[p]
    if not layout or p.offscreen then return tonumber(p.x) or 0, tonumber(p.y) or 0, 1, false end
    local id = U.LayoutId(layout)
    local x, y, s, off = Raw(p, id)
    local n = BarOf(p)
    if n and n < 5 and n % 2 == 1 then
        -- side by side in twos: the last one without its neighbour sits in the middle of the two
        local other = BarParent(layout, n + 1)
        if other and U.BarOff(other) then
            local ox, oy, os = Raw(other, id)
            if math.abs(oy - y) < 4 and ox > x then x = (x + ox + (tonumber(other.w) or 0) * os - (tonumber(p.w) or 0) * s) / 2 end
        end
    elseif tostring(p.type or ""):lower() == "quest tracker" then
        -- beside the action bars to its right; where those are off it moves up to the next, or the edge
        local right, first, far, shown = x + (tonumber(p.w) or 0) * s, nil, nil, nil
        for _, q in Parents(layout) do
            local bar = BarOf(q)
            if bar and bar >= 5 then
                local bx, by, bs = Raw(q, id)
                local bw = (tonumber(q.w) or 0) * bs
                if bx >= right - 2 and by < y + (tonumber(p.h) or 0) * s and by + (tonumber(q.h) or 0) * bs > y then
                    first = math.min(first or bx, bx)
                    far = math.max(far or 0, bx + bw)
                    if BarShown(layout, bar, id) then shown = math.min(shown or bx, bx) end
                end
            end
        end
        if first and (shown == nil or shown > first) then x = x + ((shown and shown - (first - right)) or far) - right end
    end
    return x, y, s, off
end

-- Is it left out of this layout?
function U.Off(p)
    if type(p) ~= "table" or type(p.places) ~= "table" then return false end
    local _, _, _, off = U.Place(p)
    return off
end
-- In another layout than the one it was drawn in (its anchors belong to the drawn one)?
function U.Rearranged(p)
    local layout = owner[p]
    return layout ~= nil and type(p.places) == "table" and U.LayoutId(layout) ~= tostring(layout.layoutActive)
end
-- Moved by hand: remembered per layout.
function U.OffsetKey(f)
    local key, p = f.FormalizeKey, f.FormalizeDef
    if p and U.Rearranged(p) then return key .. "@" .. U.LayoutId(owner[p]) end
    return key
end
function U.UnitScale(p)
    local layout = p and owner[p]
    if not layout or p.offscreen then return 1 end
    local whole = tonumber(U.Get(layout, "scale")) or 1
    if not (p.unit or p.group) then return whole end
    return whole * (tonumber(U.Get(layout, "unitscale")) or 1)
end
-- How far the player moved the whole UI (its windows stay in the middle).
function U.Shift(f)
    local layout, p = f.FormalizeLayout, f.FormalizeDef
    if not layout or p.offscreen or not U.Get(layout, "x") then return 0, 0 end
    local x, y = U.Get(layout, "x"), U.Get(layout, "y")
    local turn, size = math.rad(tonumber(U.Get(layout, "turn")) or 0), tonumber(U.Get(layout, "scale")) or 1
    if turn ~= 0 or size ~= 1 then
        -- where the middle of the Widget goes when all of it turns and grows about the middle of the screen
        local px, py, s = U.Place(p)
        local w, h = (tonumber(p.w) or 0) * s, (tonumber(p.h) or 0) * s
        local cx, cy = px + w / 2 - S.DESIGN_W / 2, py + h / 2 - S.DESIGN_H / 2
        -- (a bigger UI already keeps to its edges: R.HomeXY)
        x = x + cx * math.cos(turn) - cy * math.sin(turn) - cx
        y = y + cx * math.sin(turn) + cy * math.cos(turn) - cy
    end
    return x, y
end
-- How far the whole UI is seen through.
function U.Alpha(f)
    local layout = f.FormalizeLayout
    if not layout or type(f.FormalizeDef) ~= "table" or f.FormalizeDef.offscreen then return 1 end
    return tonumber(U.Get(layout, "alpha")) or 1
end
function U.PartySelf(layout) return U.Get(layout, "self") == true end

---------------------------------------------------------------------------
-- Looks: parts, accent, animations, fading
---------------------------------------------------------------------------
local function AccentColor(layout)
    local v = U.Get(layout, "accent")
    if v == nil or v == "design" then return nil end
    if v == "class" then
        local _, class = UnitClass("player")
        local c = class and RAID_CLASS_COLORS and RAID_CLASS_COLORS[class]
        if c then return c.r, c.g, c.b end
        return nil
    end
    for _, a in ipairs(U.ACCENTS) do if a.value == v then return a[1], a[2], a[3] end end
end

-- An accent the player chose that comes close to the colour of a bar makes that bar disappear in it. Near a bar the accent
-- is made lighter or darker, as little as needed, until every bar of the Widget stands out from it.
local function Far(r, g, b, c)   -- (as the eye sees it: green counts most, blue least)
    local m = (r + c[1]) / 2
    return math.sqrt((2 + m) * (r - c[1]) ^ 2 + 4 * (g - c[2]) ^ 2 + (3 - m) * (b - c[3]) ^ 2) / 3
end
local tones = setmetatable({}, { __mode = "k" })
local function Tones(p)
    if tones[p] then return tones[p] end
    local out = {}
    for _, l in Layers(p) do
        if tostring(l.kind or ""):lower() == "bar" then
            if type(l.tone) == "string" then out[#out + 1] = { S.Render.ParseColor(l.tone, 1, 1, 1) } end
            local src = tostring(l.source or "")
            if src:find("%.health$") then
                local g = S.Render.HEALTH_RGB
                if g then out[#out + 1], out[#out + 2] = g.green, g.lime end
            elseif src:find("%.power$") then
                for _, token in ipairs({ "MANA", "ENERGY", "RAGE" }) do
                    local a, b, c = S.Render.PowerRGB(token)
                    if a and (token == "MANA" or S.Render.PowerToken("player") == token) then out[#out + 1] = { a, b, c } end
                end
            end
        end
    end
    tones[p] = out
    return out
end
U.CLEAR = 0.3
function U.Clear(p, r, g, b)
    local list = type(p) == "table" and Tones(p) or {}
    if not r or #list == 0 then return r, g, b end
    local best, br, bg, bb = -1
    for _, k in ipairs({ 0, 0.35, -0.4, 0.55, -0.6, 0.75, -0.75 }) do
        local function mix(v) return k >= 0 and v + (1 - v) * k or v * (1 + k) end
        local cr, cg, cb = mix(r), mix(g), mix(b)
        local near = 9
        for _, c in ipairs(list) do near = math.min(near, Far(cr, cg, cb, c)) end
        if near >= U.CLEAR then return cr, cg, cb end
        if near > best then best, br, bg, bb = near, cr, cg, cb end
    end
    return br, bg, bb
end

-- The backgrounds of a Widget: pictures marked as one, and those that lie behind its texts, bars or controls.
local backs = setmetatable({}, { __mode = "k" })   -- parent table -> { [layer] = true }
local FRONT = { accent = true, decor = true, portrait = true, percent = true, numbers = true, details = true }
local HOLDS = { list = true, page = true, scroll = true, box = true, area = true }
function U.Backs(p)
    if backs[p] then return backs[p] end
    local out = {}
    backs[p] = out
    local layers = type(p.layers) == "table" and p.layers or {}
    for i, l in ipairs(layers) do
        local kind = tostring(l.kind or "shape"):lower()
        local c = type(l.control) == "table" and tostring(l.control.kind or ""):lower() or nil
        local id = tostring(l.id or l.name or ""):lower()
        if l.part == "panel" then out[l] = true
        elseif kind == "shape" and not FRONT[l.part or ""] and (c == nil or HOLDS[c]) and not id:find("^close") then
            -- (in a game window everything in front is the game's own: there its background, title bar and inset count)
            if c or (p.skin and (id == "window" or id:find("title_bar", 1, true) or id:find("inset", 1, true))) then out[l] = true end
            local x, y, w, h = tonumber(l.x) or 0, tonumber(l.y) or 0, tonumber(l.w) or 0, tonumber(l.h) or 0
            for k = i + 1, #layers do
                local q = layers[k]
                if tostring(q.kind or "shape"):lower() ~= "shape" or type(q.control) == "table" then
                    local qx, qy = tonumber(q.x) or 0, tonumber(q.y) or 0
                    if qx >= x - 1 and qy >= y - 1 and qx + (tonumber(q.w) or 0) <= x + w + 1 and qy + (tonumber(q.h) or 0) <= y + h + 1 then
                        out[l] = true
                        break
                    end
                end
            end
        end
    end
    return out
end

local function Tint(fr, r, g, b, depth)
    for _, t in ipairs({ fr:GetRegions() }) do
        if t.SetVertexColor and not (t.IsObjectType and t:IsObjectType("FontString")) then
            if t.SetDesaturated then pcall(t.SetDesaturated, t, r ~= nil) end
            t:SetVertexColor(r or 1, g or 1, b or 1)
        elseif t.IsObjectType and t:IsObjectType("FontString") then
            if not t.FormalizeUiColor then t.FormalizeUiColor = { t:GetTextColor() } end
            local o = t.FormalizeUiColor
            t:SetTextColor(r or o[1], g or o[2], b or o[3], o[4])
        end
    end
    if depth < 3 then for _, c in ipairs({ fr:GetChildren() }) do Tint(c, r, g, b, depth + 1) end end
end

-- How solid only the picture of a layer is, where its frame also carries texts and buttons (the pages of a settings window).
local function Ground(lf, l, solid)
    if solid == (lf.FormalizeGround or 1) then return end
    lf.FormalizeGround = solid
    local soft = {}
    for k, pic in ipairs(lf.FormalizeSoft or {}) do
        soft[pic] = true
        pic:SetAlpha((tonumber(type(l.soft) == "table" and l.soft.a[k]) or 0) * solid)
    end
    for _, t in ipairs({ lf:GetRegions() }) do
        if not soft[t] and t.SetAlpha and not (t.IsObjectType and (t:IsObjectType("FontString") or t:IsObjectType("MaskTexture"))) then t:SetAlpha(solid) end
    end
end

-- Puts every look setting of a design on its frames (nothing secure is touched: allowed in combat).
function U.Apply(layout)
    if type(layout.ui) ~= "table" then return end
    local r, g, b = AccentColor(layout)
    local solid = tonumber(U.Get(layout, "panel")) or 1
    local Y = S.Style
    local kit = Y and Y.KitOf and Y.KitOf(layout)
    local ar, ag, ab
    if kit then ar, ag, ab = S.Render.ParseColor(kit.accent, 0, 0, 0) end
    if Y and Y.Repaint then   -- the style kit: windows, menus, tooltips and controls
        Y.accents[layout] = r and { r, g, b } or nil
        Y.solid[layout] = solid < 1 and solid or nil
        Y.Repaint()
    end
    local whole = { r, g, b }
    for _, f in ipairs(layout.frames or {}) do
        local r, g, b = U.Clear(f.FormalizeDef, whole[1], whole[2], whole[3])
        for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
            local l = lf.FormalizeLayerDef
            local part = type(l) == "table" and l.part
            local text = type(l) == "table" and l.kind == "text" and lf.FormalizeFS
            if text and ar and l.color then   -- (a text in the design's accent)
                local tr, tg, tb = S.Render.ParseColor(l.color, 1, 1, 1)
                if math.abs(tr - ar) + math.abs(tg - ag) + math.abs(tb - ab) < 0.02 then text:SetTextColor(r or tr, g or tg, b or tb) end
            end
            if type(l) == "table" and l.tint then S.Render.Tint(lf, r, g, b)
            elseif part == "accent" then
                if r or lf.FormalizeUiTinted then
                    Tint(lf, r, g, b, 0)
                    lf.FormalizeUiTinted = r ~= nil
                end
            end
            if lf.FormalizeBackArt and solid ~= (lf.FormalizeBackSolid or 1) then
                lf.FormalizeBackSolid = solid
                S.Render.BackArt(lf)
            end
            local back = type(l) == "table" and U.Backs(f.FormalizeDef or {})[l]
            local kind = type(l) == "table" and tostring(l.kind or "shape"):lower()
            if back and (type(l.control) == "table" or kind ~= "shape") then
                Ground(lf, l, solid)
            elseif back or kind == "text" or kind == "bar" or (part and part ~= "accent") then
                local k = back and solid or (part and part ~= "accent" and U.Get(layout, part) == false and 0 or 1)
                if kind == "text" then k = k * (tonumber(U.Get(layout, "textalpha")) or 1)
                elseif kind == "bar" then k = k * (tonumber(U.Get(layout, "baralpha")) or 1) end
                if k ~= (lf.FormalizeUiAlpha or 1) then
                    lf.FormalizeUiAlpha = k
                    S.Render.LayerAlpha(lf)
                end
            end
        end
    end
    if S.Anim and S.Anim.SetRate then
        S.Anim.SetRate(layout.key, U.Get(layout, "anim") == false and 0 or tonumber(U.Get(layout, "animspeed")) or 1)
    end
end

-- The opacity a frame has while you are idle, or nil when its UI doesn't fade.
function U.IdleAlpha(f)
    local layout = f.FormalizeLayout
    if not layout or type(layout.ui) ~= "table" then return nil end
    local v = tonumber(U.Get(layout, "fade")) or 1
    if v < 1 then return v end
end
function U.AnyFades()
    for _, layout in ipairs(S.layouts) do
        if type(layout.ui) == "table" and S.IsActive(layout) and (tonumber(U.Get(layout, "fade")) or 1) < 1 then return true end
    end
    return false
end

-- Where you are or what your role is, as one of U.WHEN's settings.
function U.Situation(by)
    if by == "role" then
        local ok, role = pcall(function() return UnitGroupRolesAssigned and UnitGroupRolesAssigned("player") end)
        return ok and (role == "TANK" and "role_tank" or role == "HEALER" and "role_healer") or "role_damage"
    end
    local inside, kind = false, "none"
    if IsInInstance then inside, kind = IsInInstance() end
    if kind == "pvp" or kind == "arena" then return "in_pvp" end
    if kind == "raid" then return "in_raid" end
    if inside and kind ~= "none" then return "in_dungeon" end
    return "in_world"
end
-- Changes the layout when the situation changed; a layout chosen by hand stays until the next change.
function U.Auto(force)
    for _, layout in ipairs(U.InUse()) do
        local by = U.Get(layout, "auto")
        if by == "place" or by == "role" then
            local now = U.Situation(by)
            if force or layout.FormalizeSituation ~= now then
                layout.FormalizeSituation = now
                local id = U.Get(layout, now)
                if id and id ~= U.Get(layout, "layout") then C.Set(U.Key(layout, "layout"), id) end
            end
        else layout.FormalizeSituation = nil end
    end
end
if CreateFrame then
    local watch = CreateFrame("Frame")
    for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "ZONE_CHANGED_NEW_AREA", "PLAYER_ROLES_ASSIGNED", "GROUP_ROSTER_UPDATE" }) do pcall(watch.RegisterEvent, watch, e) end
    watch:SetScript("OnEvent", function() if S.built then U.Auto() end end)
end

-- The layout asked for at the first login (and the one of the game's own bars, BarLayout.lua) and the layout of the design
-- are one choice: where a design has a layout of that name, changing one changes the other.
local BARS = { blizzard = "blizzard", ["stacked narrow"] = "narrow", ["stacked wide"] = "wide" }
local linking = false
function U.FollowBars(v)
    if linking or not C or v == nil or v == "" then return end
    linking = true
    for _, layout in ipairs(S.layouts or {}) do
        if type(layout.ui) == "table" and S.IsActive(layout) then
            U.Prepare(layout)
            for _, e in ipairs(type(layout.layouts) == "table" and layout.layouts or {}) do
                if BARS[tostring(e.name or ""):lower()] == v and tostring(U.LayoutId(layout)) ~= tostring(e.id) then
                    pcall(C.Set, U.Key(layout, "layout"), tostring(e.id))
                end
            end
        end
    end
    linking = false
end
local function LeadBars(layout)
    if linking or not C or not C.Def("bars.layout") then return end
    local id = tostring(U.LayoutId(layout))
    for _, e in ipairs(type(layout.layouts) == "table" and layout.layouts or {}) do
        local v = tostring(e.id) == id and BARS[tostring(e.name or ""):lower()]
        if v and C.Get("bars.layout") ~= v then
            linking = true
            pcall(C.Set, "bars.layout", v)
            linking = false
        end
    end
end

function U.Changed(layout, what)
    if what == "layout" then LeadBars(layout) end
    if not S.built or not S.IsActive(layout) then return end
    if what == "auto" or what:find("^in_") or what:find("^role_") then
        U.Auto(true)
        if what == "auto" and S.Tabs and S.Tabs.RefreshAll then S.Tabs.RefreshAll() end
        return
    end
    if what == "alpha" then
        for _, f in ipairs(layout.frames or {}) do pcall(S.Adjust.ApplyFrame, f) end
        return
    end
    if what == "x" or what == "y" or what == "turn" or what == "scale" then
        for _, f in ipairs(layout.frames or {}) do S.Render.Position(f) end
        return
    end
    if COMBAT[what] then U.Apply(layout) else S.ApplyActive(true) end
end

-- After every build: the looks, on the frames just made too.
local prev = S.ApplyActive
S.ApplyActive = function(...)
    local r = { prev(...) }
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) and layout.built then
            local ok, err = pcall(U.Apply, layout)
            if not ok then S.Debug("UI settings of " .. Name(layout) .. ": " .. tostring(err)) end
        end
    end
    if S.NativeGroup and S.NativeGroup.SortDesign then pcall(S.NativeGroup.SortDesign) end
    return unpack(r, 1, table.maxn(r))
end

---------------------------------------------------------------------------
-- /flz layout [name], /flz ui
---------------------------------------------------------------------------
-- The UIs in use that have a tab.
function U.InUse()
    local out = {}
    for _, layout in ipairs(S.layouts) do
        if type(layout.ui) == "table" and S.IsActive(layout) then out[#out + 1] = layout end
    end
    return out
end

function U.Switch(name)
    name = tostring(name or ""):lower():gsub("^%s+", ""):gsub("%s+$", "")
    local names, done = {}, false
    for _, layout in ipairs(U.InUse()) do
        for _, c in ipairs(C.Choices(U.Key(layout, "layout"))) do
            names[#names + 1] = c.label
            if c.label:lower() == name then done = C.Set(U.Key(layout, "layout"), c.value) or done end
        end
    end
    if not done then S.Print(#names > 0 and ("Layouts: " .. table.concat(names, ", ") .. ". Type /flz layout and a name.") or "The UI in use has one layout.") end
    return done
end
