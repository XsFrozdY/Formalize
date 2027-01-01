-- Formalize: the one-bag. One window holds every bag (normal bags, reagent bag, quiver / ammo
-- pouch / soul bag / profession bags, keyring), sorted into logical sections ("flags",
-- BagsFlags.lua) with virtual stacks, automatic restacking and special-bag filling
-- (BagsData.lua), search, money, tracked currencies, a bag bar, "Switch character" and
-- the bank (live at the banker, from saved data elsewhere).
--
-- Where it is drawn:
--   * a design's "Bag Window" parent: its layers of kind bagitems (item area), bagsearch,
--     bagmoney, bagcurrency, bagbar and bagtools are filled in here (S.Bags.BuildLayer is
--     called by Render.Layer). The parent is offscreen = hidden until the bags are opened.
--   * otherwise a standalone Formalize window (style kit look, or the neutral flat look).
-- Everything visible is Formalize art (S.Style kit parts slot, slot.border, row, panel, inset,
-- titlebar, editbox, dropdown, menu, menu.highlight, button, scrollbar.*), never Blizzard's.
-- Item buttons use the game's ContainerFrameItemButtonTemplate for their FUNCTION (use,
-- equip, pick up, split, sell, tooltips) with all of its art set to alpha 0.
--
-- The `bags` layer on the page is the bag bar: Formalize slot buttons with the bag icons;
-- clicking opens the one-bag, dropping a bag on a slot equips it.

local S = Formalize
local B = S.Bags or {}
S.Bags = B
local D, F = B.Data, B.Flags
local ADDON_NAME = ... or "Formalize"

local FONT = "Fonts\\FRIZQT__.TTF"
local GAP = 3            -- between slots
local PAD = 6            -- inside the item area
local HEAD_H = 18        -- section heading row
local SECTION_GAP = 6
local SCROLLBAR = 8
local TITLE_H = 24
local TOOLS_H = 24
local FOOT_H = 24
local BORDER = 4

B.TEMPLATE = "ContainerFrameItemButtonTemplate"   -- (tests set it to false for plain buttons)

local function Clamp(v, lo, hi)
    v = tonumber(v) or lo
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

---------------------------------------------------------------------------
-- Settings (S.Config registry, INTERACTION's Config.lua; a small fallback store when
-- it isn't there)
---------------------------------------------------------------------------
B.DEFAULTS = {
    ["bags.onebag"] = true, ["bags.separate"] = "none", ["bags.sort"] = "type", ["bags.sections"] = true,
    ["bags.sectionorder"] = "", ["bags.virtualstack"] = true, ["bags.autofill"] = true, ["bags.slotcolors"] = true,
    ["bags.newglow"] = true, ["bags.junkbutton"] = true, ["bags.itemlevel"] = true, ["bags.quality"] = true,
    ["bags.twocolumns"] = true, ["bags.columns"] = 12, ["bags.slotsize"] = 36, ["bags.character"] = "", ["bags.location"] = "bags",
}
local SPECS = {
    { "bags.onebag", { kind = "bool", label = "All bags in one window" } },
    { "bags.separate", { kind = "choice", label = "Separate windows", choices = {
        { value = "none", label = "Everything in one window" }, { value = "reagent", label = "Reagents separate" },
        { value = "keys", label = "Keys separate" }, { value = "both", label = "Reagents and keys separate" } } } },
    { "bags.sort", { kind = "choice", label = "Sort", choices = F.SORTS } },
    { "bags.sections", { kind = "bool", label = "Sections" } },
    { "bags.sectionorder", { kind = "string", label = "Section order" } },
    { "bags.virtualstack", { kind = "bool", label = "Stack items on one slot" } },
    { "bags.autofill", { kind = "bool", label = "Fill special bags first" } },
    { "bags.slotcolors", { kind = "bool", label = "Colour special bag slots" } },
    { "bags.newglow", { kind = "bool", label = "Glow on new items" } },
    { "bags.junkbutton", { kind = "bool", label = "Sell junk button" } },
    { "bags.itemlevel", { kind = "bool", label = "Item level" } },
    { "bags.quality", { kind = "bool", label = "Quality borders" } },
    { "bags.twocolumns", { kind = "bool", label = "Sections in two columns" } },
    { "bags.columns", { kind = "number", label = "Columns", min = 6, max = 24, step = 1 } },
    { "bags.slotsize", { kind = "number", label = "Slot size", min = 28, max = 48, step = 1 } },
    { "bags.character", { kind = "string", label = "Character" } },
    { "bags.location", { kind = "choice", label = "Location", choices = {
        { value = "bags", label = "Bags" }, { value = "bank", label = "Bank" },
        { value = "reagentbank", label = "Reagent bank" }, { value = "keys", label = "Keys" },
        { value = "all", label = "All" } } } },
}
B.SPECS = SPECS

local defined = false
local function DefineAll()
    if defined or not (S.Config and S.Config.Define) then return end
    defined = true
    for _, d in ipairs(SPECS) do
        local spec = {}
        for k, v in pairs(d[2]) do spec[k] = v end
        spec.default = B.DEFAULTS[d[1]]
        spec.section = "bags"
        spec.combat = true   -- only looks change: fine in combat
        pcall(S.Config.Define, d[1], spec)
    end
    if S.Config.OnChange then
        for _, d in ipairs(SPECS) do
            pcall(S.Config.OnChange, d[1], function(_, key) B.OnSetting(key or d[1]) end)
        end
    end
end
B.DefineSettings = DefineAll
DefineAll()

function B.Get(key)
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, key)
        if ok and v ~= nil then return v end
    end
    local store = type(FormalizeDB) == "table" and FormalizeDB.bagsFallback
    if type(store) == "table" and store[key] ~= nil then return store[key] end
    return B.DEFAULTS[key]
end

function B.Set(key, value)
    local done = false
    if defined and S.Config.Set then
        local ok, res = pcall(S.Config.Set, key, value)
        done = ok and res ~= false
    end
    if not done and type(FormalizeDB) == "table" then
        FormalizeDB.bagsFallback = FormalizeDB.bagsFallback or {}
        FormalizeDB.bagsFallback[key] = value
    end
    B.OnSetting(key)
end

local VIEW_KEYS = { ["bags.onebag"] = true, ["bags.separate"] = true, ["bags.location"] = true, ["bags.character"] = true }
function B.OnSetting(key)
    if VIEW_KEYS[key] then B.viewsDirty = true end
    if key == "bags.autofill" and B.Get("bags.autofill") then D.KickMover({ autofill = true }) end
    B.ScheduleLayout()
end

