-- Formalize: the settings of the widget kinds.
local S = Formalize
local W = S.Widgets

---------------------------------------------------------------------------
-- Settings this file owns (buffs, quest tracker)
---------------------------------------------------------------------------
if S.Render and S.Render.DefineSetting then
    local Rr = S.Render
    Rr.DefineSetting("buffs.style", { kind = "choice", default = "bars", label = "Style", section = "buffs",
        choices = { { value = "bars", label = "Bars" }, { value = "icons", label = "Icons" } } })
    Rr.DefineSetting("buffs.sort", { kind = "choice", default = "time", label = "Sort by", section = "buffs", combat = true,
        choices = { { value = "time", label = "Time left" }, { value = "name", label = "Name" },
            { value = "added", label = "Order added" } } })
    Rr.DefineSetting("quest.bars", { kind = "bool", default = true, label = "Progress bars", section = "quest", combat = true })
    Rr.DefineSetting("quest.zones", { kind = "bool", default = true, label = "Zone headings", section = "quest", combat = true })
    Rr.DefineSetting("buffs.columns", { kind = "number", default = 1, min = 1, max = 2, step = 1, label = "Columns (bars)", section = "buffs" })
    Rr.DefineSetting("buffs.background", { kind = "choice", default = "design", label = "Background", section = "buffs", combat = true,
        choices = { { value = "design", label = "As designed" }, { value = "grow", label = "Grows with the list" }, { value = "each", label = "Behind each one" }, { value = "none", label = "None" } } })
    Rr.OnSetting("buffs.columns", function()
        for _, st in ipairs(W.auraStates) do pcall(W.ShowAuraStyle, st) end
    end)
    Rr.OnSetting("buffs.background", function()
        for _, st in ipairs(W.auraStates) do
            if st.barsWidget then pcall(S.Bindings.Update, st.barsWidget) end
            pcall(W.ShowAuraStyle, st)
        end
    end)
    Rr.OnSetting("buffs.style", function()
        for _, st in ipairs(W.auraStates) do pcall(W.ShowAuraStyle, st) end
    end)
    Rr.OnSetting("buffs.sort", function()
        for _, st in ipairs(W.auraStates) do
            if st.barsWidget then S.Bindings.Update(st.barsWidget) end
        end
    end)
    local function Quests()
        for _, q in ipairs(W.questLists or {}) do pcall(q.rebuild) end
    end
    Rr.OnSetting("quest.bars", Quests)
    Rr.OnSetting("quest.zones", Quests)
    -- micro menu (SKIN); the chat settings (chat.fade, chat.fontsize, chat.timestamps) are in Chat.lua
    Rr.DefineSetting("micromenu.shop", { kind = "bool", default = false, label = "Show the Shop button", section = "micromenu" })
    Rr.DefineSetting("micromenu.rows", { kind = "number", default = 1, min = 1, max = 2, step = 1, label = "Rows", section = "micromenu" })
    Rr.OnSetting("micromenu.rows", function()
        for _, st in ipairs(W.microStates) do if st.on then pcall(W.LayoutMicroMenu, st) end end
    end)
    Rr.OnSetting("micromenu.shop", function()
        for _, st in ipairs(W.microStates) do pcall(W.LayoutMicroMenu, st) end
    end)
end
