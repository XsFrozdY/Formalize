function menu_shapes()
-- 7 Shapes (Components)
SH = "7 Shapes/"
shp = { { "Square", "square", 100, 100 }, { "Rectangle", "rect", 200, 100 }, { "Rounded Rectangle", "rounded", 200, 80 }, { "Squircle", "squircle", 120, 120 },
    { "Recle", "recle", 200, 90 }, { "Oval", "oval", 180, 110 }, { "Circle", "circle", 110, 110 }, { "Star (5 points)", "star", 120, 120 },
    { "Circle-square DR", "circlesquare.dr", 110, 110 }, { "Circle-square DL", "circlesquare.dl", 110, 110 },
    { "Circle-square UL", "circlesquare.ul", 110, 110 }, { "Circle-square UR", "circlesquare.ur", 110, 110 },
    { "Parallelogram", "parallelogram", 220, 60 }, { "Chevron", "chevron", 210, 60 }, { "3-gon", "gon", 120, 110, 3 }, { "5-gon", "gon", 120, 120, 5 },
    { "6-gon", "gon", 130, 114, 6 }, { "8-gon", "gon", 120, 120, 8 }, { "Arc Band", "arcband", 220, 110 }, { "Ring (C shape)", "ring", 120, 120 } }
for k, s in ipairs(shp) do
    local caption, kind, w, h, sides = s[1], s[2], s[3], s[4], s[5]
    local P = { ["shape.kind"] = kind }
    if kind == "rounded" then P["shape.radius"] = "12" elseif kind == "star" then P["shape.points"] = "5"; P["shape.inner"] = "0.5" elseif sides then P["shape.sides"] = tostring(sides) end
    add(SH .. ("%02d %s"):format(k, caption), "Shapes", "Custom", { flat(caption, make_shape(kind, 100, 100, 100 + w, 100 + h, 5, 0.5, 12, { sides = sides }), SHAPE_FILL, P) }, "layers")
end
add(SH .. ("%02d Line"):format(#shp + 1), "Shapes", "Custom", { stroke("Line", newPath():pt(100, 100):pt(300, 100):nodes(false), WHITE, 3.0, 0, { ["shape.kind"] = "line" }) }, "layers")
add(SH .. ("%02d Curved Line"):format(#shp + 2), "Shapes", "Custom",
    { stroke("Curved Line", make_shape("curve", 100, 100, 300, 160), WHITE, 3.0, 0, { ["shape.kind"] = "curve" }) }, "layers")
end
