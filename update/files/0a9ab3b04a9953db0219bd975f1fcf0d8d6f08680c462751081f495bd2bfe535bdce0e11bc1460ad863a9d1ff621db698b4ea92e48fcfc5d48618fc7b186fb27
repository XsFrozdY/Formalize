-- Formalize: the info strip (and every small number on the screen that doesn't say what it is).
--   * pointing at one of its numbers says what it is, and more about it
--   * the Widgets tab has a switch for each of them (Homes.lua); what is left out leaves no gap: the rest closes up and
--     the strip gets shorter
local S = Formalize
local I = {}
S.InfoStrip = I
local R, P = S.Render, S.Parts

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function Num(v)
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) then return nil end
    return tonumber(v)
end

local function Bags(t)
    local total, free = S.Bindings.BagSpace()
    for bag = 0, 4 do
        local n, f = S.Bindings.BagSlots(bag)
        if n > 0 then t:AddDoubleLine(bag == 0 and "Backpack" or "Bag " .. bag, ("%d of %d free"):format(f, n), 0.8, 0.8, 0.8, 1, 1, 1) end
    end
    t:AddDoubleLine("All bags", ("%d of %d free"):format(free, total), 1, 0.82, 0, 1, 1, 1)
end
local function Latency(t)
    local _, _, home, world = Call(GetNetStats)
    t:AddLine("How long the game's server takes to answer", 1, 1, 1)
    if Num(home) then t:AddDoubleLine("Home", ("%d ms"):format(home), 0.8, 0.8, 0.8, 1, 1, 1) end
    if Num(world) then t:AddDoubleLine("World", ("%d ms"):format(world), 0.8, 0.8, 0.8, 1, 1, 1) end
end
-- kind of Component -> what it is called, and what its bubble says
I.KINDS = {
    fps = { "Frames per second", function(t) t:AddLine("Pictures the game draws each second: more is smoother", 1, 1, 1) end },
    status = { "Status", function(t) t:AddLine("In combat, resting (you gain rested experience) or marked for PvP", 1, 1, 1) end },
    bagspace = { "Free bag space", Bags },
    ammo = { "Ammunition left", function(t)
        local list = S.ActionBars and Call(S.ActionBars.Ammo)
        for _, q in ipairs(list or {}) do
            t:AddDoubleLine((q.icon and "|T" .. q.icon .. ":14|t " or "") .. q.name, tostring(q.count), 1, 1, 1, 1, 1, 1)
        end
        if not list or #list == 0 then t:AddLine("No arrows or bullets left", 1, 0.3, 0.25) end
    end },
    mail = { "Unread mail" },   -- (it has a bubble of its own)
}
-- a text that shows one of these -> the same
I.TEXTS = {
    ["system.latency"] = { "Latency", Latency }, ["system.fps"] = I.KINDS.fps, ["bags.free"] = I.KINDS.bagspace,
    ["map.coords"] = { "Your coordinates", function(t) t:AddLine("Where you are on this zone's map: across, down", 1, 1, 1) end },
    ["clock.time"] = { "Time", function(t)
        local h, m = Call(GetGameTime)
        if Num(h) then t:AddDoubleLine("Server time", ("%02d:%02d"):format(h, m or 0), 0.8, 0.8, 0.8, 1, 1, 1) end
        if date then t:AddDoubleLine("Your time", date("%H:%M"), 0.8, 0.8, 0.8, 1, 1, 1) end
    end },
}
I.MARKS = { ["system.latency"] = "info_latency", ["system.fps"] = "info_fps", ["bags.free"] = "info_bag", ["map.coords"] = "info_coords", ["clock.time"] = "info_clock" }
local function TextId(l) return tostring(l.text or l.bind or ""):match("^%s*{?([%w%._]+)}?%s*$") end
local function Entry(l)
    if type(l) ~= "table" then return nil end
    local k = tostring(l.kind or ""):lower()
    if I.KINDS[k] then return I.KINDS[k] end
    if k == "text" then
        local id = TextId(l)
        return id and I.TEXTS[id] or nil
    end
end
-- What a Component of the strip is called, or nil when it is none.
function I.What(l) local e = Entry(l) return e and e[1] or nil end
-- A strip: a Widget that holds two or more of them and nothing else that works.
function I.IsStrip(f)
    local n = 0
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef or {}
        if I.KINDS[tostring(l.kind or ""):lower()] then n = n + 1
        elseif tostring(l.kind or "shape"):lower() ~= "shape" and not Entry(l) then return false end
    end
    return n > 1
end

