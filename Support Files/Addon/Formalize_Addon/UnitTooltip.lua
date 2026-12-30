-- Formalize: hover tooltip on unit frames, with location and useful info (checklist 4.3, U1 5.4).
-- Needs: a Unit Frame Widget. Hovering a unit frame shows the game's own unit tooltip (at the
-- tooltip position chosen in the settings) plus:
--   Location   your zone and subzone; for a group member the zone from the raid roster or the
--              map they are on
--   Targeting  who they target
--   Health / power numbers, role, dead / ghost / offline, and out of range / out of sight
-- Secret values are left out. Setting: always, out of combat only, or never.
local S = Formalize
local T = {}
S.UnitTooltip = T
local C = S.Config
local R = S.Render

if C then
    C.Define("unitframes.tooltip", { kind = "choice", default = "always", label = "Unit frame tooltip", section = "unitframes", combat = true,
        choices = { { value = "always", label = "Always" }, { value = "nocombat", label = "Out of combat only" }, { value = "never", label = "Never" } } })
end
local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c, d, e, f, g = pcall(fn, ...) if ok then return a, b, c, d, e, f, g end end end
local function Secret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Plain(v) return not Secret(v) and v ~= nil end
-- what a game function says, nil when it keeps it secret (a secret value may not be compared or tested)
local function Read(fn, ...)
    local v = Call(fn, ...)
    if Secret(v) then return nil end
    return v
end

-- Where a unit is, as text (nil when unknown).
function T.Location(unit)
    if unit == "player" or Read(UnitIsUnit, unit, "player") == true then
        local zone, sub = Read(GetRealZoneText) or Read(GetZoneText), Read(GetSubZoneText)
        if Plain(zone) and zone ~= "" then return (Plain(sub) and sub ~= "" and sub ~= zone) and (sub .. ", " .. zone) or zone end
        return nil
    end
    local n = tostring(unit):match("^raid(%d+)$")
    if n and GetRaidRosterInfo then
        local zone = select(7, Call(GetRaidRosterInfo, tonumber(n)))
        if Plain(zone) and zone ~= "" then return zone end
    end
    if C_Map and C_Map.GetBestMapForUnit then
        local id = Call(C_Map.GetBestMapForUnit, unit)
        local info = Plain(id) and Call(C_Map.GetMapInfo, id) or nil
        if type(info) == "table" and Plain(info.name) then return info.name end
    end
    return nil
end

