-- Formalize: the minimap loads every map (checklist 4.10). The game picks the minimap's picture again
-- only when its zoom changes, so after it was moved into a design's box, resized, or the player walked into a
-- city, a building or a cave it can stay empty or keep the old place. One step of zoom and back, at those
-- moments, makes the game load the right one. The player's own zoom is always put back.
local S = Formalize
local M = {}
S.MinimapLoad = M

-- One step away and back; true when done.
function M.Nudge()
    local mm = Minimap
    if not mm or not mm.GetZoom or not mm.SetZoom then return false end
    local ok, zoom = pcall(mm.GetZoom, mm)
    zoom = ok and tonumber(zoom) or nil
    if not zoom then return false end
    local okL, levels = pcall(mm.GetZoomLevels, mm)
    levels = okL and tonumber(levels) or 6
    if levels < 2 then return false end
    pcall(mm.SetZoom, mm, zoom > 0 and zoom - 1 or zoom + 1)
    pcall(mm.SetZoom, mm, zoom)
    return true
end

-- Now-ish: many events in a row make one nudge a frame later, and one more when the new place has streamed in.
function M.Soon()
    if M.waiting then return end
    if not (C_Timer and C_Timer.After) then M.Nudge() return end
    M.waiting = true
    C_Timer.After(0.05, M.Nudge)
    C_Timer.After(1.5, function() M.waiting = false M.Nudge() end)
end

local function Wrap(name)
    local before = S.Render[name]
    if not before then return end
    S.Render[name] = function(...)
        local r = before(...)
        M.Soon()
        return r
    end
end
Wrap("PlaceMinimap")
Wrap("RestoreMinimap")

local f = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "ZONE_CHANGED", "ZONE_CHANGED_INDOORS", "ZONE_CHANGED_NEW_AREA", "PLAYER_CONTROL_GAINED" }) do
    pcall(f.RegisterEvent, f, e)
end
f:SetScript("OnEvent", function() M.Soon() end)
M.frame = f
