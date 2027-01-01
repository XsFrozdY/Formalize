-- Formalize: the tabs of the settings window (UI, Widgets, Components, and one for every element in use: Damage
-- Meters, Unit Frames, Chat, ...; Homes.lua), drawn in any box:
-- in the plain window (/formalize settings), or in a designed Settings Window, in a list control
-- bound to "ui", "widgets" or "components" (or "tabs" for all). There the elements' tabs stand over the Widgets.
--   UI           the design in use, its layout and its own settings, and the whole game's
--   Widgets      left the Widgets and Windows on screen, right the settings of the one picked
--   Components   left the Widgets with their parts, right the settings of the part picked
-- What is listed always is what the designs in use have. The one picked is framed on the screen.
-- Rows (Parts.lua, Homes.lua): { kind = "heading" | "bool" | "number" | "choice" | "color" | "text" |
--   "action", label, get(), set(v), changed(), reset(), lock(), min, max, step, percent, unit, choices }
local S = Formalize
local T = {}
S.Tabs = T
local K = S.Controls

-- The addon's own settings, and the interface's: its tabs are inside that one.
T.MAIN = { { id = "formalize", label = "Formalize" }, { id = "interface", label = "Interface" } }
-- Does a pane made for `only` (nil: all of it) hold this tab?
function T.Holds(only, tab)
    if not only or only == tab then return true end
    if tab == "formalize" or only == "formalize" then return only == "ui" and not T.addonPane end   -- (a design from before the two tabs: on its UI tab)
    return only == "interface" or (only == "widgets" and S.Homes.Element(tab) ~= nil)
end
T.TABS = { { id = "ui", label = "UI" }, { id = "widgets", label = "Widgets" }, { id = "components", label = "Components" } }
local FONT = "Fonts\\FRIZQT__.TTF"
local panes = {}

---------------------------------------------------------------------------
-- Drawing: the design's style kit (S.Style), or a flat look
---------------------------------------------------------------------------
function T.Art(frame, part, kit, r, g, b, a)
    if kit and S.Style and S.Style.Apply then
        local ok, art = pcall(S.Style.Apply, frame, part, kit)
        if ok and art then return art end
    end
    if not r then return nil end
    local t = frame:CreateTexture(nil, "BACKGROUND")
    t:SetAllPoints(frame)
    t:SetColorTexture(r, g, b, a or 1)
    return t
end
local FLAT = { text = { 0.92, 0.94, 0.96 }, muted = { 0.6, 0.65, 0.7 }, accent = { 0.35, 0.82, 0.84 } }
local function RGB(kit, which)
    if kit and S.Style and S.Style.Color then
        local ok, r, g, b = pcall(S.Style.Color, kit, which)
        if ok and r then return r, g, b end
    end
    return unpack(FLAT[which])
end
function T.Text(parent, size, kit, which)
    local fs = parent:CreateFontString(nil, "OVERLAY")
    local path = kit and (kit.fontPath or kit.font)
    if not (type(path) == "string" and S.SetFont(fs, path, size, "")) then S.SetFont(fs, FONT, size, "") end
    fs:SetTextColor(RGB(kit, which or "text"))
    fs:SetWordWrap(false)
    return fs
end
local function Line(parent, r, g, b, a, layer)
    local t = parent:CreateTexture(nil, layer or "OVERLAY")
    t:SetColorTexture(r, g, b, a)
    return t
end
function T.Button(parent, text, w, h, kit)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(w, h)
    T.Art(b, "button", kit, 0.17, 0.2, 0.24)
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints()
    hl:SetColorTexture(1, 1, 1, 0.1)
    b.label = T.Text(b, 12, kit)
    b.label:SetPoint("LEFT", 6, 0)
    b.label:SetPoint("RIGHT", -6, 0)
    b.label:SetJustifyH("CENTER")
    b.label:SetText(text or "")
    return b
end

