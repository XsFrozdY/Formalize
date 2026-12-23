function complete_uis()
    for _, U in ipairs(UIS) do for _, version in ipairs({ "Static", "Animated" }) do
        local name = U[1] .. " " .. version
        local S = look(name, U[2], U[3], U[4], version == "Animated")
        S.bowed = U.bowed
        S.complete = true   -- (its own animations, only in the Animated version)
        local page = U.page or FULL
        local P = ui_parents(S, U, name)
        local byName, used = {}, {}
        for _, p in ipairs(P) do assert(not byName[p[1]], "two parents named " .. p[1]); byName[p[1]] = p end
        local packs, packList = {}, {}
        for _, k in ipairs(UI_PACKS) do
            local kids = {}
            local members = k[3]
            if not members then
                members = {}
                for _, p in ipairs(P) do if OFF_PAGE[p[1]] then members[#members + 1] = p[1] end end
            end
            for _, m in ipairs(members) do
                local p = byName[m]
                if p then used[m] = true; kids[#kids + 1] = parent_json(p[1], p[2], p[4], p[3]) end
            end
            packs[#packs + 1] = jnode("window", "Wn", k[1], "Group", { pack = k[2] }, nil, table.concat(kids, ","))
            packList[#packList + 1] = ("%s (%s)"):format(k[1], k[2])
        end
        for _, p in ipairs(P) do assert(used[p[1]], p[1] .. " is in no pack") end
        local props = { pack = "ui", ["make.layouts"] = "Blizzard;Stacked Narrow;Stacked Wide", ["make.show"] = U.show or "Stacked Narrow" }
        if U.minimal then props["settings.start"] = "ui.fade=0" end
        if U.context then
            props["make.layouts"] = "Blizzard;Stacked Narrow;Stacked Wide;World=Stacked Narrow;Dungeon=Stacked Narrow;Raid=Stacked Wide;PvP=Stacked Narrow"
            props["settings.start"] = "ui.auto=place; ui.in_world=4; ui.in_dungeon=5; ui.in_raid=6; ui.in_pvp=7"
        end
        local head = HEAD:gsub('"screen":%b{}', ('"screen":{"res":%d,"aspect":"%s","width":%d,"height":%d}'):format(page[2], page[3] or "16:9", page[1], page[2]))
        emit("Store/" .. name .. "/design.fpf", head .. jnode("ui", "Ui", name, "UI", props, nil, table.concat(packs, ",")) .. "]}\n")
        local parents = {}
        for _, p in ipairs(P) do parents[#parents + 1] = ("%s (%s)"):format(p[1], p[2]) end
        emit("Store/" .. name .. "/info.txt", table.concat({ "Name: " .. name, "Format: Formalize Project File 1", "Date: " .. os.date("%d %b %Y"), "Author: Formalize",
            "Description: " .. U[4] .. (S.animated and " With 3D portraits and effects." or " Still pictures, no effects.") .. " Three layouts: Blizzard, Stacked Narrow, Stacked Wide.",
            "Parents: " .. table.concat(parents, "; "), "Packs: UI; " .. table.concat(packList, "; ") }, "\n") .. "\n")
        print(("%s: %d parents in %d packs"):format(name, #P, #packs))
    end end
end
