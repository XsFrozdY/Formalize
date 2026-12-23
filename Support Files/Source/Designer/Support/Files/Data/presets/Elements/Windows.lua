function menu_windows()
-- 6 Windows (drawn outside the page: hidden until opened)
for k, s in ipairs(WINDOW_SKINS) do
    add(("6 Windows/4 Window Skins/%02d %s"):format(k, s[1]), s[1], s[1], chrome(STYLES.Plume, 2000, 100, s[3], s[4], s[2], s[4] < 320 and 22 or 26, false), "parent",
        { ["stack.level"] = "3", stretch = "fit" })
end
end
