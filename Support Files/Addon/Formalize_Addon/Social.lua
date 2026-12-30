-- Formalize: social helpers (checklist 4.23). Native: they work without any design.
--   social.declineduels    duels from strangers are declined (CancelDuel, the game's own)
--   social.declineinvites  group invites from strangers are declined (DeclineGroup)
--   social.acceptinvites   group invites from friends and guild members are accepted (AcceptGroup)
--   social.toasts          a small toast when a friend or guild member comes online or goes offline
--   social.spamfilter      gold-seller lines and lines repeated too fast are hidden from the chat
-- "Stranger" = not on the friends list (character or Battle.net), not in the guild, not in the
-- group. Everything goes through the game's own functions; nothing of Blizzard's is replaced.
-- The chat filter is the game's own message-filter API (ChatFrame_AddMessageEventFilter), and a
-- line the game keeps secret (chat lockdown) is never read: it is shown as it is.
local S = Formalize
local So = {}
S.Social = So
local C = S.Config

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function On(key) return not C or C.Get(key) ~= false end

if C then
    C.Define("social.declineduels", { kind = "bool", default = false, label = "Decline duels from strangers", section = "social", combat = true })
    C.Define("social.declineinvites", { kind = "bool", default = false, label = "Decline group invites from strangers", section = "social", combat = true })
    C.Define("social.acceptinvites", { kind = "bool", default = false, label = "Accept group invites from friends and guild", section = "social", combat = true })
    C.Define("social.toasts", { kind = "bool", default = true, label = "Friend and guild online / offline toasts", section = "social", combat = true })
    C.Define("social.spamfilter", { kind = "bool", default = true, label = "Hide gold sellers and repeated chat lines", section = "social", combat = true })
end

---------------------------------------------------------------------------
-- Who is known
---------------------------------------------------------------------------
local function Short(name)
    if type(name) ~= "string" or IsSecret(name) then return nil end
    return (name:gsub("%-.*$", "")):lower()
end

function So.IsFriend(name, guid)
    local n = Short(name)
    if guid and not IsSecret(guid) and C_FriendList and C_FriendList.IsFriend and Call(C_FriendList.IsFriend, guid) then return true end
    if n and C_FriendList and C_FriendList.GetNumFriends then
        for i = 1, (Call(C_FriendList.GetNumFriends) or 0) do
            local info = Call(C_FriendList.GetFriendInfoByIndex, i)
            if type(info) == "table" and Short(info.name) == n then return true end
        end
    elseif n and GetNumFriends then
        for i = 1, (Call(GetNumFriends) or 0) do
            if Short((Call(GetFriendInfo, i))) == n then return true end
        end
    end
    -- Battle.net friends playing a character of that name
    if guid and not IsSecret(guid) and C_BattleNet and C_BattleNet.GetGameAccountInfoByGUID then
        if Call(C_BattleNet.GetGameAccountInfoByGUID, guid) then return true end
    end
    if n and BNGetNumFriends and C_BattleNet and C_BattleNet.GetFriendAccountInfo then
        for i = 1, (Call(BNGetNumFriends) or 0) do
            local a = Call(C_BattleNet.GetFriendAccountInfo, i)
            local g = type(a) == "table" and a.gameAccountInfo
            if type(g) == "table" and Short(g.characterName) == n then return true end
        end
    end
    return false
end

function So.IsGuild(name, guid)
    if guid and not IsSecret(guid) and IsGuildMember and Call(IsGuildMember, guid) then return true end
    local n = Short(name)
    if not n or not (IsInGuild and Call(IsInGuild)) or not GetNumGuildMembers then return false end
    for i = 1, (Call(GetNumGuildMembers) or 0) do
        if Short((Call(GetGuildRosterInfo, i))) == n then return true end
    end
    return false
end

function So.IsGroup(name)
    local n = Short(name)
    if not n then return false end
    local units = {}
    if Call(IsInRaid) then for i = 1, 40 do units[#units + 1] = "raid" .. i end
    else for i = 1, 4 do units[#units + 1] = "party" .. i end end
    for _, u in ipairs(units) do
        if Short((Call(UnitName, u))) == n then return true end
    end
    return false
end

function So.Known(name, guid)
    return So.IsFriend(name, guid) or So.IsGuild(name, guid) or So.IsGroup(name)
end

---------------------------------------------------------------------------
-- Duels and invites
---------------------------------------------------------------------------
local function HidePopup(which)
    if StaticPopup_Hide then pcall(StaticPopup_Hide, which) end
end

function So.OnDuel(name)
    if not On("social.declineduels") or IsSecret(name) then return end
    if So.Known(name) then return end
    if CancelDuel then pcall(CancelDuel) end
    HidePopup("DUEL_REQUESTED")
    S.Print("Declined a duel from " .. tostring(name) .. " (not a friend or guild member).")
end

function So.OnInvite(name, ...)
    if IsSecret(name) then return end
    -- the inviter's GUID: the 8th value, the 7th on clients that don't say whether it is another shard
    local g8, g7 = (select(7, ...)), (select(6, ...))
    local guid = type(g8) == "string" and g8 or type(g7) == "string" and g7 or nil
    local friend = So.IsFriend(name, guid) or So.IsGuild(name, guid)
    if friend and On("social.acceptinvites") then
        if AcceptGroup then pcall(AcceptGroup) end
        So.accepted = true   -- (the popup, closed now, would decline: it goes once the group is there)
        S.Print("Accepted the group invite from " .. tostring(name) .. ".")
    elseif not friend and not So.IsGroup(name) and On("social.declineinvites") then
        if DeclineGroup then pcall(DeclineGroup) end
        HidePopup("PARTY_INVITE")
        S.Print("Declined a group invite from " .. tostring(name) .. " (not a friend or guild member).")
    end
end

---------------------------------------------------------------------------
-- Online / offline toasts
---------------------------------------------------------------------------
local toast
local function Toast(text)
    if not toast then
        toast = CreateFrame("Frame", nil, UIParent)
        toast:SetSize(260, 26)
        toast:SetPoint("TOP", UIParent, "TOP", 0, -120)
        toast:SetFrameStrata("HIGH")
        toast.bg = toast:CreateTexture(nil, "BACKGROUND")
        toast.bg:SetAllPoints(toast)
        toast.bg:SetColorTexture(0.05, 0.06, 0.09, 0.85)
        toast.text = toast:CreateFontString(nil, "OVERLAY", "GameFontNormal")
        toast.text:SetPoint("CENTER", toast, "CENTER", 0, 0)
        toast:Hide()
        toast:SetScript("OnUpdate", function(self, elapsed)
            self.left = (self.left or 0) - (elapsed or 0)
            if self.left <= 0 then self:Hide() elseif self.left < 0.6 then self:SetAlpha(self.left / 0.6) end
        end)
    end
    if S.Style and S.Style.Active and S.Style.Apply then
        local kit = S.Style.Active()
        if kit then pcall(S.Style.Apply, toast, "tooltip", kit, { scope = "own" }) end
    end
    toast.text:SetText(text)
    toast:SetWidth(math.max(160, (toast.text.GetStringWidth and toast.text:GetStringWidth() or 200) + 30))
    toast.left = 4
    toast:SetAlpha(1)
    toast:Show()
    So.lastToast = text
end
So.Toast = Toast

-- "%s has come online." / "%s has gone offline." from the game's own strings
local function Pattern(fmt)
    if type(fmt) ~= "string" then return nil end
    local p = fmt:gsub("([%(%)%.%%%+%-%*%?%[%]%^%$])", "%%%1"):gsub("%%%%s", "(.-)")
    return "^" .. p .. "$"
end
local function StripLinks(s) return (s:gsub("|H.-|h%[?(.-)%]?|h", "%1"):gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", "")) end

function So.OnSystem(msg)
    if not On("social.toasts") or type(msg) ~= "string" or IsSecret(msg) then return end
    local plain = StripLinks(msg)
    local on = Pattern(StripLinks(ERR_FRIEND_ONLINE_SS or "%s has come online."))
    local off = Pattern(StripLinks(ERR_FRIEND_OFFLINE_S or "%s has gone offline."))
    local who = on and plain:match(on)
    if who then
        -- (ERR_FRIEND_ONLINE_SS has the name twice: link target and text; the match keeps the first)
        Toast("|cff40d060" .. who .. "|r is online")
        return
    end
    who = off and plain:match(off)
    if who then Toast("|cffb0b0b0" .. who .. "|r went offline") end
end

---------------------------------------------------------------------------
-- Chat spam filter
---------------------------------------------------------------------------
local SPAM = { "gold", "www", "%.com", "%.net", "cheap", "fast delivery", "discount", "powerlevel", "boost",
               "wts", "sale", "%d+%s*g%s*=%s*%$", "%$%s*%d+", "paypal", "skype", "discord%.gg" }
local recent = {}     -- author .. text -> time last seen
local REPEAT = 30     -- seconds a repeated line stays hidden

function So.IsSpam(text, author)
    if type(text) ~= "string" or IsSecret(text) or IsSecret(author) then return false end
    local t = text:lower():gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("%s+", " ")
    if author and (So.IsFriend(author) or So.IsGuild(author) or So.IsGroup(author)) then return false end
    local hits = 0
    for _, p in ipairs(SPAM) do if t:find(p) then hits = hits + 1 end end
    if hits >= 3 then return true end
    -- repeated too fast
    local now = GetTime and GetTime() or 0
    local k = tostring(author) .. "\0" .. t
    local last = recent[k]
    recent[k] = now
    if last and now - last < REPEAT then return true end
    return false
end

local function Filter(_, _, msg, author)
    if not On("social.spamfilter") then return false end
    local ok, spam = pcall(So.IsSpam, msg, author)
    return ok and spam == true
end
So.Filter = Filter

local function AddFilter(event)
    local add = (ChatFrameUtil and ChatFrameUtil.AddMessageEventFilter) or ChatFrame_AddMessageEventFilter
    if add then pcall(add, event, Filter) end
end
for _, e in ipairs({ "CHAT_MSG_CHANNEL", "CHAT_MSG_SAY", "CHAT_MSG_YELL", "CHAT_MSG_WHISPER", "CHAT_MSG_EMOTE" }) do AddFilter(e) end

-- (old entries are dropped now and then so the table stays small)
local sweep = 0
local function Sweep()
    local now = GetTime and GetTime() or 0
    if now - sweep < 60 then return end
    sweep = now
    for k, t in pairs(recent) do if now - t > REPEAT then recent[k] = nil end end
end

---------------------------------------------------------------------------
local ev = CreateFrame("Frame")
for _, e in ipairs({ "DUEL_REQUESTED", "PARTY_INVITE_REQUEST", "GROUP_ROSTER_UPDATE", "CHAT_MSG_SYSTEM" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, event, a1, ...)
    if event == "DUEL_REQUESTED" then pcall(So.OnDuel, a1)
    elseif event == "GROUP_ROSTER_UPDATE" then
        if not So.accepted then return end
        So.accepted = nil
        HidePopup("PARTY_INVITE")
        if LFGInvitePopup and StaticPopupSpecial_Hide then pcall(StaticPopupSpecial_Hide, LFGInvitePopup) end
    elseif event == "PARTY_INVITE_REQUEST" then pcall(So.OnInvite, a1, ...)
    elseif event == "CHAT_MSG_SYSTEM" then pcall(So.OnSystem, a1); Sweep() end
end)
