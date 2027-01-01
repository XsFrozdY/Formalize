-- Formalize: fills that keep showing in dungeons, raids and battlegrounds. A fill is a frame that cuts off what lies
-- outside it, as long as the game makes it. In restricted places the game draws nothing at all inside such a frame when
-- its length comes from a secret number. There the frame stops cutting and a mask of the same size does it instead. Only
-- textures take masks, so every vector object gets a twin: the same picture, drawn on a texture.
local S = Formalize
local R = S.Render

local V = { on = false, clips = setmetatable({}, { __mode = "k" }) }
R.Reveal = V
local PER_FRAME = 40   -- (pictures made in one frame, so entering a dungeon doesn't stutter)
local INSTANCES = { party = true, raid = true, pvp = true, arena = true, scenario = true }

local function Wanted()
    if not (C_Secrets and C_Secrets.ShouldAurasBeSecret) then return false end   -- (a game without secret numbers)
    if IsInInstance then
        local _, kind = IsInInstance()
        if INSTANCES[kind] then return true end
    end
    local seal = S.Widgets and S.Widgets.Seal
    return seal ~= nil and seal.Closed() == true
end

local function Maskable(t) return t.AddMaskTexture and t:GetObjectType() == "Texture" end

local function Mask(clip, c)
    if c.mask == nil then
        local ok, m = pcall(clip.CreateMaskTexture, clip)
        if ok and m then
            m:SetTexture(R.WHITE, "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE", "NEAREST")
            m:SetAllPoints(clip)
        end
        c.mask = ok and m or false
    end
    return c.mask
end

-- Shows the vector object or its twin, whichever is on.
local function Swap(e)
    local v, t = e.v, e.twin
    e.busy = true
    if e.on then
        t:SetAlpha(e.alpha)
        t:SetShown(v:IsShown())
        v:SetAlpha(0)
    else
        v:SetAlpha(e.alpha)
        t:Hide()
    end
    e.busy = nil
end

local function Twin(clip, c, e)
    if e.twin ~= nil then return e.twin end
    local v, from = e.v, e.v.FormalizeSvg
    c.making = true
    local t = R.MakeVector(clip, from.layout, from.file, from.layer, true)
    c.making = nil
    if not (t and Maskable(t) and Mask(clip, c) and pcall(t.AddMaskTexture, t, c.mask)) then
        if t then t:Hide() end
        e.twin = false
        return false
    end
    e.twin, e.alpha = t, v:GetAlpha()
    t:SetAllPoints(v)
    t:SetVertexColor(v:GetVertexColor())
    if t.SetSVG then pcall(t.SetSVG, t, R.AssetPath(from.layout, from.file)) end   -- (drawn again at its real size)
    hooksecurefunc(v, "SetAlpha", function(_, a)
        if e.busy then return end
        e.alpha = a
        if e.on then Swap(e) end
    end)
    hooksecurefunc(v, "SetVertexColor", function(_, ...) t:SetVertexColor(...) end)
    local function Seen() if e.on then t:SetShown(v:IsShown()) end end
    for _, how in ipairs({ "Show", "Hide", "SetShown" }) do hooksecurefunc(v, how, Seen) end
    return t
end

-- Readies one clipping frame for the place we are in. Answers how many pictures it had to make.
local function Apply(clip, c)
    local on, made = V.on, 0
    if on then
        for _, e in ipairs(c.list) do
            if e.twin == nil then made = made + 1 end
            if e.v.FormalizeSvg and not Twin(clip, c, e) then on = false end   -- (this client can't: it stays as it was)
        end
        for _, t in ipairs(c.textures) do
            if not c.masked[t] then
                c.masked[t] = Mask(clip, c) and pcall(t.AddMaskTexture, t, c.mask) or nil
                if not c.masked[t] then on = false end
            end
        end
    end
    for _, e in ipairs(c.list) do
        if e.twin and (e.on or false) ~= on then e.on = on Swap(e) end
    end
    c.on, c.done = on, V.on
    clip:SetClipsChildren(c.cut and not on)
    return made
end

local worker = CreateFrame("Frame")
worker:Hide()
worker:SetScript("OnUpdate", function()
    local made = 0
    for clip, c in pairs(V.clips) do
        if c.front then c.done = V.on
        elseif c.done ~= V.on and (c.on or clip:IsVisible()) then
            made = made + Apply(clip, c)
            if made >= PER_FRAME then return end
        end
    end
    worker:Hide()
end)

-- A frame that cuts off what lies outside it (cut = false: not now).
function V.Clip(clip, cut)
    local c = V.clips[clip]
    if not c then
        c = { list = {}, textures = {}, masked = setmetatable({}, { __mode = "k" }), done = false }
        V.clips[clip] = c
    end
    if not c.hooked then
        c.hooked = true
        clip.FormalizeReveal = true
        clip:HookScript("OnShow", function() if c.done ~= V.on then worker:Show() end end)
    end
    c.front = nil   -- (it cuts straight from now on)
    c.cut = cut ~= false
    clip:SetClipsChildren(c.cut and not c.on)
    if c.done ~= V.on then worker:Show() end
end

-- A picture was made inside such a frame (Render.MakeVector).
function V.Took(clip, pic)
    local c = V.clips[clip]
    if not c or c.making then return end
    if Maskable(pic) then c.textures[#c.textures + 1] = pic
    else c.list[#c.list + 1] = { v = pic } end
    if c.front then return end
    c.done = false
    if V.on then Apply(clip, c) end
end

-- A piece of a bar that is being filled just now, whose front stands slanted: everything beyond a line through x, y (from
-- the frame's top left) is cut off, whichever way the line lies. dx, dy = the way the bar runs; size = a length that covers
-- the piece. x = nil: whole again. Answers false when this client can't (the piece fades in then).
function V.Front(clip, x, y, dx, dy, size)
    local c = V.clips[clip]
    if not c or not c.front then return x == nil end
    if not x then
        for _, e in ipairs(c.list) do if e.on then e.on = false Swap(e) end end
        return true
    end
    if c.cant then return false end
    local m = Mask(clip, c)
    if not m or not m.SetRotation then c.cant = true return false end
    for _, e in ipairs(c.list) do
        if not (e.v.FormalizeSvg and Twin(clip, c, e)) then c.cant = true V.Front(clip) return false end
    end
    m:ClearAllPoints()
    m:SetSize(size, size)
    m:SetPoint("CENTER", clip, "TOPLEFT", x - dx * size / 2, -(y - dy * size / 2))
    m:SetRotation(math.atan2(-dy, dx))
    for _, e in ipairs(c.list) do if not e.on then e.on = true Swap(e) end end
    return true
end
-- Its pictures are noted from the start, so a twin can be made when the front first gets there.
function V.Slanted(clip)
    V.clips[clip] = { list = {}, textures = {}, masked = {}, done = V.on, cut = false, front = true }
    clip.FormalizeReveal = true
end

-- Do twins stand in for the vector objects of this frame now?
function V.Masked(clip)
    local c = V.clips[clip]
    return c ~= nil and c.on == true
end

function V.Check()
    local want = Wanted()
    if want == V.on then return end
    V.on = want
    worker:Show()
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "ZONE_CHANGED_NEW_AREA", "ADDON_RESTRICTION_STATE_CHANGED", "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", V.Check)
