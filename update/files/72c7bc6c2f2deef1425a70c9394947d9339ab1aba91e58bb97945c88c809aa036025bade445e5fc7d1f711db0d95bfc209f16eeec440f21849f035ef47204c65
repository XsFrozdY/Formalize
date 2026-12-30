-- Formalize: alt overview (checklist 4.25). Native: works without any design.
-- Every character's level, gold, professions, raid / dungeon lockouts and items (bags and bank,
-- from what the bags already save in FormalizeBagsDB.chars). Kept in the same record per
-- character: level, xp, xpMax, rested (the exact rested XP at logout: never estimated, since
-- talents like Well Rested and buffs make offline gains unreliable), restedAt (when), profs
-- ({ { name, rank, max } }), lockouts ({ { name, difficulty, ends (time()), boss, bosses } }).
--   /formalize alts            the window (one row per character)
--   /formalize alts <item>     who holds how many of an item ("Linen Cloth: Me 20 (bank 5), Alt 3")
local S = Formalize
local A = {}
S.Alts = A

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i, j, k, l = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i, j, k, l end
end
local function D() return S.Bags and S.Bags.Data end
local function Me() local d = D(); return d and d.CharData() end
local function Now() return (time and time()) or 0 end

-------------------------------------------------------------------- recording
function A.RecordLevel()
    local c = Me()
    if not c then return end
    c.name = S.Bindings and S.Bindings.FullName("player") or c.name or Call(UnitName, "player")
    c.realm = c.realm or Call(GetRealmName)
    local _, class = Call(UnitClass, "player")
    c.class = class or c.class
    c.level = tonumber(Call(UnitLevel, "player")) or c.level
    c.xp, c.xpMax = tonumber(Call(UnitXP, "player")) or c.xp, tonumber(Call(UnitXPMax, "player")) or c.xpMax
    if GetMoney then c.money = tonumber(Call(GetMoney)) or c.money end
end

-- The exact rested XP now (at logout this is what the character will have).
function A.RecordRested()
    local c = Me()
    if not c then return end
    c.rested = tonumber(Call(GetXPExhaustion)) or 0
    c.restedAt = Now()
    c.resting = Call(IsResting) and true or false
end