-- A box that scrolls: returns the scroll frame and its content.
local function Scroll(parent, kit)
    local sf = CreateFrame("ScrollFrame", nil, parent)
    local content = CreateFrame("Frame", nil, sf)
    content:SetSize(10, 10)
    sf:SetScrollChild(content)
    local bar = K.ScrollBar(sf, content, kit)
    function sf.Fit(h)
        content:SetHeight(math.max(h, 1))
        local most = math.max(0, h - (sf.h or 0))
        if (sf:GetVerticalScroll() or 0) > most then sf:SetVerticalScroll(most) end
        bar()
    end
    function sf.To(v)
        sf:SetVerticalScroll(math.max(0, math.min(v, math.max(0, (content:GetHeight() or 0) - (sf.h or 0)))))
        bar()
    end
    sf:EnableMouseWheel(true)
    sf:SetScript("OnMouseWheel", function(_, d) K.CloseMenu(); sf.To((sf:GetVerticalScroll() or 0) - d * 48) end)
    return sf, content
end

---------------------------------------------------------------------------
-- The frame around the part picked, on the screen
---------------------------------------------------------------------------
local mark
function T.Mark(target)
    if not mark then
        mark = CreateFrame("Frame", nil, UIParent)
        mark:SetFrameStrata("TOOLTIP")
        for i = 1, 4 do
            local t = Line(mark, 0.35, 0.82, 0.84, 0.9)
            if i < 3 then t:SetHeight(2) t:SetPoint(i == 1 and "TOPLEFT" or "BOTTOMLEFT") t:SetPoint(i == 1 and "TOPRIGHT" or "BOTTOMRIGHT")
            else t:SetWidth(2) t:SetPoint(i == 3 and "TOPLEFT" or "TOPRIGHT") t:SetPoint(i == 3 and "BOTTOMLEFT" or "BOTTOMRIGHT") end
        end
    end
    T.marked = target
    mark:ClearAllPoints()
    if not target then mark:Hide() return end
    mark:SetPoint("TOPLEFT", target, "TOPLEFT", -3, 3)
    mark:SetPoint("BOTTOMRIGHT", target, "BOTTOMRIGHT", 3, -3)
    mark:Show()
end

