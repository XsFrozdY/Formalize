function bag_bar(S, x0, y0, x1, y1)
    local L = S:plate("Plate", x0, y0, x1, y1, 0.92)
    L[#L + 1] = flat("Bags", rect(x0 + 14, y0 + 7, x1 - 64, y1 - 7), WELL, { role = "bags" }, nil, 0.6)
    L[#L + 1] = label("Free Slots Text", x1 - 62, y0 + 7, x1 - 14, y1 - 7, "{bags.free}", 12, "CENTER")
    return L
end
