-- Formalize: bag space (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

X.Define("bagspace", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") e.mark = X.Mark(e.lf, e.text, "info_bag", e.w, e.h) end,
    preview = function(e) e.text:SetText("42/80") end,
    events = { "BAG_UPDATE", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local total, free = S.Bindings.BagSpace()
        e.text:SetText(("%d/%d"):format(free, total))
        if total > 0 and free <= math.max(2, total * 0.1) then e.text:SetTextColor(1, 0.3, 0.25) else
            e.text:SetTextColor(S.Render.ParseColor(e.opts.color, 1, 1, 1, 1))
        end
    end,
})
