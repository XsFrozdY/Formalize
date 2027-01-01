-- Formalize: layer kind "bar": the pieces, their live value, colours and segments. See Render.lua.
local S = Formalize
local R = S.Render
local AddTicks, BuildSingleBar, BuildSlicedBar = R.AddTicks, R.BuildSingleBar, R.BuildSlicedBar

-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["bar"] = function(lf, layout, l, c)
    local unit, preview, ctx, remap, w, h = c.unit, c.preview, c.ctx, c.remap, c.w, c.h
    if R.TEMPLATE_SOURCES[tostring(l.source or "")] then
        -- a row template (R.CloneBar): the questlist / aura / meter layer of this parent draws it
        lf.FormalizeTemplate = true
    else
        local widget
        if type(l.slices) == "table" and #l.slices > 0 then widget = BuildSlicedBar(lf, layout, l, w, h) end
        if not widget then widget = BuildSingleBar(lf, layout, l, w, h) end
        if preview then
            local f = tonumber(l.preview) or 0.7
            if widget.fill then
                S.Bindings.SetSlices(widget.fill, f)
                S.Bindings.SetSlices(widget.heal, math.min(1, f + 0.05))
                S.Bindings.SetSlices(widget.absorb, math.min(1, f + 0.1))
                S.Bindings.SetSlices(widget.rested, math.min(1, f + 0.15))
            else
                S.Bindings.SetSingle({ bar = widget.bar, clip = widget.clip }, f, 1)
                if widget.healS then S.Bindings.SetSingle(widget.healS, math.min(1, f + 0.05), 1) end
                if widget.absorbS then S.Bindings.SetSingle(widget.absorbS, math.min(1, f + 0.1), 1) end
                if widget.restedS then S.Bindings.SetSingle(widget.restedS, math.min(1, f + 0.15), 1) end
            end
            S.Bindings.SetLag({ lag = widget.lag, singleLag = widget.lagS }, 0.12, false)
            S.Bindings.PlaceSpark(widget, f)
        elseif l.source then
            local source = remap(l.source)
            -- A cast bar hides while its unit isn't casting: the whole parent if it is only a cast bar.
            local castFrame = source:match("%.cast$") and (ctx.castParent or lf) or nil
            -- power / health colours (R.BarColor; Bindings calls it after each update)
            local okC, colorize = pcall(R.BarColor, widget, layout, l, source)
            if not okC then
                S.Warn("barcolor:" .. tostring(l.fzid or l.id), "The colours of bar '" .. tostring(l.name or l.id) .. "' could not be set up: " .. tostring(colorize))
                colorize = nil
            end
            -- (a cast bar is thin and seen in passing: what isn't filled yet is nearly black)
            if castFrame and widget.bgArt and widget.bgArt.SetVertexColor then widget.bgArt:SetVertexColor(0.3, 0.3, 0.3) end
            lf.FormalizeColorState = colorize and widget.colorState or nil
            -- the colour the player gave this bar comes first (Parts.lua)
            local designed = colorize
            colorize = function(w, ...)
                if lf.FormalizeOwn and S.Parts and S.Parts.Colorize(lf, w) then return end
                if designed then return designed(w, ...) end
            end
            -- bar extras (BarFx.lua): low-health glow, threat glow, tick spark
            local fx = (l.lowGlow or l.threatGlow or l.tickSpark) and { lowGlow = l.lowGlow, threatGlow = l.threatGlow, tickSpark = l.tickSpark, glow = l.glow, layout = layout, def = l } or nil
            if widget.fill then
                widget.fx, widget.ease = fx, tonumber(l.ease)
                widget.frame = widget.frame or lf
                widget.castFrame = castFrame
                widget.colorize = colorize
                lf.FormalizeBound = widget
                S.Bindings.AttachBar(widget, source)
            else
                lf.FormalizeBound = { name = widget.name, frame = lf,
                    single = { bar = widget.bar, clip = widget.clip, smooth = widget.smooth },
                    singleHeal = widget.healS, singleAbsorb = widget.absorbS, singleRested = widget.restedS,
                    ease = tonumber(l.ease), singleLag = widget.lagS, spark = widget.spark, sparkBox = widget.sparkBox,
                    castFrame = castFrame, colorize = colorize, fx = fx }
                S.Bindings.AttachBar(lf.FormalizeBound, source)
            end
        elseif l.bind then
            S.Bindings.Attach(widget, l.bind, unit)
        end
        lf.FormalizeBar = widget
        local tickSource = type(l.source) == "string" and remap(l.source) or nil
        AddTicks(lf, layout, l, widget, tickSource)
        if not preview and tickSource and tickSource:match("^uf%.") then
            R.ufBars[#R.ufBars + 1] = widget
            if R.Setting("unitframes.emptybehind", true) == false then R.BackAlpha(widget) end
        end
    end
end
