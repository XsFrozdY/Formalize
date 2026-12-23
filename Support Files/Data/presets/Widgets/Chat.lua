function chat(S, x0, y0, x1, y1)
    local L = S:plate("Backdrop", x0, y0, x1, y1, 0.82)
    L[#L + 1] = flat("Chat", rect(x0 + 14, y0 + 12, x1 - 14, y1 - 38), WELL, { role = "chat" }, nil, 0.45)
    L[#L + 1] = flat("Input Line", S:box(x0 + 14, y1 - 32, x1 - 14, y1 - 8), RAISED, { role = "chatinput" }, EDGE)
    return L
end
