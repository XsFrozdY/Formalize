-- Formalize: quest info in tooltips (checklist 4.9). Native: works without any design.
-- A mob or an item that one of your quests needs gets a line under its tooltip:
--   "Wolves Across the Border: 3/8 Diseased Wolf"
-- found by matching the objectives in your quest log against the mob's or the item's name. Clients
-- whose own tooltips already list quest objectives for mobs (the modern client) only get the item
-- lines. A name the game keeps secret is never read.
--   tooltip.questinfo (bool, def true)
local S = Formalize
local T = {}
S.QuestTooltip = T
local C = S.Config

if C then
    C.Define("tooltip.questinfo", { kind = "bool", default = true, label = "Quest needs in mob and item tooltips", section = "general", combat = true })
end

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local cache   -- { { quest = title, text = "3/8 Diseased Wolf", name = "diseased wolf", done = bool }, ... }

function T.Invalidate() cache = nil end

-- Every unfinished objective with a name to match.
function T.Needs()
    if cache then return cache end
    cache = {}
    local W = S.Widgets
    local ok, zones = pcall(W and W.ReadQuests or function() return {} end)
    for _, z in ipairs(ok and zones or {}) do
        for _, q in ipairs(z.quests or {}) do
            if not q.complete then
                for _, o in ipairs(q.objectives or {}) do
                    -- "3/8 Diseased Wolf" -> "Diseased Wolf"; "Diseased Wolf slain: 3/8" -> "Diseased Wolf"
                    local name = o.name or (type(o.text) == "string" and (o.text:match("^%d+/%d+%s+(.+)$") or o.text:match("^(.-):")))
                    if type(name) == "string" then
                        name = name:gsub("%s+slain$", ""):gsub("^%s+", ""):gsub("%s+$", "")
                        if name ~= "" then
                            cache[#cache + 1] = { quest = q.title, text = o.text, name = name:lower(), done = o.done }
                        end
                    end
                end
            end
        end
    end
    return cache
end

-- The lines for a name: "Quest: objective" for each unfinished objective naming it.
function T.LinesFor(name)
    if type(name) ~= "string" or IsSecret(name) or name == "" then return {} end
    local low = name:lower()
    local out = {}
    for _, n in ipairs(T.Needs()) do
        if not n.done and (n.name == low or n.name == low .. "s" or low == n.name .. "s") then
            out[#out + 1] = tostring(n.quest) .. ": " .. tostring(n.text)
        end
    end
    return out
end

function T.Add(tip, name)
    if C and C.Get("tooltip.questinfo") == false then return 0 end
    local lines = T.LinesFor(name)
    for _, l in ipairs(lines) do tip:AddLine(l, 1, 0.82, 0.25) end
    if #lines > 0 and tip.Show then tip:Show() end
    T.added = (T.added or 0) + #lines
    return #lines
end

local modern = WOW_PROJECT_ID ~= nil and WOW_PROJECT_MAINLINE ~= nil and WOW_PROJECT_ID == WOW_PROJECT_MAINLINE

function T.OnItem(tip)
    if not tip or not tip.GetItem then return end
    local name = tip:GetItem()
    T.Add(tip, name)
end
function T.OnUnit(tip)
    if modern or not tip or not tip.GetUnit then return end
    local name = tip:GetUnit()
    T.Add(tip, name)
end

if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Item, function(tip) pcall(T.OnItem, tip) end)
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Unit, function(tip) pcall(T.OnUnit, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    GameTooltip:HookScript("OnTooltipSetItem", function(tip) pcall(T.OnItem, tip) end)
    GameTooltip:HookScript("OnTooltipSetUnit", function(tip) pcall(T.OnUnit, tip) end)
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "QUEST_LOG_UPDATE", "QUEST_ACCEPTED", "QUEST_REMOVED", "UNIT_QUEST_LOG_CHANGED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function() cache = nil end)
