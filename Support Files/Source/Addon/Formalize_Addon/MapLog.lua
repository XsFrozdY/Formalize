-- Formalize: the world map and the quest log are one window on WoW Forever, whatever opens it. The game remembers in two
-- console variables whether the log lies beside the map (questLogOpen) and whether the map fills the screen, where it has
-- no log (miniWorldMap). Both are kept so that the log is always there, and the buttons that part the two are put out of
-- use. The game's own code opens and closes everything: anything an addon opened there would block the map's pins in combat.
-- The map's own close button is kept in sight, over every picture that lies there.
local S = Formalize
local M = {}
S.MapLog = M

local KEEP = { questLogOpen = "1", miniWorldMap = "1" }
local function Call(fn, ...) if type(fn) == "function" then local ok, a, b = pcall(fn, ...) if ok then return a, b end end end
local function Key(o, ...)
    for _, k in ipairs({ ... }) do
        if type(o) ~= "table" then return nil end
        o = rawget(o, k)
    end
    return type(o) == "table" and o or nil
end

-- (a client whose map has no log beside it is left as it is)
function M.Has() return type(rawget(_G, "QuestMapFrame")) == "table" and Key(_G, "WorldMapFrame") ~= nil end

function M.Keep()
    if not M.Has() then return end
    local get, set = C_CVar and C_CVar.GetCVar or GetCVar, C_CVar and C_CVar.SetCVar or SetCVar
    for name, v in pairs(KEEP) do
        local now = Call(get, name)
        if now ~= nil and now ~= v then Call(set, name, v) end
    end
end

-- Out of sight and out of reach (nothing else about the game's button changes).
local function Away(o)
    if type(o) ~= "table" or not o.SetAlpha then return end
    if o:GetAlpha() ~= 0 then o:SetAlpha(0) end
    if o.EnableMouse then pcall(o.EnableMouse, o, false) end
    for _, c in ipairs({ o:GetChildren() }) do if c.EnableMouse then pcall(c.EnableMouse, c, false) end end
end

function M.Close()
    local map = Key(_G, "WorldMapFrame")
    return map and (Key(map, "BorderFrame", "CloseButton") or Key(map, "CloseButton") or Key(_G, "WorldMapFrameCloseButton")), map
end

function M.Apply()
    if not M.Has() or (InCombatLockdown and InCombatLockdown()) then return false end
    local close, map = M.Close()
    Away(Key(map, "SidePanelToggle"))
    Away(Key(map, "BorderFrame", "MaximizeMinimizeFrame") or Key(map, "MaximizeMinimizeFrame"))
    if close then
        local Y = S.Style
        if Y and Y.Unstrip then Y.Unstrip(close) local b = Key(map, "BorderFrame") if b then Y.Unstrip(b) end end
        if not close:IsShown() then close:Show() end
        close:SetAlpha(1)
        pcall(close.EnableMouse, close, true)
        if close.SetFrameStrata then
            close:SetFrameStrata("DIALOG")
            close:SetFrameLevel(900)
        end
        local art = Y and Y.Art and Y.Art(close, "close")
        if art then art:SetFrameStrata("DIALOG") art:SetFrameLevel(900) art:SetAlpha(1) art:Show() end
    end
    return true
end

local hooked = false
function M.Hook()
    local map = Key(_G, "WorldMapFrame")
    if not M.Has() then return end
    M.Keep()
    if hooked or not map.HookScript then return end
    hooked = true
    local function again() M.Keep() S.After(0, function() pcall(M.Apply) end) end
    map:HookScript("OnShow", function()
        again()
        S.After(0.3, function() pcall(M.Apply) end)   -- (after what dresses the window: Skins.lua, other addons)
    end)
    map:HookScript("OnHide", M.Keep)
    for _, fn in ipairs({ "SetDisplayState", "HandleUserActionToggleSidePanel", "HandleUserActionMaximizeSelf", "HandleUserActionMinimizeSelf", "SynchronizeDisplayState" }) do
        if type(map[fn]) == "function" then pcall(hooksecurefunc, map, fn, again) end
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_LOGIN", "ADDON_LOADED", "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e, name)
    if e == "PLAYER_REGEN_ENABLED" then
        local map = Key(_G, "WorldMapFrame")
        if map and map:IsShown() then pcall(M.Apply) end
    elseif e ~= "ADDON_LOADED" or name == "Blizzard_WorldMap" or name == "Blizzard_UIPanels_Game" then pcall(M.Hook) end
end)
