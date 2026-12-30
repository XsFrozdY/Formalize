-- Formalize: what the world map shows of places you haven't been (checklist 4.9). Native: works
-- without any design. A button on the map steps through three ways (setting map.explore):
--   explored   the game's own map
--   all        also what any of your other characters has explored
--   darkened   the same, with everything this character hasn't explored darkened
-- The game only tells an addon which parts THIS character has explored, so every part any of your
-- characters sees is remembered (FormalizeDB.explored) and can be shown to the others.
local S = Formalize
local M = {}
S.MapExplore = M
local C = S.Config
M.MODES = { { value = "explored", label = "Explored only" }, { value = "all", label = "Everything my characters know" }, { value = "darkened", label = "Unexplored darkened" } }
C.Define("map.explore", { kind = "choice", default = "explored", label = "World map shows", section = "general", combat = true, choices = M.MODES })

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end
local function Key(t) return ("%d:%d:%d:%d"):format(t.offsetX or 0, t.offsetY or 0, t.textureWidth or 0, t.textureHeight or 0) end

-- The parts of a map this character knows; they are kept for the others.
function M.Learn(map)
    local list = Call(C_MapExplorationInfo and C_MapExplorationInfo.GetExploredMapTextures, map)
    local known = {}
    if type(list) ~= "table" then return known end
    FormalizeDB.explored = FormalizeDB.explored or {}
    local kept = FormalizeDB.explored[map] or {}
    for _, t in ipairs(list) do
        if type(t.fileDataIDs) == "table" and #t.fileDataIDs > 0 then
            local k = Key(t)
            known[k] = true
            if not kept[k] then
                local ids = {}
                for i, id in ipairs(t.fileDataIDs) do ids[i] = id end
                kept[k] = { x = t.offsetX, y = t.offsetY, w = t.textureWidth, h = t.textureHeight, ids = ids, hover = t.isShownByMouseOver or nil }
            end
        end
    end
    if next(kept) then FormalizeDB.explored[map] = kept end
    return known
end

