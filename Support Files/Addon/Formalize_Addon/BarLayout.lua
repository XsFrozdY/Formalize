-- Formalize: where the game's own action bars stand (checklist 4.6). Works with or without a design:
-- only bars no Formalize Action Bar shows are placed (a design's bars stand where they were designed).
--   bars.layout   "" (not chosen: asked once at the first login), "blizzard", "narrow", "wide"
--   bars.rows     how many rows the middle bars may have (Stacked Narrow 1-4, Stacked Wide 1-2)
-- Stacked Narrow: one column; the menu left of bar 1, the bags right of it.
-- Stacked Wide:   two columns, 1 and 3 on the left, 2 and 4 on the right; bags, menu and meter one
--                 under the other in the bottom right corner.
-- Growth: one bar is centred; the second splits the row in the middle; the third goes centred on top;
-- the fourth splits that row. What the rows can't hold goes to the right, then to the left.
-- Both: bars 7 and 8 stand at the far left, 5 and 6 at the far right; the quest tracker docks to them,
-- without them it stands at the edge itself.
-- The bars' end art is made invisible (opacity 0) in both, and in Blizzard's own layout while a
-- Formalize Action Bar is in use.
-- Everything is moved out of combat only. Blizzard's frames are never hidden or re-parented here, and
-- what was moved goes back when the layout is Blizzard's again.
local S = Formalize
local R, C = S.Render, S.Config
local B = {}
S.BarLayout = B

local GAP, EDGE = 6, 4
B.FRAMES = {
    { "MainActionBar", "MainMenuBar" }, { "MultiBarBottomLeft" }, { "MultiBarBottomRight" }, { "MultiBarRight" },
    { "MultiBarLeft" }, { "MultiBar5" }, { "MultiBar6" }, { "MultiBar7" },
}
B.BUTTONS = { "ActionButton", "MultiBarBottomLeftButton", "MultiBarBottomRightButton", "MultiBarRightButton",
    "MultiBarLeftButton", "MultiBar5Button", "MultiBar6Button", "MultiBar7Button" }
local END_ART = { "MainActionBar.EndCaps", "MainMenuBar.EndCaps", "MainMenuBarLeftEndCap", "MainMenuBarRightEndCap" }

if C then
    C.Define("bars.layout", { kind = "choice", default = "", label = "The game's action bars", section = "actionbars",
        choices = { { value = "blizzard", label = "Blizzard" }, { value = "narrow", label = "Stacked Narrow" }, { value = "wide", label = "Stacked Wide" } } })
    C.Define("bars.rows", { kind = "number", default = 4, min = 1, max = 4, step = 1, label = "Rows of bars", section = "actionbars",
        shown = function() local v = C.Get("bars.layout") return v == "narrow" or v == "wide" end })
end

local function Path(name)
    local at = _G
    for part in name:gmatch("[^%.]+") do
        if type(at) ~= "table" then return nil end
        at = at[part]
    end
    return type(at) == "table" and at.SetAlpha and at or nil
end

---------------------------------------------------------------------- the plan (no frames: numbers only)
-- has = { [bar] = true }, w and h = a horizontal bar. Out: { [bar] = { point, x, y, vertical } } from the
-- same point of the screen; .left and .right = the middle block's edges; .leftW / .rightW = the sides.
function B.Plan(kind, rows, has, w, h)
    local out = {}
    if kind ~= "narrow" and kind ~= "wide" then return out end
    local mid = {}
    for bar = 1, 4 do if has[bar] then mid[#mid + 1] = bar end end
    rows = math.max(1, math.min(kind == "wide" and 2 or 4, math.floor(tonumber(rows) or 4)))
    local left, right = 0, 0
    local function put(bar, x, row)
        out[bar] = { "BOTTOM", x, EDGE + row * (h + GAP) }
        if row == 0 then left, right = math.min(left, x - w / 2), math.max(right, x + w / 2) end
    end
    local step, i = w + GAP, 1
    if kind == "narrow" then
        while i <= #mid and i <= rows do put(mid[i], 0, i - 1); i = i + 1 end
        local column = 1                                   -- the right column, then the left one
        while i <= #mid do
            for row = 0, rows - 1 do
                if mid[i] then put(mid[i], column * step, row); i = i + 1 end
            end
            column = -column
        end
    else
        local row = 0
        while i <= #mid and row < rows do
            if mid[i + 1] then
                put(mid[i], -step / 2, row); put(mid[i + 1], step / 2, row)
            else put(mid[i], 0, row) end
            i, row = i + 2, row + 1
        end
        local side = 1
        while i <= #mid do put(mid[i], side * step * 1.5, 0); side = -side; i = i + 1 end
    end
    local function sides(bars, point, dir)
        local at = EDGE
        for _, bar in ipairs(bars) do
            if has[bar] then out[bar] = { point, dir * at, 0, true }; at = at + h + GAP end
        end
        return at > EDGE and at or 0
    end
    out.leftW = sides({ 7, 8 }, "LEFT", 1)
    out.rightW = sides({ 6, 5 }, "RIGHT", -1)
    out.left, out.right = left, right
    return out
end

---------------------------------------------------------------------- moving, and moving back
local moved = setmetatable({}, { __mode = "k" })   -- frame -> { points, size }
local busy = false
B.moved = moved

local function Setter(f) return f.SetPointBase or f.SetPoint end
local function Clearer(f) return f.ClearAllPointsBase or f.ClearAllPoints end
local function Remember(f)
    if moved[f] then return end
    local m = { points = {} }
    local ok, n = pcall(f.GetNumPoints, f)
    for i = 1, (ok and tonumber(n)) or 0 do m.points[i] = { f:GetPoint(i) } end
    local okS, w, h = pcall(f.GetSize, f)
    if okS then m.w, m.h = w, h end
    moved[f] = m
    -- the game (Edit Mode, a new bar) puts it back: placed again right after
    if hooksecurefunc and f.SetPoint and not B.hooked[f] then
        B.hooked[f] = true
        pcall(hooksecurefunc, f, "SetPoint", function() if not busy and moved[f] then B.Later() end end)
        if f.HookScript then
            pcall(f.HookScript, f, "OnShow", function() B.Later() end)
            pcall(f.HookScript, f, "OnHide", function() B.Later() end)
        end
    end
end
B.hooked = setmetatable({}, { __mode = "k" })

local function Place(f, point, to, toPoint, x, y)
    Remember(f)
    Clearer(f)(f)
    Setter(f)(f, point, to, toPoint, x, y)
end

local function PutBack()
    for f, m in pairs(moved) do
        moved[f] = nil
        if #m.points > 0 then
            pcall(Clearer(f), f)
            for _, p in ipairs(m.points) do pcall(Setter(f), f, unpack(p, 1, 5)) end
        end
        if m.sized and m.w and m.h then pcall(f.SetSize, f, m.w, m.h) end
    end
end

---------------------------------------------------------------------- the end art
local art = setmetatable({}, { __mode = "k" })   -- texture or frame -> the opacity it had
local function EndArt(off)
    for _, n in ipairs(END_ART) do
        local t = Path(n)
        if t then
            if off then
                if art[t] == nil then art[t] = t:GetAlpha() or 1 end
                t:SetAlpha(0)
            elseif art[t] ~= nil then t:SetAlpha(art[t]); art[t] = nil end
        end
    end
end
function B.DesignHasBar()   -- a Formalize Action Bar of a design in use
    for _, layout in ipairs(S.layouts or {}) do
        if not S.IsActive or S.IsActive(layout) then
            for _, p in ipairs(layout.parents or {}) do
                for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
                    if tostring(l.kind or ""):lower() == "actionbar" then return true end
                end
            end
        end
    end
    return false
end

---------------------------------------------------------------------- applying
local function Hidden(names)
    for _, n in ipairs(names) do if R and R.hidden and R.hidden[n] then return true end end
    return false
end
local function BarFrame(bar)
    if Hidden(B.FRAMES[bar]) then return nil end   -- a design shows this bar
    for _, n in ipairs(B.FRAMES[bar]) do
        local f = _G[n]
        if type(f) == "table" and f.SetPoint and f.IsShown and f:IsShown() then return f end
    end
end
-- a button, or the container the newer clients put it in
local function Cell(bar, i)
    local b = _G[B.BUTTONS[bar] .. i]
    if type(b) ~= "table" then return nil end
    return type(b.container) == "table" and b.container.SetPoint and b.container or b
end
local function Arrange(bar, f, size, gap, vertical)
    for i = 1, 12 do
        local c = Cell(bar, i)
        if c then
            local at = (i - 1) * (size + gap)
            Place(c, "TOPLEFT", f, "TOPLEFT", vertical and 0 or at, vertical and -at or 0)
        end
    end
    Remember(f)
    moved[f].sized = true
    local long = 12 * size + 11 * gap
    f:SetSize(vertical and size or long, vertical and long or size)
end

-- The top of what stands in the bottom right corner already (the meter), so the menu goes above it.
function B.MeterTop()
    local top, W = 0, UIParent:GetWidth() or 0
    local function look(f)
        if type(f) ~= "table" or not f.IsShown or not f:IsShown() then return end
        local r, b, t = f:GetRight(), f:GetBottom(), f:GetTop()
        if type(r) == "number" and type(b) == "number" and type(t) == "number" and r > W * 0.8 and b < 60 then top = math.max(top, t) end
    end
    look(_G.DamageMeter)
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local p = f.FormalizeDef
            for _, l in ipairs(type(p) == "table" and type(p.layers) == "table" and p.layers or {}) do
                if tostring(l.kind or ""):lower() == "meter" then look(f) break end
            end
        end
    end
    return top
end

local waiting = false
function B.Apply()
    local kind = C and C.Get("bars.layout") or ""
    local stacked = kind == "narrow" or kind == "wide"
    if InCombatLockdown and InCombatLockdown() then
        if not waiting then waiting = true; S.AfterCombat(function() waiting = false; B.Apply() end) end
        return false
    end
    busy = true
    local ok, err = pcall(function()
        PutBack()
        EndArt(stacked or B.DesignHasBar())
        if not stacked then return end
        local has, frames = {}, {}
        for bar = 1, 8 do frames[bar] = BarFrame(bar); has[bar] = frames[bar] ~= nil end
        local first = Cell(1, 1)
        local size = first and first.GetWidth and tonumber(first:GetWidth()) or 0
        if size < 10 then size = 45 end
        local gap = 2
        local w, h = 12 * size + 11 * gap, size
        local plan = B.Plan(kind, C.Get("bars.rows"), has, w, h)
        for bar = 1, 8 do
            local p = plan[bar]
            if p then
                Arrange(bar, frames[bar], size, gap, p[4])
                Place(frames[bar], p[1], UIParent, p[1], p[2], p[3])
            end
        end
        -- the bags and the menu
        local bags = not Hidden({ "BagsBar" }) and _G.BagsBar or nil
        local menuName = _G.MicroMenuContainer and "MicroMenuContainer" or "MicroMenu"
        local menu = not Hidden({ "MicroMenuContainer", "MicroMenu" }) and _G[menuName] or nil
        if kind == "narrow" then
            if bags then Place(bags, "BOTTOMLEFT", UIParent, "BOTTOM", plan.right + GAP, EDGE) end
            if menu then Place(menu, "BOTTOMRIGHT", UIParent, "BOTTOM", plan.left - GAP, EDGE) end
        else
            local y, x = B.MeterTop(), -(plan.rightW + EDGE)
            y = y > 0 and y + GAP or EDGE
            if menu then Place(menu, "BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", x, y); y = y + (tonumber(menu:GetHeight()) or 32) + GAP end
            if bags then Place(bags, "BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", x, y) end
        end
        -- the quest tracker, under the minimap, beside bars 5 and 6 or at the edge
        local names = { "ObjectiveTrackerFrame", "QuestWatchFrame", "WatchFrame" }
        for _, n in ipairs(names) do
            local f = _G[n]
            if type(f) == "table" and f.SetPoint and not Hidden(names) then
                local map = _G.MinimapCluster or _G.Minimap
                local bottom, top = map and map.GetBottom and tonumber(map:GetBottom()), tonumber(UIParent:GetHeight()) or 768
                local y = bottom and bottom > 0 and bottom < top and (bottom - top) - GAP or -260
                Place(f, "TOPRIGHT", UIParent, "TOPRIGHT", -(plan.rightW + EDGE), y)
                break
            end
        end
        B.plan = plan
    end)
    busy = false
    if not ok then S.Debug("Action bar layout: " .. tostring(err)) end
    return ok
end

local soon = false
function B.Later()
    if soon or busy then return end
    soon = true
    local function go() soon = false; B.Apply() end
    if C_Timer and C_Timer.After then C_Timer.After(0, go) else go() end
end

---------------------------------------------------------------------- the first login: which one?
local ask
function B.Choose()
    local UI = S.Designs and S.Designs.UI
    if not UI then return nil end
    if not ask then
        ask = UI.Window("FormalizeBarLayout", 420, 214, "Action bar layout")
        local t = UI.Text(ask, 13)
        t:SetPoint("TOPLEFT", ask, "TOPLEFT", 16, -44)
        t:SetPoint("TOPRIGHT", ask, "TOPRIGHT", -16, -44)
        t:SetJustifyH("LEFT")
        if t.SetWordWrap then t:SetWordWrap(true) end
        t:SetText("How should the game's action bars stand? You can change it any time under Action Bars in the settings.")
        ask.picks = {}
        for i, q in ipairs({ { "blizzard", "Blizzard" }, { "narrow", "Stacked Narrow" }, { "wide", "Stacked Wide" } }) do
            local b = UI.Button(ask, q[2], 240, 28, function() C.Set("bars.layout", q[1]); ask:Hide() end)
            b:SetPoint("TOP", ask, "TOP", 0, -86 - (i - 1) * 36)
            ask.picks[q[1]] = b
        end
        ask.close:SetScript("OnClick", function() C.Set("bars.layout", "blizzard"); ask:Hide() end)
        if S.Skins and S.Skins.WindowMade then pcall(S.Skins.WindowMade) end
    end
    ask:Show()
    return ask
end

if C then
    C.OnChange("bars.layout", function()
        if S.UiTab and S.UiTab.FollowBars then S.UiTab.FollowBars(C.Get("bars.layout")) end
        B.Apply()
    end)
    C.OnChange("bars.rows", function() B.Apply() end)
end
local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        local r = { prevApply(...) }
        B.Later()
        return unpack(r, 1, table.maxn(r))
    end
end
local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "EDIT_MODE_LAYOUTS_UPDATED", "UI_SCALE_CHANGED", "DISPLAY_SIZE_CHANGED", "ACTIONBAR_SHOWGRID" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, event)
    if event == "PLAYER_ENTERING_WORLD" and C and C.Get("bars.layout") == "" and not B.asked then
        B.asked = true
        local function go() if C.Get("bars.layout") == "" and not (InCombatLockdown and InCombatLockdown()) then B.Choose() end end
        if C_Timer and C_Timer.After then C_Timer.After(4, go) else go() end
    end
    B.Later()
end)
