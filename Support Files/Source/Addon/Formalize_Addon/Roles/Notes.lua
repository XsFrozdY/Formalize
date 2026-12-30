-- Formalize: notes (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- A small text box, saved per character (FormalizeDB.notes).
X.Define("notes", {
    build = function(e)
        local box = CreateFrame("EditBox", nil, e.lf)
        box:SetPoint("TOPLEFT", 6, -6)
        box:SetPoint("BOTTOMRIGHT", -6, 6)
        box:SetMultiLine(true)
        box:SetAutoFocus(false)
        S.SetFont(box, "Fonts\\FRIZQT__.TTF", tonumber(e.opts.size) or 12, "")
        box:SetTextColor(S.Render.ParseColor(e.opts.color, 1, 1, 1, 1))
        box:SetScript("OnEscapePressed", box.ClearFocus)
        e.box = box
        if e.preview then box:SetText("Notes") box:EnableMouse(false) return end
        FormalizeDB.notes = FormalizeDB.notes or {}
        box:SetText(FormalizeDB.notes[X.CharKey()] or "")
        box:SetScript("OnTextChanged", function(self, user)
            if user then FormalizeDB.notes[X.CharKey()] = self:GetText() end
        end)
    end,
})
