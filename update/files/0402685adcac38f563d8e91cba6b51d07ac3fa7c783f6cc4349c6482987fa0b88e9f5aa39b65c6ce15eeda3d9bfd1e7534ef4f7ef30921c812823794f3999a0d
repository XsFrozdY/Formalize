-- Formalize: addon box (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- Other addons' minimap buttons (LibDBIcon and friends) gathered in a grid inside the box.
-- Formalize's own Minimap children (zoom, tracking, mail...) are left alone.
local SKIP = { MinimapZoomIn = true, MinimapZoomOut = true, MiniMapTracking = true, MiniMapMailFrame = true,
               MinimapBackdrop = true, GameTimeFrame = true, TimeManagerClockButton = true, MiniMapWorldMapButton = true,
               QueueStatusMinimapButton = true, MiniMapLFGFrame = true, MinimapCluster = true }
local function AddonButtons()
    local list, seen = {}, {}
    local function Take(f)
        if seen[f] then return end
        local name = f.GetName and f:GetName()
        if not name or SKIP[name] or name:find("^Formalize") then return end
        if f:GetObjectType() ~= "Button" and not name:find("^LibDBIcon") then return end
        if not (name:find("^LibDBIcon10_") or name:find("Minimap") or name:find("MinimapButton")) then return end
        seen[f] = true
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
X.Define("addonbox", {
    build = function(e) e.taken = {} end,
    preview = function(e) local t = X.Text(e, 11); t:SetPoint("CENTER"); t:SetText("Addon buttons") end,
    events = { "PLAYER_ENTERING_WORLD", "ADDON_LOADED" },
    poll = "slow",
    update = function(e)
        if InCombatLockdown and InCombatLockdown() then return end
        local list = AddonButtons()
        local size, gap = 28, 3
        local per = math.max(1, math.floor((e.w - 4 + gap) / (size + gap)))
        for i, f in ipairs(list) do
            if not e.taken[f] then
                e.taken[f] = { parent = f:GetParent() }
                f:SetParent(e.lf)
            end
            f:ClearAllPoints()
            f:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 2 + ((i - 1) % per) * (size + gap), -2 - math.floor((i - 1) / per) * (size + gap))
            f:SetFrameLevel(e.lf:GetFrameLevel() + 2)
        end
    end,
})