---------------------------------------------------------------------------
-- Style kit (SKIN's Style.lua) with a neutral flat fallback made of colour textures
---------------------------------------------------------------------------
local function Kit()
    if S.Style and S.Style.Active then
        local ok, k = pcall(S.Style.Active)
        if ok and type(k) == "table" then return k end
    end
    return nil
end
B.Kit = Kit

local function HasPart(part)
    local k = Kit()
    return k ~= nil and type(k.parts) == "table" and k.parts[part] ~= nil
end

local function Color(c, r, g, b)
    if S.Render and S.Render.ParseColor then
        local rr, gg, bb = S.Render.ParseColor(c, r, g, b, 1)
        return rr, gg, bb
    end
    return r, g, b
end
local function Accent() local k = Kit(); return Color(k and k.accent, 0.21, 0.65, 0.67) end
local function TextColor() local k = Kit(); return Color(k and k.text, 0.90, 0.93, 0.95) end
local function Muted() local k = Kit(); return Color(k and k.muted, 0.55, 0.60, 0.66) end

local function FontPath()
    local k = Kit()
    if k and S.Style and S.Style.FontPath then
        local ok, f = pcall(S.Style.FontPath, k)
        if ok and type(f) == "string" and f ~= "" then return f end
    end
    local f = k and k.font
    if type(f) == "string" and (f:find("^[Ii]nterface[\\/]") or f:find("^[Ff]onts[\\/]")) then return f end
    return FONT
end

local function SetFont(fs, size, flags)
    local ok, res = pcall(S.SetFont, fs, FontPath(), size, flags or "")
    if not ok or res == false then pcall(S.SetFont, fs, FONT, size, flags or "") end
end

local function Text(parent, size, flags, layer)
    local fs = parent:CreateFontString(nil, layer or "OVERLAY")
    SetFont(fs, size or 12, flags)
    fs:SetTextColor(TextColor())
    fs.FormalizeSize, fs.FormalizeFlags = size or 12, flags
    return fs
end

-- A ring of four textures around (offset > 0) or inside (offset < 0) a frame.
local function Edges(frame, size, offset, layer)
    local o = offset or 0
    local function T() return frame:CreateTexture(nil, layer or "OVERLAY") end
    local r = { T(), T(), T(), T() }
    r[1]:SetPoint("TOPLEFT", frame, "TOPLEFT", -o, o); r[1]:SetPoint("TOPRIGHT", frame, "TOPRIGHT", o, o); r[1]:SetHeight(size)
    r[2]:SetPoint("BOTTOMLEFT", frame, "BOTTOMLEFT", -o, -o); r[2]:SetPoint("BOTTOMRIGHT", frame, "BOTTOMRIGHT", o, -o); r[2]:SetHeight(size)
    r[3]:SetPoint("TOPLEFT", frame, "TOPLEFT", -o, o); r[3]:SetPoint("BOTTOMLEFT", frame, "BOTTOMLEFT", -o, -o); r[3]:SetWidth(size)
    r[4]:SetPoint("TOPRIGHT", frame, "TOPRIGHT", o, o); r[4]:SetPoint("BOTTOMRIGHT", frame, "BOTTOMRIGHT", o, -o); r[4]:SetWidth(size)
    local ring = { parts = r }
    function ring:SetColor(cr, cg, cb, ca) for _, t in ipairs(self.parts) do t:SetColorTexture(cr, cg, cb, ca or 1) end end
    function ring:SetShown(on) for _, t in ipairs(self.parts) do if on then t:Show() else t:Hide() end end self.shown = on and true or false end
    function ring:SetAlpha(a) for _, t in ipairs(self.parts) do t:SetAlpha(a) end end
    return ring
end
B.Edges = Edges

local FLAT = {
    panel = { bg = { 0.06, 0.07, 0.09, 0.95 }, edge = { 0.24, 0.26, 0.30, 1 } },
    inset = { bg = { 0.03, 0.04, 0.05, 0.6 } },
    titlebar = { bg = { 0.11, 0.12, 0.15, 1 } },
    slot = { bg = { 0.09, 0.10, 0.12, 0.92 } },
    ["slot.border"] = { edge = { 0.27, 0.29, 0.33, 1 } },
    row = { bg = { 0.15, 0.17, 0.21, 0.85 } },
    editbox = { bg = { 0.03, 0.04, 0.05, 0.95 }, edge = { 0.26, 0.28, 0.32, 1 } },
    dropdown = { bg = { 0.12, 0.14, 0.17, 1 }, edge = { 0.26, 0.28, 0.32, 1 } },
    button = { bg = { 0.12, 0.14, 0.17, 1 }, edge = { 0.26, 0.28, 0.32, 1 } },
    menu = { bg = { 0.06, 0.07, 0.09, 0.97 }, edge = { 0.30, 0.32, 0.36, 1 } },
    ["menu.highlight"] = { bg = { 0.21, 0.65, 0.67, 0.30 } },
    ["scrollbar.track"] = { bg = { 0, 0, 0, 0.35 } },
    ["scrollbar.thumb"] = { bg = { 0.36, 0.39, 0.44, 0.9 } },
    close = { },
}

local function Flat(frame, part)
    frame.FormalizeFlat = frame.FormalizeFlat or {}
    local have = frame.FormalizeFlat[part]
    if have then return have end
    local spec = FLAT[part] or FLAT.panel
    local art = { flat = true }
    if spec.bg then
        art.bg = frame:CreateTexture(nil, "BACKGROUND")
        art.bg:SetAllPoints(frame)
        art.bg:SetColorTexture(spec.bg[1], spec.bg[2], spec.bg[3], spec.bg[4])
    end
    if spec.edge then
        art.edge = Edges(frame, 1, 0, "BORDER")
        art.edge:SetColor(spec.edge[1], spec.edge[2], spec.edge[3], spec.edge[4])
    end
    function art:SetShown(on)
        if self.bg then if on then self.bg:Show() else self.bg:Hide() end end
        if self.edge then self.edge:SetShown(on) end
    end
    frame.FormalizeFlat[part] = art
    return art
end

local styled = {}   -- every frame drawn with a kit part, re-applied when the design changes
local looks = {}    -- bag parts with the design's text look (frame -> layer), re-applied after a restyle
-- onlyKit: parts that only make sense when the kit has them (slot.border, close, arrows)
local function Art(frame, part, onlyKit)
    local entry = frame.FormalizeArtParts and frame.FormalizeArtParts[part]
    if not entry then
        frame.FormalizeArtParts = frame.FormalizeArtParts or {}
        frame.FormalizeArtParts[part] = { onlyKit = onlyKit }
        styled[#styled + 1] = { frame = frame, part = part, onlyKit = onlyKit }
    end
    if S.Style and S.Style.Apply and (not onlyKit or HasPart(part)) then
        local ok, art = pcall(S.Style.Apply, frame, part, Kit())
        if ok and art then
            if art.Show then pcall(art.Show, art) end
            local flat = frame.FormalizeFlat and frame.FormalizeFlat[part]
            if flat then flat:SetShown(false) end
            frame.FormalizeKitArt = frame.FormalizeKitArt or {}
            frame.FormalizeKitArt[part] = art
            return art
        end
    end
    local kitArt = frame.FormalizeKitArt and frame.FormalizeKitArt[part]
    if kitArt and kitArt.Hide then pcall(kitArt.Hide, kitArt) end
    local flat = Flat(frame, part)
    flat:SetShown(true)
    return flat
end
B.Art = Art

-- A bag part's text look from the design (layer size and color): every text inside it
-- (and a search box's own font) gets that font size and colour. Kept over a restyle.
function B.ApplyTextLook(frame, l)
    if not frame or type(l) ~= "table" or not (l.size or l.color) then return end
    local r, g, b, a
    if l.color and S.Render and S.Render.ParseColor then r, g, b, a = S.Render.ParseColor(l.color, 1, 1, 1, 1) end
    local size = tonumber(l.size)
    local function look(fs)
        if size then SetFont(fs, size, fs.FormalizeFlags or "") fs.FormalizeSize = size end
        if r and fs.SetTextColor then fs:SetTextColor(r, g, b, a) fs.FormalizeColor = { r, g, b, a } end
    end
    local function walk(f)
        if f.GetObjectType and f:GetObjectType() == "EditBox" then look(f) end
        for _, rg in ipairs({ f:GetRegions() }) do
            if rg.GetObjectType and rg:GetObjectType() == "FontString" then look(rg) end
        end
        for _, c in ipairs({ f:GetChildren() }) do walk(c) end
    end
    walk(frame)
    looks[frame] = l
end

function B.Restyle()
    for _, s in ipairs(styled) do pcall(Art, s.frame, s.part, s.onlyKit) end
    if B.RestyleIcons then pcall(B.RestyleIcons) end
    for f, l in pairs(looks) do pcall(B.ApplyTextLook, f, l) end
end

local QUALITY = {
    [0] = { 0.62, 0.62, 0.62 }, [1] = { 1, 1, 1 }, [2] = { 0.12, 1, 0 }, [3] = { 0, 0.44, 0.87 },
    [4] = { 0.64, 0.21, 0.93 }, [5] = { 1, 0.5, 0 }, [6] = { 0.9, 0.8, 0.5 }, [7] = { 0, 0.8, 1 }, [8] = { 0, 0.8, 1 },
}
local function QualityColor(q)
    q = tonumber(q)
    if not q then return nil end
    local fn = (_G.C_Item and _G.C_Item.GetItemQualityColor) or _G.GetItemQualityColor
    if fn then
        local ok, r, g, b = pcall(fn, q)
        if ok and type(r) == "number" then return r, g, b end
    end
    local c = QUALITY[q]
    if c then return c[1], c[2], c[3] end
    return nil
end
B.QualityColor = QualityColor

-- Colour ring of special slots (FormalizeBagsDB.colors[group] = "#RRGGBB" overrides).
B.SPECIAL_COLORS = {
    reagent = { 0.30, 0.85, 0.40 }, ammo = { 0.82, 0.68, 0.47 }, soul = { 0.66, 0.38, 0.92 },
    profession = { 0.30, 0.62, 1.00 }, keys = { 1.00, 0.82, 0.20 },
}
function B.SpecialGroup(ctype)
    if ctype == "reagent" or ctype == "reagentbank" then return "reagent" end
    if ctype == "quiver" or ctype == "ammo" then return "ammo" end
    if ctype == "soul" then return "soul" end
    if ctype == "keyring" then return "keys" end
    if D.PROFESSION_TYPES[ctype] then return "profession" end
    return nil
end
function B.SpecialColor(ctype)
    local g = B.SpecialGroup(ctype)
    if not g then return nil end
    local over = D.DB().colors[g]
    if type(over) == "string" then
        local r, gg, b = Color(over, nil, nil, nil)
        if r then return r, gg, b end
    end
    local c = B.SPECIAL_COLORS[g]
    return c[1], c[2], c[3]
end

local function Short(n)
    n = tonumber(n) or 0
    if n >= 100000 then return string.format("%dk", math.floor(n / 1000)) end
    if n >= 10000 then return string.format("%.1fk", n / 1000) end
    return tostring(math.floor(n))
end

local function Tooltip(owner, anchor)
    if not GameTooltip then return nil end
    S.TooltipPos.Own(GameTooltip, owner, anchor or "ANCHOR_RIGHT")
    return GameTooltip
end
local function HideTooltip() if GameTooltip then GameTooltip:Hide() end end

local function Sub(parent, x, y, w, h)
    local f = CreateFrame("Frame", nil, parent)
    f:SetPoint("TOPLEFT", parent, "TOPLEFT", x, -y)
    f:SetSize(math.max(1, w), math.max(1, h))
    f.FormalizeW, f.FormalizeH = math.max(1, w), math.max(1, h)
    return f
end

---------------------------------------------------------------------------
-- Menus (sort, location, character, options): drawn with kit menu + menu.highlight
---------------------------------------------------------------------------
local Menu = {}
B.Menu = Menu
local menuFrames, catcher = {}, nil
local ROW_H = 18

local function MenuFrame(level)
    if menuFrames[level] then return menuFrames[level] end
    local name = "FormalizeBagsMenu" .. level
    local m = CreateFrame("Frame", name, UIParent)
    pcall(m.SetFrameStrata, m, "FULLSCREEN_DIALOG")
    m:SetFrameLevel(20 + level * 10)
    m:EnableMouse(true)
    pcall(m.SetClampedToScreen, m, true)
    Art(m, "menu")
    m.rows = {}
    m.level = level
    m:Hide()
    if UISpecialFrames then table.insert(UISpecialFrames, name) end
    menuFrames[level] = m
    if not catcher then
        catcher = CreateFrame("Frame", nil, UIParent)
        catcher:SetAllPoints(UIParent)
        pcall(catcher.SetFrameStrata, catcher, "FULLSCREEN_DIALOG")
        catcher:SetFrameLevel(5)
        catcher:EnableMouse(true)
        catcher:SetScript("OnMouseDown", function() Menu.CloseAll() end)
        catcher:Hide()
    end
    return m
end

local function MenuRow(m, i)
    local r = m.rows[i]
    if r then return r end
    r = CreateFrame("Button", nil, m)
    r:RegisterForClicks("LeftButtonUp", "RightButtonUp")
    r.hl = CreateFrame("Frame", nil, r)
    r.hl:SetAllPoints(r)
    Art(r.hl, "menu.highlight")
    r.hl:Hide()
    r.check = r:CreateTexture(nil, "OVERLAY")
    r.check:SetSize(8, 8)
    r.check:SetPoint("LEFT", r, "LEFT", 5, 0)
    r.text = Text(r, 12, "")
    r.text:SetPoint("LEFT", r, "LEFT", 18, 0)
    r.text:SetJustifyH("LEFT")
    r.arrow = Text(r, 12, "")
    r.arrow:SetPoint("RIGHT", r, "RIGHT", -5, 0)
    r:SetScript("OnEnter", function(self)
        if not self.item or self.item.isTitle then return end
        self.hl:Show()
        if self.item.sub then
            Menu.Open(self, type(self.item.sub) == "function" and self.item.sub() or self.item.sub, m.level + 1)
        elseif menuFrames[m.level + 1] and menuFrames[m.level + 1]:IsShown() then
            Menu.CloseFrom(m.level + 1)
        end
        if self.item.tooltip then
            local tt = Tooltip(self, "ANCHOR_RIGHT")
            if tt then tt:SetText(self.item.tooltip, 1, 1, 1, 1, true); tt:Show() end
        end
    end)
    r:SetScript("OnLeave", function(self) self.hl:Hide(); HideTooltip() end)
    r:SetScript("OnClick", function(self, button)
        local it = self.item
        if not it or it.isTitle or it.sub then return end
        if it.func then it.func(button) end
        if it.keepOpen then
            Menu.Open(m.anchor, m.items, m.level)   -- redraw checks
        else
            Menu.CloseAll()
        end
    end)
    m.rows[i] = r
    return r
end

function Menu.CloseFrom(level)
    for l = level, #menuFrames do if menuFrames[l] then menuFrames[l]:Hide() end end
    if level <= 1 and catcher then catcher:Hide() end
end
function Menu.CloseAll() Menu.CloseFrom(1) end
function Menu.IsOpenFor(anchor)
    local m = menuFrames[1]
    return m ~= nil and m:IsShown() and m.anchor == anchor
end

-- items: { { text, checked = bool|fn, func = fn(button), sub = items|fn, isTitle, keepOpen, tooltip }, ... }
function Menu.Open(anchor, items, level)
    level = level or 1
    Menu.CloseFrom(level + 1)
    local m = MenuFrame(level)
    m.anchor, m.items = anchor, items
    local width = 120
    for i, it in ipairs(items) do
        local r = MenuRow(m, i)
        r.item = it
        r.text:SetText(it.text or "")
        local tw = r.text.GetStringWidth and r.text:GetStringWidth() or nil
        width = math.max(width, (tonumber(tw) or (#(it.text or "") * 7)) + 40)
        if it.isTitle then r.text:SetTextColor(Muted()) else r.text:SetTextColor(TextColor()) end
        local checked = it.checked
        if type(checked) == "function" then checked = checked() end
        if checked then r.check:SetColorTexture(Accent()); r.check:Show() else r.check:Hide() end
        r.arrow:SetText(it.sub and ">" or "")
        r:Show()
    end
    for i = #items + 1, #m.rows do m.rows[i]:Hide() end
    for i = 1, #items do
        local r = m.rows[i]
        r:ClearAllPoints()
        r:SetPoint("TOPLEFT", m, "TOPLEFT", 4, -4 - (i - 1) * ROW_H)
        r:SetSize(width - 8, ROW_H)
    end
    m:SetSize(width, #items * ROW_H + 8)
    m:ClearAllPoints()
    if level == 1 then
        m:SetPoint("TOPLEFT", anchor, "BOTTOMLEFT", 0, -2)
    else
        m:SetPoint("TOPLEFT", anchor, "TOPRIGHT", 4, 4)
    end
    if catcher then catcher:Show() end
    m:Show()
    return m
end

---------------------------------------------------------------------------
-- Small controls
---------------------------------------------------------------------------
local function Dropdown(parent, getLabel, getItems)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(80, 20)
    Art(b, "dropdown")
    b.text = Text(b, 11, "")
    b.text:SetPoint("LEFT", b, "LEFT", 6, 0)
    b.text:SetPoint("RIGHT", b, "RIGHT", -14, 0)
    b.text:SetJustifyH("LEFT")
    if HasPart("dropdown.arrow") then
        local a = CreateFrame("Frame", nil, b)
        a:SetSize(10, 10)
        a:SetPoint("RIGHT", b, "RIGHT", -3, 0)
        Art(a, "dropdown.arrow", true)
    else
        b.arrow = Text(b, 10, "")
        b.arrow:SetPoint("RIGHT", b, "RIGHT", -5, 0)
        b.arrow:SetText("v")
        b.arrow:SetTextColor(Muted())
    end
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(b)
    hl:SetColorTexture(1, 1, 1, 0.07)
    b.getLabel, b.getItems = getLabel, getItems
    function b:Update() self.text:SetText(self.getLabel() or "") end
    b:SetScript("OnClick", function(self)
        if Menu.IsOpenFor(self) then Menu.CloseAll() return end
        Menu.Open(self, self.getItems())
    end)
    b:Update()
    return b
end

local function PushButton(parent, label, onClick, icon)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(60, 20)
    Art(b, "button")
    if icon then
        b.icon = b:CreateTexture(nil, "ARTWORK")
        b.icon:SetPoint("TOPLEFT", b, "TOPLEFT", 3, -3)
        b.icon:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -3, 3)
        if S.Style and S.Style.Icon and type(icon) == "table" then S.Style.Icon(b.icon, icon[1], icon[2]) else b.icon:SetTexture(icon) end
        if b.icon.SetTexCoord then b.icon:SetTexCoord(0.1, 0.9, 0.1, 0.9) end
    end
    b.text = Text(b, 11, "")
    b.text:SetPoint("CENTER", b, "CENTER", 0, 0)
    b.text:SetText(label or "")
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(b)
    hl:SetColorTexture(1, 1, 1, 0.08)
    b:SetScript("OnClick", function(self, button) if onClick then onClick(self, button) end end)
    return b
end

---------------------------------------------------------------------------
-- Item buttons
---------------------------------------------------------------------------
local hiddenFrame = CreateFrame("Frame")
hiddenFrame:Hide()
local holders = {}   -- bag -> frame whose ID is the bag (the template reads its parent's ID)
local real = {}      -- "bag:slot" -> button
B.real, B.holders = real, holders

local function Holder(bag)
    local h = holders[bag]
    if h then return h end
    h = CreateFrame("Frame", nil, hiddenFrame)
    h:SetID(bag)
    h:SetSize(1, 1)
    h.FormalizeBag = bag
    holders[bag] = h
    return h
end

-- Blizzard art of ItemButton / ContainerFrameItemButtonTemplate: kept but invisible.
local STRIP_KEYS = { "IconBorder", "IconOverlay", "IconOverlay2", "NewItemTexture", "BattlepayItemTexture", "flash",
    "JunkIcon", "UpgradeIcon", "searchOverlay", "ExtendedSlot", "ExtendedOverlay", "ExtendedOverlay2",
    "ItemContextOverlay", "IconQuestTexture", "ItemSlotBackground", "Count", "Stock", "icon", "Icon",
    "SlotHighlightTexture", "ProfessionQualityOverlay", "LevelLinkLockTexture", "BagIndicator", "Cooldown" }

local function StripTemplate(b)
    for _, k in ipairs(STRIP_KEYS) do
        local r = b[k]
        if type(r) == "table" and r.SetAlpha then pcall(r.SetAlpha, r, 0) end
    end
    local function recolor(getter, r, g, bl, a)
        local fn = b[getter]
        if type(fn) ~= "function" then return end
        local ok, t = pcall(fn, b)
        if ok and type(t) == "table" then
            if a == nil then
                pcall(t.SetAlpha, t, 0)
            else
                pcall(t.SetColorTexture, t, r, g, bl, a)
                pcall(t.ClearAllPoints, t)
                pcall(t.SetAllPoints, t, b)
            end
        end
    end
    recolor("GetNormalTexture")
    recolor("GetPushedTexture", 0, 0, 0, 0.35)
    recolor("GetHighlightTexture", 1, 1, 1, 0.12)
    recolor("GetCheckedTexture")
end

-- Formalize look of a slot: kit slot behind, icon, cooldown, kit slot.border, rings, texts.
-- Places a dressed button's icon in the kit slot's inner rectangle (S.Style.PlaceSlotIcon, via
-- ActionBars.PlaceIcon); without a kit the 3 px inset stays.
local iconButtons = setmetatable({}, { __mode = "k" })
local function PlaceIcon(b)
    local icon = b.FormalizeIcon
    if not icon then return end
    iconButtons[b] = true
    local kit = Kit()
    local w = b.GetWidth and b:GetWidth() or 0
    if kit and S.ActionBars and S.ActionBars.PlaceIcon then
        pcall(S.ActionBars.PlaceIcon, icon, b, kit, (w and w > 0) and w or 36, 3)
    end
end
B.PlaceIcon = PlaceIcon
function B.RestyleIcons()
    for b in pairs(iconButtons) do pcall(PlaceIcon, b) end
end

local function Dress(b)
    if b.FormalizeDressed then return b end
    b.FormalizeDressed = true
    StripTemplate(b)
    Art(b, "slot")
    local lvl = b:GetFrameLevel()
    local iconHost = CreateFrame("Frame", nil, b)
    iconHost:SetAllPoints(b)
    iconHost:SetFrameLevel(lvl + 2)
    local icon = iconHost:CreateTexture(nil, "ARTWORK")
    -- (0.6.0) the icon is scaled into the kit slot's inner rectangle, cropped and masked (PlaceIcon)
    icon:SetPoint("TOPLEFT", b, "TOPLEFT", 3, -3)
    icon:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -3, 3)
    if icon.SetTexCoord then icon:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
    b.FormalizeIcon = icon
    PlaceIcon(b)
    local ok, cd = pcall(CreateFrame, "Cooldown", nil, b, "CooldownFrameTemplate")
    if ok and cd then
        cd:SetPoint("TOPLEFT", icon, "TOPLEFT", 0, 0)
        cd:SetPoint("BOTTOMRIGHT", icon, "BOTTOMRIGHT", 0, 0)
        cd:SetFrameLevel(lvl + 3)
        if cd.SetDrawEdge then pcall(cd.SetDrawEdge, cd, false) end
        b.FormalizeCD = cd
    end
    local top = CreateFrame("Frame", nil, b)
    top:SetAllPoints(b)
    top:SetFrameLevel(lvl + 4)
    b.FormalizeTop = top
    Art(top, "slot.border", true)
    b.FormalizeQuality = Edges(top, 2, -1, "OVERLAY")
    b.FormalizeQuality:SetShown(false)
    b.FormalizeSpecial = Edges(top, 2, 0, "OVERLAY")
    b.FormalizeSpecial:SetShown(false)
    b.FormalizeGlow = Edges(top, 2, -3, "OVERLAY")
    b.FormalizeGlow:SetShown(false)
    b.FormalizeGlowFill = top:CreateTexture(nil, "OVERLAY")
    b.FormalizeGlowFill:SetPoint("TOPLEFT", b, "TOPLEFT", 3, -3)
    b.FormalizeGlowFill:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -3, 3)
    b.FormalizeGlowFill:Hide()
    b.FormalizeActive = Edges(top, 1, 1, "OVERLAY")   -- bag bar: the bag shown alone
    b.FormalizeActive:SetShown(false)
    local tx = CreateFrame("Frame", nil, b)
    tx:SetAllPoints(b)
    tx:SetFrameLevel(lvl + 6)
    b.FormalizeAbove = { [iconHost] = 2, [top] = 4, [tx] = 6 }
    if b.FormalizeCD then b.FormalizeAbove[b.FormalizeCD] = 3 end
    b.FormalizeCount = Text(tx, 11, "OUTLINE")
    b.FormalizeCount:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -2, 2)
    b.FormalizeCount:SetJustifyH("RIGHT")
    b.FormalizeLevel = Text(tx, 10, "OUTLINE")
    b.FormalizeLevel:SetPoint("TOPLEFT", b, "TOPLEFT", 2, -2)
    b.FormalizeLevel:SetJustifyH("LEFT")
    b.FormalizeMark = Text(tx, 13, "OUTLINE")
    b.FormalizeMark:SetPoint("TOPRIGHT", b, "TOPRIGHT", -2, -1)
    b.FormalizeMark:SetTextColor(1, 0.82, 0)
    return b
end

local function SetFontSizes(b, size)
    if b.FormalizeFontFor == size then return end
    b.FormalizeFontFor = size
    local s = size / 36
    SetFont(b.FormalizeCount, math.max(9, math.floor(12 * s + 0.5)), "OUTLINE")
    SetFont(b.FormalizeLevel, math.max(8, math.floor(10 * s + 0.5)), "OUTLINE")
    SetFont(b.FormalizeMark, math.max(10, math.floor(14 * s + 0.5)), "OUTLINE")
end

-- Extra tooltip lines: virtual stack totals and empty-slot counts.
local function AfterEnter(b)
    local e = b.FormalizeEntry
    if not e or not GameTooltip then return end
    if e.empty then
        -- (owned by the part on top: the game keeps refreshing a slot's own tooltip, and an empty one's away)
        local tt = Tooltip(b.FormalizeTop or b, "ANCHOR_RIGHT")
        tt:SetText(D.TYPE_LABELS[e.ctype] or "Bags")
        tt:AddLine(e.count .. " free " .. (e.count == 1 and "slot" or "slots"), TextColor())
        tt:Show()
        return
    end
    if #e.members > 1 then
        local r, g, bl = Accent()
        GameTooltip:AddLine(string.format("Total: %d, taking up %d slots", e.count, B.Rules.Slots(e)), r, g, bl)
        GameTooltip:Show()
    end
    if B.Data.CursorBusy and e.item and e.item.bag and B.OnHoverItem then pcall(B.OnHoverItem, e.item) end
end

local function PlainItemScripts(b)
    b:RegisterForClicks("LeftButtonUp", "RightButtonUp")
    b:RegisterForDrag("LeftButton")
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(b)
    hl:SetColorTexture(1, 1, 1, 0.12)
    b:SetScript("OnClick", function(self, button)
        local it = self.FormalizeItem
        if it and it.link and IsModifiedClick and IsModifiedClick() then
            if IsModifiedClick("SPLITSTACK") and (it.count or 1) > 1 and OpenStackSplitFrame then
                pcall(OpenStackSplitFrame, it.count, self, "BOTTOMRIGHT", "TOPRIGHT")
                return
            end
            if HandleModifiedItemClick then pcall(HandleModifiedItemClick, it.link) end
            return
        end
        if button == "RightButton" then D.Use(self.FormalizeBag, self.FormalizeSlot) else D.Pickup(self.FormalizeBag, self.FormalizeSlot) end
    end)
    b.SplitStack = function(self, n)
        local fn = (_G.C_Container and _G.C_Container.SplitContainerItem) or _G.SplitContainerItem
        if fn then pcall(fn, self.FormalizeBag, self.FormalizeSlot, n) end
    end
    b:SetScript("OnDragStart", function(self) D.Pickup(self.FormalizeBag, self.FormalizeSlot) end)
    b:SetScript("OnReceiveDrag", function(self) D.Pickup(self.FormalizeBag, self.FormalizeSlot) end)
    b:SetScript("OnEnter", function(self)
        local tt = Tooltip(self, "ANCHOR_RIGHT")
        if tt and self.FormalizeItem and tt.SetBagItem then pcall(tt.SetBagItem, tt, self.FormalizeBag, self.FormalizeSlot) end
        if tt then tt:Show() end
        AfterEnter(self)
    end)
    b:SetScript("OnLeave", HideTooltip)
end

local function RealButton(bag, slot)
    local key = bag .. ":" .. slot
    local b = real[key]
    if b then return b end
    -- (one made in a fight is good for nothing afterwards: the game refuses to use what is on it. B.Warm makes them before)
    if B.TEMPLATE and InCombatLockdown() then return nil end
    local holder = Holder(bag)
    if B.TEMPLATE then
        for _, kind in ipairs({ "ItemButton", "Button" }) do
            local ok, made = pcall(CreateFrame, kind, nil, holder, B.TEMPLATE)
            if ok and made then b = made break end
        end
    end
    if b then
        b.FormalizeTemplate = true
        if b.HookScript then
            b:HookScript("OnEnter", AfterEnter)
            b:HookScript("OnLeave", function(self) if self.FormalizeEntry and self.FormalizeEntry.empty then HideTooltip() end end)
        end
    else
        b = CreateFrame("Button", nil, holder)
        PlainItemScripts(b)
    end
    b:SetID(slot)
    -- the template finds its bag through the parent's ID; newer ones may keep their own
    if b.GetBagID and b.SetBagID then
        local ok, cur = pcall(b.GetBagID, b)
        if not ok or cur ~= bag then pcall(b.SetBagID, b, bag) end
    end
    b.FormalizeBag, b.FormalizeSlot = bag, slot
    Dress(b)
    b:Hide()
    if b.HookScript then b:HookScript("OnClick", function(self) pcall(B.Rules.Clicked, self) end) end   -- (Alt+click: mail every stack)
    if b.IsProtected and b:IsProtected() then B.protectedButtons = true end
    real[key] = b
    return b
end
B.RealButton = RealButton

-- The buttons of every slot, made ahead of a fight: a few at a time, or all at once.
local warming = false
function B.Warm(all)
    if warming and not all then return end
    warming = false
    if InCombatLockdown() or not B.live then return end
    local left = all and 1e6 or 12
    for bag, c in pairs(B.live) do
        if not c.readonly then
            for slot = 1, c.size or 0 do
                if not real[bag .. ":" .. slot] then
                    if left <= 0 then
                        warming = true
                        S.After(0, function() warming = false B.Warm() end)
                        return
                    end
                    left = left - 1
                    RealButton(bag, slot)
                end
            end
        end
    end
end

-- The game's item buttons keep a height of their own and don't follow their window: when it came to the front, the window
-- would lie over them and take their clicks. So they are put above it again whenever its height changed.
local function Pin(b, level)
    if b.FormalizeLevel0 == level then return end
    b.FormalizeLevel0 = level
    b:SetFrameLevel(level)
    for f, up in pairs(b.FormalizeAbove or {}) do f:SetFrameLevel(level + up) end
end
function B.PinLevels()
    for _, v in ipairs(B.views or {}) do
        local level = v.content and v.used and v.content:GetFrameLevel()
        if type(level) == "number" and v.pinned ~= level then
            v.pinned = level
            for b in pairs(v.used) do Pin(b, level + 2) end
        end
    end
end

-- Read-only buttons (another character, the bank away from the bank): tooltips and links only.
local function ReadOnlyButton(v, i)
    v.ro[i] = v.ro[i] or nil
    local b = v.ro[i]
    if b then return b end
    b = CreateFrame("Button", nil, v.content)
    b:RegisterForClicks("LeftButtonUp", "RightButtonUp")
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(b)
    hl:SetColorTexture(1, 1, 1, 0.12)
    Dress(b)
    b:SetScript("OnEnter", function(self)
        local e = self.FormalizeEntry
        if not e then return end
        if e.empty then AfterEnter(self) return end
        local tt = Tooltip(self, "ANCHOR_RIGHT")
        if not tt then return end
        if e.item.link and tt.SetHyperlink then pcall(tt.SetHyperlink, tt, e.item.link) else tt:SetText(e.item.name or "") end
        if e.count > 1 then tt:AddLine("Count: " .. e.count, TextColor()) end
        tt:Show()
        if #e.members > 1 then AfterEnter(self) end
    end)
    b:SetScript("OnLeave", HideTooltip)
    b:SetScript("OnClick", function(self)
        local e = self.FormalizeEntry
        if e and e.item and e.item.link and IsModifiedClick and IsModifiedClick() and HandleModifiedItemClick then
            pcall(HandleModifiedItemClick, e.item.link)
        end
    end)
    b.FormalizeReadOnly = true
    v.ro[i] = b
    return b
end

local glowing = {}
B.glowing = glowing

-- Shows entry e on button b.
local function Paint(b, e, size)
    b.FormalizeEntry = e
    SetFontSizes(b, size or 36)
    local it = e.item
    local live = not it.readonly and not b.FormalizeReadOnly
    if e.empty then
        b.FormalizeItem = nil
        b.FormalizeIcon:SetTexture(nil)
        b.FormalizeIcon:Hide()
        b.FormalizeCount:SetText(e.count > 0 and tostring(e.count) or "")
        b.FormalizeCount:SetTextColor(Muted())
        b.FormalizeLevel:SetText("")
        b.FormalizeMark:SetText("")
        b.FormalizeQuality:SetShown(false)
        b.FormalizeGlow:SetShown(false)
        b.FormalizeGlowFill:Hide()
        glowing[b] = nil
        if b.FormalizeCD and b.FormalizeCD.Clear then pcall(b.FormalizeCD.Clear, b.FormalizeCD) end
        b.count = 0
    else
        b.FormalizeItem = it
        b.FormalizeIcon:SetTexture(it.icon)
        b.FormalizeIcon:Show()
        if b.FormalizeIcon.SetDesaturated then pcall(b.FormalizeIcon.SetDesaturated, b.FormalizeIcon, it.locked and true or false) end
        b.FormalizeCount:SetText(e.count > 1 and Short(e.count) or "")
        b.FormalizeCount:SetTextColor(TextColor())
        local lvl = tonumber(it.ilvl) or 0
        if B.Get("bags.itemlevel") and F.IsEquipment(it) and lvl > 1 then
            b.FormalizeLevel:SetText(tostring(math.floor(lvl)))
            local r, g, bl = QualityColor(it.quality)
            b.FormalizeLevel:SetTextColor(r or 1, g or 1, bl or 1)
        else
            b.FormalizeLevel:SetText("")
        end
        local q = tonumber(it.quality)
        local shade = S.Recipes and (it.classID == 9 or not q or q < 2) and S.Recipes.Colour(it.id, it.classID, it.subClassID, it.name)
        if shade then   -- (recipes and materials: how much skill they're good for)
            b.FormalizeQuality:SetColor(shade[1], shade[2], shade[3], 0.95)
            b.FormalizeQuality:SetShown(true)
        elseif B.Get("bags.quality") and q and q ~= 1 then
            local r, g, bl = QualityColor(q)
            if r then b.FormalizeQuality:SetColor(r, g, bl, 0.95) end
            b.FormalizeQuality:SetShown(r ~= nil)
        else
            b.FormalizeQuality:SetShown(false)
        end
        b.FormalizeMark:SetText(it.questStarter and "!" or "")
        local glow = B.Get("bags.newglow") and e.isNew and true or false
        if glow then
            local r, g, bl = Accent()
            b.FormalizeGlow:SetColor(r, g, bl, 1)
            b.FormalizeGlowFill:SetColorTexture(r, g, bl, 0.18)
            b.FormalizeGlowFill:Show()
            glowing[b] = true
        else
            b.FormalizeGlowFill:Hide()
            glowing[b] = nil
        end
        b.FormalizeGlow:SetShown(glow)
        -- the template's split-stack path reads `count` (a modified click, nothing protected). Formalize
        -- 0.6.0 no longer writes `hasItem` / `readable`: values written by addon code are tainted,
        -- and the template's click handler reading them before C_Container.UseContainerItem can
        -- turn right-clicking a usable item into an ADDON_ACTION_FORBIDDEN for Formalize.
        b.count = it.count or 1
        if b.FormalizeCD then
            if live then
                local start, dur, enable = D.Cooldown(it.bag, it.slot)
                if CooldownFrame_Set then
                    pcall(CooldownFrame_Set, b.FormalizeCD, start, dur, enable)
                elseif b.FormalizeCD.SetCooldown then
                    pcall(b.FormalizeCD.SetCooldown, b.FormalizeCD, start, dur)
                end
            elseif b.FormalizeCD.Clear then
                pcall(b.FormalizeCD.Clear, b.FormalizeCD)
            end
        end
    end
    local ctype = e.ctype or it.ctype
    local r, g, bl = nil, nil, nil
    if B.Get("bags.slotcolors") then r, g, bl = B.SpecialColor(ctype) end
    if r then b.FormalizeSpecial:SetColor(r, g, bl, 1) end
    b.FormalizeSpecial:SetShown(r ~= nil)
    -- hovering a bag on a bag bar shows its slots
    local hb = B.highlightBag
    local inBag = true
    if hb ~= nil then
        inBag = false
        for _, m in ipairs(e.members or {}) do if m.bag == hb then inBag = true end end
        if e.empty or #(e.members or {}) == 0 then inBag = it.bag == hb end
    end
    local fits = B.Rules.fits
    b:SetAlpha(not inBag and 0.3 or fits and (e.empty or not fits(it)) and B.Rules.DIM or 1)
end
B.Paint = Paint

---------------------------------------------------------------------------
-- Bag buttons (the bag bar on the page and the one inside the bag window)
---------------------------------------------------------------------------
local BACKPACK_ICON = "Interface\\Buttons\\Button-Backpack-Up"
local KEYRING_ICON = "Interface\\Icons\\INV_Misc_Key_14"
local REAGENT_ICON = "Interface\\Icons\\INV_Misc_Bag_10_Green"
B.BLIZZ_BAG_BUTTONS = { "MainMenuBarBackpackButton", "CharacterBag0Slot", "CharacterBag1Slot", "CharacterBag2Slot",
    "CharacterBag3Slot", "CharacterReagentBag0Slot", "BagBarExpandToggle", "KeyRingButton" }

local function BagLabel(bag)
    if bag == D.BACKPACK then return "Backpack" end
    if bag == D.KEYRING then return "Keyring" end
    if bag == D.BANK then return "Bank" end
    if bag == D.REAGENTBANK then return "Reagent bank" end
    if bag == D.ReagentBag() then return "Reagent bag" end
    local inv = D.InvSlot(bag)
    if inv and GetInventoryItemLink then
        local ok, link = pcall(GetInventoryItemLink, "player", inv)
        if ok and link then return D.NameFromLink(link) or ("Bag " .. bag) end
    end
    return "Bag " .. bag
end
B.BagLabel = BagLabel

local function PutInto(bag)
    if not (CursorHasItem and CursorHasItem()) then return false end
    if bag == D.BACKPACK then
        if PutItemInBackpack then pcall(PutItemInBackpack) end
    elseif bag == D.KEYRING then
        if PutKeyInKeyRing then pcall(PutKeyInKeyRing) end
    else
        local inv = D.InvSlot(bag)
        if inv and PutItemInBag then pcall(PutItemInBag, inv) end
    end
    return true
end
B.PutInto = PutInto

local function BagFree(bag)
    local c = B.live and B.live[bag]
    if not c then return nil, nil end
    local free = 0
    for slot = 1, c.size do if not c.slots[slot] then free = free + 1 end end
    return free, c.size
end

local function InventoryFree()
    local free, total = 0, 0
    for bag, c in pairs(B.live or {}) do
        if c.kind == "bags" then
            total = total + c.size
            for slot = 1, c.size do if not c.slots[slot] then free = free + 1 end end
        end
    end
    return free, total
end
B.InventoryFree = InventoryFree

local function NewBagButton(parent, bar)
    local b = CreateFrame("Button", nil, parent)
    b:RegisterForClicks("LeftButtonUp", "RightButtonUp")
    b:RegisterForDrag("LeftButton")
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(b)
    hl:SetColorTexture(1, 1, 1, 0.12)
    Dress(b)
    b.FormalizeBar = bar
    b:SetScript("OnClick", function(self, button)
        if PutInto(self.FormalizeBag) then return end
        if bar.mode == "page" or button == "RightButton" then
            if B.IsOn() then B.Toggle() elseif ToggleAllBags then pcall(ToggleAllBags) end
        else
            B.FilterBag(bar.view, self.FormalizeBag)
        end
    end)
    b:SetScript("OnReceiveDrag", function(self) PutInto(self.FormalizeBag) end)
    b:SetScript("OnDragStart", function(self)
        local inv = D.InvSlot(self.FormalizeBag)
        if not inv then return end
        if PickupBagFromSlot then pcall(PickupBagFromSlot, inv) elseif PickupInventoryItem then pcall(PickupInventoryItem, inv) end
    end)
    b:SetScript("OnEnter", function(self)
        local bag = self.FormalizeBag
        local tt = Tooltip(self, "ANCHOR_TOP")
        if tt then
            local inv = D.InvSlot(bag)
            local shown = false
            if inv and tt.SetInventoryItem then
                local ok, has = pcall(tt.SetInventoryItem, tt, "player", inv)
                shown = ok and has ~= false
            end
            if not shown then tt:SetText(BagLabel(bag)) end
            local free, size = BagFree(bag)
            if free then tt:AddLine(free .. "/" .. size .. " free", TextColor()) end
            if bar.mode == "page" then
                tt:AddLine("Click: open the bags", Muted())
            else
                tt:AddLine("Click: show only this bag", Muted())
            end
            tt:Show()
        end
        B.SetHighlightBag(bag)
    end)
    b:SetScript("OnLeave", function() HideTooltip(); B.SetHighlightBag(nil) end)
    return b
end

local function UpdateBagButton(b, size)
    local bag = b.FormalizeBag
    SetFontSizes(b, size or 30)
    local tex, own
    if bag == D.BACKPACK then tex, own = BACKPACK_ICON, "backpack"
    elseif bag == D.KEYRING then tex, own = KEYRING_ICON, "keyring"
    else
        local inv = D.InvSlot(bag)
        if inv and GetInventoryItemTexture then
            local ok, t = pcall(GetInventoryItemTexture, "player", inv)
            if ok then tex = t end
        end
        if not tex and bag == D.ReagentBag() and D.NumSlots(bag) > 0 then tex, own = REAGENT_ICON, "reagent" end
    end
    -- Formalize's own pictures are vector (Media\Icons); a bag item's icon is the game's.
    if S.Style and S.Style.Icon then S.Style.Icon(b.FormalizeIcon, own, tex) else b.FormalizeIcon:SetTexture(tex) end
    if tex then b.FormalizeIcon:Show() else b.FormalizeIcon:Hide() end
    local inv = D.InvSlot(bag)
    local locked = inv and IsInventoryItemLocked and IsInventoryItemLocked(inv)
    if b.FormalizeIcon.SetDesaturated then pcall(b.FormalizeIcon.SetDesaturated, b.FormalizeIcon, locked and true or false) end
    local free = BagFree(bag)
    if b.FormalizeBar.mode == "page" and bag == D.BACKPACK then free = InventoryFree() end
    b.FormalizeCount:SetText(free and tostring(free) or "")
    b.FormalizeCount:SetTextColor(Muted())
    local c = B.live and B.live[bag]
    local r, g, bl = nil, nil, nil
    if c and B.Get("bags.slotcolors") then r, g, bl = B.SpecialColor(c.type) end
    if r then b.FormalizeSpecial:SetColor(r, g, bl, 1) end
    b.FormalizeSpecial:SetShown(r ~= nil)
    local view = b.FormalizeBar.view
    local active = view and view.bagFilter == bag
    if active then b.FormalizeActive:SetColor(Accent()) end
    b.FormalizeActive:SetShown(active and true or false)
end

local pageBars, windowBars = {}, {}
B.pageBars = pageBars

-- Which bags a bar shows.
local function BarBags(bar)
    local list = {}
    if bar.mode == "page" then
        if D.NumSlots(D.KEYRING) > 0 then list[#list + 1] = D.KEYRING end
        local rb = D.ReagentBag()
        if rb then list[#list + 1] = rb end
        for i = D.NumBagSlots(), 1, -1 do list[#list + 1] = D.BACKPACK + i end
        list[#list + 1] = D.BACKPACK
        return list
    end
    local spec = bar.view and bar.view.spec
    for _, bag in ipairs(spec and spec.bags or {}) do
        if bag ~= D.BANK and bag ~= D.REAGENTBANK and (bag == D.BACKPACK or bag == D.KEYRING or D.InvSlot(bag)) then
            if bag ~= D.KEYRING or D.NumSlots(D.KEYRING) > 0 then list[#list + 1] = bag end
        end
    end
    return list
end

function B.LayoutBagBar(bar)
    local bags = BarBags(bar)
    local n = #bags
    local w, h = bar.w or 100, bar.h or 30
    local vertical = h > w * 1.5
    local gap = 3
    local size
    if vertical then size = math.min(w, (h - (n - 1) * gap) / math.max(1, n))
    else size = math.min(h, (w - (n - 1) * gap) / math.max(1, n)) end
    size = math.max(12, math.floor(size))
    local span = n * size + (n - 1) * gap
    for i, bag in ipairs(bags) do
        local b = bar.buttons[i] or NewBagButton(bar.host, bar)
        bar.buttons[i] = b
        b.FormalizeBag = bag
        b:ClearAllPoints()
        b:SetSize(size, size)
        if vertical then
            b:SetPoint("TOPLEFT", bar.host, "TOPLEFT", math.floor((w - size) / 2), -(math.floor((h - span) / 2) + (i - 1) * (size + gap)))
        else
            b:SetPoint("TOPLEFT", bar.host, "TOPLEFT", math.floor((w - span) / 2) + (i - 1) * (size + gap), -math.floor((h - size) / 2))
        end
        b:Show()
        UpdateBagButton(b, size)
    end
    for i = n + 1, #bar.buttons do bar.buttons[i]:Hide() end
    bar.size = size
end

function B.UpdateBagBars()
    for _, bar in ipairs(pageBars) do if bar.host:IsShown() then B.LayoutBagBar(bar) end end
    for _, bar in ipairs(windowBars) do if bar.view and bar.view.frame and bar.view.frame:IsShown() then B.LayoutBagBar(bar) end end
end

function B.SetHighlightBag(bag)
    if B.highlightBag == bag then return end
    B.highlightBag = bag
    for _, v in ipairs(B.views or {}) do
        for b in pairs(v.used or {}) do if b.FormalizeEntry then Paint(b, b.FormalizeEntry, v.slotSize) end end
    end
end

---------------------------------------------------------------------------
-- Views: one per window (the main one in the design's Bag Window or a standalone
-- window; extra ones for separated reagents / keys / bank / single bags)
---------------------------------------------------------------------------
local hosts, hostsByFrame = {}, {}
B.hosts = hosts
local windows = {}
B.windows = windows
B.views = {}
local viewCache = {}
B.query = ""

local function CurrentCharKey()
    local c = B.Get("bags.character")
    if type(c) ~= "string" or c == "" or not D.DB().chars[c] then return D.CharKey() end
    return c
end
B.CurrentCharKey = CurrentCharKey

local function Concat(...)
    local out = {}
    for i = 1, select("#", ...) do
        local t = select(i, ...)
        if type(t) == "table" then for _, v in ipairs(t) do out[#out + 1] = v end
        elseif t ~= nil and t ~= false then out[#out + 1] = t end
    end
    return out
end

local function KeysFilter(it) return it.flag == "keys" or it.bag == D.KEYRING end
local function KeyringEmpty(c) return c.type == "keyring" end

-- The windows to show for the current settings: { { id, title, bags, filter, emptyFilter }, ... }
function B.ComputeSpecs()
    local sep = B.Get("bags.separate") or "none"
    local reagentSep = sep == "reagent" or sep == "both"
    local keysSep = sep == "keys" or sep == "both"
    local onebag = B.Get("bags.onebag") ~= false
    local loc = B.Get("bags.location") or "bags"
    local inv, rb, kr = D.InventoryBags(), D.ReagentBag(), D.KEYRING
    local bank, rbank = D.BankBags(), D.REAGENTBANK
    local specs = {}
    local main = { id = "main", title = "Bags" }
    if loc == "bank" then
        main.bags, main.title = Concat(bank, not reagentSep and rbank), "Bank"
    elseif loc == "reagentbank" then
        main.bags, main.title = { rbank }, "Reagent bank"
    elseif loc == "keys" then
        main.bags, main.title, main.filter, main.emptyFilter = Concat(inv, rb, kr), "Keys", KeysFilter, KeyringEmpty
    elseif loc == "all" then
        main.bags, main.title = Concat(inv, rb, kr, bank, rbank), "All items"
    else
        loc = "bags"
        main.bags = Concat(inv, not reagentSep and rb, not keysSep and kr)
    end
    specs[1] = main
    if loc == "bags" then
        if not onebag then
            main.bags, main.title = { D.BACKPACK }, "Backpack"
            for i = 1, D.NumBagSlots() do
                specs[#specs + 1] = { id = "bag" .. i, bags = { D.BACKPACK + i }, title = BagLabel(D.BACKPACK + i), single = true }
            end
            if rb and not reagentSep then specs[#specs + 1] = { id = "rbag", bags = { rb }, title = "Reagent bag", single = true } end
            if not keysSep then specs[#specs + 1] = { id = "keyring", bags = { kr }, title = "Keyring", single = true } end
        end
        if reagentSep and (rb or B.bankOpen) then
            specs[#specs + 1] = { id = "reagent", bags = Concat(rb, B.bankOpen and rbank), title = "Reagents" }
        end
        if keysSep then specs[#specs + 1] = { id = "keys", bags = { kr }, title = "Keys" } end
        if B.bankOpen then
            specs[#specs + 1] = { id = "bank", bags = Concat(bank, not reagentSep and rbank), title = "Bank" }
        end
    end
    return specs
end

-- The containers of a spec: live ones for this character, saved ones otherwise.
local function ContainersFor(spec, charKey)
    local list = {}
    local current = charKey == D.CharKey()
    for _, bag in ipairs(spec.bags or {}) do
        local c
        local kind = D.KindOf(bag)
        local liveOK = kind == "bags" or kind == "keys" or B.bankOpen
        if current and liveOK and B.live and B.live[bag] then
            c = B.live[bag]
        elseif current and B.live and (kind == "bags" or kind == "keys" or B.bankOpen) then
            c = nil   -- (no bag in that slot)
        else
            c = D.LoadSaved(charKey, bag)
        end
        if c and (c.size or 0) > 0 then list[#list + 1] = c end
    end
    return list
end
B.ContainersFor = ContainersFor

-- The design's Bag Window in use (newest active design), or nil.
function B.CurrentHost()
    local best, bestOrder
    for _, h in ipairs(hosts) do
        local layout, def = h.layout, h.def
        local inUse = S.IsActive and S.IsActive(layout) and not def.FormalizeSuppressed and not def.FormalizeFaulted
            and not (S.IsParentOff and S.IsParentOff(h.key, def))
        if inUse then
            local o = (FormalizeDB and FormalizeDB.activeOrder and tonumber(FormalizeDB.activeOrder[layout.key])) or 0
            if not best or o > bestOrder then best, bestOrder = h, o end
        end
    end
    return best
end

function B.HostByKey(key)
    for _, h in ipairs(hosts) do if h.key == key then return h end end
    return nil
end

-- scroll area with a thin kit scrollbar
local function MakeScroll(v, area)
    local sf = CreateFrame("ScrollFrame", nil, area)
    sf:SetPoint("TOPLEFT", area, "TOPLEFT", 0, 0)
    sf:SetPoint("BOTTOMRIGHT", area, "BOTTOMRIGHT", 0, 0)
    local content = CreateFrame("Frame", nil, sf)
    content:SetSize(10, 10)
    if sf.SetScrollChild then sf:SetScrollChild(content) end
    sf:EnableMouseWheel(true)
    local track = CreateFrame("Frame", nil, area)
    track:SetPoint("TOPRIGHT", area, "TOPRIGHT", -1, -2)
    track:SetPoint("BOTTOMRIGHT", area, "BOTTOMRIGHT", -1, 2)
    track:SetWidth(SCROLLBAR - 3)
    track:SetFrameLevel(sf:GetFrameLevel() + 20)
    Art(track, "scrollbar.track")
    local thumb = CreateFrame("Frame", nil, track)
    thumb:SetWidth(SCROLLBAR - 3)
    thumb:SetHeight(20)
    thumb:SetPoint("TOP", track, "TOP", 0, 0)
    Art(thumb, "scrollbar.thumb")
    thumb:EnableMouse(true)
    track:Hide()
    v.scroll, v.content, v.track, v.thumb = sf, content, track, thumb
    local function SetScroll(value)
        local max = v.scrollMax or 0
        value = Clamp(value, 0, max)
        if sf.SetVerticalScroll then sf:SetVerticalScroll(value) end
        v.scrollValue = value
        local th = track.GetHeight and track:GetHeight() or 0
        th = (th and th > 0) and th or (v.visibleH or 100)
        local h = math.max(16, th * (v.visibleH or 1) / math.max(1, (v.visibleH or 1) + max))
        thumb:SetHeight(h)
        thumb:ClearAllPoints()
        thumb:SetPoint("TOP", track, "TOP", 0, -((th - h) * (max > 0 and value / max or 0)))
    end
    v.SetScroll = SetScroll
    sf:SetScript("OnMouseWheel", function(_, delta)
        SetScroll((v.scrollValue or 0) - delta * ((v.slotSize or 36) + GAP) * 2)
    end)
    thumb:SetScript("OnMouseDown", function()
        local _, y = GetCursorPosition()
        thumb.drag = { y = y, value = v.scrollValue or 0 }
    end)
    thumb:SetScript("OnMouseUp", function() thumb.drag = nil end)
    thumb:SetScript("OnHide", function() thumb.drag = nil end)
    thumb:SetScript("OnUpdate", function()
        if not thumb.drag or not thumb:IsVisible() then return end
        if IsMouseButtonDown and not IsMouseButtonDown() then thumb.drag = nil return end   -- (released out of sight)
        local _, y = GetCursorPosition()
        local scale = thumb:GetEffectiveScale() or 1
        local th = track:GetHeight() or 1
        local max = v.scrollMax or 0
        local dy = (thumb.drag.y - y) / scale
        local travel = math.max(1, th - (thumb:GetHeight() or 16))
        SetScroll(thumb.drag.value + dy * max / travel)
    end)
end
B.MakeScroll = MakeScroll

local function SortLabel()
    local cur = B.Get("bags.sort")
    for _, s in ipairs(F.SORTS) do if s.value == cur then return "Sort: " .. s.label end end
    return "Sort"
end
local function SortItems()
    local items = {}
    for _, s in ipairs(F.SORTS) do
        items[#items + 1] = { text = s.label, checked = function() return B.Get("bags.sort") == s.value end,
            func = function() B.Set("bags.sort", s.value) end }
    end
    return items
end

local LOCATIONS = { { value = "bags", label = "Bags" }, { value = "bank", label = "Bank" },
    { value = "reagentbank", label = "Reagent bank" }, { value = "keys", label = "Keys" }, { value = "all", label = "All" } }
local function LocationLabel()
    local cur = B.Get("bags.location")
    for _, l in ipairs(LOCATIONS) do if l.value == cur then return l.label end end
    return "Bags"
end
local function HasContainer(bag)
    if D.NumSlots(bag) > 0 then return true end
    local ch = D.CharData(CurrentCharKey())
    return ch ~= nil and ch.containers[bag] ~= nil
end
local function LocationItems()
    local items = {}
    for _, l in ipairs(LOCATIONS) do
        local ok = true
        if l.value == "reagentbank" then ok = HasContainer(D.REAGENTBANK) end
        if l.value == "keys" then ok = HasContainer(D.KEYRING) or true end
        if ok then
            items[#items + 1] = { text = l.label, checked = function() return B.Get("bags.location") == l.value end,
                func = function() B.Set("bags.location", l.value) end }
        end
    end
    return items
end

local function CharLabel()
    local key = CurrentCharKey()
    local ch = D.CharData(key)
    local name = ch and ch.name or key
    if type(name) == "string" then name = name:match("^(%S+)") or name end
    return name or "Character"
end
local function CharItems()
    local items = { { text = "Switch character", isTitle = true } }
    local cur = CurrentCharKey()
    for _, c in ipairs(D.Characters()) do
        local label = tostring(c.name) .. (c.realm and c.realm ~= "" and (" (" .. c.realm .. ")") or "")
        if c.key == D.CharKey() then label = label .. " - you" end
        items[#items + 1] = { text = label, checked = function() return CurrentCharKey() == c.key end,
            tooltip = D.MoneyString(c.money or 0),
            func = function() B.Set("bags.character", c.key == D.CharKey() and "" or c.key) end }
    end
    if cur ~= D.CharKey() then
        items[#items + 1] = { text = "Forget this character", func = function()
            D.DB().chars[cur] = nil
            B.Set("bags.character", "")
        end }
    end
    return items
end

local function Toggle(key, text)
    return { text = text, keepOpen = true, checked = function() return B.Get(key) and true or false end,
        func = function() B.Set(key, not B.Get(key)) end }
end

local function SectionItems()
    local order, off = F.ParseOrder(B.Get("bags.sectionorder"))
    local items = { { text = "Click: on/off. Right-click: move up", isTitle = true } }
    for i, k in ipairs(order) do
        items[#items + 1] = { text = F.LABEL[k] or k, keepOpen = true, checked = not off[k], func = function(button)
            local o2, off2 = F.ParseOrder(B.Get("bags.sectionorder"))
            if button == "RightButton" then
                for j, kk in ipairs(o2) do
                    if kk == k and j > 1 then o2[j], o2[j - 1] = o2[j - 1], o2[j] break end
                end
            else
                off2[k] = not off2[k] or nil
            end
            B.Set("bags.sectionorder", F.FormatOrder(o2, off2))
            -- redraw this submenu with the new order
            S.After(0, function()
                local m = menuFrames[2]
                if m and m:IsShown() then Menu.Open(m.anchor, SectionItems(), 2) end
            end)
        end }
        local _ = i
    end
    items[#items + 1] = { text = "Reset order", func = function() B.Set("bags.sectionorder", "") end }
    return items
end

local function NumberItems(key, values)
    local items = {}
    for _, n in ipairs(values) do
        items[#items + 1] = { text = tostring(n), checked = function() return tonumber(B.Get(key)) == n end,
            func = function() B.Set(key, n) end }
    end
    return items
end

local function SettingsItems()
    local separate = {}
    for _, c in ipairs(SPECS[2][2].choices) do
        separate[#separate + 1] = { text = c.label, checked = function() return B.Get("bags.separate") == c.value end,
            func = function() B.Set("bags.separate", c.value) end }
    end
    return {
        Toggle("bags.sections", "Sections"),
        Toggle("bags.twocolumns", "Sections in two columns"),
        Toggle("bags.virtualstack", "Stack items on one slot"),
        Toggle("bags.autofill", "Fill special bags first"),
        Toggle("bags.slotcolors", "Colour special bag slots"),
        Toggle("bags.newglow", "Glow on new items"),
        Toggle("bags.itemlevel", "Item level"),
        Toggle("bags.quality", "Quality borders"),
        Toggle("bags.junkbutton", "Sell junk button"),
        Toggle("bags.onebag", "All bags in one window"),
        { text = "Separate windows", sub = separate },
        { text = "Columns", sub = function() return NumberItems("bags.columns", { 6, 8, 10, 12, 14, 16, 18, 20, 24 }) end },
        { text = "Slot size", sub = function() return NumberItems("bags.slotsize", { 28, 32, 36, 40, 44, 48 }) end },
        { text = "Sections order", sub = SectionItems },
        { text = "All bag settings", func = function() Menu.CloseAll(); S.Settings.OpenFor("bags") end },
    }
end
B.SettingsItems = SettingsItems

-- Junk at a vendor
local function JunkList()
    local list, value = {}, 0
    for bag, c in pairs(B.live or {}) do
        if c.kind == "bags" then
            for slot = 1, c.size do
                local it = c.slots[slot]
                if it and it.quality == 0 and not it.quest and not it.locked and not it.noValue and (tonumber(it.sellPrice) or 0) > 0
                    and not (B.setIDs and B.setIDs[it.id]) and not D.Refundable(bag, slot) then
                    list[#list + 1] = it
                    value = value + it.sellPrice * (it.count or 1)
                end
            end
        end
    end
    table.sort(list, function(a, b) return (a.count or 1) < (b.count or 1) end)   -- the smallest stacks first
    return list, value
end

function B.SellJunk()
    if not B.merchantOpen or B.selling or InCombatLockdown() then return 0 end
    local list = JunkList()
    if #list == 0 then return 0 end
    B.selling = true
    -- one at a time (the server drops what comes too fast), and only what left its slot counts as sold
    local i, waited = 0, 0
    local function holds(it)
        local now = D.SlotInfo(it.bag, it.slot)
        return now and now.id == it.id and now or nil
    end
    local function report()
        local sold, value, pending = 0, 0, false
        for n = 1, i do
            local it = list[n]
            local now = holds(it)
            if not now then sold, value = sold + 1, value + it.sellPrice * (it.count or 1)
            elseif now.locked then pending = true end
        end
        waited = waited + 1
        if pending and waited < 20 then S.After(0.1, report) return end
        B.selling = nil
        if sold > 0 then S.Print(string.format("Sold %d junk item%s for %s.", sold, sold == 1 and "" or "s", D.MoneyString(value))) end
        if sold < #list then S.Print(string.format("%d junk item%s could not be sold.", #list - sold, #list - sold == 1 and "" or "s")) end
    end
    local function step()
        if i >= #list or not B.merchantOpen or InCombatLockdown() or (CursorHasItem and CursorHasItem()) then return S.After(0.1, report) end
        i = i + 1
        local now = holds(list[i])
        if now and not now.locked then D.Use(list[i].bag, list[i].slot) end
        S.After(0.08, step)
    end
    step()
    return #list
end

-- tools row: [search][free] ... [junk][sort][location][character][options]
local function BuildTools(v, host, withSearch)
    v.toolsHost = host
    v.sortDD = Dropdown(host, SortLabel, SortItems)
    v.locDD = Dropdown(host, LocationLabel, LocationItems)
    v.charDD = Dropdown(host, CharLabel, CharItems)
    v.gear = PushButton(host, "", function(self)
        if Menu.IsOpenFor(self) then Menu.CloseAll() else Menu.Open(self, SettingsItems()) end
    end, { "settings", "Interface\\Icons\\INV_Misc_Gear_01" })   -- { vector icon, game picture without SVG }
    v.junk = PushButton(host, "Sell junk", function() B.SellJunk() end)
    v.junk:Hide()
    -- the game's own bank window (bank tabs, buying slots), tucked away while the bank shows here
    v.bankWin = PushButton(host, "Bank window", function() B.ToggleBlizzardBank() end)
    v.bankWin:Hide()
    if withSearch then v.searchHost = host end
end

local function LayoutTools(v, w, h)
    local host = v.toolsHost
    if not host then return end
    h = math.max(16, math.min(h or TOOLS_H, 24))
    local y = -math.floor(((v.toolsH or h) - h) / 2)
    local widths = { gear = h, char = 92, loc = 78, sort = 104, junk = 72, bank = 86 }
    local showJunk = B.merchantOpen and B.Get("bags.junkbutton") and (#(JunkList()) > 0)
    local showBank = B.bankOpen and B.bankReady and v.bankWin ~= nil
    local need = widths.gear + widths.char + widths.loc + widths.sort + 4 * 4 + (showJunk and (widths.junk + 4) or 0)
        + (showBank and (widths.bank + 4) or 0)
    local searchW = v.searchInTools and 120 or 0
    local scale = 1
    if need + searchW > w then scale = math.max(0.5, (w - searchW) / (need + searchW)) end
    local x = w
    local function place(b, bw)
        bw = math.floor(bw * scale)
        x = x - bw
        b:ClearAllPoints()
        b:SetPoint("TOPLEFT", host, "TOPLEFT", x, y)
        b:SetSize(bw, h)
        b:Show()
        x = x - 4
    end
    place(v.gear, widths.gear)
    place(v.charDD, widths.char)
    place(v.locDD, widths.loc)
    place(v.sortDD, widths.sort)
    if showJunk then
        local list = JunkList()
        v.junk.text:SetText("Sell junk (" .. #list .. ")")
        place(v.junk, widths.junk)
    else
        v.junk:Hide()
    end
    if v.bankWin then
        if showBank then place(v.bankWin, widths.bank) else v.bankWin:Hide() end
    end
    v.sortDD:Update(); v.locDD:Update(); v.charDD:Update()
    if v.searchBox and v.searchInTools then
        v.searchBox:ClearAllPoints()
        v.searchBox:SetPoint("TOPLEFT", host, "TOPLEFT", 0, y)
        v.searchBox:SetSize(math.max(40, x), h)
    end
end

local function BuildSearch(v, host, w, h)
    local eb = CreateFrame("EditBox", nil, host)
    eb:SetPoint("TOPLEFT", host, "TOPLEFT", 0, 0)
    eb:SetSize(math.max(40, w or 120), math.max(16, math.min(h or 22, 24)))
    if eb.SetAutoFocus then eb:SetAutoFocus(false) end
    SetFont(eb, 12, "")
    if eb.SetTextColor then eb:SetTextColor(TextColor()) end
    if eb.SetTextInsets then eb:SetTextInsets(6, 6, 0, 0) end
    Art(eb, "editbox")
    eb.hint = Text(eb, 11, "")
    eb.hint:SetPoint("LEFT", eb, "LEFT", 7, 0)
    eb.hint:SetText("Search")
    eb.hint:SetTextColor(Muted())
    eb:SetScript("OnTextChanged", function(self)
        local t = self:GetText() or ""
        if t ~= "" then self.hint:Hide() else self.hint:Show() end
        if t ~= B.query then
            B.query = t
            for _, other in ipairs(B.searchBoxes) do
                if other ~= self and (other:GetText() or "") ~= t then other:SetText(t) end
            end
            B.ScheduleLayout(0.05)
        end
    end)
    eb:SetScript("OnEscapePressed", function(self) self:SetText(""); self:ClearFocus() end)
    eb:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
    v.searchBox = eb
    B.searchBoxes = B.searchBoxes or {}
    table.insert(B.searchBoxes, eb)
    return eb
end
B.searchBoxes = {}

local function MoneyTooltip(self)
    local tt = Tooltip(self, "ANCHOR_TOP")
    if not tt then return end
    tt:SetText("Money")
    local total = 0
    for _, c in ipairs(D.Characters()) do
        tt:AddDoubleLine(tostring(c.name), D.MoneyString(c.money or 0), 1, 1, 1, 1, 1, 1)
        total = total + (c.money or 0)
    end
    tt:AddDoubleLine("Total", D.MoneyString(total), 1, 0.82, 0, 1, 1, 1)
    if S.Rates then pcall(S.Rates.AddGold, tt) end   -- gold per hour (Rates.lua)
    tt:Show()
end

local function BuildMoney(v, host, w, h)
    local f = CreateFrame("Frame", nil, host)
    f:SetPoint("TOPLEFT", host, "TOPLEFT", 0, 0)
    f:SetSize(math.max(20, w or 120), math.max(12, h or 20))
    f:EnableMouse(true)
    f.text = Text(f, 12, "")
    f.text:SetAllPoints(f)
    f.text:SetJustifyH("RIGHT")
    f:SetScript("OnEnter", MoneyTooltip)
    f:SetScript("OnLeave", HideTooltip)
    v.money = f
    return f
end

local function BuildCurrency(v, host, w, h)
    local f = CreateFrame("Frame", nil, host)
    f:SetPoint("TOPLEFT", host, "TOPLEFT", 0, 0)
    f:SetSize(math.max(20, w or 120), math.max(12, h or 20))
    f:EnableMouse(true)
    f.text = Text(f, 12, "")
    f.text:SetAllPoints(f)
    f.text:SetJustifyH("CENTER")
    f:SetScript("OnEnter", function(self)
        local list = D.Currencies()
        if #list == 0 then return end
        local tt = Tooltip(self, "ANCHOR_TOP")
        if not tt then return end
        tt:SetText("Currencies")
        for _, c in ipairs(list) do tt:AddDoubleLine(c.name, tostring(c.count), 1, 1, 1, 1, 1, 1) end
        tt:Show()
    end)
    f:SetScript("OnLeave", HideTooltip)
    v.currency = f
    return f
end

local function BuildWindowBagBar(v, host, w, h)
    local bar = { host = host, w = w, h = h, buttons = {}, mode = "window", view = v }
    v.bagbar = bar
    windowBars[#windowBars + 1] = bar
    return bar
end

-- standalone window (index 1 = main)
local function SavePosition(win)
    local p, _, rp, x, y = win:GetPoint(1)
    if p then D.DB().windows[win:GetName() or "?"] = { p, rp, x, y } end
end

local function WindowHidden(self)
    -- the whole screen hidden (Alt-Z, a film) hides this too without closing it
    if self and self.IsShown and self:IsShown() then return end
    if B.isOpen and not B.closingNow then B.Close() end
end

local function Window(index)
    if windows[index] then return windows[index] end
    local name = index == 1 and "FormalizeBagsWindow" or ("FormalizeBagsWindow" .. index)
    local w = CreateFrame("Frame", name, UIParent)
    pcall(w.SetFrameStrata, w, "HIGH")
    if w.SetToplevel then pcall(w.SetToplevel, w, true) end
    w:EnableMouse(true)
    w:SetMovable(true)
    pcall(w.SetClampedToScreen, w, true)
    w:RegisterForDrag("LeftButton")
    w:SetScript("OnDragStart", function(self) self:StartMoving() end)
    w:SetScript("OnDragStop", function(self)
        self:StopMovingOrSizing()
        self.FormalizeMoved = true
        SavePosition(self)
    end)
    w:SetSize(400, 300)
    Art(w, "panel")
    local tb = CreateFrame("Frame", nil, w)
    tb:SetPoint("TOPLEFT", w, "TOPLEFT", 1, -1)
    tb:SetPoint("TOPRIGHT", w, "TOPRIGHT", -1, -1)
    tb:SetHeight(TITLE_H)
    Art(tb, "titlebar")
    w.FormalizeTitle = Text(tb, 13, "")
    w.FormalizeTitle:SetPoint("LEFT", tb, "LEFT", 8, 0)
    w.FormalizeTitle:SetJustifyH("LEFT")
    w.FormalizeFree = Text(tb, 11, "")
    w.FormalizeFree:SetPoint("RIGHT", tb, "RIGHT", -28, 0)
    w.FormalizeFree:SetTextColor(1, 1, 1)
    local close = CreateFrame("Button", nil, tb)
    close:SetSize(TITLE_H - 6, TITLE_H - 6)
    close:SetPoint("RIGHT", tb, "RIGHT", -3, 0)
    if HasPart("close") then
        Art(close, "close", true)
    else
        close.x = Text(close, 13, "")
        close.x:SetPoint("CENTER", close, "CENTER", 0, 0)
        close.x:SetText("x")
        close.x:SetTextColor(Muted())
    end
    local chl = close:CreateTexture(nil, "HIGHLIGHT")
    chl:SetAllPoints(close)
    chl:SetColorTexture(1, 1, 1, 0.12)
    close:SetScript("OnClick", function() B.Close() end)
    w.FormalizeClose = close
    w.FormalizeInset = CreateFrame("Frame", nil, w)
    Art(w.FormalizeInset, "inset")
    if index == 1 then
        w.FormalizeTools = CreateFrame("Frame", nil, w)
        w.FormalizeFoot = CreateFrame("Frame", nil, w)
    end
    local pos = D.DB().windows[name]
    if index == 1 then
        if type(pos) == "table" and pos[1] then
            w:SetPoint(pos[1], UIParent, pos[2] or pos[1], tonumber(pos[3]) or 0, tonumber(pos[4]) or 0)
            w.FormalizeMoved = true
        else
            w:SetPoint("BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", -60, 110)
        end
    end
    w:Hide()
    if UISpecialFrames then table.insert(UISpecialFrames, name) end
    w:HookScript("OnHide", WindowHidden)
    windows[index] = w
    return w
end
B.Window = Window

local function BuildWindowView(v, index)
    local w = Window(index)
    v.frame, v.standalone, v.index = w, true, index
    v.itemsArea = w.FormalizeInset
    MakeScroll(v, w.FormalizeInset)
    if index == 1 then
        BuildTools(v, w.FormalizeTools, true)
        v.searchInTools = true
        BuildSearch(v, w.FormalizeTools, 120, TOOLS_H)
        local foot = w.FormalizeFoot
        BuildCurrency(v, foot, 100, FOOT_H)
        BuildMoney(v, foot, 140, FOOT_H)
        v.footBag = Sub(foot, 0, 0, 100, FOOT_H)
        BuildWindowBagBar(v, v.footBag, 100, FOOT_H)
    end
end

local function BuildHostView(v, h)
    local f = h.frame
    v.frame, v.host = f, h
    local L = h.layers
    local area, aw, ah
    if L.bagitems then
        area, aw, ah = L.bagitems.lf, L.bagitems.l.w or 300, L.bagitems.l.h or 300
    else
        local def = h.def
        aw, ah = (def.w or 400) - 16, (def.h or 400) - 36 - 12
        area = Sub(f, 8, 36, aw, ah)
        area:SetFrameLevel(f.FormalizeTopLevel or (f:GetFrameLevel() + 20))
    end
    local top, bottom = 0, 0
    if not L.bagtools then
        v.toolsArea = Sub(area, 0, 0, aw, TOOLS_H)
        top = TOOLS_H + 3
    end
    if not L.bagmoney and not L.bagcurrency then
        v.footArea = Sub(area, 0, ah - FOOT_H, aw, FOOT_H)
        bottom = FOOT_H + 2
    end
    v.itemsArea = Sub(area, 0, top, aw, ah - top - bottom)
    v.areaW, v.areaH = aw, ah - top - bottom
    MakeScroll(v, v.itemsArea)
    local tl = L.bagtools
    local toolsHost = tl and tl.lf or v.toolsArea
    local toolsW = tl and (tl.l.w or 300) or aw
    v.toolsW, v.toolsH = toolsW, tl and (tl.l.h or TOOLS_H) or TOOLS_H
    BuildTools(v, toolsHost, not L.bagsearch)
    if L.bagsearch then
        BuildSearch(v, L.bagsearch.lf, L.bagsearch.l.w, L.bagsearch.l.h)
    else
        v.searchInTools = true
        BuildSearch(v, toolsHost, 120, TOOLS_H)
    end
    if L.bagmoney then BuildMoney(v, L.bagmoney.lf, L.bagmoney.l.w, L.bagmoney.l.h)
    elseif v.footArea then
        local m = BuildMoney(v, v.footArea, math.floor(aw / 2), FOOT_H)
        m:ClearAllPoints()
        m:SetPoint("TOPRIGHT", v.footArea, "TOPRIGHT", 0, 0)
    end
    if L.bagcurrency then BuildCurrency(v, L.bagcurrency.lf, L.bagcurrency.l.w, L.bagcurrency.l.h)
    elseif v.footArea then BuildCurrency(v, v.footArea, math.floor(aw / 2), FOOT_H) end
    if L.bagbar then BuildWindowBagBar(v, L.bagbar.lf, L.bagbar.l.w or 200, L.bagbar.l.h or 30) end
    -- the design's text look on its toolbar, search, money and currency parts (size, colour)
    for _, k in ipairs({ "bagtools", "bagsearch", "bagmoney", "bagcurrency" }) do
        if L[k] then B.ApplyTextLook(L[k].lf, L[k].l) end
    end
    -- Escape closes it
    if f.HookScript and not f.FormalizeBagsHooked then
        f.FormalizeBagsHooked = true
        f:HookScript("OnHide", function()
            if B.mainHostFrame == f then WindowHidden(f) end
        end)
    end
end

local function GetView(key, spec, host, index)
    local v = viewCache[key]
    if not v then
        v = { key = key, ro = {}, rows = {}, used = {} }
        if host then BuildHostView(v, host) else BuildWindowView(v, index) end
        viewCache[key] = v
    end
    v.spec = spec
    v.main = spec.id == "main"
    return v
end

local function ShowFrame(v)
    local f = v.frame
    if v.host then
        local key = f.FormalizeKey
        if S.opened then S.opened[key] = true end
        if not f:IsShown() and S.Render and S.Render.Position then pcall(S.Render.Position, f) end
        f.FormalizeOn = true
        B.mainHostFrame = f
        _G.FormalizeBagsHostWindow = f
    end
    local ok = pcall(f.Show, f)
    if not ok then S.Warn("bagscombat", "The bags can't be opened in combat on this client.") end
end

local function HideFrame(v)
    local f = v.frame
    if v.host then
        if S.opened then S.opened[f.FormalizeKey] = nil end
        f.FormalizeOn = false   -- closed again: hidden until opened
    end
    pcall(f.Hide, f)
end

function B.RebuildViews()
    B.viewsDirty = false
    local specs = B.ComputeSpecs()
    local host = B.CurrentHost()
    B.lastHost = host
    local new = {}
    for i, spec in ipairs(specs) do
        local key, v
        if i == 1 and host then
            key = "host:" .. tostring(host.key)
            v = GetView(key, spec, host)
        else
            local index = (i == 1) and 1 or i
            if host and i > 1 then index = i end
            v = GetView("win:" .. index, spec, nil, index)
        end
        new[#new + 1] = v
    end
    -- windows no longer used
    for _, old in ipairs(B.views) do
        local keep = false
        for _, v in ipairs(new) do if v == old then keep = true end end
        if not keep and old.frame:IsShown() then
            B.closingNow = true
            HideFrame(old)
            B.closingNow = false
        end
    end
    B.views = new
    return new
end

local function HeadingRow(v, i)
    local r = v.rows[i]
    if r then return r end
    r = CreateFrame("Button", nil, v.content)
    Art(r, "row")
    r.text = Text(r, 11, "")
    r.text:SetPoint("LEFT", r, "LEFT", 6, 0)
    r.text:SetJustifyH("LEFT")
    r.count = Text(r, 10, "")
    r.count:SetPoint("RIGHT", r, "RIGHT", -6, 0)
    r.count:SetTextColor(Muted())
    r:RegisterForClicks("LeftButtonUp")
    r:SetScript("OnClick", function(self)
        local db = D.DB()
        db.collapsed = db.collapsed or {}
        db.collapsed[self.FormalizeKey] = not db.collapsed[self.FormalizeKey] or nil
        B.LayoutAll()
    end)
    v.rows[i] = r
    return r
end

local claimed = {}

-- Lays out one view: sections, slots, scroll range, window size.
function B.LayoutView(v)
    local spec = v.spec
    local charKey = CurrentCharKey()
    local containers = ContainersFor(spec, charKey)
    v.containers = containers
    local order, off = F.ParseOrder(B.Get("bags.sectionorder"))
    local opts = {
        virtual = B.Get("bags.virtualstack") and true or false,
        sections = B.Get("bags.sections") and true or false,
        sort = B.Get("bags.sort"), query = B.query, order = order, off = off, setIDs = B.setIDs,
        filter = spec.filter, bagFilter = v.bagFilter,
    }
    local list = containers
    if spec.emptyFilter then
        -- (keys: only the keyring's empty slots count)
        list = {}
        for _, c in ipairs(containers) do
            if spec.emptyFilter(c) then list[#list + 1] = c
            else
                local copy = { bag = c.bag, size = 0, slots = {}, type = c.type, kind = c.kind, readonly = c.readonly }
                local extra = {}
                for slot = 1, c.size do if c.slots[slot] then extra[#extra + 1] = c.slots[slot] end end
                copy.size = #extra
                for i, it in ipairs(extra) do copy.slots[i] = it end
                copy.remapped = true
                list[#list + 1] = copy
            end
        end
    end
    local sections, stats = F.Build(list, opts)
    v.stats, v.sections = stats, sections
    -- claim the live bags this view shows
    for _, c in ipairs(containers) do
        if not c.readonly and not claimed[c.bag] then
            claimed[c.bag] = v
            local h = Holder(c.bag)
            if h:GetParent() ~= v.content then h:SetParent(v.content) end
            h:ClearAllPoints()
            h:SetPoint("TOPLEFT", v.content, "TOPLEFT", 0, 0)
            h:Show()
        end
    end
    local size = Clamp(B.Get("bags.slotsize"), 20, 64)
    v.slotSize = size
    local cols = Clamp(B.Get("bags.columns"), 1, 40)
    local availW
    if v.standalone then
        local most = 0
        for _, s in ipairs(sections) do most = most + #s.entries end
        if not v.main then cols = math.max(4, math.min(cols, most)) end
        availW = cols * (size + GAP) - GAP + 2 * PAD
    else
        availW = (v.areaW or 300) - SCROLLBAR
        local fit = math.floor((availW - 2 * PAD + GAP) / (size + GAP))
        cols = math.max(1, math.min(cols, fit))
    end
    local gridW = cols * (size + GAP) - GAP
    local x0 = math.floor((availW - gridW) / 2)
    local used, roUsed, rowsUsed = {}, 0, 0
    local db = D.DB()
    -- one or two columns of sections: each goes under the shorter one, so the order stays readable
    local lanes, laneCols, laneW = 1, cols, gridW
    if opts.sections and B.Get("bags.twocolumns") and cols >= 6 and #sections > 1 then
        lanes, laneCols = 2, math.floor((cols - 1) / 2)
        laneW = laneCols * (size + GAP) - GAP
    end
    local laneY = { PAD, PAD }
    local gridX = x0
    for _, s in ipairs(sections) do
        local lane = lanes == 2 and laneY[2] < laneY[1] and 2 or 1
        local y = laneY[lane]
        local x0 = lane == 2 and gridX + gridW - laneW or gridX
        local cols, gridW = laneCols, laneW
        local collapsed = opts.sections and db.collapsed and db.collapsed[s.key]
        if opts.sections then
            rowsUsed = rowsUsed + 1
            local r = HeadingRow(v, rowsUsed)
            r.FormalizeKey = s.key
            r:ClearAllPoints()
            r:SetPoint("TOPLEFT", v.content, "TOPLEFT", x0, -y)
            r:SetSize(gridW, HEAD_H)
            r.text:SetText((collapsed and "+ " or "") .. s.label)
            local n = 0
            for _, e in ipairs(s.entries) do n = n + (e.empty and 0 or 1) end
            r.count:SetText(s.key == "empty" and (stats.free .. (stats.specialTotal > 0 and " + " .. stats.specialFree or "")) or s.key == "others" and "" or tostring(n))
            r:Show()
            y = y + HEAD_H + 3
        end
        if not collapsed then
            for idx, e in ipairs(s.entries) do
                local col = (idx - 1) % cols
                local row = math.floor((idx - 1) / cols)
                local b
                local it = e.item
                if not it.readonly and claimed[it.bag] == v then
                    b = RealButton(it.bag, it.slot)
                    if not b then B.pendingLayout = true end
                end
                if not b then
                    roUsed = roUsed + 1
                    b = ReadOnlyButton(v, roUsed)
                end
                used[b] = true
                b:ClearAllPoints()
                b:SetPoint("TOPLEFT", v.content, "TOPLEFT", x0 + col * (size + GAP), -(y + row * (size + GAP)))
                b:SetSize(size, size)
                b:Show()
                Paint(b, e, size)
                if GameTooltip and GameTooltip.IsOwned and GameTooltip:IsOwned(b) and GameTooltip:IsShown() and not e.empty then
                    if b.UpdateTooltip then pcall(b.UpdateTooltip, b) else HideTooltip() end   -- (another item lies here now)
                end
            end
            y = y + math.ceil(#s.entries / cols) * (size + GAP) - GAP + SECTION_GAP
        end
        laneY[lane] = y
    end
    local y = math.max(laneY[1], laneY[2])
    if #sections == 0 then
        v.emptyText = v.emptyText or Text(v.content, 12, "")
        v.emptyText:ClearAllPoints()
        v.emptyText:SetPoint("TOP", v.content, "TOP", 0, -20)
        v.emptyText:SetWidth(math.max(100, availW - 20))
        local msg = "Nothing here."
        if B.query ~= "" then msg = "No items match \"" .. B.query .. "\"."
        elseif #containers == 0 then
            local loc = spec.id == "bank" or B.Get("bags.location") == "bank" or B.Get("bags.location") == "reagentbank"
            msg = loc and "Visit a bank once to see it here." or "Nothing saved for this character yet."
        end
        v.emptyText:SetText(msg)
        v.emptyText:Show()
        y = y + 60
    elseif v.emptyText then
        v.emptyText:Hide()
    end
    -- everything else of this view is hidden (virtual stack members, collapsed sections, old slots)
    for _, b in pairs(real) do
        if claimed[b.FormalizeBag] == v and not used[b] then b:Hide() end
    end
    for i = roUsed + 1, #v.ro do v.ro[i]:Hide() end
    for i = rowsUsed + 1, #v.rows do v.rows[i]:Hide() end
    v.used = used
    local contentH = y + PAD
    v.content:SetSize(availW, contentH)
    -- window size (standalone) and scroll range
    local visibleH
    if v.standalone then
        local w = v.frame
        local winW = math.max(availW + SCROLLBAR + 2 * BORDER, v.main and 430 or 180)
        local headerH = TITLE_H + 2 + (v.main and (TOOLS_H + 4) or 0)
        local footH = v.main and (FOOT_H + 4) or 0
        local screenH = (UIParent and UIParent.GetHeight and UIParent:GetHeight()) or 1080
        local maxH = math.max(160, screenH * 0.7 - headerH - footH)
        visibleH = math.min(contentH, maxH)
        local winH = headerH + visibleH + footH + BORDER * 2
        w:SetSize(winW, winH)
        local inset = w.FormalizeInset
        inset:ClearAllPoints()
        inset:SetPoint("TOPLEFT", w, "TOPLEFT", BORDER, -headerH)
        inset:SetSize(winW - 2 * BORDER, visibleH)
        local innerW = winW - 2 * BORDER
        if innerW > availW + SCROLLBAR then
            -- centre the grid in a wider window
            v.content:SetSize(innerW - SCROLLBAR, contentH)
            local shift = math.floor((innerW - SCROLLBAR - availW) / 2)
            if shift > 0 then
                for b in pairs(used) do
                    local p, rel, rp, bx, by = b:GetPoint(1)
                    if p then b:ClearAllPoints(); b:SetPoint(p, rel, rp, (bx or 0) + shift, by) end
                end
                for i = 1, rowsUsed do
                    local r = v.rows[i]
                    local p, rel, rp, bx, by = r:GetPoint(1)
                    if p then r:ClearAllPoints(); r:SetPoint(p, rel, rp, (bx or 0) + shift, by) end
                end
            end
        end
        local charKey2 = CurrentCharKey()
        local who = ""
        if charKey2 ~= D.CharKey() then
            local ch = D.CharData(charKey2)
            who = (ch and ch.name or charKey2) .. " - "
        end
        w.FormalizeTitle:SetText(who .. (spec.title or "Bags"))
        w.FormalizeFree:SetText(stats.free .. "/" .. stats.total .. (stats.specialTotal > 0 and ("  +" .. stats.specialFree .. "/" .. stats.specialTotal) or ""))
        if v.main and w.FormalizeTools then
            w.FormalizeTools:ClearAllPoints()
            w.FormalizeTools:SetPoint("TOPLEFT", w, "TOPLEFT", BORDER + 2, -(TITLE_H + 4))
            w.FormalizeTools:SetSize(winW - 2 * BORDER - 4, TOOLS_H)
            LayoutTools(v, winW - 2 * BORDER - 4, TOOLS_H)
            local foot = w.FormalizeFoot
            foot:ClearAllPoints()
            foot:SetPoint("BOTTOMLEFT", w, "BOTTOMLEFT", BORDER + 2, BORDER)
            foot:SetSize(winW - 2 * BORDER - 4, FOOT_H)
            local fw = winW - 2 * BORDER - 4
            local nb = #BarBags(v.bagbar)
            local barW = math.min(math.floor(fw * 0.45), nb * (FOOT_H + 3))
            v.footBag:SetSize(barW, FOOT_H)
            v.bagbar.w, v.bagbar.h = barW, FOOT_H
            v.money:ClearAllPoints()
            v.money:SetPoint("TOPRIGHT", foot, "TOPRIGHT", 0, 0)
            v.money:SetSize(math.floor(fw * 0.3), FOOT_H)
            v.currency:ClearAllPoints()
            v.currency:SetPoint("TOPLEFT", foot, "TOPLEFT", barW + 8, 0)
            v.currency:SetSize(math.max(20, fw - barW - 8 - math.floor(fw * 0.3) - 4), FOOT_H)
        end
    else
        visibleH = v.areaH or 300
        if v.toolsHost then LayoutTools(v, v.toolsW or v.areaW or 300, v.toolsH or TOOLS_H) end
    end
    v.visibleH = visibleH
    v.scrollMax = math.max(0, contentH - visibleH)
    if v.track then
        if v.scrollMax > 0 then v.track:Show() else v.track:Hide() end
    end
    if v.SetScroll then v.SetScroll(v.scrollValue or 0) end
    if v.bagbar then B.LayoutBagBar(v.bagbar) end
    B.UpdateMoney(v)
    B.UpdateCurrency(v)
end

function B.LayoutAll()
    if B.protectedButtons and InCombatLockdown() then
        B.pendingLayout = true
        return
    end
    B.pendingLayout = false
    if B.viewsDirty then B.RebuildViews() end
    for k in pairs(claimed) do claimed[k] = nil end
    for _, v in ipairs(B.views) do
        local ok, err = pcall(B.LayoutView, v)
        if not ok then S.Warn("bagslayout", "Bags: could not lay out a window: " .. tostring(err)) end
    end
    for bag, h in pairs(holders) do
        if not claimed[bag] and h:GetParent() ~= hiddenFrame then h:SetParent(hiddenFrame) end
    end
    for _, v in ipairs(B.views) do v.pinned = nil end
    B.PinLevels()
    -- extra windows sit to the left of the main one, in a row
    local prev = B.views[1] and B.views[1].frame
    for i = 2, #B.views do
        local w = B.views[i].frame
        if not w.FormalizeMoved then
            w:ClearAllPoints()
            w:SetPoint("BOTTOMRIGHT", prev, "BOTTOMLEFT", -8, 0)
        end
        prev = w
    end
end

function B.FilterBag(v, bag)
    if not v then return end
    if v.bagFilter == bag then v.bagFilter = nil else v.bagFilter = bag end
    B.LayoutAll()
end

function B.UpdateMoney(only)
    for _, v in ipairs(B.views) do
        if v.money and (not only or only == v) then
            local ch = D.CharData(CurrentCharKey())
            local m = ch and ch.money or 0
            if CurrentCharKey() == D.CharKey() and GetMoney then m = tonumber(GetMoney()) or m end
            v.money.text:SetText(D.MoneyString(m))
        end
    end
end

function B.UpdateCurrency(only)
    for _, v in ipairs(B.views) do
        if v.currency and (not only or only == v) then
            local parts = {}
            if CurrentCharKey() == D.CharKey() then
                for _, c in ipairs(D.Currencies()) do
                    local secret = issecretvalue and issecretvalue(c.count)   -- (may be shown, not worked with)
                    parts[#parts + 1] = (c.icon and ("|T" .. tostring(c.icon) .. ":0:0:0:0|t ") or "") .. (secret and c.count or Short(c.count))
                end
            end
            local all = parts[1] or ""
            for i = 2, #parts do all = all .. "  " .. parts[i] end
            v.currency.text:SetText(all)
        end
    end
end

---------------------------------------------------------------------------
-- Refresh, open / close
---------------------------------------------------------------------------
function B.IsOn()
    if D.DB().off then return false end
    if not S.built then return false end
    for _, l in ipairs(S.layouts or {}) do
        if S.IsActive(l) then return true end
    end
    return false
end

function B.Scan()
    B.live = D.ScanAll(B.bankOpen)
    B.Rules.CleanSplits(B.live)
    return B.live
end

D.moverSource = function()
    local out = {}
    local list = D.InventoryBags()
    local rb = D.ReagentBag()
    if rb then list[#list + 1] = rb end
    list[#list + 1] = D.KEYRING
    if B.bankOpen then
        for _, b in ipairs(D.BankBags()) do list[#list + 1] = b end
        list[#list + 1] = D.REAGENTBANK
    end
    for _, bag in ipairs(list) do
        local c = D.ScanContainer(bag)
        if c then out[bag] = c end
    end
    return out
end

function B.Refresh()
    if not B.IsOn() then return end
    B.Scan()
    B.setIDs = D.SetItemIDs()
    if B.isOpen then B.LayoutAll() end
    B.UpdateBagBars()
    B.Warm()
    if not D.MoverRunning() then
        for k in pairs(D.failed) do D.failed[k] = nil end
        if not InCombatLockdown() then D.KickMover({ autofill = B.Get("bags.autofill") and true or false }) end
    end
end

local scheduled = false
function B.ScheduleRefresh(delay)
    if scheduled then return end
    scheduled = true
    S.After(delay or 0.05, function()
        scheduled = false
        B.Refresh()
    end)
end

local layoutScheduled = false
function B.ScheduleLayout(delay)
    if layoutScheduled then return end
    layoutScheduled = true
    S.After(delay or 0, function()
        layoutScheduled = false
        if B.viewsDirty and B.isOpen then
            B.RebuildViews()
            for _, v in ipairs(B.views) do ShowFrame(v) end
        end
        if B.isOpen then B.LayoutAll() end
        B.UpdateBagBars()
    end)
end

local glowDriver = CreateFrame("Frame")
glowDriver:Hide()
local glowT = 0
glowDriver:SetScript("OnUpdate", function(self, elapsed)
    if not self:IsShown() then return end
    glowT = glowT + (elapsed or 0)
    B.PinLevels()
    local a = 0.55 + 0.45 * math.sin(glowT * 3)
    for b in pairs(glowing) do
        if b.FormalizeGlow and b:IsVisible() then b.FormalizeGlow:SetAlpha(a); b.FormalizeGlowFill:SetAlpha(a) end
    end
end)

function B.Open()
    if not B.IsOn() then return false end
    B.EnsureInit()
    -- always your own bags first, whatever was looked at last
    if not B.isOpen and (B.Get("bags.character") ~= "" or B.Get("bags.location") ~= "bags") then
        B.Set("bags.character", "")
        B.Set("bags.location", "bags")
        B.viewsDirty = true
    end
    if B.viewsDirty or #B.views == 0 or B.CurrentHost() ~= B.lastHost then B.RebuildViews() end
    B.isOpen = true
    B.Scan()
    B.setIDs = D.SetItemIDs()
    B.LayoutAll()
    for _, v in ipairs(B.views) do ShowFrame(v) end
    glowDriver:Show()
    B.UpdateBagBars()
    if B.bankOpen and B.bankReady then B.TuckBlizzardBank(true) end   -- (opened anew at the bank)
    return true
end

function B.Close(fromBlizzard)
    local was = B.isOpen
    B.isOpen = false
    B.closingNow = true
    -- closing the one-bag at the bank ends the visit: the game closes its own window, still out of sight
    if was and B.bankOpen and B.BlizzardBankTucked and B.BlizzardBankTucked() and not fromBlizzard then
        local CB = _G.C_Bank
        local bye = type(CB) == "table" and CB.CloseBankFrame or _G.CloseBankFrame
        if type(bye) == "function" then pcall(bye) end
    end
    for _, v in ipairs(B.views) do
        if v.frame:IsShown() then HideFrame(v) end
        if v.searchBox and v.searchBox.ClearFocus then pcall(v.searchBox.ClearFocus, v.searchBox) end
    end
    B.closingNow = false
    Menu.CloseAll()
    glowDriver:Hide()
    if was then
        B.Scan()   -- (and every slot is read again on closing)
        D.AcknowledgeNew(B.live)
        if not fromBlizzard and CloseAllBags then
            B.syncing = true
            pcall(CloseAllBags)
            B.syncing = false
        end
    end
    B.UpdateBagBars()
end

function B.Toggle()
    if B.isOpen then B.Close() else B.Open() end
end

-- Blizzard's bag functions call each other (ToggleAllBags opens bags one by one...):
-- collect what was asked during this frame and act once.
local intents = {}
local intentScheduled = false
local function Resolve()
    intentScheduled = false
    local i = intents
    intents = {}
    if not B.IsOn() then return end
    if i.toggle then B.openedBy = nil B.Toggle()
    elseif i.open then if not B.isOpen then B.openedBy = i.by B.Open() end
    elseif i.close then if B.isOpen then B.Close(true) end end
end
-- by = the window that asks (the mailbox, a shop ...). As in the game, a window closes the bags only when it opened them:
-- bags you had open yourself stay open.
function B.Request(what, by)
    if B.syncing or not B.IsOn() then return end
    if by and what == "close" and by ~= B.openedBy then intents.close = nil return end
    if by and what == "open" then intents.by = by end
    intents[what] = true
    if not intentScheduled then
        intentScheduled = true
        S.After(0, Resolve)
    end
end

---------------------------------------------------------------------------
-- Blizzard's bag frames: hidden (function kept) while the one-bag is on
---------------------------------------------------------------------------
local blizzParent = CreateFrame("Frame")
blizzParent:Hide()
blizzParent:SetAllPoints(UIParent)   -- (a bag opened in here keeps its place when it is let out)
local blizzHomes = {}
B.blizzHomes = blizzHomes

local function BlizzardBagFrames()
    local list = { "ContainerFrameCombinedBags" }
    for i = 1, (tonumber(_G.NUM_CONTAINER_FRAMES) or 13) do list[#list + 1] = "ContainerFrame" .. i end
    return list
end

local bagsWatched = setmetatable({}, { __mode = "k" })
local function HideBlizzardBags()
    for _, name in ipairs(BlizzardBagFrames()) do
        local fr = _G[name]
        if type(fr) == "table" and fr.SetParent and fr.GetParent and not blizzHomes[name] then
            if not (InCombatLockdown() and fr.IsProtected and fr:IsProtected()) then
                blizzHomes[name] = fr:GetParent() or UIParent
                pcall(fr.SetParent, fr, blizzParent)
                if hooksecurefunc and not bagsWatched[fr] then
                    bagsWatched[fr] = true   -- (side table: no keys written into Blizzard frames)
                    hooksecurefunc(fr, "SetParent", function(self, p)
                        if blizzHomes[name] and p ~= blizzParent and not InCombatLockdown() then
                            self:SetParent(blizzParent)
                        end
                    end)
                end
            end
        end
    end
end

local function RestoreBlizzardBags()
    for name, parent in pairs(blizzHomes) do
        blizzHomes[name] = nil
        local fr = _G[name]
        if fr and not (InCombatLockdown() and fr.IsProtected and fr:IsProtected()) then pcall(fr.SetParent, fr, parent) end
    end
end

-- The game's bank window (U1 1.5 / 1.6). Nothing of it is touched until the game has filled a bank
-- slot after opening (touching it earlier taints its first-open set-up, which then has
-- PurchaseBankTab() blocked). Then it is tucked away: shrunk to nothing and see-through, but still
-- shown, because its own OnHide ends the talk with the banker. "Bank window" in the one-bag brings it back (bank tabs, buying
-- slots), all of it Blizzard's own.
local bankHome
local bankPocket = CreateFrame("Frame", nil, UIParent)
bankPocket:SetAllPoints(UIParent)
bankPocket:SetScale(0.001)
bankPocket:SetAlpha(0)
B.bankPocket = bankPocket
function B.TuckBlizzardBank(on)
    local fr = _G.BankFrame
    if type(fr) ~= "table" or not fr.SetParent or InCombatLockdown() then return false end
    if on then
        if not bankHome then
            bankHome = fr:GetParent() or UIParent
            pcall(fr.SetParent, fr, bankPocket)
        end
    elseif bankHome then
        pcall(fr.SetParent, fr, bankHome)
        bankHome = nil
    end
    return true
end
-- The visit is over: it goes home once the game has closed it, never before (it would flash up on the screen).
local goingHome
function B.BankGoesHome()
    local fr = _G.BankFrame
    if not bankHome or type(fr) ~= "table" then return end
    if B.bankOpen then return end
    if not (fr.IsShown and fr:IsShown()) then B.TuckBlizzardBank(false) return end
    if goingHome or not fr.HookScript then return end
    goingHome = true
    fr:HookScript("OnHide", function() S.After(0, B.BankGoesHome) end)
end
function B.ToggleBlizzardBank()
    B.TuckBlizzardBank(not bankHome)
    -- (it was out of sight when the windows got their look: its size says something only now)
    if not bankHome and S.Skins and S.Skins.Generic and S.Skins.Generic.on then S.After(0, function() pcall(S.Skins.Generic.Reskin, _G.BankFrame) end) end
end
function B.BlizzardBankTucked() return bankHome ~= nil end
local bankHidden = {}
local function BankItemButtons()
    local list = {}
    for i = 1, (tonumber(_G.NUM_BANKGENERIC_SLOTS) or 28) do
        local b = _G["BankFrameItem" .. i]
        if type(b) == "table" then list[#list + 1] = b end
    end
    return list
end
local function HideBankItems()
    for _, b in ipairs(BankItemButtons()) do
        if not bankHidden[b] then
            bankHidden[b] = true
            pcall(b.SetAlpha, b, 0)
            pcall(b.EnableMouse, b, false)
        end
    end
end
-- A bank slot has updated since the bank opened: the game's bank set-up is done.
function B.IsBankBagId(bag)
    if bag == nil then return false end
    if bag == D.BANK or bag == D.REAGENTBANK then return true end
    for _, b in ipairs(D.BankBags and D.BankBags() or {}) do if b == bag then return true end end
    return false
end
function B.BankReady()
    if B.bankReady or not B.bankOpen then return end
    if InCombatLockdown() then
        if S.AfterCombat then S.AfterCombat("bank.ready", B.BankReady) end
        return
    end
    B.bankReady = true
    HideBankItems()
    if B.isOpen then B.TuckBlizzardBank(true)
    elseif S.Skins and S.Skins.Generic and _G.BankFrame and _G.BankFrame.IsShown and _G.BankFrame:IsShown() then
        pcall(S.Skins.Generic.Reskin, _G.BankFrame)
    end
    if B.LayoutAll then pcall(B.LayoutAll) end
end
-- The bank has slots to show: its set-up is done, on this visit or an earlier one.
function B.BankFilled()
    if B.bankReady or not B.bankOpen then return end
    for _, b in ipairs(D.BankBags()) do
        if (tonumber((D.NumSlots(b))) or 0) > 0 then return B.BankReady() end
    end
end

local function RestoreBankItems()
    for b in pairs(bankHidden) do
        bankHidden[b] = nil
        pcall(b.SetAlpha, b, 1)
        pcall(b.EnableMouse, b, true)
    end
end

local hooked = false
local function HookBlizzard()
    if hooked or not hooksecurefunc then return end
    hooked = true
    local function hook(name, what)
        if type(_G[name]) == "function" then
            hooksecurefunc(name, function(frame)
                local by
                if (name == "OpenAllBags" or name == "CloseAllBags") and type(frame) == "table" and frame.GetName then
                    local ok, n = pcall(frame.GetName, frame)
                    by = ok and type(n) == "string" and n or nil
                end
                B.Request(what, by)
            end)
        end
    end
    hook("ToggleAllBags", "toggle")
    hook("ToggleBackpack", "toggle")
    hook("ToggleBag", "toggle")
    hook("OpenAllBags", "open")
    hook("OpenBackpack", "open")
    hook("OpenBag", "open")
    hook("CloseAllBags", "close")
    hook("CloseBackpack", "close")
end

local initDone = false
function B.EnsureInit()
    if initDone then return end
    initDone = true
    DefineAll()
    HookBlizzard()
end

-- Designs were turned on/off (or the Bag Window parent): where to draw, on or off.
function B.OnDesignsChanged()
    B.EnsureInit()
    if B.IsOn() then
        HideBlizzardBags()
        if B.bankOpen then HideBankItems() end
    else
        if B.isOpen then B.Close(true) end
        RestoreBlizzardBags()
        RestoreBankItems()
        return
    end
    B.Restyle()
    if B.CurrentHost() ~= B.lastHost then
        B.viewsDirty = true
        if B.isOpen then
            B.RebuildViews()
            B.LayoutAll()
            for _, v in ipairs(B.views) do ShowFrame(v) end
        end
    end
    B.ScheduleRefresh(0.1)
end

---------------------------------------------------------------------------
-- Layers (called by Render.Layer for kinds bagitems, bagsearch, bagmoney,
-- bagcurrency, bagbar, bagtools and the page's bag bar `bags`)
---------------------------------------------------------------------------
B.LAYER_KINDS = { bagitems = true, bagsearch = true, bagmoney = true, bagcurrency = true, bagbar = true, bagtools = true,
    bags = true }

function B.BuildPageBagBar(lf, l)
    local bar = { host = lf, w = l.w or lf:GetWidth() or 100, h = l.h or lf:GetHeight() or 30, buttons = {}, mode = "page" }
    pageBars[#pageBars + 1] = bar
    lf.FormalizeBagBar = bar
    lf.FormalizeActivate = function(on)
        bar.active = on
        if on and B.IsOn() and S.Render and S.Render.HideBlizzard then
            pcall(S.Render.HideBlizzard, B.BLIZZ_BAG_BUTTONS)
        end
        if on then B.LayoutBagBar(bar) end
    end
    B.LayoutBagBar(bar)
    return bar
end

function B.BuildLayer(lf, layout, l, preview, kind)
    if S.Render and S.Render.MakeVector then
        local back = S.Render.MakeVector(lf, layout, l.svg, "BACKGROUND")
        lf.FormalizeBackArt = back
        if back then back:SetAllPoints(lf) end
    end
    if preview then return end
    if kind == "bags" then return B.BuildPageBagBar(lf, l) end
    local f = lf:GetParent()
    if not f or type(f.FormalizeDef) ~= "table" then return end
    if type(f.FormalizeDef.skin) == "table" then return end   -- a window skin can't hold the one-bag
    local h = hostsByFrame[f]
    if not h then
        h = { frame = f, layout = layout, def = f.FormalizeDef, key = f.FormalizeKey, layers = {} }
        hostsByFrame[f] = h
        hosts[#hosts + 1] = h
    end
    h.layers[kind] = { lf = lf, l = l }
    lf.FormalizeBagLayer = kind
end

---------------------------------------------------------------------------
-- Opening the Bag Window parent goes through the one-bag (also in combat), and the
-- one-bag follows designs being turned on and off.
---------------------------------------------------------------------------
if type(S.SetOpened) == "function" then
    local origSetOpened = S.SetOpened
    S.SetOpened = function(key, on)
        if B.HostByKey(key) and B.IsOn() then
            if on then B.Open() else B.Close() end
            return true
        end
        return origSetOpened(key, on)
    end
end
if type(S.ApplyActive) == "function" and hooksecurefunc then
    hooksecurefunc(S, "ApplyActive", function() pcall(B.OnDesignsChanged) end)
end

-- /formalize bags [on|off]
if SlashCmdList and type(SlashCmdList.FORMALIZE) == "function" then
    local origSlash = SlashCmdList.FORMALIZE
    SlashCmdList.FORMALIZE = function(msg)
        local cmd, rest = tostring(msg or ""):lower():match("^%s*(%S*)%s*(.-)%s*$")
        if cmd == "bags" or cmd == "bag" then
            if rest == "off" then
                D.DB().off = true
                B.OnDesignsChanged()
                S.Print("Formalize bags are off: the game's own bags are back. /formalize bags on turns them on again.")
            elseif rest == "on" then
                D.DB().off = nil
                B.OnDesignsChanged()
                S.Print("Formalize bags are on.")
            elseif B.IsOn() then
                B.Toggle()
            else
                S.Print("Formalize bags are off (/formalize bags on), or no design is in use.")
            end
            return
        end
        return origSlash(msg)
    end
end

-- text source {bags.money}
function B.MoneyText()
    if not GetMoney then return "" end
    return D.MoneyString(GetMoney())
end

---------------------------------------------------------------------------
-- Events
---------------------------------------------------------------------------
local ev = CreateFrame("Frame")
for _, e in ipairs({ "ADDON_LOADED", "PLAYER_LOGIN", "PLAYER_ENTERING_WORLD", "BAG_UPDATE", "BAG_UPDATE_DELAYED",
    "ITEM_LOCK_CHANGED", "BAG_UPDATE_COOLDOWN", "PLAYER_MONEY", "CURRENCY_DISPLAY_UPDATE", "BANKFRAME_OPENED",
    "BANKFRAME_CLOSED", "PLAYERBANKSLOTS_CHANGED", "PLAYERREAGENTBANKSLOTS_CHANGED", "MERCHANT_SHOW", "MERCHANT_CLOSED",
    "BANK_TABS_CHANGED", "BANK_TAB_SETTINGS_UPDATED",
    "GET_ITEM_INFO_RECEIVED", "BAG_NEW_ITEMS_UPDATED", "BAG_CONTAINER_UPDATE", "PLAYER_EQUIPMENT_CHANGED",
    "EQUIPMENT_SETS_CHANGED", "PLAYER_REGEN_ENABLED", "PLAYER_REGEN_DISABLED", "BAG_SLOT_FLAGS_UPDATED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
B.eventFrame = ev

local hasDelayed = false
ev:SetScript("OnEvent", function(_, event, a1, a2)
    if event == "ADDON_LOADED" then
        if a1 == ADDON_NAME then D.DB() end
        return
    end
    if event == "PLAYER_LOGIN" then
        DefineAll()
        -- Reloaded in a fight: this moment, still behind the loading screen, is the last at which buttons can be made.
        local fight = UnitAffectingCombat and UnitAffectingCombat("player")
        if not (issecretvalue and issecretvalue(fight)) and fight and not InCombatLockdown() and not D.DB().off then
            pcall(B.Scan)
            pcall(B.Warm, true)
        end
        S.After(0, function()
            B.EnsureInit()
            B.OnDesignsChanged()
            if B.IsOn() then B.Refresh() end
        end)
        return
    end
    if event == "PLAYER_ENTERING_WORLD" then
        if B.IsOn() then B.ScheduleRefresh(1) end
        return
    end
    if not B.IsOn() then return end
    if event == "BAG_UPDATE_DELAYED" then
        hasDelayed = true
        B.Refresh()
    elseif event == "BAG_UPDATE" or event == "BAG_CONTAINER_UPDATE" or event == "BAG_NEW_ITEMS_UPDATED"
        or event == "PLAYER_EQUIPMENT_CHANGED" or event == "EQUIPMENT_SETS_CHANGED" or event == "BAG_SLOT_FLAGS_UPDATED" then
        if B.bankOpen and event == "BAG_UPDATE" and B.IsBankBagId(a1) then B.BankReady() end
        B.ScheduleRefresh(hasDelayed and 0.3 or 0.05)
    elseif event == "ITEM_LOCK_CHANGED" then
        local bag, slot = a1, a2
        if bag and slot then
            local b = real[bag .. ":" .. slot]
            local info = D.SlotInfo(bag, slot)
            local c = B.live and B.live[bag]
            if c and c.slots[slot] and info then c.slots[slot].locked = info.locked end
            if b and b:IsShown() and b.FormalizeIcon and b.FormalizeIcon.SetDesaturated then
                pcall(b.FormalizeIcon.SetDesaturated, b.FormalizeIcon, info and info.locked or false)
            end
        end
        if B.isOpen then B.ScheduleLayout(0.05) end   -- (another stack of it may be the one to show)
        B.UpdateBagBars()
    elseif event == "BAG_UPDATE_COOLDOWN" then
        for _, v in ipairs(B.views) do
            for b in pairs(v.used or {}) do
                local e = b.FormalizeEntry
                if e and not e.empty and b.FormalizeCD and not b.FormalizeReadOnly and not e.item.readonly then
                    local start, dur, enable = D.Cooldown(e.item.bag, e.item.slot)
                    if CooldownFrame_Set then pcall(CooldownFrame_Set, b.FormalizeCD, start, dur, enable)
                    elseif b.FormalizeCD.SetCooldown then pcall(b.FormalizeCD.SetCooldown, b.FormalizeCD, start, dur) end
                end
            end
        end
    elseif event == "PLAYER_MONEY" then
        D.SaveMoney()
        B.UpdateMoney()
    elseif event == "CURRENCY_DISPLAY_UPDATE" then
        B.UpdateCurrency()
    elseif event == "BANKFRAME_OPENED" then
        B.bankOpen = true
        B.bankReady = false
        B.viewsDirty = true
        S.After(0.5, B.BankFilled)   -- (filled since an earlier visit: no slot needs an update)
        -- (the game's bank parts are left alone until a bank slot updates: B.BankReady)
        B.Scan()
        if B.isOpen then
            B.RebuildViews()
            B.LayoutAll()
            for _, v in ipairs(B.views) do ShowFrame(v) end
        else
            B.Open()
        end
    elseif event == "BANKFRAME_CLOSED" then
        B.bankOpen = false
        B.bankReady = false
        B.BankGoesHome()
        B.viewsDirty = true
        B.Scan()
        if B.isOpen then
            B.RebuildViews()
            B.LayoutAll()
        end
    elseif event == "BANK_TABS_CHANGED" or event == "BANK_TAB_SETTINGS_UPDATED" then
        -- a tab was bought: its slots can arrive a moment after the news of it
        if B.bankOpen then
            B.ScheduleRefresh(0.1)
            S.After(1, function() if B.bankOpen then B.BankFilled(); B.ScheduleRefresh(0.1) end end)
        end
    elseif event == "PLAYERBANKSLOTS_CHANGED" or event == "PLAYERREAGENTBANKSLOTS_CHANGED" then
        if B.bankOpen then B.BankReady(); B.ScheduleRefresh(0.1) end
    elseif event == "MERCHANT_SHOW" then
        B.merchantOpen = true
        B.ScheduleLayout()
    elseif event == "MERCHANT_CLOSED" then
        B.merchantOpen = false
        B.ScheduleLayout()
    elseif event == "GET_ITEM_INFO_RECEIVED" then
        if D.waiting then
            D.waiting = false
            B.ScheduleRefresh(0.3)
        end
    elseif event == "PLAYER_REGEN_DISABLED" then
        D.StopMover()
    elseif event == "PLAYER_REGEN_ENABLED" then
        if B.pendingLayout and B.isOpen then B.LayoutAll() end
        B.Warm()
        D.KickMover({ autofill = B.Get("bags.autofill") and true or false })
    end
end)
