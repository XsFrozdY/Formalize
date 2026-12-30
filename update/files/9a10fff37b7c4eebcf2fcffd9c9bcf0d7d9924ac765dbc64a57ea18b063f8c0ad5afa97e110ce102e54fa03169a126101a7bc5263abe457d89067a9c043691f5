-- Formalize: layer kind "text". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, AssetPath, DEFAULT_FONT, ParseColor = R.AddToggle, R.AssetPath, R.DEFAULT_FONT, R.ParseColor

-- "text": static (l.text without tokens), a template with {id} tokens (format 2),
-- or a format 1 binding (l.bind).
local function BuildText(lf, layout, l)
    local fs = lf:CreateFontString(nil, "OVERLAY")
    local font = l.font and AssetPath(layout, l.font) or DEFAULT_FONT
    local outline = l.outline == "NONE" and "" or (l.outline or "OUTLINE")
    if not S.SetFont(fs, font, l.size or 14, outline) then
        S.SetFont(fs, DEFAULT_FONT, l.size or 14, outline)
    end
    fs:SetAllPoints(lf)
    fs:SetJustifyH(tostring(l.justifyH or "CENTER"):upper())
    fs:SetJustifyV(tostring(l.justifyV or "MIDDLE"):upper())
    fs:SetTextColor(ParseColor(l.color, 1, 1, 1, 1))
    fs:SetText(l.text or "")
    return { kind = "text", fs = fs, name = l.name or l.id, frame = lf }
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["text"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    local widget = BuildText(lf, layout, l)
    lf.FormalizeFS = widget.fs   -- (live controls, Controls.lua, set some texts themselves)
    if preview then
        widget.fs:SetText(l.preview or l.text or "")
    elseif l.bind then
        S.Bindings.Attach(widget, l.bind, unit)
    elseif type(l.text) == "string" and l.text:find("{", 1, true) then
        widget.fs:SetText("")
        lf.FormalizeTextW = S.Bindings.AttachText(widget.fs, lf, remap(l.text), l.name or l.id,
            { nameFormat = l.nameFormat, fit = l.fit, color = { ParseColor(l.color, 1, 1, 1, 1) } })
    end
    -- XP texts follow the setting xp.text
    if not preview and ((type(l.text) == "string" and l.text:find("{uf%.[%w]+%.xp"))
        or (type(l.bind) == "string" and l.bind:lower():find("%.xp"))) then
        AddToggle(lf, "xp.text", l)
    end
end
