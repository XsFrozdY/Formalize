-- Formalize: native party and raid frames (checklist 4.3 "Party / Raid frames are a native Addon
-- feature"). Works without any design; a design's own Party / Raid Frames Widgets take over (the
-- native frames step aside while a design has group frames in use: setting "auto").
--   * You are ALWAYS the top-left frame. The whole left column is your party (whichever party
--     you are in); below you: tanks, then healers, then damage (then the rest).
--   * Every other party is its own column, sorted the same way (tank, healer, damage).
--   * Columns are 5 frames tall and grow to the right up to 4 columns (20 people); people 21-40
--     start a second block directly below the first, filling the same way.
--   * Everything is changeable in Settings -> Party / Raid: on / off / auto, columns per block,
--     column height, growth (columns to the right, or rows downwards), frame size, gap, position.
-- The cells are secure unit buttons (left-click targets, right-click opens the menu). Which unit
-- each cell shows is set out of combat; each cell's visibility follows its unit in combat too
-- (unit watch), and a roster change during combat is sorted again when combat ends.
local S = Formalize
local N = {}
S.NativeGroup = N
local C = S.Config
local R = S.Render

local SEC = "raid"
if C then
    C.Define("group.native", { kind = "choice", default = "auto", label = "Formalize party / raid frames", section = SEC,
        choices = { { value = "auto", label = "When the design has none" }, { value = "on", label = "Always" }, { value = "off", label = "Off" } } })
    C.Define("group.columns", { kind = "number", default = 4, min = 1, max = 8, step = 1, label = "Columns per block", section = SEC })
    C.Define("group.colsize", { kind = "number", default = 5, min = 1, max = 10, step = 1, label = "Frames per column", section = SEC })
    C.Define("group.growth", { kind = "choice", default = "right", label = "Parties grow", section = SEC,
        choices = { { value = "right", label = "As columns, to the right" }, { value = "down", label = "As rows, downwards" } } })
    C.Define("group.width", { kind = "number", default = 92, min = 40, max = 240, step = 1, label = "Frame width", section = SEC })
    C.Define("group.height", { kind = "number", default = 38, min = 16, max = 120, step = 1, label = "Frame height", section = SEC })
    C.Define("group.gap", { kind = "number", default = 3, min = 0, max = 20, step = 1, label = "Gap between frames", section = SEC })
    C.Define("group.x", { kind = "number", default = 16, min = 0, max = 2000, step = 1, label = "Distance from the left edge", section = SEC })
    C.Define("group.y", { kind = "number", default = 220, min = 0, max = 2000, step = 1, label = "Distance from the top edge", section = SEC })
end
local function Get(k, d) local v = C and C.Get(k) if v == nil then return d end return v end
local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c, d, e, f, g = pcall(fn, ...) if ok then return a, b, c, d, e, f, g end end end
local function Secret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
-- a yes only when the game says so openly (a hidden yes may not even be compared)
local function Yes(fn, ...) local v = Call(fn, ...) return not Secret(v) and v == true end
local function No(fn, ...) local v = Call(fn, ...) return not Secret(v) and v == false end
local function Combat() return InCombatLockdown and InCombatLockdown() end

N.MAX = 40
N.ROLE_ORDER = { TANK = 1, HEALER = 2, DAMAGER = 3, NONE = 4 }
N.BLIZZARD = { "CompactRaidFrameContainer", "CompactRaidFrameManager", "CompactPartyFrame", "PartyFrame",
    "PartyMemberFrame1", "PartyMemberFrame2", "PartyMemberFrame3", "PartyMemberFrame4" }

