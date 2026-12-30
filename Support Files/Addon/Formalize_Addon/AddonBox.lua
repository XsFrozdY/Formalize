-- Formalize: the native addon box and mail icon at the minimap (checklist 4.12, U1 10.6-10.8).
-- Native: works without any design. At the minimap's edge: Formalize's gear (opens the settings),
-- under it the addon box (a click opens a panel with every other addon's minimap button in a
-- grid, so they no longer ring the minimap), and an envelope while there is unread mail (its
-- tooltip names the senders; Blizzard's own mail icon is hidden then). When a design has its own
-- addon box or mail icon (the "addonbox" / "mail" roles, which a Mini Map Widget comes with),
-- that one is used and the native one stays hidden.
local S = Formalize
local A = {}
S.AddonBox = A
local C = S.Config

if C then
    C.Define("minimap.addonbox", { kind = "bool", default = true, label = "Addon box at the minimap (other addons' buttons gathered)", section = "general" })
    C.Define("minimap.mail", { kind = "bool", default = true, label = "Mail icon at the minimap when there's mail", section = "general" })
end
local function Setting(k) return not C or C.Get(k) ~= false end
local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c = pcall(fn, ...) if ok then return a, b, c end end end

-- A design's own role is in use
function A.DesignHas(kind)
    for _, e in ipairs((S.Extras and S.Extras.built) or {}) do
        if e.kind == kind and not e.preview and e.lf and not e.lf.FormalizeDisabled then return true end
    end
    return false
end

-- Has the design a settings button of its own on the screen?
function A.DesignSettings()
    for _, layout in ipairs(S.layouts or {}) do
        if not S.IsActive or S.IsActive(layout) then
            for _, f in ipairs(layout.frames or {}) do
                local p = f.FormalizeDef
                if f.FormalizeOn and type(p) == "table" and not (p.settings or p.skin or p.offscreen) then
                    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
                        local a = tostring(l.action or ""):lower()
                        if (a == "settings" or a == "formalize") and not l.disabled then return true end
                    end
                end
            end
        end
    end
    return false
end

local SIZE = 24
local function IconButton(name, icon, fallback, tip)
    local b = CreateFrame("Button", name, Minimap or UIParent)
    b:SetSize(SIZE, SIZE)
    b:SetFrameStrata("MEDIUM")
    b:SetFrameLevel(((Minimap and Minimap:GetFrameLevel()) or 1) + 8)
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetAllPoints()
    if S.Style and S.Style.Icon then S.Style.Icon(b.icon, icon, fallback) else b.icon:SetTexture(fallback) end
    b:SetScript("OnEnter", function(self)
        if not GameTooltip then return end
        GameTooltip:SetOwner(self, "ANCHOR_LEFT")
        tip(GameTooltip)
        GameTooltip:Show()
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    return b
end

-------------------------------------------------------------------- the gear and the addon box
local gear, box, panel
A.taken = {}

function A.Panel()
    if panel then return panel end
    panel = CreateFrame("Frame", "FormalizeAddonBox", UIParent)
    panel:SetFrameStrata("DIALOG")
    panel:SetClampedToScreen(true)
    panel:EnableMouse(true)
    panel:Hide()
    if S.Style and S.Style.Apply then pcall(S.Style.Apply, panel, "panel", S.Style.Active and S.Style.Active() or nil) end
    panel.empty = panel:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    panel.empty:SetPoint("CENTER")
    panel.empty:SetText("No other addon buttons")
    if type(UISpecialFrames) == "table" then table.insert(UISpecialFrames, "FormalizeAddonBox") end
    return panel
end

-- The buttons in `taken` that are still in `host` go back where they were, at their own size.
local function GiveBack(taken, host)
    for f, info in pairs(taken) do
        if f:GetParent() == host then
            pcall(f.SetParent, f, info.parent or Minimap)
            if info.scale then pcall(f.SetScale, f, info.scale) end
        end
    end
end

-- Takes the other addons' minimap buttons into the panel, in a grid. Out of combat only.
function A.Gather()
    if InCombatLockdown and InCombatLockdown() then return 0 end
    local find = S.Extras and S.Extras.AddonButtons
    local p = A.Panel()
    local list = {}
    for f in pairs(A.taken) do if f:GetParent() == p and f:IsShown() then list[#list + 1] = f end end
    for _, f in ipairs(find and find() or {}) do list[#list + 1] = f end
    table.sort(list, function(a, b) return tostring(a:GetName()) < tostring(b:GetName()) end)
    if #list > 0 then p:SetSize(S.Extras.LayAddonButtons(p, list, A.taken, 6, 28, 4, 8)) else p:SetSize(150, 36) end
    p.empty:SetShown(#list == 0)
    A.count = #list
    return #list
end

-- Gives the buttons back to the minimap (setting off, or a design's addon box takes them).
function A.Release()
    if InCombatLockdown and InCombatLockdown() then return end
    GiveBack(A.taken, panel)
    A.taken = {}
end

-- The design's own addon box, while it is one of the Widgets in use.
local function OwnBox()
    for _, e in ipairs((S.Extras and S.Extras.built) or {}) do
        local f = e.kind == "addonbox" and not e.preview and e.lf and not e.lf.FormalizeDisabled and e.lf:GetParent()
        if f and f.FormalizeOn then return f end
    end
end
A.OwnBox = OwnBox

-- Buttons that stay round the map stand outside the design's ring, not on it.
function A.OutsideMap()
    local mm, lf = Minimap, S.Render and S.Render.minimapOwner
    if not mm or not lf then return end
    local d, p = lf.FormalizeLayerDef, lf:GetParent() and lf:GetParent().FormalizeDef
    if type(d) ~= "table" or type(p) ~= "table" then return end
    local out = math.max(0, (math.min(tonumber(p.w) or 0, tonumber(p.h) or 0) - math.min(tonumber(d.w) or 0, tonumber(d.h) or 0)) / 2)
    local lib = type(LibStub) == "table" and LibStub.GetLibrary and LibStub:GetLibrary("LibDBIcon-1.0", true)
    if lib and lib.SetButtonRadius then pcall(lib.SetButtonRadius, lib, out + 10) end
    A.radius = out + 10
    -- (those of addons without that library: pushed out along the line they stand on)
    local mx, my = mm:GetCenter()
    if not mx or d.shape ~= "circle" then return end
    local far = (mm:GetWidth() or 0) / 2 + out + 10
    for _, f in ipairs(S.Extras.AddonButtons()) do
        if not tostring(f:GetName()):find("^LibDBIcon") and f:GetParent() == mm then
            local x, y = f:GetCenter()
            local k = x and f:GetScale() or 1
            local dx, dy = x and x * k - mx or 0, x and y * k - my or 0
            local r = math.sqrt(dx * dx + dy * dy)
            if r > 20 and r < far - 1 then
                f:ClearAllPoints()
                f:SetPoint("CENTER", mm, "CENTER", dx / r * far / k, dy / r * far / k)
            end
        end
    end
end

function A.Toggle()
    local own = OwnBox()
    if own then
        if InCombatLockdown and InCombatLockdown() then return end
        own:SetShown(not own:IsShown())
        return
    end
    local p = A.Panel()
    if p:IsShown() then p:Hide() return end
    A.Gather()
    p:ClearAllPoints()
    -- away from the nearest edges of the screen: up from the lower half, left from the right half
    local at = box or Minimap or UIParent
    local x, y = at:GetCenter()
    local k = at:GetEffectiveScale() / UIParent:GetEffectiveScale()
    local up, left = y and y * k < UIParent:GetHeight() / 2, not x or x * k > UIParent:GetWidth() / 2
    p:SetPoint((up and "BOTTOM" or "TOP") .. (left and "RIGHT" or "LEFT"), at, (up and "TOP" or "BOTTOM") .. (left and "LEFT" or "RIGHT"), left and -2 or 2, up and 2 or -2)
    p:Show()
end

function A.Build()
    if gear or not Minimap then return end
    gear = IconButton("FormalizeMinimapGear", "settings", "Interface\\Icons\\INV_Misc_Gear_01", function(t)
        t:AddLine("Formalize")
        t:AddLine("Click: settings", 1, 1, 1)
    end)
    gear:SetPoint("BOTTOMLEFT", Minimap, "BOTTOMLEFT", -4, 22)
    gear:SetScript("OnClick", function() if S.Settings and S.Settings.Toggle then S.Settings.Toggle() end end)
    box = IconButton("FormalizeAddonBoxButton", "addons", "Interface\\Icons\\INV_Misc_Bag_07", function(t)
        t:AddLine("Addon box")
        t:AddLine(("%d addon buttons"):format(A.count or 0), 1, 1, 1)
        t:AddLine("Click: show them", 0.7, 0.7, 0.7)
    end)
    box:SetPoint("TOP", gear, "BOTTOM", 0, -3)
    box:SetScript("OnClick", function() A.Toggle() end)
    A.gear, A.box = gear, box
end

-------------------------------------------------------------------- mail
local mail
local function HasMail()
    if C_Mail and C_Mail.HasNewMail then return Call(C_Mail.HasNewMail) end
    return Call(HasNewMail)
end
function A.Mail()
    if not mail and Minimap then
        mail = IconButton("FormalizeMinimapMail", "mail", "Interface\\Icons\\INV_Letter_15", function(t)
            t:AddLine("New mail")
            local senders = { Call((C_Mail and C_Mail.GetLatestThreeSenders) or GetLatestThreeSenders) }
            for _, name in ipairs(senders) do t:AddLine(tostring(name), 1, 1, 1) end
        end)
        mail:SetPoint("TOPRIGHT", Minimap, "TOPRIGHT", 2, -2)
        mail:EnableMouse(true)
        A.mailIcon = mail
    end
    if not mail then return false end
    local show = Setting("minimap.mail") and HasMail() and not A.DesignHas("mail") and true or false
    mail:SetShown(show)
    -- Blizzard's own envelope steps aside while ours shows
    local own = rawget(_G, "MiniMapMailFrame") or (MinimapCluster and rawget(MinimapCluster, "IndicatorFrame") and rawget(MinimapCluster.IndicatorFrame, "MailFrame"))
    if type(own) == "table" and own.SetAlpha then own:SetAlpha(show and 0 or 1) end
    A.mailShown = show
    return show
end

-------------------------------------------------------------------- the group finder's eye
-- The game hangs it in its own corner of the map or in its micro menu, and those are gone while a design has a map of its
-- own: then it stands in the lower right corner of that map. When it shows is up to the game.
local eyeHome, eyeBusy, eyeHooked
local function EyeButton()
    for _, n in ipairs({ "QueueStatusButton", "QueueStatusMinimapButton", "MiniMapLFGFrame" }) do
        local b = rawget(_G, n)
        if type(b) == "table" and b.SetPoint and b.GetParent then return b end
    end
end
local function PlaceEye(b)
    local lf = S.Render and S.Render.minimapOwner
    local host = lf and lf:GetParent()
    if host then
        if not eyeHome then
            eyeHome = { parent = b:GetParent(), scale = b:GetScale(), points = {} }
            for i = 1, tonumber(b:GetNumPoints()) or 0 do eyeHome.points[i] = { b:GetPoint(i) } end
        end
        local w = tonumber(b:GetWidth()) or 0
        b:SetParent(host)
        b:SetScale(w > 0 and 32 / w or 1)
        b:SetFrameLevel(math.max(host:GetFrameLevel(), Minimap and Minimap:GetFrameLevel() or 0) + 60)
        b:ClearAllPoints()
        b:SetPoint("BOTTOMRIGHT", host, "BOTTOMRIGHT", -2, 2)
        if not eyeHooked and hooksecurefunc then
            eyeHooked = true
            local function again()   -- (the game puts it back at every layout of its own)
                if not eyeBusy and S.Render.minimapOwner then S.After(0, function() pcall(A.Eye) end) end
            end
            pcall(hooksecurefunc, b, "SetPoint", again)
            pcall(hooksecurefunc, b, "SetParent", again)
        end
    elseif eyeHome then
        b:SetParent(eyeHome.parent)
        b:SetScale(eyeHome.scale or 1)
        b:ClearAllPoints()
        for _, p in ipairs(eyeHome.points) do b:SetPoint(unpack(p)) end
        eyeHome = nil
    end
end
function A.Eye()
    local b = EyeButton()
    if not b or eyeBusy then return end
    if InCombatLockdown and InCombatLockdown() then return end   -- (again after the fight: PLAYER_REGEN_ENABLED)
    eyeBusy = true
    pcall(PlaceEye, b)
    eyeBusy = false
end

-------------------------------------------------------------------- refresh
function A.Refresh()
    A.Build()
    A.Eye()
    -- one settings button: the design's own, where it has one
    local on = Setting("minimap.addonbox")
    if gear then gear:SetShown(not A.DesignSettings()) end
    if box then
        -- the corners of the design's map are free: the button for the addon box in the lower left one, the gear over it
        local lf = S.Render and S.Render.minimapOwner
        local host = lf and lf:GetParent() or Minimap
        box:SetParent(host)
        box:SetFrameLevel(math.max(host:GetFrameLevel(), Minimap:GetFrameLevel()) + 60)
        box:ClearAllPoints()
        box:SetPoint("BOTTOMLEFT", host, "BOTTOMLEFT", 2, 2)
        gear:SetParent(host)
        gear:SetFrameLevel(box:GetFrameLevel())
        gear:ClearAllPoints()
        gear:SetPoint("BOTTOM", box, "TOP", 0, 3)
        box:SetShown(on)
    end
    -- a design's box that is not in use (any more) lets go of them first
    local own = OwnBox()
    if not (InCombatLockdown and InCombatLockdown()) then
        for _, e in ipairs((S.Extras and S.Extras.built) or {}) do
            if e.kind == "addonbox" and e.taken and e.lf and e.lf:GetParent() ~= own then GiveBack(e.taken, e.lf); e.taken = {} end
        end
    end
    if on and not own then A.Gather() else
        A.Release()
        if panel then panel:Hide() end
    end
    A.OutsideMap()
    A.Mail()
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "UPDATE_PENDING_MAIL", "MAIL_INBOX_UPDATE", "MAIL_CLOSED", "PLAYER_REGEN_ENABLED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_ENTERING_WORLD" or e == "PLAYER_REGEN_ENABLED" then
        -- other addons make their minimap buttons late: look again a moment after
        if S.After then S.After(2, function() pcall(A.Refresh) end) end
        pcall(A.Refresh)
    else
        pcall(A.Mail)
    end
end)
if C and C.OnChange then
    C.OnChange("minimap.addonbox", function() pcall(A.Refresh) end)
    C.OnChange("minimap.mail", function() pcall(A.Mail) end)
end
local prevActive = S.ApplyActive
if prevActive then
    S.ApplyActive = function(...)
        local r = { prevActive(...) }
        if gear and S.After then S.After(0.1, function() pcall(A.Refresh) end) end
        return unpack(r, 1, table.maxn(r))
    end
end
if S.AddCommand then S.AddCommand({ "addons", "addonbox" }, "the addon box (other addons' minimap buttons)", function() A.Toggle() end) end
