-- elite, rare and boss marks: flat stars
function rank_icon(name, cx, cy, r, unit, color, points, inner)
    return param(name, "star", cx - r, cy - r, cx + r, cy + r, color or GOLD, darker(color or GOLD, 0.6), 1.5, { role = "elite", ["elite.unit"] = unit }, nil, points or 5, inner or 0.5)
end
