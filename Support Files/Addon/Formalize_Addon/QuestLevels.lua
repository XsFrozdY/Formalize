-- Formalize: quest level in front of quest names everywhere (checklist 4.9). Native: works without any design.
--   * Formalize's quest tracker already writes "[12] Title" ("[12+]" for group quests)
--   * quest links in chat: "[12] Title" (the level is in the link itself)
--   * the game's quest log list, and quest lists at quest givers (gossip and greeting windows),
--     on clients where those lists are plain buttons; only the shown text changes
--   quests.levels (bool, def true)
local S = Formalize
local L = {}
S.QuestLevels = L
local C = S.Config

if C then
    C.Define("quests.levels", { kind = "bool", default = true, label = "Quest level in front of quest names", section = "general", combat = true })
end
local function On() return not (C and C.Get("quests.levels") == false) end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h end
end

-- "Title" -> "[12] Title" (once; levels 0 / -1 mean "your level": left as they are)
function L.Prefix(title, level, group)
    level = tonumber(level)
    if type(title) ~= "string" or not level or level <= 0 then return title end
    if title:match("^%[%d+%+?%] ") then return title end
    return ("[%d%s] %s"):format(level, (tonumber(group) and group > 1) and "+" or "", title)
end

-- Chat: "|Hquest:123:12|h[Title]|h" -> "|Hquest:123:12|h[[12] Title]|h"
function L.Links(msg)
    if type(msg) ~= "string" or not msg:find("|Hquest:", 1, true) then return msg end
    return (msg:gsub("(|Hquest:%-?%d+:(%-?%d+)[^|]*|h%[)([^%]]*)(%]|h)", function(head, lvl, title, tail)
        return head .. L.Prefix(title, lvl) .. tail
    end))
end

local function Filter(_, _, msg, ...)
    if not On() then return false end
    local new = L.Links(msg)
    if new ~= msg then return false, new, ... end
    return false
end
if ChatFrame_AddMessageEventFilter then
    for _, e in ipairs({ "CHAT_MSG_SAY", "CHAT_MSG_YELL", "CHAT_MSG_PARTY", "CHAT_MSG_PARTY_LEADER", "CHAT_MSG_RAID", "CHAT_MSG_RAID_LEADER",
        "CHAT_MSG_GUILD", "CHAT_MSG_OFFICER", "CHAT_MSG_WHISPER", "CHAT_MSG_WHISPER_INFORM", "CHAT_MSG_CHANNEL",
        "CHAT_MSG_INSTANCE_CHAT", "CHAT_MSG_INSTANCE_CHAT_LEADER", "CHAT_MSG_SYSTEM" }) do
        pcall(ChatFrame_AddMessageEventFilter, e, Filter)
    end
end

-------------------------------------------------------------------- the game's quest log
-- Older clients: QuestLogTitle1..N buttons over the scroll list.
function L.QuestLog()
    if not On() or not GetQuestLogTitle then return 0 end
    local offset = (FauxScrollFrame_GetOffset and QuestLogListScrollFrame and Call(FauxScrollFrame_GetOffset, QuestLogListScrollFrame)) or 0
    local n = 0
    for i = 1, (QUESTS_DISPLAYED or 27) do
        local b = _G["QuestLogTitle" .. i]
        if b and b.GetText and (not b.IsShown or b:IsShown()) then
            local title, level, group, isHeader = Call(GetQuestLogTitle, i + offset)
            if title and not isHeader then
                local tag = (tonumber(group) and group > 1) and "+" or ""
                local text = b:GetText() or ""
                if not text:match("^%[%d+%+?%] ") and tonumber(level) and level > 0 then
                    b:SetText(("[%d%s] %s"):format(level, tag, text:gsub("^%s+", "")))
                    n = n + 1
                end
            end
        end
    end
    return n
end
if hooksecurefunc then
    if type(QuestLog_Update) == "function" then hooksecurefunc("QuestLog_Update", function() pcall(L.QuestLog) end) end
end

-------------------------------------------------------------------- quest givers
-- Gossip / greeting windows on clients with plain title buttons: the level from the game's lists.
function L.Gossip()
    if not On() then return 0 end
    local levels = {}
    if C_GossipInfo and C_GossipInfo.GetAvailableQuests then
        for _, q in ipairs(Call(C_GossipInfo.GetAvailableQuests) or {}) do levels[q.title] = q.questLevel end
        for _, q in ipairs(Call(C_GossipInfo.GetActiveQuests) or {}) do levels[q.title] = q.questLevel end
    elseif GetGossipAvailableQuests then
        local a = { Call(GetGossipAvailableQuests) }
        local step = (#a % 7 == 0) and 7 or ((#a % 6 == 0) and 6 or 5)
        for i = 1, #a, step do if a[i] then levels[a[i]] = a[i + 1] end end
        local b = { Call(GetGossipActiveQuests) }
        step = (#b % 6 == 0) and 6 or ((#b % 5 == 0) and 5 or 4)
        for i = 1, #b, step do if b[i] then levels[b[i]] = b[i + 1] end end
    end
    local n = 0
    for i = 1, 32 do
        local b = _G["GossipTitleButton" .. i]
        if not b then break end
        local text = b.GetText and b:GetText()
        if text and levels[text] then
            b:SetText(L.Prefix(text, levels[text]))
            n = n + 1
        end
    end
    return n
end
function L.Greeting()
    if not On() or not GetNumAvailableQuests then return 0 end
    local n = 0
    for i = 1, (tonumber(Call(GetNumActiveQuests)) or 0) do
        local b = _G["QuestTitleButton" .. i]
        local lvl = Call(GetActiveLevel, i)
        if b and b.GetText and lvl then b:SetText(L.Prefix(b:GetText(), lvl)); n = n + 1 end
    end
    local act = tonumber(Call(GetNumActiveQuests)) or 0
    for i = 1, (tonumber(Call(GetNumAvailableQuests)) or 0) do
        local b = _G["QuestTitleButton" .. (act + i)]
        local lvl = Call(GetAvailableLevel, i)
        if b and b.GetText and lvl then b:SetText(L.Prefix(b:GetText(), lvl)); n = n + 1 end
    end
    return n
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "GOSSIP_SHOW", "QUEST_GREETING" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    -- next frame: the game fills its buttons first
    local fn = e == "GOSSIP_SHOW" and L.Gossip or L.Greeting
    if S.After then S.After(0, function() pcall(fn) end) else pcall(fn) end
end)
