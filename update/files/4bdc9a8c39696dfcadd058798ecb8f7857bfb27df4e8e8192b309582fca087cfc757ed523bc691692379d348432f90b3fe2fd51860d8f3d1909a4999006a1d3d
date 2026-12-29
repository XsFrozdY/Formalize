-- Formalize: hearthstone (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num, Now = X.Call, X.Num, X.Now
local Tip = X.Tip

-- Uses the Hearthstone (item 6948); the design's shape with a cooldown swipe and time left.
local HEARTH = 6948
X.Define("hearth", {
    build = function(e)
        e.icon = e.lf:CreateTexture(nil, "ARTWORK")
        e.icon:SetPoint("TOPLEFT", e.lf, "TOPLEFT", 2, -2)
        e.icon:SetPoint("BOTTOMRIGHT", e.lf, "BOTTOMRIGHT", -2, 2)
        e.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        e.icon:SetTexture(Call(C_Item and C_Item.GetItemIconByID or GetItemIcon, HEARTH) or 134414)
        if S.Style and S.Style.MaskShape then S.Style.MaskShape(e.icon, e.lf, S.Style.Kit and S.Style.Kit(e.layout)) end
        e.cd = CreateFrame("Cooldown", nil, e.lf, "CooldownFrameTemplate")
        e.cd:SetAllPoints()
        e.time = X.Text(e, 11); e.time:SetPoint("CENTER")
        if e.preview then return end
        X.OutOfCombat(function()
            local b = CreateFrame("Button", nil, e.lf, "SecureActionButtonTemplate")
            b:SetAllPoints()
            b:RegisterForClicks("AnyUp", "AnyDown")
            b:SetAttribute("type", "item")
            b:SetAttribute("item", "item:" .. HEARTH)
            Tip(b, function(t)
                t:AddLine((Call(GetItemInfo, HEARTH)) or "Hearthstone")
                local bind = Call(GetBindLocation)
                if bind then t:AddLine(bind, 1, 1, 1) end
            end)
            b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        end)
    end,
    events = { "BAG_UPDATE_COOLDOWN", "PLAYER_ENTERING_WORLD" },
    poll = "slow",
    update = function(e)
        local start, dur = Call((C_Container and C_Container.GetItemCooldown) or GetItemCooldown, HEARTH)
        start, dur = Num(start), Num(dur)
        if start and dur and dur > 1.5 and start > 0 then
            pcall(e.cd.SetCooldown, e.cd, start, dur)
            e.time:SetText(X.Clock(start + dur - Now()))
        else
            pcall(e.cd.Clear, e.cd)
            e.time:SetText("")
        end
    end,
})
