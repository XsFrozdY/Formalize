-- Formalize: the threat meter (role "threatmeter", checklist 4.10).
--   target   the group's threat on your target, highest first, in class colours
--   global   your threat on every enemy with a name plate; a click on a bar targets that enemy
-- threat.mode lets the player pick another one than the design's.
-- Targeting has to go through the game's secure buttons, which can't be changed in combat. So in
-- "global" the button of row k always targets name plate k: out of combat the rows are sorted
-- (and the buttons with them), in combat every row keeps its own enemy.
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num
local C = S.Config
C.Define("threat.mode", { kind = "choice", default = "design", label = "Threat meter shows", section = "threat", combat = true,
    choices = { { value = "design", label = "As designed" }, { value = "target", label = "Only active on target" }, { value = "global", label = "Global (every enemy)" } } })

local M = {}
S.ThreatMeter = M
function M.Mode(e)
    local m = C.Get("threat.mode")
    if m == "target" or m == "global" then return m end
    return e.opts.mode == "global" and "global" or "target"
end

local function GroupUnits()
    local list = { "player" }
    if Call(IsInRaid) then for i = 1, 40 do list[#list + 1] = "raid" .. i end
    else for i = 1, 4 do list[#list + 1] = "party" .. i end end
    list[#list + 1] = "pet"
    return list
end

local function Colour(unit)
    local _, class = Call(UnitClass, unit)
    local c = type(class) == "string" and Call(UnitIsPlayer, unit) and type(RAID_CLASS_COLORS) == "table" and RAID_CLASS_COLORS[class]
    if c then return c.r, c.g, c.b end
    return 0.35, 0.6, 0.4
end
-- how close you are to being attacked: green, yellow, red
local function Danger(pct)
    if pct >= 100 then return 0.85, 0.2, 0.15 elseif pct >= 80 then return 0.85, 0.65, 0.1 end
    return 0.25, 0.65, 0.3
end

function M.List(e)
    local list = {}
    if M.Mode(e) == "global" then
        for i = 1, 40 do
            local u = "nameplate" .. i
            if Call(UnitExists, u) and Call(UnitCanAttack, "player", u) then
                local _, _, pct = Call(UnitDetailedThreatSituation, "player", u)
                pct = Num(pct)
                if pct then list[#list + 1] = { name = S.Bindings.NameOf(u), pct = pct, unit = u, index = i, rgb = { Danger(pct) } } end
            end
        end
    elseif Call(UnitExists, "target") and Call(UnitCanAttack, "player", "target") then
        for _, u in ipairs(GroupUnits()) do
            if Call(UnitExists, u) then
                local _, _, pct = Call(UnitDetailedThreatSituation, u, "target")
                pct = Num(pct)
                if pct then list[#list + 1] = { name = S.Bindings.NameOf(u), pct = pct, rgb = { Colour(u) } } end
            end
        end
    end
    table.sort(list, function(a, b) if a.pct ~= b.pct then return a.pct > b.pct end return (a.index or 0) < (b.index or 0) end)
    return list
end

local function SetRow(e, r, t)
    r.entry = t
    r.box:SetShown(t ~= nil)
    if not t then return end
    r.frac = math.max(0, math.min(100, t.pct)) / 100
    S.Render.SetClone(r.bar, r.frac)
    local key = ("%.2f %.2f %.2f"):format(t.rgb[1], t.rgb[2], t.rgb[3])
    if r.color ~= key then r.color = key; X.PaintBar(e, r.bar, t.rgb[1], t.rgb[2], t.rgb[3]) end
    if not pcall(r.name.SetFormattedText, r.name, "%s", t.name or "?") then r.name:SetText("?") end
    r.pct:SetText(math.floor(t.pct + 0.5) .. "%")
end

X.Define("threatmeter", {
    build = function(e)
        local size = tonumber(e.opts.size) or 12
        local h = size + 5
        local n = math.max(1, math.min(40, tonumber(e.opts.rows) or 5))
        n = math.max(1, math.min(n, math.floor((e.h - 2) / (h + 1))))
        e.rows, e.rowH = {}, h
        for i = 1, n do
            local box = CreateFrame("Frame", nil, e.lf)
            box:SetSize(e.w - 4, h)
            box:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 2, -2 - (i - 1) * (h + 1))
            -- name, bar, percentage next to each other; the bar in the shape this UI gives its lists
            local barX, barW, nameX, nameW, valueW = S.Render.RowLane(e.w - 4, 0, nil, nil, size, 5)
            local bar = X.ListBar(e, box, barW, h - 2)
            bar.frame:SetPoint("TOPLEFT", box, "TOPLEFT", barX, -1)
            local pct = X.Text(e, size, "RIGHT")
            pct:SetParent(box)
            pct:SetPoint("RIGHT", box, "RIGHT", 0, 0)
            pct:SetWidth(valueW)
            local name = X.Text(e, size, "LEFT")
            name:SetParent(box)
            name:SetPoint("LEFT", box, "LEFT", nameX, 0)
            name:SetWidth(math.max(1, nameW))
            name:SetWordWrap(false)
            box:Hide()
            e.rows[i] = { box = box, bar = bar, name = name, pct = pct }
        end
    end,
    preview = function(e)
        for i, t in ipairs({ { "You", 100, { 0.41, 0.8, 0.94 } }, { "Tank", 92, { 0.78, 0.61, 0.43 } }, { "Mage", 61, { 0.25, 0.78, 0.92 } } }) do
            if e.rows[i] then SetRow(e, e.rows[i], { name = t[1], pct = t[2], rgb = t[3] }) end
        end
    end,
    events = { "UNIT_THREAT_LIST_UPDATE", "UNIT_THREAT_SITUATION_UPDATE", "PLAYER_TARGET_CHANGED", "NAME_PLATE_UNIT_ADDED", "NAME_PLATE_UNIT_REMOVED",
        "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED" },
    poll = "slow",
    update = function(e)
        local list = M.List(e)
        if M.Mode(e) ~= "global" then
            M.Buttons(e)
            for i, r in ipairs(e.rows) do SetRow(e, r, list[i]) end
        elseif InCombatLockdown() then
            local at = {}
            for _, t in ipairs(list) do at[t.unit] = t end
            for i, r in ipairs(e.rows) do SetRow(e, r, at[r.button and r.button:GetAttribute("unit") or ("nameplate" .. i)]) end
        else
            M.Buttons(e, list)
            for i, r in ipairs(e.rows) do SetRow(e, r, list[i]) end
        end
    end,
})

-- The game can't show or hide a frame with secure buttons in combat, so once a meter has them (or
-- will get them) its Widget is always there, empty without enemies, whatever threat.show says.
function M.Stays(p)
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        if l.kind == "threatmeter" and M.Mode({ opts = type(l.opts) == "table" and l.opts or {} }) == "global" then return true end
    end
    for _, e in ipairs(X.built) do
        if e.buttons then for _, l in ipairs(p.layers or {}) do if l == e.l then return true end end end
    end
    return false
end

-- Out of combat: which enemy each row's button targets. Without enemies (and in "target" mode the
-- buttons are away) row k is name plate k, ready for the fight.
function M.Buttons(e, list)
    if e.preview or InCombatLockdown() then return end
    local on = M.Mode(e) == "global"
    if on and not e.buttons then
        e.buttons = true
        for i, r in ipairs(e.rows) do
            local ok, b = pcall(CreateFrame, "Button", nil, e.lf, "SecureActionButtonTemplate")
            if ok and b then
                b:SetSize(e.w - 4, e.rowH)
                b:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 2, -2 - (i - 1) * (e.rowH + 1))
                b:SetFrameLevel(r.box:GetFrameLevel() + 2)
                b:SetAttribute("type1", "target")
                b:SetAttribute("unit", "nameplate" .. i)
                if not (S.ActionBars and S.ActionBars.SetupClicks and S.ActionBars.SetupClicks(b, "mouse", nil, { "LeftButton" })) then
                    b:RegisterForClicks("LeftButtonUp")
                end
                r.button = b
            end
        end
        if S.Render.ApplyAllShowWhen then S.Render.ApplyAllShowWhen() end
    end
    local taken = {}
    for i = 1, #e.rows do if list and list[i] then taken[list[i].unit] = true end end
    local free = 1
    for i, r in ipairs(e.rows) do
        if r.button then
            local u = list and list[i] and list[i].unit
            if not u then
                while taken["nameplate" .. free] do free = free + 1 end
                u = "nameplate" .. free
                free = free + 1
            end
            if r.button:GetAttribute("unit") ~= u then r.button:SetAttribute("unit", u) end
            r.button:SetShown(on)
        end
    end
end

C.OnChange("threat.mode", function()
    for _, e in ipairs(X.built) do
        if e.kind == "threatmeter" and e.binding then pcall(S.Bindings.Update, e.binding) end
    end
    if S.Render.ApplyAllShowWhen then S.Render.ApplyAllShowWhen() end
end)
