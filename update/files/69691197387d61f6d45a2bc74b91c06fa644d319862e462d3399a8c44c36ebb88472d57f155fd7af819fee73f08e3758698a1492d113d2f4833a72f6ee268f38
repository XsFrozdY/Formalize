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

local SIZE = 22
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

-- Takes the other addons' minimap buttons into the panel, in a grid. Out of combat only.
function A.Gather()
    if InCombatLockdown and InCombatLockdown() then return 0 end
    local find = S.Extras and S.Extras.AddonButtons
    local list = find and find() or {}
    local p = A.Panel()
    local size, gap, per = 28, 4, 6
    for i, f in ipairs(list) do
        if not A.taken[f] then A.taken[f] = { parent = f:GetParent() } end
        f:SetParent(p)
        f:ClearAllPoints()
        f:SetPoint("TOPLEFT", p, "TOPLEFT", 8 + ((i - 1) % per) * (size + gap), -8 - math.floor((i - 1) / per) * (size + gap))
        f:SetFrameLevel(p:GetFrameLevel() + 2)
        f:Show()
    end
    local cols = math.max(1, math.min(per, #list))
    local rows = math.max(1, math.ceil(#list / per))
    p:SetSize(16 + cols * (size + gap) - gap, 16 + rows * (size + gap) - gap)
    if #list == 0 then p:SetSize(150, 36) end
    p.empty:SetShown(#list == 0)
    A.count = #list
    return #list
end

-- Gives the buttons back to the minimap (setting off, or a design's addon box takes them).
function A.Release()
    if InCombatLockdown and InCombatLockdown() then return end
    for f, info in pairs(A.taken) do
        pcall(f.SetParent, f, info.parent or Minimap)
    end
    A.taken = {}
end

function A.Toggle()
    local p = A.Panel()
    if p:IsShown() then p:Hide() return end
    A.Gather()
    p:ClearAllPoints()
    p:SetPoint("TOPRIGHT", box or Minimap or UIParent, "BOTTOMLEFT", -2, -2)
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

-------------------------------------------------------------------- refresh
function A.Refresh()
    A.Build()
    local boxOn = Setting("minimap.addonbox") and not A.DesignHas("addonbox")
    if gear then gear:SetShown(true) end
    if box then box:SetShown(boxOn) end
    if boxOn then A.Gather() else A.Release(); if panel then panel:Hide() end end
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
if S.AddCommand then S.AddCommand({ "addons", "addonbox" }, "the addon box (other addons' minimap buttons)", function() A.Toggle() end) end
