-- Formalize: what the world map shows of places you haven't been (checklist 4.9). Native: works
-- without any design. A drop-down on the map (setting map.explore):
--   explored   the game's own map: what this character has explored
--   me         the same, drawn by Formalize (so it also shows on a map another addon draws)
--   other      what your other characters have explored
--   all        what any of your characters has explored
--   <each>_dark  the whole map explored, and everything outside that choice darkened
-- Every part there is stands in MapPieces.lua. The game only tells an addon which parts THIS character has explored, so
-- each character's are remembered (FormalizeDB.exploredBy[character][map]) for the others.
-- The parts lie on a frame of their own over the map's picture and under its pins, also over OpenMap's joined map.
local S = Formalize
local M = {}
S.MapExplore = M
local C = S.Config
local function Two(v, label) return { value = v, label = label }, { value = v .. "_dark", label = label .. " (the rest darkened)" } end
M.MODES = {}
for _, e in ipairs({ { "explored", "Explored only" }, { "me", "Explored by me" }, { "other", "Explored by other characters" }, { "all", "Explored by all characters" } }) do
    local a, b = Two(e[1], e[2])
    M.MODES[#M.MODES + 1] = a
    M.MODES[#M.MODES + 1] = b
end
C.Define("map.explore", { kind = "choice", default = "explored", label = "World map shows", section = "general", combat = true, choices = M.MODES })
function M.Mode()
    local v = C.Get("map.explore")
    if v == "darkened" then v = "all_dark" end   -- (saved before there was a darkened one of each)
    local what, dark = tostring(v):match("^(%a+)(_?d?a?r?k?)$")
    return what or "explored", dark == "_dark"
end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end
local function Key(x, y, w, h) return ("%d:%d:%d:%d"):format(x or 0, y or 0, w or 0, h or 0) end

-- The parts of a map this character knows: { [key] = part }; they are kept for the others.
function M.Learn(map)
    local list = Call(C_MapExplorationInfo and C_MapExplorationInfo.GetExploredMapTextures, map)
    local known = {}
    if type(list) ~= "table" then return known end
    for _, t in ipairs(list) do
        if type(t.fileDataIDs) == "table" and #t.fileDataIDs > 0 then
            local ids = {}
            for i, id in ipairs(t.fileDataIDs) do ids[i] = id end
            known[Key(t.offsetX, t.offsetY, t.textureWidth, t.textureHeight)] = { x = t.offsetX, y = t.offsetY, w = t.textureWidth, h = t.textureHeight, ids = ids, hover = t.isShownByMouseOver or nil }
        end
    end
    local who = C.CharKey and C.CharKey()
    if who and next(known) then
        FormalizeDB.exploredBy = FormalizeDB.exploredBy or {}
        local mine = FormalizeDB.exploredBy[who] or {}
        FormalizeDB.exploredBy[who] = mine
        mine[map] = mine[map] or {}
        for k in pairs(known) do mine[map][k] = true end
    end
    return known
end

-- What the other characters know of a map: { [key] = true }. (Kept before each had its own list: whatever this one doesn't know.)
function M.Others(map, known)
    local out, who = {}, C.CharKey and C.CharKey()
    for name, maps in pairs(type(FormalizeDB.exploredBy) == "table" and FormalizeDB.exploredBy or {}) do
        if name ~= who then for k in pairs(type(maps) == "table" and maps[map] or {}) do out[k] = true end end
    end
    for k in pairs(type(FormalizeDB.explored) == "table" and FormalizeDB.explored[map] or {}) do if not known[k] then out[k] = true end end
    return out
end

-- Every part the map has: { { key =, x =, y =, w =, h =, ids = }, ... }
local all = {}
function M.Pieces(map, known)
    local art = Call(C_Map and C_Map.GetMapArtID, map)
    local list = art and all[art]
    if not list then
        list = {}
        for x, y, w, h, ids in tostring(S.MapPieces and art and S.MapPieces[art] or ""):gmatch("(%-?%d+):(%-?%d+):(%d+):(%d+):([%d,]+)") do
            local p = { key = Key(tonumber(x), tonumber(y), tonumber(w), tonumber(h)), x = tonumber(x), y = tonumber(y), w = tonumber(w), h = tonumber(h), ids = {} }
            for id in ids:gmatch("%d+") do p.ids[#p.ids + 1] = tonumber(id) end
            list[#list + 1] = p
        end
        if art then all[art] = list end
    end
    -- (a part the game knows and the table doesn't: a map changed since, or one that was kept from another character)
    local there, out = {}, {}
    for i, p in ipairs(list) do there[p.key] = true out[i] = p end
    for _, more in ipairs({ known, type(FormalizeDB.explored) == "table" and FormalizeDB.explored[map] or {} }) do
        for k, t in pairs(more) do
            if not there[k] and not t.hover then
                there[k] = true
                out[#out + 1] = { key = k, x = t.x, y = t.y, w = t.w, h = t.h, ids = t.ids }
            end
        end
    end
    return out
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

local DARK = 0.38
local pool, sheet = { n = 0 }, nil
local pins = setmetatable({}, { __mode = "k" })   -- the game's own explored parts -> true
local function Joined() return type(OpenMapAPI) == "table" and Call(OpenMapAPI.IsStitched) == true end

local function Sheet()
    local canvas = Call(WorldMapFrame.GetCanvas, WorldMapFrame)
    if type(canvas) ~= "table" then return nil end
    if not sheet then
        sheet = CreateFrame("Frame", nil, canvas)
        sheet:EnableMouse(false)
        M.sheet = sheet
    end
    sheet:ClearAllPoints()
    sheet:SetAllPoints(canvas)
    local level
    if Joined() then level = tonumber((Call(OpenMapAPI.ArtTopLevel))) end
    if not level then for pin in pairs(pins) do level = tonumber((Call(pin.GetFrameLevel, pin))) break end end
    sheet:SetFrameLevel(level or (canvas:GetFrameLevel() or 1) + 1)
    return sheet
end

function M.Draw(map)
    map = map or Call(WorldMapFrame.GetMapID, WorldMapFrame)
    if not map then return 0 end
    local known = M.Learn(map)
    local what, dark = M.Mode()
    local on = what ~= "explored" or dark
    pool.n = 0
    local host = on and Sheet() or nil
    local pieces = host and M.Pieces(map, known) or {}
    if #pieces > 0 then
        local others = (what == "other" or what == "all") and M.Others(map, known) or {}
        local function In(k)
            if what == "other" then return others[k] == true end
            return known[k] ~= nil or (what == "all" and others[k] == true)
        end
        local layers = Call(C_Map and C_Map.GetMapArtLayers, map)
        local index = Call(function() return WorldMapFrame:GetCanvasContainer():GetCurrentLayerIndex() end) or 1
        local layer = type(layers) == "table" and (layers[index] or layers[1]) or {}
        for _, p in ipairs(pieces) do
            local lit = In(p.key)
            if lit or dark then
                for _, q in ipairs(M.Tiles(p, layer.tileWidth or 256, layer.tileHeight or 256)) do
                    pool.n = pool.n + 1
                    local tex = pool[pool.n] or host:CreateTexture(nil, "ARTWORK")
                    pool[pool.n] = tex
                    if tex.SetDrawLayer then tex:SetDrawLayer("ARTWORK", lit and 1 or 0) end
                    tex:ClearAllPoints()
                    tex:SetPoint("TOPLEFT", host, "TOPLEFT", q.x, -q.y)
                    tex:SetSize(q.w, q.h)
                    tex:SetTexture(q.id, nil, nil, "TRILINEAR")
                    tex:SetTexCoord(0, q.u, 0, q.v)
                    local c = lit and 1 or DARK
                    tex:SetVertexColor(c, c, c)
                    tex:Show()
                end
            end
        end
    end
    for i = pool.n + 1, #pool do pool[i]:Hide() end
    if sheet then sheet:SetShown(pool.n > 0) end
    -- where Formalize draws the parts, the game's own are out of sight (a choice without your own would still show them)
    for pin in pairs(pins) do pin:SetAlpha(#pieces > 0 and 0 or 1) end
    return pool.n
end
function M.Refresh() if type(WorldMapFrame) == "table" and WorldMapFrame:IsShown() then pcall(M.Draw) end end
M.pool = pool

-------------------------------------------------------------------- the drop-down on the map
local button
local function Label()
    local what, dark = M.Mode()
    for _, m in ipairs(M.MODES) do if m.value == what .. (dark and "_dark" or "") then return m.label end end
    return M.MODES[1].label
end
function M.Open()
    local what, dark = M.Mode()
    S.Controls.OpenMenu(button, M.MODES, what .. (dark and "_dark" or ""), function(v) C.Set("map.explore", v) end, S.Style and S.Style.Active and S.Style.Active() or nil)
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
    button = S.Tabs.Button(WorldMapFrame, Label(), 290, 22, kit)
    if S.Style and S.Style.Glyph then
        local sign = CreateFrame("Frame", nil, button)
        sign:SetSize(14, 14)
        sign:SetPoint("RIGHT", button, "RIGHT", -8, 0)
        pcall(S.Style.Glyph, sign, "down", 0.9, 0.92, 0.95, 1, 0.5)
    end
    M.Place(host)
    button:SetFrameLevel((host:GetFrameLevel() or 1) + 200)
    button:SetScript("OnClick", M.Open)
    M.button = button
end

local watching = false
function M.Hook()
    if type(WorldMapFrame) ~= "table" or type(WorldMapFrame.EnumeratePinsByTemplate) ~= "function" then return false end
    MakeButton()
    for pin in WorldMapFrame:EnumeratePinsByTemplate("MapExplorationPinTemplate") do
        if not pins[pin] and type(pin.RefreshOverlays) == "function" then
            pins[pin] = true
            hooksecurefunc(pin, "RefreshOverlays", M.Refresh)
        end
    end
    if not watching then
        watching = true
        if type(WorldMapFrame.OnMapChanged) == "function" then hooksecurefunc(WorldMapFrame, "OnMapChanged", function() S.After(0, M.Refresh) end) end
        if type(OpenMapAPI) == "table" and type(OpenMapAPI.RegisterCallback) == "function" then
            for _, e in ipairs({ "OpenMap_StitchedChanged", "OpenMap_Showing" }) do pcall(OpenMapAPI.RegisterCallback, M, e, function() S.After(0, M.Refresh) end) end
        end
    end
    M.Refresh()
    return next(pins) ~= nil
end

local shown = false
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
pcall(ev.RegisterEvent, ev, "ADDON_LOADED")
pcall(ev.RegisterEvent, ev, "MAP_EXPLORATION_UPDATED")
ev:SetScript("OnEvent", function(_, e, name)
    if e == "MAP_EXPLORATION_UPDATED" then M.Refresh()
    elseif e == "PLAYER_LOGIN" or name == "Blizzard_WorldMap" then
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
