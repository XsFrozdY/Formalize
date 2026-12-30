-- Formalize: pet happiness (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- The design's icon tinted by the pet's mood (green happy, yellow content, red unhappy); its
-- tooltip says the mood and the damage it gives; a click feeds the pet when "Feed Pet" is known.
local MOOD = { { 1, 0.3, 0.25, "Unhappy", "75%" }, { 1, 0.85, 0.2, "Content", "100%" }, { 0.35, 1, 0.35, "Happy", "125%" } }
X.Define("pethappy", {
    build = function(e)
        e.lf:SetScript("OnEnter", function(self)
            local h = S.Bindings.PetMood()
            if not GameTooltip or not h or not MOOD[h] then return end
            GameTooltip:SetOwner(self, "ANCHOR_TOP")
            GameTooltip:AddLine(MOOD[h][4], MOOD[h][1], MOOD[h][2], MOOD[h][3])
            GameTooltip:AddLine("Pet damage: " .. MOOD[h][5], 1, 1, 1)
            GameTooltip:Show()
        end)
        e.lf:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        if e.preview then return end
        local _, class = Call(UnitClass, "player")
        if class and class ~= "HUNTER" then return end   -- (only a hunter's pet has a mood)
        X.OutOfCombat(function()   -- the click: cast Feed Pet (the player then picks the food)
            local b = CreateFrame("Button", nil, e.lf, "SecureActionButtonTemplate")
            b:SetAllPoints()
            b:RegisterForClicks("AnyUp", "AnyDown")
            b:SetAttribute("type", "spell")
            b:SetAttribute("spell", (Call(S.Api("GetSpellInfo"), 6991)) or "Feed Pet")
            b:SetScript("OnEnter", function() e.lf:GetScript("OnEnter")(e.lf) end)
            b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
            if RegisterStateDriver then pcall(RegisterStateDriver, b, "visibility", "[@pet,exists] show; hide") end   -- (no pet: nothing to click)
        end)
    end,
    events = { "UNIT_HAPPINESS", "UNIT_PET", "PET_UI_UPDATE", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local h = S.Bindings.PetMood()
        if not h or not MOOD[h] or not Call(UnitExists, "pet") then e.lf:SetAlpha(0) return end
        e.lf:SetAlpha(1)
        X.Tint(e, MOOD[h][1], MOOD[h][2], MOOD[h][3])
    end,
})
