-- Formalize: the in-game right-click menu of every widget and window (checklist 4.1).
--   Open this widget's / window's settings   (its element's tab: Unit Frames, Chat, ...; else the Widgets tab, at it)
--   Move unlock / Move lock                  (whichever fits: /formalize unlock / lock)
--   Reset its position
--   Fade when out of combat / Stop fading it   (Fade.lua)
-- Right-click opens it. On unit frames right-click stays the game's own unit menu (nothing
-- Blizzard provides is taken away), so there it's Shift+right-click. Frames that don't take the
-- mouse (pure pictures, so camera turning still works over them) get it through their mover
-- while unlocked. There is no undock in game: a frame only moves and locks inside WoW's window.

local S = Formalize
local M = {}
S.FrameMenu = M

local function IsWindow(f)
    local p = f.FormalizeDef or {}
    if f.FormalizeSettings or f.FormalizeSkin or p.settings or p.skin then return true end
    local t = tostring(p.type or ""):lower()
    return t:find("window", 1, true) ~= nil
end
M.IsWindow = IsWindow

function M.Items(f)
    local kind = IsWindow(f) and "window" or "widget"
    return {
        { value = "settings", label = "Open this " .. kind .. "'s settings" },
        { value = S.unlocked and "lock" or "unlock", label = S.unlocked and "Move lock" or "Move unlock" },
        { value = "reset", label = "Reset its position" },
        { value = "fade", label = (S.Fade and S.Fade.IsChosen(f.FormalizeKey) and "Stop fading it" or "Fade when out of combat") },
    }
end

function M.Do(f, v)
    if v == "settings" then
        if S.Settings and S.Settings.OpenFor then S.Settings.OpenFor(f.FormalizeKey) end
    elseif v == "unlock" or v == "lock" then
        if InCombatLockdown() then S.Print("You can't do that in combat.") return end
        S.Render.SetUnlocked(v == "unlock")
    elseif v == "fade" then
        if S.Fade then S.Fade.Toggle(f) end
    elseif v == "reset" then
        if InCombatLockdown() then S.Print("You can't do that in combat.") return end
        if FormalizeDB.offsets then FormalizeDB.offsets[S.UiTab and S.UiTab.OffsetKey(f) or f.FormalizeKey] = nil end
        S.Render.Position(f)
    end
end

function M.Open(f, anchor)
    if not (f and f.FormalizeDef) then return end
    local items = M.Items(f)
    M.last = { frame = f, items = items }
    if S.Controls and S.Controls.OpenMenu then
        local kit = S.Style and S.Style.Get and (S.Style.Get(f.FormalizeLayout) or (S.Style.Active and S.Style.Active())) or nil
        S.Controls.OpenMenu(anchor or f, items, nil, function(v) M.Do(f, v) end, kit, f.FormalizeLayout)
    end
end

-- The right-click (Shift+right-click on unit frames) of a frame that takes the mouse.
function M.Attach(f)
    if type(f) ~= "table" or f.FormalizeMenuHooked or not f.HookScript then return end
    local unit = false
    if f.GetAttribute then
        local ok, t2 = pcall(f.GetAttribute, f, "type2")
        unit = ok and t2 == "togglemenu"
    end
    local mouse = unit
    if not mouse and f.IsMouseEnabled then
        local ok, on = pcall(f.IsMouseEnabled, f)
        mouse = ok and on == true
    end
    if not mouse then return end
    if unit then
        if InCombatLockdown() then return end   -- (tried again at the next build)
        -- Shift+right-click does nothing secure, so it opens this menu instead of the unit menu
        pcall(f.SetAttribute, f, "shift-type2", "")
    end
    f.FormalizeMenuHooked = true
    f.FormalizeMenuShift = unit
    f:HookScript("OnMouseUp", function(self, button)
        if button ~= "RightButton" then return end
        if self.FormalizeMenuShift and not (IsShiftKeyDown and IsShiftKeyDown()) then return end
        M.Open(self)
    end)
end

function M.AttachAll()
    for _, f in ipairs(S.parents or {}) do pcall(M.Attach, f) end
end

local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        local r = { prevApply(...) }
        pcall(M.AttachAll)
        return unpack(r, 1, table.maxn(r))
    end
end
