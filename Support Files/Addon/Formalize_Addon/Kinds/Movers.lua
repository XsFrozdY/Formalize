-- Formalize: layer kind "bags" (and the micro buttons' own places): real Blizzard buttons moved into the box.
local S = Formalize
local W = S.Widgets
local RestoreHome, SaveHome, Vector = W.RestoreHome, W.SaveHome, W.Vector

---------------------------------------------------------------------------
-- micromenu / bags: real Blizzard buttons moved into the box.
---------------------------------------------------------------------------
local MICRO_NAMES = { "CharacterMicroButton", "ProfessionMicroButton", "PlayerSpellsMicroButton", "SpellbookMicroButton",
    "TalentMicroButton", "AchievementMicroButton", "QuestLogMicroButton", "HousingMicroButton", "GuildMicroButton",
    "SocialsMicroButton", "LFDMicroButton", "LFGMicroButton", "PVPMicroButton", "CollectionsMicroButton", "EJMicroButton",
    "WorldMapMicroButton", "StoreMicroButton", "MainMenuMicroButton", "HelpMicroButton" }
local BAG_NAMES = { "CharacterReagentBag0Slot", "CharacterBag3Slot", "CharacterBag2Slot", "CharacterBag1Slot",
    "CharacterBag0Slot", "MainMenuBarBackpackButton", "KeyRingButton" }

local movers = {}   -- "micromenu" / "bags" -> { lf = owner, buttons = {...} }

local function MoverButtons(what)
    local list = {}
    local names = BAG_NAMES
    if what == "micromenu" then
        names = MICRO_NAMES
        if type(MICRO_BUTTONS) == "table" and #MICRO_BUTTONS > 0 then names = MICRO_BUTTONS end
    end
    for _, n in ipairs(names) do
        local b = type(n) == "string" and _G[n] or nil
        if type(b) == "table" and b.SetPoint then list[#list + 1] = b end
    end
    return list
end

local moving = false
local function LayoutMover(what)
    local m = movers[what]
    if not m or moving then return end
    moving = true
    pcall(function()
        local lf = m.lf
        local shown = {}
        for _, b in ipairs(m.buttons) do
            if b:IsShown() then shown[#shown + 1] = b end
        end
        local n = #shown
        if n == 0 then return end
        local w, h = lf:GetWidth(), lf:GetHeight()
        local vertical = h > w
        local cw, ch = vertical and w or (w / n), vertical and (h / n) or h
        for i, b in ipairs(shown) do
            local bw, bh = b:GetWidth(), b:GetHeight()
            if not bw or bw <= 0 then bw = cw end
            if not bh or bh <= 0 then bh = ch end
            local s = math.min(cw / bw, ch / bh)
            if s <= 0 then s = 1 end
            local cx = vertical and (w / 2) or ((i - 0.5) * cw)
            local cy = vertical and ((i - 0.5) * ch) or (h / 2)
            if b:GetParent() ~= lf then b:SetParent(lf) end
            b:SetScale(s)
            b:ClearAllPoints()
            b:SetPoint("CENTER", lf, "TOPLEFT", cx / s, -cy / s)
            if b.SetFrameLevel then b:SetFrameLevel(lf:GetFrameLevel() + 3) end
        end
    end)
    moving = false
end
W.LayoutMover = LayoutMover

local moverHooked = setmetatable({}, { __mode = "k" })   -- (no keys written into Blizzard buttons)
local function HookMover(what, b)
    if moverHooked[b] or not hooksecurefunc then return end
    moverHooked[b] = true
    local function again()
        local m = movers[what]
        if m and not moving then LayoutMover(what) end
    end
    hooksecurefunc(b, "SetPoint", again)
    hooksecurefunc(b, "SetParent", again)
    hooksecurefunc(b, "Show", again)
    hooksecurefunc(b, "Hide", again)
    if b.HookScript then
        b:HookScript("OnShow", again)
        b:HookScript("OnHide", again)
    end
end

local globalHooks = false
local function HookBlizzardLayouts()
    if globalHooks or not hooksecurefunc then return end
    globalHooks = true
    local function again() for what in pairs(movers) do LayoutMover(what) end end
    for _, fn in ipairs({ "UpdateMicroButtons", "UpdateMicroButtonsParent", "MoveMicroButtons" }) do
        if type(_G[fn]) == "function" then hooksecurefunc(fn, again) end
    end
    for _, n in ipairs({ "MicroMenu", "MicroMenuContainer", "BagsBar" }) do
        local fr = _G[n]
        if type(fr) == "table" and type(fr.Layout) == "function" then hooksecurefunc(fr, "Layout", again) end
    end
end

function W.PlaceMover(what, lf)
    if lf.FormalizeDisabled then return end
    local m = movers[what]
    if m and m.lf == lf then LayoutMover(what) return end
    if m then W.RestoreMover(what, m.lf) end
    local buttons = MoverButtons(what)
    for _, b in ipairs(buttons) do SaveHome(b); HookMover(what, b) end
    movers[what] = { lf = lf, buttons = buttons }
    if what == "bags" and BagBarExpandToggle and BagBarExpandToggle.Hide then
        SaveHome(BagBarExpandToggle)
        pcall(BagBarExpandToggle.Hide, BagBarExpandToggle)
    end
    HookBlizzardLayouts()
    LayoutMover(what)
end

function W.RestoreMover(what, lf)
    local m = movers[what]
    if not m or (lf and m.lf ~= lf) then return end
    movers[what] = nil
    moving = true
    for _, b in ipairs(m.buttons) do RestoreHome(b) end
    moving = false
    if what == "bags" and BagBarExpandToggle and BagBarExpandToggle.Show then pcall(BagBarExpandToggle.Show, BagBarExpandToggle) end
    pcall(function()
        if what == "micromenu" then
            if MicroMenu and MicroMenu.Layout then MicroMenu:Layout() end
            if UpdateMicroButtons then UpdateMicroButtons() end
        elseif BagsBar and BagsBar.Layout then
            BagsBar:Layout()
        end
    end)
end

function W.BuildMover(lf, layout, l, preview, what)
    if what == "micromenu" and W.BuildMicroMenu then return W.BuildMicroMenu(lf, layout, l, preview) end
    Vector(lf, layout, l)
    if preview then return end
    lf.FormalizeActivate = function(on)
        if on then W.PlaceMover(what, lf) else W.RestoreMover(what, lf) end
    end
end
