-- Formalize Forever Bugs (checklist 4.17 / 0.7): the built-in error reporter.
--   * catches Lua errors of every addon (it chains the error handler that was there, so other bug
--     catchers keep working), counts repeats instead of piling them up, and keeps them across
--     sessions in FormalizeDB.bugs (at most 200, newest kept)
--   * one window with three lists: Errors (all addons), Formalize reports (the shared report format,
--     FormalizeDB.reports, the ones "Import from game" reads) and Blocked actions (the taint log)
--   * a Copy button that selects the whole report for Ctrl+C, Previous / Next, This session / All,
--     Clear; /formalize bugs opens it, and a small notice in chat says when a new error came in.
local S = Formalize
local B = {}
S.Bugs = B

local MAX = 200
-- a clickable chat link that opens the window (the game passes "addon:" links to SetItemRef)
B.LINK = "|cff3a86d9|Haddon:Formalize:bugs|h[Forever Bugs]|h|r"
local session = (time and time()) or 0
B.session = session

local function Call(o, method, ...)
    if type(o) ~= "table" or type(o[method]) ~= "function" then return nil end
    local ok, a, b, c = pcall(o[method], o, ...)
    if ok then return a, b, c end
end
local function DB()
    if type(FormalizeDB) ~= "table" then return nil end
    FormalizeDB.bugs = type(FormalizeDB.bugs) == "table" and FormalizeDB.bugs or {}
    return FormalizeDB.bugs
end
local function Plain(t)
    t = tostring(t or "")
    return (t:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("|H.-|h(.-)|h", "%1"):gsub("|T.-|t", ""):gsub("|A.-|a", ""))
end

---------------------------------------------------------------------------
-- Catching
---------------------------------------------------------------------------
B.list = {}            -- this session's and earlier errors (the saved list once loaded)
local busy = false
local announced = false