function A.RecordProfessions()
    local c = Me()
    if not c then return end
    local profs = {}
    if GetProfessions and GetProfessionInfo then
        local list = { Call(GetProfessions) }
        for i = 1, 6 do
            local idx = list[i]
            if idx then
                local name, _, rank, max = Call(GetProfessionInfo, idx)
                if name then profs[#profs + 1] = { name = name, rank = tonumber(rank) or 0, max = tonumber(max) or 0 } end
            end
        end
    elseif S.Api("GetNumSkillLines") and S.Api("GetSkillLineInfo") then
        local inProfs = false
        for i = 1, (tonumber(Call(S.Api("GetNumSkillLines"))) or 0) do
            local name, header, _, rank, _, _, max = Call(S.Api("GetSkillLineInfo"), i)
            if header then
                inProfs = name == (TRADE_SKILLS or "Professions") or name == "Secondary Skills" or name == (SECONDARY_SKILLS or "Secondary Skills")
            elseif inProfs and name then
                profs[#profs + 1] = { name = name, rank = tonumber(rank) or 0, max = tonumber(max) or 0 }
            end
        end
    end
    c.profs = profs
end

function A.RecordLockouts()
    local c = Me()
    if not c or not GetNumSavedInstances then return end
    local out, now = {}, Now()
    for i = 1, (tonumber(Call(GetNumSavedInstances)) or 0) do
        local name, _, reset, _, locked, extended, _, _, _, diffName, bosses, killed = Call(GetSavedInstanceInfo, i)
        if name and (locked or extended) and tonumber(reset) and reset > 0 then
            out[#out + 1] = { name = name, difficulty = diffName, ends = now + reset, boss = tonumber(killed), bosses = tonumber(bosses) }
        end
    end
    c.lockouts = out
end

-------------------------------------------------------------------- reading
-- Item counts per character: { { key, name, bags = n, bank = n }, ... } for items whose name
-- contains `query` (case ignored), plus the total.
function A.ItemCounts(query)
    local d = D()
    if not d or type(query) ~= "string" or query == "" then return {}, 0 end
    local q = query:lower()
    local rows, total = {}, 0
    for key, c in pairs(d.DB().chars) do
        local bags, bank = 0, 0
        for bag, con in pairs(c.containers or {}) do
            local kind = con.kind or (d.KindOf and d.KindOf(bag)) or "bags"
            for _, it in pairs(con.items or {}) do
                local name = it.l and ((d.NameFromLink and d.NameFromLink(it.l)) or it.l:match("%[(.-)%]")) or ""
                if name:lower():find(q, 1, true) then
                    local n = tonumber(it.c) or 1
                    if kind == "bank" or kind == "reagentbank" then bank = bank + n else bags = bags + n end
                end
            end
        end
        if bags + bank > 0 then
            rows[#rows + 1] = { key = key, name = c.name or key, bags = bags, bank = bank }
            total = total + bags + bank
        end
    end
    table.sort(rows, function(a, b) return (a.bags + a.bank) > (b.bags + b.bank) end)
    return rows, total
end

function A.ItemLine(query)
    local rows, total = A.ItemCounts(query)
    if #rows == 0 then return query .. ": none on any character." end
    local parts = {}
    for _, r in ipairs(rows) do
        parts[#parts + 1] = r.name .. " " .. (r.bags + r.bank) .. (r.bank > 0 and (" (bank " .. r.bank .. ")") or "")
    end
    return ("%s: %s  (total %d)"):format(query, table.concat(parts, ", "), total)
end

-- One line per character for the window / chat.
function A.Lines()
    local d = D()
    if not d then return {} end
    local out, now = {}, Now()
    for _, ch in ipairs(d.Characters()) do
        local c = d.DB().chars[ch.key] or {}
        local profs = {}
        for _, p in ipairs(c.profs or {}) do profs[#profs + 1] = p.name .. " " .. p.rank end
        local locks = {}
        for _, l in ipairs(c.lockouts or {}) do
            if (l.ends or 0) > now then locks[#locks + 1] = l.name .. (l.boss and l.bosses and (" " .. l.boss .. "/" .. l.bosses) or "") end
        end
        local rested = ""
        if c.rested and c.rested > 0 and c.xpMax and c.xpMax > 0 then
            rested = ("  rested %d (%d%%) at logout"):format(c.rested, math.floor(c.rested / c.xpMax * 100 + 0.5))
        end
        out[#out + 1] = {
            key = ch.key,
            text = ("%s  %s  %s%s"):format(tostring(ch.name), c.level and ("level " .. c.level) or "", d.MoneyString(ch.money or 0, true), rested),
            profs = #profs > 0 and table.concat(profs, ", ") or "no professions recorded",
            lockouts = #locks > 0 and table.concat(locks, ", ") or "no lockouts",
        }
    end
    return out
end

-------------------------------------------------------------------- the window
local W, H, ROW = 560, 420, 54
function A.Open()
    if not A.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeAlts", W, H, "Characters")
        f.rows = {}
        for i = 1, math.floor((H - 50) / ROW) do
            local r = CreateFrame("Frame", nil, f)
            r:SetSize(W - 24, ROW)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40 - (i - 1) * ROW)
            r.a, r.b, r.c = UI.Text(r, 13), UI.Text(r, 11), UI.Text(r, 11)
            r.a:SetPoint("TOPLEFT", r, "TOPLEFT", 0, 0)
            r.b:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -17)
            r.c:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -32)
            f.rows[i] = r
        end
        f.offset = 0
        f:EnableMouseWheel(true)
        f:SetScript("OnMouseWheel", function(_, d)
            f.offset = math.max(0, math.min(math.max(0, #A.Lines() - #f.rows), f.offset - d))
            A.Draw()
        end)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        A.window = f
    end
    A.Draw()
    A.window:Show()
    return A.window
end

function A.Draw()
    local f = A.window
    if not f then return end
    local lines = A.Lines()
    for i, r in ipairs(f.rows) do
        local l = lines[f.offset + i]
        if l then
            r.a:SetText(l.text); r.b:SetText(l.profs); r.c:SetText(l.lockouts)
            r:Show()
        else
            r:Hide()
        end
    end
end

-------------------------------------------------------------------- events
local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_LOGIN", "PLAYER_LEVEL_UP", "PLAYER_XP_UPDATE", "UPDATE_EXHAUSTION", "PLAYER_UPDATE_RESTING",
    "SKILL_LINES_CHANGED", "TRADE_SKILL_LIST_UPDATE", "UPDATE_INSTANCE_INFO", "PLAYER_LOGOUT", "PLAYER_MONEY" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_LOGIN" then
        Call(RequestRaidInfo)   -- the lockouts come back with UPDATE_INSTANCE_INFO
        pcall(A.RecordLevel); pcall(A.RecordProfessions); pcall(A.RecordRested)
    elseif e == "UPDATE_INSTANCE_INFO" then pcall(A.RecordLockouts)
    elseif e == "SKILL_LINES_CHANGED" or e == "TRADE_SKILL_LIST_UPDATE" then pcall(A.RecordProfessions)
    elseif e == "PLAYER_LOGOUT" then pcall(A.RecordLevel); pcall(A.RecordRested)
    elseif e == "UPDATE_EXHAUSTION" or e == "PLAYER_UPDATE_RESTING" then pcall(A.RecordRested)
    else pcall(A.RecordLevel) end
    if A.window and A.window:IsShown() then A.Draw() end
end)

if S.AddCommand then
    S.AddCommand({ "alts", "chars" }, "every character: level, gold, professions, lockouts; /formalize alts <item> counts an item", function(rest)
        if rest and rest ~= "" then S.Print(A.ItemLine(rest)) else A.Open() end
    end)
end
