-- Formalize: plays a design's keyframed animations in game (checklist 1.11, 1.13, 4.19).
--
-- The exporter writes an item's timeline as
--   anim = { mode = "once" | "loop" | "continuous" | "endless", start = ms, stop = ms,
--            ch = { x = { ms, value, interp, ... }, y = ..., scale = ..., rotation = ...,
--                   opacity = ..., anchorx = ..., anchory = ... } }
-- on a layer (a Component) or on a parent (a Widget, or a Window's Widgets). The maths is the
-- Designer's own (Anim/Keyframes.cpp and Anim/Pose.cpp), so the game shows what the timeline
-- previews: all eight interpolations, and Loop / Endless between their start and end points.
--
-- Only plain layer frames are moved, never the parent frame itself: unit frames are secure
-- buttons, and moving them in combat is blocked. A parent's animation is applied to each of its
-- layers instead. Frames can't turn in WoW, so rotation turns each layer's pictures about their
-- centres. One driver frame runs all animations and sleeps when none is playing.

local S = Formalize
local A = {}
S.Anim = A
A.lastEvent = {}   -- event -> when it last began (ms)
A.lastEnd = {}     -- event -> when it last ended (ms)
A.on = {}          -- event -> true while it lasts (combat, a cast, "command:<name>" of a toggle, ...)
A.casting = nil    -- the spell being cast

local playing = {}   -- one entry per animated layer frame
local rates = {}     -- design key -> how fast its animations run (0 = held at their start; UiTab.lua)
local driver = CreateFrame("Frame")
driver:Hide()
local clock0

-- Animation time (ms): runs at the reduce-motion speed (Motion.lua), so "slower" stretches every
-- animation and "off" holds them still, without jumps when the setting changes.
local vnow, lastReal = 0, nil
local function Now()
    local real = (GetTime and GetTime() or 0) * 1000
    if lastReal then
        local sp = S.Motion and S.Motion.Speed() or 1
        vnow = vnow + (real - lastReal) * sp
    else
        vnow = real
    end
    lastReal = real
    return vnow
end
A.Now = Now

-- Interpolation 0..7: Linear, EaseIn, EaseOut, EaseInOut, Hold, Bezier, AutoBezier, Continuous.
local function Ease(mode, t, sa, sb)
    if mode == 1 then return t * t end
    if mode == 2 then return 1 - (1 - t) * (1 - t) end
    if mode == 3 or mode == 5 then return t * t * (3 - 2 * t) end
    if mode == 4 then return 0 end
    if mode == 6 or mode == 7 then
        local t2, t3 = t * t, t * t * t
        return (-2 * t3 + 3 * t2) + (t3 - 2 * t2 + t) * sa + (t3 - t2) * sb
    end
    return t
end

-- The value of one channel at ms; keys is the flat { ms, value, interp, ... } list.
function A.Evaluate(keys, ms, def)
    local n = type(keys) == "table" and math.floor(#keys / 3) or 0
    if n == 0 then return def end
    local function K(i) return keys[i * 3 - 2], keys[i * 3 - 1], keys[i * 3] end
    local m1, v1 = K(1)
    if ms <= m1 then return v1 end
    local mn, vn = K(n)
    if ms >= mn then return vn end
    for i = 1, n - 1 do
        local am, av, amode = K(i)
        local bm, bv = K(i + 1)
        if ms >= am and ms <= bm then
            local span = math.max(1e-9, bm - am)
            local t = (ms - am) / span
            local dv = bv - av
            local sa, sb = 0, 0
            if math.abs(dv) > 1e-12 then
                local f = (amode == 7) and 1 or 0.5
                if i > 1 then
                    local pm, pv = K(i - 1)
                    sa = ((bv - pv) / (bm - pm)) * span / dv * f
                end
                if i + 2 <= n then
                    local nm, nv = K(i + 2)
                    sb = ((nv - av) / (nm - am)) * span / dv * f
                end
            end
            return av + dv * Ease(amode, t, sa, sb)
        end
    end
    return vn
end

-- Where on its timeline an item is at ms since it started (Loop and Endless repeat start..stop).
function A.LocalTime(anim, ms)
    local mode = anim.mode
    if mode ~= "loop" and mode ~= "endless" then return ms end
    local start, stop = tonumber(anim.start) or 0, tonumber(anim.stop) or 0
    if stop - start < 1 or ms < start then return ms end
    return start + math.fmod(ms - start, stop - start)
end

-- The pose of an anim at ms: offset x, y (design px), scale, rotation (degrees, clockwise),
-- opacity (0..1) and the anchor as fractions of the box.
function A.Pose(anim, ms)
    local ch = type(anim) == "table" and type(anim.ch) == "table" and anim.ch or {}
    local t = A.LocalTime(anim, ms)
    local function v(name, def) return A.Evaluate(ch[name], t, def) end
    return v("x", 0), v("y", 0), v("scale", 100) / 100, v("rotation", 0), math.max(0, math.min(1, v("opacity", 100) / 100)),
        v("anchorx", 50) / 100, v("anchory", 50) / 100
end

-- The same of something others hang on: only what they take over of it (take: m, s, t, f), with the opacity it is set to.
local function Taken(g, ms)
    local x, y, s, r, a, ax, ay = A.Pose(g.anim, ms)
    local take = g.take
    if take then
        if not take:find("m", 1, true) then x, y = 0, 0 end
        if not take:find("s", 1, true) then s = 1 end
        if not take:find("t", 1, true) then r = 0 end
        a = take:find("f", 1, true) and a * (tonumber(g.set) or 1) or 1
    end
    return x, y, s, r, a, ax, ay
end

-- True once a "once" or "continuous" timeline is past its last key (it then holds its end).
-- How long one run of a timeline is.
local function Length(anim)
    local last = 0
    for _, keys in pairs(type(anim.ch) == "table" and anim.ch or {}) do
        if type(keys) == "table" then last = math.max(last, tonumber(keys[#keys - 2]) or 0) end
    end
    if type(anim.frames) == "table" then last = math.max(last, ((tonumber(anim.frames.n) or 1) - 1) * (tonumber(anim.frames.step) or 33)) end
    return math.max(1, (anim.mode == "loop" or anim.mode == "endless") and tonumber(anim.stop) or last)
end
local function Finished(anim, ms)
    if not anim then return true end
    if anim.mode == "loop" or anim.mode == "endless" then return false end
    local last = 0
    for _, keys in pairs(type(anim.ch) == "table" and anim.ch or {}) do
        if type(keys) == "table" then last = math.max(last, tonumber(keys[#keys - 2]) or 0) end
    end
    if type(anim.frames) == "table" then last = math.max(last, ((tonumber(anim.frames.n) or 1) - 1) * (tonumber(anim.frames.step) or 33)) end
    return ms > last
end

local function Over(e, ms)
    for _, g in ipairs(e.links or {}) do if not Finished(g.anim, ms) then return false end end
    for _, g in ipairs(e.groups or {}) do if not Finished(g.anim, ms) then return false end end
    return Finished(e.own, ms) and Finished(e.parent, ms)
end

-- Is this the spell a trigger waits for? (No spell named: any.)
local function Spell(want, got)
    return not want or want == "" or (got ~= nil and tostring(got):lower() == tostring(want):lower())
end

-- Whether an effect plays now: always, during, event, after, stopon, stopduring, toggle. Designs
-- exported before the triggers were one system name the event itself ("combat", "casting", ...).
-- logic: the rules of Logic.lua. len = how long one run of it is.
local function FxOn(fx, visible, unit)
    local mode, ev = fx.trigger or "always", fx.event
    if mode == "always" then return true end
    if mode == "logic" then
        if type(fx.logic) ~= "table" or not S.Logic then return false end
        local len = tonumber(fx.total) or (fx.keys and tonumber(fx.keys.stop)) or 1000 / math.max(0.05, tonumber(fx.speed) or 1)
        return (S.Logic.Playing(S.Logic.Rule(fx.logic, unit), math.max(1, len)))
    end
    if not ev then
        if mode == "combat" then return InCombatLockdown and InCombatLockdown() end
        return (A.lastEvent[mode] or -1e9) > Now() - 1500
    end
    local lasts = A.on[ev] and (ev ~= "casting" or Spell(fx.spell, A.casting)) or false
    if mode == "during" or mode == "toggle" then return lasts end
    if mode == "stopduring" then return not lasts end
    local when = mode == "after" and A.lastEnd[ev] or mode ~= "after" and A.lastEvent[ev] or -1e9
    if ev == "casting" and not Spell(fx.spell, A.lastSpell) then when = -1e9 end
    if mode == "stopon" then
        -- stopped from then on, until the design is shown anew
        if not visible then fx.since = Now() elseif not fx.since then fx.since = Now() end
        return when < fx.since
    end
    return when > Now() - 1500
end

-- Turns every picture of a layer frame (and of the frames inside it) about its centre.
-- (any: its drawn shapes and texts too, wherever the game can turn them)
local function Turn(f, rad, depth, any)
    if depth > 3 then return end
    if f.FormalizeTurns then S.Render.ShowTurn(f, -rad)   -- (drawn turned: its pictures stay upright)
    else for _, r in ipairs({ f:GetRegions() }) do
        if r and any and not r.SetRotation and type(r.FormalizeSvg) == "table" and rad ~= 0 and not r.FormalizeTwin
            and not S.Render.Reveal.Masked(r.FormalizeSvg.host) then   -- (there it has a twin that turns: Kinds/Reveal.lua)
            -- a vector object can't turn: the same picture as a texture takes its place
            local v = r.FormalizeSvg
            local t = S.Render.MakeVector(v.host, v.layout, v.file, v.layer, true)
            r.FormalizeTwin = t or true
            if t and not t.SetRotation then t:Hide() t = nil end   -- (this client can't turn it: it stays as it is)
            if t then t:SetAllPoints(r) t:SetAlpha(r:GetAlpha() or 1) r:SetAlpha(0) pcall(t.SetRotation, t, rad) end
        end
        if r and r.SetRotation and r.GetObjectType and (any or r:GetObjectType() == "Texture") then pcall(r.SetRotation, r, rad) end
    end end
    for _, c in ipairs({ f:GetChildren() }) do
        if c then Turn(c, rad, depth + 1, any) end
    end
end

-- An Unbound Flash or Fade tints the whole screen in its colour: one overlay per effect,
-- above the game world and never taking the mouse.
local function ScreenOverlay(fx)
    if fx.overlay then return fx.overlay end
    local o = CreateFrame("Frame", nil, UIParent)
    o:SetAllPoints(UIParent)
    pcall(o.SetFrameStrata, o, "FULLSCREEN")
    if o.EnableMouse then o:EnableMouse(false) end
    local t = o:CreateTexture(nil, "OVERLAY")
    t:SetAllPoints(o)
    local hex = tostring(fx.color or "#FFFFFF")
    local r, g, b = tonumber(hex:sub(2, 3), 16) or 255, tonumber(hex:sub(4, 5), 16) or 255, tonumber(hex:sub(6, 7), 16) or 255
    t:SetColorTexture(r / 255, g / 255, b / 255, 1)
    o:SetAlpha(0)
    fx.overlay = o
    return o
end

-- How strong an effect that follows health or resource is now, 0..1; nil: the game keeps the value secret.
-- (part: its Component; the player can move the range of the health flash on it: Parts.lua)
function A.Follows(fx, unit, part)
    local percent, cur, max = UnitHealthPercent, UnitHealth, UnitHealthMax
    if fx.follow == "power" then percent, cur, max = UnitPowerPercent, UnitPower, UnitPowerMax end
    local v = A.Share(percent, cur, max, unit)
    if not v then return nil end
    local own = part and part.FormalizeOwn
    local from, full = tonumber(fx.from) or 1, tonumber(fx.full) or 0.2
    if fx.follow == "health" and own then
        from = (tonumber(own["unitframes.flash.from"]) or from * 100) / 100
        full = (tonumber(own["unitframes.flash.full"]) or full * 100) / 100
    end
    fx.fromNow, fx.fullNow = from, full
    if from <= full then return v <= full and 1 or 0 end
    return math.max(0, math.min(1, (from - v) / (from - full)))
end
function A.Veil(e, fx, alpha, low)
    if not (C_CurveUtil and C_CurveUtil.CreateCurve) then return end
    if e.curve == nil then local ok, c = pcall(C_CurveUtil.CreateCurve) e.curve = ok and c or false end
    local c = e.curve
    if not c then return end
    local from, full = fx.fromNow or tonumber(fx.from) or 1, fx.fullNow or tonumber(fx.full) or 0.2
    pcall(function()
        c:ClearPoints()
        c:AddPoint(0, alpha * low)
        if full > 0 then c:AddPoint(full, alpha * low) end
        if from > full then c:AddPoint(from, alpha) end
        if from < 1 then c:AddPoint(1, alpha) end
        if fx.follow == "power" then e.frame:SetAlpha(UnitPowerPercent(e.unit, nil, false, c)) else e.frame:SetAlpha(UnitHealthPercent(e.unit, true, c)) end
    end)
end

-- Placing a frame makes the game lay out everything in it again: one that is there already is left alone. (The frame
-- itself is asked, since others place layers too; what it answered right after placing is what it is compared with.)
local function Place(e, f, scale, x, y)
    if e.ps == scale and e.px == x and e.py == y and f.GetPoint and f:GetNumPoints() == 1 and f:GetScale() == e.gs then
        local _, _, _, gx, gy = f:GetPoint(1)
        if not (issecretvalue and (issecretvalue(gx) or issecretvalue(gy))) and gx == e.gx and gy == e.gy then return end
    end
    f:SetScale(scale)
    f:ClearAllPoints()
    f:SetPoint("TOPLEFT", e.holder, "TOPLEFT", x, y)
    e.ps, e.px, e.py = scale, x, y
    if f.GetPoint and f.GetScale and f.GetNumPoints then
        local _, _, _, gx, gy = f:GetPoint(1)
        e.gs, e.gx, e.gy = f:GetScale(), gx, gy
    else e.ps = nil end
end

-- Places one animated layer frame for time ms (fxms: its Effects' own time, when its timeline waits).
local function Apply(e, ms, fxms)
    fxms = fxms or ms
    local x, y, w, h = e.x, e.y, e.w, e.h
    local cx, cy = x + w / 2, y + h / 2
    local scale, rot, alpha = 1, 0, e.alpha
    local veil   -- a Flash whose strength is a secret value: { effect, its opacity now }
    -- own animation: about its own anchor, then its offset
    if e.own then
        -- moving points: the picture of this moment (R.BuildShape made one per step)
        local pics = e.frame.FormalizeFrames
        if pics then
            local k = math.floor(A.LocalTime(e.own, ms) / pics.step + 0.5) + 1
            k = math.max(1, math.min(#pics, k))
            if k ~= pics.shown then
                if pics[pics.shown] then pics[pics.shown]:SetAlpha(0) end
                pics[k]:SetAlpha(1)
                pics.shown = k
            end
        end
        local ox, oy, s, r, a, ax, ay = A.Pose(e.own, ms)
        local px, py = x + w * ax, y + h * ay
        local rad = math.rad(r)
        local dx, dy = (cx - px) * s, (cy - py) * s
        cx = px + dx * math.cos(rad) - dy * math.sin(rad) + ox
        cy = py + dx * math.sin(rad) + dy * math.cos(rad) + oy
        scale, rot, alpha = scale * s, rot + r, alpha * a
    end
    -- effects that play in game (the Designer's Export/GameSupport.cpp): about the layer's centre
    if e.fx and S.Motion and not S.Motion.Effects() then
        for _, fx in ipairs(e.fx) do
            if fx.unbound and fx.overlay then fx.overlay:SetAlpha(0) end
        end
    elseif e.fx and not e.still then
        for _, fx in ipairs(e.fx) do
            local on = FxOn(fx, e.frame:IsVisible(), e.unit)
            local ms, sp, op, keyed = fxms, tonumber(fx.speed) or 1, tonumber(fx.strength) or 1, fx.keys
            local k = fx.kind
            local function key(name, def) return A.Evaluate(keyed.ch[name], A.LocalTime(keyed, ms), def) end
            if keyed then sp, op = key("speed", sp), key("strength", op) end
            if fx.follow and on then
                -- stronger the lower health or resource is: nothing at `from`, all of it at `full`
                local s = A.Follows(fx, e.unit, e.part)
                if s then op = op * s
                elseif k == "flash" or k == "fade" then
                    -- a secret value: the game itself mixes the two opacities by it
                    local low = tonumber(fx.low) or (k == "flash" and 0.3 or 0)
                    local c = 0.5 + 0.5 * math.cos(2 * math.pi * ms * sp / (k == "flash" and 600 or 2000))
                    veil, op = { fx, 1 - op + op * (low + (1 - low) * c) }, 0
                else op = 0 end
            end
            if fx.unbound and (k == "flash" or k == "fade") then
                -- Unbound: the screen, not the Component
                local o = ScreenOverlay(fx)
                local a = 0
                if on and e.frame:IsVisible() then
                    if k == "flash" then a = 0.35 * (0.5 + 0.5 * math.cos(2 * math.pi * ms * sp / 600))
                    else a = 0.25 * (0.5 - 0.5 * math.cos(2 * math.pi * ms * sp / 2000)) end
                end
                o:SetAlpha(a * op)
            elseif on then
                if k == "pulse" then scale = scale * (1 + op * (keyed and key("amount", tonumber(fx.amount) or 0.08) or tonumber(fx.amount) or 0.08) * math.sin(2 * math.pi * ms * sp / 1000))
                elseif k == "flash" or k == "fade" then
                    local low = tonumber(fx.low) or (k == "flash" and 0.3 or 0)
                    if keyed then low = key("low", low) end
                    local c = 0.5 + 0.5 * math.cos(2 * math.pi * ms * sp / (k == "flash" and 600 or 2000))
                    alpha = alpha * (1 - op + op * (low + (1 - low) * c))
                elseif k == "spin" then rot = rot + (fx.back and -360 or 360) * ms * sp / 2000 end
            end
        end
    end
    -- pictures and particles (FxPlay.lua)
    if e.frame.FormalizeFx then
        local plays = not e.still and (not S.Motion or S.Motion.Effects()) and e.frame:IsVisible()
        S.FxPlay.Step(e.frame, fxms, plays and function(fx) return FxOn(fx, true, e.unit) end or nil, e.own and function() return A.LocalTime(e.own, ms) end or nil)
    end
    -- first what it hangs on itself; then the parent's animation: about the parent's anchor, then its offset
    -- (then the same for what its Widget hangs on, and the Window and the UI it sits in, each about its own box)
    local links = e.links and #e.links or 0
    for k = -links, e.groups and #e.groups or 0 do   -- (-links .. -1: its own, 0: the parent, 1 on: the groups)
        if k ~= 0 or e.parent then
        local g = k > 0 and e.groups[k] or k < 0 and e.links[k + links + 1] or nil
        local ox, oy, s, r, a, ax, ay
        if g then ox, oy, s, r, a, ax, ay = Taken(g, ms) else ox, oy, s, r, a, ax, ay = A.Pose(e.parent, ms) end
        local px, py = e.pw * ax, e.ph * ay
        if g then   -- (seen from the first member of a group: the others stand further on)
            local f = k > 0 and e.holder   -- (its own part stands in the same member)
            px = (g.x or 0) + (g.w or 0) * ax - (f and tonumber(f.FormalizeCellX) or 0)
            py = (g.y or 0) + (g.h or 0) * ay - (f and tonumber(f.FormalizeCellY) or 0)
        end
        local rad = math.rad(r)
        local dx, dy = (cx - px) * s, (cy - py) * s
        cx = px + dx * math.cos(rad) - dy * math.sin(rad) + ox
        cy = py + dx * math.sin(rad) + dy * math.cos(rad) + oy
        scale, rot, alpha = scale * s, rot + r, alpha * a
        end
    end
    -- what the player changed in game (Parts.lua): the whole Widget turned about its middle, then
    -- the part moved, sized, turned and faded about its own
    if e.whole then
        local rad = math.rad(e.whole)
        local dx, dy = cx - e.pw / 2, cy - e.ph / 2
        cx, cy = e.pw / 2 + dx * math.cos(rad) - dy * math.sin(rad), e.ph / 2 + dx * math.sin(rad) + dy * math.cos(rad)
        if not e.quarter then rot = rot + e.whole end   -- (a bar was built turned)
    end
    if e.wide then
        -- the whole Widget wider or higher: every part's place and size with it
        cx, cy, w, h = cx * e.wide[1], cy * e.wide[2], w * e.wide[1], h * e.wide[2]
    end
    local u = e.user
    if u then
        cx, cy, scale, rot, alpha = cx + (u.x or 0), cy + (u.y or 0), scale * (u.s or 1), rot + (not e.quarter and u.r or 0), alpha * (u.a or 1)
        w, h = w * (u.w or 1), h * (u.h or 1)
    end
    local f = e.frame
    if e.holder and e.holder.FormalizeSkinTarget then
        -- behind a Blizzard window the layer keeps to the window's edges (Skins.lua): only fades and turns
        f:SetAlpha(alpha)
        if rot ~= e.turned then e.turned = rot Turn(f, -math.rad(rot), 0, e.any) end
        e.at = ms
        return
    end
    if e.sized or e.wide or e.boxed or (u and (u.w or u.h)) then
        e.sized = e.wide ~= nil or u ~= nil and (u.w or u.h) ~= nil
        f:SetSize(w, h)
        e.boxed = nil
    end
    scale = math.max(0.01, scale)
    Place(e, f, scale, (cx - w * scale / 2) / scale, -(cy - h * scale / 2) / scale)
    f:SetAlpha(alpha)
    if veil then A.Veil(e, veil[1], alpha, veil[2]) end
    if rot ~= e.turned then
        e.turned = rot
        Turn(f, -math.rad(rot), 0, e.any)   -- WoW turns anticlockwise; the Designer's y runs down
    end
    e.at = ms
end

-- A timeline that only fades, round and round, needs nobody to work out every picture: the game runs it itself (an
-- AnimationGroup, on its own clock), and Lua does nothing while it plays. Everything else stays as it is below: turning,
-- moving points, events, effects and what hangs on something else.
local HAND_STEPS, HAND_MOST = 12, 90   -- straight pieces a curve is made of (about one percent off at most); the most of them
local function Handable(e)
    local own = e.own
    if e.parent or e.fx or e.groups or e.links or e.event or e.rule or not own or own.trigger or own.frames or e.frame.FormalizeFx then return false end
    if own.mode ~= "loop" and own.mode ~= "endless" or (tonumber(own.start) or 0) ~= 0 or (tonumber(own.stop) or 0) < 100 then return false end
    local fades = false
    for name, keys in pairs(own.ch or {}) do
        for i = 5, type(keys) == "table" and #keys or 0, 3 do
            if keys[i] ~= keys[2] then
                if name ~= "opacity" then return false end
                fades = true
            end
        end
    end
    return fades and type(e.frame.CreateAnimationGroup) == "function"
end
-- The moments its opacity is given at: { ms, opacity, whether it stays so until the next one }.
local function Moments(own)
    local keys, stop, out = own.ch.opacity, tonumber(own.stop), {}
    local function add(ms) out[#out + 1] = { ms, math.max(0, math.min(1, A.Evaluate(keys, ms, 100) / 100)) } end
    local last = 0
    add(0)
    for i = 1, math.floor(#keys / 3) do
        local ms = keys[i * 3 - 2]
        if ms > last then
            local mode = i > 1 and keys[i * 3 - 3] or 0
            local to, n = math.min(ms, stop), (mode == 0 or mode == 4) and 1 or HAND_STEPS
            out[#out][3] = mode == 4
            for k = 1, n do add(last + (to - last) * k / n) end
            last = to
            if ms >= stop then break end
        end
    end
    if last < stop then add(stop) end
    return out
end
local function HandBack(e)
    if e.hand then pcall(e.hand.Stop, e.hand) end
    e.hand, e.handAs = nil, nil
end
-- Gives it to the game, or looks after it there. True while the game runs it.
local function Hand(e, at, rate)
    if e.noHand == nil then e.noHand = not Handable(e) end
    if e.noHand then return false end
    local speed = rate * (S.Motion and S.Motion.Speed() or 1)
    if speed <= 0 then HandBack(e) return false end
    local alpha = e.alpha * (e.user and e.user.a or 1)
    local stop = tonumber(e.own.stop)
    if e.hand and e.handAs == alpha and e.handSpeed == speed then
        -- (what is hidden may be stopped by the game: looked at now and then)
        local real = GetTime()
        if real < (e.handLook or 0) then return true end
        e.handLook = real + 0.5
        if not e.frame:IsVisible() then return true end
        if e.hand:IsPlaying() then e.handMisses = nil return true end
        e.handMisses = (e.handMisses or 0) + 1
        if e.handMisses > 4 then HandBack(e) e.noHand = true return false end
        e.hand:Play(false, math.fmod(at, stop) / 1000)
        return true
    end
    local ok, g = pcall(function()
        local g = e.handGroup
        if g then g:Stop() end
        if not g or e.handAs ~= alpha then
            local m = Moments(e.own)
            if #m - 1 > HAND_MOST then error("too long") end
            if not g then
                g = e.frame:CreateAnimationGroup()
                g:SetLooping("REPEAT")
                e.handGroup, e.handSteps = g, {}
            end
            for i = 1, #m - 1 do
                local a = e.handSteps[i] or g:CreateAnimation("Alpha")
                e.handSteps[i] = a
                a:SetOrder(i)
                a:SetDuration((m[i + 1][1] - m[i][1]) / 1000)
                a:SetFromAlpha(m[i][2] * alpha)
                a:SetToAlpha((m[i][3] and m[i][2] or m[i + 1][2]) * alpha)
            end
        end
        g:SetAnimationSpeedMultiplier(speed)
        g:Play(false, math.fmod(at, stop) / 1000)
        return g
    end)
    if not ok then HandBack(e) e.noHand = true return false end
    e.hand, e.handAs, e.handSpeed, e.handLook = g, alpha, speed, GetTime() + 0.5
    return true
end

local sinceDraw = 0
local function Tick(_, dt)
    if not clock0 or #playing == 0 then driver:Hide(); return end
    -- performance mode: at most 20 frames a second
    local gap = S.Motion and S.Motion.FrameGap() or 0
    sinceDraw = sinceDraw + (dt or 0)
    if gap > 0 and sinceDraw < gap then return end
    sinceDraw = 0
    local ms = Now() - clock0
    local any = false
    for i = #playing, 1, -1 do
        local e = playing[i]
        if e.frame.FormalizeAnimStop then
            HandBack(e)
            table.remove(playing, i)
        elseif rates[e.design] == 0 then
            if not e.still then e.still = true; HandBack(e); pcall(Apply, e, 0) end   -- turned off for this UI: at rest
        elseif e.rule and A.Follow(e, ms) then   -- (Follow answers nothing: only looked after here)
        elseif e.waiting then
            any = any or e.fx ~= nil   -- waits for its event (A.Fire); effects on it still run
            if e.fx then pcall(Apply, e, e.held or 0, (ms - (e.f0 or 0)) * (rates[e.design] or 1)) end
        else
            local at = (ms - e.t0) * (rates[e.design] or 1)
            local given = Hand(e, at, rates[e.design] or 1)
            if given then e.at = at end
            local ok = given or pcall(Apply, e, at, (ms - (e.f0 or 0)) * (rates[e.design] or 1))
            if ok and e.rule then any = true
            elseif ok and e.event and (e.mode or "event") ~= "stopon" and e.mode ~= "stopduring" and Over(e, at) then
                e.waiting, e.held = true, at   -- played: holds its end until its event happens again
            elseif not ok or (not e.fx and not e.event and Over(e, at)) then
                table.remove(playing, i)   -- a finished "once" holds where it ended
            else
                any = true
            end
        end
    end
    if not any then driver:Hide() end
end
driver:SetScript("OnUpdate", Tick)

-- Starts a layer frame's animation: its own (l.anim), its effects (l.fx) and its parent's (p.anim).
-- holder is the frame the layer is placed in; l and p are the exported tables.
function A.Entry(lf, holder, p, l)
    local b = lf.FormalizeBox
    if b then l = setmetatable({ x = b[1], y = b[2], w = b[3], h = b[4] }, { __index = l }) end
    return { design = holder and holder.FormalizeLayout and holder.FormalizeLayout.key, frame = lf, holder = holder,
        x = tonumber(l.x) or 0, y = tonumber(l.y) or 0, w = tonumber(l.w or p.w) or 100, h = tonumber(l.h or p.h) or 100,
        pw = tonumber(p.w) or 100, ph = tonumber(p.h) or 100, alpha = tonumber(l.alpha) or 1, turned = 0,
        any = tostring(l.kind or "shape"):lower() ~= "bar" }
end

-- The place and size a layer rests at has changed (Extras.lua, Fit): its animation and the player's own changes go from
-- there. Without this the next picture of the animation would put it back where the design has it.
function A.Rebox(lf, x, y, w, h)
    lf.FormalizeBox = { x, y, w, h }
    local e = lf.FormalizeAnim
    if not e then return end
    e.x, e.y, e.w, e.h, e.boxed = x, y, w, h, true
    pcall(Apply, e, e.at or 0)
end

-- Places a layer frame again where it is now, with what the player changed (user = { x, y, s, w, h, r, a };
-- whole = degrees its Widget is turned; alpha = its own opacity). Layers without animation get an entry that never plays.
-- wide = { w, h }: how much wider and higher its Widget is.
function A.PlaceUser(lf, holder, p, l, user, whole, alpha, wide)
    local e = lf.FormalizeAnim
    if not e then
        if not user and not whole and not wide then return false end
        e = A.Entry(lf, holder, p, l)
        lf.FormalizeAnim = e
    end
    e.user, e.whole, e.alpha, e.wide = user, whole, alpha, wide
    e.quarter = tostring(l.kind or "shape"):lower() == "bar"
    return pcall(Apply, e, e.at or 0)
end

-- unit: the one its Widget shows.
function A.Attach(lf, holder, p, l, unit)
    local own = type(l) == "table" and type(l.anim) == "table" and l.anim or nil
    local parent = type(p) == "table" and type(p.anim) == "table" and p.anim or nil
    local fx = type(l) == "table" and type(l.fx) == "table" and #l.fx > 0 and l.fx or nil
    local groups = type(p) == "table" and type(p.groups) == "table" and #p.groups > 0 and p.groups or nil
    local links = type(l) == "table" and type(l.links) == "table" and #l.links > 0 and l.links or nil
    if not own and not parent and not fx and not groups and not links then return end
    clock0 = clock0 or Now()
    local e = A.Entry(lf, holder, p, l)
    e.groups, e.links, e.unit, e.part = groups, links, unit or "player", lf
    e.own, e.parent, e.fx, e.t0, e.f0 = own, parent, fx, Now() - clock0, Now() - clock0
    local trig = (own and own.trigger and own) or (parent and parent.trigger and parent)
    for _, g in ipairs(links or {}) do trig = trig or (g.anim and g.anim.trigger and g.anim) end
    for _, g in ipairs(groups or {}) do trig = trig or (g.anim and g.anim.trigger and g.anim) end
    if trig then
        e.event, e.spell, e.mode = trig.event, trig.spell, trig.trigger
        local lasts = e.event and A.on[e.event]
        if e.mode == "logic" then
            e.event, e.waiting = "logic", true
            e.rule = S.Logic and type(trig.logic) == "table" and S.Logic.Rule(trig.logic, unit) or nil
            e.len = Length(trig)
        elseif e.mode == "stopon" then e.waiting = nil
        elseif e.mode == "during" or e.mode == "toggle" then e.waiting = not lasts or nil
        elseif e.mode == "stopduring" then e.waiting = lasts or nil
        else e.waiting = true end
    end
    playing[#playing + 1] = e
    lf.FormalizeAnim = e
    pcall(Apply, e, 0)
    driver:Show()
    return e
end

-- How fast a design's animations run: 1 as designed, 2 twice as fast, 0 off. What plays goes on from where it is.
function A.SetRate(design, rate)
    local was = rates[design] or 1
    rate = tonumber(rate) or 1
    if was == rate then return end
    rates[design] = rate
    clock0 = clock0 or Now()
    local ms = Now() - clock0
    for _, e in ipairs(playing) do
        if e.design == design then
            if rate == 0 then e.still = nil
            elseif was == 0 then e.still = nil; e.t0 = ms
            else e.t0 = ms - (ms - e.t0) * was / rate end
        end
    end
    if #playing > 0 then driver:Show() end
end

-- Stops a layer frame's animation (it stays where it is).
function A.Stop(lf)
    if lf then lf.FormalizeAnimStop = true end
end

-------------------------------------------------------------------- triggers
local function Start(e, from)
    e.waiting, e.held = nil, nil
    e.t0 = Now() - clock0 - (from or 0) / math.max(0.01, rates[e.design] or 1)
end
-- Halts a timeline: at its start (hold nil) or where it is.
local function Halt(e, hold)
    if e.waiting then return end
    e.held = hold and (Now() - clock0 - e.t0) * (rates[e.design] or 1) or nil
    e.waiting = true
    pcall(Apply, e, e.held or 0)
end

-- Timelines with logic rules: started, repeated and stopped as their rule says (e.round = the run of
-- the rule it plays). A loop repeats whatever the item's own Repeats says.
local function Follow(e, ms)
    local on, since = S.Logic.Playing(e.rule, e.len / math.max(0.01, rates[e.design] or 1))
    if on and e.round ~= e.rule.round then
        e.round = e.rule.round
        Start(e, (Now() - since) * (rates[e.design] or 1))
    elseif not on and not e.waiting then
        -- run once holds its end, what looped goes back to its start
        local k = e.rule.kind
        Halt(e, k == "once" or k == "oncestop")
    end
    local k = e.rule.kind
    if not e.waiting and k ~= "once" and k ~= "oncestop" and ms and ms - e.t0 >= e.len / math.max(0.01, rates[e.design] or 1)
        and Over(e, e.len + 1) then Start(e) end
end
A.Follow = Follow
function A.LogicChanged()
    clock0 = clock0 or Now()
    for _, e in ipairs(playing) do if e.rule then Follow(e) end end
    if #playing > 0 then driver:Show() end
end

-- An event began. "On Event" timelines play from their start, "During" ones start, "Stop on" and
-- "Stop during" ones halt; effects look at A.on, A.lastEvent and A.lastEnd themselves.
-- spell is the cast's name for "casting". An event that only happens (a command) never lasts.
function A.Fire(event, spell, lasts)
    A.lastEvent[event] = Now()
    if event == "casting" then A.casting, A.lastSpell = spell, spell end
    local was = A.on[event]
    if lasts then A.on[event] = true end
    if lasts and S.Logic then S.Logic.StateChanged() end
    clock0 = clock0 or Now()
    for _, e in ipairs(playing) do
        if e.event == event and (event ~= "casting" or Spell(e.spell, spell)) then
            local m = e.mode or "event"
            if m == "event" then Start(e)
            elseif (m == "during" or m == "toggle") and lasts and (not was or e.waiting) then Start(e)
            elseif m == "stopon" or (m == "stopduring" and lasts) then Halt(e, true) end
        end
    end
    if #playing > 0 then driver:Show() end
end

-- An event ended: "During" timelines go back to their start, "After" ones play, "Stop during" go on.
function A.End(event)
    if not A.on[event] then return end
    A.on[event] = nil
    if S.Logic then S.Logic.StateChanged() end
    A.lastEnd[event] = Now()
    clock0 = clock0 or Now()
    for _, e in ipairs(playing) do
        if e.event == event and (event ~= "casting" or Spell(e.spell, A.casting)) then
            if e.mode == "during" or e.mode == "toggle" then Halt(e)
            elseif e.mode == "after" then Start(e)
            elseif e.mode == "stopduring" and e.waiting then Start(e, e.held) end
        end
    end
    if event == "casting" then A.casting = nil end
    if #playing > 0 then driver:Show() end
end

-- Begins or ends a lasting state when it changed.
function A.State(event, now)
    if now and not A.on[event] then A.Fire(event, nil, true)
    elseif not now and A.on[event] then A.End(event) end
end

-- /flz toggle <name>: turns "During Toggle" timelines and effects on and off. True = now on.
function A.Toggle(name)
    local ev = "command:" .. name
    A.State(ev, not A.on[ev])
    return A.on[ev] == true
end

local watch = CreateFrame("Frame")
-- A share of the most (0..1). Health and power may be secret values addons can't do maths on: then
-- it isn't known, and low / full never fire.
local function plain(v) if (issecretvalue and issecretvalue(v)) or v == nil then return nil end return tonumber(v) end
function A.Share(percent, cur, max, unit)
    unit = unit or "player"
    local ok, pct = pcall(percent or plain, percent and unit or nil)
    pct = ok and plain(pct) or nil
    if not pct and cur and max then
        local c, m = plain(cur(unit)), plain(max(unit))
        pct = c and m and m > 0 and c / m * 100 or nil
    end
    if pct and pct > 1 then pct = pct / 100 end   -- 0..100 or 0..1, both seen
    return pct
end
local Share = A.Share
-- Whether your health is low while the game keeps it secret: its own red warning at the edge of the screen says so, at
-- the same 35 percent. nil: it can't tell (the player turned that warning off, or a window fills the screen).
function A.LowSensor()
    local f = rawget(_G, "LowHealthFrame")
    if type(f) ~= "table" or not f.IsShown then return nil end
    if UnitIsDeadOrGhost and UnitIsDeadOrGhost("player") then return false end
    local ok, off = pcall(function() return GetCVarBool("doNotFlashLowHealthWarning") end)
    if ok and off or (GetUIPanel and GetUIPanel("fullscreen")) then return nil end
    return f:IsShown() and true or false
end
local sensed = false
local Health
function Health()
    local h = Share(UnitHealthPercent, UnitHealth, UnitHealthMax)
    if h then A.State("lowhealth", h < 0.35) A.State("fullhealth", h >= 0.999) return end
    local low = A.LowSensor()
    if low ~= nil then A.State("lowhealth", low) end
    local f = rawget(_G, "LowHealthFrame")
    if not sensed and type(f) == "table" and f.HookScript then
        sensed = true
        for _, e in ipairs({ "OnShow", "OnHide" }) do
            f:HookScript(e, function() Health() if S.Logic then S.Logic.Asked("UNIT_HEALTH", "player") end end)
        end
    end
end
local function Power()
    local p = Share(UnitPowerPercent, UnitPower, UnitPowerMax)
    if p then A.State("lowpower", p < 0.25) A.State("fullpower", p >= 0.999) end
end
-- Something that is over at once ("Gaining experience") lasts this long.
local function Moment(event, sec)
    A.Fire(event, nil, true)
    if C_Timer and C_Timer.After then
        local mine = {}
        A.moments = A.moments or {}
        A.moments[event] = mine
        C_Timer.After(sec, function() if A.moments[event] == mine and not (event == "powergain" and A.restoring) then A.End(event) end end)
    else A.End(event) end
end
local lastPower, lastXP, lastLevel
local function Gains(what)
    if what ~= "xp" then
        local now, most = plain(UnitPower and UnitPower("player")), plain(UnitPowerMax and UnitPowerMax("player"))
        if now and lastPower and now - lastPower >= math.max(1, (most or 0) * 0.03) then Moment("powergain", 1.2) end
        lastPower = now
    end
    if what ~= "power" then
        local now, level = plain(UnitXP and UnitXP("player")), plain(UnitLevel and UnitLevel("player"))
        if now and lastXP and (now > lastXP or (level or 0) > (lastLevel or 0)) and what == "xp" then Moment("xpgain", 1.2) end
        lastXP, lastLevel = now, level
    end
end
local procs = {}   -- spell ID -> lit up
watch:SetScript("OnEvent", function(_, ev, unit, a2, a3)
    if ev == "UNIT_SPELLCAST_START" or ev == "UNIT_SPELLCAST_CHANNEL_START" then
        if unit ~= "player" then return end
        -- (spellID is the third value in this client; the name comes from it)
        local id = tonumber(a3) or tonumber(a2)
        local info = S.Api("GetSpellInfo")
        local name = id and info and info(id)
        A.Fire("casting", name, true)
    elseif ev == "UNIT_SPELLCAST_STOP" or ev == "UNIT_SPELLCAST_CHANNEL_STOP" then if unit == "player" then A.End("casting") end
    elseif ev == "PLAYER_REGEN_DISABLED" then A.State("combat", true)
    elseif ev == "PLAYER_REGEN_ENABLED" then A.State("combat", false)
    elseif ev == "PLAYER_TARGET_CHANGED" then
        if UnitExists and UnitExists("target") then A.Fire("target", nil, true) else A.End("target") end
    elseif ev == "PLAYER_LEVEL_UP" then
        A.Fire("levelup", nil, true)
        if C_Timer and C_Timer.After then C_Timer.After(3, function() A.End("levelup") end) else A.End("levelup") end
    elseif ev == "UNIT_HEALTH" then if unit == "player" then Health() end
    elseif ev == "UNIT_POWER_UPDATE" then if unit == "player" then Power() Gains("power") end
    elseif ev == "UNIT_AURA" then   -- drinking, Innervate and the like: a gain for as long as it lasts
        if unit == "player" and S.Damage and S.Damage.Restores then
            local on = S.Damage.Restores("player")
            if on ~= (A.restoring or false) then A.restoring = on A.State("powergain", on) end
        end
    elseif ev == "PLAYER_XP_UPDATE" then Gains("xp")
    elseif ev == "PLAYER_UPDATE_RESTING" then A.State("resting", IsResting and IsResting() and true or false)
    elseif ev == "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW" then
        if unit then procs[unit] = true end
        A.Fire("proc", nil, true)
    elseif ev == "SPELL_ACTIVATION_OVERLAY_GLOW_HIDE" then
        if unit then procs[unit] = nil end
        if not next(procs) then A.End("proc") end
    elseif ev == "PLAYER_ENTERING_WORLD" then
        A.State("combat", InCombatLockdown and InCombatLockdown() and true or false)
        A.State("resting", IsResting and IsResting() and true or false)
        Health() Power() Gains()
    end
end)
for _, ev in ipairs({ "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_CHANNEL_START", "UNIT_SPELLCAST_STOP", "UNIT_SPELLCAST_CHANNEL_STOP",
    "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_TARGET_CHANGED", "PLAYER_LEVEL_UP", "UNIT_HEALTH", "UNIT_POWER_UPDATE", "UNIT_AURA", "PLAYER_XP_UPDATE",
    "PLAYER_UPDATE_RESTING", "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW", "SPELL_ACTIVATION_OVERLAY_GLOW_HIDE", "PLAYER_ENTERING_WORLD" }) do
    pcall(watch.RegisterEvent, watch, ev)
end

-- How many animations are waiting for their event (the addon tester reads this).
function A.Waiting()
    local n = 0
    for _, e in ipairs(playing) do if e.waiting then n = n + 1 end end
    return n
end

-- How many animations are playing (the addon tester reads this).
function A.Count()
    return #playing
end

-- Moves every animation to ms since its start (the addon tester steps time with this).
function A.StepTo(ms)
    for _, e in ipairs(playing) do HandBack(e) pcall(Apply, e, ms) end
end
