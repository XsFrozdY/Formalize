function threat_gauge(cx, cy)
    local L = { param("Backdrop", "circle", cx - 58, cy - 58, cx + 58, cy + 58, BG, EDGE, 1) }
    local n, s, e = arc_band(cx, cy, 41, 53, 130, 410, "round", "round")
    L[2] = bar("Threat Gauge", n, s, e, "threat.percent", THREAT, nil, 0, nil, { ["bar.bg"] = "1" })
    L[3] = label("Threat Text", cx - 38, cy - 16, cx + 38, cy + 10, "{threat.percent}", 20, "CENTER")
    L[4] = label("Tank Text", cx - 38, cy + 12, cx + 38, cy + 28, "{threat.tank}", 10, "CENTER", SUB)
    return L
end