------------------------------------------------------------------------------- sorting
-- The group as { { unit, party, role, me, index }, ... }
function N.Roster()
    local out = {}
    local function role(u)
        local r = Call(UnitGroupRolesAssigned, u)
        if Secret(r) or type(r) ~= "string" or r == "" then r = "NONE" end
        return r
    end
    if Call(IsInRaid) then
        local n = tonumber(Call(GetNumGroupMembers)) or 0
        for i = 1, math.min(N.MAX, n) do
            local u = "raid" .. i
            local _, _, sub = Call(GetRaidRosterInfo, i)
            local me = Yes(UnitIsUnit, u, "player")
            out[#out + 1] = { unit = u, party = not Secret(sub) and tonumber(sub) or 1, role = role(u), me = me, index = i }
        end
    elseif Call(IsInGroup) then
        out[1] = { unit = "player", party = 1, role = role("player"), me = true, index = 0 }
        for i = 1, 4 do
            local u = "party" .. i
            if Yes(UnitExists, u) then out[#out + 1] = { unit = u, party = 1, role = role(u), me = false, index = i } end
        end
    end
    return out
end

local function Before(a, b)
    if a.me ~= b.me then return a.me end
    local ra, rb = N.ROLE_ORDER[a.role] or 4, N.ROLE_ORDER[b.role] or 4
    if ra ~= rb then return ra < rb end
    return a.index < b.index
end

-- The parties in display order: your own first, then the others by number. Each party sorted:
-- you, then tank, healer, damage. Returns { { members... }, ... } (empty parties left out).
function N.Order(roster)
    local parties, mine = {}, nil
    for _, m in ipairs(roster) do
        parties[m.party] = parties[m.party] or {}
        table.insert(parties[m.party], m)
        if m.me then mine = m.party end
    end
    local out = {}
    local function add(p) if parties[p] and #parties[p] > 0 then table.sort(parties[p], Before); out[#out + 1] = parties[p] end end
    if mine then add(mine) end
    for p = 1, 8 do if p ~= mine then add(p) end end
    return out
end

-- The slot (column, row within the whole grid) of each member: { {unit, col, row}, ... }.
-- A party fills one column (cut into more when it is taller than the column size); columns run
-- to the right up to `cols`, then a new block starts below the first.
function N.Layout(order, cols, colsize)
    cols, colsize = math.max(1, cols or 4), math.max(1, colsize or 5)
    local out, column = {}, 0
    for _, party in ipairs(order) do
        for i, m in ipairs(party) do
            if i > 1 and (i - 1) % colsize == 0 then column = column + 1 end
            local block = math.floor(column / cols)
            out[#out + 1] = { unit = m.unit, col = column % cols, row = block * colsize + (i - 1) % colsize, member = m }
        end
        column = column + 1
    end
    return out
end

-- Places for people who are not there yet: a frame's unit can't be set in a fight, but one that waits for "party3" or
-- "raid26" shows by itself the moment that person joins. They come after everyone else until the fight is over.
function N.Spares(slots, cols, colsize)
    cols, colsize = math.max(1, cols or 4), math.max(1, colsize or 5)
    local used, column, out = {}, -1, {}
    for _, s in ipairs(slots) do
        used[s.unit] = true
        column = math.max(column, math.floor(s.row / colsize) * cols + s.col)
    end
    local waiting, at = {}, 0
    if Call(IsInRaid) then
        for i = 1, N.MAX do if not used["raid" .. i] then waiting[#waiting + 1] = "raid" .. i end end
        column = column + 1
    else
        for _, u in ipairs({ "player", "party1", "party2", "party3", "party4" }) do if not used[u] then waiting[#waiting + 1] = u end end
        column, at = 0, #slots
    end
    for i = 1, math.min(#waiting, N.MAX - #slots) do
        local n = at + i - 1
        local c = column + math.floor(n / colsize)
        out[i] = { unit = waiting[i], col = c % cols, row = math.floor(c / cols) * colsize + n % colsize }
    end
    return out
end

------------------------------------------------------------------------------- a design's own party and raid frames
-- Each of their frames belongs to one member for good (so it works in a fight), and only its place changes: you, tank,
-- healer, damage; in a raid your own group first, as if it were group 1, then the others by number.
local sortLater = false
function N.SortDesign()
    if not (S.built and R and R.Position) then return end
    if Combat() then sortLater = true return end
    sortLater = false
    local order, slots, full = N.Order(N.Roster()), {}, {}
    local raid = Call(IsInRaid) and true or false
    for g, party in ipairs(order) do
        for i, m in ipairs(party) do
            local n = (g - 1) * 5 + i - 1
            slots[m.unit], full[n] = n, true
            if m.me then slots.player = n end
        end
    end
    for _, layout in ipairs(S.layouts or {}) do
        local me = S.UiTab and type(layout.ui) == "table" and S.UiTab.PartySelf(layout)
        for _, f in ipairs(layout.frames or {}) do
            local p = f.FormalizeDef
            local group = f.FormalizeCell and type(p.group) == "string" and p.group:lower()
            local unit = f.FormalizeUnit
            if (group == "party" or group == "raid") and type(unit) == "string" then
                local n
                if group == "raid" and not f.FormalizePartyCell then
                    n = raid and slots[unit] or nil
                    if not n then   -- (nobody yet: behind everyone, ready for who joins in a fight)
                        n = tonumber(unit:match("%d+$")) - 1
                        if raid then
                            local free = -1
                            for _ = 0, n do repeat free = free + 1 until not full[free] end
                            n = free
                        end
                    end
                else
                    n = not raid and slots[unit] or (unit == "player" and 0 or tonumber(unit:match("%d+$")))
                    if group == "party" and not me then n = math.max(0, n - 1) end   -- (you aren't among them)
                end
                local gap, tall = 4, group == "raid" and math.max(1, math.min(40, math.floor(tonumber(p.column) or 5))) or 99
                local x, y = math.floor(n / tall) * ((p.w or 100) + gap), (n % tall) * ((p.h or 100) + gap)
                if x ~= f.FormalizeCellX or y ~= f.FormalizeCellY then
                    f.FormalizeCellX, f.FormalizeCellY = x, y
                    R.Position(f)
                end
            end
        end
    end
end

------------------------------------------------------------------------------- frames
N.cells = {}
local container

local function ClassRGB(u)
    local r, g, b = S.Bindings.UnitClassRGB(u)
    if type(r) ~= "nil" then return r, g, b end
    return 0.3, 0.75, 0.3
end

function N.UpdateCell(cell)
    local u = cell.FormalizeUnit
    if not u or not Yes(UnitExists, u) then return end
    -- (the numbers may be hidden ones: handed on as they are, only their kind is looked at)
    local function num(v, other) if type(v) == "number" then return v end return other end
    local hp, max = Call(UnitHealth, u), Call(UnitHealthMax, u)
    pcall(cell.health.SetMinMaxValues, cell.health, 0, num(max, 1))
    pcall(cell.health.SetValue, cell.health, num(hp, 0))
    cell.health:SetStatusBarColor(ClassRGB(u))
    local p, pm = Call(UnitPower, u), Call(UnitPowerMax, u)
    pcall(cell.power.SetMinMaxValues, cell.power, 0, num(pm, 1))
    pcall(cell.power.SetValue, cell.power, num(p, 0))
    local token = R and R.PowerToken and R.PowerToken(u)
    local r, g, b = R and R.PowerRGB and token and R.PowerRGB(token)
    cell.power:SetStatusBarColor(r or 0.2, g or 0.4, b or 0.9)
    if not pcall(cell.name.SetFormattedText, cell.name, S.Bindings.NameText(u)) then cell.name:SetText("") end
    local state = ""
    if No(UnitIsConnected, u) then state = "Offline"
    elseif Yes(UnitIsGhost, u) then state = "Ghost"
    elseif Yes(UnitIsDead, u) then state = "Dead" end
    cell.state:SetText(state)
end

local function MakeCell(i)
    local b = R.UnitButton("FormalizeGroupCell" .. i, container)
    if not b then return nil end
    R.UnitClicks(b)
    b:RegisterForClicks("AnyUp")
    b.FormalizeCell, b.FormalizeNative = true, true
    local bg = b:CreateTexture(nil, "BACKGROUND")
    bg:SetAllPoints(b)
    bg:SetColorTexture(0.06, 0.07, 0.09, 0.85)
    b.bg = bg
    if S.Style and S.Style.Art then pcall(S.Style.Art, b, "row") end
    local hpb = CreateFrame("StatusBar", nil, b)
    hpb:SetPoint("TOPLEFT", b, "TOPLEFT", 2, -16)   -- under the name
    hpb:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -2, 6)
    hpb:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8")
    b.health = hpb
    local pw = CreateFrame("StatusBar", nil, b)
    pw:SetPoint("TOPLEFT", hpb, "BOTTOMLEFT", 0, -1)
    pw:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -2, 2)
    pw:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8")
    b.power = pw
    local over = CreateFrame("Frame", nil, b)
    over:SetAllPoints(b)
    over:SetFrameLevel(hpb:GetFrameLevel() + 2)
    b.name = over:CreateFontString(nil, "OVERLAY")
    b.state = over:CreateFontString(nil, "OVERLAY")
    S.SetFont(b.name, STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF", 11, "OUTLINE")
    b.name:SetPoint("TOPLEFT", b, "TOPLEFT", 4, -3)
    b.name:SetPoint("TOPRIGHT", b.state, "TOPLEFT", -2, 0)
    b.name:SetJustifyH("LEFT")
    S.SetFont(b.state, STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF", 10, "OUTLINE")
    b.state:SetPoint("TOPRIGHT", b, "TOPRIGHT", -4, -3)
    if S.UnitTooltip and S.UnitTooltip.Attach then pcall(S.UnitTooltip.Attach, b) end
    b:HookScript("OnShow", function(self) pcall(N.UpdateCell, self) end)   -- (someone joined in a fight)
    b:Hide()
    return b
end

function N.Build()
    if container or Combat() then return container ~= nil end
    container = CreateFrame("Frame", "FormalizeGroupFrames", UIParent, "SecureHandlerStateTemplate")
    container:SetSize(10, 10)
    for i = 1, N.MAX do N.cells[i] = MakeCell(i) end
    N.container = container
    return true
end

-- Is a design's own group frame in use?
function N.DesignHasGroup()
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local p = f.FormalizeDef
            local g = p and tostring(p.group or ""):lower()
            if (g == "party" or g == "raid") and f.FormalizeOn ~= false then return true end
        end
    end
    return false
end

function N.Active()
    local mode = Get("group.native", "auto")
    if mode == "off" then return false end
    if mode == "on" then return true end
    return not N.DesignHasGroup()
end

local pending = false
-- Puts each member in its cell (out of combat).
function N.Arrange()
    if Combat() then pending = true return false end
    pending = false
    if not N.Active() then
        if container then
            if UnregisterStateDriver then pcall(UnregisterStateDriver, container, "visibility") end
            container:Hide()
            for _, c in ipairs(N.cells) do
                if UnregisterUnitWatch then pcall(UnregisterUnitWatch, c) end
                c:SetAttribute("unit", nil); c.FormalizeUnit = nil; c:Hide()
            end
        end
        return false
    end
    if not N.Build() then return false end
    local w, h, gap = Get("group.width", 92), Get("group.height", 38), Get("group.gap", 3)
    local cols, colsize = Get("group.columns", 4), Get("group.colsize", 5)
    local down = Get("group.growth", "right") == "down"
    container:ClearAllPoints()
    container:SetPoint("TOPLEFT", UIParent, "TOPLEFT", Get("group.x", 16), -Get("group.y", 220))
    local slots = N.Layout(N.Order(N.Roster()), cols, colsize)
    N.slots = slots
    local spares = N.Spares(slots, cols, colsize)
    for i, c in ipairs(N.cells) do
        local s = slots[i] or spares[i - #slots]
        if UnregisterUnitWatch then pcall(UnregisterUnitWatch, c) end
        if s then
            local x, y = s.col, s.row
            if down then x, y = s.row, s.col end   -- rows: parties run downwards
            c:SetSize(w, h)
            c:ClearAllPoints()
            c:SetPoint("TOPLEFT", container, "TOPLEFT", x * (w + gap), -y * (h + gap))
            c:SetAttribute("unit", s.unit)
            c.FormalizeUnit = s.unit
            if slots[i] then c:Show() else c:Hide() end
            if RegisterUnitWatch then pcall(RegisterUnitWatch, c) end
            N.UpdateCell(c)
        else
            c:SetAttribute("unit", nil)
            c.FormalizeUnit = nil
            c:Hide()
        end
    end
    if RegisterStateDriver then pcall(RegisterStateDriver, container, "visibility", "[@raid1,exists][@party1,exists][group] show; hide") else container:Show() end
    return true
end

-- Blizzard's party / raid frames are hidden while the native frames are in use. (R.EndHide gives
-- back what nothing claimed during S.ApplyActive, so the claim is renewed right before it.)
function N.HideBlizzard()
    if R and R.HideBlizzard and N.Active() then pcall(R.HideBlizzard, N.BLIZZARD) end
end
if R and R.EndHide then
    local endHide = R.EndHide
    R.EndHide = function(...)
        N.HideBlizzard()
        return endHide(...)
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "GROUP_ROSTER_UPDATE", "PLAYER_ROLES_ASSIGNED", "PLAYER_REGEN_ENABLED",
    "UNIT_HEALTH", "UNIT_MAXHEALTH", "UNIT_POWER_UPDATE", "UNIT_MAXPOWER", "UNIT_NAME_UPDATE", "UNIT_CONNECTION", "UNIT_FLAGS" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, e, unit)
    if e == "PLAYER_ENTERING_WORLD" or e == "GROUP_ROSTER_UPDATE" or e == "PLAYER_ROLES_ASSIGNED" then
        pcall(N.SortDesign)
        pcall(N.Arrange)
        if pending then for _, c in ipairs(N.cells) do pcall(N.UpdateCell, c) end end   -- (in a fight: the same places, maybe other people)
        N.HideBlizzard()
    elseif e == "PLAYER_REGEN_ENABLED" then
        if sortLater then pcall(N.SortDesign) end
        if pending then pcall(N.Arrange) end
    else
        if Secret(unit) then return end
        for _, c in ipairs(N.cells) do
            if c.FormalizeUnit == unit then pcall(N.UpdateCell, c) end   -- (the game sends each event once per name a member goes by)
        end
    end
end)
if C and C.OnChange then
    for _, k in ipairs({ "group.native", "group.columns", "group.colsize", "group.growth", "group.width", "group.height", "group.gap", "group.x", "group.y" }) do
        C.OnChange(k, function()
            pcall(N.Arrange)
            if N.Active() then N.HideBlizzard() elseif R and R.RestoreBlizzard then pcall(R.RestoreBlizzard, N.BLIZZARD) end
        end)
    end
end
