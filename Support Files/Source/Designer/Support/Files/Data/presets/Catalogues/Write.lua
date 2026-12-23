function cat_write(name, lines, extraHead)
    local out = { CAT_HEAD, extraHead or "" }
    for _, l in ipairs(lines) do out[#out + 1] = table.concat(l, "|") .. "\n" end
    emit("Data/" .. name, table.concat(out))
end

function catalogues()
    local texts = { { "Normal Text Field", "text", "" } }
    for _, u in ipairs(CAT_UNITS) do append(texts, cat_unit_texts(u)) end
    append(texts, CAT_OTHER_TEXTS)
    local keys = {}
    for _, k in ipairs(CAT_SETTING_KEYS) do
        texts[#texts + 1] = { "Settings/" .. k[1], "setting:" .. k[2], cat_setting_sample(k[3]) }
        keys[#keys + 1] = { k[1], k[2], k[3] }
    end
    append(texts, CAT_NEW_TEXTS)
    cat_write("text_sources.txt", texts)
    cat_write("setting_keys.txt", keys, "# spec: bool;<default> | number;<default>;<min>;<max>;<step> | choice;<default>;<value>=<Label>,... | string;<default>\n")
    local bars = {}
    for _, u in ipairs(CAT_UNITS) do append(bars, cat_unit_bars(u)) end
    append(bars, CAT_OTHER_BARS)
    append(bars, CAT_NEW_BARS)
    cat_write("bar_sources.txt", bars)
    local sections = {}
    for _, c in ipairs(CAT_SETTINGS) do
        for _, item in ipairs(c[2]) do
            if type(item) == "table" then sections[#sections + 1] = { c[1] .. "/" .. item[1], item[2], "" }
            else sections[#sections + 1] = { c[1] .. "/" .. item, ("settings.%s.%s"):format(cat_slug(c[1]), cat_slug(item)), "" } end
        end
    end
    cat_write("settings_sections.txt", sections)
    local frames = { { "UI", "UI", "" }, { "Custom", "Custom", "" } }
    for _, c in ipairs(CAT_FRAME_TYPES) do for _, item in ipairs(c[2]) do frames[#frames + 1] = { c[1] .. "/" .. item, item, "" } end end
    for _, f in ipairs(CAT_NEW_FRAMES) do frames[#frames + 1] = { f[1], f[2], "" } end
    cat_write("frame_types.txt", frames)
end
