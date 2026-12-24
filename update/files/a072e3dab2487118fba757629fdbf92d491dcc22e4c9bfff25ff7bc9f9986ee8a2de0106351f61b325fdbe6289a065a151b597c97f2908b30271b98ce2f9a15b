-- Formalize: /way X Y [note] (also /waypoint and /point). Works without any design.
-- Places the game's own map pin at X, Y (0-100) on the current zone's map, or on a
-- map given by its ID first (/way #1453 40.5 62.1), and tracks it. /way clear removes it.

local S = Formalize

local function Say(msg) if S and S.Print then S.Print(msg) else print("Formalize: " .. tostring(msg)) end end

local function Usage()
    Say("/way X Y [note] places a map pin (X and Y from 0 to 100), /way #<map ID> X Y for another map, /way clear removes it.")
end

local function Clear()
    if C_Map and C_Map.ClearUserWaypoint then pcall(C_Map.ClearUserWaypoint) end
    Say("Map pin removed.")
end

local function Place(mapID, x, y, note)
    if not (C_Map and C_Map.SetUserWaypoint and UiMapPoint and UiMapPoint.CreateFromCoordinates) then
        Say("This game client has no map pins.")
        return
    end
    if not mapID then
        mapID = C_Map.GetBestMapForUnit and C_Map.GetBestMapForUnit("player")
        if not mapID then Say("Your map could not be found here; give its ID: /way #<map ID> X Y.") return end
    end
    if C_Map.CanSetUserWaypointOnMap and not C_Map.CanSetUserWaypointOnMap(mapID) then
        Say("This map can't have a pin.")
        return
    end
    local ok, err = pcall(function()
        C_Map.SetUserWaypoint(UiMapPoint.CreateFromCoordinates(mapID, x / 100, y / 100))
        if C_SuperTrack and C_SuperTrack.SetSuperTrackedUserWaypoint then C_SuperTrack.SetSuperTrackedUserWaypoint(true) end
    end)
    if not ok then Say("The pin could not be placed: " .. tostring(err)) return end
    local info = C_Map.GetMapInfo and C_Map.GetMapInfo(mapID)
    Say(("Map pin at %.1f, %.1f%s%s."):format(x, y, info and info.name and (" in " .. info.name) or "",
        (note and note ~= "") and (" (" .. note .. ")") or ""))
end

-- Accepts "40.5 62.1", "40.5, 62.1", "40,5 62,1" and "#1453 40.5 62.1 note".
function S.Way(msg)
    msg = (msg or ""):match("^%s*(.-)%s*$")
    if msg == "" then Usage() return end
    if msg:lower() == "clear" or msg:lower() == "reset" then Clear() return end
    local mapID
    local idText, rest = msg:match("^#(%d+)%s+(.*)$")
    if idText then mapID, msg = tonumber(idText), rest end
    -- (comma decimals first: "40,5 62,1" is 40.5 and 62.1, not 40 and 5)
    local a, b, note = msg:match("^(%d+,%d+)%s+(%d+,%d+)%s*(.*)$")
    if a then
        a, b = a:gsub(",", "."), b:gsub(",", ".")
    else
        a, b, note = msg:match("^([%d%.]+)[%s,]+([%d%.]+)%s*(.*)$")
    end
    local x, y = tonumber(a), tonumber(b)
    if not x or not y or x < 0 or x > 100 or y < 0 or y > 100 then Usage() return end
    Place(mapID, x, y, note)
end

SLASH_FORMALIZEWAY1 = "/way"
SLASH_FORMALIZEWAY2 = "/waypoint"
SLASH_FORMALIZEWAY3 = "/point"
SlashCmdList.FORMALIZEWAY = function(msg) S.Way(msg) end
