-- Formalize: where every general setting lives in the settings window, so each is in one place and
-- only there when the designs in use have what it changes:
--   the Components tab   on the parts of its kind (chat settings on the chat, bag settings on the bags)
--   the Widgets tab      on the Widgets of its kind (party settings on the party frames)
--   the UI tab           everything about the whole UI and the game, and what has no part of its own
local S = Formalize
local H = {}
S.Homes = H
local C = S.Config

-- A setting for one part only (Parts.lua offers it there): not listed as a general one as well.
H.OWN = { ["unitframes.flash.from"] = true, ["unitframes.flash.full"] = true, ["unitframes.incomingheal"] = true, ["unitframes.shield"] = true, ["unitframes.lowglow"] = true, ["unitframes.lowsound"] = true,
    ["unitframes.healthgradient"] = true, ["unitframes.powercolor"] = true, ["unitframes.emptybehind"] = true, ["unitframes.classcolors"] = true,
    ["names.format"] = true, ["castbar.lag"] = true, ["castbar.spark"] = true, ["xp.rested"] = true, ["xp.segments"] = true, ["threat.aggroglow"] = true }

-- kind of Component -> its settings ("chat.*" = every setting that starts so)
H.KINDS = {
    ["bar.cast"] = { "castbar.grow", "castbar.lagqueue" },
    actionbar = { "actionbars.*" },
    aura = { "buffs.*", "auras.*" },
    chat = { "chat.*" },
    questlist = { "quest.*" },
    meter = { "meter.*" },
    micromenu = { "micromenu.*" },
    bagitems = { "bags.*" },
    minimap = { "minimap.*", "fps.counter" },
    map = { "map.*", "nav.mapxy" },
    cooldowns = { "cooldowns.*" },
    threatmeter = { "threat.mode" },
    nameplate = { "nameplates.*" },
}
-- kind of Widget -> its settings
H.WIDGETS = {
    unit = { "unitframes.tooltip", "unitframes.combatflash" },
    party = { "group.range", "group.los" },
    raid = { "raid.when" },
    threat = { "threat.show" },
}
-- shown on the UI tab when the design has such a part: the one switch for all of them
-- always there, whatever is in use
H.ALWAYS = { ["actionbars.activation"] = true, ["actionbars.mouseclick"] = true }
H.SWITCHES = { ["unitframes.portraits"] = "portrait", ["unitframes.elite"] = "elite", ["castbar.icon"] = "casticon", ["xp.text"] = "text.xp",
    ["unitframes.guild"] = "text.guild" }
-- drawn by Formalize only while the design has none of its own
H.INSTEAD = { ["status.native"] = "status", ["fct.native"] = "floattext", ["swing.native"] = "swing", ["totem.native"] = "totems",
    ["durability.native"] = "durability", ["durability.always"] = "durability", ["craft.native"] = "profbar", ["flight.native"] = "leaveflight" }
-- settings of drawn parts alone: without such a part they change nothing, so they aren't shown
H.DRAWN = { ["threat.mode"] = true, ["castbar.grow"] = true, ["raid.when"] = true, ["threat.show"] = true, ["unitframes.combatflash"] = true, ["unitframes.tooltip"] = true }
for _, k in ipairs({ "actionbars", "buffs", "auras", "meter", "micromenu", "nameplates", "quest" }) do H.DRAWN[k .. ".*"] = true end

