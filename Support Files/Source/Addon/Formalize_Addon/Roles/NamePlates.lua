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
    if S.Config and S.Config.Get("nameplates.classcolor") == false then return nil end
    if Call(UnitIsPlayer, unit) then
        local _, class = Call(UnitClass, unit)
        if type(class) == "string" then
            local c = type(RAID_CLASS_COLORS) == "table" and RAID_CLASS_COLORS[class]
            local r, g, bl = c and c.r, c and c.g, c and c.b
            if S.Palette and S.Palette.Class then r, g, bl = S.Palette.Class(class, r, g, bl) end
            if r then return r, g, bl end
        end
        return nil
    end
    local r = Num(Call(UnitReaction, unit, "player"))
    local c = r and REACTION[r]
    if c then return c[1], c[2], c[3] end
    return nil
end

X.Define("nameplate", {
    build = function(e)
        e.lf:SetAlpha(e.preview and 1 or 0)   -- the layer itself is the model; plates get copies
        if e.preview then return end
        local looks = {}
        local function Look(plate)
            local f = looks[plate]
            if f then return f end
            f = CreateFrame("Frame", nil, plate)
            f:SetSize(e.w, e.h)
            f:SetPoint("CENTER", plate, "CENTER")
            if e.l.svg then S.Render.BuildShape(f, e.layout, e.l) end
            f.top = CreateFrame("Frame", nil, plate)   -- (the name has a size of its own)
            f.top:SetSize(1, 1)
            f.top:SetPoint("BOTTOM", f, "TOP", 0, 1)
            f.fill = f:CreateTexture(nil, "ARTWORK", nil, 2)
            f.fill:SetColorTexture(1, 1, 1, 0.85)
            f.fill:SetPoint("TOPLEFT", 2, -2)
            f.fill:SetPoint("BOTTOMLEFT", 2, 2)
            if S.Style and S.Style.MaskShape then S.Style.MaskShape(f.fill, f, S.Style.Kit and S.Style.Kit(e.layout)) end
            f.name = X.Text({ lf = f.top, opts = e.opts }, 10)
            f.name:SetPoint("BOTTOM", f.top, "BOTTOM", 0, 0)
            looks[plate] = f
            return f
        end
        local function Draw(unit)
            local plate = C_NamePlate and Call(C_NamePlate.GetNamePlateForUnit, unit)
            if not plate then return end
            local f = Look(plate)
            if plate.UnitFrame then pcall(plate.UnitFrame.SetAlpha, plate.UnitFrame, 0) end
            local cur, max = Num(Call(UnitHealth, unit)), Num(Call(UnitHealthMax, unit))
            local frac = (cur and max and max > 0) and cur / max or 1
            local show = S.Config and S.Config.Get("nameplates.show") or "both"
            f:SetScale(tonumber(S.Config and S.Config.Get("nameplates.barsize")) or 1)
            f.top:SetScale(tonumber(S.Config and S.Config.Get("nameplates.namesize")) or 1)
            f.top:Show()
            f.fill:SetWidth(math.max(1, (e.w - 4) * frac))
            local r, g, b = X.PlateColor(unit)
            if r then f.fill:SetVertexColor(r, g, b) else f.fill:SetVertexColor(S.Render.HealthRGB(frac)) end
            f.fill:SetShown(show ~= "name")
            if f.FormalizeShape and f.FormalizeShape.SetShown then f.FormalizeShape:SetShown(show ~= "name") end
            if not pcall(f.name.SetFormattedText, f.name, S.Bindings.NameText(unit)) then f.name:SetText("") end
            if r and Call(UnitIsPlayer, unit) then f.name:SetTextColor(r, g, b) else f.name:SetTextColor(1, 1, 1) end
            f.name:SetShown(show ~= "bar")
            f.showing = show
            f.unit = unit
            f:Show()
        end
        X.Listen(e, { "NAME_PLATE_UNIT_ADDED", "NAME_PLATE_UNIT_REMOVED", "UNIT_HEALTH", "UNIT_MAXHEALTH" }, function(_, event, unit)
            if type(unit) ~= "string" or not unit:find("^nameplate") then return end
            if event == "NAME_PLATE_UNIT_REMOVED" then
                local plate = C_NamePlate and Call(C_NamePlate.GetNamePlateForUnit, unit)
                if plate and looks[plate] then looks[plate]:Hide() looks[plate].top:Hide() looks[plate].unit = nil end
                if plate and plate.UnitFrame then pcall(plate.UnitFrame.SetAlpha, plate.UnitFrame, 1) end
                return
            end
            Draw(unit)
        end)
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
