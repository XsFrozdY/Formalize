-- Formalize: turns a layout or design table into frames.
--
-- Coordinates are design pixels on the design's page (design.width x design.height,
-- 1920x1080 by default) with (0,0) in the top-left corner and y growing downwards,
-- exactly like the designer's canvas. Parent x/y are relative to the page (its
-- root frame, S.RootFor); layer x/y are relative to their parent. Bar slices
-- (format 2) are relative to the parent too. A parent with offscreen = true lies
-- outside the page: it is hidden until opened and then shown centred.

local S = Formalize
local R = {}
S.Render = R
R.KINDS = {}   -- layer kind -> function(lf, layout, l, c) that builds it (Kinds\*.lua)

local hiddenParent = CreateFrame("Frame")
hiddenParent:Hide()

local DEFAULT_FONT = "Fonts\\FRIZQT__.TTF"
local WHITE = "Interface\\Buttons\\WHITE8X8"

---------------------------------------------------------------------------
-- Small helpers
---------------------------------------------------------------------------
-- "#RRGGBB", "#RRGGBBAA" or {r, g, b, a} (0-1) -> r, g, b, a
local function ParseColor(c, dr, dg, db, da)
    if type(c) == "table" then
        return c[1] or c.r or dr, c[2] or c.g or dg, c[3] or c.b or db, c[4] or c.a or da
    end
    if type(c) == "string" then
        local hex = c:gsub("^#", ""):gsub("^0x", "")
        if #hex == 6 or #hex == 8 then
            local r = tonumber(hex:sub(1, 2), 16)
            local g = tonumber(hex:sub(3, 4), 16)
            local b = tonumber(hex:sub(5, 6), 16)
            local a = #hex == 8 and tonumber(hex:sub(7, 8), 16) or 255
            if r and g and b and a then return r / 255, g / 255, b / 255, a / 255 end
        end
    end
    return dr, dg, db, da
end
R.ParseColor = ParseColor

-- "svg/hp.svg" inside folder "Formalize_MyUI" -> "Interface\AddOns\Formalize_MyUI\svg\hp.svg"
local function AssetPath(layout, file)
    -- Formalize: Export writes pictures into slot files that already exist when the game
    -- starts (Slots\...), so a new export only needs /reload. layout.parts maps each part
    -- name to its slot.
    if type(layout) == "table" and layout.parts and layout.parts[file] then file = layout.parts[file] end
    if file:find("^[Ii]nterface[\\/]") or file:find("^[Ff]onts[\\/]") then
        return (file:gsub("/", "\\"))
    end
    return "Interface\\AddOns\\" .. layout.folder .. "\\" .. file:gsub("/", "\\")
end
R.AssetPath = AssetPath