---------------------------------------------------------------------------
-- The setting rows. Each kind of row is made once and used again (frames can't be thrown away).
---------------------------------------------------------------------------
local function Shown(row, v)
    v = tonumber(v) or 0
    if row.percent then return string.format("%d%%", math.floor(v * 100 + 0.5)) end
    local s = v == math.floor(v) and tostring(math.floor(v)) or (string.format("%.2f", v):gsub("0+$", ""))
    return s .. (row.unit and (row.unit == "°" and "°" or " " .. row.unit) or "")
end
local function Typed(row, s)
    local n = tonumber((tostring(s):gsub(",", "."):match("%-?[%d%.]+")))
    if n and row.percent then n = n / 100 end
    return n
end
local function Snap(row, v)
    local lo, hi, step = tonumber(row.min), tonumber(row.max), tonumber(row.step)
    if step and step > 0 then v = (lo or 0) + math.floor((v - (lo or 0)) / step + 0.5) * step end
    if lo and v < lo then v = lo end
    if hi and v > hi then v = hi end
    return tonumber(string.format("%.4f", v)) or v
end
T.Shown, T.Typed, T.Snap = Shown, Typed, Snap

local MAKE = {}
function MAKE.heading(w)
    w.label:SetPoint("BOTTOMLEFT", w, "BOTTOMLEFT", 4, 6)
    local l = Line(w, 1, 1, 1, 0.12)
    l:SetPoint("BOTTOMLEFT", 4, 1)
    l:SetPoint("BOTTOMRIGHT", -4, 1)
    l:SetHeight(1)
end
function MAKE.bool(w, kit)
    local c = CreateFrame("Button", nil, w.box)
    c:SetSize(20, 20)
    c:SetPoint("LEFT", 0, 0)
    T.Art(c, "checkbox", kit, 0.13, 0.16, 0.19)
    local tick = CreateFrame("Frame", nil, c)
    tick:SetAllPoints()
    if not T.Art(tick, "checkbox.tick", kit) then
        local t = Line(tick, 0.35, 0.82, 0.84, 1)
        t:SetPoint("TOPLEFT", 5, -5)
        t:SetPoint("BOTTOMRIGHT", -5, 5)
    end
    w.word = T.Text(w.box, 12, kit, "muted")
    w.word:SetPoint("LEFT", 28, 0)
    c:SetScript("OnClick", function() w.Change(not w.item.get()) end)
    w.click, w.parts = c, { c }
    function w.Show2(v) tick:SetShown(v and true or false); w.word:SetText(v and "On" or "Off") end
end
function MAKE.number(w, kit)
    local track = CreateFrame("Button", nil, w.box)
    track:SetPoint("LEFT", 0, 0)
    track:SetPoint("RIGHT", -64, 0)
    track:SetHeight(20)
    local line = CreateFrame("Frame", nil, track)
    line:SetPoint("LEFT")
    line:SetPoint("RIGHT")
    line:SetHeight(6)
    T.Art(line, "slider.track", kit, 0.1, 0.12, 0.15)
    local fill = CreateFrame("Frame", nil, track)
    fill:SetPoint("LEFT")
    fill:SetHeight(6)
    T.Art(fill, "slider.fill", kit, 0.21, 0.65, 0.67)
    local knob = CreateFrame("Frame", nil, track)
    knob:SetSize(10, 18)
    T.Art(knob, "slider.knob", kit, 0.86, 0.9, 0.93)
    local box = CreateFrame("EditBox", nil, w.box)
    box:SetSize(56, 22)
    box:SetPoint("RIGHT", 0, 0)
    box:SetAutoFocus(false)
    S.SetFont(box, FONT, 12, "")
    box:SetJustifyH("CENTER")
    T.Art(box, "inset", kit, 0.1, 0.12, 0.15)
    local function width() return math.max(20, (w.boxW or 200) - 64) end
    function w.Show2(v)
        local r = w.item
        local lo, hi = tonumber(r.min) or 0, tonumber(r.max) or 1
        local f = math.max(0, math.min(1, ((tonumber(v) or lo) - lo) / math.max(1e-9, hi - lo)))
        fill:SetWidth(math.max(1, f * width()))
        knob:ClearAllPoints()
        knob:SetPoint("CENTER", track, "LEFT", 5 + f * (width() - 10), 0)
        if not box:HasFocus() then box:SetText(Shown(r, v)) end
    end
    function w.Drag(f)   -- (f: how far along the slider, 0 to 1)
        local r = w.item
        local lo, hi = tonumber(r.min) or 0, tonumber(r.max) or 1
        local v = Snap(r, lo + math.max(0, math.min(1, f)) * (hi - lo))
        if v ~= w.last then w.last = v; w.Change(v, true) end
    end
    local function follow()
        local x = GetCursorPosition() / (track:GetEffectiveScale() or 1)
        w.Drag((x - (track:GetLeft() or 0) - 5) / (width() - 10))
    end
    track:SetScript("OnMouseDown", function(_, button)
        if button ~= "LeftButton" then return end
        w.last = nil
        follow()
        track:SetScript("OnUpdate", follow)
    end)
    local function stop() track:SetScript("OnUpdate", nil) end
    track:SetScript("OnMouseUp", stop)
    track:SetScript("OnHide", stop)
    box:SetScript("OnEnterPressed", function(self)
        local v = Typed(w.item, self:GetText())
        self:ClearFocus()
        if v then w.Change(Snap(w.item, v)) else w.pane.Refresh() end
    end)
    box:SetScript("OnEscapePressed", function(self) self:ClearFocus(); w.pane.Refresh() end)
    box:SetScript("OnEditFocusGained", function(self) self:HighlightText() end)
    w.edit, w.parts = box, { track, box }
end
function MAKE.choice(w, kit)
    local b = T.Button(w.box, "", 100, 22, kit)
    b:SetPoint("LEFT")
    b:SetPoint("RIGHT")
    b.label:SetPoint("RIGHT", -18, 0)
    b.label:SetJustifyH("LEFT")
    local arrow = T.Text(b, 10, kit, "muted")
    arrow:SetPoint("RIGHT", -6, 0)
    arrow:SetText("v")
    b:SetScript("OnClick", function() K.OpenMenu(b, w.item.choices or {}, w.item.get(), function(v) w.Change(v) end, kit) end)
    w.click, w.parts = b, { b }
    function w.Show2(v)
        local label = w.item.other or tostring(v == nil and "" or v)
        for _, c in ipairs(w.item.choices or {}) do if tostring(c.value) == tostring(v) then label = c.label end end
        b.label:SetText(label)
    end
end
function MAKE.color(w, kit)
    local b = T.Button(w.box, "", 100, 22, kit)
    b:SetPoint("LEFT")
    b:SetPoint("RIGHT")
    b.label:SetPoint("LEFT", 30, 0)
    b.label:SetJustifyH("LEFT")
    local sw = b:CreateTexture(nil, "OVERLAY")
    sw:SetPoint("LEFT", 5, 0)
    sw:SetSize(18, 12)
    b:SetScript("OnClick", function() S.Adjust.PickColour(w.item.get(), function(hex) w.Change(hex) end) end)
    w.click, w.parts = b, { b }
    function w.Show2(v)
        local r, g, bl = S.Adjust.Hex(v)
        sw:SetColorTexture(r or 0.5, g or 0.5, bl or 0.5, r and 1 or 0.25)
        b.label:SetText(v or "The design's")
    end
end
MAKE["string"] = function(w, kit)
    local box = CreateFrame("EditBox", nil, w.box)
    box:SetPoint("LEFT")
    box:SetPoint("RIGHT")
    box:SetHeight(22)
    box:SetAutoFocus(false)
    S.SetFont(box, FONT, 12, "")
    box:SetTextInsets(6, 6, 0, 0)
    T.Art(box, "inset", kit, 0.1, 0.12, 0.15)
    box:SetScript("OnEnterPressed", function(self) self:ClearFocus(); w.Change(self:GetText()) end)
    box:SetScript("OnEscapePressed", function(self) self:ClearFocus(); w.pane.Refresh() end)
    w.edit, w.parts = box, { box }
    function w.Show2(v) if not box:HasFocus() then box:SetText(tostring(v or "")) end end
end
MAKE.text = MAKE["string"]
function MAKE.action(w, kit)
    local b = T.Button(w.box, "", 110, 22, kit)
    b:SetPoint("LEFT")
    b:SetScript("OnClick", function()
        local ok, err = pcall(w.item.run)
        if not ok then S.Debug("Settings: " .. tostring(err)) end
        w.pane.Show()
    end)
    w.click, w.parts = b, { b }
    function w.Show2() b.label:SetText(w.item.button or "Open") end
end

local function MakeRow(pane, kind)
    local kit = pane.kit
    local w = CreateFrame("Frame", nil, pane.content)
    w.pane, w.kind = pane, kind
    w.label = T.Text(w, kind == "heading" and 13 or 12, kit, kind == "heading" and "accent" or "text")
    w.label:SetJustifyH("LEFT")
    w.box = CreateFrame("Frame", nil, w)
    if kind ~= "heading" then
        w.reset = T.Button(w, "Reset", 48, 20, kit)
        w.reset:SetScript("OnClick", function() if w.item.reset then w.item.reset() end pane.Show() end)
        w.lock = S.Defaults and S.Defaults.LockBadge and S.Defaults.LockBadge(w, 14)
    end
    function w.Change(v, dragging)
        local before = #pane.items
        w.item.set(v)
        -- (a choice can bring other settings with it: my own colour)
        if dragging or not pane.make or #pane.make() == before then pane.Refresh() else pane.Show() end
    end
    MAKE[kind](w, kit)
    return w
end

-- Puts the rows of `items` in the right-hand box. Too narrow for one line: the control goes under its label.
local function Fill(pane, items)
    pane.items = items
    local used = {}
    local width = pane.scroll.w - 12
    local two = width < 400
    local boxW = two and (width - 70) or math.min(230, width * 0.42)
    local y = 4
    pane.rows = {}
    for i, item in ipairs(items) do
        local kind = MAKE[item.kind] and item.kind or "string"
        used[kind] = (used[kind] or 0) + 1
        pane.pool[kind] = pane.pool[kind] or {}
        local w = pane.pool[kind][used[kind]]
        if not w then w = MakeRow(pane, kind); pane.pool[kind][used[kind]] = w end
        w.item, w.boxW = item, boxW
        local h = kind == "heading" and 32 or two and 48 or 30
        w:SetSize(width, h)
        w:ClearAllPoints()
        w:SetPoint("TOPLEFT", pane.content, "TOPLEFT", 4, -y)
        w.label:SetText(item.label or "")
        if kind ~= "heading" then
            w.label:ClearAllPoints()
            w.box:ClearAllPoints()
            w.reset:ClearAllPoints()
            w.box:SetSize(boxW, 24)
            if two then
                w.label:SetPoint("TOPLEFT", 6, -4)
                w.label:SetPoint("RIGHT", w, "RIGHT", -20, 0)
                w.box:SetPoint("TOPLEFT", 6, -21)
            else
                w.label:SetPoint("LEFT", 6, 0)
                w.label:SetPoint("RIGHT", w.box, "LEFT", -22, 0)
                w.box:SetPoint("RIGHT", w, "RIGHT", -60, 0)
            end
            w.reset:SetPoint("LEFT", w.box, "RIGHT", 8, 0)
            if w.lock then
                w.lock:ClearAllPoints()
                w.lock:SetPoint("LEFT", w.box, "RIGHT", 8, 0)
            end
        end
        w:Show()
        pane.rows[i] = w
        y = y + h
    end
    for kind, list in pairs(pane.pool) do for n = (used[kind] or 0) + 1, #list do list[n]:Hide() end end
    pane.scroll.Fit(y + 8)
    pane.Refresh()
end

local function RefreshRow(w)
    local item = w.item
    if w.kind == "heading" then return end
    local ok, v = pcall(item.get or function() end)
    if ok then pcall(w.Show2, v) end
    local who = item.lock and item.lock() or nil
    for _, part in ipairs(w.parts or {}) do
        part:SetAlpha(who and 0.4 or 1)
        part:EnableMouse(not who)
    end
    if w.lock then w.lock.design = who; w.lock:SetShown(who ~= nil) end
    w.reset:SetShown(not who and item.changed ~= nil and item.changed() == true)
end

---------------------------------------------------------------------------
-- The list on the left
---------------------------------------------------------------------------
local function ListRow(pane, i)
    local b = pane.listRows[i]
    if b then return b end
    b = CreateFrame("Button", nil, pane.listContent)
    b:SetHeight(24)
    b.sel = Line(b, 0.21, 0.65, 0.67, 0.3, "BACKGROUND")
    b.sel:SetAllPoints()
    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints()
    hl:SetColorTexture(1, 1, 1, 0.08)
    b.name = T.Text(b, 12, pane.kit)
    b.name:SetJustifyH("LEFT")
    b:SetScript("OnClick", function() b.pick() end)
    b:SetScript("OnEnter", function() if b.target then T.Mark(b.target) end end)
    b:SetScript("OnLeave", function() T.Mark(pane.target) end)
    pane.listRows[i] = b
    return b
end

local function FillList(pane)
    local find = pane.find
    local function wanted(name) return find == "" or tostring(name):lower():find(find, 1, true) ~= nil end
    local rows, several = {}, 0
    for _, layout in ipairs(S.layouts) do if S.IsActive(layout) then several = several + 1 end end
    local last
    for _, e in ipairs(S.Homes.Widgets()) do
        local parts = pane.tab == "components" and not e.f.FormalizeSkin and S.Homes.Components(e.f) or nil
        local inside = {}
        for _, c in ipairs(parts or {}) do if wanted(c.name) or wanted(c.kind) then inside[#inside + 1] = c end end
        if (pane.tab == "widgets" and wanted(e.name)) or (parts and #parts > 0 and (wanted(e.name) or #inside > 0)) then
            if several > 1 and last ~= e.layout then
                last = e.layout
                rows[#rows + 1] = { name = S.UiTab.Title(e.layout), title = true, pick = function() end }
            end
            local key = e.f.FormalizeKey
            local open = parts and (pane.widget == key or (find ~= "" and #inside > 0))
            rows[#rows + 1] = { name = (parts and (open and "- " or "+ ") or "") .. e.name, target = e.f, picked = not parts and pane.widget == key,
                pick = function()
                    if parts then pane.widget = pane.widget ~= key and key or nil; pane.part = nil else pane.widget = key end
                    pane.Show()
                end }
            for _, c in ipairs(open and (find ~= "" and not wanted(e.name) and inside or parts) or {}) do
                local id = S.Parts.Id(e.f, c.lf.FormalizeLayerDef)
                rows[#rows + 1] = { name = c.name, indent = 16, target = c.lf, picked = pane.widget == key and pane.part == id,
                    pick = function() pane.widget, pane.part = key, id; pane.Show() end }
            end
        end
    end
    for i, r in ipairs(rows) do
        local b = ListRow(pane, i)
        b:ClearAllPoints()
        b:SetPoint("TOPLEFT", 2, -2 - (i - 1) * 24)
        b:SetWidth(pane.list.w - 12)
        b.name:ClearAllPoints()
        b.name:SetPoint("LEFT", 6 + (r.indent or 0), 0)
        b.name:SetPoint("RIGHT", -4, 0)
        b.name:SetText(r.name)
        b.name:SetTextColor(RGB(pane.kit, r.title and "accent" or r.indent and "muted" or "text"))
        if r.picked then b.name:SetTextColor(RGB(pane.kit, "text")) end
        b.sel:SetShown(r.picked == true)
        b.pick, b.target, b.row = r.pick, r.target, r
        b:Show()
    end
    for i = #rows + 1, #pane.listRows do pane.listRows[i]:Hide() end
    pane.list.Fit(#rows * 24 + 6)
    pane.listed = rows
end

---------------------------------------------------------------------------
-- A pane: the tabs in a box
---------------------------------------------------------------------------
-- host: the frame it fills (w by h); only: one tab's id for just that tab (a design with its own tab buttons).
function T.New(host, w, h, kit, only)
    local pane = CreateFrame("Frame", nil, host)
    pane:SetAllPoints(host)
    pane:SetFrameLevel((host:GetFrameLevel() or 1) + 2)
    if only == "formalize" then T.addonPane = true end
    local start = (not only or only == "interface") and "ui" or only
    pane.kit, pane.tab, pane.only = kit, start, only
    pane.pool, pane.rows, pane.items, pane.listRows, pane.find = {}, {}, {}, {}, ""
    local top = 0
    pane.tabs = {}
    local function tabButton(t)
        local b = pane.tabs[t.id]
        if b then return b end
        b = T.Button(pane, t.label, 60, 24, kit)
        b.on = Line(b, 0.35, 0.82, 0.84, 1)
        b.on:SetPoint("BOTTOMLEFT")
        b.on:SetPoint("BOTTOMRIGHT")
        b.on:SetHeight(2)
        b:SetScript("OnClick", function() pane.Select(t.id) end)
        pane.tabs[t.id] = b
        return b
    end
    -- The tab buttons: the three first, then the elements in use, as many to a row as fit.
    local function layTabs()
        local rows = {}
        if not only then rows[1] = T.MAIN end
        local inside = only == "interface" or (not only and pane.tab ~= "formalize")
        if inside then rows[#rows + 1] = T.TABS end
        local heads = #rows
        if inside or only == "widgets" then
            local list = S.Homes.Elements()
            if only == "widgets" and #list > 0 then table.insert(list, 1, { id = "widgets", label = "All Widgets" }) end
            local per = math.max(1, math.floor((w + 4) / 118))
            local lines = math.ceil(#list / per)
            per = lines > 0 and math.ceil(#list / lines) or per
            for i, t in ipairs(list) do
                local at = #rows + ((i - 1) % per == 0 and 1 or 0)
                rows[at] = rows[at] or {}
                table.insert(rows[at], t)
            end
            pane.perRow = per
        end
        for _, b in pairs(pane.tabs) do b:Hide() end
        top = 0
        for r, row in ipairs(rows) do
            local n = r <= heads and #row or pane.perRow
            local bw = math.floor((w - 4 * (n - 1)) / n)
            for i, t in ipairs(row) do
                local b = tabButton(t)
                b:SetSize(bw, 24)
                b:ClearAllPoints()
                b:SetPoint("TOPLEFT", (i - 1) * (bw + 4), -top)
                b.on:SetShown(t.id == pane.tab or (t.id == "interface" and pane.tab ~= "formalize"))
                b:Show()
            end
            top = top + 28
        end
        if top > 0 then top = top + 4 end
    end
    local listW = math.floor(math.max(120, math.min(230, w * 0.32)))
    -- left: search, then the list
    pane.left = CreateFrame("Frame", nil, pane)
    T.Art(pane.left, "inset", kit, 0.05, 0.065, 0.08)
    local search = CreateFrame("EditBox", nil, pane.left)
    search:SetPoint("TOPLEFT", 6, -6)
    search:SetSize(listW - 12, 22)
    search:SetAutoFocus(false)
    S.SetFont(search, FONT, 12, "")
    search:SetTextInsets(6, 6, 0, 0)
    T.Art(search, "inset", kit, 0.12, 0.145, 0.175)
    local hint = T.Text(search, 12, kit, "muted")
    hint:SetPoint("LEFT", 6, 0)
    hint:SetText("Search")
    function pane.Search(s)
        pane.find = tostring(s or ""):lower():gsub("^%s+", ""):gsub("%s+$", "")
        hint:SetShown(pane.find == "")
        FillList(pane)
    end
    search:SetScript("OnTextChanged", function(self) pane.Search(self:GetText()) end)
    search:SetScript("OnEscapePressed", function(self) self:SetText(""); self:ClearFocus() end)
    search:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
    pane.list, pane.listContent = Scroll(pane.left, kit)
    pane.list:SetPoint("TOPLEFT", 2, -34)
    pane.list.w, pane.list.h = listW - 4, 1
    pane.listContent:SetWidth(pane.list.w)
    -- right: its name, then its settings
    pane.right = CreateFrame("Frame", nil, pane)
    T.Art(pane.right, "inset", kit, 0.05, 0.065, 0.08)
    pane.title = T.Text(pane.right, 14, kit)
    pane.title:SetPoint("TOPLEFT", 10, -9)
    pane.title:SetJustifyH("LEFT")
    pane.what = T.Text(pane.right, 11, kit, "muted")
    pane.what:SetPoint("TOPRIGHT", -10, -11)
    pane.title:SetPoint("RIGHT", pane.what, "LEFT", -8, 0)
    pane.scroll, pane.content = Scroll(pane.right, kit)

    local function lay()
        layTabs()
        local list = pane.tab == "widgets" or pane.tab == "components"
        pane.left:ClearAllPoints()
        pane.left:SetPoint("TOPLEFT", 0, -top)
        pane.left:SetSize(listW, h - top)
        pane.list.h = h - top - 38
        pane.list:SetSize(pane.list.w, pane.list.h)
        local rw = list and (w - listW - 8) or w
        pane.left:SetShown(list)
        pane.right:ClearAllPoints()
        pane.right:SetPoint("TOPRIGHT", 0, -top)
        pane.right:SetSize(rw, h - top)
        local head = list and 34 or 4
        pane.title:SetShown(list)
        pane.what:SetShown(list)
        pane.scroll:ClearAllPoints()
        pane.scroll:SetPoint("TOPLEFT", 2, -head)
        pane.scroll.w, pane.scroll.h = rw - 4, h - top - head - 4
        pane.scroll:SetSize(pane.scroll.w, pane.scroll.h)
        pane.content:SetWidth(pane.scroll.w)
    end

    function pane.Refresh() for _, r in ipairs(pane.rows) do RefreshRow(r) end end
    -- The list and the settings, made again from what is in use now.
    function pane.Show()
        K.CloseMenu()
        local el = S.Homes.Element(pane.tab)
        if el then   -- (its last one may have gone with another design)
            local there = false
            for _, e in ipairs(S.Homes.Elements()) do there = there or e == el end
            if not there then pane.tab, el = start, nil end
        end
        lay()
        pane.target, pane.make = nil, nil
        if pane.tab == "formalize" then
            pane.make = S.Homes.AddonItems
        elseif pane.tab == "ui" then
            pane.make = (only == "ui" and not T.addonPane) and S.Homes.AllItems or function() return S.Homes.UiItems() end
        elseif el then
            pane.make = function() return S.Homes.ElementItems(el.id, pane.widget) end
        else
            local first, found
            for _, e in ipairs(S.Homes.Widgets()) do
                first = first or e
                if e.f.FormalizeKey == pane.widget then found = e end
            end
            if not found and pane.tab == "widgets" then found = first; pane.widget = first and first.f.FormalizeKey end
            local title, what = "", ""
            if found and pane.tab == "widgets" then
                title, what, pane.target = found.name, tostring(found.f.FormalizeDef.type or ""), found.f
                pane.make = function() return S.Homes.WidgetItems(found.f) end
            elseif found then
                for _, c in ipairs(S.Homes.Components(found.f)) do
                    if S.Parts.Id(found.f, c.lf.FormalizeLayerDef) == pane.part then
                        title, what, pane.target = c.name, c.kind, c.lf
                        pane.make = function() return S.Parts.Items(found.f, c.lf) end
                    end
                end
            end
            if not pane.make then title = pane.tab == "widgets" and "No Widgets in use" or "Pick a Component on the left" end
            pane.title:SetText(title)
            pane.what:SetText(what)
            FillList(pane)
        end
        Fill(pane, pane.make and pane.make() or {})
        T.Mark(pane:IsVisible() and pane.target or nil)
    end
    function pane.Select(tab, widget, part)
        if tab == "interface" then tab = pane.inside or "ui" end
        if not T.Holds(only, tab) or (only == "ui" and tab == "formalize") then tab = start end
        local same = pane.tab == tab and widget == nil
        pane.tab = tab
        if tab ~= "formalize" then pane.inside = tab end
        if widget then pane.widget, pane.part = widget, part end
        if not same then pane.scroll:SetVerticalScroll(0) end
        pane.Show()
        for i, r in ipairs(widget and pane.listed or {}) do
            if r.picked or (r.target and r.target.FormalizeKey == widget) then pane.list.To((i - 3) * 24) break end
        end
    end
    pane:SetScript("OnShow", function() pane.Show() end)
    pane:SetScript("OnHide", function() T.Mark(nil) K.CloseMenu() end)
    panes[#panes + 1] = pane
    pane.Show()
    return pane
end

function T.RefreshAll()
    for _, p in ipairs(panes) do if p:IsVisible() then pcall(p.Show) end end
end
if S.Config and S.Config.OnChange then
    S.Config.OnChange("*", function() for _, p in ipairs(panes) do if p:IsVisible() then pcall(p.Refresh) end end end)
end
