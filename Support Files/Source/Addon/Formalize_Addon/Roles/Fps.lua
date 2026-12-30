-- Formalize: FPS (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

X.Define("fps", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") e.mark = X.Mark(e.lf, e.text, "info_fps", e.w, e.h) end,
    preview = function(e) e.text:SetText("60 fps") end,
    poll = "slow",
    update = function(e)
        local fps = Num(Call(GetFramerate)) or 0
        e.text:SetText(("%d fps"):format(math.floor(fps + 0.5)))
        -- green when smooth, yellow when choppy, red below 20
        if fps >= 45 then e.text:SetTextColor(0.4, 1, 0.4) elseif fps >= 20 then e.text:SetTextColor(1, 0.85, 0.2) else e.text:SetTextColor(1, 0.3, 0.25) end
    end,
})
