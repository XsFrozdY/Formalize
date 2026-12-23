-- Formalize: no odd quest log with search fields in the map window (checklist 4.12, U1 2.15).
-- Native: works without any design. Clients whose world map carries a quest log side panel
-- (QuestMapFrame, with a search box and filter buttons) get a clean map: the panel is closed
-- when the map opens and its search / filter pieces are made invisible and unclickable. The
-- quest log itself still opens on its own (L, or the quest list). Nothing is changed in combat,
-- and only alpha / mouse on Blizzard's own pieces (no keys written into them).
local S = Formalize
local M = {}
S.MapClean = M
local C = S.Config

if C then
    C.Define("map.cleanquest", { kind = "bool", default = true, label = "World map: no quest log panel or search fields", section = "general" })
end

local function On() return not C or C.Get("map.cleanquest") ~= false end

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
    local toggle = WorldMapFrame and rawget(WorldMapFrame, "SidePanelToggle")
    if type(toggle) == "table" and toggle.SetAlpha then toggle:SetAlpha(0); if toggle.EnableMouse then pcall(toggle.EnableMouse, toggle, false) end end
    M.applied = true
    return true
end

-- Setting turned off: the pieces come back.
function M.Restore()
    for _, o in ipairs(M.Pieces()) do
        o:SetAlpha(1)
        if o.EnableMouse then pcall(o.EnableMouse, o, true) end
    end
    local toggle = WorldMapFrame and rawget(WorldMapFrame, "SidePanelToggle")
    if type(toggle) == "table" and toggle.SetAlpha then toggle:SetAlpha(1); if toggle.EnableMouse then pcall(toggle.EnableMouse, toggle, true) end end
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
