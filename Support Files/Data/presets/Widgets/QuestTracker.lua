function quest_tracker(S, x0, y0, x1, y1)
    local L = S:plate("Backdrop", x0, y0, x1, y1, 0.7)
    -- (its first line says "Quests 8/25" itself; a click on that folds the list)
    L[#L + 1] = shape("Quest List", rect(x0 + 12, y0 + 10, x1 - 6, y1 - 14), WELL, WELL, 0, VISUAL,
        { role = "questlist", ["text.size"] = "11", ["text.color"] = "#FFFFFF", ["quest.bars"] = "1" }, see(WELL, 0.25))
    L[#L + 1] = S:tbar("Quest Progress Bar", x0 + 29, y0 + 94, x1 - 14, y0 + 102, "quest.progress", rgb("#EDAE2E"))
    return L
end
