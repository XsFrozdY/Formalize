-- Formalize: name plates (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

-- Each name plate gets the design's look: a copy of the shape, a health fill coloured by health
-- and the name. Blizzard's own plate is only faded (alpha 0), never removed.
-- Name plates: name and / or bar (setting nameplates.show), players in their class colour and
-- others by how they stand to you (nameplates.classcolor; off: the health colours).
if S.Config then
    S.Config.Define("nameplates.show", { kind = "choice", default = "both", label = "Name plates show", section = "unitframes", combat = true,
        choices = { { value = "both", label = "Name and bar" }, { value = "name", label = "Name only" }, { value = "bar", label = "Bar only" } } })
    S.Config.Define("nameplates.namesize", { kind = "number", default = 1, min = 0.5, max = 3, step = 0.05, format = "percent", label = "Size of the names", section = "unitframes", combat = true })
    S.Config.Define("nameplates.barsize", { kind = "number", default = 1, min = 0.5, max = 3, step = 0.05, format = "percent", label = "Size of the bars", section = "unitframes", combat = true })
    S.Config.Define("nameplates.classcolor", { kind = "bool", default = true, label = "Name plates in class colours", section = "unitframes", combat = true })
end
local REACTION = { { 0.85, 0.2, 0.2 }, { 0.85, 0.2, 0.2 }, { 0.9, 0.45, 0.15 }, { 0.95, 0.85, 0.2 }, { 0.3, 0.8, 0.3 }, { 0.3, 0.8, 0.3 }, { 0.3, 0.8, 0.3 }, { 0.3, 0.8, 0.3 } }
-- the colour of a plate's unit: class (players) or reaction, nil = use the health colours
function X.PlateColor(unit)
    if X.Is(UnitIsTapDenied, unit) then return 0.55, 0.55, 0.55 end   -- (someone else's kill: grey, whatever the setting)
    if S.Config and S.Config.Get("nameplates.classcolor") == false then return nil end
    local hidden = S.Bindings.IsSecret
    if X.Is(UnitIsPlayer, unit) then
        local _, class = Call(UnitClass, unit)
        if hidden(class) then   -- (kept secret: the game itself looks up the colour)
            local c = C_ClassColor and Call(C_ClassColor.GetClassColor, class)
            if type(c) == "table" and c.GetRGB then return c:GetRGB() end
            return nil
        end
        if type(class) == "string" then
            local c = type(RAID_CLASS_COLORS) == "table" and RAID_CLASS_COLORS[class]
            local r, g, bl = c and c.r, c and c.g, c and c.b
            if S.Palette and S.Palette.Class then r, g, bl = S.Palette.Class(class, r, g, bl) end
            if r then return r, g, bl end
        end
        return nil
    end
    local reaction = Call(UnitReaction, unit, "player")
    if hidden(reaction) then
        local r, g, b = Call(UnitSelectionColor, unit)
        return r, g, b
    end
    local c = REACTION[tonumber(reaction) or 0]
    if c then return c[1], c[2], c[3] end
    return nil
end

-- The same colour for a name over the world: light enough to be read on anything (a class colour is made for a bar).
function X.NameColor(unit, r, g, b)
    local hidden = S.Bindings.IsSecret
    local _, class = Call(UnitClass, unit)
    local c = type(class) == "string" and not hidden(class) and type(RAID_CLASS_COLORS) == "table" and RAID_CLASS_COLORS[class]
    if c then r, g, b = c.r, c.g, c.b end
    if hidden(r) or hidden(g) or hidden(b) then return r, g, b end
    local light = 0.2126 * r + 0.7152 * g + 0.0722 * b
    if light < 0.68 then
        local k = (0.68 - light) / (1 - light)
        r, g, b = r + (1 - r) * k, g + (1 - g) * k, b + (1 - b) * k
    end
    return r, g, b
end

-- Units whose plate stays the game's: things (herbs, ore, mailboxes), plates that only carry a gauge, and yourself.
function X.PlateIsTheGames(unit)
    return X.Is(UnitIsGameObject, unit) or X.Is(UnitNameplateShowsWidgetsOnly, unit) or X.Is(UnitIsUnit, unit, "player")
end
-- What the game hangs on its plate would still take the pointer and show tooltips at opacity 0: it waits on a hidden frame.
-- The gauge of a quest and the "interact" sign stay in sight, on the plate itself.
local hold
local parked = setmetatable({}, { __mode = "k" })
local STAY = { "WidgetContainer", "SoftTargetFrame" }
local KEEP_EVENTS = { "PLAYER_TARGET_CHANGED", "PLAYER_SOFT_FRIEND_CHANGED", "PLAYER_SOFT_ENEMY_CHANGED" }
local function Movable(o)
    if type(o) ~= "table" or not o.SetParent then return false end
    if o.IsForbidden and o:IsForbidden() then return false end
    return not (o.IsProtected and Call(o.IsProtected, o) == true)
end
local function Park(plate, uf)
    if parked[uf] then return end
    if not hold then hold = CreateFrame("Frame") hold:Hide() end
    local list, stay = {}, {}
    for _, k in ipairs(STAY) do
        local o = uf[k]
        if Movable(o) then
            stay[o] = true
            list[#list + 1] = o
            pcall(o.SetParent, o, plate)
        end
    end
    for _, o in ipairs({ uf:GetChildren() }) do
        if not stay[o] and Movable(o) then
            list[#list + 1] = o
            pcall(o.SetParent, o, hold)
        end
    end
    parked[uf] = list
    -- it works for nothing now; the game signs it up again with the next unit
    if uf.UnregisterAllEvents then
        pcall(uf.UnregisterAllEvents, uf)
        for _, ev in ipairs(KEEP_EVENTS) do pcall(uf.RegisterEvent, uf, ev) end
    end
    local cast = uf.castBar
    if Movable(cast) and cast.UnregisterAllEvents then pcall(cast.UnregisterAllEvents, cast) end
end
local function Unpark(uf)
    local list = parked[uf]
    if not list then return end
    parked[uf] = nil
    for i = #list, 1, -1 do pcall(list[i].SetParent, list[i], uf) end
end

X.Define("nameplate", {
    build = function(e)
        e.lf:SetAlpha(e.preview and 1 or 0)   -- the layer itself is the model; plates get copies
        if e.preview then return end
        local looks, faded, byUnit = {}, setmetatable({}, { __mode = "k" }), {}
        -- the game's own plate out of sight; it is lit again now and then (a new unit, a target): dimmed at once
        local function Fade(plate, on, uf)
            uf = uf or plate.UnitFrame
            if type(uf) ~= "table" or (uf.IsForbidden and uf:IsForbidden()) then return end
            if on and faded[uf] == nil and hooksecurefunc then
                local busy
                pcall(hooksecurefunc, uf, "SetAlpha", function(o)
                    if busy or not faded[o] then return end
                    busy = true
                    pcall(o.SetAlpha, o, 0)
                    busy = nil
                end)
            end
            faded[uf] = on and true or false
            pcall(uf.SetAlpha, uf, on and 0 or 1)
            if on then
                Park(plate, uf)
                if type(uf.behindCameraIcon) == "table" then pcall(uf.behindCameraIcon.SetAlpha, uf.behindCameraIcon, 0) end
            else
                Unpark(uf)
            end
        end
        -- how much room a plate takes when the game stacks them: the design's size, not the hidden one's
        local function Room(plate, f, w, h)
            if not plate.SetStackingBoundsFrame then return end
            if not f.room then
                f.room = CreateFrame("Frame", nil, plate)
                f.room:SetPoint("CENTER", plate, "CENTER")
                local t = f.room:CreateTexture(nil, "BACKGROUND")
                t:SetAllPoints()
                t:SetColorTexture(0, 0, 0, 0)
                pcall(plate.SetStackingBoundsFrame, plate, f.room)
            end
            f.room:SetSize(math.max(w, 1), math.max(h, 1))
        end
        -- the plate goes back to the game, with everything that was taken off it
        local function Release(plate)
            local f = looks[plate]
            if f then
                f:Hide()
                f.top:Hide()
                f.unit = nil
                f.name:SetText("")
                f.bar:SetMinMaxValues(0, 1)
                f.bar:SetValue(1)
                if f.room then f.room:SetSize(1, 1) end
                if f.uf then   -- (the game has let go of its frame by now)
                    Fade(plate, false, f.uf)
                    f.uf = nil
                end
            end
            if plate.UnitFrame then Fade(plate, false) end
        end
        local function Look(plate)
            local f = looks[plate]
            if f then return f end
            f = CreateFrame("Frame", nil, plate)
            f:SetSize(e.w, e.h)
            f:SetPoint("CENTER", plate, "CENTER")
            f:SetFrameLevel((Num(Call(plate.GetFrameLevel, plate)) or 0) + 1)
            if e.l.svg then S.Render.BuildShape(f, e.layout, e.l) end
            f.top = CreateFrame("Frame", nil, plate)   -- (the name has a size of its own)
            f.top:SetSize(1, 1)
            f.top:SetPoint("BOTTOM", f, "TOP", 0, 1)
            -- a bar of the game: it takes the health also when that is a value nobody may read
            f.bar = CreateFrame("StatusBar", nil, f)
            f.bar:SetPoint("TOPLEFT", f, "TOPLEFT", 2, -2)
            f.bar:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -2, 2)
            f.fill = f.bar:CreateTexture(nil, "ARTWORK", nil, 2)
            f.fill:SetColorTexture(1, 1, 1, 0.85)
            f.bar:SetStatusBarTexture(f.fill)
            f.bar:SetMinMaxValues(0, 1)
            f.bar:SetValue(1)
            if S.Style and S.Style.MaskShape then S.Style.MaskShape(f.fill, f, S.Style.Kit and S.Style.Kit(e.layout)) end
            f.name = X.Text({ lf = f.top, opts = e.opts }, 10)
            f.name:SetPoint("BOTTOM", f.top, "BOTTOM", 0, 0)
            looks[plate] = f
            return f
        end
        local function Draw(unit)
            local plate = C_NamePlate and Call(C_NamePlate.GetNamePlateForUnit, unit)
            if not plate then return end
            if X.PlateIsTheGames(unit) then Release(plate) return end
            byUnit[unit] = plate
            local f = Look(plate)
            if f.uf and f.uf ~= plate.UnitFrame then Fade(plate, false, f.uf) end
            f.uf = plate.UnitFrame
            Fade(plate, true)
            local hp, hpMax = Call(UnitHealth, unit), Call(UnitHealthMax, unit)
            local cur, max = Num(hp), Num(hpMax)
            local frac = (cur and max and max > 0) and cur / max or 1
            if type(hp) == "number" and type(hpMax) == "number" and not (max and max <= 0) then
                pcall(f.bar.SetMinMaxValues, f.bar, 0, hpMax)
                pcall(f.bar.SetValue, f.bar, hp)
            else
                f.bar:SetMinMaxValues(0, 1)
                f.bar:SetValue(1)
            end
            local show = S.Config and S.Config.Get("nameplates.show") or "both"
            local barsize = tonumber(S.Config and S.Config.Get("nameplates.barsize")) or 1
            local namesize = tonumber(S.Config and S.Config.Get("nameplates.namesize")) or 1
            -- the game makes its plates smaller and bigger as it likes, with what hangs on them; a friend's keeps its size
            local player = X.Is(UnitIsPlayer, unit)
            local steady = player and not X.Is(UnitCanAttack, "player", unit)
            local world = steady and WorldFrame and Num(Call(WorldFrame.GetEffectiveScale, WorldFrame)) or 1
            for frame, size in pairs({ [f] = barsize, [f.top] = namesize }) do
                if frame.SetIgnoreParentScale then frame:SetIgnoreParentScale(steady) end
                frame:SetScale(size * (steady and world or 1))
            end
            f.top:Show()
            local ok, r, g, b = pcall(X.PlateColor, unit)
            local own = ok and type(r) == "number"   -- (a secret colour is a number too, and may be shown)
            if own then f.fill:SetVertexColor(r, g, b) else f.fill:SetVertexColor(S.Render.HealthRGB(frac)) end
            f.fill:SetShown(show ~= "name")
            f.bar:SetShown(show ~= "name")
            if f.FormalizeShape and f.FormalizeShape.SetShown then f.FormalizeShape:SetShown(show ~= "name") end
            if not pcall(f.name.SetFormattedText, f.name, S.Bindings.NameText(unit)) then f.name:SetText("") end
            if own and player then f.name:SetTextColor(X.NameColor(unit, r, g, b)) else f.name:SetTextColor(1, 1, 1) end
            f.name:SetShown(show ~= "bar")
            Room(plate, f, e.w * barsize, (show ~= "name" and e.h * barsize or 0) + (show ~= "bar" and 12 * namesize or 0))
            f.showing = show
            f.unit = unit
            f:Show()
        end
        -- one plate that can't be drawn is left out; the others stay
        local function Safe(unit)
            local ok, err = pcall(Draw, unit)
            if not ok and not e.told then
                e.told = true
                S.Debug("Name plate " .. tostring(unit) .. ": " .. tostring(err))
            end
        end
        local function All() for i = 1, 40 do if X.Is(UnitExists, "nameplate" .. i) then Safe("nameplate" .. i) end end end
        X.Listen(e, { "NAME_PLATE_UNIT_ADDED", "NAME_PLATE_UNIT_REMOVED", "UNIT_HEALTH", "UNIT_MAXHEALTH", "UNIT_FACTION", "UNIT_NAME_UPDATE", "PLAYER_ENTERING_WORLD" }, function(_, event, unit)
            if event == "PLAYER_ENTERING_WORLD" then All() return end
            if S.Bindings.IsSecret(unit) or type(unit) ~= "string" or not unit:find("^nameplate") then return end
            if event == "NAME_PLATE_UNIT_REMOVED" then
                local plate = byUnit[unit] or (C_NamePlate and Call(C_NamePlate.GetNamePlateForUnit, unit))
                byUnit[unit] = nil
                if plate then Release(plate) end
                return
            end
            Safe(unit)
        end)
        S.After(0, All)   -- (those that stood there before)
        -- a setting changed: every plate on the screen again
        e.redraw = function() for _, f in pairs(looks) do if f.unit and f:IsShown() then pcall(Draw, f.unit) end end end
        X.plates = X.plates or {}
        X.plates[#X.plates + 1] = e
    end,
})
if S.Config and S.Config.OnChange then
    for _, k in ipairs({ "nameplates.show", "nameplates.namesize", "nameplates.barsize", "nameplates.classcolor" }) do
        S.Config.OnChange(k, function() for _, e in ipairs(X.plates or {}) do e.redraw() end end)
    end
end