-- One part is several tiles; the last of a row or column is cut to a power of two.
function M.Tiles(t, tw, th)
    local out = {}
    local across, down = math.ceil(t.w / tw), math.ceil(t.h / th)
    local function last(size, tile)
        local left = size % tile
        if left == 0 then return tile, tile end
        local file = 16
        while file < left do file = file * 2 end
        return left, file
    end
    for j = 1, down do
        local h, fh = th, th
        if j == down then h, fh = last(t.h, th) end
        for i = 1, across do
            local w, fw = tw, tw
            if i == across then w, fw = last(t.w, tw) end
            local id = t.ids[(j - 1) * across + i]
            if id then out[#out + 1] = { id = id, x = t.x + (i - 1) * tw, y = t.y + (j - 1) * th, w = w, h = h, u = w / fw, v = h / fh } end
        end
    end
    return out
end

local pools = {}
function M.Draw(pin)
    local map = Call(pin.GetMap and function() return pin:GetMap():GetMapID() end)
    if not map then return 0 end
    local known = M.Learn(map)
    local mode = C.Get("map.explore")
    local pool = pools[pin] or { n = 0 }
    pools[pin] = pool
    pool.n = 0
    if pool.shade then pool.shade:Hide() end
    if mode ~= "explored" then
        if mode == "darkened" and next(known) then
            -- (under the parts the game draws, over the empty map)
            pool.shade = pool.shade or pin:CreateTexture(nil, "BACKGROUND", nil, -8)
            pool.shade:SetAllPoints(pin)
            pool.shade:SetColorTexture(0, 0, 0, 0.5)
            pool.shade:Show()
        end
        local layers = Call(C_Map and C_Map.GetMapArtLayers, map)
        local index = Call(function() return pin:GetMap():GetCanvasContainer():GetCurrentLayerIndex() end) or 1
        local layer = type(layers) == "table" and (layers[index] or layers[1]) or {}
        for k, t in pairs(FormalizeDB.explored and FormalizeDB.explored[map] or {}) do
            if not known[k] and not t.hover then
                for _, q in ipairs(M.Tiles(t, layer.tileWidth or 256, layer.tileHeight or 256)) do
                    pool.n = pool.n + 1
                    local tex = pool[pool.n] or pin:CreateTexture(nil, "BACKGROUND", nil, -7)
                    pool[pool.n] = tex
                    tex:ClearAllPoints()
                    tex:SetPoint("TOPLEFT", pin, "TOPLEFT", q.x, -q.y)
                    tex:SetSize(q.w, q.h)
                    tex:SetTexture(q.id, nil, nil, "TRILINEAR")
                    tex:SetTexCoord(0, q.u, 0, q.v)
                    local c = mode == "darkened" and 0.4 or 1
                    tex:SetVertexColor(c, c, c)
                    tex:Show()
                end
            end
        end
    end
    for i = pool.n + 1, #pool do pool[i]:Hide() end
    return pool.n
end

function M.Refresh() for pin in pairs(pools) do pcall(M.Draw, pin) end end

-------------------------------------------------------------------- the button on the map
local button
local function Label()
    for _, m in ipairs(M.MODES) do if m.value == C.Get("map.explore") then return m.label end end
    return M.MODES[1].label
end
function M.Next()
    local at = 1
    for i, m in ipairs(M.MODES) do if m.value == C.Get("map.explore") then at = i end end
    C.Set("map.explore", M.MODES[at % #M.MODES + 1].value)
end
-- In the middle at the bottom: the corners belong to others (CoordsForever writes in both, OpenMap has its menu, its places
-- and its coordinates along the bottom edge). With one of them there it stands a line higher.
function M.Place(host)
    host = host or WorldMapFrame.ScrollContainer or WorldMapFrame
    local up = S.Nav and S.Nav.OthersThere and S.Nav.OthersThere()
    M.up = up and 44 or 8
    button:ClearAllPoints()
    button:SetPoint("BOTTOM", host, "BOTTOM", 0, M.up)
end
local function MakeButton()
    if button or type(WorldMapFrame) ~= "table" then return end
    local host = WorldMapFrame.ScrollContainer or WorldMapFrame
    local kit = S.Style and S.Style.Active and S.Style.Active() or nil
    button = S.Tabs.Button(WorldMapFrame, Label(), 190, 22, kit)
    M.Place(host)
    button:SetFrameLevel((host:GetFrameLevel() or 1) + 200)
    button:SetScript("OnClick", M.Next)
    M.button = button
end

local hooked = {}
function M.Hook()
    if type(WorldMapFrame) ~= "table" or type(WorldMapFrame.EnumeratePinsByTemplate) ~= "function" then return false end
    MakeButton()
    for pin in WorldMapFrame:EnumeratePinsByTemplate("MapExplorationPinTemplate") do
        if not hooked[pin] and type(pin.RefreshOverlays) == "function" then
            hooked[pin] = true
            hooksecurefunc(pin, "RefreshOverlays", function(p) pcall(M.Draw, p) end)
            pcall(M.Draw, pin)
        end
    end
    return next(hooked) ~= nil
end

local shown = false
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
pcall(ev.RegisterEvent, ev, "ADDON_LOADED")
ev:SetScript("OnEvent", function(_, e, name)
    if e == "PLAYER_LOGIN" or name == "Blizzard_WorldMap" then
        if type(WorldMapFrame) == "table" and WorldMapFrame.HookScript and not shown then
            shown = true
            WorldMapFrame:HookScript("OnShow", function() pcall(M.Hook) if button then pcall(M.Place) end end)
        end
        pcall(M.Hook)
    end
end)
C.OnChange("map.explore", function()
    if button then button.label:SetText(Label()) end
    M.Refresh()
end)
