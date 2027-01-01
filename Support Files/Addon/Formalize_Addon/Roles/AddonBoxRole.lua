-- Formalize: addon box (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- Other addons' minimap buttons (LibDBIcon and friends) gathered in a grid inside the box.
-- Formalize's own Minimap children (zoom, tracking, mail...) are left alone.
local SKIP = { MinimapZoomIn = true, MinimapZoomOut = true, MiniMapTracking = true, MiniMapMailFrame = true,
               MinimapBackdrop = true, GameTimeFrame = true, TimeManagerClockButton = true, MiniMapWorldMapButton = true,
               QueueStatusMinimapButton = true, QueueStatusButton = true, MiniMapLFGFrame = true, MinimapCluster = true, MinimapZoneTextButton = true,
               MinimapToggleButton = true, ExpansionLandingPageMinimapButton = true, GarrisonLandingPageMinimapButton = true,
               MiniMapBattlefieldFrame = true, MiniMapInstanceDifficulty = true, AddonCompartmentFrame = true }
local function AddonButtons()
    local list, seen = {}, {}
    local function Take(f)
        if seen[f] then return end
        local name = f.GetName and f:GetName()
        if not name or SKIP[name] or name:find("^Formalize") then return end
        if f:GetObjectType() ~= "Button" and not name:find("^LibDBIcon") then return end
        if not (name:find("^LibDBIcon10_") or name:find("Minimap") or name:find("MinimapButton")) then return end
        seen[f] = true
        if f.IsShown and not f:IsShown() then return end   -- (its addon hid it: no gap for it)
        list[#list + 1] = f
    end
    for _, holder in ipairs({ Minimap, MinimapBackdrop, MinimapCluster }) do
        if holder and holder.GetChildren then
            for _, f in ipairs({ holder:GetChildren() }) do pcall(Take, f) end
        end
    end
    table.sort(list, function(a, b) return a:GetName() < b:GetName() end)
    return list
end
X.AddonButtons = AddonButtons   -- (also the native addon box, AddonBox.lua)

-- Lays the buttons out in rows from the top left of `host`, all the same size and right beside each other, whatever size
-- or scale their addons gave them. taken[button] = { parent, scale } remembers what to give back. Returns w, h.
-- Those addons put their button on the rim of the minimap again whenever they feel like it; while it is in a box it goes
-- straight back to its place there.
local laying, watched, last = false, setmetatable({}, { __mode = "k" }), setmetatable({}, { __mode = "k" })
local function Watch(f)
    if watched[f] or not hooksecurefunc then return end
    watched[f] = true
    local soon
    pcall(hooksecurefunc, f, "SetPoint", function(self)
        if laying or soon then return end
        local host = self:GetParent()
        if not host or not last[host] then return end
        soon = true
        S.After(0, function()
            soon = false
            local q = last[host]
            if q and self:GetParent() == host and not InCombatLockdown() then X.LayAddonButtons(host, unpack(q, 1, 6)) end
        end)
    end)
end
function X.LayAddonButtons(host, list, taken, per, size, gap, pad)
    last[host] = { list, taken, per, size, gap, pad }
    laying = true
    for i, f in ipairs(list) do
        if f:GetParent() == host or not taken[f] then Watch(f) end
        if not taken[f] then taken[f] = { parent = f:GetParent(), scale = f:GetScale(), points = {} } end
        if f:GetParent() ~= host then f:SetParent(host) end
        local w = tonumber(f:GetWidth()) or 0
        local k = w > 1 and size / w or 1
        f:SetScale(k)
        f:SetAlpha(1)
        f:ClearAllPoints()
        f:SetPoint("CENTER", host, "TOPLEFT", (pad + size / 2 + ((i - 1) % per) * (size + gap)) / k, -(pad + size / 2 + math.floor((i - 1) / per) * (size + gap)) / k)
        f:SetFrameStrata(host:GetFrameStrata())
        f:SetFrameLevel(host:GetFrameLevel() + 2)
    end
    laying = false
    local cols, rows = math.min(per, #list), math.ceil(#list / per)
    if #list == 0 then return 0, 0 end
    return 2 * pad + cols * (size + gap) - gap, 2 * pad + rows * (size + gap) - gap
end
X.Define("addonbox", {
    build = function(e) e.taken = {} end,
    preview = function(e) local t = X.Text(e, 11); t:SetPoint("CENTER"); t:SetText("Addon buttons") end,
    events = { "PLAYER_ENTERING_WORLD", "ADDON_LOADED" },
    poll = "slow",
    update = function(e)
        if InCombatLockdown and InCombatLockdown() then return end
        local f = e.lf:GetParent()
        if e.lf.FormalizeDisabled or (f and f.FormalizeDef and not f.FormalizeOn) then return end
        local list, had = AddonButtons(), {}
        for f in pairs(e.taken) do if f:GetParent() == e.lf and f:IsShown() then had[#had + 1] = f end end
        for _, f in ipairs(list) do had[#had + 1] = f end
        table.sort(had, function(a, b) return a:GetName() < b:GetName() end)
        local size, gap = 28, 3
        local w, h = X.LayAddonButtons(e.lf, had, e.taken, math.max(1, math.floor((e.w - 4 + gap) / (size + gap))), size, gap, 2)
        X.Fit(e.lf, w, h)
    end,
})
