-- Formalize: raid and group tools (checklist 4.25). Native: works without any design.
-- One small window (/formalize raid, or /formalize group):
--   * Ready check and Role check (leader or assistant; role check where the client has it)
--   * the group's roles: "Tanks 2  Healers 4  Damage 14  None 0"
--   * target markers: click one to put it on your target (right-click: clear your target's)
--   * world markers (secure buttons, made out of combat; right-click clears that marker), and
--     Clear all
--   * pull timer 10 s (or /formalize pull <seconds>): the game's own countdown where the client
--     has one, else a countdown said in the group chat ("Pull in 10", ..., "Pull!"), plus the
--     DBM / BigWigs pull message so their bars show it too; /formalize pull 0 cancels.
local S = Formalize
local T = {}
S.RaidTools = T

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end

function T.InGroup() return (Call(IsInGroup) or Call(IsInRaid)) and true or false end
function T.CanLead()
    if not T.InGroup() then return false end
    return (Call(UnitIsGroupLeader, "player") or Call(UnitIsGroupAssistant, "player")) and true or false
end
local function Channel() return (Call(IsInRaid) and "RAID") or "PARTY" end

-- The group's roles: { TANK = n, HEALER = n, DAMAGER = n, NONE = n }
function T.Roles()
    local out = { TANK = 0, HEALER = 0, DAMAGER = 0, NONE = 0 }
    local units = {}
    if Call(IsInRaid) then
        for i = 1, (tonumber(Call(GetNumGroupMembers)) or 0) do units[#units + 1] = "raid" .. i end
    else
        units[1] = "player"
        for i = 1, 4 do units[#units + 1] = "party" .. i end
    end
    for _, u in ipairs(units) do
        if Call(UnitExists, u) then
            local r = Call(UnitGroupRolesAssigned, u) or "NONE"
            if type(r) ~= "string" or not out[r] then r = "NONE" end
            out[r] = out[r] + 1
        end
    end
    return out
end
function T.RolesText()
    local r = T.Roles()
    return ("Tanks %d   Healers %d   Damage %d   None %d"):format(r.TANK, r.HEALER, r.DAMAGER, r.NONE)
end

function T.ReadyCheck()
    if not T.CanLead() then S.Print("Only the group leader or an assistant can start a ready check.") return false end
    Call(DoReadyCheck)
    return true
end
function T.RoleCheck()
    if not T.CanLead() then S.Print("Only the group leader or an assistant can start a role check.") return false end
    local fn = InitiateRolePoll or (C_PartyInfo and C_PartyInfo.InitiateRolePoll)
    if not fn then S.Print("This client has no role check.") return false end
    Call(fn)
    return true
end

-- Target markers 1-8 (star ... skull); 0 clears.
function T.Mark(i)
    if not Call(UnitExists, "target") then S.Print("You have no target to mark.") return false end
    Call(SetRaidTarget, "target", i or 0)
    return true
end

-------------------------------------------------------------------- pull timer
T.pull = nil   -- { ends = time, said = { [n] = true } }
local function Now() return (GetTime and GetTime()) or 0 end
local function Say(text)
    if T.InGroup() then Call(SendChatMessage, text, Channel()) else S.Print(text) end
end

function T.Pull(sec)
    sec = math.floor(tonumber(sec) or 10)
    if T.InGroup() and not T.CanLead() then S.Print("Only the group leader or an assistant can start a pull timer.") return false end
    -- the boss-mod messages, so their bars count down too
    if T.InGroup() and C_ChatInfo and C_ChatInfo.SendAddonMessage then
        Call(C_ChatInfo.SendAddonMessage, "D5", ("%s\t1\tPT\t%d\t-1"):format(Call(UnitName, "player") or "", sec), Channel())
        Call(C_ChatInfo.SendAddonMessage, "BigWigs", "P^Pull^" .. sec, Channel())
    end
    if C_PartyInfo and C_PartyInfo.DoCountdown then
        Call(C_PartyInfo.DoCountdown, sec)
        T.pull = nil
        return "game"
    end
    if sec <= 0 then
        if T.pull then Say("Pull cancelled") end
        T.pull = nil
        return "cancelled"
    end
    T.pull = { ends = Now() + sec, said = {} }
    Say("Pull in " .. sec)
    T.pull.said[sec] = true
    return "chat"
end

-- Says 5, 4, 3, 2, 1 and "Pull!" as the time runs down.
function T.TickPull()
    local p = T.pull
    if not p then return end
    local left = math.ceil(p.ends - Now())
    if left <= 0 then Say("Pull!") T.pull = nil return end
    if left <= 5 and not p.said[left] then p.said[left] = true Say(tostring(left)) end
end

-------------------------------------------------------------------- the window
local MARK_TEX = "Interface\\TargetingFrame\\UI-RaidTargetingIcon_"
local function Kit() return S.Style and S.Style.Active and S.Style.Active() or nil end

function T.MakeWorldButtons(f)
    if f.world or (InCombatLockdown and InCombatLockdown()) then return end
    f.world = {}
    local order = { 5, 6, 3, 2, 7, 1, 4, 8 }   -- the game's world marker numbers in star..skull order
    for i = 1, 8 do
        local ok, b = pcall(CreateFrame, "Button", "FormalizeWorldMarker" .. i, f, "SecureActionButtonTemplate")
        if not ok or not b then b = CreateFrame("Button", nil, f) end
        b:SetSize(24, 24)
        b:SetPoint("TOPLEFT", f, "TOPLEFT", 12 + (i - 1) * 28, -132)
        if b.RegisterForClicks then b:RegisterForClicks("AnyUp", "AnyDown") end
        b:SetAttribute("type1", "worldmarker")
        b:SetAttribute("marker1", order[i])
        b:SetAttribute("action1", "set")
        b:SetAttribute("type2", "worldmarker")
        b:SetAttribute("marker2", order[i])
        b:SetAttribute("action2", "clear")
        local t = b:CreateTexture(nil, "ARTWORK")
        t:SetAllPoints(b)
        t:SetTexture(MARK_TEX .. i)
        t:SetAlpha(0.75)
        f.world[i] = b
    end
    local ok, c = pcall(CreateFrame, "Button", "FormalizeWorldMarkerClear", f, "SecureActionButtonTemplate")
    if not ok or not c then c = CreateFrame("Button", nil, f) end
    c:SetSize(60, 24)
    c:SetPoint("TOPLEFT", f, "TOPLEFT", 12 + 8 * 28, -132)
    if c.RegisterForClicks then c:RegisterForClicks("AnyUp", "AnyDown") end
    c:SetAttribute("type", "worldmarker")
    c:SetAttribute("action", "clear")   -- (no marker: all of them)
    c.text = c:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    c.text:SetPoint("CENTER")
    c.text:SetText("Clear all")
    f.worldClear = c
end

function T.Open()
    if not T.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeRaidTools", 330, 210, "Group Tools")
        f.ready = UI.Button(f, "Ready check", 100, 24, function() T.ReadyCheck() end)
        f.ready:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -42)
        f.role = UI.Button(f, "Role check", 100, 24, function() T.RoleCheck() end)
        f.role:SetPoint("LEFT", f.ready, "RIGHT", 6, 0)
        f.pullB = UI.Button(f, "Pull 10", 90, 24, function() T.Pull(10) end)
        f.pullB:SetPoint("LEFT", f.role, "RIGHT", 6, 0)
        f.roles = UI.Text(f, 12)
        f.roles:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -74)
        f.marks = {}
        for i = 1, 8 do
            local b = CreateFrame("Button", nil, f)
            b:SetSize(24, 24)
            b:SetPoint("TOPLEFT", f, "TOPLEFT", 12 + (i - 1) * 28, -96)
            if b.RegisterForClicks then b:RegisterForClicks("AnyUp") end
            local t = b:CreateTexture(nil, "ARTWORK")
            t:SetAllPoints(b)
            t:SetTexture(MARK_TEX .. i)
            b:SetScript("OnClick", function(_, button) T.Mark(button == "RightButton" and 0 or i) end)
            f.marks[i] = b
        end
        f.worldLabel = UI.Text(f, 11)
        f.worldLabel:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -122)
        f.worldLabel:SetText("World markers (right-click clears one)")
        T.MakeWorldButtons(f)
        if f.Skin then pcall(f.Skin, f, Kit()) end
        T.window = f
    end
    local f = T.window
    if not f.world then T.MakeWorldButtons(f) end
    f.roles:SetText(T.InGroup() and T.RolesText() or "Not in a group")
    f:Show()
    return f
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "GROUP_ROSTER_UPDATE", "PLAYER_ROLES_ASSIGNED", "PLAYER_REGEN_ENABLED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    local f = T.window
    if not f then return end
    if e == "PLAYER_REGEN_ENABLED" then if not f.world then T.MakeWorldButtons(f) end return end
    f.roles:SetText(T.InGroup() and T.RolesText() or "Not in a group")
end)
ev:SetScript("OnUpdate", function() if T.pull then pcall(T.TickPull) end end)

if S.AddCommand then
    S.AddCommand({ "raid", "group" }, "group tools: ready check, roles, markers, pull timer", function() T.Open() end)
    S.AddCommand({ "pull" }, "pull timer: /formalize pull [seconds] (0 cancels)", function(rest) T.Pull(tonumber(rest) or 10) end)
end
