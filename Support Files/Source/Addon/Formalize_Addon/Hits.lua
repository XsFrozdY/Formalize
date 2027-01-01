-- Formalize: where a Widget can be pointed at. Only what is there and can be seen counts: a Component that is switched
-- off, empty or at 0 % takes no mouse, and a Widget's clickable area (and the box you drag it by) is as large as what it
-- shows now, whatever size its box has in the design. Everything changes while you play, so it is looked at again and
-- again, a few Widgets with each picture.
local S = Formalize
local H = {}
S.Hits = H
local IsSecret = S.Bindings.IsSecret

local function Num(v) if type(v) ~= "nil" and not IsSecret(v) then return tonumber(v) end return nil end
local function Kind(l) return tostring(type(l) == "table" and l.kind or "shape"):lower() end
-- Nothing may be changed on a protected frame in a fight.
local function Free(o) return not (InCombatLockdown() and o.IsProtected and o:IsProtected()) end

-- Is this Component there to be seen? (A picture that only breathes or blinks is.)
function H.Seen(lf)
    local l = lf.FormalizeLayerDef
    if type(l) ~= "table" or lf.FormalizeToggledOff or lf.FormalizeEmpty or lf.FormalizeCtlPartOff then return false end
    if (Num(lf.FormalizeUiAlpha) or 1) <= 0 or (Num(l.alpha) or 1) <= 0 then return false end
    local user = lf.FormalizeUser
    if type(user) == "table" and Num(user.a) == 0 then return false end
    return lf:IsShown() and true or false
end
-- The whole Widget at 0 % (by the player; one that faded out comes back under the mouse, so it stays).
local function Gone(f)
    local a = S.Adjust and S.Adjust.Value and Num(S.Adjust.Value(f, "alpha"))
    return a ~= nil and a <= 0
end

local function Rect(o, k)
    local ok, x, y, w, h = pcall(o.GetRect, o)
    if not ok then return nil end
    x, y, w, h = Num(x), Num(y), Num(w), Num(h)
    if not x or not y or not w or not h or w <= 0 or h <= 0 then return nil end
    return x * k, y * k, (x + w) * k, (y + h) * k
end
-- What can be seen of a Widget, as how far it lies inside its box: left, right, top, bottom (less than 0: outside it).
-- all: with the Components that take the mouse by themselves (the box you drag); nil when nothing can be seen or read.
local OWN = { aura = true, actionbar = true, meter = true, questlist = true, chat = true, cooldowns = true, threatmeter = true, button = true, micromenu = true }
function H.Box(f, all)
    local base = Num(f:GetEffectiveScale())
    local fx, fy, fr, ft = Rect(f, 1)
    if not fx or not base or base <= 0 then return nil end
    local x0, y0, x1, y1, texts
    local function add(a, b, c, d) x0, y0, x1, y1 = math.min(x0 or a, a), math.min(y0 or b, b), math.max(x1 or c, c), math.max(y1 or d, d) end
    for pass = 1, 2 do
        for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
            local kind = Kind(lf.FormalizeLayerDef)
            if (kind == "text") == (pass == 2) and (all or not OWN[kind]) and H.Seen(lf) then
                local a, b, c, d = Rect(lf, (Num(lf:GetEffectiveScale()) or base) / base)
                if a then add(a, b, c, d) end
            end
        end
        if x0 and not all then break end   -- (texts alone only where there is nothing else)
    end
    if not x0 then return nil end
    return x0 - fx, fr - x1, ft - y1, y0 - fy
end

-- Everything in `o` that takes the mouse lets it through, or takes it again.
local quiet = setmetatable({}, { __mode = "k" })
local function Still(o, on, depth)
    if depth > 8 or not Free(o) then return end
    if on then
        if quiet[o] then
            pcall(o.EnableMouse, o, true)
            if quiet[o] == "wheel" and o.EnableMouseWheel then pcall(o.EnableMouseWheel, o, true) end
            quiet[o] = nil
        end
    elseif o.IsMouseEnabled and o:IsMouseEnabled() == true then
        local wheel = o.IsMouseWheelEnabled and o:IsMouseWheelEnabled() == true
        quiet[o] = wheel and "wheel" or true
        pcall(o.EnableMouse, o, false)
        if wheel then pcall(o.EnableMouseWheel, o, false) end
    end
    for _, c in ipairs({ o:GetChildren() }) do Still(c, on, depth + 1) end
end

local function Inset(o, l, r, t, b)
    if not o.SetHitRectInsets or not Free(o) then return end
    local key = ("%.0f %.0f %.0f %.0f"):format(l, r, t, b)
    if o.FormalizeHit == key then return end
    o.FormalizeHit = key
    pcall(o.SetHitRectInsets, o, l, r, t, b)
end
H.Inset = Inset

function H.Update(f)
    if f.FormalizeSkin or not f:IsShown() then return end
    local p = f.FormalizeDef or {}
    local mover = f.FormalizeMover
    if mover and mover:IsShown() then
        local l, r, t, b = H.Box(f, true)
        if l then
            local key = ("%.0f %.0f %.0f %.0f"):format(l, r, t, b)
            if mover.FormalizeHit ~= key and Free(f) then
                mover.FormalizeHit = key
                mover:ClearAllPoints()
                mover:SetPoint("TOPLEFT", f, "TOPLEFT", l, -t)
                mover:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -r, b)
            end
        end
    end
    if p.offscreen or p.settings or f.FormalizeHasMinimap then return end   -- (windows are as large as they look)
    local gone = Gone(f) and not S.unlocked
    if gone or f.FormalizeStill then
        if gone ~= (f.FormalizeStill or false) or gone then Still(f, not gone, 0) end
        f.FormalizeStill = gone or nil
        if gone then return end
    end
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local off = not H.Seen(lf)
        if off or lf.FormalizeStill then
            Still(lf, not off, 0)
            lf.FormalizeStill = off or nil
        end
    end
    if f.FormalizeUnit and f.IsMouseEnabled and f:IsMouseEnabled() == true then
        local l, r, t, b = H.Box(f)
        if l then Inset(f, l, r, t, b) end
    end
end

local at = 0
local ev = CreateFrame("Frame")
ev:SetScript("OnUpdate", function()
    local list = S.parents
    local n = type(list) == "table" and #list or 0
    for _ = 1, math.min(2, n) do
        at = at % n + 1
        pcall(H.Update, list[at])
    end
end)
