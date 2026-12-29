-- Formalize: the settings window (/formalize settings and the minimap gear).
--
-- Its tabs, UI, Widgets, Components and one for every element, always show what the designs in use have
-- (Tabs.lua draws them; Homes.lua and Parts.lua say what is on them).
--   * A design's own Settings Window with control layers (designer props control.*, Controls.lua) is
--     used as designed. Lists bound to "ui", "widgets", "components" or "tabs" hold the tabs in it.
--   * One without control layers (older exports) is drawn as designed, with the tabs in its content box.
--   * Without one, /formalize settings opens a plain window with the tabs. So does /formalize ui,
--     widgets or components when the design's own window has no place for them.
-- Changes are saved per character. What moves secure frames waits for the end of combat.

local S = Formalize
local T = {}
S.Settings = T

local fallback

---------------------------------------------------------------------------
-- Changing a setting
---------------------------------------------------------------------------
local function Change(fn)
    if InCombatLockdown() then
        S.Print("Settings can't be changed in combat.")
        return
    end
    fn()
    S.ApplyActive(true)
end

local function GlobalScale()
    if S.GlobalScale then return S.GlobalScale() end
    return tonumber(FormalizeDB.globalScale) or 1
end

-- Entries: { kind = "parent"|"global", key, def, offscreen }
function T.GetHidden(e)
    if e.kind == "parent" and e.offscreen then return not S.IsOpened(e.key) end
    if e.kind == "parent" then return S.IsParentOff(e.key, e.def or S.DefByKey(e.key)) end
    return false
end

function T.GetScale(e)
    if e.kind == "parent" then return tonumber(FormalizeDB.parentScale[e.key]) or 1 end
    if e.kind == "global" then return GlobalScale() end
    return 1
end

function T.SetHidden(e, hide)
    if e.kind == "parent" and e.offscreen then
        S.SetOpened(e.key, not hide)
        return
    end
    Change(function()
        S.SetParentShown(e.key, e.def or S.DefByKey(e.key), not hide)
    end)
end

function T.SetScale(e, v)
    if e.kind == "global" then
        if S.Config and S.Config.Set then
            S.Config.Set("general.scale", v)
        else
            FormalizeDB.globalScale = v
            S.UpdateRootScale()
        end
        return
    end
    Change(function()
        v = math.floor((tonumber(v) or 1) * 100 + 0.5) / 100
        if v < 0.5 then v = 0.5 elseif v > 2 then v = 2 end
        if v == 1 then v = nil end
        FormalizeDB.parentScale[e.key] = v
    end)
end