function B.Add(message, stack, addon)
    if busy then return end
    busy = true
    local list = DB() or B.list
    B.list = list
    message = Plain(message)
    local key = message:gsub("%d+%.?%d*", "#")   -- the same error with other numbers is the same error
    local e
    for i = #list, math.max(1, #list - 60), -1 do
        if list[i] and list[i].key == key then e = list[i]; break end
    end
    if e then
        e.count = (e.count or 1) + 1
        e.last = date and date("%H:%M:%S, %d %b %Y") or ""
        if e.session ~= session then e.session = session; e.stack = Plain(stack) end
    else
        e = { key = key, message = message, stack = Plain(stack), addon = addon, count = 1, session = session,
            at = date and date("%H:%M:%S, %d %b %Y") or "", version = S.VERSION }
        e.last = e.at
        list[#list + 1] = e
        while #list > MAX do table.remove(list, 1) end
    end
    B.unseen = true
    if not announced and S.Print then
        announced = true
        pcall(S.Print, "An error was caught. " .. B.LINK .. " shows it with a Copy button (or /formalize bugs).")
    end
    if B.window and B.window:IsShown() then pcall(B.Refresh) end
    busy = false
end

local function AddonOf(msg)
    return tostring(msg or ""):match("[Ii]nterface[/\\][Aa]dd[Oo]ns[/\\]([^/\\]+)") or "?"
end

local previous
local function Handler(msg, ...)
    pcall(B.Add, msg, debugstack and debugstack(3, 20, 0) or "", AddonOf(msg))
    if previous then return previous(msg, ...) end
end
B.Handler = Handler
if seterrorhandler then
    previous = geterrorhandler and geterrorhandler() or nil
    seterrorhandler(Handler)
end
-- the game's own warnings for addons ("... tried to call the protected function ...") come as events
local ev = CreateFrame("Frame")
pcall(ev.RegisterEvent, ev, "ADDON_LOADED")
pcall(ev.RegisterEvent, ev, "LUA_WARNING")
ev:SetScript("OnEvent", function(_, event, a, b)
    if event == "ADDON_LOADED" and a == "Formalize_Addon" then
        -- what was caught before the saved list loaded goes into it
        local early = B.list
        B.list = DB() or early
        if early ~= B.list then for _, e in ipairs(early) do B.list[#B.list + 1] = e end end
    elseif event == "LUA_WARNING" then
        B.Add(b or a, "", AddonOf(b or a))
    end
end)

---------------------------------------------------------------------------
-- What each list shows
---------------------------------------------------------------------------
B.lists = { "errors", "reports", "taint" }
B.listNames = { errors = "Errors", reports = "Formalize reports", taint = "Blocked actions" }

function B.Items(which, all)
    local out = {}
    if which == "errors" then
        for _, e in ipairs(B.list) do if all or e.session == session then out[#out + 1] = e end end
    elseif which == "reports" then
        local r = (type(FormalizeDB) == "table" and FormalizeDB.reports) or S.reports or {}
        for _, t in ipairs(r) do out[#out + 1] = { report = t } end
    else
        local t = S.taintLog or {}
        if #t == 0 and type(FormalizeDB) == "table" and type(FormalizeDB.taintLog) == "table" then t = FormalizeDB.taintLog end
        for _, e in ipairs(t) do out[#out + 1] = { taint = e } end
    end
    return out
end

-- The text of one item, as it is copied.
function B.Text(item)
    if not item then return "" end
    if item.report then return Plain(item.report) end
    if item.taint then
        local e = item.taint
        return ("Blocked: %s (%s, %s) at %s, Formalize %s\n%s"):format(tostring(e.fn), tostring(e.event),
            e.combat and "in combat" or "out of combat", tostring(e.at), tostring(e.version), Plain(e.stack or ""))
    end
    local head = ("%dx  %s  (%s)"):format(item.count or 1, tostring(item.addon or "?"), tostring(item.at))
    if (item.count or 1) > 1 then head = head .. ", last at " .. tostring(item.last) end
    return head .. "\nFormalize " .. tostring(item.version) .. "\n\n" .. item.message .. "\n\n" .. (item.stack or "")
end

function B.Clear(which)
    if which == "errors" then
        local list = DB() or B.list
        for i = #list, 1, -1 do list[i] = nil end
        B.list = list
    elseif which == "reports" then
        S.reports = {}
        if type(FormalizeDB) == "table" then FormalizeDB.reports = {} end
    else
        S.taintLog = {}
        if type(FormalizeDB) == "table" then FormalizeDB.taintLog = {} end
    end
end

---------------------------------------------------------------------------
-- The window
---------------------------------------------------------------------------
B.state = { which = "errors", index = 0, all = false }

local function Kit() local Y = S.Style; return Y and Y.Active and Y.Active() or nil end
local function Style(frame, part, kit)
    local Y = S.Style
    if Y and Y.Apply then pcall(Y.Apply, frame, part, kit, { scope = "bugs" }) end
end
local function Label(parent, size)
    local fs = parent:CreateFontString(nil, "OVERLAY")
    local Y, kit = S.Style, Kit()
    local path = Y and Y.FontPath and Y.FontPath(kit) or "Fonts\\ARIALN.TTF"
    if not pcall(fs.SetFont, fs, path, size or 12, "") then pcall(fs.SetFont, fs, "Fonts\\ARIALN.TTF", size or 12, "") end
    if Y and Y.StyleText then pcall(Y.StyleText, fs, kit, "text") end
    return fs
end
local function Button(parent, text, w, onClick)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(w, 22)
    Call(b, "RegisterForClicks", "AnyUp")
    b.label = Label(b, 12)
    b.label:SetPoint("CENTER")
    b.label:SetText(text)
    Style(b, "button", Kit())
    b:SetScript("OnClick", onClick)
    return b
end

local function Build()
    local f = CreateFrame("Frame", nil, UIParent)
    f:SetSize(620, 420)
    f:SetPoint("CENTER", UIParent, "CENTER", 0, 40)
    f:SetFrameStrata("DIALOG")
    f:EnableMouse(true)
    Call(f, "SetMovable", true)
    Call(f, "SetClampedToScreen", true)
    Call(f, "RegisterForDrag", "LeftButton")
    f:SetScript("OnDragStart", function(self) Call(self, "StartMoving") end)
    f:SetScript("OnDragStop", function(self)
        Call(self, "StopMovingOrSizing")
        -- the window keeps its place between sessions (FormalizeDB.windows.bugs)
        local okP, p, _, rp, x, y = pcall(self.GetPoint, self)
        if okP and p and type(FormalizeDB) == "table" then
            FormalizeDB.windows = FormalizeDB.windows or {}
            FormalizeDB.windows.bugs = { p, rp, x, y }
        end
    end)
    local saved = type(FormalizeDB) == "table" and type(FormalizeDB.windows) == "table" and FormalizeDB.windows.bugs
    if type(saved) == "table" and saved[1] then
        f:ClearAllPoints()
        f:SetPoint(saved[1], UIParent, saved[2] or saved[1], tonumber(saved[3]) or 0, tonumber(saved[4]) or 0)
    end
    Style(f, "panel", Kit())
    f.title = Label(f, 14)
    f.title:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -10)
    f.title:SetText("Formalize Forever Bugs")
    f.close = CreateFrame("Button", nil, f)
    f.close:SetSize(20, 20)
    f.close:SetPoint("TOPRIGHT", f, "TOPRIGHT", -6, -6)
    Call(f.close, "RegisterForClicks", "AnyUp")
    f.close:SetScript("OnClick", function() f:Hide() end)
    Style(f.close, "close", Kit())
    -- the three lists as tabs
    f.tabs = {}
    local x = 12
    for _, which in ipairs(B.lists) do
        local t = Button(f, B.listNames[which], which == "reports" and 130 or 110, function()
            B.state.which, B.state.index = which, 0
            B.Refresh()
        end)
        t:SetPoint("TOPLEFT", f, "TOPLEFT", x, -32)
        x = x + t:GetWidth() + 4
        t.which = which
        f.tabs[#f.tabs + 1] = t
    end
    f.scope = Button(f, "This session", 100, function() B.state.all = not B.state.all; B.state.index = 0; B.Refresh() end)
    f.scope:SetPoint("TOPRIGHT", f, "TOPRIGHT", -12, -32)
    -- the report, selectable
    local sf = CreateFrame("ScrollFrame", nil, f)
    sf:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -62)
    sf:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -12, 44)
    Style(sf, "inset", Kit())
    local eb = CreateFrame("EditBox", nil, sf)
    Call(eb, "SetMultiLine", true)
    Call(eb, "SetAutoFocus", false)
    eb:SetWidth(590)
    eb:SetHeight(300)
    Call(eb, "SetTextInsets", 6, 6, 6, 6)
    local Y, kit = S.Style, Kit()
    local path = Y and Y.FontPath and Y.FontPath(kit) or "Fonts\\ARIALN.TTF"
    if not pcall(eb.SetFont, eb, path, 12, "") then pcall(eb.SetFont, eb, "Fonts\\ARIALN.TTF", 12, "") end
    Call(sf, "SetScrollChild", eb)
    sf:EnableMouseWheel(true)
    sf:SetScript("OnMouseWheel", function(self, delta)
        local cur = tonumber(Call(self, "GetVerticalScroll")) or 0
        local max = tonumber(Call(self, "GetVerticalScrollRange")) or 0
        local v = math.max(0, math.min(max, cur - delta * 40))
        Call(self, "SetVerticalScroll", v)
    end)
    eb:SetScript("OnEscapePressed", function() f:Hide() end)
    eb:SetScript("OnTextChanged", function(self, user)   -- read-only: typing puts the report back
        if user then self:SetText(f.text or ""); Call(self, "HighlightText") end
    end)
    f.scroll, f.edit = sf, eb
    -- the bottom row
    f.prev = Button(f, "< Previous", 90, function() B.state.index = B.state.index - 1; B.Refresh() end)
    f.prev:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 12, 12)
    f.next = Button(f, "Next >", 90, function() B.state.index = B.state.index + 1; B.Refresh() end)
    f.next:SetPoint("LEFT", f.prev, "RIGHT", 4, 0)
    f.count = Label(f, 12)
    f.count:SetPoint("LEFT", f.next, "RIGHT", 10, 0)
    f.copy = Button(f, "Copy", 80, function() B.Copy() end)
    f.copy:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -12, 12)
    f.clear = Button(f, "Clear", 80, function() B.Clear(B.state.which); B.state.index = 0; B.Refresh() end)
    f.clear:SetPoint("RIGHT", f.copy, "LEFT", -4, 0)
    f.hint = Label(f, 11)
    f.hint:SetPoint("RIGHT", f.clear, "LEFT", -10, 0)
    f:Hide()
    if type(UISpecialFrames) == "table" then
        B.frameName = "FormalizeForeverBugs"
        _G[B.frameName] = f   -- Escape closes it
        table.insert(UISpecialFrames, B.frameName)
    end
    return f
end

function B.Refresh()
    local f = B.window
    if not f then return end
    local st = B.state
    local items = B.Items(st.which, st.all)
    if st.index < 1 or st.index > #items then st.index = #items end   -- newest first shown
    local item = items[st.index]
    f.text = item and B.Text(item) or ("Nothing here: no " .. B.listNames[st.which]:lower() .. (st.which == "errors" and not st.all and " this session." or "."))
    f.edit:SetText(f.text)
    f.count:SetText(#items == 0 and "0 / 0" or (st.index .. " / " .. #items))
    f.scope.label:SetText(st.all and "All sessions" or "This session")
    if st.which == "errors" then f.scope:Show() else f.scope:Hide() end
    for _, t in ipairs(f.tabs) do Style(t, t.which == st.which and "tab.selected" or "tab", Kit()) end
    if f.prev.SetEnabled then f.prev:SetEnabled(st.index > 1); f.next:SetEnabled(st.index < #items) end
    f.hint:SetText("")
    B.unseen = false
end

-- Selects the whole report so Ctrl+C copies it.
function B.Copy()
    local f = B.window
    if not f then return end
    Call(f.edit, "SetFocus")
    Call(f.edit, "HighlightText")
    f.hintText = "Selected: press Ctrl+C"
    f.hint:SetText(f.hintText)
end

function B.Toggle(which)
    local fresh = not B.window
    B.window = B.window or Build()
    if not fresh and B.window:IsShown() and not which then B.window:Hide() return end
    if which then B.state.which, B.state.index = which, 0 end
    B.window:Show()
    B.Refresh()
end

-- The chat link [Forever Bugs] opens the window.
function B.OnLink(link)
    if type(link) == "string" and link:match("^addon:Formalize:bugs") then B.Toggle("errors") return true end
end
if hooksecurefunc and type(SetItemRef) == "function" then
    hooksecurefunc("SetItemRef", function(link) pcall(B.OnLink, link) end)
end
