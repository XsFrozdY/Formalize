-- Formalize: what the buttons roles share. See Extras.lua.
local S = Formalize
local X = S.Extras

-- A clickable square inside the role, with a game icon (the game's own picture) and a tooltip.
local function IconButton(e, parent, size, template)
    local b = CreateFrame("Button", nil, parent or e.lf, template)
    b:SetSize(size, size)
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetAllPoints()
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    return b
end
local function Tip(b, fn)
    b:SetScript("OnEnter", function(self)
        if not GameTooltip then return end
        GameTooltip:SetOwner(self, "ANCHOR_TOP")
        fn(GameTooltip)
        GameTooltip:Show()
    end)
end

-- (used by the files beside this one)
X.IconButton = IconButton
X.Tip = Tip
