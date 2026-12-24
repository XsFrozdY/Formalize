-- Formalize: quest text readable on the reskinned quest windows (checklist 4.9, U1 2.16 / 2.19).
-- Native: works without any design (it acts whenever the generic reskin is on).
-- The game writes quest text in dark brown for its parchment; once the reskin takes the parchment
-- away that text is near black on a dark panel. While the reskin is on, every quest text (quest
-- giver windows, the quest log's details, gossip greetings, books and letters) gets the style
-- kit's text colour, after the game sets its own each time. The panel behind those windows is
-- see-through enough to keep the world in view (quests.bgalpha, def 0.85).
local S = Formalize
local Q = {}
S.QuestText = Q
local C = S.Config

if C then
    C.Define("quests.bgalpha", { kind = "number", default = 0.85, min = 0.3, max = 1, step = 0.05, label = "Quest windows: background opacity", section = "general", combat = true })
end

Q.TEXTS = {
    -- modern / shared QuestInfo
    "QuestInfoTitleHeader", "QuestInfoDescriptionHeader", "QuestInfoObjectivesHeader", "QuestInfoDescriptionText",
    "QuestInfoObjectivesText", "QuestInfoRewardText", "QuestInfoGroupSize", "QuestInfoQuestType", "QuestInfoSpellObjectiveLearnLabel",
    "QuestInfoRewardsFrameHeader", "QuestInfoItemChooseText", "QuestInfoItemReceiveText", "QuestInfoXPFrameReceiveText",
    -- quest giver progress / greeting
    "QuestProgressTitleText", "QuestProgressText", "QuestProgressRequiredItemsText", "QuestProgressRequiredMoneyText",
    "GreetingText", "CurrentQuestsText", "AvailableQuestsText",
    -- older clients' quest frame and log
    "QuestTitleText", "QuestDescription", "QuestObjectiveText", "QuestDetailObjectiveTitleText", "QuestRewardTitleText",
    "QuestRewardText", "QuestDetailItemChooseText", "QuestDetailItemReceiveText", "QuestRewardItemChooseText",
    "QuestRewardItemReceiveText", "QuestLogQuestTitle", "QuestLogObjectivesText", "QuestLogDescriptionTitle",
    "QuestLogQuestDescription", "QuestLogRewardTitleText", "QuestLogItemChooseText", "QuestLogItemReceiveText",
    "QuestLogTimerText",
    -- gossip, books and letters
    "GossipGreetingText", "ItemTextPageText",
}
Q.WINDOWS = { "QuestFrame", "QuestLogFrame", "QuestLogDetailFrame", "QuestLogPopupDetailFrame", "GossipFrame", "ItemTextFrame" }

local function Reskinning()
    local G = S.Skins and S.Skins.Generic
    return G and G.on and true or false
end
local function Kit() return S.Style and S.Style.Active and S.Style.Active() or nil end

-- Light text on every quest text that exists now. Returns how many were set.
function Q.Apply()
    if not Reskinning() then return 0 end
    local Y, kit = S.Style, Kit()
    local n = 0
    for _, name in ipairs(Q.TEXTS) do
        local fs = _G[name]
        if type(fs) == "table" and fs.SetTextColor then
            local ok = Y and Y.StyleText and pcall(Y.StyleText, fs, kit, "text")
            if not ok then fs:SetTextColor(0.92, 0.92, 0.92) end
            if fs.SetShadowColor then pcall(fs.SetShadowColor, fs, 0, 0, 0, 0.8) end
            n = n + 1
        end
    end
    -- objective lines of the older quest log (QuestLogObjective1..10) and item names
    for i = 1, 10 do
        local fs = _G["QuestLogObjective" .. i] or _G["QuestObjective" .. i]
        if type(fs) == "table" and fs.SetTextColor then fs:SetTextColor(0.92, 0.92, 0.92); n = n + 1 end
    end
    Q.Alpha()
    Q.applied = n
    return n
end

-- The panel behind the quest windows: see-through enough.
function Q.Alpha()
    local Y = S.Style
    if not (Y and Y.Art) then return end
    local a = tonumber(C and C.Get("quests.bgalpha")) or 0.85
    for _, name in ipairs(Q.WINDOWS) do
        local win = _G[name]
        local art = type(win) == "table" and Y.Art(win, "panel")
        if art and art.SetAlpha then art:SetAlpha(a) end
    end
end

-- after the game sets its own colours
if hooksecurefunc then
    for _, fn in ipairs({ "QuestInfo_Display", "QuestFrameDetailPanel_OnShow", "QuestFrameProgressPanel_OnShow",
        "QuestFrameRewardPanel_OnShow", "QuestFrameGreetingPanel_OnShow", "QuestLog_UpdateQuestDetails", "GossipFrameUpdate",
        "QuestFrame_SetTextColor", "QuestFrame_SetTitleTextColor", "ItemTextFrame_OnEvent" }) do
        if type(_G[fn]) == "function" then hooksecurefunc(fn, function() pcall(Q.Apply) end) end
    end
end
local ev = CreateFrame("Frame")
for _, e in ipairs({ "QUEST_DETAIL", "QUEST_PROGRESS", "QUEST_COMPLETE", "QUEST_GREETING", "GOSSIP_SHOW", "ITEM_TEXT_READY", "QUEST_LOG_UPDATE" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function()
    if S.After then S.After(0, function() pcall(Q.Apply) end) else pcall(Q.Apply) end
end)
if C and C.OnChange then C.OnChange("quests.bgalpha", function() pcall(Q.Alpha) end) end
