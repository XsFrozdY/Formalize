-- Formalize: the signs on party and raid frames the game's own frames have, which a design's frames replace.
--   ready check          a green tick, a red cross, or yellow dots while someone has not answered
--   incoming summon      a double arrow: yellow (waiting), green (accepted), red (declined)
--   incoming resurrection a plus sign, from the cast until they stand up (the offer stays open for a minute)
-- One sign at a time, in that order, in the middle of the member's frame. Drawn with lines, no picture. The signs
-- are our own frames, so they may appear and change in a fight.
local S = Formalize
local M = {}
S.GroupMarks = M
local C = S.Config

if C then
    C.Define("group.marks", { kind = "bool", default = true, label = "Party / raid: ready check, summon and resurrection signs", section = "raid", combat = true })
end
local function On() return not C or C.Get("group.marks") ~= false end
local function Read(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, v = pcall(fn, ...)
    if not ok or (S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v)) then return nil end
    return v
end
local function Now() return Read(GetTime) or 0 end

M.OFFER = 60       -- seconds a resurrection offer stays open
M.LINGER = 5       -- seconds the answers stay after a ready check
local GREEN, RED, YELLOW = { 0.25, 0.9, 0.3 }, { 0.95, 0.25, 0.2 }, { 1, 0.82, 0.2 }
-- x1, y1, x2, y2 of each stroke, as shares of the sign's size from its middle
local TICK = { { -0.4, 0.02, -0.12, -0.3 }, { -0.12, -0.3, 0.42, 0.34 } }
local CROSS = { { -0.33, -0.33, 0.33, 0.33 }, { -0.33, 0.33, 0.33, -0.33 } }
local DOTS = { { -0.42, 0, -0.26, 0 }, { -0.08, 0, 0.08, 0 }, { 0.26, 0, 0.42, 0 } }
local ARROWS = { { -0.32, 0, 0, 0.34 }, { 0, 0.34, 0.32, 0 }, { -0.32, -0.34, 0, 0 }, { 0, 0, 0.32, -0.34 } }
local PLUS = { { 0, -0.4, 0, 0.4 }, { -0.4, 0, 0.4, 0 } }
M.LOOK = {
    ready = { TICK, GREEN }, notready = { CROSS, RED }, waiting = { DOTS, YELLOW },
    summon = { ARROWS, YELLOW }, summoned = { ARROWS, GREEN }, refused = { ARROWS, RED },
    rez = { PLUS, GREEN },
}

M.answers = nil      -- unit -> "ready" | "notready" | "waiting" while a ready check is on screen
M.rez = {}           -- unit -> true while the cast runs, then the time the offer ends
M.signs = setmetatable({}, { __mode = "k" })   -- cell -> its sign

local function Summon(unit)
    local I = type(C_IncomingSummon) == "table" and C_IncomingSummon or nil
    if not I or Read(I.HasIncomingSummon, unit) ~= true then return nil end
    local st = Read(I.IncomingSummonStatus, unit)
    local E = type(Enum) == "table" and Enum.SummonStatus or {}
    if st == (E.Pending or 1) then return "summon" end
    if st == (E.Accepted or 2) then return "summoned" end
    if st == (E.Declined or 3) then return "refused" end
    return nil
end

-- Which sign a unit gets now, or nil.
function M.State(unit)
    if not On() or Read(UnitExists, unit) ~= true then return nil end
    local a = M.answers and M.answers[unit]
    if a then return a end
    a = Summon(unit)
    if a then return a end
    if Read(UnitHasIncomingResurrection, unit) == true then M.rez[unit] = true return "rez" end
    local till = M.rez[unit]
    if type(till) == "number" and till > Now() and Read(UnitIsDeadOrGhost, unit) == true then return "rez" end
    return nil
end

local function Sign(cell)
    local f = M.signs[cell]
    if f then return f end
    f = CreateFrame("Frame", nil, cell)
    f:SetPoint("CENTER", cell, "CENTER", 0, 0)
    f:SetFrameLevel((cell:GetFrameLevel() or 1) + 30)
    f:EnableMouse(false)
    f.under, f.over = {}, {}
    f:Hide()
    M.signs[cell] = f
    return f
end

