-- Formalize: mail (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- An envelope on the design's own ground, shown while there is unread mail; its tooltip names the senders.
local function HasMail()
    if C_Mail and C_Mail.HasNewMail then return Call(C_Mail.HasNewMail) end
    return Call(HasNewMail)
end
X.Define("mail", {
    build = function(e)
        local size = math.max(8, math.min(e.w, e.h) - 4)
        e.mark = e.lf:CreateTexture(nil, "ARTWORK")
        e.mark:SetSize(size, size)
        e.mark:SetPoint("CENTER")
        if S.Style and S.Style.Icon then S.Style.Icon(e.mark, "info_mail", "Interface\\Minimap\\Tracking\\Mailbox") end
        if e.preview then return end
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
    update = function(e)
        local has = X.Is(HasMail) and true or false
        e.lf:SetAlpha(has and 1 or 0)
        if not e.preview then e.lf:EnableMouse(has) end   -- (nothing there: nothing to point at either)
    end,
})
