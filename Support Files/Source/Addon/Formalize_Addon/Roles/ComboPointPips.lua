-- Formalize: combo point pips (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

-- The design's shape becomes the row of pips: lit ones full, the rest faint.
X.Define("combopips", {
    build = function(e)
        local n = math.max(1, math.min(10, tonumber(e.opts.count) or 5))
        e.pips = {}
        for _, region in ipairs({ e.lf:GetRegions() }) do region:Hide() end   -- the shape is drawn per pip instead
        local gap = 4
        local pw = (e.w - gap * (n - 1)) / n
        for i = 1, n do
            local pip = CreateFrame("Frame", nil, e.lf)
            pip:SetSize(pw, e.h)
            pip:SetPoint("LEFT", e.lf, "LEFT", (i - 1) * (pw + gap), 0)
            if e.l.svg then S.Render.BuildShape(pip, e.layout, e.l) end
            e.pips[i] = pip
        end
    end,
    busy = function(e)
        local have = Call(GetComboPoints, "player", "target")
        if have == nil then have = Call(UnitPower, "player", (Enum and Enum.PowerType and Enum.PowerType.ComboPoints) or 4) end
        if S.Bindings.IsSecret(have) then return true end
        return (Num(have) or 0) > 0
    end,
    preview = function(e) for i, p in ipairs(e.pips) do p:SetAlpha(i <= 3 and 1 or 0.25) end end,
    events = { "UNIT_POWER_UPDATE", "UNIT_POWER_FREQUENT", "PLAYER_TARGET_CHANGED", "UNIT_COMBO_POINTS" },
    update = function(e)
        local have = Num(Call(GetComboPoints, "player", "target"))
        if not have then have = Num(Call(UnitPower, "player", (Enum and Enum.PowerType and Enum.PowerType.ComboPoints) or 4)) or 0 end
        for i, p in ipairs(e.pips) do p:SetAlpha(i <= have and 1 or 0.25) end
    end,
})