-- Every parent of the designs in use, as rows (show + size): on screen, outside the page (to
-- open), turned off in the designer, window skins, and hidden ones.
function T.FrameEntries()
    local entries, seen = {}, {}
    -- in design order, shown or not, so rows don't move when a frame is turned off
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, f in ipairs(layout.frames or {}) do
                local def = f.FormalizeDef
                if not seen[f.FormalizeKey] and not f.FormalizeSettings and not def.FormalizeSuppressed and not f.FormalizePartyCell then
                    seen[f.FormalizeKey] = true
                    entries[#entries + 1] = { kind = "parent", def = def, offscreen = def.offscreen == true and not f.FormalizeSkin,
                        label = tostring(def.name or def.id) .. (f.FormalizeSkin and " (skin)" or ""), key = f.FormalizeKey,
                        design = layout.name }
                end
            end
        end
    end
    -- hidden frames of designs not in use any more are not built: list them so they can be shown again
    for key in pairs(FormalizeDB.parentHidden or {}) do
        if not seen[key] then
            seen[key] = true
            entries[#entries + 1] = { kind = "parent", label = tostring(key), key = key }
        end
    end
    return entries
end

---------------------------------------------------------------------------
-- A design's Settings Window parent. f = its frame, p = its table.
---------------------------------------------------------------------------
local function FindLayer(p, word)
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        local n = tostring(l.name or l.id or ""):lower()
        if n:find(word, 1, true) then return l end
    end
    return nil
end

function T.Attach(f, layout, p)
    f:EnableMouse(true)
    f:RegisterForDrag("LeftButton")
    f:SetScript("OnDragStart", function() if not InCombatLockdown() then f:StartMoving() end end)
    f:SetScript("OnDragStop", function() f:StopMovingOrSizing() end)

    -- A close button over a designed close picture (a layer named "close" that isn't a button layer).
    local cl = FindLayer(p, "close")
    if cl and tostring(cl.kind or ""):lower() ~= "button" then
        local close = CreateFrame("Button", nil, f)
        close:SetPoint("TOPLEFT", f, "TOPLEFT", cl.x or 0, -(cl.y or 0))
        close:SetSize(cl.w or 24, cl.h or 24)
        local hl = close:CreateTexture(nil, "HIGHLIGHT")
        hl:SetAllPoints()
        hl:SetColorTexture(1, 1, 1, 0.15)
        close:SetFrameLevel(f.FormalizeTopLevel or (f:GetFrameLevel() + 40))
        close:SetScript("OnClick", function() f:Hide() end)
    end

    -- The designed controls are the settings: nothing is drawn over them.
    if f.FormalizeCtl or (S.Controls and S.Controls.HasControls and S.Controls.HasControls(p)) then
        f.FormalizeDesigned = true
        f.FormalizePanel = { Refresh = function() S.Controls.Refresh(f) end }
        return
    end

    local kit = S.Controls and S.Controls.Kit(layout) or nil
    f.FormalizeSettingsKit = kit
    local area = FindLayer(p, "content")
    f.FormalizeSettingsArea = area and { area.x or 0, area.y or 0, area.w or p.w or 300, area.h or p.h or 300 }
        or { 12, 44, (p.w or 400) - 24, (p.h or 400) - 56 }
    local title = S.Tabs.Text(f, 14, kit)
    title:SetPoint("TOPLEFT", f, "TOPLEFT", 14, -12)
    title:SetText(tostring(p.name or "Settings"))
    local tl = FindLayer(p, "title")
    if tl then
        title:ClearAllPoints()
        title:SetPoint("LEFT", f, "TOPLEFT", (tl.x or 0) + 12, -((tl.y or 0) + (tl.h or 30) / 2))
    end
    if not cl then T.CloseButton(f, kit, f:GetFrameLevel() + 40) end
end

function T.CloseButton(f, kit, level)
    local close = CreateFrame("Button", nil, f)
    close:SetSize(22, 22)
    close:SetPoint("TOPRIGHT", f, "TOPRIGHT", -8, -8)
    close:SetFrameLevel(level)
    if not S.Tabs.Art(close, "close", kit) and not (S.Style and S.Style.Apply(close, "close", kit)) then
        local fs = S.Tabs.Text(close, 14, kit)
        fs:SetPoint("CENTER")
        fs:SetText("x")
    end
    local hl = close:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints()
    hl:SetColorTexture(1, 1, 1, 0.15)
    close:SetScript("OnClick", function() f:Hide() end)
    return close
end

-- The tabs in a window without designed controls (made when it is first opened).
local function EnsurePanel(f)
    if f.FormalizePanel then return end
    local a = f.FormalizeSettingsArea or { 12, 44, 376, 344 }
    local host = CreateFrame("Frame", nil, f)
    host:SetPoint("TOPLEFT", f, "TOPLEFT", a[1] + 6, -(a[2] + 6))
    host:SetSize(a[3] - 12, a[4] - 12)
    host:SetFrameLevel(f:GetFrameLevel() + 30)
    local pane = S.Tabs.New(host, a[3] - 12, a[4] - 12, f.FormalizeSettingsKit)
    f.FormalizePanes = { pane }
    f.FormalizePanel = { Refresh = pane.Show }
end

---------------------------------------------------------------------------
-- The plain window
---------------------------------------------------------------------------
local W, H = 780, 580
local function Fallback()
    if fallback then return fallback end
    local f = CreateFrame("Frame", "FormalizeSettingsWindow", UIParent)
    f:SetSize(W, H)
    f:SetPoint("CENTER")
    f:SetFrameStrata("HIGH")
    if f.SetToplevel then f:SetToplevel(true) end
    f:SetMovable(true)
    f:EnableMouse(true)
    f:RegisterForDrag("LeftButton")
    f:SetScript("OnDragStart", f.StartMoving)
    f:SetScript("OnDragStop", f.StopMovingOrSizing)
    f:SetClampedToScreen(true)
    local kit = S.Controls and S.Controls.Kit(nil) or nil
    S.Tabs.Art(f, "panel", kit, 0.075, 0.09, 0.11, 0.97)
    local title = S.Tabs.Text(f, 15, kit)
    title:SetPoint("TOPLEFT", 16, -14)
    title:SetText("Formalize settings")
    T.CloseButton(f, kit, f:GetFrameLevel() + 20)
    if type(UISpecialFrames) == "table" then table.insert(UISpecialFrames, "FormalizeSettingsWindow") end
    f:Hide()
    local host = CreateFrame("Frame", nil, f)
    host:SetPoint("TOPLEFT", 12, -42)
    host:SetSize(W - 24, H - 54)
    f.pane = S.Tabs.New(host, W - 24, H - 54, kit)
    fallback = f
    return f
end

function T.Refresh()
    S.Tabs.RefreshAll()
    if S.Controls and S.Controls.RefreshAll then pcall(S.Controls.RefreshAll) end
end

---------------------------------------------------------------------------
-- Opening
---------------------------------------------------------------------------
-- The Settings Window of the designs in use, or nil.
local function Designed()
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            for _, f in ipairs(layout.frames or {}) do
                if f.FormalizeSettings and not f.FormalizeDef.FormalizeSuppressed then return f end
            end
        end
    end
end
local function ShowDesigned(f)
    EnsurePanel(f)
    S.Render.Position(f)
    f:Show()
    if S.Stack then S.Stack.Touch(f) end
    f.FormalizePanel.Refresh()
end

function T.Toggle()
    local window = Designed()
    if window then
        if window:IsShown() then window:Hide() return end
        if InCombatLockdown() then S.Print("The settings window can't open in combat.") return end
        ShowDesigned(window)
        return
    end
    if fallback and fallback:IsShown() then fallback:Hide() return end
    Fallback():Show()
    fallback.pane.Show()
end

-- Opens a tab ("ui", "widgets", "components" or an element's, Homes.lua), at a Widget (its frame key) and a part
-- of it (its id): in the design's own window when it has the tab, else in the plain one. An open window only
-- changes its tab. In combat a closed one can't open: it says so, and opens when the fight is over.
local later = CreateFrame("Frame")
later:SetScript("OnEvent", function(self)
    self:UnregisterEvent("PLAYER_REGEN_ENABLED")
    local w = self.want
    self.want = nil
    if w then T.OpenTab(w[1], w[2], w[3]) end
end)
T.later = later
function T.OpenTab(tab, widget, part)
    local f = Designed()
    if InCombatLockdown() and not ((f and f:IsShown()) or (fallback and fallback:IsShown())) then
        S.Print("The settings window can't open in combat. It opens when the fight is over.")
        later.want = { tab, widget, part }
        later:RegisterEvent("PLAYER_REGEN_ENABLED")
        return false
    end
    later.want = nil
    if f then
        EnsurePanel(f)
        for _, pane in ipairs(f.FormalizePanes or {}) do
            if not pane.only or pane.only == tab or (pane.only == "widgets" and S.Homes.Element(tab)) then
                if not f:IsShown() then ShowDesigned(f) end
                if pane.page then S.Controls.SelectPage(f, pane.page) end
                pane.Select(tab, widget, part)
                return true
            end
        end
    end
    Fallback():Show()
    fallback.pane.Select(tab, widget, part)
    return true
end
-- The right-click menu's "Open this widget's / window's settings". Returns true when it opened.
-- The one way every right-click menu takes: `what` is a Widget's frame key, or an element's id ("meter").
-- A Widget that is no element (a panel, a clock) has its own page on the Widgets tab.
function T.OpenFor(what)
    if S.Homes.Element(what) then return T.OpenTab(what) end
    local id
    for _, w in ipairs(S.Homes.Widgets()) do
        if w.f.FormalizeKey == what and not w.f.FormalizeSkin then id = S.Homes.ElementOf(w.f.FormalizeDef) end
    end
    return T.OpenTab(id or "widgets", what)
end
