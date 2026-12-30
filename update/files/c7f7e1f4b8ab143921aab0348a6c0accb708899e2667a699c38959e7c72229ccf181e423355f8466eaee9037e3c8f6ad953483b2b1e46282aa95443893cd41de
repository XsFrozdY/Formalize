-- Formalize: auto accept and turn-in of quests (checklist 4.9). Native: works without any design.
--   quests.auto     (bool, def false)  accept offered quests and hand in finished ones
--   quests.skipkey  (choice, def shift) hold this key while talking to skip it this time
-- A quest whose reward is a choice is never handed in automatically (you pick the reward); a
-- quest that costs money or is ignored (quests.ignored) is never accepted. Gossip windows pick the
-- finished quests first, then new ones. Nothing here is protected; it does nothing in combat.
local S = Formalize
local Q = {}
S.QuestAuto = Q
local C = S.Config

if C then
    C.Define("quests.auto", { kind = "bool", default = false, label = "Accept and turn in quests automatically", section = "general" })
    C.Define("quests.skipkey", { kind = "choice", default = "shift", label = "Hold to skip auto accept and turn-in", section = "general",
        choices = { { value = "shift", label = "Shift" }, { value = "ctrl", label = "Ctrl" }, { value = "alt", label = "Alt" } } })
end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end

function Q.Active()
    if not (C and C.Get("quests.auto")) then return false end
    if InCombatLockdown() then return false end
    local key = C.Get("quests.skipkey") or "shift"
    local held = (key == "shift" and Call(IsShiftKeyDown)) or (key == "ctrl" and Call(IsControlKeyDown)) or (key == "alt" and Call(IsAltKeyDown))
    return not held
end

local function Ignored(title)
    local ig = S.QuestIgnore
    return ig and ig.IsIgnored and title and ig.IsIgnored(title) or false
end

function Q.OnDetail()
    if not Q.Active() then return end
    local title = Call(GetTitleText)
    if Ignored(title) then return nil end                                -- (QuestIgnore.lua declines it)
    if (tonumber(Call(GetQuestMoneyToGet)) or 0) > 0 then return nil end   -- it costs money: you decide
    Call(AcceptQuest)
    return "accepted"
end

function Q.OnProgress()
    if not Q.Active() then return end
    if (tonumber(Call(GetQuestMoneyToGet)) or 0) > 0 then return nil end   -- handing it in costs money: you decide
    if Call(IsQuestCompletable) then Call(CompleteQuest) return "completed" end
end

function Q.OnComplete()
    if not Q.Active() then return end
    local choices = tonumber(Call(GetNumQuestChoices)) or 0
    if choices > 1 then return nil end            -- you pick the reward
    Call(GetQuestReward, choices == 1 and 1 or nil)
    return "rewarded"
end

-- Gossip: finished quests first, then new ones (one per window; the next comes with the next event).
function Q.OnGossip()
    if not Q.Active() then return end
    local G = C_GossipInfo
    if G and G.GetActiveQuests then
        for _, q in ipairs(G.GetActiveQuests() or {}) do
            if q.isComplete and q.questID then G.SelectActiveQuest(q.questID) return "active" end
        end
        for _, q in ipairs(G.GetAvailableQuests() or {}) do
            if q.questID and not Ignored(q.title) then G.SelectAvailableQuest(q.questID) return "available" end
        end
        return nil
    end
    -- older clients: GetGossipActiveQuests returns title, level, ..., isComplete per quest
    local n = tonumber(Call(GetNumGossipActiveQuests)) or 0
    if n > 0 then
        local per = select("#", Call(GetGossipActiveQuests)) / n
        local all = { Call(GetGossipActiveQuests) }
        for i = 1, n do if all[(i - 1) * per + per] then Call(SelectGossipActiveQuest, i) return "active" end end
    end
    if (tonumber(Call(GetNumGossipAvailableQuests)) or 0) > 0 then Call(SelectGossipAvailableQuest, 1) return "available" end
end

-- The quest greeting window (several quests from one NPC, no gossip)
function Q.OnGreeting()
    if not Q.Active() then return end
    for i = 1, (tonumber(Call(GetNumActiveQuests)) or 0) do
        local _, done = Call(GetActiveTitle, i)
        if done then Call(SelectActiveQuest, i) return "active" end
    end
    if (tonumber(Call(GetNumAvailableQuests)) or 0) > 0 then Call(SelectAvailableQuest, 1) return "available" end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "QUEST_DETAIL", "QUEST_PROGRESS", "QUEST_COMPLETE", "GOSSIP_SHOW", "QUEST_GREETING" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, event)
    if event == "QUEST_DETAIL" then pcall(Q.OnDetail)
    elseif event == "QUEST_PROGRESS" then pcall(Q.OnProgress)
    elseif event == "QUEST_COMPLETE" then pcall(Q.OnComplete)
    elseif event == "GOSSIP_SHOW" then pcall(Q.OnGossip)
    elseif event == "QUEST_GREETING" then pcall(Q.OnGreeting) end
end)