local function Draw(f, cell, what)
    local w, h = cell:GetWidth(), cell:GetHeight()
    if S.Bindings.IsSecret(w) or S.Bindings.IsSecret(h) or type(w) ~= "number" or type(h) ~= "number" then w, h = 40, 40 end
    local s = math.max(10, math.min(28, math.min(w, h) * 0.6))
    f:SetSize(s, s)
    local strokes, c = M.LOOK[what][1], M.LOOK[what][2]
    for i = 1, math.max(#strokes, #f.over) do
        local q = strokes[i]
        for pass, list in ipairs({ f.under, f.over }) do
            local l = list[i]
            if q and not l then
                l = f:CreateLine(nil, "OVERLAY", nil, pass)
                list[i] = l
            end
            if q then
                if pass == 1 then l:SetColorTexture(0, 0, 0, 0.8) else l:SetColorTexture(c[1], c[2], c[3], 1) end
                l:SetThickness(math.max(1.5, s * 0.15) + (pass == 1 and 2 or 0))
                l:SetStartPoint("CENTER", f, q[1] * s, q[2] * s)
                l:SetEndPoint("CENTER", f, q[3] * s, q[4] * s)
                l:Show()
            elseif l then
                l:Hide()
            end
        end
    end
end

function M.Paint(cell)
    local unit = cell.FormalizeUnit
    local what = unit and M.State(unit) or nil
    local f = M.signs[cell]
    if not what then
        if f then f:Hide(); f.what = nil end
        return nil
    end
    f = f or Sign(cell)
    if f.what ~= what then
        Draw(f, cell, what)
        f.what = what
    end
    f:Show()
    return what
end

-- Every group frame, or only those of one unit.
function M.Update(unit)
    for _, cell in ipairs(S.GroupRange and S.GroupRange.Cells() or {}) do
        if not unit or cell.FormalizeUnit == unit then pcall(M.Paint, cell) end
    end
end

local check = 0   -- (a newer ready check keeps an older one's end from clearing it)
local function Answers()
    local out = {}
    for _, cell in ipairs(S.GroupRange and S.GroupRange.Cells() or {}) do
        local u = cell.FormalizeUnit
        local st = Read(GetReadyCheckStatus, u)
        if st == "ready" or st == "notready" or st == "waiting" then out[u] = st end
    end
    return out
end

function M.OnEvent(event, unit)
    if event == "READY_CHECK" then
        check = check + 1
        M.answers = Answers()
        M.Update()
    elseif event == "READY_CHECK_CONFIRM" then
        if M.answers then M.answers = Answers(); M.Update() end
    elseif event == "READY_CHECK_FINISHED" then
        if not M.answers then return end
        for u, a in pairs(M.answers) do if a == "waiting" then M.answers[u] = "notready" end end   -- (never answered)
        M.Update()
        local mine = check
        S.After(M.LINGER, function()
            if mine == check then M.answers = nil; M.Update() end
        end)
    elseif event == "INCOMING_RESURRECT_CHANGED" then
        if S.Bindings.IsSecret(unit) or type(unit) ~= "string" then M.Update() return end
        if Read(UnitHasIncomingResurrection, unit) == true then
            M.rez[unit] = true
        elseif M.rez[unit] == true then
            -- the cast is over: while they stay down, the offer is on their screen
            local till = Read(UnitIsDeadOrGhost, unit) == true and Now() + M.OFFER or nil
            M.rez[unit] = till
            if till then S.After(M.OFFER + 0.1, function() if M.rez[unit] == till then M.rez[unit] = nil; M.Update(unit) end end) end
        end
        M.Update(unit)
    elseif event == "UNIT_HEALTH" then
        if S.Bindings.IsSecret(unit) or M.rez[unit] == nil or M.rez[unit] == true then return end
        if Read(UnitIsDeadOrGhost, unit) == false then M.rez[unit] = nil; M.Update(unit) end
    else
        -- the members' places changed: what was noted belongs to somebody else now
        if event == "GROUP_ROSTER_UPDATE" then
            M.rez = {}
            if M.answers then M.answers = Answers() end
        end
        M.Update()
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "READY_CHECK", "READY_CHECK_CONFIRM", "READY_CHECK_FINISHED", "INCOMING_SUMMON_CHANGED", "INCOMING_RESURRECT_CHANGED",
    "UNIT_HEALTH", "GROUP_ROSTER_UPDATE", "PLAYER_ENTERING_WORLD" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, e, unit) M.OnEvent(e, unit) end)
if C and C.OnChange then C.OnChange("group.marks", function() M.Update() end) end
