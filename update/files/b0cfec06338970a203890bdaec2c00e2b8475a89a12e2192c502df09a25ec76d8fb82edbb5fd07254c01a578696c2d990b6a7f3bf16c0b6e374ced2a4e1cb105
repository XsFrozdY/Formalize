-- Formalize: floating combat text (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Num, Now = X.Num, X.Now

-- Numbers rising and fading inside the box: damage red, healing green.
X.Define("floattext", {
    build = function(e)
        e.pool, e.live = {}, {}
        e.anim = CreateFrame("Frame", nil, e.lf)
        e.anim:SetScript("OnUpdate", function()
            local now = Now()
            for i = #e.live, 1, -1 do
                local t = e.live[i]
                local age = now - t.born
                if age > 1.5 then
                    t.fs:Hide(); table.remove(e.live, i); e.pool[#e.pool + 1] = t.fs
                else
                    t.fs:SetPoint("BOTTOM", e.lf, "BOTTOM", t.x, age / 1.5 * (e.h - 14))
                    t.fs:SetAlpha(1 - math.max(0, age - 0.9) / 0.6)
                end
            end
        end)
        if e.preview then return end
        local who = e.opts.source == "target" and "target" or "player"
        X.Listen(e, { "UNIT_COMBAT" }, function(_, _, unit, action, _, amount)
            if unit ~= who then return end
            amount = Num(amount)
            if not amount or amount <= 0 then return end
            local fs = table.remove(e.pool) or X.Text(e, 14)
            fs:SetText((action == "HEAL" and "+" or "-") .. amount)
            if action == "HEAL" then fs:SetTextColor(0.3, 1, 0.35) else fs:SetTextColor(1, 0.3, 0.25) end
            fs:ClearAllPoints()
            fs:Show()
            e.live[#e.live + 1] = { fs = fs, born = Now(), x = (math.random() - 0.5) * e.w * 0.5 }
        end)
    end,
    preview = function(e)
        local fs = X.Text(e, 14); fs:SetPoint("CENTER"); fs:SetText("-1234"); fs:SetTextColor(1, 0.3, 0.25)
    end,
})
