-- Formalize: totems (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- Four slots side by side: the totem's icon (the game's own) and its time left.
X.Define("totems", {
    build = function(e)
        e.slots = {}
        local size = math.min(e.h - 14, e.w / 4 - 4)
        for i = 1, 4 do
            local f = CreateFrame("Frame", nil, e.lf)
            f:SetSize(size, size)
            f:SetPoint("TOPLEFT", e.lf, "TOPLEFT", (i - 1) * (e.w / 4) + (e.w / 4 - size) / 2, -2)
            f.icon = f:CreateTexture(nil, "ARTWORK"); f.icon:SetAllPoints()
            f.time = X.Text(e, 11); f.time:SetPoint("TOP", f, "BOTTOM", 0, -1)
            e.slots[i] = f
        end
    end,
    busy = function()
        for i = 1, 4 do
            local left, _, _, _, _, clock = S.Bindings.Totem(i)
            if left or clock then return true end
        end
        return false
    end,
    preview = function(e) for i, f in ipairs(e.slots) do f.time:SetText(i .. ":00") end end,
    events = { "PLAYER_TOTEM_UPDATE" },
    poll = "fast",
    update = function(e)
        for i, f in ipairs(e.slots) do
            local left, _, _, icon, have, clock = S.Bindings.Totem(i)
            S.Bindings.ClockText(f.time, clock)   -- (times the game keeps secret: it writes them itself)
            if left then
                f.icon:SetTexture(icon); f:SetAlpha(1); f.icon:Show(); f.time:SetText(X.Clock(left))
            elseif clock then
                f.icon:SetTexture(icon); f.icon:Show()
                -- (on the frame: the game applies a hidden yes or no to frames only)
                if f.SetAlphaFromBoolean then f:SetAlphaFromBoolean(have, 1, 0) end
            else
                f.icon:Hide(); f.time:SetText("")
            end
        end
    end,
})
