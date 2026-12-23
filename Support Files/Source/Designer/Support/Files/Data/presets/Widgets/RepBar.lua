function rep_bar(S, x, y, w, h)
    local L = S:plate("Plate", x - 12, y - 5, x + w + 12, y + h + 5, 0.92, false)
    L[#L + 1] = S:tbar("Reputation Bar", x, y, x + w, y + h, "uf.player.reputation", REP)
    return L
end
