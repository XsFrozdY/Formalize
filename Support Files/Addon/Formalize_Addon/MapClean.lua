-- Formalize: a world map without the quest log beside it, for who wants that (off unless chosen: the log and the
-- button that opens and closes it belong to the map). Native: works without any design. Turned on, the panel
-- (QuestMapFrame, with a search box and filter buttons) is closed when the map opens and its search / filter pieces
-- are made invisible and unclickable. The button at the map's edge stays, so the log can still be opened. Nothing is changed in combat,
-- and only alpha / mouse on Blizzard's own pieces (no keys written into them).
local S = Formalize
local M = {}
S.MapClean = M
local C = S.Config

if C then
    C.Define("map.cleanquest", { kind = "bool", default = false, label = "World map: open without the quest log", section = "general" })
end

local function On() return not C or C.Get("map.cleanquest") == true end

-- the search / filter pieces inside the map's quest panel (the names differ between clients)
function M.Pieces()
    local list = {}
    local qsf = rawget(_G, "QuestScrollFrame")
    local qmf = rawget(_G, "QuestMapFrame")
    local function add(o) if type(o) == "table" and o.SetAlpha then list[#list + 1] = o end end
    if type(qsf) == "table" then
        add(rawget(qsf, "SearchBox")); add(rawget(qsf, "SettingsDropdown")); add(rawget(qsf, "FilterButton"))
    end
    if type(qmf) == "table" then add(rawget(qmf, "SearchBox")); add(rawget(qmf, "FilterButton")) end
    add(rawget(_G, "WorldMapFrameSearchBox"))
    return list
end

function M.Apply()
    if not On() or (InCombatLockdown and InCombatLockdown()) then return false end
    for _, o in ipairs(M.Pieces()) do
        o:SetAlpha(0)
        if o.EnableMouse then pcall(o.EnableMouse, o, false) end
        if o.ClearFocus then pcall(o.ClearFocus, o) end
    end
    local qmf = rawget(_G, "QuestMapFrame")
    if type(qmf) == "table" and qmf.IsShown and qmf:IsShown() then
        -- close the side panel the way the map's own toggle does
        if type(QuestMapFrame_Hide) == "function" then pcall(QuestMapFrame_Hide)
        elseif qmf.Hide then pcall(qmf.Hide, qmf) end
    end
    M.applied = true
    return true
end

-- Setting turned off: the pieces come back.
function M.Restore()
    for _, o in ipairs(M.Pieces()) do
        o:SetAlpha(1)
        if o.EnableMouse then pcall(o.EnableMouse, o, true) end
    end
    M.applied = false
end

local hooked = false
function M.Hook()
    if hooked or type(WorldMapFrame) ~= "table" or not WorldMapFrame.HookScript then return end
    hooked = true
    WorldMapFrame:HookScript("OnShow", function() pcall(M.Apply) end)
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
pcall(ev.RegisterEvent, ev, "ADDON_LOADED")
ev:SetScript("OnEvent", function(_, e, name)
    if e == "PLAYER_LOGIN" or name == "Blizzard_WorldMap" then M.Hook() end
end)
if C and C.OnChange then
    C.OnChange("map.cleanquest", function() if On() then pcall(M.Apply) else pcall(M.Restore) end end)
end
