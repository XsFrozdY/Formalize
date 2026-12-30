-- Formalize: plays a design's Effects that need pictures or particles (checklist 4.19).
--
-- The exporter writes them into a layer's fx list, next to the simple ones Anim.lua does itself:
--   { kind = "steps", svg = "parts/..-x1_%02d.svg", n = 24, total = ms, at = { ms, picture, ... },
--     x =, y =, w =, h =            where the pictures lie on the layer (design px)
--     replace = true                they stand in for the layer's own picture (else they lie over it)
--     back = true                   on a bar's background (else on its fill)
--     once = true                   holds the last picture      sync = true   follows the layer's timeline
--     path = { value, place, ... }, vertical =, reverse =       a bar's fill: how far they show
--     trigger =, event =, spell = }
--   { kind = "particles", what = "particles" | "burst" | "sparks" | "rain", svg = one particle's picture,
--     look =, blend =, clip =, v = { numbers }, trigger = ...,
--     tint = true          the picture takes the particle's colour (a Support Effect's shape: a +, a skull)
--     halo = "svg"         a soft glow round each
--     inside = { x, y, ... }    born at one of these places (shares of the layer) instead of round the producer
--     path =, vertical =, reverse =    kept to a bar's fill, like the pictures above }
-- When a trigger ends no more are made; those that live finish their life.
--
-- Every picture is loaded when the layer is built, so none flickers in; one is shown at a time.
-- Particles are pooled textures: where each one is follows from the time alone, so nothing is kept
-- between two frames. The whole addon never shows more than FX.BUDGET of them.
local S = Formalize
local FX = { BUDGET = 600, MOST = 200, used = 0 }
S.FxPlay = FX

local function N(v, def) return tonumber(v) or def or 0 end
local function File(layout, svg) return S.Render.AssetPath(layout, svg) end

-- The same "random" number 0..1 for the same two numbers.
local function Rnd(a, b)
    local v = math.sin(a * 12.9898 + b * 78.233 + 1.7) * 43758.5453
    return v - math.floor(v)
end
FX.Rnd = Rnd

-------------------------------------------------------------------- building
local function Picture(host, layout, svg, layer)
    local pic = S.Render.MakeVector(host, layout, svg, layer)
    if pic then pic:SetAlpha(0) end
    return pic
end

-- On a bar's fill: a clipping frame that grows as the bar does (the game moves it, so secret values work).
local TURNED = { RIGHT = { "HORIZONTAL", false }, LEFT = { "HORIZONTAL", true }, UP = { "VERTICAL", false }, DOWN = { "VERTICAL", true } }
local function FillClip(lf, fx, x, y, w, h)
    local q, l = lf.FormalizeQ, lf.FormalizeLayerDef or {}
    local aw, ah, x0, y0 = w, h, x, y
    if q then x, y, w, h = S.Render.TurnBox(q, N(l.w, w), N(l.h, h), x, y, w, h) end
    local bar = CreateFrame("StatusBar", nil, lf)
    bar:SetFrameLevel(lf:GetFrameLevel() + 6)
    bar:SetPoint("TOPLEFT", lf, "TOPLEFT", x, -y)
    bar:SetSize(w, h)
    bar:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8")
    bar:SetOrientation(fx.vertical and "VERTICAL" or "HORIZONTAL")
    -- a vertical bar grows upwards by itself, `reverse` is up here
    bar:SetReverseFill(fx.vertical and not fx.reverse or not fx.vertical and fx.reverse or false)
    if q then
        local dir = fx.vertical and (fx.reverse and "UP" or "DOWN") or fx.reverse and "LEFT" or "RIGHT"
        local o = TURNED[S.Render.TurnDir(q, dir)]
        bar:SetOrientation(o[1])
        bar:SetReverseFill(o[2])
    end
    bar:SetMinMaxValues(-0.001, 1)
    bar:SetValue(0)
    local tex = bar:GetStatusBarTexture()
    tex:SetAlpha(0)
    local clip = CreateFrame("Frame", nil, bar)
    S.Render.Reveal.Clip(clip)
    clip:SetAllPoints(tex)
    clip.FormalizeQ = q
    bar.FormalizeBox = { x0, y0, aw, ah }
    return bar, clip
