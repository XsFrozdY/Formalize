-- Formalize: template bars, cloned once per row. See Render.lua.
local S = Formalize
local R = S.Render
local BuildSingleBar, BuildSlicedBar, WHITE = R.BuildSingleBar, R.BuildSlicedBar, R.WHITE

---------------------------------------------------------------------------
-- Template bars (sources quest.progress, aura.time, meter.row) are not drawn themselves: the
-- questlist / aura / meter layer of the same parent clones them once per row (R.CloneBar),
-- pictures and slices scaled to the row size. Without a template those layers draw a kit
-- `row` with an accent fill (R.KitBar). Both are set with R.SetClone(clone, 0..1).
---------------------------------------------------------------------------
R.TEMPLATE_SOURCES = { ["quest.progress"] = true, ["aura.time"] = true, ["meter.row"] = true }

function R.FindTemplate(p, source)
    if type(p) ~= "table" or type(p.layers) ~= "table" then return nil end
    for _, l in ipairs(p.layers) do
        if tostring(l.kind or ""):lower() == "bar" and l.source == source and not l.disabled then return l end
    end
    return nil
end

-- Any row template of a layout: lists without one of their own look like its other lists.
function R.AnyTemplate(layout)
    for _, source in ipairs({ "meter.row", "aura.time" }) do
        for _, p in ipairs(type(layout) == "table" and type(layout.parents) == "table" and layout.parents or {}) do
            local tl = R.FindTemplate(p, source)
            if tl then return tl end
        end
    end
    return nil
end

-- Where the parts of a list's row stand: icon, name, bar, value next to each other, so no word is ever on a bar.
-- listW = the row's width, iconW = what its icon takes, tl = the template (its place inside the list `def` is where the
-- design wants the bar), fsize = the text's size, chars = how many characters the value may have.
-- Answers barX, barW, nameX, nameW, valueW.
function R.RowLane(listW, iconW, tl, def, fsize, chars)
    iconW = iconW or 0
    local value = math.ceil(fsize * 0.62 * (chars or 5) + 4)
    local full = tl and def and tonumber(def.w)
    if full and full > 0 then
        local k = listW / full
        local x, w = ((tonumber(tl.x) or 0) - (tonumber(def.x) or 0)) * k, (tonumber(tl.w) or 0) * k
        if w >= 6 and x - iconW >= fsize * 3 and listW - x - w >= fsize * 1.6 then
            return x, w, iconW + 3, x - iconW - 7, listW - x - w - 4
        end
    end
    local name = math.floor((listW - iconW) * 0.46)
    local x = iconW + name + 4
    return x, math.max(4, listW - x - value - 4), iconW + 3, name - 3, value
end

function R.CloneBar(host, layout, tl, w, h, level)
    w, h = math.max(1, w or 1), math.max(1, h or 1)
    local f = CreateFrame("Frame", nil, host)
    f:SetSize(w, h)
    f:SetFrameLevel(level or (host:GetFrameLevel() + 1))
    local tw, th = tonumber(tl.w) or w, tonumber(tl.h) or h
    if tw <= 0 then tw = w end
    if th <= 0 then th = h end
    local sx, sy = w / tw, h / th
    local copy = {}
    for k, v in pairs(tl) do copy[k] = v end
    copy.heal, copy.absorb, copy.rested, copy.lag, copy.spark = nil, nil, nil, nil, nil
    copy.x, copy.y, copy.w, copy.h, copy.slices = 0, 0, w, h, nil
    local widget
    if type(tl.slices) == "table" and #tl.slices > 0 then
        local sl = {}
        for k, v in pairs(tl.slices) do
            if type(k) ~= "number" then sl[k] = v end
        end
        for i, s in ipairs(tl.slices) do
            sl[i] = { x = ((s.x or 0) - (tl.x or 0)) * sx, y = ((s.y or 0) - (tl.y or 0)) * sy,
                w = (s.w or 1) * sx, h = (s.h or 1) * sy, f0 = s.f0, f1 = s.f1, dir = s.dir, fade = s.fade, edge = s.edge }
        end
        copy.slices = sl
        widget = BuildSlicedBar(f, layout, copy, w, h)
    end
    if not widget then
        copy.slices = nil
        widget = BuildSingleBar(f, layout, copy, w, h)
    end
    return { frame = f, widget = widget, w = w, h = h, colorFill = widget.bar ~= nil and widget.clip == nil }
end

-- A row without a template: the kit's `row` part (alpha bgAlpha) with an accent-coloured fill.
function R.KitBar(host, layout, kit, w, h, level, bgAlpha)
    w, h = math.max(1, w or 1), math.max(1, h or 1)
    local f = CreateFrame("Frame", nil, host)
    f:SetSize(w, h)
    f:SetFrameLevel(level or (host:GetFrameLevel() + 1))
    local bg = (bgAlpha or 1) > 0 and R.KitPart(f, "row", kit) or nil
    if bg then
        if bg.SetAlpha then bg:SetAlpha(bgAlpha or 1) end
        if bg.SetFrameLevel then pcall(bg.SetFrameLevel, bg, f:GetFrameLevel()) end
    elseif (bgAlpha or 1) > 0 then
        bg = f:CreateTexture(nil, "BACKGROUND")
        bg:SetAllPoints(f)
        bg:SetColorTexture(0.06, 0.07, 0.09, 0.6 * (bgAlpha or 1))
    end
    local sb = CreateFrame("StatusBar", nil, f)
    local inset = h >= 6 and 1 or 0
    sb:SetPoint("TOPLEFT", f, "TOPLEFT", inset, -inset)
    sb:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -inset, inset)
    sb:SetSize(math.max(1, w - 2 * inset), math.max(1, h - 2 * inset))
    sb:SetFrameLevel(f:GetFrameLevel() + 2)
    sb:SetStatusBarTexture(WHITE)
    sb:SetMinMaxValues(0, 1)
    sb:SetValue(0)
    local r, g, b = R.KitAccent(kit)
    sb:GetStatusBarTexture():SetVertexColor(r, g, b, 0.8)
    if S.Style and S.Style.MaskShape then S.Style.MaskShape(sb:GetStatusBarTexture(), sb, kit) end
    return { frame = f, widget = { bar = sb }, w = w, h = h, colorFill = true, bg = bg, kit = true }
end

function R.SetClone(clone, frac, fn)
    if not clone then return end
    if S.Bindings.IsSecret(frac) then   -- (a share only the game may read; fn: it works out a slice)
        local wd = clone.widget
        if wd.fill then S.Bindings.SetSlicesSecret(wd.fill, fn)
        elseif wd.bar then
            if clone.kit then pcall(wd.bar.SetValue, wd.bar, frac)
            else S.Bindings.SetSingle({ bar = wd.bar, clip = wd.clip }, frac, 1) end
        end
        return
    end
    frac = tonumber(frac) or 0
    if frac < 0 then frac = 0 elseif frac > 1 then frac = 1 end
    local wd = clone.widget
    if wd.fill then
        S.Bindings.SetSlices(wd.fill, frac)
    elseif wd.bar then
        if clone.kit then
            wd.bar:SetValue(frac)
        else
            S.Bindings.SetSingle({ bar = wd.bar, clip = wd.clip }, frac, 1)
        end
    end
end

-- Colours the fill of a clone that has no picture (kit rows, colour-only templates).
function R.TintClone(clone, r, g, b, a)
    if clone and clone.colorFill and clone.widget.bar then
        clone.widget.bar:GetStatusBarTexture():SetVertexColor(r, g, b, a or 1)
        return true
    end
    return false
end
