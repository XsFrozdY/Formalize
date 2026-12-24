-- Formalize: inspect shows talents (checklist 4.23). Native: works without any design.
-- When you inspect someone, their talents show on the inspect window: "Talents  31 / 20 / 0
-- (Arms)" on clients with talent trees, "Specialization: Arms" on clients with specs. The result
-- is kept per player for this session, so their tooltip shows it too when you hover them later.
local S = Formalize
local I = {}
S.Inspect = I

I.cache = {}   -- guid -> "31 / 20 / 0 (Arms)" or "Arms"

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f = pcall(fn, ...)
    if ok then return a, b, c, d, e, f end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end

-- The inspected unit's talents as text, or nil.
function I.Read(unit)
    unit = unit or "target"
    if GetInspectSpecialization then
        local id = Call(GetInspectSpecialization, unit)
        if tonumber(id) and id > 0 and GetSpecializationInfoByID then
            local _, name = Call(GetSpecializationInfoByID, id)
            if name then return name end
        end
    end
    if GetNumTalentTabs and GetTalentTabInfo then
        local tabs, best, bestName = {}, -1, nil
        for t = 1, (tonumber(Call(GetNumTalentTabs, true)) or 3) do
            -- (older clients: name, icon, points; later ones: id, name, description, icon, points)
            local a, b, c, d, e = Call(GetTalentTabInfo, t, true)
            local name, points
            if type(c) == "number" then name, points = a, c
            elseif type(e) == "number" then name, points = b, e
            elseif type(d) == "number" then name, points = b, d end
            points = tonumber(points) or 0
            tabs[#tabs + 1] = points
            if points > best then best, bestName = points, name end
        end
        local total = 0
        for _, p in ipairs(tabs) do total = total + p end
        if #tabs > 0 and total > 0 then
            return table.concat(tabs, " / ") .. (bestName and (" (" .. bestName .. ")") or "")
        end
    end
end

-- the line on the inspect window
local line
local function Line()
    if line or not InspectFrame then return line end
    line = InspectFrame:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    line:SetPoint("TOP", InspectFrame, "TOP", 0, -52)
    return line
end

function I.OnReady(guid)
    local unit = (InspectFrame and InspectFrame.unit) or "target"
    if guid and Call(UnitGUID, unit) ~= guid then
        if Call(UnitGUID, "mouseover") == guid then unit = "mouseover" else return nil end
    end
    local text = I.Read(unit)
    if not text then return nil end
    if guid and not IsSecret(guid) then I.cache[guid] = text end
    local l = Line()
    if l then
        l:SetText((GetInspectSpecialization and not text:find("/", 1, true)) and ("Specialization: " .. text) or ("Talents  " .. text))
        l:Show()
    end
    I.last = text
    return text
end

-- the tooltip of a player you inspected this session
function I.OnUnitTip(tip)
    if not tip or not tip.GetUnit then return end
    local _, unit = tip:GetUnit()
    if not unit or not Call(UnitIsPlayer, unit) then return end
    local guid = Call(UnitGUID, unit)
    if not guid or IsSecret(guid) then return end
    local text = I.cache[guid]
    if text then
        tip:AddLine("Talents: " .. text, 0.6, 0.8, 1)
        if tip.Show then tip:Show() end
        return text
    end
end
if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Unit, function(tip) pcall(I.OnUnitTip, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    GameTooltip:HookScript("OnTooltipSetUnit", function(tip) pcall(I.OnUnitTip, tip) end)
end

local ev = CreateFrame("Frame")
pcall(ev.RegisterEvent, ev, "INSPECT_READY")
pcall(ev.RegisterEvent, ev, "INSPECT_TALENT_READY")   -- (older clients)
ev:SetScript("OnEvent", function(_, e, guid) pcall(I.OnReady, e == "INSPECT_READY" and guid or nil) end)
