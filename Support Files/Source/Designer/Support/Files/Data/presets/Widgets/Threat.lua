function threat(S, x0, y0, x1, y1)
    local L = S:plate("Plate", x0, y0, x1, y1, 0.92)
    L[#L + 1] = label("Threat Name", x0 + 14, y0 + 3, x0 + 62, y1 - 3, "Threat", 11, "LEFT")
    L[#L + 1] = S:tbar("Threat Bar", x0 + 64, y0 + 8, x1 - 60, y1 - 7, "threat.percent", THREAT)
    L[#L + 1] = label("Threat Text", x1 - 58, y0 + 3, x1 - 16, y1 - 3, "{threat.percent}", 11, "RIGHT", THREAT)
    return L
end
