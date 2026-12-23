function micro_menu(S, x0, y0, x1, y1)
    local L = S:plate("Plate", x0, y0, x1, y1, 0.92)
    L[#L + 1] = flat("Micro Menu", rect(x0 + 14, y0 + 7, x1 - 14, y1 - 7), WELL, { role = "micromenu" }, nil, 0.6)
    return L
end
