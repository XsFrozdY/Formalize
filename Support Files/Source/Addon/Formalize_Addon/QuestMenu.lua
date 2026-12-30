-- Formalize: the right-click menu on a quest in the quest widget (checklist 4.9, U1 9.3), in this
-- order: Focus quest, Show on Map, Hide Icons, Minimize quest, Show in quest log, Link quest to
-- chat, Untrack quest, Abandon quest, WoWHead URL, Lock tracker, Ignore globally,
-- Ignore on <character>, Cancel. Drawn with the style kit (Controls.OpenMenu).
-- Per-quest choices are kept in FormalizeDB.questView = { focus = id, minimized = {}, noIcons = {} }
-- and the tracker lock in FormalizeDB.questLocked.
local S = Formalize
local QM = {}
S.QuestMenu = QM

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end

function QM.View()
    if type(FormalizeDB) ~= "table" then return { minimized = {}, noIcons = {} } end
    local v = FormalizeDB.questView
    if type(v) ~= "table" then v = {}; FormalizeDB.questView = v end
    v.minimized = v.minimized or {}
    v.noIcons = v.noIcons or {}
    return v
end
local function QKey(q) return q.id and ("id:" .. q.id) or ("t:" .. tostring(q.title)) end
function QM.IsMinimized(q) return QM.View().minimized[QKey(q)] == true end
function QM.IconsHidden(q) return QM.View().noIcons[QKey(q)] == true end
function QM.IsFocus(q) return q.id ~= nil and QM.View().focus == q.id end
function QM.Locked() return type(FormalizeDB) == "table" and FormalizeDB.questLocked == true end

-- "Lock tracker": the parent holding a quest list stays put while frames are unlocked for moving.
function QM.LocksFrame(f)
    if not QM.Locked() then return false end
    for _, st in ipairs(S.Widgets and S.Widgets.questLists or {}) do
        local p = st.lf
        while p do
            if p == f then return true end
            p = p.GetParent and p:GetParent() or nil
        end
    end
    return false
end

function QM.Items(q)
    local v = QM.View()
    local name = Call(UnitName, "player") or "this character"
    return {
        { value = "focus", label = QM.IsFocus(q) and "Stop focusing quest" or "Focus quest" },
        { value = "map", label = "Show on Map" },
        { value = "icons", label = QM.IconsHidden(q) and "Show Icons" or "Hide Icons" },
        { value = "minimize", label = QM.IsMinimized(q) and "Expand quest" or "Minimize quest" },
        { value = "log", label = "Show in quest log" },
        { value = "link", label = "Link quest to chat" },
        { value = "untrack", label = "Untrack quest" },
        { value = "abandon", label = "Abandon quest" },
        { value = "wowhead", label = "WoWHead URL" },
        { value = "lock", label = QM.Locked() and "Unlock tracker" or "Lock tracker" },
        { value = "ignoreglobal", label = "Ignore globally" },
        { value = "ignorechar", label = "Ignore on " .. tostring(name) },
        { value = "settings", label = "Settings" },
        { value = "cancel", label = "Cancel" },
    }
end

-- "https://www.wowhead.com/quest=<id>" (WoW Forever and the classic clients have a site of their own)
function QM.WowheadURL(q)
    if not q.id then return nil end
    local toc = tonumber((select(4, GetBuildInfo()))) or 0
    if toc >= 16000 and toc < 20000 then return "https://www.wowhead.com/forever/quest=" .. q.id end
    local classic = WOW_PROJECT_ID and WOW_PROJECT_MAINLINE and WOW_PROJECT_ID ~= WOW_PROJECT_MAINLINE
    return (classic and "https://www.wowhead.com/classic/quest=" or "https://www.wowhead.com/quest=") .. q.id
end