-- The extra lines for a unit: { {text, r, g, b}, ... }
function T.Lines(unit)
    local out = {}
    local function add(text, r, g, b) out[#out + 1] = { text, r or 1, g or 1, b or 1 } end
    if not Read(UnitExists, unit) then return out end
    if Read(UnitIsPlayer, unit) and Read(UnitIsConnected, unit) == false then add("Offline", 0.6, 0.6, 0.6) end
    if Read(UnitIsGhost, unit) == true then add("Ghost", 0.7, 0.7, 0.9)
    elseif Read(UnitIsDead, unit) == true then add("Dead", 0.9, 0.3, 0.3) end
    local loc = T.Location(unit)
    if loc then add("Location: " .. loc, 0.75, 0.9, 1) end
    local tname = S.Bindings.NameOf(unit .. "target")
    if Plain(tname) and tname ~= "" then add("Targeting: " .. tname, 1, 0.85, 0.5) end
    local hp, hpMax = Call(UnitHealth, unit), Call(UnitHealthMax, unit)
    if Plain(hp) and Plain(hpMax) and tonumber(hpMax) and hpMax > 0 then
        add(("Health: %d / %d (%d%%)"):format(hp, hpMax, math.floor(hp / hpMax * 100 + 0.5)), 0.5, 1, 0.5)
    end
    local pw, pwMax = Call(UnitPower, unit), Call(UnitPowerMax, unit)
    if Plain(pw) and Plain(pwMax) and tonumber(pwMax) and pwMax > 0 then
        local token = R and R.PowerToken and R.PowerToken(unit)
        local label = token and (token:sub(1, 1) .. token:sub(2):lower():gsub("_", " ")) or "Power"
        add(("%s: %d / %d"):format(label, pw, pwMax), 0.55, 0.7, 1)
    end
    local role = Call(UnitGroupRolesAssigned, unit)
    if Plain(role) and role ~= "NONE" and role ~= "" then add("Role: " .. role:sub(1, 1) .. role:sub(2):lower(), 0.9, 0.9, 0.9) end
    local st = S.GroupRange and S.GroupRange.State and S.GroupRange.State(unit)
    if st == "range" then add("Out of range", 0.9, 0.3, 0.3) elseif st == "los" then add("Out of sight", 0.65, 0.65, 0.65) end
    return out
end

local function Allowed()
    local mode = C and C.Get("unitframes.tooltip") or "always"
    if mode == "never" then return false end
    if mode == "nocombat" and InCombatLockdown and InCombatLockdown() then return false end
    return true
end

function T.Show(f)
    local unit = f.FormalizeUnit
    if not unit or not GameTooltip or not Allowed() then return false end
    if GameTooltip_SetDefaultAnchor then pcall(GameTooltip_SetDefaultAnchor, GameTooltip, f) else GameTooltip:SetOwner(f, "ANCHOR_RIGHT") end
    T.shownFor = f   -- (first of all: whatever goes wrong below, leaving the frame takes the tooltip away)
    pcall(GameTooltip.SetUnit, GameTooltip, unit)
    local ok, lines = pcall(T.Lines, unit)
    for _, l in ipairs(ok and lines or {}) do GameTooltip:AddLine(l[1], l[2], l[3], l[4]) end
    GameTooltip:Show()
    return true
end
function T.Hide(f)
    local tip = GameTooltip
    if tip and (T.shownFor == f or (tip.IsOwned and Read(tip.IsOwned, tip, f) == true)) then tip:Hide() end
    T.shownFor = nil
end
-- A frame that is hidden, moved or covered while the pointer is on it never says that the pointer left (a pet that
-- is dismissed, for one): its tooltip would stay until the next one. So it is looked at while one of ours is up.
function T.Watch()
    local f = T.shownFor
    if not f then return false end
    local tip = GameTooltip
    local owner = tip and tip.GetOwner and Call(tip.GetOwner, tip)
    -- Somebody else's by now, when the pointer is on that one. (An addon that places tooltips may make another frame its
    -- owner while ours is shown: that one is still ours to take away.)
    if owner and owner ~= f and owner ~= UIParent and owner.IsMouseOver and Read(owner.IsMouseOver, owner) == true then
        T.shownFor = nil
        return false
    end
    local ok, over = pcall(f.IsMouseOver, f)
    if Secret(over) then ok = false end
    local vis = f.IsVisible == nil or f:IsVisible()
    if (ok and not over) or not vis or Read(UnitExists, f.FormalizeUnit) == false then T.Hide(f) return true end
    return false
end
do
    local watch, since = CreateFrame("Frame"), 0
    watch:SetScript("OnUpdate", function(_, dt)
        since = since + (dt or 0)
        if since < 0.1 then return end
        since = 0
        if T.shownFor then pcall(T.Watch) end
    end)
end

-- every unit frame, as it is built (after UnitExtras' own step)
local hooked = setmetatable({}, { __mode = "k" })
function T.Attach(f)
    if hooked[f] or not f.FormalizeUnit or f.FormalizeCastParent or f.FormalizeSkin or not f.HookScript then return end
    hooked[f] = true
    f:HookScript("OnEnter", function(self) pcall(T.Show, self) end)
    f:HookScript("OnLeave", function(self) pcall(T.Hide, self) end)
end
if R then
    local prev = R.AfterParent
    R.AfterParent = function(f)
        if prev then prev(f) end
        pcall(T.Attach, f)
    end
end
-- frames built before this file loaded
for _, layout in ipairs(S.layouts or {}) do
    for _, f in ipairs(layout.frames or {}) do pcall(T.Attach, f) end
end
