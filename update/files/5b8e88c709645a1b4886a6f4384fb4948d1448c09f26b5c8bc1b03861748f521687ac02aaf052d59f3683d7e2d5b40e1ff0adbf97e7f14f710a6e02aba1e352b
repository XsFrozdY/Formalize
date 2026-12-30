-- Formalize: the Update 1 roles (checklist 1.8). Each role is a layer kind (kind = "fps",
-- "mail", ...) built here from the design's own shape (the role's picture, vector as always) plus
-- what the role adds: a text, rows, pips, buttons. The roles themselves are defined in
-- ExtrasInfo.lua, ExtrasCombat.lua and ExtrasButtons.lua with X.Define(kind, spec):
--   spec.build(e)        makes the role's parts; e = { lf, layout, l, opts, unit, preview, w, h }
--   spec.preview(e)      (optional) what the in-game editor shows instead of live values
--   spec.update(e)       (optional) draws the current value; run on spec.events / spec.poll
--   spec.events, spec.poll   as for bars: event names, and "frame", "fast" or "slow"
-- A failing update switches that one element off (Bindings' fault handling), never the others.
local S = Formalize
local X = { kinds = {}, built = {} }   -- built: every role made (for /formalize report and the tester)
S.Extras = X

function X.Define(kind, spec) X.kinds[kind] = spec end

-- A plain call that never throws (functions the client may not have, or may refuse).
function X.Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i, j, k = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i, j, k end
    return nil
end
local Call = X.Call

-- Yes or no of a game function: only a value we may read and that says yes is a yes. (Testing a value the game keeps
-- secret is an error, and one error would switch the whole role off.)
function X.Is(fn, ...)
    local v = Call(fn, ...)
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) then return false end
    return v ~= nil and v ~= false and v ~= 0
end

-- A number the client let us read (not a secret value), else nil.
function X.Num(v)
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) then return nil end
    return tonumber(v)
end

function X.Now() return Call(GetTime) or 0 end

-- A text in the role's font size and colour (text.size / text.color in the Designer).
function X.Text(e, size, justify)
    local fs = S.Render.Label(e.lf, "", tonumber(e.opts.size) or size or 12)
    local r, g, b, a = S.Render.ParseColor(e.opts.color, 1, 1, 1, 1)
    fs:SetTextColor(r, g, b, a)
    fs:SetJustifyH(justify or "CENTER")
    return fs
end

-- A small picture in front of a number (Media\Icons): which one it is can be seen without pointing at it. The two stand
-- in the middle together. In a box too small for both only the number is shown.
function X.Mark(lf, text, name, w, h)
    if not (S.Style and S.Style.Icon) or w < 44 or h < 10 then return nil end
    local size = math.min(16, h - 4)
    local t = lf:CreateTexture(nil, "ARTWORK")
    t:SetSize(size, size)
    t:SetPoint("LEFT", lf, "LEFT", 4, 0)
    if text then
        text:ClearAllPoints()
        text:SetPoint("LEFT", lf, "LEFT", size + 5, 0)
        text:SetPoint("RIGHT", lf, "RIGHT", -2, 0)
        text:SetJustifyH("CENTER")
        if text.SetWordWrap then text:SetWordWrap(false) end
    end
    S.Style.Icon(t, name)
    return t
end

