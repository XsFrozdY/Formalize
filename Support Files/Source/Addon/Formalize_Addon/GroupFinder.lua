-- Formalize: Group Finder (checklist 4.17). Native: works without any design.
-- One list of everyone who looks for a group and every group that looks for people, from two places:
--   * the chat channels (LookingForGroup, Trade, General ...): a line that names a dungeon or raid, or says
--     LFG / LFM, becomes a row with the place, who is asked for, and how long ago it was said
--   * the game's own group listings (C_LFGList), where the client has them
-- /formalize lfg opens the window. Left: the places, with how many rows each has. Middle: the rows, with
-- Whisper, Invite or Sign up. Bottom: your own call, said in the channel or listed in the game's finder by a
-- click (one click, one message: nothing is ever sent on its own), and who answered it.
-- A line or name the game keeps secret is shown at most, never read.
local S = Formalize
local G = {}
S.GroupFinder = G
local C = S.Config

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Now() return (GetTime and GetTime()) or 0 end
local function L() return C_LFGList or {} end
-- A table the game lets addons look into (in some fights it hands out ones that may not even be indexed).
local function Readable(t)
    if type(t) ~= "table" or IsSecret(t) then return false end
    return type(canaccesstable) ~= "function" or canaccesstable(t) and true or false
end

if C then
    C.Define("lfg.chat", { kind = "bool", default = true, label = "Group Finder also reads the chat channels", section = "social", combat = true })
    C.Define("lfg.minutes", { kind = "number", default = 10, min = 1, max = 60, step = 1, label = "Group Finder keeps a chat line for (minutes)", section = "social", combat = true })
end
local function Set(key, default) if not C then return default end local v = C.Get(key) if v == nil then return default end return v end

-- What you set in the window, kept between sessions.
function G.Mine()
    FormalizeDB = FormalizeDB or {}
    local m = FormalizeDB.lfg
    if type(m) ~= "table" then m = {} FormalizeDB.lfg = m end
    if type(m.roles) ~= "table" then m.roles = {} end
    m.kind = m.kind == "group" and "group" or "player"
    m.note = type(m.note) == "string" and m.note or ""
    return m
end

-------------------------------------------------------------------- the places
-- { name, from level, to level, players, short names ... } ("wc" only as a word of its own)
G.places = {
    { "Ragefire Chasm", 13, 18, 5, "rfc", "ragefire" }, { "Wailing Caverns", 17, 24, 5, "wc", "wailing" },
    { "The Deadmines", 17, 26, 5, "dm", "vc", "deadmines", "deadmine" }, { "Shadowfang Keep", 22, 30, 5, "sfk", "shadowfang" },
    { "Blackfathom Deeps", 24, 32, 5, "bfd", "blackfathom" }, { "The Stockade", 24, 32, 5, "stocks", "stockade", "stockades" },
    { "Gnomeregan", 29, 38, 5, "gnomer", "gnomeregan" }, { "Razorfen Kraul", 29, 38, 5, "rfk", "kraul" },
    { "Scarlet Monastery", 34, 45, 5, "sm", "scarlet", "armory", "cathedral", "cath", "library" }, { "Razorfen Downs", 37, 46, 5, "rfd", "downs" },
    { "Uldaman", 41, 51, 5, "ulda", "uldaman" }, { "Zul'Farrak", 44, 54, 5, "zf", "zulfarrak", "zul'farrak" },
    { "Maraudon", 46, 55, 5, "mara", "maraudon" }, { "Sunken Temple", 50, 56, 5, "st", "sunken" },
    { "Blackrock Depths", 52, 60, 5, "brd", "depths" }, { "Dire Maul", 55, 60, 5, "dme", "dmw", "dmn", "dire" },
    { "Lower Blackrock Spire", 55, 60, 10, "lbrs" }, { "Upper Blackrock Spire", 55, 60, 10, "ubrs" },
    { "Scholomance", 58, 60, 5, "scholo", "scholomance" }, { "Stratholme", 58, 60, 5, "strat", "stratholme" },
    { "Zul'Gurub", 60, 60, 20, "zg", "zul'gurub", "zulgurub" }, { "Ruins of Ahn'Qiraj", 60, 60, 20, "aq20" },
    { "Molten Core", 60, 60, 40, "mc", "molten" }, { "Onyxia's Lair", 60, 60, 40, "ony", "onyxia" },
    { "Blackwing Lair", 60, 60, 40, "bwl", "blackwing" }, { "Temple of Ahn'Qiraj", 60, 60, 40, "aq40" }, { "Naxxramas", 60, 60, 40, "naxx", "naxxramas" },
}
local byWord, byName = {}, {}
for i, p in ipairs(G.places) do byName[p[1]] = i for k = 5, #p do byWord[p[k]] = i end end
function G.Place(name) return G.places[byName[name] or 0] end

-- The same places by their map, for a client in any language (Blackrock Spire is two places on one map: by name only).
local byMap = { [389] = "Ragefire Chasm", [43] = "Wailing Caverns", [36] = "The Deadmines", [33] = "Shadowfang Keep", [48] = "Blackfathom Deeps",
    [34] = "The Stockade", [90] = "Gnomeregan", [47] = "Razorfen Kraul", [189] = "Scarlet Monastery", [129] = "Razorfen Downs", [70] = "Uldaman",
    [209] = "Zul'Farrak", [349] = "Maraudon", [109] = "Sunken Temple", [230] = "Blackrock Depths", [429] = "Dire Maul", [289] = "Scholomance",
    [329] = "Stratholme", [309] = "Zul'Gurub", [509] = "Ruins of Ahn'Qiraj", [409] = "Molten Core", [249] = "Onyxia's Lair", [469] = "Blackwing Lair",
    [531] = "Temple of Ahn'Qiraj", [533] = "Naxxramas" }
