-- Formalize: where tooltips show (checklist 4.23, TipTac as inspiration). Native: works without any design.
--   tooltip.anchor  "default" (the game's corner) | "mouse" (follows the mouse) |
--                   "fixed" (a place you pick: while frames are unlocked a "Tooltip" box shows,
--                   drag it; kept in FormalizeDB.windows.tooltip)
-- Only tooltips the game would put in its default corner move (GameTooltip_SetDefaultAnchor);
-- tooltips an addon or a button places itself stay where they're put.
local S = Formalize
local T = {}
S.TooltipPos = T
local C = S.Config

if C then
    C.Define("tooltip.anchor", { kind = "choice", default = "default", label = "Tooltip position", section = "general", combat = true,
        choices = { { value = "default", label = "The game's corner" }, { value = "mouse", label = "Follows the mouse" },
            { value = "fixed", label = "A place I pick (drag it while frames are unlocked)" } } })
end

local function Mode() return C and C.Get("tooltip.anchor") or "default" end

-- the box for "fixed"
local box = CreateFrame("Frame", "FormalizeTooltipAnchor", UIParent)
box:SetSize(180, 60)
box:SetPoint("BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", -80, 140)
box:SetFrameStrata("DIALOG")
box:SetMovable(true)
box:EnableMouse(true)
box:RegisterForDrag("LeftButton")
box.bg = box:CreateTexture(nil, "BACKGROUND")
box.bg:SetAllPoints(box)
box.bg:SetColorTexture(0.2, 0.5, 0.9, 0.35)
box.text = box:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
box.text:SetPoint("CENTER")
box.text:SetText("Tooltip")
box:SetScript("OnDragStart", function(self) self:StartMoving() end)
box:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    local ok, p, _, rp, x, y = pcall(self.GetPoint, self)
    if ok and p then
        FormalizeDB.windows = FormalizeDB.windows or {}
        FormalizeDB.windows.tooltip = { p, rp, x, y }
    end
end)
box:Hide()
T.box = box

function T.Restore()
    local saved = type(FormalizeDB) == "table" and type(FormalizeDB.windows) == "table" and FormalizeDB.windows.tooltip
    if type(saved) == "table" and saved[1] then
        box:ClearAllPoints()
        box:SetPoint(saved[1], UIParent, saved[2] or saved[1], tonumber(saved[3]) or 0, tonumber(saved[4]) or 0)
    end
end

-- Where a default-anchored tooltip goes now. Returns the mode used.
function T.Place(tip, parent)
    local m = Mode()
    if m == "mouse" then
        tip:SetOwner(parent or UIParent, "ANCHOR_CURSOR_RIGHT", 24, 4)
    elseif m == "fixed" then
        tip:ClearAllPoints()
        tip:SetPoint("BOTTOMRIGHT", box, "BOTTOMRIGHT", 0, 0)
    end
    return m
end

if hooksecurefunc and type(GameTooltip_SetDefaultAnchor) == "function" then
    hooksecurefunc("GameTooltip_SetDefaultAnchor", function(tip, parent)
        if Mode() ~= "default" then pcall(T.Place, tip, parent) end
    end)
end

-- the box shows while frames are unlocked and the mode is "fixed"
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
ev:SetScript("OnEvent", function(_, e) if e == "PLAYER_LOGIN" then pcall(T.Restore) end end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.25 then return end
    acc = 0
    local want = S.unlocked and Mode() == "fixed"
    if want ~= box:IsShown() then box:SetShown(want and true or false) end
    T.boxShown = want
end)