-- Rows of text filling the role's box from the top (lists: threat, cooldowns, lockouts...).
function X.Rows(e, count, size)
    local rows, h = {}, tonumber(e.opts.size) or size or 12
    for i = 1, count do
        local fs = X.Text(e, h, "LEFT")
        fs:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 4, -2 - (i - 1) * (h + 3))
        fs:SetPoint("RIGHT", e.lf, "RIGHT", -4, 0)
        fs:SetWordWrap(false)
        rows[i] = fs
    end
    rows.Fill = function(list)
        for i = 1, #rows do rows[i]:SetText(list[i] or "") end
        if not e.preview then
            local n = math.min(#rows, #list)
            pcall(X.Fit, e.lf, e.w, n > 0 and n * (h + 3) + 4 or 0)
        end
    end
    return rows
end

-- One bar of a list, in the shape the layout gives its lists (else the kit's row): { frame, ... } for R.SetClone.
function X.ListBar(e, host, w, h)
    local Rr = S.Render
    local tl = Rr.AnyTemplate(e.layout)
    local level = host:GetFrameLevel() + 1
    local bar = tl and Rr.CloneBar(host, e.layout, tl, w, h, level) or Rr.KitBar(host, e.layout, Rr.Kit(e.layout), w, h, level, 0.5)
    bar.tl = tl or {}
    return bar
end
-- Its colour: the shape's white picture, painted (a design made before there was one: its own picture, tinted).
function X.PaintBar(e, bar, r, g, b)
    if S.Render.PaintClone(bar, e.layout, bar.tl or {}, "white", r, g, b) then
        for _, p in ipairs(bar.pieces or {}) do
            local a = p.arts and p.arts.white
            if a then a:SetVertexColor(r, g, b, 1) end
        end
    else
        for _, p in ipairs(bar.pieces or {}) do p.art:SetVertexColor(r, g, b, 1) end
    end
end

-- Rows that are bars: { left text, right text, part of the bar that is filled (0-1), ready }: the words stand left and
-- right of the bar. A row without anything in it shows nothing at all, no box either.
function X.BarRows(e, count, size)
    local fsize = tonumber(e.opts.size) or size or 11
    local h = math.max(fsize + 5, 16)
    count = math.max(1, math.min(count, math.floor(e.h / h)))
    local rows = {}
    local barX, barW, nameX, nameW, valueW = S.Render.RowLane(e.w, 0, nil, nil, fsize, 6)
    for i = 1, count do
        local row = CreateFrame("Frame", nil, e.lf)
        row:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 0, -(i - 1) * h)
        row:SetSize(e.w, h - 1)
        row.bar = X.ListBar(e, row, barW, h - 3)
        row.bar.frame:SetPoint("TOPLEFT", row, "TOPLEFT", barX, -1)
        row.right = X.Text(e, fsize, "RIGHT")
        row.right:SetParent(row)
        row.right:SetPoint("RIGHT", row, "RIGHT", 0, 0)
        row.right:SetWidth(valueW)
        row.left = X.Text(e, fsize, "LEFT")
        row.left:SetParent(row)
        row.left:SetPoint("LEFT", row, "LEFT", nameX, 0)
        row.left:SetWidth(math.max(1, nameW))
        for _, fs in ipairs({ row.left, row.right }) do if fs.SetWordWrap then fs:SetWordWrap(false) end end
        row:Hide()
        rows[i] = row
    end
    rows.Fill = function(list)
        for i, row in ipairs(rows) do
            local r = list[i]
            if r then
                row.left:SetText(r[1] or "")
                row.right:SetText(r[2] or "")
                row.frac = math.max(0, math.min(1, r[3] or 0))
                S.Render.SetClone(row.bar, row.frac)
                if row.ready ~= (r[4] == true) then
                    row.ready = r[4] == true
                    if row.ready then X.PaintBar(e, row.bar, 0.30, 1, 0.51) else X.PaintBar(e, row.bar, 0.29, 0.73, 1) end
                end
            end
            row:SetShown(r ~= nil)
        end
    end
    return rows
end

-- Tints every picture of the role (its shape) by a colour, or back to white.
function X.Tint(e, r, g, b)
    for _, region in ipairs({ e.lf:GetRegions() }) do
        if region.SetVertexColor and region:GetObjectType() == "Texture" then region:SetVertexColor(r or 1, g or 1, b or 1) end
    end
end

-- "1:05", "12s", "2h 3m"
function X.Clock(sec)
    sec = math.max(0, math.floor((tonumber(sec) or 0) + 0.5))
    if sec >= 3600 then return ("%dh %dm"):format(math.floor(sec / 3600), math.floor(sec % 3600 / 60)) end
    if sec >= 60 then return ("%d:%02d"):format(math.floor(sec / 60), sec % 60) end
    return sec .. "s"
end

-- Runs fn later, once the player is out of combat (secure buttons can only be made then).
local waiting = {}
local regen
function X.OutOfCombat(fn)
    if not (InCombatLockdown and InCombatLockdown()) then return fn() end
    waiting[#waiting + 1] = fn
    if not regen then
        regen = CreateFrame("Frame")
        regen:RegisterEvent("PLAYER_REGEN_ENABLED")
        regen:SetScript("OnEvent", function()
            local list = waiting
            waiting = {}
            for _, f in ipairs(list) do pcall(f) end
        end)
    end
end

-- An event frame of a role's own (for events whose arguments it needs): a fault in its handler
-- switches that element off with a report, like a binding.
function X.Listen(e, events, handler)
    local f = CreateFrame("Frame", nil, e.lf)
    for _, ev in ipairs(events) do
        if ev == "COMBAT_LOG_EVENT_UNFILTERED" then S.CombatLog(f) else pcall(f.RegisterEvent, f, ev) end
    end
    f:SetScript("OnEvent", function(_, ...)
        if e.faulted or e.lf.FormalizeDisabled then return end
        local ok, err = pcall(handler, e, ...)
        if not ok then
            e.faulted = true
            if S.Fault then pcall(S.Fault, "extra:" .. tostring(e.kind) .. ":" .. tostring(e.l.name), e.l.name, err) end
        end
    end)
    return f
end

-- The backgrounds of a Widget are as large as what stands on them: w x h is what the layer `lf` holds now. The pictures
-- that lie behind it grow and shrink with it, what stands beside or under it moves along, and with nothing in it
-- (w or h 0) they are gone. A Widget in the lower half of the screen grows upwards, one in the right half to the left.
-- keep: the layer itself keeps its box (it is laid out for the largest size).
function X.Fit(lf, w, h, keep)
    local f, l = lf:GetParent(), lf.FormalizeLayerDef
    local p = f and f.FormalizeDef
    if type(p) ~= "table" or type(l) ~= "table" or not f.FormalizeLayerFrames or f.FormalizeSkin or lf.FormalizeUser then return false end
    if InCombatLockdown() and ((f.IsProtected and f:IsProtected()) or (lf.IsProtected and lf:IsProtected())) then return false end
    local lx, ly, lw, lh = tonumber(l.x) or 0, tonumber(l.y) or 0, tonumber(l.w) or 0, tonumber(l.h) or 0
    local none = w <= 0 or h <= 0
    local ok, cx, cy = pcall(f.GetCenter, f)
    local k = f:GetEffectiveScale() / math.max(0.001, UIParent:GetEffectiveScale())
    local up = ok and cy ~= nil and cy * k < (UIParent:GetHeight() or 0) / 2 or false
    local left = ok and cx ~= nil and cx * k > (UIParent:GetWidth() or 0) / 2 or false
    local key = table.concat({ math.floor(w + 0.5), math.floor(h + 0.5), tostring(up), tostring(left) }, " ")
    if lf.FormalizeFit == key then return true end
    lf.FormalizeFit = key
    local dw, dh = none and 0 or w - lw, none and 0 or h - lh
    local ox, oy = left and -dw or 0, up and dh or 0
    local rest = false   -- does the Widget hold anything else that says something?
    for _, q in ipairs(f.FormalizeLayerFrames) do
        local d = q.FormalizeLayerDef or {}
        if q ~= lf and tostring(d.kind or "shape"):lower() ~= "shape" then rest = true end
    end
    for _, q in ipairs(f.FormalizeLayerFrames) do
        local d = q.FormalizeLayerDef or {}
        local x, y, qw, qh = tonumber(d.x) or 0, tonumber(d.y) or 0, tonumber(d.w) or 0, tonumber(d.h) or 0
        local shape = tostring(d.kind or "shape"):lower() == "shape"
        local px, py = x + ox, -y + oy
        local fw, fh = qw, qh
        if q == lf then
            if not keep then fw, fh = math.max(1, qw + dw), math.max(1, qh + dh) q:SetSize(fw, fh) end
        elseif shape and x <= lx + 1 and x + qw >= lx + lw - 1 and y <= ly + 1 and y + qh >= ly + lh - 1 then
            fw, fh = math.max(1, qw + dw), math.max(1, qh + dh)
            q:SetSize(fw, fh)
        else
            if shape and qw > lw * 0.6 then fw = math.max(1, qw + dw) q:SetWidth(fw) end     -- (a line across it)
            if x >= lx + lw - 1 then px = px + dw end
            if y >= ly + lh - 1 then py = py - dh end
        end
        q:ClearAllPoints()
        q:SetPoint("TOPLEFT", f, "TOPLEFT", px, py)
        if S.Anim and S.Anim.Rebox then S.Anim.Rebox(q, px, -py, fw, fh) end   -- (what moves by itself moves from here)
        if shape and not rest then
            q.FormalizeEmpty = none or nil
            S.Render.LayerAlpha(q)
        end
    end
    local back = lf.FormalizeBackArt   -- (its own background, where the layer keeps its box)
    if back and back.SetPoint then
        back:ClearAllPoints()
        back:SetPoint("TOPLEFT", lf, "TOPLEFT", 0, 0)
        back:SetPoint("BOTTOMRIGHT", lf, "TOPLEFT", math.max(1, w), -math.max(1, h))
        S.Render.BackArt(lf, not none)
    end
    return true
end

function X.Build(kind, lf, layout, l, preview, ctx, unit)
    local spec = X.kinds[kind]
    if l.svg then S.Render.BuildShape(lf, layout, l); lf.FormalizeBackArt = lf.FormalizeArt end
    local e = { kind = kind, lf = lf, layout = layout, l = l, opts = type(l.opts) == "table" and l.opts or {}, unit = unit,
                preview = preview, ctx = ctx, w = lf:GetWidth(), h = lf:GetHeight() }
    lf.FormalizeExtra = e
    spec.build(e)
    X.built[#X.built + 1] = e
    if preview then
        if spec.preview then spec.preview(e) end
        return e
    end
    if spec.update and S.Bindings and S.Bindings.Register then
        local w = { name = l.name, frame = lf, units = {}, events = {}, poll = spec.poll }
        w.update = function() if not lf.FormalizeDisabled then spec.update(e) end end
        for _, ev in ipairs(spec.events or {}) do w.events[ev] = true end
        e.binding = w
        S.Bindings.Register(w)
        S.Bindings.Update(w)
    end
    return e
end
