-- Formalize: a gear button on every Widget (checklist 4.14). Point at a Widget out of combat and
-- one small gear shows at its top right corner; a click opens that Widget's own settings (the
-- Widgets tab, at it). One button serves them all. The meter has a Settings button of its own.
-- Setting general.gear turns it off. Frames that don't take the mouse stay that way: the place of
-- the pointer is looked at five times a second, so the camera still turns over them.
local S = Formalize
local G = {}
S.Gear = G
local C = S.Config
C.Define("general.gear", { kind = "bool", default = true, label = "Gear button on Widgets (point at one)", section = "general", combat = true })

local SIZE, WAIT = 18, 0.2
local button

local function Over(f)
    if not f or type(f.IsMouseOver) ~= "function" then return false end
    local ok, over = pcall(f.IsMouseOver, f)
    return ok and over == true
end

local function HasOwn(f)
    for _, l in ipairs(type(f.FormalizeDef.layers) == "table" and f.FormalizeDef.layers or {}) do
        if l.kind == "meter" then return true end
    end
    return false
end

-- The Widget under the pointer: the smallest one when they overlap.
function G.Find()
    local best, area
    for _, f in ipairs(S.parents or {}) do
        if f.FormalizeDef and f.FormalizeKey and not f.FormalizeDef.offscreen and not (S.FrameMenu and S.FrameMenu.IsWindow(f))
            and not HasOwn(f) and f.IsVisible and f:IsVisible() and Over(f) then
            local a = (f:GetWidth() or 0) * (f:GetHeight() or 0)
            if not area or a < area then best, area = f, a end
        end
    end
    return best
end

local function Make()
    local b = CreateFrame("Button", "FormalizeWidgetGear", UIParent)
    b:SetSize(SIZE, SIZE)
    b:SetFrameStrata("HIGH")
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetAllPoints()
    if S.Style and S.Style.Icon then S.Style.Icon(b.icon, "settings", "Interface\\Icons\\INV_Misc_Gear_01") end
    b:SetScript("OnClick", function(self)
        if self.target and S.Settings and S.Settings.OpenFor then S.Settings.OpenFor(self.target.FormalizeKey) end
    end)
    b:SetScript("OnEnter", function(self)
        if not GameTooltip or not self.target then return end
        GameTooltip:SetOwner(self, "ANCHOR_TOP")
        GameTooltip:SetText((self.target.FormalizeDef.name or "This Widget") .. ": settings")
        GameTooltip:Show()
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    b:Hide()
    G.button = b
    return b
end

function G.Check()
    if C.Get("general.gear") == false or InCombatLockdown() then
        if button then button:Hide() end
        return nil
    end
    if button and button:IsShown() and Over(button) then return button.target end   -- on its way to the click
    local f = G.Find()
    if not f then
        if button then button:Hide() end
        return nil
    end
    button = button or Make()
    if button.target ~= f or not button:IsShown() then
        button.target = f
        button:ClearAllPoints()
        button:SetPoint("TOPRIGHT", f, "TOPRIGHT", 0, 0)
        button:Show()
    end
    return f
end

local watch, since = CreateFrame("Frame"), 0
watch:SetScript("OnUpdate", function(_, elapsed)
    since = since + (elapsed or 0)
    if since < WAIT then return end
    since = 0
    G.Check()
end)
watch:RegisterEvent("PLAYER_REGEN_DISABLED")
watch:SetScript("OnEvent", function() if button then button:Hide() end end)
