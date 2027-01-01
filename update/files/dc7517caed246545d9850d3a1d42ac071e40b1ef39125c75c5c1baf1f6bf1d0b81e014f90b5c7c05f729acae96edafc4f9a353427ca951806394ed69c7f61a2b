-- Stack level in game (checklist 0.8): 0 is the bottom, a higher Stack level is drawn above a lower
-- one with no upper limit, and on the same level the parent used last is on top, like windows in
-- Windows. Opening Character, Professions, Bags and a Shop (all on one level) stacks the Shop on
-- top; clicking the Bags brings the Bags up.
-- Each frame strata is laid out on its own: the parents, sorted by (Stack level, last used, build
-- order), get frame levels one after another, each as many as it needs (12 per layer + 60).
-- When that doesn't fit in the game's 10000 frame levels, the parents of one Stack level share
-- a band again (Stack levels still hold; last used then doesn't reorder that strata).
local S = Formalize
local R = S.Render
local St = {}
S.Stack = St

-- Windows (Formalize's own, those of a design, and the game's) all lie in one strata, and each is the game's "top level":
-- the one used last is on top of all others, the one before it next, and so on down.
local LOWER = { BACKGROUND = true, LOW = true, MEDIUM = true, HIGH = true }
-- Parts of a game window that stand in a strata of their own (the lists of the character's pages, the help pages, the
-- right side of the challenges) were never raised with it: in the window's new strata they would lie far under its
-- background. They keep their distance to the window instead, and those of any other strata keep that.
local RANK = { BACKGROUND = 1, LOW = 2, MEDIUM = 3, HIGH = 4, DIALOG = 5, FULLSCREEN = 6, FULLSCREEN_DIALOG = 7, TOOLTIP = 8 }
local Relevel
local function Apart(w, strata, out, depth)
    if depth > 14 or not w.GetChildren then return out end
    for _, c in ipairs({ w:GetChildren() }) do
        if type(c) == "table" and c.GetFrameStrata and not (S.Style and S.Style.IsOwn and S.Style.IsOwn(c)) and not c.FormalizeDef then
            local ok, s, l = pcall(function() return c:GetFrameStrata(), c:GetFrameLevel() end)
            if ok and type(s) == "string" and type(l) == "number" then
                if s ~= strata then out[#out + 1] = { c, s, l } end
                Apart(c, s, out, depth + 1)
            end
        end
    end
    return out
end
function St.Together(w, apart, base)
    for _, e in ipairs(apart) do
        local c, s, l = e[1], e[2], e[3]
        if not (InCombatLockdown() and c.IsProtected and c:IsProtected()) then
            if s ~= "HIGH" then
                if c:GetFrameStrata() ~= s then pcall(c.SetFrameStrata, c, s) end
            else
                if c:GetFrameStrata() ~= "HIGH" then pcall(c.SetFrameStrata, c, "HIGH") end
                local now = c:GetFrameLevel()
                if now <= base then Relevel(c, math.min(9990, base + math.max(1, l))) end
            end
        end
    end
end
function St.Window(w)
    if type(w) ~= "table" or not w.SetFrameStrata then return end
    if InCombatLockdown and InCombatLockdown() and w.IsProtected and w:IsProtected() then return end
    local ok, s = pcall(w.GetFrameStrata, w)
    if not ok or not LOWER[s] then return end   -- (a question, a full screen map: over everything anyway)
    pcall(function()
        local apart = s ~= "HIGH" and (RANK[s] or 0) < RANK.HIGH and Apart(w, s, {}, 0) or {}
        if s ~= "HIGH" then w:SetFrameStrata("HIGH") end
        if w.SetToplevel then w:SetToplevel(true) end
        if w.Raise then w:Raise() end
        if #apart > 0 then St.Together(w, apart, w:GetFrameLevel()) end
    end)
end
function St.IsWindow(f)
    local p = f.FormalizeDef
    return type(p) == "table" and (p.settings or p.offscreen) and not f.FormalizeSkin or false
end

local useCounter = 0
local START, LIMIT = 20, 9800

local function Span(f)
    local p = f.FormalizeDef
    return (type(p) == "table" and type(p.layers) == "table" and #p.layers or 0) * 12 + 60
end
local function Level(f) return math.max(0, math.floor(tonumber(f.FormalizeStack) or 0)) end
local function Strata(f)
    local ok, s = pcall(f.GetFrameStrata, f)
    return ok and tostring(s) or "MEDIUM"
end

-- Moves a frame and everything in it by the same number of frame levels.
function Relevel(f, level)
    local okL, cur = pcall(f.GetFrameLevel, f)
    if not okL or type(cur) ~= "number" or cur == level then return end
    local delta = level - cur
    local all = {}
    local function collect(fr, depth)
        if depth > 12 then return end
        local ok, lv = pcall(fr.GetFrameLevel, fr)
        if ok and type(lv) == "number" then all[#all + 1] = { fr, lv } end
        if fr.GetChildren then
            for _, c in ipairs({ fr:GetChildren() }) do if type(c) == "table" then collect(c, depth + 1) end end
        end
    end
    collect(f, 0)
    for _, e in ipairs(all) do pcall(e[1].SetFrameLevel, e[1], math.max(0, math.min(9999, e[2] + delta))) end
end

-- Every built parent frame of every design.
function St.Parents()
    local out = {}
    for _, layout in ipairs(S.layouts or {}) do
        -- (a window skin lies at the level of its window, Skins.lua: never moved here)
        for _, f in ipairs(layout.frames or {}) do if not f.FormalizeSkin then out[#out + 1] = f end end
    end
    return out
end

-- The frame levels each parent should have now: { [frame] = level }, and whether last used counted.
function St.Plan(frames)
    local groups, order = {}, {}
    for i, f in ipairs(frames) do
        f.FormalizeBuildOrder = f.FormalizeBuildOrder or i
        local s = Strata(f)
        if not groups[s] then groups[s] = {}; order[#order + 1] = s end
        table.insert(groups[s], f)
    end
    local plan, byUse = {}, true
    for _, s in ipairs(order) do
        local g = groups[s]
        table.sort(g, function(a, b)
            local la, lb = Level(a), Level(b)
            if la ~= lb then return la < lb end
            local ua, ub = a.FormalizeUsed or 0, b.FormalizeUsed or 0
            if ua ~= ub then return ua < ub end
            return a.FormalizeBuildOrder < b.FormalizeBuildOrder
        end)
        local total = START
        for _, f in ipairs(g) do total = total + Span(f) end
        if total <= LIMIT then
            local at = START
            for _, f in ipairs(g) do plan[f] = at; at = at + Span(f) end
        else
            -- too many to give each its own band: one band per Stack level
            byUse = false
            local at, band, bandStart, bandSpan = START, nil, START, 0
            for _, f in ipairs(g) do
                local l = Level(f)
                if l ~= band then
                    at = bandStart + bandSpan
                    band, bandStart, bandSpan = l, at, 0
                end
                plan[f] = math.min(bandStart, 9000)
                bandSpan = math.max(bandSpan, Span(f))
            end
            S.Debug("The " .. s .. " frames need more frame levels than the game has, so frames on the same Stack level there don't reorder when used.")
        end
    end
    return plan, byUse
end

local pending = false
function St.Restack()
    if InCombatLockdown and InCombatLockdown() then
        -- protected frames can't change level in combat: after it
        if not pending then pending = true; S.AfterCombat(function() pending = false; St.Restack() end) end
        local plan = St.Plan(St.Parents())
        for f, level in pairs(plan) do
            if not (f.IsProtected and f:IsProtected()) then Relevel(f, level) end
        end
        return
    end
    for f, level in pairs((St.Plan(St.Parents()))) do Relevel(f, level) end
end

-- A parent was used (clicked, opened): it goes on top of its Stack level.
function St.Touch(f)
    if type(f) ~= "table" then return end
    useCounter = useCounter + 1
    f.FormalizeUsed = useCounter
    St.Restack()
    if St.IsWindow(f) and f:IsShown() then St.Window(f) end
end

-- Hooks: every parent is touched when clicked; opening one by key touches it too.
local prevAfter = R.AfterParent
R.AfterParent = function(f)
    if prevAfter then prevAfter(f) end
    if f.HookScript and not f.FormalizeStackHooked then
        f.FormalizeStackHooked = true
        pcall(f.HookScript, f, "OnMouseDown", function(self) St.Touch(self) end)
    end
end
local prevOpened = S.SetOpened
S.SetOpened = function(key, on)
    local r = prevOpened(key, on)
    if on then
        for _, f in ipairs(St.Parents()) do if f.FormalizeKey == key then St.Touch(f) end end
    end
    return r
end
local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        local r = { prevApply(...) }
        pcall(St.Restack)
        return unpack(r, 1, table.maxn(r))
    end
end