end

local function BuildSteps(lf, layout, l, fx, widget)
    local st = { fx = fx, pics = {}, shown = 0 }
    local host, layer = lf, fx.back and "BORDER" or "OVERLAY"
    local x, y, w, h = N(fx.x), N(fx.y), math.max(1, N(fx.w, 1)), math.max(1, N(fx.h, 1))
    if type(fx.path) == "table" and widget and not fx.back then
        st.bar, st.clip = FillClip(lf, fx, x, y, w, h)
        host = st.clip
    end
    for k = 1, math.min(40, N(fx.n)) do
        local pic = Picture(host, layout, tostring(fx.svg):format(k), layer)
        if not pic then return nil end
        if st.bar then
            local at = lf.FormalizeQ and "CENTER" or "TOPLEFT"
            pic:SetPoint(at, st.bar, at) pic:SetSize(w, h)
        elseif lf.FormalizeQ then
            local tx, ty, tw, th = S.Render.TurnBox(lf.FormalizeQ, N(l.w, w), N(l.h, h), x, y, w, h)
            pic:SetPoint("CENTER", lf, "TOPLEFT", tx + tw / 2, -(ty + th / 2)) pic:SetSize(w, h)
        else
            -- keeps its room round the layer when the layer changes size
            pic:SetPoint("TOPLEFT", lf, "TOPLEFT", x, -y)
            pic:SetPoint("BOTTOMRIGHT", lf, "BOTTOMRIGHT", x + w - N(l.w, w), -(y + h - N(l.h, h)))
        end
        st.pics[k] = pic
    end
    if #st.pics == 0 or type(fx.at) ~= "table" or #fx.at < 2 then return nil end
    return st
end

local function BuildParticles(lf, layout, l, fx, widget)
    local v = type(fx.v) == "table" and fx.v or {}
    local st = { fx = fx, v = v, pool = {} }
    local life = math.max(0.05, N(v.life, 1))
    local need
    if fx.what == "burst" then need = N(v.count) * math.ceil(life / math.max(0.05, N(v.every, 1)))
    elseif fx.what == "rain" then need = N(v.amount)
    else need = math.ceil(N(v.rate) * life) + 1 end
    st.need = math.max(0, math.floor(need))
    st.most = math.min(st.need, FX.MOST)   -- (the budget counts what shows: Particles)
    if st.most < 1 then return nil end
    if type(fx.path) == "table" and widget then
        st.bar, st.clip = FillClip(lf, fx, 0, 0, math.max(1, N(v.w, l.w)), math.max(1, N(v.h, l.h)))
        st.host, st.at, st.layout, st.lf = st.clip, lf, layout, lf
        return st
    end
    local host = CreateFrame("Frame", nil, lf)
    host:SetAllPoints(lf)
    host:SetFrameLevel(lf:GetFrameLevel() + 6)
    if fx.clip then host:SetClipsChildren(true) end
    st.host, st.at, st.layout, st.lf = host, host, layout, lf
    return st
end

