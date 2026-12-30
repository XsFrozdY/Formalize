-- Formalize: the flight master's map (checklist 4.10, U1 9.7 and 10.3). Native: works without any design.
--   * The map itself always shows behind the flight points. The window's own art is hidden when a design
--     reskins it, and the map was hidden along with it; Formalize draws the game's map picture itself.
--     (The game's own picture of the continent: a vector map of every continent would cost more to load
--     and draw than the picture does.)
--   * Your quests are marked on it as on the other maps: a gold ? = ready to turn in, a grey ? = still
--     working on it. The pointer over a mark names the quests there.
--   map.flightquests (bool, def true)
local S = Formalize
local M = {}
S.FlightMap = M
local C = S.Config
if C then C.Define("map.flightquests", { kind = "bool", default = true, label = "Quest marks on the flight map", section = "general", combat = true }) end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function Own(t) if S.Style and S.Style.Own then pcall(S.Style.Own, t) end return t end

---------------------------------------------------------------------------
-- The map picture
---------------------------------------------------------------------------
-- The frame the flight points stand on (older window)
local function Area()
    local tf = _G.TaxiFrame
    if type(tf) ~= "table" then return nil end
    local a = _G.TaxiRouteMap or rawget(tf, "RouteMap")
    if type(a) == "table" and a.CreateTexture then return a, tf end
    return tf, tf, _G.TaxiMap or rawget(tf, "InsetBg")
