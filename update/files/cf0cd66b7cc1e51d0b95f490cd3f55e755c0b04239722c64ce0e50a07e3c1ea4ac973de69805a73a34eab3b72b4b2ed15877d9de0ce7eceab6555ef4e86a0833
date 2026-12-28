-- The live preview's stand-in for the game (checklist 1.15), run by Formalize Designer with its built-in Lua 5.1.
-- It loads the real addon with an export of the open design, plays a short fight around it, and says after
-- every step what the addon shows, so the Designer can draw it (Lua/LiveGame.cpp).
--   arg = { addon folder, screen width, screen height }
--   live_tick(seconds)      time passes
--   live_list()             -> { frame, ... }, count, { frame, its count, its things, ... }, count: the frames shown, and
--                              what those show that changed: { kind, l, t, w, h, alpha, r, g, b, what, turn, cl, ct, cr, cb, more, id, ... }
--   live_errors()           -> text
-- What only the game has (its icons, models and portraits) is drawn as a plain stand-in.
local live_read, live_measure = live_read, live_measure   -- (the Designer's own helpers: not for the addon)
_G.live_read, _G.live_measure = nil, nil
local addonDir, SW, SH = arg[1], tonumber(arg[2]) or 1920, tonumber(arg[3]) or 1080
local G = _G
local clock, errors, errorCount = 1000, {}, 0
local function note(msg)
    msg = tostring(msg)
    errorCount = errorCount + 1
    if #errors < 40 and not errors[msg] then errors[msg] = true errors[#errors + 1] = msg end
end
local function call(what, f, ...)
    local ok, e = pcall(f, ...)
    if not ok then note(what .. ": " .. tostring(e)) end
    return ok
end

-------------------------------------------------------------------- objects
local STRIDE = 17
local order = 0
local frames, byEvent, updaters = {}, {}, {}
local M = {}                 -- the methods every object has
local new

-- Where something is gets worked out once, and again only when it or something it hangs on has moved: `_deps` are those
-- that hang on it. (Not known any more here means not known any more there: what isn't known needs no second telling.)
-- Every frame also remembers whether anything it shows has changed since it was last listed (live_list): `changed`
-- is told by everything that sets something to be seen.
local todo, todos = {}, 0     -- frames that were shown, hidden, faded, raised, cut ...: what is in them is looked at again
local function look(f)
    if f._look or not f.kids then return end
    f._look = true
    todos = todos + 1
    todo[todos] = f
end
local function changed(o)
    if not o._region then o._same = false return end
    if o.parent then o.parent._same = false end
    if o._maskOf then for r in pairs(o._maskOf) do if r.parent then r.parent._same = false end end end
end
local function moved(o)
    if not o._rok then return end
    o._rok = false
    if o._region or o.kind == "PlayerModel" then changed(o) end
    if o.clips then look(o) end
    if o._deps then for d in pairs(o._deps) do moved(d) end end
end
local function rescaled(o)
    if not o._eok then return end
    o._eok = false
    moved(o)
    if o.kids then
        for i = 1, #o.kids do rescaled(o.kids[i]) end
        for i = 1, #o.regions do rescaled(o.regions[i]) end
    end
end
local function hangs(o, on)
    if type(on) ~= "table" or on == o then return end
    local d = on._deps
    if not d then d = {} on._deps = d end
    d[o] = true
end
local eff
function eff(o)
    if o._eok then return o.es end
    local p = o.parent
    local s = o.scale * (p and eff(p) or 1)
    o._eok, o.es = true, s
    return s
end

local XPOS = { TOPLEFT = 0, LEFT = 0, BOTTOMLEFT = 0, TOP = 0.5, CENTER = 0.5, BOTTOM = 0.5, TOPRIGHT = 1, RIGHT = 1, BOTTOMRIGHT = 1 }
local YPOS = { TOPLEFT = 0, TOP = 0, TOPRIGHT = 0, LEFT = 0.5, CENTER = 0.5, RIGHT = 0.5, BOTTOMLEFT = 1, BOTTOM = 1, BOTTOMRIGHT = 1 }

local function plain(text)
    text = tostring(text or "")
    if text:find("|", 1, true) then
        text = text:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("|T.-|t", ""):gsub("|A.-|a", ""):gsub("|H.-|h", ""):gsub("|h", ""):gsub("|n", "\n"):gsub("||", "|")
    end
    return text
end
local function textSize(o)
    local text, size = plain(o.text), o.fontSize or 12
    if text == "" then return 0, size end
    if live_measure then return live_measure(text, size) end
    return #text * size * 0.5, size * 1.2
end

-- l, t, r, b on the screen (pixels, down from the top)
local function rect(o)
    if o._rok then return o.rl, o.rt, o.rr, o.rb end
    if o.busy then return 0, 0, 0, 0 end
    if o.root then return 0, 0, SW, SH end
    o.busy = true
    local s = eff(o)
    local l, t, r, b
    if o.fillOf then   -- a status bar's filled part
        local bar = o.fillOf
        l, t, r, b = rect(bar)
        local lo, hi, v = bar.min or 0, bar.max or 1, bar.value or 0
        local f = hi > lo and math.max(0, math.min(1, (v - lo) / (hi - lo))) or 0
        if (bar.orient or "HORIZONTAL") == "VERTICAL" then
            if bar.reverse then b = t + (b - t) * f else t = b - (b - t) * f end
        elseif bar.reverse then l = r - (r - l) * f else r = l + (r - l) * f end
    else
        local w, h = (o.w or 0) * s, (o.h or 0) * s
        if o.isText and ((o.w or 0) == 0 or (o.h or 0) == 0) then
            local tw, th = textSize(o)
            if (o.w or 0) == 0 then w = tw * s end
            if (o.h or 0) == 0 then h = th * s end
        end
        local x0, x5, x1, y0, y5, y1
        for i = 1, #o.pts do
            local p = o.pts[i]
            local rl, rt, rr, rb
            if p[2] and p[2] ~= o then rl, rt, rr, rb = rect(p[2]) else rl, rt, rr, rb = 0, 0, SW, SH end
            local x = rl + (rr - rl) * XPOS[p[3]] + p[4] * s
            local y = rt + (rb - rt) * YPOS[p[3]] - p[5] * s
            local ax, ay = XPOS[p[1]], YPOS[p[1]]
            if ax == 0 then x0 = x elseif ax == 1 then x1 = x else x5 = x end
            if ay == 0 then y0 = y elseif ay == 1 then y1 = y else y5 = y end
        end
        if x0 and x1 then l, r = x0, x1 elseif x0 then l, r = x0, x0 + w elseif x1 then l, r = x1 - w, x1
        elseif x5 then l, r = x5 - w / 2, x5 + w / 2 else l, r = 0, w end
        if y0 and y1 then t, b = y0, y1 elseif y0 then t, b = y0, y0 + h elseif y1 then t, b = y1 - h, y1
        elseif y5 then t, b = y5 - h / 2, y5 + h / 2 else t, b = 0, h end
    end
    o.busy = nil
    o._rok, o.rl, o.rt, o.rr, o.rb = true, l, t, r, b
    return l, t, r, b
end

local function script(o, what, ...)
    local h = o.scripts and o.scripts[what]
    if h then call(what, h, o, ...) end
end
local function shownUp(o) while o do if o.hidden then return false end o = o.parent end return true end
local function tellShown(o, what)   -- OnShow / OnHide reach everything inside that isn't hidden itself
    script(o, what)
    for _, c in ipairs(o.kids or {}) do if not c.hidden then tellShown(c, what) end end
end

function M:Show() if self.hidden then self.hidden = false if self._region then changed(self) else look(self) end if self.kids and shownUp(self) then tellShown(self, "OnShow") end end end
function M:Hide() if not self.hidden then local was = self.kids and shownUp(self) self.hidden = true if self._region then changed(self) else look(self) end if was then tellShown(self, "OnHide") end end end
M.ShowBase, M.HideBase = M.Show, M.Hide
function M:SetShown(v) if v then self:Show() else self:Hide() end end
function M:IsShown() return not self.hidden end
function M:IsVisible() return shownUp(self) end
function M:GetParent() return self.parent or nil end
function M:SetParent(p)
    if type(p) == "string" then p = G[p] end
    if self.parent == p then return end
    local list = self.parent and (self.kids and self.parent.kids or self.parent.regions)
    if list then for i, c in ipairs(list) do if c == self then table.remove(list, i) break end end end
    look(self)
    if self._region then changed(self) end
    self.parent = p or false
    if self._region and p and not p._on then look(p) elseif p and p.regions and #p.regions < 2 then look(p) end
    if self._region then changed(self) end
    if p then local into = self.kids and p.kids or p.regions if into then into[#into + 1] = self end end
    rescaled(self)
end
local function sized(o, w, h)
    if o.w == w and o.h == h then return end
    o.w, o.h = w, h
    moved(o)
    if o.scripts and o.scripts.OnSizeChanged then script(o, "OnSizeChanged", w or 0, h or 0) end
end
function M:SetSize(w, h) sized(self, tonumber(w) or 0, tonumber(h) or tonumber(w) or 0) end
function M:SetWidth(w) sized(self, tonumber(w) or 0, self.h) end
function M:SetHeight(h) sized(self, self.w, tonumber(h) or 0) end
function M:GetSize() local l, t, r, b = rect(self) local s = eff(self) return (r - l) / s, (b - t) / s end
function M:GetWidth() local l, _, r = rect(self) return (r - l) / eff(self) end
function M:GetHeight() local _, t, _, b = rect(self) return (b - t) / eff(self) end
function M:GetRect() local l, t, r, b = rect(self) local s = eff(self) return l / s, (SH - b) / s, (r - l) / s, (b - t) / s end
function M:GetLeft() local l = rect(self) return l / eff(self) end
function M:GetRight() local _, _, r = rect(self) return r / eff(self) end
function M:GetTop() local _, t = rect(self) return (SH - t) / eff(self) end
function M:GetBottom() local _, _, _, b = rect(self) return (SH - b) / eff(self) end
function M:GetCenter() local l, t, r, b = rect(self) local s = eff(self) return (l + r) / 2 / s, (SH - (t + b) / 2) / s end
function M:ClearAllPoints() if #self.pts > 0 then self.pts = {} moved(self) end end
function M:SetPoint(point, a, b, c, d)
    point = tostring(point):upper()
    if not XPOS[point] then error("SetPoint: unknown point " .. point, 2) end
    local rel, to, x, y = self.parent, point, 0, 0
    if type(a) == "number" then x, y = a, tonumber(b) or 0
    else
        if type(a) == "string" then a = G[a] end
        rel = a or self.parent
        if type(b) == "string" then to, x, y = b:upper(), tonumber(c) or 0, tonumber(d) or 0
        else x, y = tonumber(b) or 0, tonumber(c) or 0 end
    end
    if not XPOS[to] then error("SetPoint: unknown point " .. to, 2) end
    for i, p in ipairs(self.pts) do
        if p[1] == point then
            if p[2] == rel and p[3] == to and p[4] == x and p[5] == y then return end
            if p[2] ~= rel then hangs(self, rel) end
            self.pts[i] = { point, rel, to, x, y }
            moved(self)
            return
        end
    end
    self.pts[#self.pts + 1] = { point, rel, to, x, y }
    hangs(self, rel)
    moved(self)
end
function M:SetAllPoints(to)
    if type(to) == "string" then to = G[to] end
    to = to or self.parent
    self.pts = { { "TOPLEFT", to, "TOPLEFT", 0, 0 }, { "BOTTOMRIGHT", to, "BOTTOMRIGHT", 0, 0 } }
    hangs(self, to)
    moved(self)
end
function M:GetNumPoints() return #self.pts end
function M:GetPoint(i) local p = self.pts[type(i) == "number" and i or 1] if p then return p[1], p[2], p[3], p[4], p[5] end end
function M:SetScale(s) s = tonumber(s) or 1 if s <= 0 then error("SetScale: the scale must be above 0", 2) end if self.scale ~= s then self.scale = s rescaled(self) end end
function M:GetScale() return self.scale or 1 end
function M:GetEffectiveScale() return eff(self) end
function M:SetAlpha(a) a = math.max(0, math.min(1, tonumber(a) or 1)) if self.alpha ~= a then self.alpha = a if self._region then changed(self) else look(self) end end end
function M:GetAlpha() return self.alpha or 1 end
function M:GetEffectiveAlpha() local a, o = 1, self while o do a = a * (o.alpha or 1) o = o.parent end return a end
function M:GetObjectType() return self.kind end
function M:IsObjectType(k) return self.kind == k or (k == "Frame" and self.kids ~= nil) end
function M:GetName() return self.name end
function M:GetDebugName() return self.name or self.kind end
function M:IsProtected() return false, false end
function M:IsForbidden() return false end
function M:IsMouseOver() return false end
function M:IsMouseEnabled() return self.mouse == true end
function M:EnableMouse(v) self.mouse = v and true or false end

-- frames
function M:CreateTexture(name, layer, _, sub) return new("Texture", name, self, layer, sub) end
function M:CreateVectorGraphics(name, layer, _, sub) return new("VectorGraphics", name, self, layer, sub) end
function M:CreateMaskTexture(name, layer) local t = new("MaskTexture", name, self, layer) t.isMask = true return t end
function M:CreateLine(name, layer) local t = new("Line", name, self, layer) t.hidden = true return t end
local function lineEnd(self, k, point, rel, x, y)
    point = tostring(point):upper()
    if not XPOS[point] then error("a line's end: unknown point " .. point, 3) end
    if type(rel) == "string" then rel = G[rel] end
    self[k] = { point, rel or self.parent, tonumber(x) or 0, tonumber(y) or 0 }
    changed(self)
end
function M:SetStartPoint(point, rel, x, y) lineEnd(self, "from", point, rel, x, y) end
function M:SetEndPoint(point, rel, x, y) lineEnd(self, "to", point, rel, x, y) end
function M:SetThickness(v) self.thick = tonumber(v) or 1 changed(self) end
function M:GetThickness() return self.thick or 1 end
function M:CreateFontString(name, layer) local t = new("FontString", name, self, layer or "OVERLAY") t.isText = true return t end
function M:GetRegions() return unpack(self.regions or {}) end
function M:GetNumRegions() return #(self.regions or {}) end
function M:GetChildren() return unpack(self.kids or {}) end
function M:GetNumChildren() return #(self.kids or {}) end
local STRATA = { BACKGROUND = 1, LOW = 2, MEDIUM = 3, HIGH = 4, DIALOG = 5, FULLSCREEN = 6, FULLSCREEN_DIALOG = 7, TOOLTIP = 8 }
local LAYER = { BACKGROUND = 1, BORDER = 2, ARTWORK = 3, OVERLAY = 4, HIGHLIGHT = 5 }
function M:GetFrameStrata() local o = self while o do if o.strata then return o.strata end o = o.parent end return "MEDIUM" end
function M:SetFrameStrata(s) self.strata = STRATA[s] and s or "MEDIUM" look(self) end
function M:GetFrameLevel() return self.level or 1 end
function M:SetFrameLevel(l)
    l = math.max(0, math.floor(tonumber(l) or 0))
    local d = l - (self.level or 1)
    if d == 0 then return end
    self.level = l
    look(self)
    for _, c in ipairs(self.kids or {}) do c:SetFrameLevel((c.level or 1) + d) end   -- (what is inside moves along)
end
function M:Raise() self:SetFrameLevel((self.level or 1) + 20) end
function M:SetClipsChildren(v) self.clips = v and true or false look(self) end
function M:SetScript(w, f)
    self.scripts[w] = f
    if w == "OnUpdate" then updaters[self] = f and true or nil end
end
function M:GetScript(w) return self.scripts and self.scripts[w] end
function M:HasScript() return true end
function M:HookScript(w, f) local old = self.scripts[w] self:SetScript(w, old and function(...) old(...) f(...) end or f) end
function M:RegisterEvent(e) local t = byEvent[e] or {} byEvent[e] = t t[self] = true return true end
function M:RegisterUnitEvent(e, ...) local t = byEvent[e] or {} byEvent[e] = t local u = {} for _, v in ipairs({ ... }) do u[v] = true end t[self] = u return true end
function M:UnregisterEvent(e) if byEvent[e] then byEvent[e][self] = nil end end
function M:UnregisterAllEvents() for _, t in pairs(byEvent) do t[self] = nil end end
function M:IsEventRegistered(e) return byEvent[e] ~= nil and byEvent[e][self] ~= nil end
function M:SetAttribute(k, v) self.attrs = self.attrs or {} self.attrs[k] = v script(self, "OnAttributeChanged", k, v) end
function M:GetAttribute(k) return self.attrs and self.attrs[k] end
function M:SetID(v) self.id = v end
function M:GetID() return self.id or 0 end

-- pictures
function M:SetSVG(file) file = tostring(file) if self.what ~= "svg" or self.file ~= file then self.what, self.file = "svg", file changed(self) end return true end
function M:HasSVG() return self.what == "svg" end
function M:SetTexture(t, ...)
    changed(self)
    if t == nil then self.what = false self.file = false return true end
    self.file = t
    local s = type(t) == "string" and t:lower() or ""
    self.what = s:find("white8x8", 1, true) and "color" or s:find("%.svg$") and "svg" or s:find("interface[\\/]addons") and "svg" or "icon"
    if self.what == "color" then self.cr, self.cg, self.cb, self.ca = 1, 1, 1, 1 end
    return true
end
function M:GetTexture() return self.file or nil end
function M:SetAtlas(a) self.what, self.file = false, a changed(self) return true end
function M:GetAtlas() return not self.what and self.file or nil end
function M:SetColorTexture(r, g, b, a) self.what, self.cr, self.cg, self.cb, self.ca = "color", r or 1, g or 1, b or 1, a or 1 changed(self) end
local function coloured(self, r, g, b, a)
    r, g, b, a = r or 1, g or 1, b or 1, a or 1
    if self.vr == r and self.vg == g and self.vb == b and self.va == a then return end
    self.vr, self.vg, self.vb, self.va = r, g, b, a
    changed(self)
end
function M:SetVertexColor(r, g, b, a) coloured(self, r, g, b, a) end
function M:GetVertexColor() return self.vr or 1, self.vg or 1, self.vb or 1, self.va or 1 end
function M:SetRotation(a, o) a = tonumber(a) or 0 if self.turn ~= a then self.turn = a changed(self) end if type(o) == "table" then self.tx, self.ty = o.x or 0.5, o.y or 0.5 end end
function M:GetRotation() return self.turn or 0 end
function M:SetBlendMode(m) if self.blend ~= m then self.blend = m changed(self) end end
function M:GetBlendMode() return self.blend or "BLEND" end
function M:SetDesaturated() end
function M:SetDrawLayer(l, sub) self.layer, self.sub = l or self.layer, sub or 0 changed(self) end
function M:GetDrawLayer() return self.layer or "ARTWORK", self.sub or 0 end
function M:AddMaskTexture(m) self.mask = m if type(m) == "table" then m._maskOf = m._maskOf or {} m._maskOf[self] = true end changed(self) end
function M:RemoveMaskTexture() self.mask = false changed(self) end
function M:GetNumMaskTextures() return self.mask and 1 or 0 end

-- texts
function M:SetText(t) if self.isText then local v = t == nil and "" or tostring(t) if v ~= self.text then self.text = v changed(self) if (self.w or 0) == 0 or (self.h or 0) == 0 then moved(self) end end
    else self.text = t if self.label or self.kind == "Button" then self:GetFontString():SetText(t) end end end
function M:SetFormattedText(f, ...) self:SetText(f:format(...)) end
function M:GetText() return self.text end
function M:GetFontString() if not self.label then self.label = self:CreateFontString() self.label:SetPoint("CENTER") end return self.label end
function M:SetFont(file, size, flags) self.fontFile, self.fontSize, self.fontFlags = file, tonumber(size) or 12, flags or "" self._moreOf = false changed(self) moved(self) return true end
function M:GetFont() return self.fontFile or "Fonts\\FRIZQT__.TTF", self.fontSize or 12, self.fontFlags or "" end
function M:SetFontObject() end
function M:SetTextColor(r, g, b, a) coloured(self, r, g, b, a) end
function M:GetTextColor() return self.vr or 1, self.vg or 1, self.vb or 1, self.va or 1 end
function M:SetJustifyH(v) self.jh = v self._moreOf = false changed(self) end
function M:GetJustifyH() return self.jh or "CENTER" end
function M:SetJustifyV(v) self.jv = v self._moreOf = false changed(self) end
function M:SetWordWrap(v) self.wrap = v end
function M:GetStringWidth() return (textSize(self)) end
M.GetUnboundedStringWidth, M.GetWrappedWidth, M.GetTextWidth = M.GetStringWidth, M.GetStringWidth, function(self) return self.isText and (textSize(self)) or (textSize(self:GetFontString())) end
function M:GetStringHeight() return (select(2, textSize(self))) end
function M:GetLineHeight() return (self.fontSize or 12) * 1.2 end
function M:GetNumLines() return 1 end

-- status bars, sliders and checks
function M:SetMinMaxValues(a, b) a, b = tonumber(a) or 0, tonumber(b) or 1 if a ~= self.min or b ~= self.max then self.min, self.max = a, b if self.fillTex then moved(self.fillTex) end end end
function M:GetMinMaxValues() return self.min or 0, self.max or 1 end
function M:SetValue(v) v = tonumber(v) or 0 if v ~= self.value then self.value = v if self.fillTex then moved(self.fillTex) end script(self, "OnValueChanged", v) end end
function M:GetValue() return self.value or 0 end
function M:SetOrientation(o) self.orient = o if self.fillTex then moved(self.fillTex) end end
function M:GetOrientation() return self.orient or "HORIZONTAL" end
function M:SetReverseFill(v) self.reverse = v and true or false if self.fillTex then moved(self.fillTex) end end
function M:GetReverseFill() return self.reverse or false end
function M:SetStatusBarTexture(t)
    local tex = self:GetStatusBarTexture()
    if type(t) == "table" then t = t.file or "Interface\\Buttons\\WHITE8X8" end
    tex:SetTexture(t)
    return true
end
function M:GetStatusBarTexture()
    if not self.fillTex then self.fillTex = new("Texture", nil, self, "ARTWORK") self.fillTex.fillOf = self hangs(self.fillTex, self) end
    return self.fillTex
end
function M:SetStatusBarColor(r, g, b, a) self:GetStatusBarTexture():SetVertexColor(r, g, b, a) end
function M:GetStatusBarColor() return self:GetStatusBarTexture():GetVertexColor() end
function M:SetChecked(v) self.checked = v and true or false end
function M:GetChecked() return self.checked or false end
function M:SetCooldown(start, dur) self.cdStart, self.cdDur = start, dur end
function M:GetCooldownTimes() return (self.cdStart or 0) * 1000, (self.cdDur or 0) * 1000 end
function M:Clear() self.cdStart, self.cdDur = nil, nil end
for _, n in ipairs({ "Normal", "Highlight", "Pushed", "Checked", "Disabled" }) do
    M["Set" .. n .. "Texture"] = function(self, t)
        if type(t) == "table" then self["tex" .. n] = t return end
        local x = self["Get" .. n .. "Texture"](self)
        if t then x:SetTexture(t) else x:SetTexture(nil) end
    end
    M["Get" .. n .. "Texture"] = function(self)
        if not self["tex" .. n] then local x = new("Texture", nil, self, "ARTWORK") x:SetAllPoints(self) x.hidden = n ~= "Normal" self["tex" .. n] = x end
        return self["tex" .. n]
    end
end
function M:SetScrollChild(c) self.scrollChild = c if type(c) == "table" then c:SetParent(self) if #c.pts == 0 then c:SetPoint("TOPLEFT", self) end end self.clips = true look(self) end
function M:GetScrollChild() return self.scrollChild end
function M:CreateAnimationGroup() return new("AnimationGroup", nil, self) end
function M:CreateAnimation(k) return new(k or "Animation", nil, self) end
function M:SetUnit(u) self.unit = u end
function M:GetUnit() return self.unit end
function M:SetOwner() end

-- everything else a widget can be asked: harmless answers
local ZERO = { GetVerticalScroll = 0, GetHorizontalScroll = 0, GetVerticalScrollRange = 0, GetHorizontalScrollRange = 0,
    GetNumLetters = 0, GetMaxLetters = 255, GetCursorPosition = 0, GetMaxLines = 0, GetValueStep = 1, GetZoom = 0, GetZoomLevels = 5, GetHitRectInsets = 0,
    IsEnabled = true, CanChangeAttribute = true, IsMovable = true, IsResizable = true, IsDragging = false, HasFocus = false, IsPlaying = false }
local PREFIX = { "Set", "Get", "Is", "Has", "Can", "Register", "Unregister", "Enable", "Disable", "Clear", "Start", "Stop", "Play", "Add", "Remove",
    "Lock", "Unlock", "Lower", "Click", "Update", "Refresh", "Scroll", "Insert", "Highlight", "Adjust", "Pause", "Finish", "Reset", "Propagate", "Desaturate" }
local spare = {}
local function fallback(k)
    local known = spare[k]
    if known ~= nil then return known or nil end
    if type(k) ~= "string" or k:find("^Formalize") then spare[k] = false return nil end
    local f = spare[k]
    if f == nil then
        f = false
        for _, p in ipairs(PREFIX) do
            if k:sub(1, #p) == p and #k > #p or k == p then local v = ZERO[k] f = function() return v end break end
        end
        spare[k] = f
    end
    return f or nil
end
local MT = { __index = function(_, k) local m = M[k] if m ~= nil then return m end return fallback(k) end }

-- (an addon's own fields live on the same table, as in the game: what is kept here is out of their way)
local FRAMELIKE = { Texture = false, VectorGraphics = false, MaskTexture = false, Line = false, FontString = false, AnimationGroup = false }
local INNER = {}
function new(kind, name, parent, layer, sub)
    order = order + 1
    local o = { kind = kind, name = name, pts = {}, order = order, layer = layer or "ARTWORK", sub = tonumber(sub) or 0,
        -- (set from the start: asking for a field that isn't there is slow)
        hidden = false, busy = false, root = false, fillOf = false, isText = false, isMask = false, clips = false, strata = false, what = false, mask = false, from = false, to = false,
        parent = false, scale = 1, alpha = 1, w = 0, h = 0, _rok = false, _eok = false, _region = true, _same = false, _look = false, _on = false, _key = false, _oa = 1, _oc = false, _os = false, _maskOf = false, _a = false, _c1 = 0, _c2 = 0, _c3 = 0, _c4 = 0, _out = false, _n = 0, _deps = false, fillTex = false, _plainOf = false, _plainText = false, _moreOf = false, _more = false, turn = 0, vr = 1, vg = 1, vb = 1, va = 1, file = false, blend = false, scripts = false }
    o._region = true
    if FRAMELIKE[kind] == nil and layer == nil then
        o._region = false
        o.kids, o.regions, o.scripts = {}, {}, {}
        o.level = parent and (parent.level or 1) + 1 or 1
    end
    if kind == "AnimationGroup" then o.scripts, o.hidden = {}, true end
    setmetatable(o, MT)
    if parent then o:SetParent(parent) end
    if name and type(name) == "string" and o.kids then G[name] = o end
    return o
end

UIParent = new("Frame", "UIParent")
UIParent.root = true
WorldFrame = new("Frame", "WorldFrame")
WorldFrame.root = true
UIParent.w, UIParent.h, UIParent.level = SW, SH, 0
look(UIParent)
function CreateFrame(kind, name, parent, template)
    if type(parent) == "string" then parent = G[parent] end
    if name and parent and parent.name then name = name:gsub("%$parent", parent.name) end
    local f = new(kind or "Frame", name, parent)
    f.template = template
    if kind == "Cooldown" then f.hidden = false end
    look(f)
    frames[#frames + 1] = f
    return f
end

-------------------------------------------------------------------- the world
local units = {
    player = { name = "Aileena", last = "Dawnmere", guild = "Order of the Lantern", class = "MAGE", cn = "Mage", level = 42, hp = 3200, max = 3200, power = 2600, pmax = 2600, ptype = 0, token = "MANA", friend = true, player = true },
    target = { name = "Gorthak", last = "Bloodfang", guild = "Warsong Raiders", player = true, class = "WARRIOR", cn = "Warrior", level = 44, hp = 4100, max = 4100, power = 40, pmax = 100, ptype = 1, token = "RAGE", kind = "elite" },
    targettarget = { name = "Aileena", like = "player" },
    focus = { name = "Tamsin", last = "Fairwick", guild = "Order of the Lantern", class = "PRIEST", cn = "Priest", level = 41, hp = 2700, max = 2700, power = 3000, pmax = 3000, ptype = 0, token = "MANA", friend = true, player = true },
    pet = { name = "Water Elemental", guild = "Aileena's Pet", class = "MAGE", cn = "Mage", level = 42, hp = 1500, max = 1500, power = 900, pmax = 900, ptype = 0, token = "MANA", friend = true },
    party1 = { name = "Tamsin", last = "Fairwick", guild = "Order of the Lantern", class = "PRIEST", cn = "Priest", level = 41, hp = 2700, max = 2700, power = 3000, pmax = 3000, ptype = 0, token = "MANA", friend = true, player = true },
    party2 = { name = "Orrin", last = "Stonehelm", guild = "Order of the Lantern", class = "WARRIOR", cn = "Warrior", level = 43, hp = 4600, max = 4600, power = 20, pmax = 100, ptype = 1, token = "RAGE", friend = true, player = true },
    party3 = { name = "Bel", last = "Nightrow", guild = "Order of the Lantern", class = "ROGUE", cn = "Rogue", level = 42, hp = 2900, max = 2900, power = 100, pmax = 100, ptype = 3, token = "ENERGY", friend = true, player = true },
    party4 = { name = "Fenwick", last = "Marlowe", guild = "Order of the Lantern", class = "HUNTER", cn = "Hunter", level = 42, hp = 3000, max = 3000, power = 2100, pmax = 2100, ptype = 0, token = "MANA", friend = true, player = true },
}
local function U(u)
    if type(u) ~= "string" then return nil end
    u = u:lower()
    if u == "vehicle" then return nil end
    local d = units[u]
    return d and (d.like and units[d.like] or d)
end
local combat, cast, xp, resting, running, foe = false, nil, 4200, false, false, nil
local function stat(u, k, d) local x = U(u) if x then return x[k] end return d end
function InCombatLockdown() return combat end
function UnitAffectingCombat(u) return combat and U(u) ~= nil end
function GetTime() return clock end
function GetTimePreciseSec() return clock end
function debugprofilestop() return clock * 1000 end
function time(t) return t and os.time(t) or os.time() end
function date(f, t) return os.date(f, t) end
function GetServerTime() return os.time() end
function GetGameTime() local d = os.date("*t") return d.hour, d.min end
function GetScreenWidth() return SW end
function GetScreenHeight() return SH end
function GetPhysicalScreenSize() return SW, SH end
function UnitExists(u) return U(u) ~= nil end
-- (Forever: a first name, and the second name as the second value)
function UnitName(u) local x = U(u) if x then return x.name, x.last end end
function GetGuildInfo(u) local x = U(u) if x and x.guild then return x.guild, "Member", 4 end end
UnitFullName, GetUnitName, UnitPVPName = UnitName, UnitName, UnitName
function UnitClass(u) local x = U(u) if x then return x.cn, x.class, 1 end end
UnitClassBase = function(u) return stat(u, "class") end
function UnitRace(u) if U(u) then return "Human", "Human", 1 end end
function UnitSex() return 2 end
function UnitLevel(u) return stat(u, "level", 0) end
UnitEffectiveLevel = UnitLevel
function UnitHealth(u) return stat(u, "hp", 0) end
function UnitHealthMax(u) return stat(u, "max", 0) end
-- (asked for another kind of power than the unit's own, such as combo points: none)
local function other(u, kind) local x = U(u) return kind and x and kind ~= x.ptype end
function UnitPower(u, kind) return other(u, kind) and 0 or stat(u, "power", 0) end
function UnitPowerMax(u, kind) return other(u, kind) and 0 or stat(u, "pmax", 0) end
function UnitPowerType(u) local x = U(u) if x then return x.ptype, x.token end return 0, "MANA" end
function UnitGetIncomingHeals(u) return U(u) and U(u).heal or 0 end
function UnitGetTotalAbsorbs(u) return U(u) and U(u).shield or 0 end
function GetUnitSpeed(u) return U(u) == units.player and running and 7 or 0 end
function UnitXP() return xp end
function UnitXPMax() return 10000 end
function GetXPExhaustion() return 2400 end
function GetRestState() return 1, "Rested", 2 end
function IsXPUserDisabled() return false end
function IsResting() return resting end
function UnitIsPlayer(u) return stat(u, "player", false) end
function UnitIsUnit(a, b) return U(a) ~= nil and U(a) == U(b) end
function UnitIsFriend(_, u) return stat(u, "friend", false) end
function UnitIsEnemy(_, u) return U(u) ~= nil and not U(u).friend end
function UnitCanAttack(_, u) return U(u) ~= nil and not U(u).friend end
function UnitReaction(_, u) return U(u) and (U(u).friend and 5 or 2) end
function UnitIsDead(u) return U(u) ~= nil and U(u).hp <= 0 end
UnitIsDeadOrGhost = UnitIsDead
function UnitIsGhost() return false end
function UnitIsConnected(u) return U(u) ~= nil end
function UnitInRange() return true, true end
function UnitInParty(u) return type(u) == "string" and (u == "player" or u:find("^party")) ~= nil end
function UnitInRaid() return nil end
function UnitIsGroupLeader(u) return u == "player" end
function UnitGUID(u) local x = U(u) if x then return (x.player and "Player-1-" or "Creature-0-1-1-1-") .. x.name:gsub("%W", "") end end
function UnitClassification(u) return stat(u, "kind") or "normal" end
function UnitFactionGroup() return "Alliance", "Alliance" end
function UnitThreatSituation(u) return combat and 2 or nil end
function UnitDetailedThreatSituation() if combat then return true, 2, 78, 90, 4000 end end
function UnitCastingInfo(u)
    if cast and not cast.channel and U(u) == units.player then return "Frostbolt", "Frostbolt", 135846, cast.from * 1000, cast.to * 1000, false, "c1", false, 116 end
    if foe and U(u) == units.target then return "Shadow Bolt", "Shadow Bolt", 136197, foe.from * 1000, foe.to * 1000, false, "c2", false, 686 end
end
function UnitChannelInfo(u) if cast and cast.channel and U(u) == units.player then return "Blizzard", "Blizzard", 135857, cast.from * 1000, cast.to * 1000, false, false, 10 end end
CastingInfo = function() return UnitCastingInfo("player") end
function GetNumGroupMembers() return 5 end
function GetNumSubgroupMembers() return 4 end
function IsInGroup() return true end
function IsInRaid() return false end
function GetRealmName() return "Forever" end
function GetLocale() return "enUS" end
function GetBuildInfo() return "1.60.1", "1", "Dec 2026", 16001 end
function GetAddOnMetadata(_, key) return key == "Version" and "1.0.0" or nil end
function IsAddOnLoaded() return false end
C_AddOns = { GetAddOnMetadata = GetAddOnMetadata, IsAddOnLoaded = IsAddOnLoaded, GetNumAddOns = function() return 0 end }
function GetCVar() return "1" end
function GetCVarBool() return true end
function SetCVar() end
function GetFramerate() return 60 end
function GetNetStats() return 0, 0, 24, 31 end
function GetMoney() return 1234567 end
function GetZoneText() return "Badlands" end
GetRealZoneText, GetMinimapZoneText = GetZoneText, function() return "Kargath" end
function GetSubZoneText() return "Kargath" end
function GetInventoryItemDurability() return 82, 100 end
-- What the fight puts on whom (Anim/Happening.cpp has the same times): every kind of damage over time, and healing.
local ROUND, round = 40, 0
local OVER = {
    { "Deadly Poison", 132290, "Poison", 4, 13, "Inflicts 40 Nature damage every 3 sec.", 2823 }, { "Festering Bites", 135914, "Disease", 9, 18, "Inflicts 35 Nature damage every 3 sec.", 16460 },
    { "Rend", 132155, nil, 6, 16, "Bleeding for 30 damage every 3 sec.", 772 }, { "Curse of Agony", 136139, "Curse", 14, 23, "Inflicts 45 Shadow damage every 2 sec.", 980 },
    { "Immolate", 135817, "Magic", 19, 27, "Inflicts 50 Fire damage every 3 sec.", 348 }, { "Burning Ground", 135826, nil, 23, 30, "Inflicts 60 Fire damage every 2 sec.", 8349 },
}
local HEALS = { { "Renew", 135953, "Magic", 8, 20, "Heals 80 damage every 3 sec.", 139 }, { "Rejuvenation", 136081, "Magic", 26, 34, "Heals 60 every 3 sec.", 774 } }
local ALWAYS = { { "Arcane Intellect", 135932, "Magic", 0, 1800, "Increases Intellect by 22.", 1459 }, { "Ice Armor", 135843, "Magic", 0, 1200, "Increases Armor.", 7302 } }
local WORDS = {}
for _, list in ipairs({ OVER, HEALS, ALWAYS }) do for _, a in ipairs(list) do WORDS[a[7]] = a[6] end end
function GetSpellDescription(id) return WORDS[id] end
local LATER = { player = 0, target = 3, party1 = 5, party3 = 9, focus = 5 }
local function auras(u, harmful)
    u = tostring(u or ""):lower()
    if u == "targettarget" then u = "player" end
    local out, x, late = {}, U(u), LATER[u]
    if not x then return out end
    local t = (clock - 1000) % ROUND
    local start = clock - t
    for _, list in ipairs(harmful and { OVER } or { x.friend and ALWAYS or {}, HEALS }) do
        for _, a in ipairs(list) do
            local from, to = a[4], a[5]
            if list ~= ALWAYS then from, to = from + (late or 0), to + (late or 0) else to = 9999 end
            if (late or list == ALWAYS) and t >= from and t < to then
                out[#out + 1] = { name = a[1], icon = a[2], dispelName = a[3], applications = 0, duration = list == ALWAYS and a[5] or to - from,
                    expirationTime = list == ALWAYS and 1000 + a[5] + math.floor((clock - 1000) / a[5]) * a[5] or start + to, spellId = a[7], auraInstanceID = a[7] * 8 + (late or 0) % 8,
                    isHelpful = not harmful, isHarmful = harmful, sourceUnit = harmful and u == "target" and "player" or nil, isFromPlayerOrPlayerPet = u == "target" }
            end
        end
    end
    return out
end
C_UnitAuras = { GetAuraDataByIndex = function(u, i, filter) return auras(u, filter and filter:find("HARMFUL") ~= nil or false)[i] end,
    GetBuffDataByIndex = function(u, i) return auras(u, false)[i] end, GetDebuffDataByIndex = function(u, i) return auras(u, true)[i] end }
local function flat(a) if a then return a.name, a.icon, 0, a.dispelName, a.duration, a.expirationTime, a.sourceUnit, false, false, a.spellId end end
function UnitBuff(u, i) return flat(auras(u, false)[i]) end
function UnitDebuff(u, i) return flat(auras(u, true)[i]) end
function UnitAura(u, i, filter) return flat(auras(u, filter and filter:find("HARMFUL") ~= nil or false)[i]) end
C_Container = { GetContainerNumSlots = function(b) return b == 0 and 16 or 0 end, GetContainerNumFreeSlots = function(b) return b == 0 and 9 or 0 end,
    GetContainerItemInfo = function(b, s) if b == 0 and s < 8 then return { iconFileID = 133784, stackCount = s, itemID = 2589, hyperlink = "|cffffffff|Hitem:2589|h[Linen Cloth]|h|r", quality = 1 } end end,
    GetContainerItemLink = function(b, s) if b == 0 and s < 8 then return "|cffffffff|Hitem:2589|h[Linen Cloth]|h|r" end end }
function GetContainerNumSlots(b) return C_Container.GetContainerNumSlots(b) end
function GetNumQuestLogEntries() return 2, 1 end
function GetQuestLogTitle(i)
    if i == 1 then return "Badlands", 0, nil, true, false end
    if i == 2 then return "Badlands Reagent Run", 42, nil, false, false, false, nil, 60 end
end
function GetNumQuestLeaderBoards(i) return i == 2 and 1 or 0 end
function GetQuestLogLeaderBoard() return "Buzzard Gizzard: 4/8", "item", false end
function GetNumQuestWatches() return 1 end
function GetQuestIndexForWatch() return 2 end
function IsQuestWatched(i) return i == 2 end
function GetQuestTimers() end
function HasAction(s) return type(s) == "number" and s % 12 ~= 0 end
function GetActionTexture(s) return HasAction(s) and 135846 or nil end
function GetActionInfo(s) if HasAction(s) then return "spell", 116 end end
function GetActionCooldown() return 0, 0, 1 end
function IsUsableAction() return true, false end
function IsActionInRange() return true end
function GetActionCount() return 0 end
function IsCurrentAction() return false end
function GetSpellInfo() return "Frostbolt", nil, 135846, 2500, 0, 30, 116 end
function GetSpellTexture() return 135846 end
function GetInventoryItemTexture() return 135005 end
function SetPortraitTexture(t) if t.what ~= "portrait" then t.what = "portrait" changed(t) end end

-- macro conditions, as far as the addon asks: [group:raid], [combat], [@party1,exists], ...
local function holds(c)
    c = strtrim(c)
    local no = c:find("^no") and c ~= "none"
    local k = no and c:sub(3) or c
    local v = false
    if k == "group" or k == "group:party" then v = true elseif k == "combat" then v = combat
    elseif k == "" then v = true end
    if no then return not v end
    return v
end
function SecureCmdOptionParse(text)
    for part in tostring(text):gmatch("[^;]+") do
        part = strtrim(part)
        local any, result = false, part
        while result:sub(1, 1) == "[" do
            local inside, rest = result:match("^%[(.-)%]%s*(.*)$")
            if not inside then break end
            local good, unit = true, "target"
            for c in (inside .. ","):gmatch("(.-),") do
                c = strtrim(c)
                if c:find("^@") or c:find("^target=") then unit = c:match("^@(.+)") or c:match("=(.+)")
                elseif c == "exists" then good = good and UnitExists(unit)
                elseif c == "noexists" then good = good and not UnitExists(unit)
                else good = good and holds(c) end
            end
            any = any or good
            result = rest
            if result == "" then break end
        end
        if any or part:sub(1, 1) ~= "[" then return result end
    end
end
local drivers = {}
local function drive()
    for f, t in pairs(drivers) do
        for state, text in pairs(t) do
            local v = SecureCmdOptionParse(text)
            if state == "visibility" then f:SetShown(v == "show") elseif f:GetAttribute("state-" .. state) ~= v then f:SetAttribute("state-" .. state, v) end
        end
    end
end
function RegisterStateDriver(f, state, text) drivers[f] = drivers[f] or {} drivers[f][state] = text drive() end
RegisterAttributeDriver = RegisterStateDriver
function UnregisterStateDriver(f, state) if drivers[f] then drivers[f][state] = nil end end
UnregisterAttributeDriver = UnregisterStateDriver
function RegisterUnitWatch(f) f:SetShown(UnitExists(f:GetAttribute("unit"))) end
function UnregisterUnitWatch() end

-------------------------------------------------------------------- the usual helpers
function hooksecurefunc(a, b, c)
    local t, k, f = a, b, c
    if type(a) == "string" then t, k, f = G, a, b end
    if type(t) ~= "table" then return end
    local old = t[k]
    if type(old) ~= "function" then return end
    rawset(t, k, function(...)
        local r = { old(...) }
        f(...)
        return unpack(r)
    end)
end
function print() end
function geterrorhandler() return function(e) note(e) end end
function seterrorhandler() end
function wipe(t) for k in pairs(t) do t[k] = nil end return t end
table.wipe = wipe
function tinsert(t, ...) return table.insert(t, ...) end
function tremove(t, ...) return table.remove(t, ...) end
function strsplit(sep, s, n)
    local out, from = {}, 1
    while true do
        local a, b = s:find(sep, from, true)
        if not a or (n and #out == n - 1) then out[#out + 1] = s:sub(from) break end
        out[#out + 1] = s:sub(from, a - 1) from = b + 1
    end
    return unpack(out)
end
function strtrim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
function strjoin(sep, ...) return table.concat({ ... }, sep) end
strlower, strupper, strfind, strsub, strlen, strrep, strmatch, gsub, format =
    string.lower, string.upper, string.find, string.sub, string.len, string.rep, string.match, string.gsub, string.format
floor, ceil, abs, max, min, sqrt, mod = math.floor, math.ceil, math.abs, math.max, math.min, math.sqrt, math.fmod
function issecurevariable() return true end
function issecretvalue() return false end
function securecall(f, ...) if type(f) == "string" then f = G[f] end return f(...) end
securecallfunction = securecall
local timers = {}
local function timer(sec, f, every)
    local t = new("AnimationGroup")
    t.at, t.f, t.every = clock + (tonumber(sec) or 0), f, every
    t.Cancel = function(self) self.dead = true end
    t.IsCancelled = function(self) return self.dead or false end
    timers[#timers + 1] = t
    return t
end
C_Timer = { After = function(s, f) timer(s, f) end, NewTimer = function(s, f) return timer(s, f) end, NewTicker = function(s, f, n) local t = timer(s, f, math.max(0.01, s)) t.left = n return t end }
SlashCmdList = {}
NUM_CHAT_WINDOWS = 10
NUM_BAG_SLOTS = 4
MAX_PARTY_MEMBERS = 4
RAID_CLASS_COLORS = setmetatable({ MAGE = { r = 0.25, g = 0.78, b = 0.92, colorStr = "ff3fc7eb" }, WARRIOR = { r = 0.78, g = 0.61, b = 0.43, colorStr = "ffc69b6d" },
    ROGUE = { r = 1, g = 0.96, b = 0.41, colorStr = "fffff468" }, HUNTER = { r = 0.67, g = 0.83, b = 0.45, colorStr = "ffaad372" } },
    { __index = function() return { r = 1, g = 1, b = 1, colorStr = "ffffffff" } end })
STANDARD_TEXT_FONT = "Fonts\\FRIZQT__.TTF"

-------------------------------------------------------------------- the addon
local function fire(event, ...)
    local t = byEvent[event]
    if not t then return end
    local list, unit = {}, ...
    for f, only in pairs(t) do if only == true or only[unit] then list[#list + 1] = f end end
    table.sort(list, function(a, b) return a.order < b.order end)
    for _, f in ipairs(list) do script(f, "OnEvent", event, ...) end
end
live_event = fire
local private = {}
local function read(path)
    if live_read then return live_read(path) end
    local f = io.open(path, "rb")
    if not f then return nil end
    local s = f:read("*a")
    f:close()
    return s
end
local toc = read(addonDir .. "/Formalize_Addon.toc")
if not toc then error("The addon isn't in " .. addonDir) end
for line in toc:gmatch("[^\r\n]+") do
    if not line:match("^#") then
        local text = read(addonDir .. "/" .. line:gsub("\\", "/"))
        local f, err
        if text then f, err = loadstring(text, "@" .. line) else err = line .. " is missing" end
        if f then call(line, f, "Formalize_Addon", private) else note(err) end
    end
end
fire("ADDON_LOADED", "Formalize_Addon")
fire("PLAYER_LOGIN")
fire("PLAYER_ENTERING_WORLD", true, false)
fire("GROUP_ROSTER_UPDATE")
fire("PLAYER_TARGET_CHANGED")

-------------------------------------------------------------------- one fight of 40 seconds, over and over
-- (the same one Preview acts out: Anim/Happening.cpp. Every trigger of the Effects has its moment in it.)
local function set(u, k, v, event, ...)
    local x = units[u]
    v = math.max(0, math.min(k == "hp" and x.max or x.pmax, math.floor(v)))
    if x[k] == v then return end
    x[k] = v
    fire(event, u, ...)
    if event == "UNIT_POWER_UPDATE" then fire("UNIT_POWER_FREQUENT", u, ...) end
    if u == "player" then fire(event, "targettarget", ...) end
end
local function along(p, t)
    local a, va = 0, 1
    for i = 1, #p, 2 do
        if t <= p[i] then return p[i] > a and va + (p[i + 1] - va) * (t - a) / (p[i] - a) or p[i + 1] end
        a, va = p[i], p[i + 1]
    end
    return va
end
local HP = { 2, 1, 7, 0.8, 9.5, 0.86, 18, 0.52, 20.5, 0.6, 26, 0.2, 28.5, 0.45, 34, 0.8, 38, 1 }
local POWER = { 3, 1, 4.2, 1, 11, 0.55, 12.2, 0.72, 19, 0.35, 20.2, 0.52, 27, 0.12, 28.2, 0.35, 33, 0.6, 34.2, 0.85, 37, 1 }
local THEIRS, RAGE = { 2, 1, 34, 0.04, 36, 0.04, 36.5, 1 }, { 4, 1, 30, 0.35, 40, 1 }
local CASTS = { { 4, 6.5 }, { 12, 14.5 }, { 20, 22 }, { 28, 31, true } }
local HEALED = { { 7, 9.5 }, { 18, 20.5 }, { 26, 28.5 } }
local FOES = { { 8, 10.5 }, { 16, 19 }, { 24, 27 } }
local function during(list, t) for _, w in ipairs(list) do if t >= w[1] and t < w[2] then return w end end end
local had, lit, leveled = {}, false, false
local function play()
    local t = (clock - 1000) % ROUND
    local pl = units.player
    if math.floor((clock - 1000) / ROUND) ~= round then
        round = round + 1
        pl.level, leveled = 42, false
        fire("PLAYER_TARGET_CHANGED")
    end
    local was = combat
    combat = t >= 2 and t < 34
    if combat and not was then fire("PLAYER_REGEN_DISABLED") drive() elseif was and not combat then fire("PLAYER_REGEN_ENABLED") drive() end
    running = t < 3 or t >= 35
    if resting ~= (t >= 36) then resting = t >= 36 fire("PLAYER_UPDATE_RESTING") end
    set("player", "hp", pl.max * along(HP, t), "UNIT_HEALTH")
    set("player", "power", pl.pmax * along(POWER, t), "UNIT_POWER_UPDATE", "MANA")
    set("target", "hp", units.target.max * along(THEIRS, t), "UNIT_HEALTH")
    set("target", "power", 100 * along(RAGE, t), "UNIT_POWER_UPDATE", "RAGE")
    local turn = 2 * math.pi / ROUND   -- (whole turns a round: the round's end meets its start)
    for i = 1, 4 do
        local u = "party" .. i
        set(u, "hp", units[u].max * (combat and 0.62 + 0.38 * math.cos(turn * (t - 2) * (2 + i)) or 1), "UNIT_HEALTH")
        set(u, "power", units[u].pmax * (0.6 + 0.4 * math.cos(turn * t * (1 + i))), "UNIT_POWER_UPDATE", units[u].token)
    end
    set("focus", "hp", units.focus.max * (units.party1.hp / units.party1.max), "UNIT_HEALTH")
    set("pet", "hp", units.pet.max * (combat and 0.8 + 0.2 * math.cos(turn * (t - 2) * 5) or 1), "UNIT_HEALTH")
    -- heals on their way, a shield
    local heal, shield = during(HEALED, t) and math.floor(pl.max * 0.15) or 0, t >= 9 and t < 15 and math.floor(pl.max * 0.12) or 0
    if pl.heal ~= heal then pl.heal = heal fire("UNIT_HEAL_PREDICTION", "player") end
    if pl.shield ~= shield then pl.shield = shield fire("UNIT_ABSORB_AMOUNT_CHANGED", "player") end
    -- who has something new on them, or something less
    for u in pairs(LATER) do
        local now = ""
        for _, h in ipairs({ true, false }) do for _, a in ipairs(auras(u, h)) do now = now .. a.spellId .. "," end end
        if had[u] ~= now then had[u] = now fire("UNIT_AURA", u, { isFullUpdate = true }) if u == "player" then fire("UNIT_AURA", "targettarget", { isFullUpdate = true }) end end
    end
    -- casts, a channel, and the target's own
    local c = during(CASTS, t)
    if cast and cast.w ~= c then
        local e = cast.channel and "UNIT_SPELLCAST_CHANNEL_STOP" or "UNIT_SPELLCAST_STOP"
        local channel = cast.channel
        cast = nil
        for _, u in ipairs({ "player", "targettarget" }) do fire(e, u, "c1", 116) end
        if not channel then fire("UNIT_SPELLCAST_SUCCEEDED", "player", "c1", 116) end
    end
    if c and not cast then
        cast = { w = c, from = clock - (t - c[1]), to = clock - t + c[2], channel = c[3] }
        for _, u in ipairs({ "player", "targettarget" }) do fire(c[3] and "UNIT_SPELLCAST_CHANNEL_START" or "UNIT_SPELLCAST_START", u, "c1", 116) end
    end
    local f = during(FOES, t)
    if foe and foe.w ~= f then foe = nil fire("UNIT_SPELLCAST_STOP", "target", "c2", 686) end
    if f and not foe then foe = { w = f, from = clock - (t - f[1]), to = clock - t + f[2] } fire("UNIT_SPELLCAST_START", "target", "c2", 686) end
    -- a proc, experience, a level
    if lit ~= (t >= 15 and t < 20) then lit = not lit fire(lit and "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW" or "SPELL_ACTIVATION_OVERLAY_GLOW_HIDE", 116) end
    local k = math.max(0, math.min(1, t - 35.6))
    local x = math.floor(4200 + 1600 * k * k * (3 - 2 * k))
    if x ~= xp then xp = x fire("PLAYER_XP_UPDATE", "player") end
    if t >= 37 and not leveled then leveled, pl.level = true, 43 fire("PLAYER_LEVEL_UP", 43) end
end

local broken = {}
function live_tick(dt)
    dt = math.max(0.001, math.min(0.25, tonumber(dt) or 0.03))
    clock = clock + dt
    play()
    for i = #timers, 1, -1 do
        local t = timers[i]
        if t.dead then table.remove(timers, i)
        elseif clock >= t.at then
            if t.every then t.at = clock + t.every if t.left then t.left = t.left - 1 if t.left <= 0 then t.dead = true end end else t.dead = true end
            call("timer", t.f, t)
        end
    end
    local list = {}
    for f in pairs(updaters) do if not broken[f] and shownUp(f) then list[#list + 1] = f end end
    table.sort(list, function(a, b) return a.order < b.order end)
    for _, f in ipairs(list) do
        local h = f.scripts.OnUpdate
        if h and not call("OnUpdate", h, f, dt) then broken[f] = true end
    end
end

-------------------------------------------------------------------- what is on the screen
local out, n = {}, 0        -- (of one frame)
local byKey, sorted, stale = {}, {}, true   -- the frames that are seen, by their place in the drawing order (the frame's own number is in it)
local function put(kind, o, alpha, clip, what, more)
    local l, t, r, b, turn
    if o.from and o.to then   -- a line: a box as long as it is, turned about its middle
        local function at(e)
            local x0, y0, x1, y1 = rect(e[2])
            local s = eff(o)
            return x0 + (x1 - x0) * XPOS[e[1]] + e[3] * s, y0 + (y1 - y0) * YPOS[e[1]] - e[4] * s
        end
        local ax, ay = at(o.from)
        local bx, by = at(o.to)
        local len, th = math.sqrt((bx - ax) ^ 2 + (by - ay) ^ 2), (o.thick or 1) * eff(o)
        local cx, cy = (ax + bx) / 2, (ay + by) / 2
        l, t, r, b = cx - len / 2, cy - th / 2, cx + len / 2, cy + th / 2
        turn = -math.atan2(by - ay, bx - ax)
        if len < 0.05 or cx + len < clip[1] or cx - len > clip[3] or cy + len < clip[2] or cy - len > clip[4] then return end
    else
    l, t, r, b = rect(o)
    if r - l < 0.05 or b - t < 0.05 or r < clip[1] or l > clip[3] or b < clip[2] or t > clip[4] then return end
    end
    local vr, vg, vb = o.vr or 1, o.vg or 1, o.vb or 1
    if kind == "color" then vr, vg, vb = vr * (o.cr or 1), vg * (o.cg or 1), vb * (o.cb or 1) end
    local k = n * STRIDE
    out[k + 1], out[k + 2], out[k + 3], out[k + 4], out[k + 5], out[k + 6] = kind, l, t, r - l, b - t, alpha
    out[k + 7], out[k + 8], out[k + 9], out[k + 10], out[k + 11] = vr, vg, vb, what or "", turn or o.turn or 0
    out[k + 12], out[k + 13], out[k + 14], out[k + 15], out[k + 16], out[k + 17] = clip[1], clip[2], clip[3], clip[4], more or "", o.order
    n = n + 1
end
local function byLayer(a, b)
    local x, y = LAYER[a.layer] or 3, LAYER[b.layer] or 3
    if x ~= y then return x < y end
    if a.sub ~= b.sub then return a.sub < b.sub end
    return a.order < b.order
end
-- Which frames are seen, how see-through and cut off by what: kept for every frame (_on, _oa, _oc, _os = what it hands
-- on to those inside it), and looked at again only from a frame downwards that `look` was told of.
local SCREEN = { 0, 0, SW, SH }
local drop, walk
function drop(f)
    if not f._on then return end
    f._on = false
    if f._key then byKey[f._key] = nil f._key = false stale = true end
    local kids = f.kids
    for i = 1, #kids do drop(kids[i]) end
end
function walk(f, alpha, clip, strata)
    f._look = false
    if f.hidden then return drop(f) end
    alpha = alpha * (f.alpha or 1)
    if alpha < 0.004 then return drop(f) end
    strata = f.strata or strata
    if f.clips then
        local l, t, r, b = rect(f)
        clip = { math.max(l, clip[1]), math.max(t, clip[2]), math.min(r, clip[3]), math.min(b, clip[4]) }
        if clip[3] - clip[1] < 0.05 or clip[4] - clip[2] < 0.05 then return drop(f) end
    end
    f._on, f._oa, f._oc, f._os = true, alpha, clip, strata
    local key = (#f.regions > 0 or f.kind == "PlayerModel") and ((STRATA[strata] or 3) * 65536 + (f.level or 1)) * 4194304 + f.order
    if f._key ~= key then
        if f._key then byKey[f._key] = nil end
        if key then byKey[key] = f end
        f._key, stale = key, true
    end
    local kids = f.kids
    for i = 1, #kids do walk(kids[i], alpha, clip, strata) end
end
-- Only what changed is told again: shown = the frames there are, from the lowest up; new = { frame, count, its things, ... }.
function live_list()
    local shown, new, news = {}, {}, 0
    for i = 1, todos do
        local f = todo[i]
        todo[i] = nil
        if f._look then
            local p = f.parent
            if not p then walk(f, 1, SCREEN, "MEDIUM") elseif p._on then walk(f, p._oa, p._oc, p._os) else drop(f) f._look = false end
        end
    end
    todos = 0
    if stale then
        stale, sorted = false, {}
        for key in pairs(byKey) do sorted[#sorted + 1] = key end
        table.sort(sorted)
    end
    local list = sorted
    for i = 1, #list do
        local f = byKey[list[i]]
        local alpha, clip = f._oa, f._oc
        shown[i] = f.order
        if not (f._same and f._a == alpha and f._c1 == clip[1] and f._c2 == clip[2] and f._c3 == clip[3] and f._c4 == clip[4]) then
        f._a, f._c1, f._c2, f._c3, f._c4 = alpha, clip[1], clip[2], clip[3], clip[4]
        f._same = true
        out, n = f._out or {}, 0
        f._out = out
        if f.kind == "PlayerModel" then put("model", f, alpha, clip) end
        local regions = f.regions
        if not f.sorted or f.sorted ~= #regions then table.sort(regions, byLayer) f.sorted = #regions end
        for r = 1, #regions do
            local o = regions[r]
            if not o.hidden and not o.isMask and o.layer ~= "HIGHLIGHT" then
                if o.from then f._same = false end   -- (a line hangs on two others: looked at every time)
                local a = alpha * (o.alpha or 1) * (o.va or 1) * (o.what == "color" and o.ca or 1)
                if a >= 0.004 then
                    if o.isText then
                        local raw = o.text or ""
                        if o._plainOf ~= raw then o._plainOf, o._plainText = raw, plain(raw) end
                        local text = o._plainText
                        if text ~= "" then
                            local s = (o.fontSize or 12) * eff(o)
                            if o._moreOf ~= s then
                            o._moreOf = s
                            local flags = (o.fontFlags or ""):find("THICK") and "T" or (o.fontFlags or ""):find("OUTLINE") and "O" or "-"
                            o._more = ("%.3f;%s;%s;%s"):format(s, (o.jh or "CENTER"):sub(1, 1), (o.jv or "MIDDLE"):sub(1, 1), flags)
                            end
                            put("text", o, a, clip, text, o._more)
                        end
                    elseif o.what then
                        local mask = o.mask and not o.mask.hidden and tostring(o.mask.file or "") or ""
                        put(o.what, o, a, clip, o.what == "svg" and o.file or "", (o.blend == "ADD" and "add;" or ";") .. mask)
                    end
                end
            end
        end
        new[news + 1], new[news + 2], new[news + 3] = f.order, n, out
        news = news + 3
        end
    end
    return shown, #list, new, news
end
function live_errors() return table.concat(errors, "\n") end
function live_state() return combat, cast ~= nil, units.player.hp / units.player.max end