-- tex: as a texture, which can also turn and blend (a vector object can't). Not every client draws a picture file on a
-- texture: then, or when the file fails there, it is a vector object like all others. Never a coloured box instead.
R.client = { texture = 0, textureFailed = 0 }   -- what this client did (saved for /flz report, Diag.lua)
local function MakeVector(host, layout, file, drawLayer, tex)
    if type(file) ~= "string" or file == "" then return nil end
    if not host.CreateVectorGraphics then
        S.Warn("novg", "This game client can't draw SVG files. Shapes will be shown as plain boxes.")
        return nil
    end
    local vg
    local q = host.FormalizeQ   -- (inside a turned bar: a vector object can't turn, a texture can)
    local path = AssetPath(layout, file)
    local ok, loaded
    if (tex or q) and (R.client.textureFailed < 3 or R.client.texture > R.client.textureFailed) then
        vg = host:CreateTexture(nil, drawLayer or "ARTWORK")
        if vg.SetSVG then
            if vg.SetBlockingLoadsRequested then pcall(vg.SetBlockingLoadsRequested, vg, true) end   -- (there when it is first drawn)
            vg:SetSize(32, 32)   -- (a texture without a size has nothing to draw into)
            ok, loaded = pcall(vg.SetSVG, vg, path)
        end
        if ok and loaded == true then R.client.texture = R.client.texture + 1
        else
            R.client.textureFailed, R.client.answer = R.client.textureFailed + 1, tostring(ok) .. " " .. tostring(loaded)
            vg:Hide()
            vg = nil
        end
    end
    if not vg then
        vg = host:CreateVectorGraphics(nil, drawLayer or "ARTWORK")
        ok, loaded = pcall(vg.SetSVG, vg, path)
    end
    if not ok or loaded == false then
        vg:Hide()
        S.Warn("svg:" .. layout.folder .. file, "Could not load " .. file .. " from " .. layout.folder
            .. ". If you just exported it, restart the game (a /reload is not enough for new files).")
        return nil
    end
    vg.FormalizeSvg = { host = host, layout = layout, file = file, layer = drawLayer }
    if q and vg.SetRotation then pcall(vg.SetRotation, vg, -q * math.pi / 2) end
    if host.FormalizeReveal then R.Reveal.Took(host, vg) end   -- (inside a fill: Kinds/Reveal.lua)
    return vg
end

-- A bar the player turned (Parts.lua): the game only clips upright boxes, so a bar turns in quarters.
-- q quarters clockwise about the middle of a layer of W x H: a box in it, and the way it fills.
function R.TurnBox(q, W, H, x, y, w, h)
    q = (q or 0) % 4
    if q == 0 then return x, y, w, h end
    local dx, dy = x + w / 2 - W / 2, y + h / 2 - H / 2
    for _ = 1, q do dx, dy, w, h = -dy, dx, h, w end
    return W / 2 + dx - w / 2, H / 2 + dy - h / 2, w, h
end
local ROUND = { "RIGHT", "DOWN", "LEFT", "UP" }
function R.TurnDir(q, dir)
    dir = tostring(dir or "RIGHT"):upper()
    for i, d in ipairs(ROUND) do if d == dir then return ROUND[(i - 1 + (q or 0)) % 4 + 1] end end
    return dir
end
R.MakeVector = MakeVector

-- The background a working part draws for itself (a meter, a list, a bar of buttons): there or not, and as solid as the
-- player made all backgrounds (UiTab.lua).
function R.BackArt(lf, there)
    local back = lf.FormalizeBackArt
    if there ~= nil then lf.FormalizeBackGone = not there or nil end
    if back and back.SetAlpha then back:SetAlpha(lf.FormalizeBackGone and 0 or lf.FormalizeBackSolid or 1) end
end

-- A Component's drop shadow and outer glow: one solid picture per step, each with its own opacity, behind its picture.
function R.Soft(lf, layout, l)
    local soft = l.soft
    if type(soft) ~= "table" or type(soft.svg) ~= "string" or type(soft.a) ~= "table" then return end
    local pics = {}
    for k = 1, math.min(32, #soft.a) do
        local pic = MakeVector(lf, layout, soft.svg:format(k), "BACKGROUND")
        if pic then
            if pic.SetDrawLayer then pcall(pic.SetDrawLayer, pic, "BACKGROUND", -8) end
            pic:SetAllPoints(lf)
            pic:SetAlpha(tonumber(soft.a[k]) or 0)
            pics[#pics + 1] = pic
        end
    end
    lf.FormalizeSoft = pics
end

-- A Component drawn in the UI's accent: its pictures are white and take the accent the player chose, or the design's own.
function R.Tint(lf, r, g, b)
    local l = lf.FormalizeLayerDef
    if not (l and l.tint) then return end
    if not r then r, g, b = ParseColor(l.tint, 1, 1, 1) end
    local function color(o) if o and o.SetVertexColor then pcall(o.SetVertexColor, o, r, g, b) end end
    color(lf.FormalizeArt)
    for _, list in ipairs({ lf.FormalizeFrames or {}, lf.FormalizeTurns or {}, lf.FormalizeNine or {}, type(l.soft) == "table" and l.soft.tint and lf.FormalizeSoft or {} }) do
        for _, o in ipairs(list) do color(o) end
    end
end

-- A Component that turns: itself at even steps of its turn, one shown at a time (R.ShowTurn, by Anim.lua).
function R.Turns(lf, layout, l)
    local t = l.turns
    if type(t) ~= "table" or type(t.svg) ~= "string" or not lf.FormalizeArt then return end
    local w, h, side = tonumber(l.w) or 1, tonumber(l.h) or 1, tonumber(t.w) or 1
    if w <= 0 then w = 1 end
    if h <= 0 then h = 1 end
    local pics = { round = tonumber(t.round) or 360, shown = 1 }
    for k = 1, math.min(72, tonumber(t.n) or 0) do
        local pic = MakeVector(lf, layout, t.svg:format(k), "ARTWORK")
        if not pic then return end
        pic:SetAlpha(k == 1 and 1 or 0)
        pics[k] = pic
    end
    if #pics == 0 then return end
    local function place()
        local kw, kh = (lf:GetWidth() or w) / w, (lf:GetHeight() or h) / h
        if issecretvalue and (issecretvalue(kw) or issecretvalue(kh)) then kw, kh = 1, 1 end
        for _, pic in ipairs(pics) do
            pic:ClearAllPoints()
            pic:SetPoint("CENTER", lf, "CENTER", (tonumber(t.x) or 0) * kw, -(tonumber(t.y) or 0) * kh)
            pic:SetSize(math.max(1, side * kw), math.max(1, side * kh))
        end
    end
    place()
    lf:HookScript("OnSizeChanged", place)
    lf.FormalizeArt:Hide()
    lf.FormalizeTurns = pics
end
-- rad: turned so far clockwise.
function R.ShowTurn(lf, rad)
    local pics = lf.FormalizeTurns
    if not pics then return false end
    local share = math.deg(rad) / pics.round
    local k = math.floor((share - math.floor(share)) * #pics + 0.5) % #pics + 1
    if k ~= pics.shown then
        pics[pics.shown]:SetAlpha(0)
        pics[k]:SetAlpha(1)
        pics.shown = k
    end
    return true
end

local function MakeBox(host, color, drawLayer)
    local t = host:CreateTexture(nil, drawLayer or "ARTWORK")
    t:SetColorTexture(ParseColor(color, 0.14, 0.17, 0.21, 0.8))
    return t
end

local function Label(host, text, size)
    local fs = host:CreateFontString(nil, "OVERLAY")
    S.SetFont(fs, DEFAULT_FONT, size or 12, "OUTLINE")
    fs:SetText(text or "")
    return fs
end

---------------------------------------------------------------------------
-- Settings (S.Config, Config.lua) and the style kit (S.Style, Style.lua), used defensively:
-- without them every setting is its default and kit parts fall back to plain colours.
-- (Widgets, meter, names, bars and unit frame toggles use these.)
---------------------------------------------------------------------------
local pendingDefs, pendingListeners = {}, {}

function R.DefineSetting(key, spec)
    if S.Config and S.Config.Define then
        local ok, err = pcall(S.Config.Define, key, spec)
        if not ok then S.Debug("Setting " .. tostring(key) .. ": " .. tostring(err)) end
    else
        pendingDefs[#pendingDefs + 1] = { key, spec }
    end
end

-- While one Component is being updated (Bindings.Update, or R.For), its own choice for a setting comes first (Parts.lua).
function R.For(lf, fn, ...)
    local before = R.scope
    R.scope = lf
    local ok, a, b = pcall(fn, ...)
    R.scope = before
    if not ok then error(a, 0) end
    return a, b
end
local function Own(key)
    local own = R.scope and R.scope.FormalizeOwn
    if own then return own[key] end
end

function R.Setting(key, default)
    local own = Own(key)
    if own ~= nil then return own end
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, key)
        if ok and v ~= nil then return v end
    end
    return default
end

-- Has the player changed this setting (Settings Window, meter menu...)? Until then a layer's own
-- exported value (meter mode, aura style...) wins over the setting's default.
function R.SettingChosen(key)
    if Own(key) ~= nil then return true end
    if S.Config and S.Config.IsSet then
        local ok, set = pcall(S.Config.IsSet, key)
        if ok then return set == true end
    end
    return type(FormalizeDB) == "table" and type(FormalizeDB.chosen) == "table" and FormalizeDB.chosen[key] == true
end

local function MarkChosen(key)
    if type(FormalizeDB) ~= "table" or type(key) ~= "string" or key == "*" then return end
    FormalizeDB.chosen = FormalizeDB.chosen or {}
    FormalizeDB.chosen[key] = true
end
R.MarkChosen = MarkChosen

-- fn(value, key) runs when the setting changes.
function R.OnSetting(key, fn)
    local function wrapped(value, k)
        MarkChosen(k or key)
        fn(value, k or key)
    end
    if S.Config and S.Config.OnChange then
        pcall(S.Config.OnChange, key, wrapped)
    else
        pendingListeners[#pendingListeners + 1] = { key, wrapped }
    end
end

-- Config.lua may load after the file that defines a key: define the rest once everything is loaded.
local cfgWait = CreateFrame("Frame")
cfgWait:RegisterEvent("ADDON_LOADED")
cfgWait:SetScript("OnEvent", function(self)
    if not (S.Config and S.Config.Define) then return end
    self:UnregisterEvent("ADDON_LOADED")
    local defs, listeners = pendingDefs, pendingListeners
    pendingDefs, pendingListeners = {}, {}
    for _, d in ipairs(defs) do R.DefineSetting(d[1], d[2]) end
    for _, d in ipairs(listeners) do
        if S.Config.OnChange then pcall(S.Config.OnChange, d[1], d[2]) end
    end
end)

-- The style kit of a design (or of the design in use), or nil.
function R.Kit(layout)
    local St = S.Style
    if type(St) ~= "table" then return nil end
    if St.Get and type(layout) == "table" then
        for _, k in ipairs({ layout.key or false, layout.designName or false, layout.name or false }) do
            if k then
                local ok, kit = pcall(St.Get, k)
                if ok and type(kit) == "table" then return kit end
            end
        end
    end
    if St.Active then
        local ok, kit = pcall(St.Active)
        if ok and type(kit) == "table" then return kit end
    end
    return nil
end

-- The kit's art for `part` covering `frame` (S.Style.Apply), or nil.
function R.KitPart(frame, part, kit)
    local St = S.Style
    if type(St) ~= "table" or not St.Apply then return nil end
    local ok, art = pcall(St.Apply, frame, part, kit)
    if ok and art then return art end
    return nil
end

function R.KitAccent(kit)
    return ParseColor(type(kit) == "table" and kit.accent or nil, 0.21, 0.65, 0.67, 1)
end

function R.KitTextColor(kit)
    return ParseColor(type(kit) == "table" and kit.text or nil, 0.92, 0.94, 0.96, 1)
end

-- Sets the kit font on a FontString (falls back to `fallback`, then the default font).
function R.KitFont(fs, layout, kit, size, outline, fallback)
    local f = type(kit) == "table" and (kit.fontPath or kit.font) or nil
    if type(f) == "string" and f ~= "" then
        local path = f
        if type(layout) == "table" and layout.folder then path = AssetPath(layout, f) end
        if S.SetFont(fs, path, size, outline or "OUTLINE") then return end
    end
    if not S.SetFont(fs, fallback or DEFAULT_FONT, size, outline or "OUTLINE") then
        S.SetFont(fs, DEFAULT_FONT, size, outline or "OUTLINE")
    end
end

---------------------------------------------------------------------------
-- Unit frame / cast bar / XP toggles (settings unitframes.*, castbar.icon, xp.text), applied live.
-- Layers are faded out (alpha 0) rather than hidden, so nothing fights the code that shows them.
---------------------------------------------------------------------------
R.toggled = {}     -- { lf, key, alpha }
R.ufBars = {}      -- bar widgets of unit sources (their `bg` is the "empty part shown behind")

local function AddToggle(lf, key, l)
    R.toggled[#R.toggled + 1] = { lf = lf, key = key }
    lf.FormalizeToggledOff = R.Setting(key, true) == false or nil
    if lf.FormalizeToggledOff then lf:SetAlpha(0) end
end
-- (used by the layer kinds in Kinds\)
R.DEFAULT_FONT = DEFAULT_FONT
R.WHITE = WHITE
R.MakeBox = MakeBox
R.Label = Label
R.AddToggle = AddToggle

-- A layer's opacity: the design's, what its UI's settings do with it and the toggles below. What the
-- player set for this one part comes on top (Anim.PlaceUser).
function R.LayerAlpha(lf)
    local l = lf.FormalizeLayerDef or {}
    local a = (lf.FormalizeToggledOff or lf.FormalizeEmpty) and 0 or (tonumber(l.alpha) or 1) * (lf.FormalizeUiAlpha or 1)
    if lf.FormalizeAnim then lf.FormalizeAnim.alpha = a end
    if lf.FormalizeUser and S.Parts then S.Parts.Place(lf) else lf:SetAlpha(a) end
end

function R.ApplyToggles()
    for _, t in ipairs(R.toggled) do
        t.lf.FormalizeToggledOff = R.Setting(t.key, true) == false or nil
        R.LayerAlpha(t.lf)
    end
    for _, wd in ipairs(R.ufBars) do R.BackAlpha(wd) end
end
-- The empty part of a bar: the general switch, and how solid the player made this one.
function R.BackAlpha(wd)
    if not (wd.bgArt and wd.bgArt.SetAlpha) then return end
    local own = wd.frame and wd.frame.FormalizeOwn
    local a = own and tonumber(own.back)
    wd.bgArt:SetAlpha(a or (R.Setting("unitframes.emptybehind", true) == false and 0 or 1))
end

-- Bar 1's keys press these buttons while the bar is shown (out of combat only).
-- (Each action bar layer binds its own bar's keys; see ActionBars.lua.)
function R.BindActionKeys(f, on)
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        if lf.FormalizeBind then pcall(lf.FormalizeBind, on and not lf.FormalizeDisabled) end
    end
end

---------------------------------------------------------------------------
-- One layer. ctx: { preview = bool, remap = function(text) -> text for group cells,
--                   castParent = the parent frame, when the whole parent is a cast bar }
---------------------------------------------------------------------------
function R.Layer(layout, parentFrame, p, l, level, unit, ctx)
    ctx = ctx or {}
    local w, h = l.w or p.w or 100, l.h or p.h or 100
    local lf = CreateFrame("Frame", nil, parentFrame)
    lf.FormalizeLayerDef, lf.FormalizeRemap, lf.FormalizeLayout = l, ctx.remap, layout
    lf:SetFrameLevel(level)
    lf:SetPoint("TOPLEFT", parentFrame, "TOPLEFT", l.x or 0, -(l.y or 0))
    lf:SetSize(w, h)
    if l.alpha then lf:SetAlpha(l.alpha) end
    local remap = ctx.remap or function(s) return s end
    local preview = ctx.preview
    if not preview and S.Parts and S.Parts.Quarter then lf.FormalizeQ = S.Parts.Quarter(parentFrame, p, l) end
    ctx.parentDef = ctx.parentDef or p

    R.Soft(lf, layout, l)
    local kind = tostring(l.kind or "shape"):lower()
    local build = R.KINDS[kind]   -- (Kinds\: a file each)
    if build then
        build(lf, layout, l, { unit = unit, preview = preview, ctx = ctx, remap = remap, w = w, h = h })
    elseif kind == "actionbar" and S.ActionBars then
        S.ActionBars.Build(lf, layout, l, preview, ctx)
    elseif kind == "aura" and S.Widgets then
        local au = (type(l.unit) == "string" and l.unit ~= "") and l.unit:lower() or unit or "player"
        if not S.Bindings.IsUnit(remap(au)) then au = unit or "player" end
        S.Widgets.BuildAura(lf, layout, l, remap(au), preview, ctx)
    elseif kind == "questlist" and S.Widgets then
        S.Widgets.BuildQuestList(lf, layout, l, preview, ctx)
    elseif kind == "chat" and S.Widgets then
        S.Widgets.BuildChat(lf, layout, l, preview)
    elseif kind == "chatinput" and S.Widgets then
        S.Widgets.BuildChatInput(lf, layout, l)
    elseif kind == "button" and S.Widgets then
        S.Widgets.BuildButton(lf, layout, l, preview)
    elseif S.Bags and S.Bags.LAYER_KINDS and S.Bags.LAYER_KINDS[kind] then
        -- the one-bag's layers and the bag bar (Bags.lua)
        S.Bags.BuildLayer(lf, layout, l, preview, kind)
    elseif (kind == "micromenu" or kind == "bags") and S.Widgets then
        S.Widgets.BuildMover(lf, layout, l, preview, kind)
    elseif kind == "meter" and S.Meter then
        S.Meter.Build(lf, layout, l, preview, ctx)
    elseif kind == "cooldowns" and S.Cooldowns then
        S.Cooldowns.Build(lf, layout, l, preview, ctx)
    elseif S.Extras and S.Extras.kinds[kind] then   -- the Update 1 roles (Extras*.lua)
        S.Extras.Build(kind, lf, layout, l, preview, ctx, unit)
    elseif kind == "custom" then
        if l.svg then R.KINDS.shape(lf, layout, l) end
        if not preview and S.Sandbox then
            S.Sandbox.Run(lf, l, layout, remap(unit or ""), w, h)
        end
    else -- anything unknown: the picture
        R.KINDS.shape(lf, layout, l)
    end
    -- A layer turned off in the designer (disabled) is built but hidden, and never moves
    -- Blizzard frames (chat, micro menu, bags) or takes key bindings.
    if l.disabled and not preview then lf.FormalizeDisabled = true end
    if l.hidden or lf.FormalizeDisabled then lf:Hide() end
    -- Keyframed animation (Anim.lua): the layer's own and its parent's, played in game.
    if S.FxPlay and not preview and not lf.FormalizeDisabled and not l.hidden then S.FxPlay.Build(lf, layout, l, lf.FormalizeBar, lf.FormalizeBound) end
    if S.Anim and not preview and not lf.FormalizeDisabled and not l.hidden then S.Anim.Attach(lf, parentFrame, p, l, unit and remap(unit) or unit) end
    return lf
end

---------------------------------------------------------------------------
-- Parents
---------------------------------------------------------------------------
-- Where a parent sits on its page before the player moves it: its designed place,
-- or, for a parent outside the page (offscreen), the middle of the page.
-- A point as fractions of a box: LEFT 0, CENTER 0.5, RIGHT 1 across; TOP 0, BOTTOM 1 down.
local function PointFrac(point)
    point = tostring(point or "TOPLEFT")
    local x = point:find("LEFT") and 0 or (point:find("RIGHT") and 1 or 0.5)
    local y = point:find("TOP") and 0 or (point:find("BOTTOM") and 1 or 0.5)
    return x, y
end

-- Where the player's own move of a frame is kept (one per layout of its UI).
function R.OffsetKey(f) return S.UiTab and S.UiTab.OffsetKey(f) or f.FormalizeKey end

-- Where a frame sits (its top left, in its page's pixels) before the player moves it: its anchor
-- (1.9: a point of the screen or of another Widget, plus offsets), else its designed place. Anchored
-- frames keep to their edge or Widget when the UI scale or the screen size changes.
function R.HomeXY(f, s, depth)
    local p = f.FormalizeDef
    local a = p.anchor
    if a and S.UiTab and S.UiTab.Rearranged(p) then a = nil end   -- another layout: its place there
    if type(a) == "table" and (depth or 0) < 8 then
        local root = f.FormalizeRoot or S.root
        local tx, ty = 0, 0
        local tw, th = root.FormalizeW or S.DESIGN_W, root.FormalizeH or S.DESIGN_H
        if a.to then
            for _, t in ipairs(f.FormalizeLayout and f.FormalizeLayout.frames or {}) do
                if t ~= f and t.FormalizeDef and t.FormalizeDef.id == a.to and (t.FormalizeCell == nil or t.FormalizeCell == 1) then   -- (of a group: its first cell)
                    local ts = S.FrameScale(t)
                    local off = FormalizeDB.offsets and FormalizeDB.offsets[R.OffsetKey(t)]
                    tx, ty = R.HomeXY(t, ts, (depth or 0) + 1)
                    tx, ty = tx + (off and off[1] or 0), ty + (off and off[2] or 0)
                    tw, th = (t.FormalizeDef.w or 100) * ts, (t.FormalizeDef.h or 100) * ts
                    break
                end
            end
        end
        local ox, oy = PointFrac(a.point)
        local w, h = (p.w or 100) * s, (p.h or 100) * s
        -- the gap to the anchor follows the size of the whole UI only; a frame made bigger on
        -- its own grows in place from its anchor point
        local g = S.GlobalScale and S.GlobalScale() or 1
        return math.floor(tx + ox * tw + (tonumber(a.x) or 0) * g - ox * w + 0.5),
               math.floor(ty + oy * th + (tonumber(a.y) or 0) * g - oy * h + 0.5)
    end
    if p.offscreen then
        local root = f.FormalizeRoot or S.root
        local pw, ph = root.FormalizeW or S.DESIGN_W, root.FormalizeH or S.DESIGN_H
        return math.floor((pw - (p.w or 100) * s) / 2 + 0.5), math.floor((ph - (p.h or 100) * s) / 2 + 0.5)
    end
    local x0, y0, ps = p.x or 0, p.y or 0, 1
    if S.UiTab then x0, y0, ps = S.UiTab.Place(p) end
    s = s / ps
    local g = S.GlobalScale and S.GlobalScale() or 1
    if s == 1 and g == 1 then return math.floor(x0 + 0.5), math.floor(y0 + 0.5) end
    -- No anchor set: the frame keeps to the part of the page it's in (a corner, an edge or the
    -- middle), so a bigger or smaller UI scale grows and shrinks it from there (U1 3.6).
    local root = f.FormalizeRoot or S.root
    local pw, ph = root.FormalizeW or S.DESIGN_W, root.FormalizeH or S.DESIGN_H
    local w0, h0 = (p.w or 100) * ps, (p.h or 100) * ps
    local ox, oy = R.AutoPoint(x0, y0, w0, h0, pw, ph)
    local ax, ay = (x0 + ox * w0) - ox * pw, (y0 + oy * h0) - oy * ph
    -- (the gap to that point follows the size of the whole UI; the frame's own size grows in place)
    return math.floor(ox * pw + ax * g - ox * w0 * s + 0.5), math.floor(oy * ph + ay * g - oy * h0 * s + 0.5)
end

-- The point (as fractions: 0 left / top, 0.5 middle, 1 right / bottom) a frame without an anchor
-- grows from: the third of the page its middle is in.
function R.AutoPoint(x, y, w, h, pw, ph)
    local cx, cy = (x + w / 2) / pw, (y + h / 2) / ph
    local ox = cx < 1 / 3 and 0 or (cx > 2 / 3 and 1 or 0.5)
    local oy = cy < 1 / 3 and 0 or (cy > 2 / 3 and 1 or 0.5)
    return ox, oy
end

-- The order the layers of a Widget lie in: as designed, but a portrait lies under everything except the backgrounds.
local stacks = setmetatable({}, { __mode = "k" })
function R.Stack(p)
    if stacks[p] then return stacks[p] end
    local layers, order, out = type(p.layers) == "table" and p.layers or {}, {}, {}
    for i = 1, #layers do order[i] = i end
    local backs = S.UiTab and S.UiTab.Backs(p) or {}
    for i, l in ipairs(layers) do
        if tostring(l.kind or ""):lower() == "portrait" then
            local x, y, w, h = tonumber(l.x) or 0, tonumber(l.y) or 0, tonumber(l.w) or 0, tonumber(l.h) or 0
            local to, from
            for k, j in ipairs(order) do
                local o = layers[j]
                if j == i then from = k
                elseif not to and not backs[o] and tostring(o.kind or ""):lower() ~= "portrait" then
                    local ox, oy = tonumber(o.x) or 0, tonumber(o.y) or 0
                    if ox < x + w and x < ox + (tonumber(o.w) or 0) and oy < y + h and y < oy + (tonumber(o.h) or 0) then to = k end
                end
            end
            if to and to < from then table.insert(order, to, table.remove(order, from)) end
        end
    end
    for k, j in ipairs(order) do out[j] = k end
    stacks[p] = out
    return out
end

function R.Position(f)
    local off = FormalizeDB.offsets[R.OffsetKey(f)]
    local s = S.FrameScale(f)
    local hx, hy = R.HomeXY(f, s)
    -- group cells keep their spacing when the frame is scaled
    local ux, uy = 0, 0
    if S.UiTab then ux, uy = S.UiTab.Shift(f) end   -- (the whole UI moved: its own settings)
    local x = hx + ux + (f.FormalizeCellX or 0) * s + (off and off[1] or 0)
    local y = hy + uy + (f.FormalizeCellY or 0) * s + (off and off[2] or 0)
    f:SetScale(s)
    f:ClearAllPoints()
    f:SetPoint("TOPLEFT", f.FormalizeRoot or S.root, "TOPLEFT", x / s, -y / s)
end

-- Blizzard frames a layout replaces are moved into a hidden frame. They keep
-- their events, so they still work and can be brought back. Edit Mode clients
-- (and some classic code) move or re-show frames later, so every hidden frame is
-- watched: if it gets a new parent or is shown again, it is hidden again (at once,
-- or when combat ends for protected frames, which meanwhile get alpha 0).
local hidden = {}   -- frame name -> { frame, original parent, was shown, alpha }
local rehideQueue = {}
R.hidden = hidden

-- The Blizzard frames each parent type replaces, for exports from before Formalize 0.4.0
-- (which have no `hideOthers`). Newer exports list them in `replaces`. (Action bars
-- are replaced per layer: only the Blizzard bars the design really shows.)
local TYPE_REPLACES = {
    ["pet bar"] = { "PetActionBar", "PetActionBarFrame" },
    ["stance bar"] = { "StanceBar", "StanceBarFrame" },
    ["micro menu"] = { "MicroMenuContainer", "MicroMenu", "MicroButtonAndBagsBar" },
    ["cast bar"] = { "PlayerCastingBarFrame", "CastingBarFrame" },
    ["xp bar"] = { "MainStatusTrackingBarContainer", "SecondaryStatusTrackingBarContainer", "StatusTrackingBarManager",
        "MainMenuExpBar", "ReputationWatchBar", "MainMenuBarMaxLevelBar" },
    ["reputation bar"] = { "ReputationWatchBar", "SecondaryStatusTrackingBarContainer" },
    ["mini map"] = { "MinimapBorder", "MinimapBorderTop", "MinimapZoneTextButton", "MinimapCluster.BorderTop",
        "MiniMapWorldMapButton", "MinimapToggleButton", "MinimapZoomIn", "MinimapZoomOut", "GameTimeFrame" },
    ["chat widget"] = { "ChatFrameMenuButton", "ChatFrameChannelButton", "QuickJoinToastButton", "ChatFrame1ButtonFrame" },
    ["quest tracker"] = { "ObjectiveTrackerFrame", "QuestWatchFrame", "WatchFrame" },
    ["buff bar"] = { "BuffFrame" },
    ["debuff bar"] = { "DebuffFrame" },
}
local BAR_REPLACES = {
    [1] = { "MainMenuBar", "MainActionBar", "MainMenuBarArtFrame" }, [2] = { "MultiBarBottomLeft" },
    [3] = { "MultiBarBottomRight" }, [4] = { "MultiBarRight" }, [5] = { "MultiBarLeft" }, [6] = { "MultiBar5" },
    [7] = { "MultiBar6" }, [8] = { "MultiBar7" }, pet = { "PetActionBar", "PetActionBarFrame" },
    stance = { "StanceBar", "StanceBarFrame" },
}

-- The names a parent hides: its `replaces` (newer exports, only when hideOthers is on), or
-- for older exports its `replaces` plus what its type and layers take over.
function R.ReplacesOf(p)
    if p.hideOthers == false or p.skin or p.settings then return {} end
    local list, seen = {}, {}
    local function add(names)
        for _, n in ipairs(names or {}) do
            if type(n) == "string" and not seen[n] then seen[n] = true; list[#list + 1] = n end
        end
    end
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do   -- (experience in any Widget: the game's own bar goes)
        if tostring(l.source or "") == "uf.player.xp" then add(TYPE_REPLACES["xp bar"]) break end
    end
    if type(p.replaces) == "table" then add(p.replaces) elseif type(p.replaces) == "string" then add({ p.replaces }) end
    if p.hideOthers == nil then
        add(TYPE_REPLACES[tostring(p.type or ""):lower()])
        local index = 0
        for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
            local k = tostring(l.kind or ""):lower()
            if k == "actionbar" and S.ActionBars then
                index = index + 1
                add(BAR_REPLACES[S.ActionBars.ResolveBar(l, index)])
            elseif k == "micromenu" then add(TYPE_REPLACES["micro menu"])
            elseif k == "bags" then add({ "BagsBar" })
            elseif k == "chat" then add(TYPE_REPLACES["chat widget"])
            elseif k == "questlist" then add(TYPE_REPLACES["quest tracker"]) end
        end
        if p.group == "raid" then add({ "CompactRaidFrameContainer", "CompactRaidFrameManager" }) end
        if p.group == "party" then add({ "CompactPartyFrame" }) end
    end
    return list
end

local function Resolve(n)
    if S.Widgets then return S.Widgets.Resolve(n) end
    local fr = _G[n]
    return type(fr) == "table" and fr or nil
end

local function IsFrame(fr) return fr.GetObjectType ~= nil and fr.HookScript ~= nil end

-- Hides one Blizzard frame (or texture) the way that is safe for it right now.
local function HideNow(n, h)
    local fr = h[1]
    if n == "ObjectiveTrackerFrame" and S.Widgets and S.Widgets.MuteTracker then
        h.muted = true   -- (stays where it is, invisible: Kinds\QuestList.lua says why)
        S.Widgets.MuteTracker(true)
        return
    end
    if InCombatLockdown() and fr.IsProtected and fr:IsProtected() then
        -- protected frames can't be moved or hidden in combat: make them invisible meanwhile
        pcall(fr.SetAlpha, fr, 0)
        rehideQueue[n] = true
        return
    end
    if fr.GetParent and fr:GetParent() ~= hiddenParent then pcall(fr.SetParent, fr, hiddenParent) end
    if fr.HideBase then pcall(fr.HideBase, fr) else pcall(fr.Hide, fr) end
end

-- (kept in a weak side table: writing keys into Blizzard frames taints them)
local watchedFrames = setmetatable({}, { __mode = "k" })
local function Watch(n, fr)
    if watchedFrames[fr] or not hooksecurefunc then return end
    watchedFrames[fr] = true
    local function again()
        local h = hidden[n]
        if not h or h[1] ~= fr or h.busy then return end
        h.busy = true
        HideNow(n, h)
        h.busy = false
    end
    if IsFrame(fr) then
        fr:HookScript("OnShow", again)
    else
        hooksecurefunc(fr, "Show", again)
    end
    if fr.SetParent then hooksecurefunc(fr, "SetParent", function(_, parent) if parent ~= hiddenParent then again() end end) end
end

function R.HideBlizzard(names)
    if not FormalizeDB.hideBlizzard then return end
    if type(names) == "string" then names = { names } end
    for _, n in ipairs(names) do
        local fr = Resolve(n)
        if hidden[n] then hidden[n].keep = true end   -- (still wanted: see R.BeginHide)
        if not hidden[n] and type(fr) == "table" and fr.Hide and fr.GetParent then
            local okP, parent = pcall(fr.GetParent, fr)
            local okS, shown = pcall(fr.IsShown, fr)
            local okA, alpha = pcall(function() return fr:GetAlpha() end)
            local h = { fr, okP and parent or UIParent, okS and shown, okA and alpha or 1 }
            hidden[n] = h
            if n ~= "ObjectiveTrackerFrame" then Watch(n, fr) end
            h.busy = true
            HideNow(n, h)
            h.busy = false
        end
    end
end

-- S.ApplyActive (0.6.0): instead of giving every frame back and hiding it again (which moves
-- Blizzard frames back and forth on every change), BeginHide marks every hidden frame unwanted,
-- the parents in use mark theirs again (R.HideBlizzard), and EndHide gives back only the frames
-- nothing hides any more.
function R.BeginHide()
    for _, h in pairs(hidden) do h.keep = false end
end

function R.EndHide()
    local gone = {}
    for n, h in pairs(hidden) do
        if h.keep == false then gone[#gone + 1] = n end
    end
    R.RestoreBlizzard(gone)
end

-- names = nil: every hidden frame; else only those names.
function R.RestoreBlizzard(names)
    local list = names
    if not list then
        list = {}
        for n in pairs(hidden) do list[#list + 1] = n end
    end
    for _, n in ipairs(list) do
        local h = hidden[n]
        local fr, parent, wasShown, alpha = h and h[1], h and h[2], h and h[3], h and h[4]
        hidden[n] = nil
        rehideQueue[n] = nil
        if not fr then
            -- (already given back)
        elseif h.muted then
            S.Widgets.MuteTracker(false)
        elseif InCombatLockdown() and fr.IsProtected and fr:IsProtected() then
            pcall(fr.SetAlpha, fr, alpha or 1)
        else
            pcall(fr.SetParent, fr, parent)
            pcall(fr.SetAlpha, fr, alpha or 1)
            if wasShown then
                if fr.ShowBase then pcall(fr.ShowBase, fr) else pcall(fr.Show, fr) end
            end
        end
    end
end

-- Checks every hidden frame again (after login, Edit Mode layout changes, combat).
function R.ReHide()
    if InCombatLockdown() then return end
    for n, h in pairs(hidden) do
        rehideQueue[n] = nil
        local fr = h[1]
        if h.muted then
            HideNow(n, h)
        elseif fr:GetParent() ~= hiddenParent or (fr.GetAlpha and fr:GetAlpha() == 0 and h[4] ~= 0) then
            pcall(fr.SetAlpha, fr, h[4] or 1)
            HideNow(n, h)
        end
    end
end

-- A unit button's clicks: left targets, right opens the unit's menu. The game drops both on such a button unless
-- the player's own click settings list that very click (a plain left click always is), so they go through a small
-- secure button of ours, which it does not hold back; opening the menu ourselves would break its Set Focus and Follow.
local clicks = 0
-- A clickable frame for a unit. The game's own ping piece on it makes the ping key work over the frame, for foes too:
-- it reads the unit from the attribute alone, so such a button must never get a `unit` field of ours (a value the
-- addon wrote makes the game refuse the ping while names are hidden).
function R.UnitButton(name, parent)
    local ok, b = pcall(CreateFrame, "Button", name, parent, "SecureUnitButtonTemplate, PingableUnitFrameTemplate")
    if not ok or not b then ok, b = pcall(CreateFrame, "Button", name, parent, "SecureUnitButtonTemplate") end
    return ok and b or nil
end

-- Your own frame: a ping on the health bar calls out your health, anywhere else it names you, as on the game's own.
-- (Your own id is never hidden, so these two may be ours.)
function R.OwnPing(f)
    if not f.GetTargetInfo then return end
    local function onHealth()
        for _, lf in ipairs(f.FormalizeHealthLayers or {}) do
            if lf:IsVisible() and lf:IsMouseOver() then return true end
        end
        return false
    end
    f.GetAllowRadialWheel = function() return not onHealth() end
    f.GetTargetInfo = function() return { guid = UnitGUID("player"), isPlayerResource = onHealth() } end
end

function R.UnitClicks(f)
    local function through(what)
        clicks = clicks + 1
        local name = "FormalizeUnitClick" .. clicks
        local ok, b = pcall(CreateFrame, "Button", name, f, "SecureActionButtonTemplate")
        if not ok or not b then return nil end
        b:SetAllPoints(f)   -- (the menu opens beside it)
        b:SetAlpha(0)
        b:EnableMouse(false)
        b:RegisterForClicks("AnyUp")
        for i = 0, 5 do b:SetAttribute(i == 0 and "type" or "type" .. i, what) end
        b:SetAttribute("useparent-unit", true)
        b:SetAttribute("useOnKeyDown", false)
        return "/click " .. name
    end
    f:SetAttribute("type1", "target")
    local target, menu = through("target"), through("togglemenu")
    if target then
        f:SetAttribute("*type1", "macro")
        f:SetAttribute("*macrotext1", target)
    end
    if menu then
        f:SetAttribute("*type2", "macro")
        f:SetAttribute("*macrotext2", menu)
    else f:SetAttribute("type2", "togglemenu") end
    f.FormalizeUnitClicks = true
    -- (addons that let the player cast by clicking on frames find ours here)
    ClickCastFrames = ClickCastFrames or {}
    ClickCastFrames[f] = true
end

-- The game's target frame plays the sound of losing a target when it goes away; put aside, it never does.
local lost = CreateFrame("Frame")
local had = false
lost:RegisterEvent("PLAYER_TARGET_CHANGED")
lost:SetScript("OnEvent", function()
    local ok, there = pcall(UnitExists, "target")
    there = ok and not S.Bindings.IsSecret(there) and there == true
    if had and not there and hidden.TargetFrame and PlaySound and SOUNDKIT and SOUNDKIT.INTERFACE_SOUND_LOST_TARGET_UNIT
        and not (IsTargetLoose and IsTargetLoose()) then
        pcall(PlaySound, SOUNDKIT.INTERFACE_SOUND_LOST_TARGET_UNIT, nil, true)
    end
    had = there
end)

-- A parent hides Blizzard frames only while it is in use.
local function ParentInUse(layout, p)
    if p.FormalizeSuppressed or p.FormalizeFaulted then return false end
    local key = layout.key .. "/" .. tostring(p.id or p.name)
    if p.disabled and not S.IsParentOff then return false end
    if p.disabled and S.IsParentOff(key, p) then return false end
    return true
end

-- Hides the Blizzard frames that the layout's shown parents replace.
function R.HideReplaced(layout)
    for _, p in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
        if ParentInUse(layout, p) then
            local names = R.ReplacesOf(p)
            if #names > 0 then pcall(R.HideBlizzard, names) end
        end
    end
end

-- Things a layer does while its parent is in use (move the chat in, take key bindings...).
local function Activate(f, on)
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        if lf.FormalizeActivate then
            local ok, err = pcall(lf.FormalizeActivate, on and not lf.FormalizeDisabled)
            if not ok then S.Debug("Layer activation failed: " .. tostring(err)) end
        end
    end
end

local function TurnOff(f)
    f.FormalizeOn = false
    if f.FormalizeSkin then
        if S.Skins then S.Skins.Disable(f) end
        Activate(f, false)
        return
    end
    if f.FormalizeMover then f.FormalizeMover:Hide() end
    if f.FormalizeWatched and UnregisterUnitWatch then UnregisterUnitWatch(f) end
    f:Hide()
    if f.FormalizeHasActionBar then R.BindActionKeys(f, false) end
    if f.FormalizeHasMinimap and R.minimapOwner and R.minimapOwner:GetParent() == f then R.RestoreMinimap() end
    Activate(f, false)
end

-- Hides a layout that is no longer in use. Its frames are kept (the game can't
-- delete frames); turning it on again shows them.
function R.HideLayout(layout)
    for _, f in ipairs(layout.frames or {}) do TurnOff(f) end
    for _, c in ipairs(layout.groupContainers or {}) do
        if UnregisterStateDriver then pcall(UnregisterStateDriver, c, "visibility") end
        c:Hide()
    end
end

function R.ShowLayout(layout)
    for _, f in ipairs(layout.frames or {}) do
        local def = f.FormalizeDef
        if f.FormalizeSkin then
            if def.FormalizeSuppressed or def.FormalizeFaulted or S.FrameHidden(f) then
                TurnOff(f)
            else
                if S.Skins then S.Skins.Enable(f) end
                Activate(f, true)
            end
        elseif def.FormalizeSuppressed or def.FormalizeFaulted or f.FormalizeSettings or S.FrameHidden(f) then
            if f.FormalizeSettings and not def.FormalizeSuppressed and f:IsShown() then
                R.Position(f)   -- an open settings window stays open
            else
                TurnOff(f)
            end
        else
            f.FormalizeOn = true
            R.Position(f)
            if f.FormalizeWatched and RegisterUnitWatch then
                RegisterUnitWatch(f)
            else
                f:Show()
            end
            if f.FormalizeHasActionBar then R.BindActionKeys(f, true) end
            if f.FormalizeShowWhen then R.ApplyShowWhen(f) end
            if f.FormalizeHasMinimap then
                for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
                    if lf.FormalizeMinimap and not lf.FormalizeDisabled then R.PlaceMinimap(lf, lf.FormalizeMinimap, lf.FormalizeMinimapLayout) end
                end
            end
            Activate(f, true)
        end
    end
    R.ApplyGroupDrivers(layout)
end

---------------------------------------------------------------------------
-- Parent visibility conditions (`showWhen` = always / target / combat / group) for plain,
-- non-secure parents. A "Threat Meter" parent follows the setting threat.show (always /
-- target) instead. target = the player has a target it can attack (UnitCanAttack).
---------------------------------------------------------------------------
R.conditional = {}   -- parent frames with a condition
local inCombat = false

function R.ShowWhenOf(p)
    if type(p) ~= "table" then return "always" end
    if tostring(p.type or ""):lower() == "threat meter" then
        if S.ThreatMeter and S.ThreatMeter.Stays(p) then return "always" end
        local s = tostring(R.Setting("threat.show", "target")):lower()
        return s == "always" and "always" or "target"
    end
    local when = type(p.showWhen) == "string" and p.showWhen:lower() or "always"
    if when ~= "target" and when ~= "combat" and when ~= "group" and when ~= "content" then when = "always" end
    return when
end

local function ConditionMet(when)
    if when == "target" then
        if not (UnitExists and UnitExists("target")) then return false end
        if not UnitCanAttack then return true end
        local ok, can = pcall(UnitCanAttack, "player", "target")
        if not ok then return true end
        if S.Bindings and S.Bindings.IsSecret(can) then return true end
        return can == true or can == 1
    elseif when == "combat" then
        return inCombat or (InCombatLockdown and InCombatLockdown()) or (UnitAffectingCombat and UnitAffectingCombat("player")) == true
    elseif when == "group" then
        return (IsInGroup and IsInGroup()) == true or (IsInRaid and IsInRaid()) == true
    end
    return true
end
R.ConditionMet = ConditionMet

function R.ApplyShowWhen(f)
    if not f.FormalizeShowWhen or not f.FormalizeOn or f.FormalizeWatched then return end
    if InCombatLockdown() and f.IsProtected and f:IsProtected() then return end
    local when = R.ShowWhenOf(f.FormalizeDef)
    local want
    if S.unlocked then want = true elseif when == "content" then want = not S.Idle or S.Idle.Busy(f) else want = ConditionMet(when) end
    if want and not f:IsShown() then f:Show() elseif not want and f:IsShown() then f:Hide() end
end

function R.ApplyAllShowWhen()
    for _, f in ipairs(R.conditional) do R.ApplyShowWhen(f) end
end

local condEvents = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_TARGET_CHANGED", "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "GROUP_ROSTER_UPDATE",
                     "PLAYER_ENTERING_WORLD", "UNIT_FACTION", "UNIT_FLAGS" }) do
    pcall(condEvents.RegisterEvent, condEvents, e)
end
condEvents:SetScript("OnEvent", function(_, event, unit)
    if event == "PLAYER_REGEN_DISABLED" then inCombat = true
    elseif event == "PLAYER_REGEN_ENABLED" then inCombat = false end
    if (event == "UNIT_FACTION" or event == "UNIT_FLAGS") and unit ~= "target" then return end
    if #R.conditional > 0 then R.ApplyAllShowWhen() end
end)

---------------------------------------------------------------------------
-- Party and raid frames. Each group parent's cells live in a container whose
-- visibility a secure state driver sets, so it switches in combat too:
--   Raid Frames, when = "raid":   shown in a raid
--   Raid Frames, when = "always": shown in a raid; in a party a second set of cells
--                                 (player, party1-4) drawn like the raid cells is shown
--   Party Frames: hidden in a raid when the design has Raid Frames in use, and also in a
--                 party when those Raid Frames have when = "always"
---------------------------------------------------------------------------
-- (Who is there is asked by unit: the game's own "in a group" condition stands still during a fight, so a group
-- joined, or a party turned raid, in a fight would only show when it ends.)
local IN_RAID, IN_PARTY = "[@raid1,exists][group:raid]", "[@party1,exists][group:party]"
local function InUseFrames(layout, p)
    for _, f in ipairs(layout.frames or {}) do
        if f.FormalizeDef == p and f.FormalizeOn then return true end
    end
    return false
end

function R.GroupDriver(layout, c)
    local p = c.FormalizeGroupDef
    if c.FormalizeMode == "raid" then return IN_RAID .. " show; hide" end
    if c.FormalizeMode == "partyAsRaid" then
        if R.RaidWhen(p) ~= "always" then return "hide" end
        return IN_RAID .. " hide; " .. IN_PARTY .. " show; hide"
    end
    if c.FormalizeMode == "partySelf" then   -- you, above the others (a setting of the UI)
        if not (S.UiTab and S.UiTab.PartySelf(layout)) then return "hide" end
        for _, other in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
            if tostring(other.group or ""):lower() == "raid" and InUseFrames(layout, other) and R.RaidWhen(other) == "always" then return "hide" end
        end
        return IN_RAID .. " hide; " .. IN_PARTY .. " show; hide"
    end
    -- party frames: look for raid frames in use in the same design
    for _, other in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
        if other ~= p and tostring(other.group or ""):lower() == "raid" and InUseFrames(layout, other) then
            if R.RaidWhen(other) == "always" then return IN_RAID .. IN_PARTY .. " hide; show" end
            return IN_RAID .. " hide; show"
        end
    end
    return nil
end

function R.ApplyGroupDrivers(layout)
    if InCombatLockdown() then return end
    for _, c in ipairs(layout.groupContainers or {}) do
        local driver = R.GroupDriver(layout, c)
        c.FormalizeDriver = driver
        if UnregisterStateDriver then pcall(UnregisterStateDriver, c, "visibility") end
        if S.unlocked then
            -- unlocked: raid and party cells can be moved; the party copy of raid cells stays hidden
            c:SetShown(c.FormalizeMode ~= "partyAsRaid" and (c.FormalizeMode ~= "partySelf" or (S.UiTab and S.UiTab.PartySelf(layout)) == true))
        elseif driver and RegisterStateDriver then
            pcall(RegisterStateDriver, c, "visibility", driver)
        else
            c:Show()
        end
    end
end

-- Group parents (party, raid, boss, arena) get one cell per unit; the cell
-- replaces the unit in every id ("uf.party1.health" -> "uf.party3.health").
-- `as` puts another unit in a raid cell (the party version of raid frames).
local function CellRemap(group, i, as)
    if group == "party" then
        local u = as or ("party" .. i)
        return function(s) return (s:gsub("party%d+", u)) end, u
    elseif group == "raid" then
        local u = as or ("raid" .. i)
        return function(s) return (s:gsub("uf%.raid%d*%.", "uf." .. u .. "."):gsub("^raid%d*$", u)) end, u
    elseif group == "boss" then
        return function(s) return (s:gsub("boss%d+", "boss" .. i)) end, "boss" .. i
    elseif group == "arena" then
        return function(s) return (s:gsub("arena%d+", "arena" .. i)) end, "arena" .. i
    end
    return nil, nil
end

-- The sections of a Settings Window that include this parent (see Settings.lua).
local TYPE_SECTIONS = {
    ["pet bar"] = "settings.bars.pet.bar", ["stance bar"] = "settings.bars.stance.bar",
    ["micro menu"] = "settings.bars.micro.menu", ["bag bar"] = "settings.bars.bag.bar", bags = "settings.widgets.bags",
    ["chat widget"] = "settings.widgets.chat", ["quest tracker"] = "settings.widgets.quest.tracker",
    ["damage meter"] = "settings.widgets.damage.meter", ["healing meter"] = "settings.widgets.healing.meter",
    ["threat meter"] = "settings.widgets.threat.meter", ["buff bar"] = "settings.bars.buff.bars",
    ["debuff bar"] = "settings.bars.debuff.bars", ["mini map"] = "settings.maps.mini.map",
    ["action bars"] = "settings.bars.action.bars", ["cast bar"] = "settings.bars.cast.bar",
    ["xp bar"] = "settings.bars.xp.bar", ["reputation bar"] = "settings.bars.reputation.bar",
}
local METER_SECTIONS = { healing = "settings.widgets.healing.meter", hps = "settings.widgets.healing.meter",
    threat = "settings.widgets.threat.meter" }

local function SectionsFor(p)
    local list, seen = {}, {}
    local function add(id) if id and not seen[id] then seen[id] = true; list[#list + 1] = id end end
    local unit = type(p.unit) == "string" and p.unit or nil
    local map = {
        player = "settings.unit.frames.player.frame", target = "settings.unit.frames.target.frame",
        targettarget = "settings.unit.frames.target.of.target", focus = "settings.unit.frames.focus.frame",
        focustarget = "settings.unit.frames.focus.target", pet = "settings.unit.frames.pet.frame",
    }
    local groups = {
        party = "settings.unit.frames.party.frames", raid = "settings.unit.frames.raid.frames",
        boss = "settings.unit.frames.boss.frames", arena = "settings.unit.frames.arena.frames",
    }
    if p.group and groups[p.group] then add(groups[p.group])
    elseif unit and map[unit] then add(map[unit]) end
    if p.skin then add("settings.windows.skins") end
    add(TYPE_SECTIONS[tostring(p.type or ""):lower()])
    local barIndex = 0
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        local k = tostring(l.kind or ""):lower()
        if k == "actionbar" then
            barIndex = barIndex + 1
            local bar = S.ActionBars and S.ActionBars.ResolveBar(l, barIndex) or 1
            if bar == "pet" then add("settings.bars.pet.bar")
            elseif bar == "stance" then add("settings.bars.stance.bar")
            else add("settings.bars.action.bars") end
        end
        if k == "minimap" or k == "map" then add("settings.maps.mini.map") end
        if k == "custom" then add("settings.widgets.custom.elements") end
        if k == "micromenu" then add("settings.bars.micro.menu") end
        if k == "bags" then add("settings.bars.bag.bar"); add("settings.widgets.bags") end
        if k == "chat" or k == "chatinput" then add("settings.widgets.chat") end
        if k == "questlist" then add("settings.widgets.quest.tracker") end
        if k == "meter" then add(METER_SECTIONS[tostring(l.mode or ""):lower()] or "settings.widgets.damage.meter") end
        if k == "aura" and S.Widgets then
            add(S.Widgets.AuraFilter(l, p.type) == "HARMFUL" and "settings.bars.debuff.bars" or "settings.bars.buff.bars")
        end
        if k == "bar" and type(l.source) == "string" then
            if l.source:match("%.cast$") then add("settings.bars.cast.bar") end
            if l.source:match("%.xp$") or l.source:match("%.xp%.rested$") then add("settings.bars.xp.bar") end
            if l.source:match("%.reputation$") then add("settings.bars.reputation.bar") end
        end
    end
    return list
end
R.SectionsFor = SectionsFor

-- A parent that is only a cast bar (cast bars, pictures, texts, cast icons) is hidden
-- as a whole while its unit isn't casting, so it is a plain frame, not a unit button.
local function IsCastParent(p)
    if p.settings then return false end
    local cast = false
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        local k = tostring(l.kind or "shape"):lower()
        if k == "bar" then
            if type(l.source) == "string" and l.source:match("%.cast$") then cast = true else return false end
        elseif k ~= "shape" and k ~= "text" and k ~= "casticon" then
            return false
        end
    end
    return cast
end
R.IsCastParent = IsCastParent

-- A parent outside the page may have a layer named "close": a button over it closes the parent.
local function AddCloseButton(f, p)
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        if tostring(l.name or l.id or ""):lower():find("close", 1, true) then
            local close = CreateFrame("Button", nil, f)
            close:SetPoint("TOPLEFT", f, "TOPLEFT", l.x or 0, -(l.y or 0))
            close:SetSize(l.w or 24, l.h or 24)
            close:SetFrameLevel(f.FormalizeTopLevel or (f:GetFrameLevel() + 40))
            local hl = close:CreateTexture(nil, "HIGHLIGHT")
            hl:SetAllPoints()
            hl:SetColorTexture(1, 1, 1, 0.15)
            close:SetScript("OnClick", function() S.SetOpened(f.FormalizeKey, false) end)
            return
        end
    end
end

-- Draw order (0.8): parents with `stack = n` lie above every parent without it (0 = the bottom),
-- and a higher n lies above a lower one, with no upper limit.
-- Each stack number gets a band of frame levels as tall as its tallest parent needs (12 per
-- layer, see BuildOne), counted over every registered design, so it works across designs.
local stackCache
function R.StackLevel(p)
    local n = tonumber(p and p.stack)
    if not n or n < 1 then return nil end
    n = math.floor(n)
    if not stackCache or stackCache.count ~= #S.layouts then
        local plainTop, spans = 0, {}
        for _, layout in ipairs(S.layouts) do
            for _, q in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
                local span = (type(q.layers) == "table" and #q.layers or 0) * 12 + 60
                local k = tonumber(q.stack)
                if k and k >= 1 then
                    k = math.floor(k)
                    spans[k] = math.max(spans[k] or 0, span)
                else
                    plainTop = math.max(plainTop, span)
                end
            end
        end
        local keys = {}
        for k in pairs(spans) do keys[#keys + 1] = k end
        table.sort(keys)   -- the lowest number first, so the highest ends on top
        local levels, level = {}, 20 + plainTop
        for _, k in ipairs(keys) do
            levels[k] = level
            level = level + spans[k]
        end
        if level > 9900 then
            S.Debug("Stacked parents need frame levels up to " .. level .. "; the game allows 10000.")
        end
        stackCache = { count = #S.layouts, levels = levels }
    end
    local level = stackCache.levels[n]
    if level and level > 9000 then level = 9000 end
    return level
end

-- When Raid Frames show: the setting raid.when once the player has chosen it, else the design's `when`.
function R.RaidWhen(p)
    if S.Config and S.Config.IsSet and S.Config.Get then
        local ok, set = pcall(S.Config.IsSet, "raid.when")
        if ok and set then return tostring(S.Config.Get("raid.when") or "raid"):lower() end
    end
    return tostring(p and p.when or "raid"):lower()
end

-- A Component that fails. Only it is switched off, unless it is a working part (bar, action
-- bar, auras, map, chat, bags...) of a Widget that replaces Blizzard frames: then the whole
-- Widget is switched off, so Blizzard's own frames come back until it works again.
local WORKING = { bar = true, actionbar = true, aura = true, minimap = true, map = true, chat = true, chatinput = true,
    micromenu = true, bags = true, bagitems = true, cooldowns = true, questlist = true, casticon = true, meter = true }
function R.FaultLayer(layout, p, l, what, err, retry, chain)
    local element = { path = tostring(layout.name) .. " > " .. tostring(p.name or p.id) .. " > " .. tostring(l and (l.name or l.id)),
        id = l and l.fzid }
    local kind = tostring(l and l.kind or ""):lower()
    local okR, names = pcall(R.ReplacesOf, p)
    local whole = WORKING[kind] and okR and type(names) == "table" and #names > 0
    local id = (l and l.fzid) or (layout.key .. "/" .. tostring(p.id or p.name) .. "/" .. tostring(l and (l.id or l.name)))
    if whole then
        p.FormalizeFaulted = true
        S.Fault(id, what .. " (Blizzard's own frames are shown instead)", err, function()
            retry()
            p.FormalizeFaulted = nil
            if S.built then S.ApplyActive(true) end
        end, chain, element)
        if S.built then S.ApplyActive(true) end
    else
        S.Fault(id, what, err, retry, chain, element)
    end
end

local function BuildOne(layout, p, index, unit, cell, cellX, cellY, remap, holder)
    local key = layout.key .. "/" .. tostring(p.id or p.name or index)
    local root = S.RootFor(layout)
    local castParent = IsCastParent(p)
    local skin = type(p.skin) == "table"
    -- A game window has its own close button, which works and takes the design's look (Style.lua Y.SkinClose):
    -- the one drawn in the design is only there to look at in the Designer, so it is never made.
    if skin and type(p.layers) == "table" and not p.FormalizeNoClose then
        p.FormalizeNoClose = true
        local rest = {}
        for _, l in ipairs(p.layers) do
            local n = tostring(l.id or l.name or ""):lower()
            if not (n:find("^close") or l.action == "close") then rest[#rest + 1] = l end
        end
        p.layers = rest
    end
    -- Unit frames are clickable: left-click targets the unit, right-click opens its menu.
    local f
    if unit and p.click ~= false and not castParent and not skin then
        local btn = R.UnitButton(nil, holder or root)
        if btn then
            f = btn
            if unit == "player" then R.OwnPing(f) end
            R.UnitClicks(f)
            -- Release only: SecureUnitButton_OnClick runs its action on EVERY click it gets (it has
            -- no ActionButtonUseKeyDown logic), so "AnyDown" too would target twice and open and
            -- close the menu again. (This is what Blizzard's own unit frames register.)
            f:RegisterForClicks("AnyUp")
        end
    end
    f = f or CreateFrame("Frame", nil, holder or root)
    f.FormalizeDef, f.FormalizeKey, f.FormalizeLayout, f.FormalizeRoot = p, key, layout, root
    f.FormalizeCastParent = castParent
    f.FormalizeSkin = skin or nil
    f.FormalizeCell, f.FormalizeCellX, f.FormalizeCellY = cell, cellX, cellY
    f.FormalizeSections = SectionsFor(p)
    if R.ShowWhenOf(p) ~= "always" or tostring(p.type or ""):lower() == "threat meter" then
        f.FormalizeShowWhen = true
        R.conditional[#R.conditional + 1] = f
    end
    f.FormalizeLayerFrames = {}
    pcall(f.SetFrameStrata, f, p.strata or ((p.settings or p.offscreen) and not skin and "HIGH") or "MEDIUM")
    f:SetSize(p.w or 100, p.h or 100)
    f:SetMovable(true)
    f:SetClampedToScreen(true)
    if p.alpha then f:SetAlpha(p.alpha) end
    R.Position(f)
    -- draw order (parent field `stack`, 1 = on top of everything else)
    local stackLevel = R.StackLevel(p)
    if stackLevel then
        pcall(f.SetFrameLevel, f, stackLevel)
        f.FormalizeStack = math.floor(tonumber(p.stack))
    end

    local layers = type(p.layers) == "table" and p.layers or {}
    local base = f:GetFrameLevel()
    local barIndex = 0
    -- Each layer may use up to 10 frame levels (bar slices, heal, shields, outline),
    -- so space them 12 apart: a later layer always draws above an earlier one.
    for i, l in ipairs(layers) do
        local kind = tostring(l.kind or ""):lower()
        if kind == "actionbar" then barIndex = barIndex + 1 end
        local ctx = { remap = remap, castParent = castParent and f or nil, barIndex = barIndex, parentType = p.type }
        local at = R.Stack(p)[i]
        local function build()
            S.building = { layout = layout, p = p, l = l }   -- (bindings made now know their element)
            local ok, lfOrErr = pcall(R.Layer, layout, f, p, l, base + at * 12, unit, ctx)
            S.building = nil
            if not ok then return false, lfOrErr end
            f.FormalizeLayerFrames[#f.FormalizeLayerFrames + 1] = lfOrErr
            if kind == "actionbar" then f.FormalizeHasActionBar = true end
            if kind == "bar" and S.Parts and S.Parts.Kind(l) == "bar.health" then
                f.FormalizeHealthLayers = f.FormalizeHealthLayers or {}
                f.FormalizeHealthLayers[#f.FormalizeHealthLayers + 1] = lfOrErr
            end
            if kind == "minimap" or kind == "map" then f.FormalizeHasMinimap = true end
            return true
        end
        local ok, err = build()
        if not ok then
            R.FaultLayer(layout, p, l, "Component '" .. tostring(l.name or l.id or i) .. "' in '" .. tostring(p.name or p.id) .. "'",
                err, function() local again, e = build(); if not again then error(e, 0) end end)
        end
    end
    f.FormalizeTopLevel = base + #layers * 12 + 12
    -- designed controls (toggles, sliders, tabs, scroll areas...) work in any parent
    if S.Controls and S.Controls.HasControls and S.Controls.HasControls(p) then
        local ok, err = pcall(S.Controls.Attach, f, layout, p)
        if not ok then S.Warn("controls:" .. key, "Could not set up the controls of '" .. tostring(p.name or p.id)
            .. "': " .. tostring(err)) end
    end

    -- (a window skin keeps the Blizzard window's own close button)
    if p.offscreen and not p.settings and not skin then
        pcall(AddCloseButton, f, p)
        f:EnableMouse(true)
        f:RegisterForDrag("LeftButton")
        f:SetScript("OnDragStart", function() if not InCombatLockdown() then f:StartMoving() end end)
        f:SetScript("OnDragStop", function() f:StopMovingOrSizing() end)
    end
    if unit and not skin then
        f:SetAttribute("unit", unit)
        -- (a cast bar parent shows itself while its unit casts, so it isn't watched)
        if unit ~= "player" and RegisterUnitWatch and not castParent then
            RegisterUnitWatch(f)
            f.FormalizeWatched = true
        end
    end
    if p.settings and S.Settings then
        f.FormalizeSettings = true
        f:Hide()
        local ok, err = pcall(S.Settings.Attach, f, layout, p)
        if not ok then S.Warn("settings:" .. key, "Could not build the settings window: " .. tostring(err)) end
    end
    layout.frames = layout.frames or {}
    layout.frames[#layout.frames + 1] = f
    f.FormalizeUnit = unit
    if R.AfterParent then pcall(R.AfterParent, f) end   -- UnitExtras.lua: built-in cast icons
    f:Hide()
    return f
end

-- A container for a party or raid parent's cells (see R.GroupDriver).
local function GroupContainer(layout, p, mode)
    local c = CreateFrame("Frame", nil, S.RootFor(layout))
    c:SetAllPoints(S.RootFor(layout))
    c.FormalizeGroupDef, c.FormalizeMode = p, mode
    layout.groupContainers = layout.groupContainers or {}
    layout.groupContainers[#layout.groupContainers + 1] = c
    return c
end

function R.Parent(layout, p, index)
    local unit = type(p.unit) == "string" and p.unit:lower() or nil
    if unit == "" then unit = nil end
    if unit and not S.Bindings.IsUnit(unit) then
        S.ReportMissing("The unit '" .. unit .. "' (of '" .. tostring(p.name or p.id) .. "')",
            { path = tostring(layout.name) .. " > " .. tostring(p.name or p.id), id = p.fzid })
        unit = nil
    end
    local group = type(p.group) == "string" and p.group:lower() or nil
    local count = tonumber(p.count) or 0
    if group and count > 0 then
        local gap, column = 4, math.max(1, math.min(40, math.floor(tonumber(p.column) or 5)))
        local holder
        if group == "raid" then holder = GroupContainer(layout, p, "raid")
        elseif group == "party" then holder = GroupContainer(layout, p, "party") end
        for i = 1, count do
            local remap, cellUnit = CellRemap(group, i)
            if remap then
                local col, row = 0, i - 1
                if group == "raid" then col, row = math.floor((i - 1) / column), (i - 1) % column end
                BuildOne(layout, p, index, cellUnit, i, col * ((p.w or 100) + gap), row * ((p.h or 100) + gap), remap, holder)
            end
        end
        -- You, as the first member (a setting of the UI; the others move down: NativeGroup.lua)
        if group == "party" and S.UiTab and type(layout.ui) == "table" then
            local remap, cellUnit = CellRemap("party", count + 1, "player")
            local f = BuildOne(layout, p, index, cellUnit, count + 1, 0, 0, remap, GroupContainer(layout, p, "partySelf"))
            f.FormalizePartyCell = true
        end
        -- Raid frames that are also used in a party: the player and party1-4 in the first column.
        -- (Always built: the setting raid.when may turn them on later; R.GroupDriver hides them.)
        if group == "raid" then
            local partyHolder = GroupContainer(layout, p, "partyAsRaid")
            for i = 1, math.min(5, count) do
                local as = i == 1 and "player" or ("party" .. (i - 1))
                local remap, cellUnit = CellRemap("raid", i, as)
                local f = BuildOne(layout, p, index, cellUnit, i, 0, (i - 1) * ((p.h or 100) + gap), remap, partyHolder)
                f.FormalizePartyCell = true
            end
        end
        return
    end
    BuildOne(layout, p, index, unit, nil, 0, 0, nil)
end

function R.Layout(layout)
    if type(layout.parents) ~= "table" then
        S.Warn("noparents:" .. layout.folder, "'" .. layout.name .. "' has no parents.")
        return
    end
    for i, p in ipairs(layout.parents) do
        local ok, err = pcall(R.Parent, layout, p, i)
        if not ok then
            -- Switched off as a whole, so the Blizzard frames it replaces stay (see ParentInUse).
            p.FormalizeFaulted = true
            S.Fault(p.fzid or (layout.key .. "/" .. tostring(p.id or i)),
                "'" .. tostring(p.name or p.id or i) .. "' in '" .. tostring(layout.name) .. "'", err, function()
                    R.Parent(layout, p, i)
                    p.FormalizeFaulted = nil
                    S.ApplyActive(true)
                end, nil, { path = tostring(layout.name) .. " > " .. tostring(p.name or p.id or i), id = p.fzid })
        end
    end
end

---------------------------------------------------------------------------
-- Previews (the conflict window's thumbnails): a parent drawn without secure
-- frames, bindings or custom code, scaled to fit `maxW` x `maxH`.
---------------------------------------------------------------------------
local previews = {}
function R.Preview(layout, p, holder, maxW, maxH)
    local key = layout.key .. "/" .. tostring(p.id or p.name)
    local box = previews[key]
    if not box then
        box = CreateFrame("Frame", nil, holder)
        box:SetSize(p.w or 100, p.h or 100)
        local remap = p.group and CellRemap(p.group, 1) or nil
        for i, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
            local ok, err = pcall(R.Layer, layout, box, p, l, box:GetFrameLevel() + i * 12, p.unit,
                { preview = true, remap = remap })
            if not ok then S.Debug("Preview of '" .. tostring(l.name) .. "' failed: " .. tostring(err)) end
        end
        previews[key] = box
    end
    box:SetParent(holder)
    local s = math.min(maxW / (p.w or 100), maxH / (p.h or 100))
    if s <= 0 then s = 1 end
    box:SetScale(s)
    box:ClearAllPoints()
    box:SetPoint("CENTER", holder, "CENTER", 0, 0)
    box:SetFrameLevel(holder:GetFrameLevel() + 1)
    box:Show()
    return box
end

function R.HidePreviews()
    for _, box in pairs(previews) do box:Hide() end
end

---------------------------------------------------------------------------
-- Moving frames: /formalize unlock and /formalize lock
---------------------------------------------------------------------------
local function SaveOffset(f)
    local root = f.FormalizeRoot or S.root
    local s = f:GetEffectiveScale() / root:GetEffectiveScale()
    local left, top, rl, rt = f:GetLeft(), f:GetTop(), root:GetLeft(), root:GetTop()
    local hx, hy = R.HomeXY(f, S.FrameScale(f))
    if left and top and rl and rt then
        local ux, uy = 0, 0
        if S.UiTab then ux, uy = S.UiTab.Shift(f) end
        R.SetOffset(f, math.floor(left * s - rl - hx - ux - (f.FormalizeCellX or 0) * s + 0.5),
            math.floor(rt - top * s - hy - uy - (f.FormalizeCellY or 0) * s + 0.5))
    end
    pcall(f.SetUserPlaced, f, false)
end
-- How far a frame is moved from its place in the design (in the layout in use); nil = back.
function R.SetOffset(f, x, y)
    FormalizeDB.offsets = FormalizeDB.offsets or {}
    FormalizeDB.offsets[R.OffsetKey(f)] = x and ((x ~= 0 or y ~= 0) and { x, y }) or nil
    R.Position(f)
    -- group cells share one offset, and anchored frames follow what they hang on: place them all again
    for _, other in ipairs(f.FormalizeLayout and f.FormalizeLayout.frames or {}) do
        if other.FormalizeKey == f.FormalizeKey or type(other.FormalizeDef and other.FormalizeDef.anchor) == "table" then R.Position(other) end
    end
end

local function GetMover(f)
    if f.FormalizeMover then return f.FormalizeMover end
    local m = CreateFrame("Frame", nil, f)
    m:SetAllPoints(f)
    m:SetFrameLevel(f.FormalizeTopLevel or (f:GetFrameLevel() + 20))
    local t = m:CreateTexture(nil, "OVERLAY")
    t:SetAllPoints()
    t:SetColorTexture(0.21, 0.65, 0.67, 0.35)
    local fs = m:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
    fs:SetPoint("CENTER")
    fs:SetText((f.FormalizeDef.name or f.FormalizeDef.id or "Frame") .. (f.FormalizeCell and (" " .. f.FormalizeCell) or ""))
    m:EnableMouse(true)
    m:RegisterForDrag("LeftButton")
    m:SetScript("OnDragStart", function()
        if not InCombatLockdown() then f:StartMoving() end
    end)
    m:SetScript("OnDragStop", function()
        f:StopMovingOrSizing()
        if not InCombatLockdown() then SaveOffset(f) end
    end)
    -- right-click: the frame's menu (settings, move lock, adjust its look, reset; FrameMenu.lua)
    m:SetScript("OnMouseUp", function(_, button)
        if button ~= "RightButton" then return end
        if S.FrameMenu then S.FrameMenu.Open(f, m) elseif S.Adjust then S.Adjust.Toggle(f) end
    end)
    f.FormalizeMover = m
    return m
end

function R.SetUnlocked(on, quiet)
    if InCombatLockdown() then
        S.Print("You can't move frames in combat.")
        return
    end
    if #S.parents == 0 then
        S.Print("There is nothing to move yet.")
        return
    end
    -- set first: cast bars stay visible while unlocked (Bindings.ShowCast)
    S.unlocked = on
    for _, f in ipairs(S.parents) do
        if on then
            -- Show frames for missing units (no target etc.) so they can be moved too.
            if f.FormalizeWatched and UnregisterUnitWatch then UnregisterUnitWatch(f) end
            f:Show()
            local questLocked = S.QuestMenu and S.QuestMenu.LocksFrame and S.QuestMenu.LocksFrame(f)
            if f.FormalizeDef.movable ~= false and not questLocked then GetMover(f):Show() end   -- "Movable in game" off: stays put
        else
            if f.FormalizeMover then f.FormalizeMover:Hide() end
            if f.FormalizeWatched and RegisterUnitWatch then RegisterUnitWatch(f) end
        end
    end
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then R.ApplyGroupDrivers(layout) end
    end
    if not on then pcall(S.Bindings.RefreshAll) end   -- idle cast bars hide again
    pcall(R.ApplyAllShowWhen)                         -- parents with a show condition
    if quiet then return end
    S.Print(on and "Frames unlocked. Drag them with the left mouse button, right-click one for its menu, then type /formalize lock."
                or "Frames locked.")
end

---------------------------------------------------------------------------
-- Settings this file owns: names, unit frame / cast bar / XP toggles, threat visibility.
---------------------------------------------------------------------------
-- combat = true: only values and texts change, nothing protected (safe to set in combat)
local function Bool(key, label, section, combat)
    R.DefineSetting(key, { kind = "bool", default = true, label = label, section = section, combat = combat })
end
R.DefineSetting("names.format", { kind = "choice", default = "full", label = "Names shown as", section = "names", combat = true,
    choices = { { value = "full", label = "Player Name Both" }, { value = "first", label = "Player Name First" },
        { value = "last", label = "Player Name Second" } } })
Bool("unitframes.incomingheal", "Incoming heals", "unitframes", true)
Bool("unitframes.shield", "Shields", "unitframes", true)
Bool("unitframes.emptybehind", "Empty part shown behind", "unitframes")
Bool("unitframes.classcolors", "Class colours", "unitframes", true)
Bool("unitframes.portraits", "Portraits", "unitframes")
Bool("unitframes.elite", "Elite and rare icons", "unitframes")
Bool("unitframes.guild", "Guild names", "unitframes", true)
Bool("unitframes.powercolor", "Power type colours", "unitframes", true)
Bool("unitframes.healthgradient", "Health colour by danger level (green, lime, yellow, orange, red)", "unitframes", true)
Bool("castbar.lag", "Lag bar", "castbar", true)
Bool("castbar.spark", "Spark", "castbar", true)
Bool("castbar.icon", "Spell icon", "castbar")
Bool("xp.rested", "Rested XP", "xp", true)
Bool("xp.text", "XP text", "xp")
R.DefineSetting("xp.segments", { kind = "bool", default = true, label = "20 segments", section = "xp", combat = true })
R.DefineSetting("unitframes.lowglow", { kind = "number", default = 25, min = 0, max = 90, step = 1,
    label = "Low health glow at (%, 0 = off)", section = "unitframes" })
R.DefineSetting("unitframes.flash.from", { kind = "number", default = 100, min = 1, max = 100, step = 1, combat = true,
    label = "Health flash: starts below (%)", section = "unitframes" })
R.DefineSetting("unitframes.flash.full", { kind = "number", default = 20, min = 0, max = 99, step = 1, combat = true,
    label = "Health flash: strongest at (%)", section = "unitframes" })
R.DefineSetting("unitframes.lowsound", { kind = "bool", default = false, label = "Low health warning sound", section = "unitframes", combat = true })
R.DefineSetting("threat.aggroglow", { kind = "bool", default = true, label = "Threat bar glows when you have aggro", section = "threat", combat = true })
R.DefineSetting("threat.show", { kind = "choice", default = "target", label = "Threat shown", section = "threat",
    choices = { { value = "always", label = "Always Visible" }, { value = "target", label = "Target Visible" } } })

local function RefreshValues()
    if S.Bindings and S.built then pcall(S.Bindings.RefreshAll) end
end
for _, key in ipairs({ "names.format", "unitframes.incomingheal", "unitframes.shield", "unitframes.classcolors",
                       "unitframes.guild", "castbar.lag", "castbar.spark", "xp.rested",
                       "unitframes.powercolor", "unitframes.healthgradient", "unitframes.lowglow" }) do
    R.OnSetting(key, RefreshValues)
end
for _, key in ipairs({ "unitframes.portraits", "unitframes.elite", "unitframes.emptybehind", "castbar.icon", "xp.text" }) do
    R.OnSetting(key, function() R.ApplyToggles() end)
end
R.OnSetting("xp.segments", function()
    for _, t in ipairs(R.ticks) do
        if t.xp then pcall(R.DrawTicks, t) end
    end
end)
R.OnSetting("threat.show", function() R.ApplyAllShowWhen() end)
