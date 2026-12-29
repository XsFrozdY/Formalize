-- Formalize: layer kind "shape": a picture, or a coloured box. See Render.lua.
local S = Formalize
local R = S.Render
local AssetPath, Label, MakeBox, MakeVector = R.AssetPath, R.Label, R.MakeBox, R.MakeVector

---------------------------------------------------------------------------
-- Layer kinds
---------------------------------------------------------------------------
-- "shape": a picture (SVG), or a coloured box if there is no SVG.
local function BuildShape(lf, layout, l)   -- (R.BuildShape)
    -- a shape of a parent with stretch = fit carries `nine`: corners keep their shape (S.Style)
    if type(l.nine) == "table" and type(l.nine.file) == "string" and S.Style and S.Style.NineSlice then
        local nine = { file = AssetPath(layout, l.nine.file), l = tonumber(l.nine.l) or 0, t = tonumber(l.nine.t) or 0,
            r = tonumber(l.nine.r) or 0, b = tonumber(l.nine.b) or 0 }
        local ok, regions = pcall(S.Style.NineSlice, lf, nine, "ARTWORK")
        if ok and regions then
            lf.FormalizeNine = regions
            R.Tint(lf)
            lf:HookScript("OnSizeChanged", function() pcall(regions.layout) end)
            return
        end
    end
    -- only blending needs a texture: a vector object moves, grows and fades like any other, and turns by R.Turns
    local tex = l.blend ~= nil
    local art = MakeVector(lf, layout, l.svg, "ARTWORK", tex)
    if not art and l.svg then return end   -- (a picture that can't be drawn: nothing, never a box in its place)
    art = art or MakeBox(lf, l.color, "ARTWORK")
    art:SetAllPoints(lf)
    lf.FormalizeArt = art
    -- Blend mode (a plain Component setting): BLEND, ADD, MOD, ALPHAKEY or DISABLE.
    if l.blend and art.SetBlendMode then pcall(art.SetBlendMode, art, l.blend) end
    -- Moving points: one picture per step, all loaded now so none flickers in; Anim.lua shows one at a time.
    local fr = type(l.anim) == "table" and l.anim.frames
    if type(fr) == "table" and type(fr.svg) == "string" then
        local pics = { step = math.max(1, tonumber(fr.step) or 33), shown = 1 }
        for k = 1, math.min(40, tonumber(fr.n) or 0) do
            local pic = MakeVector(lf, layout, fr.svg:format(k), "ARTWORK", tex)
            if not pic then pics = nil break end
            pic:SetAllPoints(lf)
            if l.blend and pic.SetBlendMode then pcall(pic.SetBlendMode, pic, l.blend) end
            pic:SetAlpha(k == 1 and 1 or 0)
            pics[k] = pic
        end
        if pics and #pics > 0 then art:Hide() lf.FormalizeFrames = pics end
    end
    R.Turns(lf, layout, l)
    R.Tint(lf)
end
R.BuildShape = BuildShape
R.Label = Label


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["shape"] = function(lf, layout, l, c)
    BuildShape(lf, layout, l)
end
