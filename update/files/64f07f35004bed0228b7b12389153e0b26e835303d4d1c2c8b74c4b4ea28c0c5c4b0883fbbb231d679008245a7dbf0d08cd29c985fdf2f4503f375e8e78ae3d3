-- the Settings Window: every style part (the master of the look), and three tabs that always show what is in use:
-- the UI, its Widgets, and what those are made of
function settings_window(S, title, x, y, w, h)
    local top = y + (S.base == "Facet" and 53 or 49)
    local cx0, cx1, cy0, cy1 = x + 14, x + w - 14, top + 38, y + h - 56
    local L = chrome(S, x, y, w, h, title, 38, true, 18, { cx0, cy0, cx1, cy1 }, true)
    local inset = table.remove(L)
    local step = (cx1 - cx0 + 6) / #SETTINGS_TABS
    for i, t in ipairs(SETTINGS_TABS) do
        local tx = cx0 + (i - 1) * step
        local B = flat("Tab " .. t[1], S:box(tx, top, tx + step - 6, top + 31), RAISED, ctl("tab", t[1], "box"), S.edge)
        local Sel = shape("Tab " .. t[1] .. " Selected", S:box(tx, top, tx + step - 6, top + 31), mix(S.accent, BG, 0.6), S.accent, 1, VISUAL, ctl("tab", t[1], "selected"),
            grad_v(mix(S.accent, BG, 0.45), mix(S.accent, BG, 0.75), top, top + 31, tx))
        local T = label("Tab " .. t[1] .. " Text", tx + 4, top, tx + step - 10, top + 31, t[1], 14, "CENTER")
        upd(T.props, ctl("tab", t[1], "text"))
        if i == 1 then part(B, "tab"); part(Sel, "tab.selected") end
        append(L, { B, Sel, T })
    end
    L[#L + 1] = inset
    append(L, style_kit(S, cx0 + 20, cy0 + 40))
    for i = #SETTINGS_TABS, 1, -1 do   -- the first one last, so it is on top in the Designer
        local t = SETTINGS_TABS[i]
        append(L, on_page({ flat(t[1] .. " Page", rect(cx0, cy0, cx1, cy1), WELL, ctl("page", t[1]), EDGE),
            flat(t[1] .. " Settings", rect(cx0 + 8, cy0 + 8, cx1 - 8, cy1 - 8), WELL, ctl("list", t[2], "box"), nil, 0.01) }, t[1]))
    end
    local by0, by1 = y + h - 46, y + h - 16
    append(L, S:button("Reset Button", x + 22, by0, x + 142, by1, RAISED, "Reset", 13, { role = "button", ["button.action"] = "reset" }))
    append(L, S:button("Cancel Button", x + w - 268, by0, x + w - 148, by1, RAISED, "Cancel", 13, { role = "button", ["button.action"] = "cancel" }))
    append(L, S:button("OK Button", x + w - 140, by0, x + w - 22, by1, mix(HEALTH, BG, 0.45), "OK", 13, { role = "button", ["button.action"] = "ok" }))
    part(find(L, "Cancel Button"), "button")
    return L
end
