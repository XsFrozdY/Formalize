function menu_icons()
-- 4 Icons and Portraits (Components)
I = "4 Icons and Portraits/"
for k, pk in ipairs({ { "Circle", "circle" }, { "Circle-square DR", "circlesquare.dr" }, { "Circle-square DL", "circlesquare.dl" },
    { "Circle-square UL", "circlesquare.ul" }, { "Circle-square UR", "circlesquare.ur" }, { "Squircle", "squircle" }, { "Square", "square" } }) do
    add(I .. ("%d Portrait (%s)"):format(k, pk[1]), "Player", "Custom", { pic(make_shape(pk[2], 100, 100, 196, 196), "player", pk[2]) }, "layers")
end
add(I .. "8 Portrait (Slanted)", "Player", "Custom", { pic(poly({ 125, 100 }, { 200, 100 }, { 175, 196 }, { 100, 196 }), "player") }, "layers")
add(I .. "9a Elite Icon", "Target", "Custom", { rank_icon("Elite Icon", 120, 120, 20, "target") }, "layers")
add(I .. "9b Rare Icon", "Target", "Custom", { rank_icon("Rare Icon", 120, 120, 20, "target", rgb("#D5DCE6"), 4, 0.4) }, "layers")
add(I .. "9c Boss Icon", "Target", "Custom", { rank_icon("Boss Icon", 120, 120, 20, "target", THREAT, 8, 0.6) }, "layers")
end