-- Builds what a layer's Effects need. widget: a bar's parts (Render.lua). Called once per layer frame.
function FX.Build(lf, layout, l, widget, bound)
    if type(l) ~= "table" or type(l.fx) ~= "table" then return end
    local list
    for _, fx in ipairs(l.fx) do
        local ok, st = true, nil
        if fx.kind == "steps" then ok, st = pcall(BuildSteps, lf, layout, l, fx, widget)
        elseif fx.kind == "particles" then ok, st = pcall(BuildParticles, lf, layout, l, fx, widget) end
        if not ok then S.Warn("fx:" .. tostring(l.id or l.name), "An Effect of '" .. tostring(l.name or l.id) .. "' could not be set up: " .. tostring(st)) st = nil end
        if st then
            list = list or {}
            list[#list + 1] = st
            if st.bar and bound then
                bound.fxClips = bound.fxClips or {}
                bound.fxClips[#bound.fxClips + 1] = st
            end
        end
    end
    lf.FormalizeFx, lf.FormalizeFxWidget = list, widget
    return list
end

-- The layer was made wider or higher (Parts.lua): what is clipped to its fill goes along.
function FX.Stretch(lf, kw, kh)
    lf.FormalizeWide = (kw ~= 1 or kh ~= 1) and { kw, kh } or nil
    local l = lf.FormalizeLayerDef or {}
    for _, st in ipairs(lf.FormalizeFx or {}) do
        local b = st.bar and st.bar.FormalizeBox
        if b then
            local x, y, w, h = S.Render.TurnBox(lf.FormalizeQ, N(l.w, 100) * kw, N(l.h, 100) * kh, b[1] * kw, b[2] * kh, b[3] * kw, b[4] * kh)
            st.bar:ClearAllPoints()
            st.bar:SetPoint("TOPLEFT", lf, "TOPLEFT", x, -y)
            st.bar:SetSize(math.max(1, w), math.max(1, h))
            for _, pic in ipairs(st.pics or {}) do pic:SetSize(math.max(1, b[3] * kw), math.max(1, b[4] * kh)) end
        end
    end
end

-------------------------------------------------------------------- how far a bar's fill has got
local function Along(path, f)
    local n = #path
    if f <= path[1] then return path[2] end
    for i = 3, n - 1, 2 do
        if f <= path[i] then
            local a, b = path[i - 2], path[i]
            return path[i - 1] + (path[i + 1] - path[i - 1]) * (b > a and (f - a) / (b - a) or 1)
        end
    end
    return path[n]
end
FX.Along = Along
local curves = setmetatable({}, { __mode = "k" })
local function Curve(path)   -- the same as a game curve, for secret values
    local c = curves[path]
    if c == nil then
        c = false
        if C_CurveUtil and C_CurveUtil.CreateCurve then
            local ok, made = pcall(C_CurveUtil.CreateCurve)
            if ok and made then
                for i = 1, #path - 1, 2 do made:AddPoint(path[i], path[i + 1]) end
                c = made
            end
        end
        curves[path] = c
    end
    return c or nil
end
-- After a bar's update (Bindings.lua): cur of max, pct = the game's own percent function.
function FX.SetClips(bound, cur, max, pct)
    local B = S.Bindings
    local secret = B.IsSecret(cur) or B.IsSecret(max)
    for _, st in ipairs(bound.fxClips) do
        if not secret then
            local c, m = N(cur), N(max)
            local f = m > 0 and math.max(0, math.min(1, c / m)) or 0
            st.clip:SetShown(f > 0)
            st.bar:SetValue(Along(st.fx.path, f))
        else
            local c = pct and Curve(st.fx.path)
            st.clip:SetShown(c ~= nil)
            if c then st.bar:SetValue(pct(c)) end
        end
    end
end

-------------------------------------------------------------------- steps
-- Which picture shows ms after the start.
function FX.Which(fx, ms)
    local total = math.max(1, N(fx.total, 1))
    local at = fx.at
    if fx.once then ms = math.min(ms, total) elseif ms >= total then ms = math.fmod(ms, total) end
    local pick = at[2]
    for i = 1, #at - 1, 2 do
        if at[i] > ms + 0.01 then break end
        pick = at[i + 1]
    end
    return pick
end
local function ShowPicture(st, k)
    if st.shown == k then return end
    if st.pics[st.shown] then st.pics[st.shown]:SetAlpha(0) end
    if st.pics[k] then st.pics[k]:SetAlpha(1) end
    st.shown = k
end
-- The layer's own picture, seen or not (pictures that stand in for it are shown instead).
local function Own(lf, back, seen)
    local a = seen and 1 or 0
    local w = lf.FormalizeFxWidget
    if back then
        if w and w.bgArt then w.bgArt:SetAlpha(a) end
        return
    end
    if w then
        if type(w.fill) == "table" then for _, s in ipairs(w.fill) do if s.clip then s.clip:SetAlpha(a) end end
        elseif w.clip then w.clip:SetAlpha(a) end
        return
    end
    if lf.FormalizeArt then lf.FormalizeArt:SetAlpha(a) end
    local turns = lf.FormalizeTurns
    if turns then turns[turns.shown]:SetAlpha(a) end
    local pics = lf.FormalizeFrames
    if pics and pics[pics.shown] then pics[pics.shown]:SetAlpha(a) end
end

-------------------------------------------------------------------- particles
local function Texture(st, i, halo)
    local pool = st.pool
    if halo then st.halos = st.halos or {} pool = st.halos end
    local t = pool[i]
    if t == nil then
        t = S.Render.MakeVector(st.host, st.layout, halo and st.fx.halo or st.fx.svg, halo and "ARTWORK" or "OVERLAY", true) or false
        if t then
            if st.fx.blend == "ADD" and t.SetBlendMode then pcall(t.SetBlendMode, t, "ADD") end
            t:SetAlpha(0)
        end
        pool[i] = t
    end
    return t or nil
end
-- x, y: the middle, in design px from the layer's top left; turn in radians, clockwise.
local function Put(st, x, y, w, h, turn, r, g, b, a)
    local i = st.n + 1
    local lf, v = st.lf, st.v
    if v.movex then   -- the Effect was moved, scaled or turned, about the middle of its layer
        local z, t = N(v.movescale, 100) / 100, math.rad(N(v.moveturn))
        local mx, my = N(v.w) / 2, N(v.h) / 2
        local dx, dy, c, s = (x - mx) * z, (y - my) * z, math.cos(t), math.sin(t)
        x, y = mx + N(v.movex) + dx * c - dy * s, my + N(v.movey) + dx * s + dy * c
        w, h, turn = w * z, h * z, turn + t
    end
    if lf and lf.FormalizeQ then
        x, y = S.Render.TurnBox(lf.FormalizeQ, N(st.v.w), N(st.v.h), x, y, 0, 0)
        turn = turn + lf.FormalizeQ * math.pi / 2 * (st.fx.look == "streak" and 1 or 0)
    end
    if lf and lf.FormalizeWide then x, y = x * lf.FormalizeWide[1], y * lf.FormalizeWide[2] end
    if i > st.most or a <= 0.004 or FX.used + i > FX.BUDGET then return end
    local t = Texture(st, i)
    if not t then return end
    st.n = i
    t:ClearAllPoints()
    t:SetPoint("CENTER", st.at, "TOPLEFT", x, -y)
    t:SetSize(math.max(0.5, w), math.max(0.5, h))
    if t.SetRotation then t:SetRotation(-turn)
    elseif st.fx.look == "streak" or st.fx.what == "sparks" or st.fx.what == "rain" and N(st.v.snow) ~= 1 then
        local ln = st.lines and st.lines[i]
        if not ln and st.host.CreateLine then
            st.lines = st.lines or {}
            ln = st.host:CreateLine(nil, "OVERLAY")
            ln:SetColorTexture(1, 1, 1, 1)
            st.lines[i] = ln
        end
        if ln then
            local dx, dy = math.sin(turn) * h / 2, math.cos(turn) * h / 2
            ln:SetThickness(math.max(1, w))
            ln:SetStartPoint("TOPLEFT", st.at, x - dx, -y - dy)
            ln:SetEndPoint("TOPLEFT", st.at, x + dx, -y + dy)
            ln:SetVertexColor(r, g, b)
            ln:SetAlpha(math.min(1, a))
            t:SetAlpha(0)
            return
        end
    end
    t:SetVertexColor(r, g, b)
    t:SetAlpha(math.min(1, a))
    local glow = N(st.v.halo) / 100
    if glow > 0 and st.fx.halo then
        local q = Texture(st, i, true)
        if q then
            local s = math.max(w, h) * 2.2
            q:ClearAllPoints()
            q:SetPoint("CENTER", st.at, "TOPLEFT", x, -y)
            q:SetSize(math.max(1, s), math.max(1, s))
            q:SetVertexColor(r, g, b)
            q:SetAlpha(math.min(1, a * glow * 0.6))
        end
    end
end

local function One(st, id, age)
    local v, fx = st.v, st.fx
    local life = math.max(0.05, N(v.life, 1))
    if age < 0 or age > life then return end
    if st.upto and (st.now - age < st.from_ or st.now - age > st.upto) then return end   -- only made between its start and end
    if st.runs then   -- only what was born while the trigger was on
        local born, ok = st.clock - age, false
        for _, r in ipairs(st.runs) do if born >= r[1] - 0.001 and (not r[2] or born <= r[2]) then ok = true end end
        if not ok then return end
    end
    local sparks, burst, own = fx.what == "sparks", fx.what == "burst", fx.look == "own"
    local seed = N(v.seed)
    local k = age / life
    local dir = math.rad((burst and 0 or N(v.dir)) + (Rnd(id, 1 + seed) - 0.5) * (burst and 360 or N(v.spread)))
    local speed = N(v.velocity) * (0.4 + 0.6 * Rnd(id, 2 + seed))
    local dx, dy = math.sin(dir), -math.cos(dir)
    local x0 = N(v.w) * N(v.cx, 50) / 100 + (sparks and 0 or (Rnd(id, 3 + seed) * 2 - 1) * N(v.rx))
    local y0 = N(v.h) * N(v.cy, 50) / 100 + (sparks and 0 or (Rnd(id, 4 + seed) * 2 - 1) * N(v.ry))
    local places = fx.inside
    if type(places) == "table" and #places >= 2 then
        local n = math.floor(#places / 2)
        local at = math.min(n - 1, math.floor(Rnd(id, 3 + seed) * n)) * 2
        x0, y0 = N(places[at + 1]) * N(v.w), N(places[at + 2]) * N(v.h)
    end
    local drag, grav = sparks and 0.1 or N(v.drag) / 100 * 4, N(v.gravity)
    local function where(t)
        local go = speed * (drag > 1e-6 and (1 - math.exp(-drag * t)) / drag or t)
        return x0 + dx * go, y0 + dy * go + grav * t * t / 2
    end
    local x, y = where(age)
    local s0 = sparks and N(v.size) or N(v.size0)
    local s1 = sparks and s0 or N(v.size1)
    local size = math.max(0.8, (s0 + (s1 - s0) * k) * (1 - N(v.vary) / 100 * Rnd(id, 6 + seed)))
    local r, g, b = N(v.ar, 1) + (N(v.br, 1) - N(v.ar, 1)) * k, N(v.ag, 1) + (N(v.bg, 1) - N(v.ag, 1)) * k, N(v.ab, 1) + (N(v.bb, 1) - N(v.ab, 1)) * k
    local a = (sparks and 1 or N(v.opacity, 100) / 100) * math.min(1, (1 - k) / math.max(0.001, N(v.fadeout, 40) / 100)) * (N(v.fadein) > 0 and math.min(1, k * 100 / N(v.fadein)) or math.min(1, age * 20)) * N(v.strength, 1)
    if N(v.twinkle) > 0 then a = a * (1 - N(v.twinkle) / 100 * (0.5 + 0.5 * math.sin(2 * math.pi * (age * (2 + 2 * Rnd(id, 7 + seed)) + Rnd(id, 8 + seed))))) end
    if sparks or fx.look == "streak" then
        local px, py = where(math.max(0, age - 0.01))
        local tx, ty = x - px, y - py
        if tx * tx + ty * ty < 1e-9 then tx, ty = dx, dy end
        local len = sparks and N(v.length) * (1 - k * 0.6) or size * 1.5
        local d = math.max(1e-6, math.sqrt(tx * tx + ty * ty))
        -- the picture is an upright line, its bright end up
        Put(st, x - tx / d * len / 2, y - ty / d * len / 2, sparks and math.max(1, size) or math.max(1, size / 2), len, math.atan2(tx, -ty), r, g, b, a)
        return
    end
    if fx.look == "soft" then size = size * 1.67 end
    local turn = (fx.look == "star" or fx.look == "square" or own) and (Rnd(id, 5 + seed) - (N(v.tilt, 360) >= 360 and 0 or 0.5)) * math.rad(N(v.tilt, 360)) + age * math.rad(N(v.turnspeed, 114.6)) or 0
    if own and not fx.tint then r, g, b = 1, 1, 1 end   -- a Support Effect keeps its own colours
    Put(st, x, y, size, size * N(fx.tall, 1), turn, r, g, b, a)
end

local function Rain(st, sec)
    local v = st.v
    local snow = N(v.snow) == 1
    local W, H, seed = N(v.w), N(v.h), N(v.seed)
    local speed, size, len = N(v.speed) * (snow and 0.2 or 1), N(v.size), N(v.length)
    local tan = math.tan(math.rad(N(v.angle)))
    local a = N(v.opacity, 100) / 100 * N(v.strength, 1)
    for k = 1, math.min(N(v.amount), st.most) do
        local z = 1 - N(v.depth) / 100 * Rnd(k, 1 + seed)
        local span = H + len + size * 2
        local f = Rnd(k, 2 + seed) + sec * speed * z / span
        local y = (f - math.floor(f)) * span - len
        local x = Rnd(k, 3 + seed) * (W + math.abs(tan) * H) - (tan > 0 and tan * H or 0) + tan * y + (snow and math.sin(sec * 2 * z + k) * N(v.wind) or 0)
        if snow then Put(st, x, y, size * z * 2.2, size * z * 2.2 * N(st.fx.tall, 1), 0, N(v.ar, 1), N(v.ag, 1), N(v.ab, 1), a * z)
        else
            local d = math.sqrt(1 + tan * tan)
            Put(st, x + tan / d * len * z / 2, y + len * z / 2 / d, math.max(1, size * z), len * z, -math.atan2(tan, 1), N(v.ar, 1), N(v.ag, 1), N(v.ab, 1), a * z)
        end
    end
end

-- The times a trigger was on, as long as something born then may still live. Always on: none kept.
local function Runs(st, sec, on, life)
    if st.fx.trigger == "always" or st.fx.what == "rain" then return on end
    st.clock = sec
    st.runs = st.runs or {}
    local last = st.runs[#st.runs]
    if last and sec < last[1] then st.runs, last = {}, nil end   -- (its time began anew)
    if on and (not last or last[2]) then st.runs[#st.runs + 1] = { sec }
    elseif not on and last and not last[2] then last[2] = sec end
    while st.runs[1] and st.runs[1][2] and sec - st.runs[1][2] > life do table.remove(st.runs, 1) end
    return #st.runs > 0
end

local function Particles(st, ms, on)
    st.n = 0
    local now = GetTime and GetTime() or 0
    if FX.at ~= now then FX.at, FX.used = now, 0   -- a new picture on the screen: counted anew
    elseif st.at_ == now then FX.used = math.max(0, FX.used - (st.last or 0)) end
    st.at_ = now
    on = Runs(st, ms / 1000, on, math.max(0.05, N(st.v.life, 1)))
    if on then
        local v, what = st.v, st.fx.what
        local from, to = N(v.from), tonumber(v.to)
        if to and N(v.again) == 1 and ms > from then ms = from + math.fmod(ms - from, math.max(1, to - from)) end
        local sec, life = ms / 1000, math.max(0.05, N(st.v.life, 1))
        st.now, st.from_, st.upto = sec, from / 1000, to and to / 1000
        if to and what == "rain" and (ms < from or ms > to) then what = "" end
        if what == "" then   -- (no rain now)
        elseif what == "rain" then Rain(st, sec)
        elseif what == "burst" then
            local every = math.max(0.05, N(v.every, 1))
            local b = math.floor(sec / every)
            while b >= 0 and sec - b * every <= life and st.n < st.most do
                for k = 1, math.min(N(v.count), st.most) do One(st, b * 409 + k, sec - b * every) end
                b = b - 1
            end
        else
            -- fewer than designed when there are too many: the same length of life, further apart
            local rate = N(v.rate)
            if st.need > st.most then rate = rate * st.most / st.need end
            if rate > 0 then
                local now = sec + (st.fx.trigger == "always" and not to and life or 0)   -- always on: as if it had been running
                local k = math.floor(now * rate)
                while k >= 0 and now - k / rate <= life do One(st, k, now - k / rate) k = k - 1 end
            end
        end
    end
    for i = st.n + 1, st.last or 0 do
        if st.pool[i] then st.pool[i]:SetAlpha(0) end
        if st.lines and st.lines[i] then st.lines[i]:SetAlpha(0) end
        if st.halos and st.halos[i] then st.halos[i]:SetAlpha(0) end
    end
    st.last = st.n
    FX.used = FX.used + st.n
end

-------------------------------------------------------------------- rows of a list
-- The Effects of a template bar on one row (Kinds/Auras.lua): built for the row's size.
function FX.BuildRow(frame, layout, tl, widget, w, h)
    if type(tl) ~= "table" or type(tl.fx) ~= "table" then return nil end
    local sx, sy = w / math.max(1, N(tl.w, w)), h / math.max(1, N(tl.h, h))
    local copy = { id = tl.id, name = tl.name, w = w, h = h, fx = {} }
    for _, fx in ipairs(tl.fx) do
        if fx.kind == "particles" then
            local c, v = {}, {}
            for k, q in pairs(fx) do c[k] = q end
            for k, q in pairs(type(fx.v) == "table" and fx.v or {}) do v[k] = q end
            v.w, v.h, v.rx, v.ry = w, h, N(v.rx) * sx, N(v.ry) * sy
            v.size, v.size0, v.size1 = v.size and N(v.size) * sy, v.size0 and N(v.size0) * sy, v.size1 and N(v.size1) * sy
            c.v = v
            copy.fx[#copy.fx + 1] = c
        end
    end
    if #copy.fx == 0 then return nil end
    return FX.Build(frame, layout, copy, widget)
end
-- frac: how full the row's bar is; is(trigger): whether that is true of the row.
function FX.StepRow(frame, ms, frac, is)
    for _, st in ipairs(frame.FormalizeFx or {}) do
        if st.bar then st.clip:SetShown(frac > 0) st.bar:SetValue(Along(st.fx.path, math.max(0, math.min(1, frac)))) end
    end
    FX.Step(frame, ms, is and function(fx)
        if fx.trigger ~= "logic" or type(fx.logic) ~= "table" or not S.Logic then return true end
        return S.Logic.Evaluate(fx.logic, function(i) return is(fx.logic[i][3]) end) ~= nil
    end or nil)
end

-------------------------------------------------------------------- every frame (Anim.lua)
-- ms: how long the layer has been shown; allowed(fx): whether its trigger lets it play now;
-- own(ms): the same moment on the layer's own timeline (echoes and trails).
function FX.Step(lf, ms, allowed, own)
    local list = lf.FormalizeFx
    if not list then return end
    local front, back   -- the last one that plays shows, on a bar's background and on the rest
    for _, st in ipairs(list) do
        local on = allowed and allowed(st.fx) or false
        if on and not st.on then st.from = st.fx.trigger == "always" and 0 or ms end
        st.on = on
        if st.pics then
            if on then if st.fx.back then back = st else front = st end end
        else Particles(st, ms - (st.from or 0), on) end
    end
    for _, st in ipairs(list) do
        if st.pics then
            if st == front or st == back then ShowPicture(st, FX.Which(st.fx, st.fx.sync and own and own(ms) or ms - (st.from or 0)))
            else ShowPicture(st, 0) end
        end
    end
    local was = lf.FormalizeFxHid or {}
    local hideFront, hideBack = front ~= nil and front.fx.replace == true, back ~= nil and back.fx.replace == true
    if hideFront or was.front then Own(lf, false, not hideFront) end
    if hideBack or was.back then Own(lf, true, not hideBack) end
    was.front, was.back = hideFront, hideBack
    lf.FormalizeFxHid = was
end
