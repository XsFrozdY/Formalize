-- Formalize: prompts drawn in the style kit (checklist 4.4 "every prompt drawn in the style kit"),
-- and "ask before replacing a lower spell rank" (U1 4.7).
--   S.Ask(text, yes, no, labels)   a window in the active style kit (panel, title bar, kit buttons)
--                                  with the question and two buttons; one prompt at a time, the
--                                  next waits. labels = { "Replace", "Keep" } (default Yes / No).
-- The game's own popups (StaticPopup1-4) are skinned by Skins.lua with the same kit.
--
-- Ranks: when a new rank of a spell is learned, the action slots holding a lower rank of it are
-- found and you are asked once whether to put the new rank there. Yes swaps them out of combat
-- (PickupSpell + PlaceAction, never in combat: it waits for combat to end). Setting
-- actionbars.askrank (on).
local S = Formalize
local C = S.Config

local queue, win = {}, nil
local W, H = 340, 140

local function Kit() return S.Style and S.Style.Active and S.Style.Active() or nil end

local function Next()
    if not win or win:IsShown() or #queue == 0 then return end
    local q = table.remove(queue, 1)
    win.question:SetText(q.text)
    win.yes:SetLabel(q.labels and q.labels[1] or "Yes")
    win.no:SetLabel(q.labels and q.labels[2] or "No")
    win.current = q
    if win.Skin then pcall(win.Skin, win, Kit()) end
    if win.yes.Skin then pcall(win.yes.Skin, win.yes, Kit()) end
    if win.no.Skin then pcall(win.no.Skin, win.no, Kit()) end
    win:Show()
end

local function Answer(yes)
    local q = win and win.current
    if win then win.current = nil; win:Hide() end
    if q then
        local fn = yes and q.yes or q.no
        if fn then local ok, err = pcall(fn) if not ok then S.Debug("Ask: " .. tostring(err)) end end
    end
    Next()
end

local function Make()
    if win then return win end
    local UI = S.Designs and S.Designs.UI
    if not UI then return nil end
    win = UI.Window("FormalizeAsk", W, H, "Formalize")
    win.question = UI.Text(win, 13)
    win.question:SetPoint("TOPLEFT", win, "TOPLEFT", 16, -44)
    win.question:SetPoint("TOPRIGHT", win, "TOPRIGHT", -16, -44)
    win.question:SetJustifyH("CENTER")
    if win.question.SetWordWrap then win.question:SetWordWrap(true) end
    win.yes = UI.Button(win, "Yes", 110, 26, function() Answer(true) end)
    win.yes:SetPoint("BOTTOMRIGHT", win, "BOTTOM", -6, 14)
    win.no = UI.Button(win, "No", 110, 26, function() Answer(false) end)
    win.no:SetPoint("BOTTOMLEFT", win, "BOTTOM", 6, 14)
    win.close:SetScript("OnClick", function() Answer(false) end)
    win:Hide()
    if S.Skins and S.Skins.WindowMade then pcall(S.Skins.WindowMade) end
    return win
end

function S.Ask(text, yes, no, labels)
    queue[#queue + 1] = { text = tostring(text or ""), yes = yes, no = no, labels = labels }
    if not Make() then
        -- no window kit (should not happen): answer No so nothing changes unasked
        local q = table.remove(queue)
        if q.no then pcall(q.no) end
        return false
    end
    Next()
    return true
end
S.AskQueue = function() return queue, win end

---------------------------------------------------------------------- lower spell ranks
local R = {}
S.Ranks = R
if C then
    C.Define("actionbars.askrank", { kind = "bool", default = true, label = "Ask before replacing a lower spell rank", section = "actionbars" })
end

local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c = pcall(fn, ...) if ok then return a, b, c end end end

-- rank number of a spell id ("Rank 3" -> 3), nil if it has none
function R.Rank(id)
    local sub = Call(S.Api("GetSpellSubtext"), id)
    if type(sub) ~= "string" then sub = select(2, Call(S.Api("GetSpellInfo"), id)) end
    return type(sub) == "string" and tonumber(sub:match("(%d+)")) or nil
end

-- the action slots holding a lower rank of the spell `id`: { {slot, oldId, oldRank}, ... }
function R.Lower(id)
    local name = Call(S.Api("GetSpellInfo"), id)
    local rank = R.Rank(id)
    local out = {}
    if not name or not rank then return out end
    for slot = 1, 180 do
        local kind, sid = Call(GetActionInfo, slot)
        if kind == "spell" and sid and sid ~= id then
            local n = Call(S.Api("GetSpellInfo"), sid)
            local r = n == name and R.Rank(sid)
            if r and r < rank then out[#out + 1] = { slot, sid, r } end
        end
    end
    return out, name, rank
end

local pendingSwap
function R.Swap(id, list)
    if InCombatLockdown and InCombatLockdown() then pendingSwap = { id, list } return false end
    for _, e in ipairs(list) do
        if Call(S.Api("PickupSpell"), id) ~= false then Call(PlaceAction, e[1]) end
        Call(ClearCursor)
    end
    return true
end

function R.Learned(id)
    id = tonumber(id)
    if not id or (C and C.Get("actionbars.askrank") == false) then return end
    local list, name, rank = R.Lower(id)
    if #list == 0 then return end
    local old = {}
    for _, e in ipairs(list) do old[#old + 1] = "Rank " .. e[3] end
    S.Ask(("You learned %s (Rank %d).\nReplace %s on your action bars?"):format(name, rank, table.concat(old, ", ")),
        function() R.Swap(id, list) end, nil, { "Replace", "Keep" })
end

local ev = CreateFrame("Frame")
local LEARNED = { LEARNED_SPELL_IN_TAB = true, LEARNED_SPELL_IN_SKILL_LINE = true }   -- (its older and its newer name)
for e in pairs(LEARNED) do pcall(ev.RegisterEvent, ev, e) end
pcall(ev.RegisterEvent, ev, "PLAYER_REGEN_ENABLED")
ev:SetScript("OnEvent", function(_, e, a1)
    if LEARNED[e] then pcall(R.Learned, a1)
    elseif e == "PLAYER_REGEN_ENABLED" and pendingSwap then
        local p = pendingSwap
        pendingSwap = nil
        pcall(R.Swap, p[1], p[2])
    end
end)