-- A small box with selected text to copy (the game can't open a browser).
local box
function QM.ShowCopy(title, text)
    if not box then
        box = CreateFrame("Frame", nil, UIParent)
        box:SetSize(420, 74)
        box:SetPoint("CENTER", UIParent, "CENTER", 0, 120)
        box:SetFrameStrata("DIALOG")
        box:EnableMouse(true)
        box.bg = box:CreateTexture(nil, "BACKGROUND")
        box.bg:SetAllPoints(box)
        box.bg:SetColorTexture(0.06, 0.07, 0.1, 0.95)
        box.title = box:CreateFontString(nil, "OVERLAY", "GameFontNormal")
        box.title:SetPoint("TOPLEFT", box, "TOPLEFT", 10, -8)
        box.edit = CreateFrame("EditBox", nil, box)
        box.edit:SetPoint("TOPLEFT", box, "TOPLEFT", 10, -30)
        box.edit:SetPoint("RIGHT", box, "RIGHT", -10, 0)
        box.edit:SetHeight(20)
        box.edit:SetAutoFocus(false)
        if box.edit.SetFontObject then box.edit:SetFontObject("ChatFontNormal") end
        box.edit:SetScript("OnEscapePressed", function() box:Hide() end)
        box.edit:SetScript("OnEnterPressed", function() box:Hide() end)
        box.hint = box:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
        box.hint:SetPoint("BOTTOMLEFT", box, "BOTTOMLEFT", 10, 6)
        box.hint:SetText("Ctrl+C copies it; Esc closes.")
        if S.Style and S.Style.Apply and S.Style.Active then
            local kit = S.Style.Active()
            if kit then pcall(S.Style.Apply, box, "window", kit, { scope = "own" }) end
        end
    end
    box.title:SetText(title)
    box.edit:SetText(text)
    box:Show()
    Call(box.edit.SetFocus, box.edit)
    Call(box.edit.HighlightText, box.edit)
    QM.copied = text
    return box
end

local function Link(q)
    local link
    if q.id and GetQuestLink then link = Call(GetQuestLink, q.id) end
    if not link and q.index and GetQuestLink then link = Call(GetQuestLink, q.index) end
    link = link or ("[" .. tostring(q.title) .. "]")
    local insert = (type(ChatFrameUtil) == "table" and ChatFrameUtil.InsertLink) or ChatEdit_InsertLink
    if insert and Call(insert, link) then return link end
    S.Print("Open the chat line first, then link " .. link .. " again.")   -- (a chat box opened by an addon loses words in some fights)
    return link
end

local function Abandon(q)
    if InCombatLockdown() then S.Print("You can't do that in combat.") return false end
    if q.id and C_QuestLog and C_QuestLog.SetSelectedQuest and C_QuestLog.SetAbandonQuest then
        Call(C_QuestLog.SetSelectedQuest, q.id)
        Call(C_QuestLog.SetAbandonQuest)
    elseif q.index and SelectQuestLogEntry and SetAbandonQuest then
        Call(SelectQuestLogEntry, q.index)
        Call(SetAbandonQuest)
    else
        return false
    end
    -- the game's own confirmation does the abandoning
    if StaticPopup_Show then Call(StaticPopup_Show, "ABANDON_QUEST", tostring(q.title)) end
    return true
end

local function ShowOnMap(q)
    if InCombatLockdown() then S.Print("The map can't be opened from here in combat.") return end
    if q.id and QuestMapFrame_OpenToQuestDetails and pcall(QuestMapFrame_OpenToQuestDetails, q.id) then return end
    if q.id and C_QuestLog and C_QuestLog.GetNextWaypoint and OpenWorldMap then
        local map = Call(C_QuestLog.GetNextWaypoint, q.id)
        if map then Call(OpenWorldMap, map) return end
    end
    if ToggleWorldMap then Call(ToggleWorldMap) end
end

function QM.Do(q, v, state)
    local view = QM.View()
    local k = QKey(q)
    if v == "focus" then
        view.focus = (view.focus ~= q.id) and q.id or nil
        if C_SuperTrack and C_SuperTrack.SetSuperTrackedQuestID and q.id then
            Call(C_SuperTrack.SetSuperTrackedQuestID, view.focus or 0)
        end
    elseif v == "map" then ShowOnMap(q)
    elseif v == "icons" then view.noIcons[k] = not view.noIcons[k] or nil
    elseif v == "minimize" then view.minimized[k] = not view.minimized[k] or nil
    elseif v == "log" then if S.Widgets and S.Widgets.OpenQuest then S.Widgets.OpenQuest(q) end
    elseif v == "link" then QM.linked = Link(q)
    elseif v == "untrack" then if S.Widgets and S.Widgets.Untrack then S.Widgets.Untrack(q) end
    elseif v == "abandon" then QM.abandoned = Abandon(q)
    elseif v == "wowhead" then
        local url = QM.WowheadURL(q)
        if url then QM.ShowCopy("WoWHead: " .. tostring(q.title), url) else S.Print("This quest has no ID to look up.") end
    elseif v == "lock" then FormalizeDB.questLocked = not QM.Locked() or nil
    elseif v == "ignoreglobal" then if S.QuestIgnore then S.QuestIgnore.Ignore("global", q.id, q.title) end
    elseif v == "settings" then S.Settings.OpenFor("quests")
    elseif v == "ignorechar" then if S.QuestIgnore then S.QuestIgnore.Ignore("char", q.id, q.title) end
    end
    if state and state.rebuild then pcall(state.rebuild) end
end

function QM.Open(anchor, q, state)
    local items = QM.Items(q)
    QM.last = { quest = q, items = items }
    if S.Controls and S.Controls.OpenMenu then
        local kit = S.Style and S.Style.Active and S.Style.Active() or nil
        -- (these two are the game's to do: its own button takes the click, see W.OverQuest)
        local W = S.Widgets
        for _, item in ipairs(items) do
            if (item.value == "map" or item.value == "log") and W and W.OverQuest then
                item.enter = function(row)
                    W.OverQuest(row, q, function() S.Controls.CloseMenu() end, function() S.Controls.CloseMenu() end, "FULLSCREEN_DIALOG")
                end
            end
        end
        S.Controls.OpenMenu(anchor, items, nil, function(v) QM.Do(q, v, state) end, kit)
    end
end
