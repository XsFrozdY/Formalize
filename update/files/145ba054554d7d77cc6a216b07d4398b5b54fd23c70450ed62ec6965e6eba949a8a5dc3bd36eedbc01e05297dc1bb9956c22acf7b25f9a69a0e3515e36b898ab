-- Formalize: bag space (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

X.Define("bagspace", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") end,
    preview = function(e) e.text:SetText("42/80") end,
    events = { "BAG_UPDATE", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local total, free = 0, 0
        for bag = 0, 4 do
            local t, f = S.Bindings.BagSlots(bag)
            total, free = total + t, free + f
        end
        e.text:SetText(("%d/%d"):format(free, total))
        if total > 0 and free <= math.max(2, total * 0.1) then e.text:SetTextColor(1, 0.3, 0.25) else
            e.text:SetTextColor(S.Render.ParseColor(e.opts.color, 1, 1, 1, 1))
        end
    end,
})
