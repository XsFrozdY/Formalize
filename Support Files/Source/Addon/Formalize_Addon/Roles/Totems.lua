-- Formalize: totems (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num, Now = X.Call, X.Num, X.Now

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
            local have, _, start, dur = Call(GetTotemInfo, i)
            if S.Bindings.IsSecret(start) then return true end
            start, dur = Num(start), Num(dur)
            if have and start and dur and start + dur > Now() then return true end
        end
        return false
    end,
    preview = function(e) for i, f in ipairs(e.slots) do f.time:SetText(i .. ":00") end end,
    events = { "PLAYER_TOTEM_UPDATE" },
    poll = "fast",
    update = function(e)
        for i, f in ipairs(e.slots) do
            local have, _, start, dur, icon = Call(GetTotemInfo, i)
            start, dur = Num(start), Num(dur)
            local left = (have and start and dur and dur > 0) and (start + dur - Now()) or 0
            if left > 0 then
                f.icon:SetTexture(icon); f.icon:Show(); f.time:SetText(X.Clock(left))
            else
                f.icon:Hide(); f.time:SetText("")
            end
        end
    end,
})
