-- the kit parts that never show in the window itself, on the page without a tab
function style_kit(S, x, y)
    local L = {}
    local function kit(name, prt, nodes, color, edge, o) L[#L + 1] = part(flat(name, nodes, color, nil, edge, o), prt) end
    kit("Kit Button Hover", "button.hover", S:box(x, y, x + 120, y + 30), mix(S.accent, BG, 0.55), S.accent)
    kit("Kit Menu", "menu", S:box(x, y + 44, x + 200, y + 164), BG, S.accent, 0.98)
    kit("Kit Menu Highlight", "menu.highlight", S:box(x + 6, y + 76, x + 194, y + 98), mix(S.accent, BG, 0.65))
    kit("Kit Tooltip", "tooltip", S:box(x + 220, y + 44, x + 440, y + 134), BG, S.accent, 0.96)
    kit("Kit Edit Box", "editbox", S:box(x, y + 184, x + 220, y + 210), WELL, EDGE)
    kit("Kit Slot", "slot", S:box(x + 240, y + 176, x + 282, y + 218), 0x000000, EDGE)   -- (black, in the slot's own shape)
    kit("Kit Slot Border", "slot.border", S:box(x + 240, y + 176, x + 282, y + 218), BG, S.accent)
    L[#L].obj.filled = false
    kit("Kit Scrollbar Track", "scrollbar.track", S:box(x + 460, y, x + 468, y + 220), WELL)
    kit("Kit Scrollbar Thumb", "scrollbar.thumb", S:box(x + 460, y + 30, x + 468, y + 100), S.accent)
    kit("Kit Checkbox", "checkbox", S:box(x + 300, y, x + 322, y + 22), WELL, S.edge)
    kit("Kit Checkbox Tick", "checkbox.tick", S:box(x + 304, y + 4, x + 318, y + 18), S.accent)
    kit("Kit Slider Track", "slider.track", S:run(x + 140, y + 4, x + 290, y + 12), WELL, S.edge)
    kit("Kit Slider Fill", "slider.fill", S:run(x + 140, y + 18, x + 290, y + 26), S.accent)
    kit("Kit Slider Knob", "slider.knob", S:knob(x + 350, y + 11, 9), WHITE)
    kit("Kit Dropdown", "dropdown", S:box(x + 480, y + 184, x + 700, y + 210), RAISED, S.edge)
    kit("Kit Dropdown Arrow", "dropdown.arrow", poly({ x + 676, y + 194 }, { x + 690, y + 194 }, { x + 683, y + 201 }), S.accent)
    kit("Kit Row", "row", S:box(x, y + 272, x + 440, y + 300), WELL)
    kit("Kit Row Alt", "row.alt", S:box(x, y + 236, x + 440, y + 264), RAISED)
    return on_page(L, KIT_PAGE)
end

SETTINGS_W, SETTINGS_H, BAG_W, BAG_H = 820, 640, 560, 600
SETTINGS_TABS = { { "UI", "ui" }, { "Widgets", "widgets" }, { "Components", "components" } }
