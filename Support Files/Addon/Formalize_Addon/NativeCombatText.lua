-- Formalize: native floating combat text (checklist 4.3, U1 5.11). Works without any design:
-- damage taken (red, "-1234") and incoming heals (green, "+567") rise and fade beside your
-- character. A design's own Floating combat text element (ExtrasCombat.lua, kind "floattext")
-- takes over when there is one, and the game's own combat text (CVar enableFloatingCombatText)
-- is never doubled: while it is on, this stays off.
-- An amount the game keeps secret is shown through the font string's own formatting, never
-- read or compared.
--   fct.native  (bool, def true)
local S = Formalize
local F = {}
S.NativeCombatText = F
local C = S.Config

if C then
    C.Define("fct.native", { kind = "bool", default = true, label = "Floating combat text (damage taken and heals) when the design has none",
        section = "general", combat = true })
end

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Now() return (GetTime and GetTime()) or 0 end
local MAX, LIFE = 12, 1.5

function F.DesignHasOne()
    local X = S.Extras
    for _, e in ipairs(X and X.built or {}) do
        if e.kind == "floattext" and not e.preview and not (e.lf and e.lf.FormalizeDisabled)
            and (not e.layout or not S.IsActive or S.IsActive(e.layout)) then
            return true
        end
    end
    return false
end

function F.GameShowsIt()
    if C_CVar and C_CVar.GetCVarBool then
        local ok, on = pcall(C_CVar.GetCVarBool, "enableFloatingCombatText")
        if ok and on then return true end
    elseif GetCVarBool then
        local ok, on = pcall(GetCVarBool, "enableFloatingCombatText")
        if ok and on then return true end
    end
    return false
end

function F.Wanted()
    if C and C.Get("fct.native") == false then return false end
    return not F.DesignHasOne() and not F.GameShowsIt()
end

local host = CreateFrame("Frame", nil, UIParent)
host:SetSize(160, 200)
host:SetPoint("BOTTOM", UIParent, "CENTER", 140, 0)
host:SetFrameStrata("MEDIUM")
local pool, live = {}, {}
F.live = live

local function Take()
    local fs = table.remove(pool)
    if not fs then
        fs = host:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
        fs:SetShadowOffset(1, -1)
    end
    return fs
end

host:SetScript("OnUpdate", function()
    if #live == 0 then return end
    local now = Now()
    for i = #live, 1, -1 do
        local t = live[i]
        local age = now - t.born
        if age > LIFE then
            t.fs:Hide(); table.remove(live, i); pool[#pool + 1] = t.fs
        else
            t.fs:ClearAllPoints()
            t.fs:SetPoint("BOTTOM", host, "BOTTOM", t.x, age / LIFE * 160)
            t.fs:SetAlpha(1 - math.max(0, age - 0.9) / 0.6)
        end
    end
end)

-- One number: heal = true for incoming healing.
function F.Show(amount, heal)
    if not F.Wanted() then return false end
    if not IsSecret(amount) then
        amount = tonumber(amount)
        if not amount or amount <= 0 then return false end
    end
    if #live >= MAX then
        local old = table.remove(live, 1)
        old.fs:Hide(); pool[#pool + 1] = old.fs
    end
    local fs = Take()
    local ok = pcall(fs.SetFormattedText, fs, heal and "+%s" or "-%s", amount)
    if not ok then fs:SetText(heal and "+" or "-") end
    if heal then fs:SetTextColor(0.3, 1, 0.35) else fs:SetTextColor(1, 0.3, 0.25) end
    fs:SetAlpha(1)
    fs:Show()
    live[#live + 1] = { fs = fs, born = Now(), x = (math.random() - 0.5) * 80 }
    F.last = { heal = heal and true or false }
    return true
end

local ev = CreateFrame("Frame")
if ev.RegisterUnitEvent then pcall(ev.RegisterUnitEvent, ev, "UNIT_COMBAT", "player") else pcall(ev.RegisterEvent, ev, "UNIT_COMBAT") end
ev:SetScript("OnEvent", function(_, event, unit, action, _, amount)
    if event ~= "UNIT_COMBAT" or unit ~= "player" then return end
    if IsSecret(action) then return end
    if action == "HEAL" then pcall(F.Show, amount, true)
    elseif action == "WOUND" then pcall(F.Show, amount, false) end
end)