end
local map, tiles
function M.DrawMap()
    local a, tf, like = Area()
    if not a then return false end
    if not map then
        map = Own(a:CreateTexture(nil, "BACKGROUND", nil, -7))
        map:SetAllPoints(like or a)
    end
    if type(SetTaxiMap) == "function" and pcall(SetTaxiMap, map) then
        local ok, t = pcall(map.GetTexture, map)
        if not ok or t ~= nil then map:SetAlpha(1); map:Show(); M.drawn = "map" return true end
    end
    -- no picture for it: the continent's own map, tile by tile
    map:Hide()
    local id = Call(GetTaxiMapID)
    local layer = id and (Call(C_Map and C_Map.GetMapArtLayers, id) or {})[1]
    local files = layer and Call(C_Map.GetMapArtLayerTextures, id, 1)
    if type(files) ~= "table" or #files == 0 then return false end
    tiles = tiles or {}
    local w, h = a:GetWidth(), a:GetHeight()
    local cols = math.ceil(layer.layerWidth / layer.tileWidth)
    local kx, ky = w / layer.layerWidth, h / layer.layerHeight
    for i, file in ipairs(files) do
        local t = tiles[i] or Own(a:CreateTexture(nil, "BACKGROUND", nil, -7))
        tiles[i] = t
        local c, r = (i - 1) % cols, math.floor((i - 1) / cols)
        t:SetTexture(file)
        t:ClearAllPoints()
        t:SetPoint("TOPLEFT", a, "TOPLEFT", c * layer.tileWidth * kx, -r * layer.tileHeight * ky)
        -- (the last tiles hang over the map's edge: cut there)
        local tw, th = math.min(layer.tileWidth, layer.layerWidth - c * layer.tileWidth), math.min(layer.tileHeight, layer.layerHeight - r * layer.tileHeight)
        t:SetSize(math.max(1, tw * kx), math.max(1, th * ky))
        t:SetTexCoord(0, tw / layer.tileWidth, 0, th / layer.tileHeight)
        t:Show()
    end
    for i = #files + 1, #tiles do tiles[i]:Hide() end
    M.drawn = "tiles"
    return true
end

---------------------------------------------------------------------------
-- Quests
---------------------------------------------------------------------------
-- { { x, y, done, titles = { ... } } } on the map `id` (0..1 from the top left), its zones' quests too
function M.Quests(id)
    local Q = C_QuestLog or {}
    local list, seen = {}, {}
    local function add(quests, x0, x1, y0, y1)
        for _, q in ipairs(quests or {}) do
            local qid = q.questID
            if qid and not seen[qid] and tonumber(q.x) and tonumber(q.y) and Call(Q.IsOnQuest, qid) ~= false then
                seen[qid] = true
                local x, y = x0 + q.x * (x1 - x0), y0 + q.y * (y1 - y0)
                local done = Call(Q.ReadyForTurnIn, qid) or Call(Q.IsComplete, qid) or false
                local title = Call(Q.GetTitleForQuestID, qid) or ("Quest " .. qid)
                local at
                for _, p in ipairs(list) do if math.abs(p.x - x) < 0.012 and math.abs(p.y - y) < 0.018 then at = p break end end
                if at then
                    at.done = at.done or done
                    at.titles[#at.titles + 1] = title
                else
                    list[#list + 1] = { x = x, y = y, done = done and true or false, titles = { title } }
                end
            end
        end
    end
    add(Call(Q.GetQuestsOnMap, id), 0, 1, 0, 1)
    local zone = Enum and Enum.UIMapType and Enum.UIMapType.Zone or 3
    for _, m in ipairs(Call(C_Map and C_Map.GetMapChildrenInfo, id, zone, true) or {}) do
        local a, b, c, d = Call(C_Map.GetMapRectOnMap, m.mapID, id)
        if tonumber(a) and tonumber(d) and b > a and d > c then add(Call(Q.GetQuestsOnMap, m.mapID), a, b, c, d) end
    end
    return list
end

-- The older window has its own scale: worked out from the flight points both maps know.
-- Returns fx(x), fy(y): map position -> part of the window from its left / top; nil when it can't be told.
function M.Fit(id)
    local named = {}
    for _, n in ipairs(Call(C_TaxiMap and C_TaxiMap.GetAllTaxiNodes, id) or {}) do
        if n.name and n.position then named[n.name] = n.position end
    end
    local X, Y = { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }   -- n, sum a, sum b, sum aa, sum ab
    local function put(t, a, b) t[1], t[2], t[3], t[4], t[5] = t[1] + 1, t[2] + a, t[3] + b, t[4] + a * a, t[5] + a * b end
    for i = 1, tonumber(Call(NumTaxiNodes)) or 0 do
        local p = named[Call(TaxiNodeName, i) or ""]
        local x, y = Call(TaxiNodePosition, i)
        if p and tonumber(x) and tonumber(y) then
            put(X, p.x, x)
            put(Y, p.y, 1 - y)   -- (the window counts up from the bottom)
        end
    end
    local function line(t)
        local d = t[1] * t[4] - t[2] * t[2]
        if t[1] < 2 or math.abs(d) < 1e-6 then return nil end
        local k = (t[1] * t[5] - t[2] * t[3]) / d
        local c = (t[3] - k * t[2]) / t[1]
        return function(v) return k * v + c end
    end
    local fx, fy = line(X), line(Y)
    if fx and fy then return fx, fy end
end

-- The flight points on the screen: { x, y } from the host's top left, and the lowest level any of them has.
function M.Points(host, fm)
    local out, low = {}, nil
    local function add(b)
        if type(b) ~= "table" or not b.IsShown or not b:IsShown() then return end
        local x, y = b:GetCenter()
        local l, t = host:GetLeft(), host:GetTop()
        if not x or not l or not t then return end
        local k = b:GetEffectiveScale() / math.max(0.001, host:GetEffectiveScale())
        out[#out + 1] = { x * k - l, t - y * k }
        low = math.min(low or 99999, b:GetFrameLevel())
    end
    for i = 1, tonumber(Call(NumTaxiNodes)) or 0 do add(_G["TaxiButton" .. i]) end
    if type(fm) == "table" and fm.EnumeratePinsByTemplate then
        pcall(function() for pin in fm:EnumeratePinsByTemplate("FlightMap_FlightPointPinTemplate") do add(pin) end end)
    end
    return out, low
end

local pins = {}
M.pins = pins
local function Pin(i, parent)
    local p = pins[i]
    if not p then
        p = CreateFrame("Frame", nil, parent)
        p:SetSize(18, 18)
        p.text = p:CreateFontString(nil, "OVERLAY")
        S.SetFont(p.text, STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF", 18, "THICKOUTLINE")
        p.text:SetPoint("CENTER", p, "CENTER", 0, 0)
        p.text:SetText("?")
        Own(p); Own(p.text)
        p:EnableMouse(true)
        -- (only the pointer over it counts: a click goes to the flight point there)
        if p.SetMouseClickEnabled then p:SetMouseClickEnabled(false) end
        p:SetScript("OnEnter", function(self)
            if not GameTooltip or not self.titles then return end
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            GameTooltip:SetText(self.done and "Ready to turn in" or "Quests here")
            for _, t in ipairs(self.titles) do GameTooltip:AddLine(t, 1, 1, 1) end
            GameTooltip:Show()
        end)
        p:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        pins[i] = p
    end
    if p:GetParent() ~= parent then p:SetParent(parent) end
    return p
end
function M.DrawQuests()
    local n = 0
    if not C or C.Get("map.flightquests") ~= false then
        local fm = _G.FlightMapFrame
        local host, id, fx, fy
        if type(fm) == "table" and fm.IsShown and fm:IsShown() then
            host = fm.ScrollContainer and fm.ScrollContainer.Child
            id = fm.GetMapID and Call(fm.GetMapID, fm) or Call(GetTaxiMapID)
            fx, fy = function(v) return v end, function(v) return v end
        else
            host = Area()
            id = Call(GetTaxiMapID)
            if id then fx, fy = M.Fit(id) end
        end
        if host and id and fx then
            local w, h = host:GetWidth(), host:GetHeight()
            -- (the modern map's sheet is larger than the window: marks keep their size on screen)
            local scale = host:GetEffectiveScale() / math.max(0.001, UIParent:GetEffectiveScale())
            local points, low = M.Points(host, fm)
            local under = math.max(host:GetFrameLevel() + 1, math.min(host:GetFrameLevel() + 40, (low or 1000) - 1))
            for _, q in ipairs(M.Quests(id)) do
                local x, y = fx(q.x), fy(q.y)
                if x >= 0 and x <= 1 and y >= 0 and y <= 1 then
                    n = n + 1
                    local p = Pin(n, host)
                    p:SetFrameLevel(under)   -- (always behind the flight points: those are what the map is for)
                    local k = scale > 0 and scale < 1 and 1 / scale or 1
                    p:SetScale(k)
                    p:ClearAllPoints()
                    -- on a flight point: beside it, so both are seen
                    local px, py = x * w, y * h
                    for _, a in ipairs(points) do
                        if math.abs(a[1] - px) < 14 * k and math.abs(a[2] - py) < 14 * k then px, py = a[1] + 16 * k, a[2] - 14 * k break end
                    end
                    p:SetPoint("CENTER", host, "TOPLEFT", px / k, -py / k)
                    p.titles, p.done = q.titles, q.done
                    if q.done then p.text:SetTextColor(1, 0.82, 0) else p.text:SetTextColor(0.7, 0.7, 0.7) end
                    p:Show()
                end
            end
        end
    end
    for i = n + 1, #pins do pins[i]:Hide() end
    return n
end

function M.Update()
    pcall(M.DrawMap)
    return select(2, pcall(M.DrawQuests))
end
local ev = CreateFrame("Frame")
for _, e in ipairs({ "TAXIMAP_OPENED", "TAXIMAP_CLOSED", "QUEST_LOG_UPDATE" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "TAXIMAP_OPENED" then
        M.open = true
        S.After(0, M.Update)       -- (after the window's own set-up)
        S.After(0.3, M.Update)     -- (and once the modern map has its size)
    elseif e == "TAXIMAP_CLOSED" then
        M.open = false
        for _, p in ipairs(pins) do p:Hide() end
    elseif M.open then
        S.After(0.2, function() if M.open then M.Update() end end)
    end
end)
if C and C.OnChange then pcall(C.OnChange, "map.flightquests", function() if M.open then M.Update() end end) end