-- WoW Forever's own dungeons: { map, name, short names ... }. Their levels come from the game (G.LearnLevels).
local FOREVER = {
    { 3065, "Hall of Thanes", "thanes" }, { 2959, "City of Dalaran", "dalaran" }, { 2999, "Ruins of Lordaeron", "lordaeron" },
    { 2998, "Excavation Site: Wetlands", "excavation" }, { 2994, "Alcaz Prison", "alcaz" }, { 2970, "The Drowned City", "drowned" },
    { 3039, "Krol'dok Stronghold", "krol'dok", "kroldok" }, { 2974, "Blackmaw Hold", "blackmaw" }, { 3001, "The Shaper's Terrace", "shaper's", "shapers" },
}
function G.AddForever()
    for _, d in ipairs(FOREVER) do
        if not byName[d[2]] then
            local p = { d[2], 1, 60, 5 }
            for k = 3, #d do p[#p + 1] = d[k] end
            G.places[#G.places + 1] = p
            byName[p[1]], byMap[d[1]] = #G.places, p[1]
            for k = 5, #p do byWord[p[k]] = #G.places end
        end
    end
end
do
    local toc = type(GetBuildInfo) == "function" and select(4, GetBuildInfo())
    if type(toc) == "number" and toc >= 16000 and toc < 20000 then G.AddForever() end
end

-------------------------------------------------------------------- reading a line
local ROLE_WORDS = { tank = "TANK", tanks = "TANK", healer = "HEALER", healers = "HEALER", heal = "HEALER", heals = "HEALER", heala = "HEALER",
    dps = "DAMAGER", dd = "DAMAGER", dds = "DAMAGER", damage = "DAMAGER", rdps = "DAMAGER", mdps = "DAMAGER" }
local TRADE = { wts = true, wtb = true, wtt = true, selling = true, buying = true, sell = true, buy = true, recruiting = true, recruits = true, boost = true, boosts = true, boosting = true }

-- "LF1M heals RFC, summon ready" -> { kind = "group", place = "Ragefire Chasm", roles = { HEALER = true }, missing = 1 }
-- nil when it has nothing to do with groups.
function G.Read(text)
    if type(text) ~= "string" or IsSecret(text) then return nil end
    local plain = text:gsub("|H.-|h(.-)|h", "%1"):gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("|T.-|t", ""):lower()
    local out = { roles = {} }
    local said, need
    for word in plain:gmatch("[%w']+") do
        if TRADE[word] then return nil end
        local n = word:match("^lf(%d+)m?$")
        if n then out.kind, out.missing, said = "group", tonumber(n), true
        elseif word == "lfm" or word == "lfmore" then out.kind, said = "group", true
        elseif word == "lfg" then out.kind, said = out.kind or "player", true
        elseif word == "lf" then said, need = true, true
        elseif word == "need" or word == "needs" then need = true end
        local role = ROLE_WORDS[word] or ROLE_WORDS[(word:gsub("^%d+", ""))]
        if role then out.roles[role] = true end
        local at = byWord[word]
        if at and not out.place then out.place = G.places[at][1] end
    end
    if not said and not (need and out.place) then return nil end
    -- "LF tank for BRD" asks for people; "tank LF BRD" asks for a group
    if not out.kind then
        local lf = plain:find("%f[%w]lf%f[%W]") or plain:find("%f[%w]needs?%f[%W]") or 0
        local after = false
        for word, at in plain:gmatch("([%w']+)()") do if at > lf + 2 and (ROLE_WORDS[word] or ROLE_WORDS[(word:gsub("^%d+", ""))]) then after = true end end
        out.kind = (after or plain:find("more")) and "group" or "player"
    end
    if not out.place and not said then return nil end
    return out
end

-------------------------------------------------------------------- the rows
G.rows = {}   -- key -> { key, src = "chat" / "game", kind, place, roles, who, text, at, id, members, level, class }
local function Changed() if G.window and G.window:IsShown() then G.Draw() end end

function G.Heard(text, who, channel)
    if not Set("lfg.chat", true) then return end
    if type(who) ~= "string" or IsSecret(who) or who == "" then return end
    local r = G.Read(text)
    if not r then return end
    local me = Call(UnitName, "player")
    if me and who:gsub("%-.*$", "") == me then return end
    r.key, r.src, r.who, r.text, r.at, r.channel = "c" .. who, "chat", who, text, Now(), channel
    G.rows[r.key] = r   -- a newer line of the same player takes the place of the older one
    Changed()
    return r
end

-- The game's own listings: every category is asked for once a click ("Search again"). The game shuts out who asks too
-- often, so there is a rest after each search and a longer one after a refused one.
local REST, REST_REFUSED = 2, 6
G.nextSearch = 0
function G.Search()
    local api = L()
    local cats = Call(api.GetAvailableCategories)
    if not Readable(cats) or not api.Search or #cats == 0 then return false, "This client has no group listings: the chat channels are read." end
    local wait = G.nextSearch - Now()
    if wait > 0 then return false, ("Search again in %d seconds."):format(math.ceil(wait)) end
    G.category = ((G.category or 0) % #cats) + 1
    local cat = cats[G.category]
    local acts = Call(api.GetAvailableActivities, cat)
    G.nextSearch = Now() + REST
    if not pcall(api.Search, cat, 0, 0, nil, false, nil, Readable(acts) and acts or nil) then return false, "The game didn't take the search." end
    return true, "Asking the game's finder..."
end

function G.PlaceOfActivity(id)
    if IsSecret(id) or id == nil then return nil end
    local info = Call(L().GetActivityInfoTable, id)
    if not Readable(info) then return nil end
    local map, name = info.mapID, info.shortName
    if type(map) == "number" and not IsSecret(map) and byMap[map] then return byMap[map], info end
    if type(name) ~= "string" or IsSecret(name) or name == "" then name = info.fullName end
    if type(name) ~= "string" or IsSecret(name) or name == "" then return nil end
    local low = name:lower()
    for _, p in ipairs(G.places) do
        if low:find(p[1]:lower():gsub("^the ", ""), 1, true) then return p[1], info end
    end
    return name, info
end

-- The levels the game suggests for each place (they differ between the game's versions).
function G.LearnLevels()
    local api = L()
    local cats = Call(api.GetAvailableCategories)
    local seen = {}
    for _, cat in ipairs(Readable(cats) and cats or {}) do
        local acts = Call(api.GetAvailableActivities, cat)
        for _, id in ipairs(Readable(acts) and acts or {}) do
            local place, info = G.PlaceOfActivity(id)
            local p = place and G.Place(place)
            local lo, hi = p and info.minLevelSuggestion, p and info.maxLevelSuggestion
            if type(lo) == "number" and type(hi) == "number" and not IsSecret(lo) and not IsSecret(hi) and lo > 0 and hi >= lo then
                p[2] = seen[p] and math.min(p[2], lo) or lo   -- (a place of several wings: all of them)
                p[3] = seen[p] and math.max(p[3], hi) or hi
                seen[p] = true
            end
        end
    end
end

-- What of a listing has to be readable before anything of it is used. The two texts are only handed on, so they may be secret.
local MUST = { "isDelisted", "hasSelf", "numMembers", "age", "leaderName", "activityIDs" }
local function Open(info)
    if not Readable(info) then return false end
    for _, k in ipairs(MUST) do if IsSecret(info[k]) then return false end end
    if info.activityIDs ~= nil and not Readable(info.activityIDs) then return false end
    return true
end

-- G.hidden: the game keeps (some of) its listings from addons at the moment.
function G.TakeResults()
    local api = L()
    local old = {}
    for k, r in pairs(G.rows) do if r.src == "game" then old[k] = r G.rows[k] = nil end end
    local _, ids = Call(api.GetSearchResults)
    G.hidden = type(ids) == "table" and not Readable(ids)
    for _, id in ipairs(Readable(ids) and ids or {}) do
        local info = not IsSecret(id) and Call(api.GetSearchResultInfo, id) or nil
        if IsSecret(id) then G.hidden = true
        elseif info ~= nil and not Open(info) then
            G.hidden = true
            G.rows["g" .. id] = old["g" .. id]   -- as it was last known
        elseif info and not info.isDelisted and not info.hasSelf then
            local r = { key = "g" .. id, id = id, src = "game", kind = "group", roles = {}, who = info.leaderName, text = info.comment, title = info.name,
                members = tonumber(info.numMembers), at = Now() - (tonumber(info.age) or 0) }
            local max
            for _, a in ipairs(info.activityIDs or {}) do
                local place, act = G.PlaceOfActivity(a)
                r.place = r.place or place
                max = max or (act and not IsSecret(act.maxNumPlayers) and tonumber(act.maxNumPlayers)) or nil
            end
            if r.members == 1 then r.kind = "player" end
            local counts = Call(api.GetSearchResultMemberCounts, id)
            if Readable(counts) and r.members and r.members > 1 and (max or 5) <= 5 then
                for role, most in pairs({ TANK = 1, HEALER = 1, DAMAGER = 3 }) do
                    local n = counts[role]
                    if not IsSecret(n) and (tonumber(n) or 0) < most then r.roles[role] = true end
                end
            end
            r.max = max
            G.rows[r.key] = r
        end
    end
    Changed()
end

function G.Forget()
    local old = Now() - (tonumber(Set("lfg.minutes", 10)) or 10) * 60
    for k, r in pairs(G.rows) do if r.src == "chat" and r.at < old then G.rows[k] = nil end end
end

-- filter: { place = name, kind = "group" / "player", roles = { TANK = true }, fits = true }. Newest first.
function G.List(filter)
    G.Forget()
    filter = filter or {}
    local level, out, count = tonumber(Call(UnitLevel, "player")) or 60, {}, {}
    local anyRole = next(filter.roles or {}) ~= nil
    for _, r in pairs(G.rows) do
        local p = r.place and G.Place(r.place)
        local ok = (not filter.kind or r.kind == filter.kind) and (not filter.fits or not p or (level >= p[2] and level <= p[3] + 5))
        if ok and anyRole and next(r.roles) then
            ok = false
            for role in pairs(filter.roles) do if r.roles[role] then ok = true end end
        end
        if ok then
            local name = r.place or "Anything"
            count[name] = (count[name] or 0) + 1
            if not filter.place or filter.place == name then out[#out + 1] = r end
        end
    end
    table.sort(out, function(a, b) if a.at ~= b.at then return a.at > b.at end return a.key < b.key end)
    return out, count
end

-------------------------------------------------------------------- your own call
local ROLES = { "TANK", "HEALER", "DAMAGER" }
local ROLE_SAID = { TANK = "tank", HEALER = "healer", DAMAGER = "dps" }

-- Who a group of five still needs: one tank, one healer, three damage.
function G.Missing()
    local have = S.RaidTools and S.RaidTools.Roles() or {}
    return { TANK = (have.TANK or 0) < 1, HEALER = (have.HEALER or 0) < 1, DAMAGER = (have.DAMAGER or 0) < 3 }
end

function G.Message()
    local m, roles = G.Mine(), {}
    for _, r in ipairs(ROLES) do if m.roles[r] then roles[#roles + 1] = ROLE_SAID[r] end end
    local place = m.place or "any dungeon"
    local text
    if m.kind == "group" then
        local size = m.place and G.Place(m.place) and G.Place(m.place)[4] or 5
        local open = math.max(1, size - math.max(1, tonumber(Call(GetNumGroupMembers)) or 1))
        text = ("LF%dM %s"):format(open, place) .. (#roles > 0 and (", need " .. table.concat(roles, " + ")) or "")
    else
        text = "LFG " .. place .. ", level " .. (tonumber(Call(UnitLevel, "player")) or "?") .. " " .. (Call(UnitClass, "player") or "") .. (#roles > 0 and (" (" .. table.concat(roles, " / ") .. ")") or "")
    end
    if m.note ~= "" then text = text .. " - " .. m.note end
    return text:sub(1, 250)
end

-- The LookingForGroup channel, in whatever language the client names it.
function G.Channel()
    local best
    for _, name in ipairs({ "LookingForGroup", type(LOOKING_FOR_GROUP) == "string" and LOOKING_FOR_GROUP or "LookingForGroup" }) do
        local id = tonumber((Call(GetChannelName, name)))
        if id and id > 0 then best = id break end
    end
    if best then return best, "LookingForGroup" end
    local list = { Call(GetChannelList) }
    for i = 1, #list, 3 do
        local id, name = tonumber(list[i]), list[i + 1]
        if id and type(name) == "string" and name:lower():find("lookingforgroup", 1, true) then return id, name end
    end
end

G.WAIT = 60
-- Said by the click on the button; again after a minute at the earliest.
function G.Say()
    local id = G.Channel()
    if not id then
        Call(JoinPermanentChannel or JoinChannelByName, "LookingForGroup")
        return false, "Joining the LookingForGroup channel. Click again in a moment."
    end
    local left = (G.saidAt or -1e9) + G.WAIT - Now()
    if left > 0 then return false, ("You said it a moment ago. Again in %d seconds."):format(math.ceil(left)) end
    local text = G.Message()
    local ok, why = S.Say(text, "CHANNEL", id)
    if not ok then return false, why or "The game didn't take the line." end
    G.saidAt, G.answers = Now(), G.answers or {}
    return true, "Said in the channel."
end

-- The activity of the game's finder that is this place.
function G.ActivityFor(place)
    local api = L()
    local cats = Call(api.GetAvailableCategories)
    for _, cat in ipairs(Readable(cats) and cats or {}) do
        local acts = Call(api.GetAvailableActivities, cat)
        for _, id in ipairs(Readable(acts) and acts or {}) do if G.PlaceOfActivity(id) == place then return id end end
    end
end

function G.CanListInGame() return type(L().CreateListing) == "function" and Call(L().IsPremadeGroupFinderEnabled) ~= false end
function G.Listed() local on = Call(L().HasActiveEntryInfo) return not IsSecret(on) and on and true or false end
function G.ListInGame()
    local api, m = L(), G.Mine()
    if not G.CanListInGame() then return false, "This client has no group listings." end
    if not m.place then return false, "Pick a place on the left first." end
    if (Call(IsInGroup) and not Call(UnitIsGroupLeader, "player")) then return false, "Only the group's leader can list it." end
    local id = G.ActivityFor(m.place)
    if not id then return false, "The game's finder has no " .. m.place .. "." end
    if C_LFGListRoles and C_LFGListRoles.SetRoles and m.kind == "player" then
        Call(C_LFGListRoles.SetRoles, { tank = m.roles.TANK and true or false, healer = m.roles.HEALER and true or false, dps = m.roles.DAMAGER and true or false }, true)
    end
    local data = { activityIDs = { id }, isAutoAccept = false, isCrossFactionListing = false, isPrivateGroup = false, newPlayerFriendly = false, requiredItemLevel = 0, requiredDungeonScore = 0, requiredPvpRating = 0 }
    -- (Forever's own window asks for a way of playing with every new listing)
    local style = Enum and Enum.LFGEntryGeneralPlaystyle
    if style and style.FunRelaxed and not G.Listed() then data.generalPlaystyle = style.FunRelaxed end
    local ok, done = pcall(G.Listed() and api.UpdateListing or api.CreateListing, data)
    if ok and done ~= false then return true, "Listed in the game's finder." end
    return false, "The game didn't take the listing."
end
function G.TakeDown() Call(L().RemoveListing) return true, "Taken down." end

-- Who whispered since you said it.
G.answers = {}
function G.Whispered(text, who)
    if type(who) ~= "string" or IsSecret(who) or Now() - (G.saidAt or -1e9) > 900 then return end
    for i, a in ipairs(G.answers) do if a.who == who then table.remove(G.answers, i) break end end
    table.insert(G.answers, 1, { who = who, text = not IsSecret(text) and text or "", at = Now() })
    G.answers[7] = nil
    Changed()
end

function G.Invite(who) Call((C_PartyInfo and C_PartyInfo.InviteUnit) or InviteUnit, who) end
-- Whether you may invite: on your own, as the leader or as an assistant.
function G.CanInvite()
    if not Call(IsInGroup) then return true end
    for _, fn in ipairs({ UnitIsGroupLeader, UnitIsGroupAssistant }) do
        local yes = Call(fn, "player")
        if not IsSecret(yes) and yes then return true end
    end
    return false
end
function G.CanSignUp() return type(L().ApplyToGroup) == "function" end   -- (Forever has none: groups are whispered)
-- Puts the first words into the window's own writing line; you press Enter. (The game's chat box is never opened.)
function G.Whisper(r)
    local mine = G.Mine()
    local role = {}
    for _, x in ipairs(ROLES) do if mine.roles[x] then role[#role + 1] = ROLE_SAID[x] end end
    local text = r.kind == "group" and ("Hi! Level %s %s%s for %s?"):format(tostring(Call(UnitLevel, "player") or "?"), tostring(Call(UnitClass, "player") or ""), #role > 0 and (", " .. table.concat(role, " or ")) or "", r.place or "your group")
        or ("Hi! Still looking for %s?"):format(r.place or "a group")
    local w = G.window and G.window.write
    if not w then return end
    w.who = r.who
    w.to:SetText("To " .. r.who)
    w.box:SetText(text)
    w:Show()
    Call(w.box.SetFocus, w.box)
end
function G.SendWhisper()
    local w = G.window and G.window.write
    if not w or not w.who then return false end
    local text = w.box:GetText() or ""
    if text:gsub("%s", "") == "" then return false end
    local ok, why = S.Say(text, "WHISPER", w.who)
    if not ok then return false, why or "The game didn't take the whisper." end
    w:Hide()
    return true, "Whispered to " .. w.who .. "."
end
function G.SignUp(r)
    if not G.CanSignUp() then return false, "This client has no sign-ups: whisper the group." end
    local m = G.Mine().roles
    if not (m.TANK or m.HEALER or m.DAMAGER) then return false, "Pick your role first (bottom left)." end
    Call(L().ApplyToGroup, r.id, m.TANK and true or false, m.HEALER and true or false, m.DAMAGER and true or false)
    return true, "Signed up."
end

-------------------------------------------------------------------- the window
local W, H, LEFT, ROW, ROWS, PLACES = 780, 560, 170, 42, 7, 15
local ROLE_NAME = { TANK = "Tank", HEALER = "Healer", DAMAGER = "Damage" }
G.filter = { roles = {}, fits = false }

local function Ago(s) s = math.max(0, math.floor(s)) if s < 60 then return s .. " s" end return math.floor(s / 60) .. " min" end
G.Ago = Ago
local function Kit() return S.Style and S.Style.Active and S.Style.Active() or nil end
local function Tell(text) if G.window then G.window.said:SetText(text or "") end end

local function Section(f, UI, x, y, w, h, title)   -- a part of the window, with its own ground and heading
    local s = CreateFrame("Frame", nil, f)
    s:SetSize(w, h)
    s:SetPoint("TOPLEFT", f, "TOPLEFT", x, -y)
    local t = s:CreateTexture(nil, "BACKGROUND")
    t:SetAllPoints(s)
    t:SetColorTexture(1, 1, 1, 0.035)
    s.title = UI.Text(s, 12, "accent")
    s.title:SetPoint("TOPLEFT", s, "TOPLEFT", 10, -8)
    s.title:SetText(title)
    return s
end

local function Toggle(f, UI, label, w, get, set)
    local b
    b = UI.Button(f, label, w, 22, function() set(not get()) G.Draw() end, "tab")
    b.Sync = function() b:Skin(Kit(), get() and true or false) end
    return b
end

local function Build()
    local UI = S.Designs and S.Designs.UI
    if not UI then return end
    local f = UI.Window("FormalizeGroupFinder", W, H, "Group Finder")
    local mine = G.Mine()
    f.toggles, f.buttons = {}, {}
    local function add(b) f.buttons[#f.buttons + 1] = b return b end
    local function toggle(...) local b = Toggle(...) f.toggles[#f.toggles + 1] = b return b end

    -- left: the places
    f.left = Section(f, UI, 10, 44, LEFT, 372, "Where to")
    f.places = {}
    for i = 1, PLACES do
        local b = add(UI.Button(f.left, "", LEFT - 16, 21, function(self)
            G.filter.place = self.all and nil or self.place
            if self.all then mine.place = nil else mine.place = G.Place(self.place) and self.place or nil end
            G.offset = 0
            G.Draw()
        end, "tab"))
        b:SetPoint("TOPLEFT", f.left, "TOPLEFT", 8, -28 - (i - 1) * 22.5)
        b.text:SetJustifyH("LEFT")
        b.count = UI.Text(b, 11, "muted")
        b.count:SetPoint("RIGHT", b, "RIGHT", -6, 0)
        f.places[i] = b
    end
    f.left:EnableMouseWheel(true)
    f.left:SetScript("OnMouseWheel", function(_, d) G.placeOffset = math.max(0, math.min(math.max(0, #G.PlaceRows() - PLACES), (G.placeOffset or 0) - d * 3)) G.Draw() end)

    -- right: who is there
    local rx, rw = LEFT + 20, W - LEFT - 30
    f.list = Section(f, UI, rx, 44, rw, 372, "Groups and players")
    local x = 8
    for _, k in ipairs({ { "All", nil, 44 }, { "Groups", "group", 62 }, { "Players", "player", 62 } }) do
        local b = toggle(f.list, UI, k[1], k[3], function() return G.filter.kind == k[2] end, function() G.filter.kind = k[2] G.offset = 0 end)
        b:SetPoint("TOPLEFT", f.list, "TOPLEFT", x, -30)
        x = x + k[3] + 4
    end
    x = x + 12
    for _, r in ipairs(ROLES) do
        local b = toggle(f.list, UI, ROLE_NAME[r], 60, function() return G.filter.roles[r] end, function(on) G.filter.roles[r] = on or nil G.offset = 0 end)
        b:SetPoint("TOPLEFT", f.list, "TOPLEFT", x, -30)
        x = x + 64
    end
    x = x + 12
    local fits = toggle(f.list, UI, "My level", 66, function() return G.filter.fits end, function(on) G.filter.fits = on G.offset = 0 end)
    fits:SetPoint("TOPLEFT", f.list, "TOPLEFT", x, -30)
    f.search = add(UI.Button(f.list, "Search again", 92, 22, function() local _, why = G.Search() Tell(why) end))
    f.search:SetPoint("TOPRIGHT", f.list, "TOPRIGHT", -8, -30)
    f.rows = {}
    for i = 1, ROWS do
        local r = CreateFrame("Frame", nil, f.list)
        r:SetSize(rw - 16, ROW)
        r:SetPoint("TOPLEFT", f.list, "TOPLEFT", 8, -60 - (i - 1) * (ROW + 2))
        local t = r:CreateTexture(nil, "BACKGROUND")
        t:SetAllPoints(r)
        t:SetColorTexture(1, 1, 1, 0.04)
        r.a, r.b, r.c = UI.Text(r, 13), UI.Text(r, 11, "muted"), UI.Text(r, 11, "accent")
        r.a:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -5)
        r.a:SetSize(rw - 172, 16)
        r.b:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -23)
        r.b:SetSize(rw - 310, 14)
        r.c:SetPoint("TOPRIGHT", r, "TOPRIGHT", -142, -23)
        r.c:SetSize(140, 14)
        r.c:SetJustifyH("RIGHT")
        for _, t in ipairs({ r.a, r.b, r.c }) do if t.SetWordWrap then t:SetWordWrap(false) end end
        r:EnableMouse(true)   -- the whole line on hover
        r:SetScript("OnEnter", function(self)
            local text = self.row and self.row.text
            if not GameTooltip or text == nil or (not IsSecret(text) and text == "") then return end
            GameTooltip:SetOwner(self, "ANCHOR_BOTTOMLEFT")
            GameTooltip:SetText(text, 1, 1, 1, 1, true)
            GameTooltip:Show()
        end)
        r:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        r.one = add(UI.Button(r, "Whisper", 66, 24, function() if r.row then G.Whisper(r.row) end end))
        r.one:SetPoint("RIGHT", r, "RIGHT", -70, 0)
        r.two = add(UI.Button(r, "Invite", 60, 24, function()
            if not r.row then return end
            if r.row.src == "game" and r.row.kind == "group" then local _, why = G.SignUp(r.row) Tell(why) else G.Invite(r.row.who) Tell("Invited " .. r.row.who .. ".") end
        end))
        r.two:SetPoint("RIGHT", r, "RIGHT", -6, 0)
        f.rows[i] = r
    end
    -- the writing line for a whisper, over the last row while it is used
    local w = CreateFrame("Frame", nil, f.list)
    f.write = w
    w:SetSize(rw - 16, ROW)
    w:SetPoint("TOPLEFT", f.list, "TOPLEFT", 8, -60 - (ROWS - 1) * (ROW + 2))
    if w.SetFrameLevel and f.list.GetFrameLevel then w:SetFrameLevel((f.list:GetFrameLevel() or 1) + 20) end
    w:EnableMouse(true)
    local ground = w:CreateTexture(nil, "BACKGROUND")
    ground:SetAllPoints(w)
    ground:SetColorTexture(0.07, 0.07, 0.08, 1)
    w.to = UI.Text(w, 11, "accent")
    w.to:SetPoint("TOPLEFT", w, "TOPLEFT", 8, -3)
    w.to:SetSize(rw - 180, 13)
    w.to:SetJustifyH("LEFT")
    w.box = CreateFrame("EditBox", nil, w)
    w.box:SetSize(rw - 180, 20)
    w.box:SetPoint("TOPLEFT", w, "TOPLEFT", 8, -18)
    w.box:SetAutoFocus(false)
    w.box:SetFontObject("GameFontHighlightSmall")
    if w.box.SetMaxLetters then w.box:SetMaxLetters(250) end
    if w.box.SetTextInsets then w.box:SetTextInsets(6, 6, 0, 0) end
    local wb = w.box:CreateTexture(nil, "BACKGROUND")
    wb:SetAllPoints(w.box)
    wb:SetColorTexture(0, 0, 0, 0.6)
    w.box:SetScript("OnEnterPressed", function() local _, why = G.SendWhisper() Tell(why) end)
    w.box:SetScript("OnEscapePressed", function(self) self:ClearFocus() w:Hide() end)
    w:SetScript("OnHide", function() Call(w.box.ClearFocus, w.box) end)
    w.send = add(UI.Button(w, "Send", 66, 24, function() local _, why = G.SendWhisper() Tell(why) end))
    w.send:SetPoint("RIGHT", w, "RIGHT", -70, 0)
    w.stop = add(UI.Button(w, "Cancel", 60, 24, function() w:Hide() end))
    w.stop:SetPoint("RIGHT", w, "RIGHT", -6, 0)
    w:Hide()
    f.none = UI.Text(f.list, 12, "muted")
    f.none:SetPoint("TOPLEFT", f.list, "TOPLEFT", 12, -66)
    f.list:EnableMouseWheel(true)
    f.list:SetScript("OnMouseWheel", function(_, d) G.offset = (G.offset or 0) - d G.Draw() end)

    -- bottom: your own call
    f.mine = Section(f, UI, 10, 424, W - 20, 126, "Your own call")
    x = 8
    for _, k in ipairs({ { "I look for a group", "player", 124 }, { "My group needs people", "group", 146 } }) do
        local b = toggle(f.mine, UI, k[1], k[3], function() return mine.kind == k[2] end, function()
            mine.kind = k[2]
            if k[2] == "group" then local miss = G.Missing() for _, r in ipairs(ROLES) do mine.roles[r] = miss[r] or nil end end
        end)
        b:SetPoint("TOPLEFT", f.mine, "TOPLEFT", x, -28)
        x = x + k[3] + 4
    end
    x = x + 12
    for _, r in ipairs(ROLES) do
        local b = toggle(f.mine, UI, ROLE_NAME[r], 60, function() return mine.roles[r] end, function(on) mine.roles[r] = on or nil end)
        b:SetPoint("TOPLEFT", f.mine, "TOPLEFT", x, -28)
        x = x + 64
    end
    f.note = CreateFrame("EditBox", nil, f.mine)
    f.note:SetSize(W - 20 - x - 20, 22)
    f.note:SetPoint("TOPLEFT", f.mine, "TOPLEFT", x + 12, -28)
    f.note:SetAutoFocus(false)
    f.note:SetFontObject("GameFontHighlightSmall")
    if f.note.SetMaxLetters then f.note:SetMaxLetters(120) end
    if f.note.SetTextInsets then f.note:SetTextInsets(6, 6, 0, 0) end
    local nb = f.note:CreateTexture(nil, "BACKGROUND")
    nb:SetAllPoints(f.note)
    nb:SetColorTexture(0, 0, 0, 0.45)
    f.note.hint = UI.Text(f.note, 11, "muted")
    f.note.hint:SetPoint("LEFT", f.note, "LEFT", 6, 0)
    f.note.hint:SetText("A note")
    f.note:SetText(mine.note)
    f.note:SetScript("OnTextChanged", function(self)
        mine.note = (self:GetText() or ""):gsub("|", "")
        self.hint:SetShown(mine.note == "")
        f.preview:SetText(G.Message())
    end)
    for _, e in ipairs({ "OnEscapePressed", "OnEnterPressed" }) do f.note:SetScript(e, function(self) self:ClearFocus() end) end
    f.preview = UI.Text(f.mine, 12)
    f.preview:SetPoint("TOPLEFT", f.mine, "TOPLEFT", 10, -58)
    f.preview:SetSize(W - 330, 16)
    f.say = add(UI.Button(f.mine, "Say it in the channel", 146, 24, function() local _, why = G.Say() Tell(why) end))
    f.say:SetPoint("TOPRIGHT", f.mine, "TOPRIGHT", -138, -54)
    f.game = add(UI.Button(f.mine, "List it", 124, 24, function() local _, why = (G.Listed() and G.TakeDown or G.ListInGame)() Tell(why) G.Draw() end))
    f.game:SetPoint("TOPRIGHT", f.mine, "TOPRIGHT", -8, -54)
    f.said = UI.Text(f.mine, 11, "muted")
    f.said:SetPoint("TOPRIGHT", f.mine, "TOPRIGHT", -10, -9)
    f.said:SetJustifyH("RIGHT")
    f.answered = UI.Text(f.mine, 11, "muted")
    f.answered:SetPoint("TOPLEFT", f.mine, "TOPLEFT", 10, -97)
    f.answers = {}
    for i = 1, 4 do
        local b = add(UI.Button(f.mine, "", 142, 24, function(self) if self.who then G.Invite(self.who) Tell("Invited " .. self.who .. ".") end end))
        b:SetPoint("TOPLEFT", f.mine, "TOPLEFT", 156 + (i - 1) * 148, -92)
        if b.HookScript then
            b:HookScript("OnEnter", function(self) if GameTooltip and self.said then GameTooltip:SetOwner(self, "ANCHOR_TOP") GameTooltip:SetText("Invite " .. (self.who or "") .. "\n" .. self.said) GameTooltip:Show() end end)
            b:HookScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        end
        f.answers[i] = b
    end
    if f.Skin then
        local plain = f.Skin
        f.Skin = function(self, kit) plain(self, kit) for _, b in ipairs(self.buttons) do b:Skin(kit) end end
        pcall(f.Skin, f, Kit())
    end
    return f
end

-- Every place that has rows first, then the ones for your level, then the rest.
function G.PlaceRows()
    local _, count = G.List({ kind = G.filter.kind, roles = G.filter.roles, fits = G.filter.fits })
    local level, out, seen = tonumber(Call(UnitLevel, "player")) or 60, {}, {}
    local total = 0
    for _, n in pairs(count) do total = total + n end
    out[1] = { all = true, name = "Everywhere", n = total }
    local function add(name, n) if not seen[name] then seen[name] = true out[#out + 1] = { name = name, n = n } end end
    local names = {}
    for name in pairs(count) do names[#names + 1] = name end
    table.sort(names, function(a, b) if count[a] ~= count[b] then return count[a] > count[b] end return a < b end)
    for _, name in ipairs(names) do add(name, count[name]) end
    for _, p in ipairs(G.places) do if level >= p[2] and level <= p[3] + 2 then add(p[1], 0) end end
    for _, p in ipairs(G.places) do add(p[1], 0) end
    return out
end

function G.Draw()
    local f = G.window
    if not f then return end
    local kit = Kit()
    for _, b in ipairs(f.toggles) do b.Sync() end
    local places = G.PlaceRows()
    for i, b in ipairs(f.places) do
        local p = places[(G.placeOffset or 0) + i]
        b.place, b.all = p and p.name, p and p.all
        b:SetShown(p ~= nil)
        if p then
            b:SetLabel(p.name)
            b.count:SetText(p.n > 0 and tostring(p.n) or "")
            b:Skin(kit, (p.all and not G.filter.place) or G.filter.place == p.name)
        end
    end
    local rows = G.List(G.filter)
    G.offset = math.max(0, math.min(math.max(0, #rows - ROWS), G.offset or 0))
    for i, w in ipairs(f.rows) do
        local r = rows[G.offset + i]
        w.row = r
        w:SetShown(r ~= nil)
        if r then
            local need = {}
            for _, x in ipairs(ROLES) do if r.roles[x] then need[#need + 1] = ROLE_NAME[x] end end
            local who = r.kind == "group" and (#need > 0 and ("needs " .. table.concat(need, ", ")) or "needs people") or (#need > 0 and table.concat(need, " / ") or "looks for a group")
            w.a:SetText((r.place or "Anything") .. "  -  " .. who)
            if r.text ~= nil and (IsSecret(r.text) or r.text ~= "") then w.b:SetText(r.text) else w.b:SetText(r.title or "") end   -- (a secret text is only handed on)
            w.c:SetText((r.members and r.members > 1 and (r.members .. (r.max and ("/" .. r.max) or "") .. "  ") or "") .. (r.who and not IsSecret(r.who) and (r.who .. "  ") or "") .. Ago(Now() - r.at))
            local known = type(r.who) == "string" and not IsSecret(r.who)
            w.one:SetOn(known)
            local signs = r.src == "game" and r.kind == "group" and G.CanSignUp()
            w.two:SetLabel(signs and "Sign up" or "Invite")
            w.two:SetOn(signs or (known and G.CanInvite()))
            w.two:SetShown(signs or r.kind == "player")   -- (a group's leader invites you, not the other way round)
        end
    end
    f.none:SetShown(#rows == 0)
    f.none:SetText(G.hidden and "The game hides its listings during this fight. Press Search again afterwards." or "Nobody here yet. Lines from the chat channels appear as they are said.")
    f.preview:SetText(G.Message())
    f.game:SetShown(G.CanListInGame())
    f.game:SetLabel(G.Listed() and "Take it down" or "List it")
    f.answered:SetText(#G.answers > 0 and "They whispered you:" or "Whispers land here.")
    for i, b in ipairs(f.answers) do
        local a = G.answers[i]
        b.who, b.said = a and a.who, a and a.text
        b:SetShown(a ~= nil)
        if a then b:SetLabel("Invite " .. a.who) end
    end
end

function G.Open()
    G.window = G.window or Build()
    if not G.window then return end
    pcall(G.LearnLevels)
    G.window:Show()
    G.Draw()
    return G.window
end

-------------------------------------------------------------------- events
local ev = CreateFrame("Frame")
G.events = ev
for _, e in ipairs({ "CHAT_MSG_CHANNEL", "CHAT_MSG_WHISPER", "LFG_LIST_SEARCH_FAILED", "LFG_LIST_SEARCH_RESULTS_RECEIVED", "LFG_LIST_SEARCH_RESULT_UPDATED", "LFG_LIST_ACTIVE_ENTRY_UPDATE", "GROUP_ROSTER_UPDATE" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e, text, who, _, channel)
    if e == "CHAT_MSG_CHANNEL" then pcall(G.Heard, text, who, channel)
    elseif e == "CHAT_MSG_WHISPER" then pcall(G.Whispered, text, who)
    elseif e == "LFG_LIST_SEARCH_RESULTS_RECEIVED" then pcall(G.TakeResults) Tell("")
    elseif e == "LFG_LIST_SEARCH_FAILED" then G.nextSearch = Now() + REST_REFUSED Tell("The game refused the search. Try again in a few seconds.")
    elseif e == "LFG_LIST_SEARCH_RESULT_UPDATED" then G.stale = true   -- (often many at once: read together a frame later)
    else pcall(Changed) end
end)
-- the "5 min" beside a row, while the window is open
local since = 0
ev:SetScript("OnUpdate", function(_, dt)
    if G.stale then G.stale = nil pcall(G.TakeResults) end
    since = since + (dt or 0)
    if since < 5 then return end
    since = 0
    pcall(Changed)
end)

if S.AddCommand then S.AddCommand({ "lfg", "lfm", "finder" }, "Group Finder: groups and players from the chat and the game's finder", function() G.Open() end) end
