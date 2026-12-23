-- Formalize: speed and coordinates (checklist 4.13). Native: they work without any design.
--   nav.speed   (bool, def true)  your speed in % (100 % = normal run), shown while it isn't 0 or
--                                 100 % (mounts, buffs, slows), in a small text under the minimap
--   nav.mapxy   (bool, def true)  the player's and the mouse's coordinates along the world map's
--                                 bottom edge while it is open
-- Both are Formalize's own frames placed beside the game's; nothing is written into game frames.
-- A position the game keeps secret (or doesn't give, in instances) shows "--".
local S = Formalize
local N = {}
S.Nav = N
local C = S.Config

if C then
    C.Define("nav.speed", { kind = "bool", default = true, label = "Show your speed in %", section = "general", combat = true })
    C.Define("nav.mapxy", { kind = "bool", default = true, label = "Player and mouse coordinates on the world map", section = "general", combat = true })
end

local BASE = 7   -- yards per second at a normal run (BASE_MOVEMENT_SPEED)
local function On(key) return not (C and C.Get(key) == false) end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function Num(v)
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) then return nil end
    return tonumber(v)
end

-- Current speed in % of a normal run (rounded), or nil.
function N.SpeedPercent()
    local cur = Num((Call(GetUnitSpeed, "player")))
    if not cur then return nil end
    return math.floor(cur / (BASE_MOVEMENT_SPEED or BASE) * 100 + 0.5)
end

-- "45.3, 62.1" from x, y in 0..1, or "--"
function N.Format(x, y)
    x, y = Num(x), Num(y)
    if not x or not y or (x == 0 and y == 0) or x < 0 or x > 1 or y < 0 or y > 1 then return "--" end
    return ("%.1f, %.1f"):format(x * 100, y * 100)
end

function N.PlayerXY()
    local map = C_Map and Call(C_Map.GetBestMapForUnit, "player")
    if not map then return nil end
    local pos = Call(C_Map.GetPlayerMapPosition, map, "player")
    if not pos then return nil end
    if pos.GetXY then return pos:GetXY() end
    return pos.x, pos.y
end

function N.MouseXY()
    local wm = _G.WorldMapFrame
    local sc = wm and wm.ScrollContainer
    if not sc or not sc.GetNormalizedCursorPosition or not (sc.IsMouseOver and sc:IsMouseOver()) then return nil end
    return Call(sc.GetNormalizedCursorPosition, sc)
end

-- speed text
local speed = CreateFrame("Frame", nil, UIParent)
speed:SetSize(80, 16)
speed:SetFrameStrata("LOW")
speed.text = speed:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
speed.text:SetPoint("CENTER")
speed:Hide()
N.speedFrame = speed

-- map coordinates
local mapxy = CreateFrame("Frame", nil, UIParent)
mapxy:SetSize(320, 18)
mapxy:SetFrameStrata("DIALOG")
mapxy.text = mapxy:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
mapxy.text:SetPoint("CENTER")
mapxy:Hide()
N.mapFrame = mapxy

function N.Update()
    -- speed
    local pct = On("nav.speed") and N.SpeedPercent()
    if pct and pct ~= 0 and pct ~= 100 then
        local mm = _G.Minimap
        speed:ClearAllPoints()
        if mm and mm.IsVisible and mm:IsVisible() then speed:SetPoint("TOP", mm, "BOTTOM", 0, -18)
        else speed:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -40, -200) end
        speed.text:SetText(("Speed %d%%"):format(pct))
        if pct < 100 then speed.text:SetTextColor(1, 0.4, 0.3) else speed.text:SetTextColor(0.5, 1, 0.5) end
        speed:Show()
    else
        speed:Hide()
    end
    N.speedShown = speed:IsShown() and pct or nil
    -- map
    local wm = _G.WorldMapFrame
    if On("nav.mapxy") and wm and wm.IsShown and wm:IsShown() then
        mapxy:ClearAllPoints()
        mapxy:SetPoint("BOTTOM", wm, "BOTTOM", 0, 6)
        local px, py = N.PlayerXY()
        local mx, my = N.MouseXY()
        N.mapText = "Player " .. N.Format(px, py) .. "     Mouse " .. N.Format(mx, my)
        mapxy.text:SetText(N.mapText)
        mapxy:Show()
    else
        mapxy:Hide()
        N.mapText = nil
    end
end

local acc = 0
local driver = CreateFrame("Frame")
driver:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.1 then return end
    acc = 0
    pcall(N.Update)
end)
