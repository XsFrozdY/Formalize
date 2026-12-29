-- Formalize: the player's own changes to single Components (the "Components" tab). Everything made
-- in the Designer that is on screen can be moved, sized, turned, faded and left out, one part at a
-- time, and has the settings of what it is: a health bar its health settings, a cast bar its cast
-- settings, a text its font and what it says. Nothing is offered that a part can't do.
--
-- Saved in FormalizeDB.parts[frame key][layer id] = {
--   x, y (px), s (size), w, h (stretch), r (degrees), a (opacity), off = true,
--   color = "plain" | "class" | "custom", hex = "#RRGGBB", back (opacity of a bar's empty part),
--   font, size, outline, align, format (texts),
--   ["castbar.lag"] = false, ... }   a general setting, for this one part only (Render.lua's R.For)
-- The cells of party and raid frames share theirs. Bars turn in quarters: the game only clips
-- upright boxes, and that is how every bar fills.

local S = Formalize
local P = {}
S.Parts = P
local R, B, A = S.Render, S.Bindings, S.Adjust

---------------------------------------------------------------------------
-- What a layer is
---------------------------------------------------------------------------
P.NAMES = {
    ["bar.health"] = "Health bar", ["bar.power"] = "Resource bar", ["bar.cast"] = "Cast bar", ["bar.xp"] = "XP bar",
    ["bar.threat"] = "Threat bar", ["bar.reputation"] = "Reputation bar", bar = "Bar",
    ["text.health"] = "Health text", ["text.power"] = "Resource text", ["text.cast"] = "Cast text", ["text.xp"] = "XP text",
    ["text.name"] = "Name", ["text.level"] = "Level", ["text.guild"] = "Guild name", text = "Text",
    portrait = "Portrait", elite = "Elite icon", casticon = "Cast icon", minimap = "Mini map", map = "Map", actionbar = "Action bar",
    aura = "Buffs and debuffs", chat = "Chat messages", chatinput = "Chat input", questlist = "Quest list", button = "Button",
    micromenu = "Micro menu", bags = "Bag buttons", meter = "Meter", cooldowns = "Cooldowns", shape = "Shape", custom = "Custom Element",
    bagitems = "Bag items", pvpicon = "PvP icon", restedicon = "Rested icon", nameplate = "Name plates", fps = "FPS counter",
    status = "Status", mail = "Mail icon", addonbox = "Addon box", pethappy = "Pet happiness", ammo = "Ammo count",
    leaveflight = "Leave flight button", threatmeter = "Threat meter", floattext = "Combat text", procoverlay = "Proc overlay",
    combopips = "Combo points", totems = "Totems", durability = "Durability", bagspace = "Bag space", gold = "Gold",
    reptracker = "Reputation tracker", xphour = "XP per hour", raidcd = "Raid cooldowns", dr = "Diminishing returns",
    raidtools = "Raid tools", mounts = "Mounts", hearth = "Hearthstone", lockouts = "Lockouts", notes = "Notes",
}
local TEXTS = { health = true, power = true, cast = true, xp = true, name = true, level = true, guild = true }
local BARS = { health = true, power = true, cast = true, xp = true, threat = true, reputation = true }

function P.Kind(l)
    local k = tostring(l.kind or "shape"):lower()
    if k == "bar" then
        local what = tostring(l.source or ""):match("^uf%.%w+%.(%a+)") or tostring(l.source or ""):match("^%a+%.(%a+)$")
        return BARS[what or ""] and "bar." .. what or "bar"
    elseif k == "text" then
        local what = tostring(l.bind or l.text or ""):match("{?uf%.%w+%.(%a+)")
        return TEXTS[what or ""] and "text." .. what or "text"
    end
    return k
end
function P.KindName(l)
    local k = P.Kind(l)
    return P.NAMES[k] or (k:sub(1, 1):upper() .. k:sub(2))
end

-- Is it a part of a design that is on screen (not a Settings Window's control or a row's template)?
function P.Listed(l)
    if type(l) ~= "table" or l.disabled or type(l.control) == "table" then return false end
    local k = tostring(l.kind or "shape"):lower()
    if k == "bar" and R.TEMPLATE_SOURCES[tostring(l.source or "")] then return false end
    return k ~= "style" and k ~= "control"
end

-- The parent table's layers -> their ids; two alike get a number, so each keeps its own changes.
local idsOf = setmetatable({}, { __mode = "k" })
function P.Id(f, l)
    local p = f.FormalizeDef
    local ids = idsOf[p]
    if not ids then
        ids = {}
        idsOf[p] = ids
        local seen = {}
        for i, q in ipairs(type(p.layers) == "table" and p.layers or {}) do
            local id = tostring(q.fzid or q.id or q.name or i)
            seen[id] = (seen[id] or 0) + 1
            ids[q] = seen[id] > 1 and (id .. "#" .. seen[id]) or id
        end
    end
    return ids[l] or tostring(l.id or l.name or "")
end

---------------------------------------------------------------------------
-- What is saved
---------------------------------------------------------------------------
function P.Of(f, l)
    local t = type(FormalizeDB) == "table" and type(FormalizeDB.parts) == "table" and FormalizeDB.parts[f.FormalizeKey]
    return t and t[P.Id(f, l)] or nil
end
local function Write(f, l, field, v)
    FormalizeDB.parts = FormalizeDB.parts or {}
    local t = FormalizeDB.parts[f.FormalizeKey] or {}
    local id = P.Id(f, l)
    local o = t[id] or {}
    o[field] = v
    t[id] = next(o) ~= nil and o or nil
    FormalizeDB.parts[f.FormalizeKey] = next(t) ~= nil and t or nil
end

-- The design that fixed this part ("part", or "part.<field>", in its frame's fixed settings), or nil.
function P.Fixed(f, field)
    local p = f.FormalizeDef
    for _, k in ipairs(type(p) == "table" and type(p.fixed) == "table" and p.fixed or {}) do
        if k == "part" or k == "part." .. field then
            return tostring(f.FormalizeLayout and (f.FormalizeLayout.designName or f.FormalizeLayout.name) or "the design")
        end
    end
end

-- Every frame of the same Widget (the cells of a group), with the layer frame of l in each.
local function Each(f, l, fn)
    for _, g in ipairs(f.FormalizeLayout and f.FormalizeLayout.frames or { f }) do
        if g == f or (g.FormalizeKey == f.FormalizeKey) then
            for _, lf in ipairs(g.FormalizeLayerFrames or {}) do
                if lf.FormalizeLayerDef == l then fn(lf, g) end
            end
        end
    end
end

---------------------------------------------------------------------------
-- Putting the changes on a layer frame
---------------------------------------------------------------------------
local function Guarded(lf)
    return InCombatLockdown() and lf.IsProtected and lf:IsProtected()
end

local function ClassRGB(unit)
    if not unit or not UnitIsPlayer or not UnitClass then return nil end
    local ok, is = pcall(UnitIsPlayer, unit)
    if not ok or B.IsSecret(is) or not is then return nil end
    local _, class = UnitClass(unit)
    if type(class) ~= "string" or B.IsSecret(class) then return nil end
    local c = (CUSTOM_CLASS_COLORS and CUSTOM_CLASS_COLORS[class]) or (RAID_CLASS_COLORS and RAID_CLASS_COLORS[class])
    if c then return c.r, c.g, c.b end
end

-- The fill pictures of a bar.
local function Fills(lf)
    local w, out = lf.FormalizeBar, {}
    if not w then return out end
    for _, s in ipairs(w.fill or {}) do out[#out + 1] = s.art end
    if w.fillArt then out[#out + 1] = w.fillArt end
    if w.fallback and w.fallback.colorArt then out[#out + 1] = w.fallback.colorArt end
    if #out == 0 and w.bar and w.bar.GetStatusBarTexture then out[1] = w.bar:GetStatusBarTexture() end
    return out
end
local function TintAll(list, r, g, b)
    for _, t in ipairs(list) do
        if t.SetDesaturated then pcall(t.SetDesaturated, t, r ~= nil) end
        pcall(t.SetVertexColor, t, r or 1, g or 1, b or 1, 1)
    end
end

-- The colour the player gave a bar: true when it is drawn that way, false to leave it to the design.
function P.Colorize(lf, w)
    local o = lf.FormalizeOwn
    local mode = o and o.color
    if not mode then return false end
    local cs = lf.FormalizeColorState
    if cs and cs.Base then cs.Base() end
    local r, g, b
    if mode == "custom" then r, g, b = A.Hex(o.hex or "#FFFFFF")
    elseif mode == "class" then r, g, b = ClassRGB(w and w.unit) end
    local key = r and string.format("%.3f,%.3f,%.3f", r, g, b) or "plain"
    if lf.FormalizeTinted ~= key then
        lf.FormalizeTinted = key
        TintAll(Fills(lf), r, g, b)
    end
    return true
end

-- How many quarters clockwise a bar layer is turned (its own rotation and its Widget's), or nil.
-- Read when the layer is built: its pieces are laid out that way (Kinds/BarPieces.lua).
function P.Quarter(f, p, l)
    if tostring(l.kind or "shape"):lower() ~= "bar" or not f.FormalizeKey then return nil end
    local t = type(FormalizeDB) == "table" and type(FormalizeDB.parts) == "table" and FormalizeDB.parts[f.FormalizeKey]
    local o = t and f.FormalizeDef and t[P.Id(f, l)] or nil
    local a = FormalizeDB.adjust and FormalizeDB.adjust[f.FormalizeKey]
    local q = math.floor(((o and tonumber(o.r) or 0) + (a and tonumber(a.turn) or 0)) / 90 + 0.5) % 4
    return q ~= 0 and q or nil
end

-- A bar's pieces are placed one by one, so a stretched bar gets each of them stretched.
local function SizeBar(lf, kw, kh)
    local w = lf.FormalizeBar
    if not w or (kw == (lf.FormalizeBarW or 1) and kh == (lf.FormalizeBarH or 1)) then return end
    lf.FormalizeBarW, lf.FormalizeBarH = kw, kh
    local l, q = lf.FormalizeLayerDef, lf.FormalizeQ
    local lw, lh = tonumber(l.w) or 100, tonumber(l.h) or 100
    -- answers where the piece is now
    local function piece(s, x, y, pw, ph)
        if not s or not s.bar then return x, y, pw, ph end
        local tx, ty, tw, th = R.TurnBox(q, lw * kw, lh * kh, x * kw, y * kh, pw * kw, ph * kh)
        s.bar:ClearAllPoints()
        s.bar:SetPoint("TOPLEFT", lf, "TOPLEFT", tx, -ty)
        s.bar:SetSize(math.max(1, tw), math.max(1, th))
        if s.art then s.art:SetSize(math.max(1, pw * kw), math.max(1, ph * kh)) end
        return tx, ty, tw, th
    end
    for _, set in pairs({ w.fill or false, w.heal or false, w.absorb or false, w.rested or false, w.lag or false }) do
        for _, s in ipairs(set or {}) do
            s.box = s.box or { s.x, s.y, s.w, s.h }
            local b = s.box
            s.x, s.y, s.w, s.h = piece(s, b[1], b[2], b[3], b[4])
        end
    end
    if w.bar then
        local b = w.sparkBox
        b.x, b.y, b.w, b.h = piece({ bar = w.bar, art = w.fillArt }, 0, 0, lw, lh)
        for _, s in pairs({ w.healS or false, w.absorbS or false, w.restedS or false, w.lagS or false }) do
            if s then piece(s, 0, 0, lw, lh) end
        end
    end
    if w.fallback then piece({ bar = w.fallback.bar, art = w.fallback.colorArt }, 0, 0, lw, lh) end
    -- the pictures of its other colours (health by danger level, resource types)
    local cs = lf.FormalizeColorState
    for _, p in ipairs(cs and cs.pieces or {}) do
        p.w0, p.h0 = p.w0 or p.w, p.h0 or p.h
        p.w, p.h = p.w0 * kw, p.h0 * kh
        for _, a in pairs(p.arts or {}) do if a then a:SetSize(math.max(1, p.w), math.max(1, p.h)) end end
    end
    if S.FxPlay and S.FxPlay.Stretch then S.FxPlay.Stretch(lf, kw, kh) end
end

-- Its place, size, turn and opacity (again): also after its UI's settings changed its opacity.
function P.Place(lf)
    local f = lf.FormalizeHolder
    if not f or not S.Anim then return end
    S.Anim.PlaceUser(lf, f, f.FormalizeDef, lf.FormalizeLayerDef, lf.FormalizeUser, lf.FormalizeWhole,
        (lf.FormalizeToggledOff or lf.FormalizeEmpty) and 0 or (tonumber(lf.FormalizeLayerDef.alpha) or 1) * (lf.FormalizeUiAlpha or 1), P.Wide(f))
end
-- How much wider and higher the player made the whole Widget, or nil.
function P.Wide(f)
    local w, h = tonumber(A.Value(f, "wide")) or 1, tonumber(A.Value(f, "high")) or 1
    return (w ~= 1 or h ~= 1) and { w, h } or nil
end

local function StayHidden(lf)
    local o = lf.FormalizeOwn
    if o and o.off and not Guarded(lf) then lf:Hide() end
end

function P.Apply(lf, f)
    local l = lf.FormalizeLayerDef
    if type(l) ~= "table" then return end
    local o = P.Of(f, l)
    local whole = tonumber(A.Value(f, "turn"))
    if whole == 0 then whole = nil end
    local wide = P.Wide(f)
    if not o and not lf.FormalizeOwn and whole == lf.FormalizeWhole and not wide and not lf.FormalizeWidened then return end
    if Guarded(lf) then P.pending = true return end
    lf.FormalizeHolder, lf.FormalizeOwn, lf.FormalizeWhole = f, o, whole
    o = o or {}
    local user
    if o.x or o.y or o.s or o.w or o.h or o.r or o.a then
        user = { x = o.x, y = o.y, s = o.s, w = o.w, h = o.h, r = o.r, a = o.a }
    end
    lf.FormalizeUser, lf.FormalizeWidened = user, wide ~= nil
    P.Place(lf)
    -- in front of or behind the other parts of its Widget: whole steps (each part has 12 levels of its own)
    local by = math.floor(tonumber(o.layer) or 0)
    by = by * 12 + (by > 0 and 1 or by < 0 and -1 or 0)
    if by ~= (lf.FormalizeLayerBy or 0) then
        lf:SetFrameLevel(math.max(1, math.min(9990, lf:GetFrameLevel() + by - (lf.FormalizeLayerBy or 0))))
        lf.FormalizeLayerBy = by
    end
    if lf.FormalizeBar then
        SizeBar(lf, (o.w or 1) * (wide and wide[1] or 1), (o.h or 1) * (wide and wide[2] or 1))
        R.BackAlpha(lf.FormalizeBar)
        if not o.color and lf.FormalizeTinted then
            lf.FormalizeTinted = nil
            TintAll(Fills(lf))
            if lf.FormalizeColorState then lf.FormalizeColorState.shown, lf.FormalizeColorState.g = nil, nil end
            local bar, art = lf.FormalizeBar.bar, lf.FormalizeBar.fillArt
            if bar and not art then bar:GetStatusBarTexture():SetVertexColor(R.ParseColor(l.color, 0.2, 0.75, 0.35, 1)) end
        elseif o.color then
            P.Colorize(lf, lf.FormalizeBound)
        end
        for _, t in ipairs(R.ticks) do if t.lf == lf then pcall(R.DrawTicks, t) end end
    elseif tostring(l.kind or "shape"):lower() == "shape" and (o.hex or lf.FormalizeTinted) then
        lf.FormalizeTinted = o.hex
        TintAll(A.Textures(lf), A.Hex(o.hex))
        if not o.hex then pcall(A.TintPart, f, lf) end
    end
    if lf.FormalizeFS then pcall(A.ApplyTextPart, f, lf) end
    if o.off then
        if not lf.FormalizeOffHook then
            lf.FormalizeOffHook = true
            lf:HookScript("OnShow", StayHidden)
        end
        if lf:IsShown() then lf.FormalizeWasShown = true; lf:Hide() end
    elseif lf.FormalizeWasShown then
        lf.FormalizeWasShown = nil
        lf:Show()
    end
    local w = lf.FormalizeBound or lf.FormalizeTextW
    if w then pcall(B.Update, w) end
end

function P.ApplyFrame(f)
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local ok, err = pcall(P.Apply, lf, f)
        if not ok then S.Debug("Component settings: " .. tostring(err)) end
    end
end
function P.ApplyLayout(layout)
    for _, f in ipairs(layout.frames or {}) do P.ApplyFrame(f) end
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_REGEN_ENABLED")
ev:SetScript("OnEvent", function()
    if not P.pending then return end
    P.pending = nil
    for _, layout in ipairs(S.layouts) do if S.IsActive(layout) then P.ApplyLayout(layout) end end
end)

local prev = S.ApplyActive
S.ApplyActive = function(...)
    local r = { prev(...) }
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) and layout.built then P.ApplyLayout(layout) end
    end
    return unpack(r, 1, table.maxn(r))
end

---------------------------------------------------------------------------
-- Changing
---------------------------------------------------------------------------
function P.Set(f, l, field, v)
    if P.Fixed(f, field) then S.Print("That is locked by the designer.") return false end
    Write(f, l, field, v)
    Each(f, l, function(lf, g) P.Apply(lf, g) end)
    if field == "r" then P.AskReload(f, l) end
    if P.pending then S.Print("That changes when combat ends.") end
    return true
end
-- A bar is laid out turned when it is built: that takes a /reload.
function P.AskReload(f, l)
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local q = lf.FormalizeLayerDef
        if q and (l == nil or q == l) and tostring(q.kind or ""):lower() == "bar" and P.Quarter(f, f.FormalizeDef, q) ~= lf.FormalizeQ then
            S.Print("Bars turn in quarters: type /reload to see it turned.")
            return true
        end
    end
end
-- Everything about it back to the design's.
function P.Reset(f, l)
    local t = FormalizeDB.parts and FormalizeDB.parts[f.FormalizeKey]
    if t then
        t[P.Id(f, l)] = nil
        if next(t) == nil then FormalizeDB.parts[f.FormalizeKey] = nil end
    end
    Each(f, l, function(lf, g) P.Apply(lf, g) end)
end
-- Gives every other part of the same kind in the designs in use these settings (not its place). Returns how many.
function P.CopyToAlike(f, l)
    local kind, n = P.Kind(l), 0
    local from = P.Of(f, l) or {}
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, p in ipairs(layout.parents or {}) do
                local g
                for _, h in ipairs(layout.frames or {}) do if h.FormalizeDef == p then g = h break end end
                for _, q in ipairs(g and type(p.layers) == "table" and p.layers or {}) do
                    if q ~= l and P.Listed(q) and P.Kind(q) == kind and not P.Fixed(g, "copy") then
                        local was = P.Of(g, q) or {}
                        for k in pairs(was) do if k ~= "x" and k ~= "y" and from[k] == nil then Write(g, q, k, nil) end end
                        for k, v in pairs(from) do
                            -- (a text's wording names its unit, so it stays its own)
                            if k ~= "x" and k ~= "y" and k ~= "format" and not P.Fixed(g, k) then Write(g, q, k, v) end
                        end
                        Each(g, q, function(lf, h) P.Apply(lf, h) end)
                        n = n + 1
                    end
                end
            end
        end
    end
    return n
end

---------------------------------------------------------------------------
-- The settings of one Component (rows for Tabs.lua)
---------------------------------------------------------------------------
local TURNS = { shape = true, portrait = true, elite = true, casticon = true, text = true, pvpicon = true }
P.STRETCHES = { shape = true, portrait = true, elite = true, casticon = true, text = true, bar = true }
function P.CanTurn(l)
    return TURNS[tostring(l.kind or "shape"):lower()] == true and not l.model
end

-- What a text can say: the ways its value can be written.
local FORMATS = {
    health = { { "Percent", "{%s.percent}" }, { "Current", "{%s.current}" }, { "Current / full", "{%s.current} / {%s.max}" },
        { "Current and percent", "{%s.current}  {%s.percent}" }, { "Missing", "{%s.deficit}" } },
    power = { { "Percent", "{%s.percent}" }, { "Current", "{%s.current}" }, { "Current / full", "{%s.current} / {%s.max}" },
        { "Current and percent", "{%s.current}  {%s.percent}" } },
    xp = { { "Percent", "{%s.percent}" }, { "Current / full", "{%s}" }, { "All of it", "{%s.full}" } },
    cast = { { "Spell", "{%s}" }, { "Time", "{%s.time}" }, { "Spell and time", "{%s}  {%s.time}" }, { "Percent", "{%s.percent}" } },
}

function P.Items(f, lf)
    local l = lf.FormalizeLayerDef
    local base = tostring(l.kind or "shape"):lower()
    local kind = P.Kind(l)
    local what = kind:match("%.(%a+)$")
    local out = {}
    local function own() return P.Of(f, l) or {} end
    local function head(t) out[#out + 1] = { kind = "heading", label = t } end
    -- a value of this part; start = what it is without a change
    local function add(row, field, start)
        row.get = row.get or function()
            local v = own()[field]
            if v == nil then return start end
            return v
        end
        row.set = row.set or function(v)
            if v == start then v = nil end
            return P.Set(f, l, field, v)
        end
        row.changed = function() return own()[field] ~= nil end
        row.reset = function() return P.Set(f, l, field, nil) end
        row.lock = function() return P.Fixed(f, field) end
        out[#out + 1] = row
        return row
    end
    -- a general setting, for this part only: until it is changed here it follows the general one
    local function general(key, label, start)
        local d = S.Config.Def(key)
        if not d then return end
        add({ kind = d.kind, label = label or d.label, min = d.min, max = d.max, step = d.step, choices = d.choices, percent = d.format == "percent",
            get = function()
                local v = own()[key]
                if v ~= nil then return v end
                if start ~= nil and not R.SettingChosen(key) then return start end
                return S.Config.Get(key)
            end,
            set = function(v) return P.Set(f, l, key, v) end }, key)
    end

    head("Place and look")
    add({ kind = "bool", label = "Show", get = function() return not own().off end, set = function(v) return P.Set(f, l, "off", not v and true or nil) end }, "off")
    add({ kind = "number", label = "Move right (left: less than 0)", min = -500, max = 500, step = 1, unit = "px" }, "x", 0)
    add({ kind = "number", label = "Move down (up: less than 0)", min = -500, max = 500, step = 1, unit = "px" }, "y", 0)
    add({ kind = "number", label = "Size", min = 0.25, max = 3, step = 0.01, percent = true }, "s", 1)
    if P.STRETCHES[base] then
        add({ kind = "number", label = "Width", min = 0.25, max = 3, step = 0.01, percent = true }, "w", 1)
        add({ kind = "number", label = "Height", min = 0.25, max = 3, step = 0.01, percent = true }, "h", 1)
    end
    if P.CanTurn(l) then add({ kind = "number", label = "Rotation", min = -180, max = 180, step = 1, unit = "°" }, "r", 0)
    elseif base == "bar" then add({ kind = "number", label = "Rotation (in quarters, after a /reload)", min = -180, max = 180, step = 90, unit = "°" }, "r", 0) end
    add({ kind = "number", label = "Opacity", min = 0, max = 1, step = 0.01, percent = true }, "a", 1)
    add({ kind = "number", label = "Layer (more: in front, less than 0: behind)", min = -20, max = 20, step = 1 }, "layer", 0)

    if base == "bar" then
        local w, bound = lf.FormalizeBar or {}, lf.FormalizeBound or {}
        head(P.NAMES[kind] or "Bar")
        local modes = { { value = "design", label = what == "health" and "By health left" or what == "power" and "By resource type" or "The design's" } }
        if what == "health" or what == "power" then modes[#modes + 1] = { value = "plain", label = "The design's colour" } end
        if what == "health" or what == "cast" or what == "power" then modes[#modes + 1] = { value = "class", label = "Class colour" } end
        modes[#modes + 1] = { value = "custom", label = "My own colour" }
        add({ kind = "choice", label = "Colour", choices = modes }, "color", "design")
        if own().color == "custom" then add({ kind = "color", label = "My own colour" }, "hex", "#FFFFFF") end
        if w.bgArt then
            add({ kind = "number", label = "Empty part: opacity", min = 0, max = 1, step = 0.01, percent = true }, "back",
                R.Setting("unitframes.emptybehind", true) == false and tostring(l.source or ""):match("^uf%.") and 0 or 1)
        end
        if what == "health" then
            if w.heal or w.healS then general("unitframes.incomingheal") end
            if w.absorb or w.absorbS then general("unitframes.shield") end
            for _, x in ipairs(type(l.fx) == "table" and l.fx or {}) do   -- its flash grows as health falls
                if x.follow == "health" then
                    general("unitframes.flash.from", nil, (tonumber(x.from) or 1) * 100)
                    general("unitframes.flash.full", nil, (tonumber(x.full) or 0.2) * 100)
                    break
                end
            end
            if bound.fx and bound.fx.lowGlow then
                general("unitframes.lowglow", "Glows at or below this health (%, 0 = never)", tonumber(bound.fx.lowGlow))
                if bound.unit == "player" then general("unitframes.lowsound") end
            end
        elseif what == "cast" then
            if bound.lagOn then general("castbar.lag") end
            if w.spark then general("castbar.spark") end
        elseif what == "xp" then
            if w.rested or w.restedS then general("xp.rested") end
            for _, t in ipairs(R.ticks) do
                if t.lf == lf then general("xp.segments", nil, t.l.segments == nil or (tonumber(t.l.segments) or 0) > 0) break end
            end
        elseif what == "threat" and bound.fx and bound.fx.threatGlow then
            general("threat.aggroglow", "Glows when you have aggro")
        end
    elseif base == "text" then
        head(P.NAMES[kind] or "Text")
        local list = {}
        for i, e in ipairs(A.FONTS) do list[i] = { value = e[1] or "design", label = e[2] } end
        add({ kind = "choice", label = "Font", choices = list }, "font", "design")
        add({ kind = "number", label = "Text size", min = 0.5, max = 3, step = 0.05, percent = true }, "size", 1)
        add({ kind = "color", label = "Text colour" }, "hex")
        add({ kind = "choice", label = "Outline", choices = { { value = "design", label = "The design's" }, { value = "", label = "None" },
            { value = "OUTLINE", label = "Thin" }, { value = "THICKOUTLINE", label = "Thick" } } }, "outline", "design")
        add({ kind = "choice", label = "Lined up", choices = { { value = "design", label = "The design's" }, { value = "LEFT", label = "Left" },
            { value = "CENTER", label = "Middle" }, { value = "RIGHT", label = "Right" } } }, "align", "design")
        if what == "name" then
            general("names.format", nil, l.nameFormat and l.nameFormat ~= "setting" and l.nameFormat or nil)
            if not own().hex then general("unitframes.classcolors", "In class colour") end
        end
        if not l.bind and tostring(l.text or "") ~= "" then
            local token = tostring(l.text):match("{(uf%.%w+%.%a+)")
            if FORMATS[what or ""] and token then
                local ways = { { value = "design", label = "The design's" } }
                for _, e in ipairs(FORMATS[what]) do ways[#ways + 1] = { value = e[2]:gsub("%%s", (token:gsub("%%", "%%%%"))), label = e[1] } end
                add({ kind = "choice", label = "Shows", choices = ways, other = "My own text" }, "format", "design")
            end
            add({ kind = "text", label = "Its text ({...} = a live value)",
                get = function() return own().format or l.text end,
                set = function(v) return P.Set(f, l, "format", v ~= l.text and v ~= "" and v or nil) end }, "format")
        end
    elseif base == "shape" then
        head("Shape")
        add({ kind = "color", label = "Colour" }, "hex")
    end

    local el = S.Homes and S.Homes.Element(S.Homes.ElementOfKind(kind))
    if el and #S.Homes.ElementKeys(el.id) > 0 then
        head("Every " .. (P.NAMES[kind] or "part of this kind"):lower())
        out[#out + 1] = { kind = "action", label = "What is the same for all of them", button = el.label, run = function() S.Settings.OpenTab(el.id, f.FormalizeKey) end }
    end

    head("This component")
    local alike = -1
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, p in ipairs(layout.parents or {}) do
                for _, q in ipairs(not p.settings and type(p.layers) == "table" and p.layers or {}) do
                    if P.Listed(q) and P.Kind(q) == kind then alike = alike + 1 end
                end
            end
        end
    end
    if alike > 0 then
        out[#out + 1] = { kind = "action", label = "Same settings for the other " .. alike .. " (not their place)", button = "Copy", run = function()
            S.Print("Copied to " .. P.CopyToAlike(f, l) .. ".")
        end }
    end
    out[#out + 1] = { kind = "action", label = "Everything back to the design's", button = "Reset all", run = function() P.Reset(f, l) end }
    return out
end
