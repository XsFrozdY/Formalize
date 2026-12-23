-- three sliders in a box: opens the settings
function settings_button(S, x, y, s)
    local L = { flat("Settings Button", S:box(x, y, x + s, y + s), RAISED, { role = "button", ["button.action"] = "settings" }, S.accent) }
    for i, k in ipairs({ 0.65, 0.35, 0.55 }) do
        local yy = y + s * (0.25 * i)
        L[#L + 1] = stroke("Slider " .. i, newPath():pt(x + s * 0.22, yy):pt(x + s * 0.78, yy):nodes(false), SUB, 1.2, 0)
        L[#L + 1] = flat("Slider Knob " .. i, rect(x + s * k - 1.5, yy - 2.5, x + s * k + 1.5, yy + 2.5), S.accent)
    end
    return L
end
