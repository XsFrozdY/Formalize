function quest_tracker(S, x0, y0, x1, y1)
    local L = S:plate("Backdrop", x0, y0, x1, y1, 0.7)
    L[#L + 1] = label("Header Text", x0 + 12, y0 + 9, x1 - 50, y0 + 27, "Quests", 13, "LEFT")
    L[#L + 1] = label("Quest Count Text", x1 - 50, y0 + 9, x1 - 10, y0 + 27, "{quest.count}", 11, "RIGHT", SUB)
    L[#L + 1] = flat("Header Line", rect(x0 + 12, y0 + 29, x1 - 10, y0 + 31), S.accent)
    L[#L + 1] = shape("Quest List", rect(x0 + 12, y0 + 36, x1 - 6, y1 - 14), WELL, WELL, 0, VISUAL,
        { role = "questlist", ["text.size"] = "11", ["text.color"] = "#FFFFFF", ["quest.bars"] = "1" }, see(WELL, 0.25))
    L[#L + 1] = S:tbar("Quest Progress Bar", x0 + 22, y0 + 68, x1 - 14, y0 + 78, "quest.progress", S.accent)
    return L
end