local function Match(key, list)
    for _, k in ipairs(list) do
        if k == key or (k:sub(-1) == "*" and key:sub(1, #k - 1) == k:sub(1, -2)) then return true end
    end
    return false
end

function H.WidgetKinds(p)
    local out = {}
    if p.offscreen or type(p.skin) == "table" then return out end
    if p.unit or p.group then out.unit = true end
    if p.group == "party" or p.group == "raid" then out.party = true end
    if p.group == "raid" then out.raid = true end
    if tostring(p.type or ""):lower() == "threat meter" then out.threat = true end
    return out
end

-- What the designs in use have: { [kind of Component] = true, ["widget:unit"] = true, ... }.
function H.Has()
    local has = {}
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, p in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
                if not p.disabled then
                    for k in pairs(H.WidgetKinds(p)) do has["widget:" .. k] = true end
                    for _, l in ipairs(not p.settings and type(p.layers) == "table" and p.layers or {}) do
                        if S.Parts.Listed(l) then
                            has[S.Parts.Kind(l)] = true
                            local src = tostring(l.source or "")
                            if src:match("^swing") then has.swing = true end
                        end
                    end
                end
            end
        end
    end
    return has
end

function H.OfKind(kind)
    local out = {}
    for _, key in ipairs(H.KINDS[kind] and C.Keys() or {}) do if not H.ALWAYS[key] and Match(key, H.KINDS[kind]) then out[#out + 1] = key end end
    return out
end
function H.OfWidget(p)
    local out, kinds = {}, H.WidgetKinds(p)
    for _, key in ipairs(C.Keys()) do
        for k in pairs(kinds) do if Match(key, H.WIDGETS[k]) then out[#out + 1] = key break end end
    end
    return out
end

-- Which tab a setting is on now: "components", "widgets", "ui", or nil when nothing in use has it.
function H.TabOf(key, has)
    has = has or H.Has()
    local d = C.Def(key)
    if not d then return nil end
    if d.uiLayout then return S.IsActive(d.uiLayout) and "ui" or nil end
    if H.OWN[key] then return nil end
    if H.ALWAYS[key] then return "ui" end
    if H.SWITCHES[key] then return has[H.SWITCHES[key]] and "ui" or nil end
    if H.INSTEAD[key] then return not has[H.INSTEAD[key]] and "ui" or nil end
    for kind, list in pairs(H.KINDS) do
        if Match(key, list) then
            if has[kind] then return "components" end
            for _, k in ipairs(list) do if H.DRAWN[k] and Match(key, { k }) then return nil end end
        end
    end
    for kind, list in pairs(H.WIDGETS) do
        if Match(key, list) then
            if has["widget:" .. kind] then return "widgets" end
            if H.DRAWN[key] then return nil end
        end
    end
    return "ui"
end

-- A row for a general setting.
function H.Item(key)
    local d = C.Def(key)
    return { kind = d.kind, key = key, label = d.label, min = d.min, max = d.max, step = d.step, choices = d.choices, percent = d.format == "percent",
        get = function() return C.Get(key) end, set = function(v) return C.Set(key, v) end,
        changed = function() return C.Changed(key) end, reset = function() C.Reset({ key }) end, lock = function() return C.Locked(key) end }
end

---------------------------------------------------------------------------
-- The UI tab
---------------------------------------------------------------------------
local TITLES = { actionbars = "Key Action", general = "The whole UI", colors = "The whole UI", motion = "The whole UI", perf = "The whole UI", fade = "Parts that fade out of combat",
    tooltip = "Tooltips", quests = "Quests", quest = "Quests", merchant = "Merchants", nav = "Finding your way", map = "Maps", minimap = "Maps", fps = "Maps",
    social = "Social", errors = "Error messages", chat = "Chat", bags = "Bags", group = "Party and raid frames of Formalize", raid = "Party and raid frames of Formalize",
    cooldowns = "Cooldowns", castbar = "Casting", containers = "Bags", proclaim = "Procs" }
local ORDER = { "Key Action", "The whole UI", "Parts shown", "Parts that fade out of combat", "Drawn by Formalize when the design has none", "Casting", "Procs", "Cooldowns",
    "Party and raid frames of Formalize", "Chat", "Bags", "Maps", "Finding your way", "Quests", "Tooltips", "Merchants", "Social", "Error messages" }

function H.UiItems()
    local out, has = {}, H.Has()
    local function head(t) out[#out + 1] = { kind = "heading", label = t } end
    head("Designs")
    out[#out + 1] = { kind = "action", label = "Designs in use", button = "Change...", run = function() if S.Designs and S.Designs.ShowChooser then S.Designs.ShowChooser() end end }
    out[#out + 1] = { kind = "action", label = "Move the Widgets with the mouse", button = S.unlocked and "Lock" or "Unlock", run = function() S.Render.SetUnlocked(not S.unlocked) end }
    local groups = {}
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            local first = true
            for _, key in ipairs(C.Keys()) do
                local d = C.Def(key)
                if d.uiLayout == layout and not (d.shown and not d.shown()) then
                    if first then head(S.UiTab.Title(layout)); first = false end
                    out[#out + 1] = H.Item(key)
                end
            end
        end
    end
    for _, key in ipairs(C.Keys()) do
        local d = C.Def(key)
        if not d.uiLayout and H.TabOf(key, has) == "ui" then
            local t = H.SWITCHES[key] and "Parts shown" or H.INSTEAD[key] and "Drawn by Formalize when the design has none"
                or TITLES[key:match("^([^%.]+)")] or d.sectionTitle or "Other"
            if not groups[t] then groups[t] = {}; groups[#groups + 1] = t end
            table.insert(groups[t], H.Item(key))
        end
    end
    local done = {}
    local function put(t)
        if done[t] or not groups[t] then return end
        done[t] = true
        head(t)
        for _, i in ipairs(groups[t]) do out[#out + 1] = i end
    end
    for _, t in ipairs(ORDER) do put(t) end
    for _, t in ipairs(groups) do put(t) end
    for _, i in ipairs(S.BlizzardSettings and S.BlizzardSettings.Items() or {}) do out[#out + 1] = i end
    return out
end

---------------------------------------------------------------------------
-- The Widgets tab: one Widget or Window
---------------------------------------------------------------------------
function H.WidgetItems(f)
    local R, A, P = S.Render, S.Adjust, S.Parts
    local p, key = f.FormalizeDef, f.FormalizeKey
    local out = {}
    local function head(t) out[#out + 1] = { kind = "heading", label = t } end
    local skin = f.FormalizeSkin
    head("Place and look")
    local e = { kind = "parent", key = key, def = p, offscreen = p.offscreen == true and not skin }
    out[#out + 1] = { kind = "bool", label = e.offscreen and "Open" or skin and "Use this look for the window" or "Show",
        get = function() return not S.Settings.GetHidden(e) end, set = function(v) S.Settings.SetHidden(e, not v) return true end,
        changed = function() return false end }
    if skin then return out end
    local function off() return FormalizeDB.offsets and FormalizeDB.offsets[R.OffsetKey(f)] or { 0, 0 } end
    if p.movable ~= false then
        for i, label in ipairs({ "Move right (left: less than 0)", "Move down (up: less than 0)" }) do
            out[#out + 1] = { kind = "number", label = label, min = -2000, max = 2000, step = 1, unit = "px", get = function() return off()[i] or 0 end,
                set = function(v)
                    if InCombatLockdown() then S.Print("You can't move frames in combat.") return false end
                    local at = off()
                    R.SetOffset(f, i == 1 and v or at[1] or 0, i == 2 and v or at[2] or 0)
                    return true
                end,
                changed = function() return (off()[i] or 0) ~= 0 end,
                reset = function() local at = off(); R.SetOffset(f, i == 1 and 0 or at[1] or 0, i == 2 and 0 or at[2] or 0) end }
        end
    end
    local function field(row, name, start)
        row.get = row.get or function() local v = A.Value(f, name); if v == nil then return start end return v end
        row.set = row.set or function(v) if v == start then v = nil end return A.Set(f, name, v) end
        row.changed = function() return A.Value(f, name) ~= nil end
        row.reset = function() return A.Set(f, name, nil) end
        row.lock = function() return A.Fixed(f, name) end
        out[#out + 1] = row
    end
    field({ kind = "number", label = "Size", min = 0.5, max = 2, step = 0.01, percent = true }, "size", 1)
    -- (a Widget turns only when every part of it can)
    local turns, stretches, bars, texts, shapes = true, true, false, false, false
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        if P.Listed(l) then
            local k = tostring(l.kind or "shape"):lower()
            if k == "bar" then bars = true elseif not P.CanTurn(l) then turns = false end
            if not P.STRETCHES[k] then stretches = false end
            if k == "text" then texts = true elseif k == "shape" then shapes = true end
        end
    end
    if stretches and (texts or shapes or bars) then
        field({ kind = "number", label = "Width", min = 0.5, max = 2, step = 0.01, percent = true }, "wide", 1)
        field({ kind = "number", label = "Height", min = 0.5, max = 2, step = 0.01, percent = true }, "high", 1)
    end
    if turns and (texts or shapes or bars) then
        field({ kind = "number", label = bars and "Rotation (in quarters: it has bars; after a /reload)" or "Rotation", min = -180, max = 180,
            step = bars and 90 or 1, unit = "°" }, "turn", 0)
    end
    field({ kind = "number", label = "Opacity", min = 0.05, max = 1, step = 0.01, percent = true }, "alpha", tonumber(p.alpha) or 1)
    if e.offscreen or p.settings then
        -- a Window opens on top and only when asked for: no stacking, no conditions
    else
        field({ kind = "number", label = "Stack level (0 = none, 1 = on top)", min = 0, max = 20, step = 1 }, "stack", tonumber(p.stack) or 0)
        local list = {}
        for i, s in ipairs(A.SHOWN) do list[i] = { value = s[1], label = s[2] } end
        field({ kind = "choice", label = "Shown", choices = list }, "showWhen", A.DesignShowWhen(f))
        if S.Fade then
            out[#out + 1] = { kind = "bool", label = "Fades out of combat", get = function() return S.Fade.IsChosen(key) end,
                set = function(v) S.Fade.Set(key, v) return true end, changed = function() return S.Fade.IsChosen(key) end, reset = function() S.Fade.Set(key, false) end }
        end
    end
    if texts then
        head("All its texts")
        local list = {}
        for i, q in ipairs(A.FONTS) do list[i] = { value = q[1] or "design", label = q[2] } end
        field({ kind = "choice", label = "Font", choices = list }, "font", "design")
        field({ kind = "number", label = "Text size", min = 0.5, max = 2, step = 0.05, percent = true }, "textScale", 1)
        field({ kind = "color", label = "Text colour" }, "textColor")
    end
    if shapes then
        head("All its shapes")
        field({ kind = "color", label = "Colour" }, "tint")
    end
    local keys = H.OfWidget(p)
    if #keys > 0 then head((p.group == "party" or p.group == "raid") and "Party and raid frames" or "Every Widget of this kind") end
    for _, k in ipairs(keys) do out[#out + 1] = H.Item(k) end
    head(p.offscreen and "This window" or "This widget")
    out[#out + 1] = { kind = "action", label = "Everything back to the design's", button = "Reset all", run = function()
        if InCombatLockdown() then S.Print("You can't do that in combat.") return end
        R.SetOffset(f, nil)
        A.ResetFrame(f)
        if S.Fade then S.Fade.Set(key, false) end
        for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do P.Reset(f, l) end
    end }
    return out
end

-- The Widgets and Windows in use: { { f, name, layout, off } }, in design order.
function H.Widgets()
    local out, seen = {}, {}
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, f in ipairs(layout.frames or {}) do
                local p = f.FormalizeDef
                if not seen[f.FormalizeKey] and not f.FormalizeSettings and not p.FormalizeSuppressed and not f.FormalizePartyCell then
                    seen[f.FormalizeKey] = true
                    out[#out + 1] = { f = f, name = tostring(p.name or p.id) .. (f.FormalizeSkin and " (skin)" or ""), layout = layout }
                end
            end
        end
    end
    return out
end
-- The Components of one Widget: { { lf, name, kind } }, working parts and texts before plain shapes.
function H.Components(f)
    local out, shapes = {}, {}
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        if S.Parts.Listed(l) then
            local e = { lf = lf, name = tostring(l.name or l.id or "Part"), kind = S.Parts.KindName(l) }
            if S.Parts.Kind(l) == "shape" then shapes[#shapes + 1] = e else out[#out + 1] = e end
        end
    end
    for _, e in ipairs(shapes) do out[#out + 1] = e end
    return out
end
