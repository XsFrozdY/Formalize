-- Formalize: where tooltips show (checklist 4.23, TipTac as inspiration). Native: works without any design.
--   tooltip.side    on which of the pointer's eight sides it follows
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
    C.Define("tooltip.anchor", { kind = "choice", default = "mouse", label = "Tooltip position", section = "general", combat = true,
        choices = { { value = "default", label = "The game's corner" }, { value = "mouse", label = "Follows the mouse" },
            { value = "fixed", label = "A place I pick (drag it while frames are unlocked)" } } })
    C.Define("tooltip.side", { kind = "choice", default = "topright", label = "Placement relative to mouse", section = "general", combat = true,
        choices = { { value = "top", label = "Above" }, { value = "bottom", label = "Below" }, { value = "right", label = "Right" }, { value = "left", label = "Left" },
            { value = "topleft", label = "Top left" }, { value = "topright", label = "Top right" }, { value = "bottomleft", label = "Bottom left" },
            { value = "bottomright", label = "Bottom right" } } })
end

local function Mode() return C and C.Get("tooltip.anchor") or "mouse" end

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

-- Beside the pointer, never under it: the tooltip hangs on a small point that goes with the mouse. Where it would
-- leave the screen it changes to the other side.
local GAP, ARROW = 8, 24   -- (the arrow itself reaches to the right and down)
local point = CreateFrame("Frame", nil, UIParent)
point:SetSize(1, 1)
point:SetPoint("BOTTOMLEFT", UIParent, "BOTTOMLEFT", 0, 0)
point:Hide()
T.point = point
-- side ("topleft" ...), the pointer, the screen, the tooltip's size -> -1 / 0 / 1 across and up, and its corner's offsets
function T.Beside(side, x, y, sw, sh, w, h)
    local sx = side:find("left", 1, true) and -1 or side:find("right", 1, true) and 1 or 0
    local sy = side:find("top", 1, true) and 1 or side:find("bottom", 1, true) and -1 or 0
    if sx == 1 and x + ARROW + w > sw and x - GAP - w >= 0 then sx = -1 elseif sx == -1 and x - GAP - w < 0 and x + ARROW + w <= sw then sx = 1 end
    if sy == 1 and y + GAP + h > sh and y - ARROW - h >= 0 then sy = -1 elseif sy == -1 and y - ARROW - h < 0 and y + GAP + h <= sh then sy = 1 end
    return sx, sy, sx == 1 and ARROW or sx == -1 and -GAP or 0, sy == 1 and GAP or sy == -1 and -ARROW or 0
end
local function Known(v) return type(v) == "number" and not (S.Bindings and S.Bindings.IsSecret(v)) and v or nil end
local function Size(tip, name)
    local ok, v = pcall(tip[name], tip)
    local good, k = pcall(tip.GetEffectiveScale, tip)
    return (ok and Known(v) or 0) * (good and Known(k) or 1) / UIParent:GetEffectiveScale()
end
local function Follow()
    local tip = point.tip
    local x, y = GetCursorPosition()
    local k = UIParent:GetEffectiveScale()
    x, y = x / k, y / k
    local sx, sy, ox, oy = T.Beside(C and C.Get("tooltip.side") or "topright", x, y, UIParent:GetWidth(), UIParent:GetHeight(), Size(tip, "GetWidth"), Size(tip, "GetHeight"))
    point:ClearAllPoints()
    point:SetPoint("CENTER", UIParent, "BOTTOMLEFT", x + ox, y + oy)
    local corner = (sy == 1 and "BOTTOM" or sy == -1 and "TOP" or "") .. (sx == 1 and "LEFT" or sx == -1 and "RIGHT" or "")
    if point.corner ~= corner then
        point.corner = corner
        tip:ClearAllPoints()
        tip:SetPoint(corner, point, "CENTER", 0, 0)
    end
end
T.Follow = Follow
point:SetScript("OnUpdate", function()
    local tip = point.tip
    local there = tip and tip:IsShown()
    -- (somebody else has it now, or it is gone: let go)
    if not tip or (point.seen and not there) or tip:GetOwner() ~= point.owner then point.tip = nil point:Hide() return end
    point.seen = point.seen or there
    pcall(Follow)
end)
function T.AtMouse(tip, owner)
    owner = owner or UIParent
    tip:SetOwner(owner, "ANCHOR_NONE")
    point.tip, point.owner, point.corner, point.seen = tip, owner, nil, nil
    Follow()
    point:Show()
end
-- A tooltip of Formalize's own things: beside the mouse, or where its place is otherwise.
function T.Own(tip, owner, anchor)
    if Mode() ~= "mouse" or not pcall(T.AtMouse, tip, owner) then tip:SetOwner(owner, anchor) end
end

-- Where a default-anchored tooltip goes now. Returns the mode used.
function T.Place(tip, parent)
    local m = Mode()
    if m == "mouse" then
        T.AtMouse(tip, parent)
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
