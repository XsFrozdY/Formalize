-- Formalize: mail (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- The design's own envelope, shown while there is unread mail; its tooltip names the senders.
local function HasMail()
    if C_Mail and C_Mail.HasNewMail then return Call(C_Mail.HasNewMail) end
    return Call(HasNewMail)
end
X.Define("mail", {
    build = function(e)
        e.lf:EnableMouse(true)
        e.lf:SetScript("OnEnter", function(self)
            if not GameTooltip then return end
            GameTooltip:SetOwner(self, "ANCHOR_BOTTOMLEFT")
            GameTooltip:AddLine("New mail")
            local senders = { Call((C_Mail and C_Mail.GetLatestThreeSenders) or GetLatestThreeSenders) }
            for _, name in ipairs(senders) do GameTooltip:AddLine(tostring(name), 1, 1, 1) end
            GameTooltip:Show()
        end)
        e.lf:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    end,
    events = { "UPDATE_PENDING_MAIL", "MAIL_CLOSED", "PLAYER_ENTERING_WORLD" },
    poll = "slow",
    update = function(e) e.lf:SetAlpha(HasMail() and 1 or 0) end,
})