---------------------------------------------------------------------------
-- Closing up
---------------------------------------------------------------------------
function I.Arrange(f)
    if f.FormalizeSkin or f.FormalizeSettings or not I.IsStrip(f) then return false end
    local items = {}
    for _, lf in ipairs(f.FormalizeLayerFrames) do
        if I.What(lf.FormalizeLayerDef) then items[#items + 1] = lf end
    end
    table.sort(items, function(a, b) return (tonumber(a.FormalizeLayerDef.x) or 0) < (tonumber(b.FormalizeLayerDef.x) or 0) end)
    local gone, any = 0, false
    for i, lf in ipairs(items) do
        local l = lf.FormalizeLayerDef
        local o = P.Of(f, l) or {}
        local x, w = tonumber(l.x) or 0, tonumber(l.w) or 0
        if o.off or lf.FormalizeAway then
            local after = items[i + 1] and tonumber(items[i + 1].FormalizeLayerDef.x)
            local before = items[i - 1] and items[i - 1].FormalizeLayerDef
            gone = gone + (after and after - x or before and x + w - (tonumber(before.x) or 0) - (tonumber(before.w) or 0) or w)
        else
            any = true
            if gone ~= (lf.FormalizeInfoShift or 0) then
                lf.FormalizeInfoShift = gone
                if not lf.FormalizeUser then
                    lf:ClearAllPoints()
                    lf:SetPoint("TOPLEFT", f, "TOPLEFT", x - gone, -(tonumber(l.y) or 0))
                end
            end
        end
    end
    if gone == (f.FormalizeInfoGone or 0) then return true end
    f.FormalizeInfoGone = gone
    local wide = tonumber(f.FormalizeDef.w) or 0
    for _, lf in ipairs(f.FormalizeLayerFrames) do
        local l = lf.FormalizeLayerDef or {}
        if tostring(l.kind or "shape"):lower() == "shape" then
            local x, w = tonumber(l.x) or 0, tonumber(l.w) or 0
            if w > wide * 0.6 then lf:SetWidth(math.max(1, w - gone))
            elseif x + w / 2 > wide / 2 and not lf.FormalizeUser then
                lf:ClearAllPoints()
                lf:SetPoint("TOPLEFT", f, "TOPLEFT", x - gone, -(tonumber(l.y) or 0))
            end
            lf.FormalizeEmpty = not any or nil
            R.LayerAlpha(lf)
        end
    end
    return true
end
local applyFrame, set, reset = P.ApplyFrame, P.Set, P.Reset
function P.ApplyFrame(f)
    applyFrame(f)
    pcall(I.Arrange, f)
end
function P.Set(f, l, field, v)
    local r = set(f, l, field, v)
    if field == "off" then pcall(I.Arrange, f) end
    return r
end
function P.Reset(f, l)
    reset(f, l)
    pcall(I.Arrange, f)
end

---------------------------------------------------------------------------
-- The bubble
---------------------------------------------------------------------------
local hooked = setmetatable({}, { __mode = "k" })
function I.Tip(lf, e)
    if not GameTooltip or lf.FormalizeAway then return end
    S.TooltipPos.Own(GameTooltip, lf, "ANCHOR_BOTTOM")
    GameTooltip:AddLine(e[1])
    if e[2] then pcall(e[2], GameTooltip) end
    GameTooltip:Show()
end
function I.Attach(f)
    if type(f.FormalizeDef) ~= "table" or f.FormalizeSkin or f.FormalizeSettings then return end
    local strip = I.IsStrip(f)
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local e = Entry(lf.FormalizeLayerDef)
        local l = lf.FormalizeLayerDef or {}
        if strip and e and not lf.FormalizeMark and tostring(l.kind or ""):lower() == "text" then
            local name = I.MARKS[TextId(l) or ""]
            if name then lf.FormalizeMark = S.Extras.Mark(lf, lf.FormalizeFS, name, tonumber(l.w) or 0, tonumber(l.h) or 0) end
        end
        if e and e[2] and not hooked[lf] then
            hooked[lf] = true
            lf:EnableMouse(true)
            if lf.SetMouseClickEnabled then lf:SetMouseClickEnabled(false) end
            lf:SetScript("OnEnter", function(self) I.Tip(self, e) end)
            lf:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        end
    end
end
local prev = R.AfterParent
R.AfterParent = function(f)
    if prev then prev(f) end
    pcall(I.Attach, f)
end
for _, layout in ipairs(S.layouts or {}) do
    for _, f in ipairs(layout.frames or {}) do pcall(I.Attach, f) end
end
