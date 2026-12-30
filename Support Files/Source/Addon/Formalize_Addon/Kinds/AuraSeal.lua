-- Formalize: buffs and debuffs while the game keeps them from addons.
-- In dungeon and raid fights WoW Forever answers every question about auras with an error. The only thing that may
-- draw them then is the game's own aura container: it picks, sorts and places its buttons by itself, and all we may do
-- is dress each button once, when it is made. So each aura layer has a second look made of such buttons, with the
-- same icons, bars, texts, filters, order and places as its own (Kinds\Auras.lua), shown while auras are sealed.
-- Inside instances it stays on between fights too: its look never changes in the middle of one.
local S = Formalize
local W = S.Widgets
local FONT, NUMBER_FONT, IsSecret, Setting = W.FONT, W.NUMBER_FONT, W.IsSecret, W.Setting

local Seal = { dead = false }
W.Seal = Seal
local INSTANCES = { party = true, raid = true, pvp = true, arena = true, scenario = true }

-- Are auras closed to addons right now? (asked once per frame)
local seenAt, seen
function Seal.Closed()
    local now = GetTime and GetTime() or 0
    if seenAt == now then return seen end
    seenAt, seen = now, false
    local ask = C_Secrets and C_Secrets.ShouldAurasBeSecret
    if ask then
        local ok, v = pcall(ask)
        if ok and not IsSecret(v) and v == true then seen = true return true end
    end
    if C_UnitAuras and C_UnitAuras.GetAuraDataByIndex then
        seen = not pcall(C_UnitAuras.GetAuraDataByIndex, "player", 1, "HELPFUL")
    end
    return seen
end

function Seal.Wanted()
    if Seal.dead or (S.Test and S.Test.on) then return false end
    if Seal.Closed() then return true end
    if not (C_Secrets and C_Secrets.ShouldAurasBeSecret and IsInInstance) then return false end
    local _, kind = IsInInstance()
    return INSTANCES[kind] == true
end

---------------------------------------------------------------------------
-- One button. Everything on it is made and handed over here; later nobody may touch it.
---------------------------------------------------------------------------
local function TypeColors(shade)
    local map = {}
    for _, t in ipairs({ "Magic", "Curse", "Disease", "Poison", "Bleed", "Enrage" }) do
        local r, g, b = S.Palette.Debuff(t)
        map[t] = CreateColor(r * shade, g * shade, b * shade, 1)
    end
    local r, g, b = S.Palette.Debuff(nil)
    map.None = CreateColor(r * shade, g * shade, b * shade, 1)
    return map
end
-- Lets the game tint one of our textures by the debuff's type.
local function ByType(b, tex, shade)
    local style = Enum and Enum.CustomAuraButtonDispelTypeTextureStyle
    if not style then return end
    b:AddDispelTypeTexture(tex, { style = style.PreserveAsset, showWhenHarmful = true, showWithoutDispelType = true,
        customDispelColorMap = TypeColors(shade) })
end

local function Icon(b, box, size, g, weapon)
    local inset = math.max(1, math.floor(size / 20 + 0.5))
    local border = box:CreateTexture(nil, "BACKGROUND")
    border:SetAllPoints(box)
    local c = W.WEAPON_RGB
    if weapon then border:SetColorTexture(c[1], c[2], c[3], 1) else border:SetColorTexture(0, 0, 0, 0.8) end
    if g.harmful then
        local kind = box:CreateTexture(nil, "BACKGROUND", nil, 1)
        kind:SetAllPoints(box)
        kind:SetColorTexture(1, 1, 1, 1)
        ByType(b, kind, 1)
    end
    local tex = box:CreateTexture(nil, "ARTWORK")
    tex:SetPoint("TOPLEFT", box, "TOPLEFT", inset, -inset)
    tex:SetPoint("BOTTOMRIGHT", box, "BOTTOMRIGHT", -inset, inset)
    if tex.SetTexCoord then tex:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
    b:SetIcon(tex)
    return tex, inset
end

local function Clock(b, fs)
    local f = S.Bindings.ClockFormat and S.Bindings.ClockFormat()
    b:SetDurationText(fs, f and { textFormatter = f } or nil)
end

local function DressIcon(b, st, g, own, weapon)
    local h = g.rowH
    b:SetSize(h, h)
    local tex, inset = Icon(b, b, h, g, weapon)
    local ok, cd = pcall(CreateFrame, "Cooldown", nil, b, "CooldownFrameTemplate")
    if ok and cd then
        cd:SetAllPoints(tex)
        if cd.SetReverse then cd:SetReverse(true) end
        if cd.SetHideCountdownNumbers then cd:SetHideCountdownNumbers(true) end
        if cd.SetDrawEdge then cd:SetDrawEdge(false) end
        b:SetDurationCooldown(cd)
    end
    local over = CreateFrame("Frame", nil, b)
    over:SetAllPoints(b)
    over:SetFrameLevel(b:GetFrameLevel() + 3)
    if weapon then
        local shade = over:CreateTexture(nil, "BACKGROUND")
        shade:SetPoint("BOTTOMLEFT", tex, "BOTTOMLEFT")
        shade:SetPoint("BOTTOMRIGHT", tex, "BOTTOMRIGHT")
        shade:SetPoint("TOP", tex, "CENTER")
        shade:SetColorTexture(0.2, 0.05, 0.35, 0.6)
    end
    if own then   -- (one you cast on somebody else: the ring in the UI's accent)
        local kit = S.Render.Kit(st.layout)
        local r, gr, bl = S.Render.KitAccent(kit)
        if S.Style and S.Style.Color then r, gr, bl = S.Style.Color(kit, "accent") end
        local thick = math.max(2, math.floor(h / 9 + 0.5))
        for s, p in ipairs({ { "TOPLEFT", "TOPRIGHT" }, { "BOTTOMLEFT", "BOTTOMRIGHT" }, { "TOPLEFT", "BOTTOMLEFT" }, { "TOPRIGHT", "BOTTOMRIGHT" } }) do
            local t = over:CreateTexture(nil, "ARTWORK")
            t:SetPoint(p[1], over, p[1])
            t:SetPoint(p[2], over, p[2])
            if s < 3 then t:SetHeight(thick) else t:SetWidth(thick) end
            t:SetColorTexture(r, gr, bl, 1)
        end
        local glow = over:CreateTexture(nil, "BACKGROUND")
        glow:SetAllPoints(over)
        glow:SetColorTexture(r, gr, bl, 0.18)
    end
    local fsize = math.max(7, math.floor(h * 0.32 + 0.5))
    local count = over:CreateFontString(nil, "OVERLAY")
    count:SetFont(NUMBER_FONT, fsize + 1, "OUTLINE")
    count:SetPoint("TOPRIGHT", b, "TOPRIGHT", -inset, -inset)
    b:SetApplicationCount(count, {})
    local time = over:CreateFontString(nil, "OVERLAY")
    time:SetFont(NUMBER_FONT, fsize, "OUTLINE")
    time:SetPoint("BOTTOM", b, "BOTTOM", 0, inset)
    Clock(b, time)
end

local function DressBar(b, st, g, _, weapon)
    local Rr, layout = S.Render, st.layout
    local kit = Rr.Kit(layout)
    local w, h = g.colW, g.rowH
    b:SetSize(w, h)
    local level = b:GetFrameLevel()
    if W.AuraBackHow(st.l) == "each" then
        local faint = Rr.KitPart(b, "row", kit)
        if faint and faint.SetAlpha then faint:SetAlpha(0.6) end
    end
    local box = CreateFrame("Frame", nil, b)
    box:SetSize(h, h)
    box:SetPoint("TOPLEFT", b, "TOPLEFT", 0, 0)
    box:SetFrameLevel(level + 1)
    Icon(b, box, h, g, weapon)
    local bar
    if g.tl then
        local tl = {}   -- (the game moves one bar per button: its picture in one piece)
        for k, v in pairs(g.tl) do if k ~= "slices" then tl[k] = v end end
        bar = Rr.CloneBar(b, layout, tl, g.barW, h, level + 1)
    else
        bar = Rr.KitBar(b, layout, kit, g.barW, h, level + 1, 0)
    end
    bar.frame:SetPoint("TOPLEFT", b, "TOPLEFT", g.barX, 0)
    if weapon then
        local c = W.WEAPON_RGB
        Rr.TintClone(bar, c[1] * 0.6, c[2] * 0.6, c[3] * 0.6, 0.9)
    elseif g.harmful then
        local shade = S.Damage and S.Damage.SHADE or 0.62
        if bar.colorFill and bar.widget.bar then
            local fill = bar.widget.bar:GetStatusBarTexture()
            if fill then ByType(b, fill, shade) end
        else
            local d = S.Damage and S.Damage.RGB.none or { S.Palette.Debuff(nil) }
            Rr.PaintClone(bar, layout, S.Palette.IsNormal() and g.tl or {}, S.Palette.IsNormal() and "none" or "none" .. S.Palette.Name(), d[1] * shade, d[2] * shade, d[3] * shade)
        end
    end
    if bar.widget.bar then
        local run, how = Enum and Enum.StatusBarTimerDirection, Enum and Enum.StatusBarInterpolation
        b:SetDurationBar(bar.widget.bar, { direction = run and run.RemainingTime, interpolation = how and how.Immediate })
    end
    local over = CreateFrame("Frame", nil, b)
    over:SetAllPoints(b)
    over:SetFrameLevel(level + 13)
    local r, gr, bl = Rr.KitTextColor(kit)
    local name = over:CreateFontString(nil, "OVERLAY")
    Rr.KitFont(name, layout, kit, g.fsize, "OUTLINE", FONT)
    name:SetPoint("LEFT", b, "LEFT", g.nameX, 0)
    name:SetWidth(math.max(1, g.nameW))
    name:SetJustifyH("LEFT")
    name:SetTextColor(r, gr, bl, 1)
    if name.SetWordWrap then name:SetWordWrap(false) end
    b:SetSpellName(name)
    local time = over:CreateFontString(nil, "OVERLAY")
    Rr.KitFont(time, layout, kit, g.fsize, "OUTLINE", NUMBER_FONT)
    time:SetPoint("RIGHT", b, "RIGHT", 0, 0)
    time:SetWidth(math.max(1, g.timeW))
    time:SetJustifyH("RIGHT")
    time:SetTextColor(r, gr, bl, 1)
    if time.SetWordWrap then time:SetWordWrap(false) end
    Clock(b, time)
    local count = over:CreateFontString(nil, "OVERLAY")
    count:SetFont(NUMBER_FONT, math.max(7, g.fsize), "OUTLINE")
    count:SetPoint("BOTTOMRIGHT", box, "BOTTOMRIGHT", -1, 1)
    b:SetApplicationCount(count, {})
end

---------------------------------------------------------------------------
-- The container of one layer
---------------------------------------------------------------------------
local function Order(st)
    local m, d = AuraContainerSortMethod, AuraContainerSortDirection
    if st.style ~= "bars" then return m.Default, d.Normal end
    local how = Setting("buffs.sort", "time")
    if how == "name" then return m.NameOnly, d.Normal end
    if how == "time" then return m.ExpirationOnly, d.Reverse end   -- (permanent first, then the most time left)
    return m.Default, d.Normal
end
local function Filter(st, unit) return W.FrameFilter(W.AuraFilter(st.l, st.ctx and st.ctx.parentType), unit, st.ctx and st.ctx.parentType) end
-- (yours and everyone else's in two groups, so yours can be marked; a list of only yours has no others)
local function Whose(filter, key, n)
    if key == "all" then return filter, n end
    local bare, mine = filter:gsub("|PLAYER", "")
    if key == "own" then return bare .. "|PLAYER", n end
    return bare .. "|!PLAYER", mine > 0 and 0 or n
end

local function Build(st, unit)
    local g = st.grids and st.grids[st.key]
    if not g then return nil end
    if C_AddOns and C_AddOns.LoadAddOn then pcall(C_AddOns.LoadAddOn, "Blizzard_AuraContainer") end
    local f = CreateFrame("Frame", nil, st.lf)
    f:SetPoint("TOPLEFT", st.lf, "TOPLEFT", -1, 1)
    f:SetPoint("BOTTOMRIGHT", st.lf, "BOTTOMRIGHT", 1, -1)
    f:SetFrameLevel(st.lf:GetFrameLevel() + 20)
    if f.SetClipsChildren then f:SetClipsChildren(true) end   -- (one too many never hangs out of the list)
    local s = { frame = f, unit = unit, groups = {}, most = g.n }
    local ok, c = pcall(CreateFrame, "AuraContainer", nil, f, "CustomAuraContainerTemplate")
    if not ok or not c then f:Hide() return nil, c end
    s.box = c
    local good, err = pcall(function()
        c:SetPoint("TOPLEFT", f, "TOPLEFT", 1, -1)
        c:SetSize(1, 1)
        -- the design's background, as large as what is listed (it hangs on the container before that has any group)
        if type(st.l.svg) == "string" and st.l.svg ~= "" then
            local okB, back = pcall(CreateFrame, "Frame", nil, f, "DisableUntrustedLayoutScriptsTemplate")
            if okB and back then
                back:SetPoint("TOPLEFT", c, "TOPLEFT", 1, -1)   -- (empty, the container is one point large)
                back:SetPoint("BOTTOMRIGHT", c, "BOTTOMRIGHT")
                back:SetFrameLevel(f:GetFrameLevel())
                local art = S.Render.MakeVector(back, st.layout, st.l.svg, "BACKGROUND")
                if art then art:SetAllPoints(back) end
                s.back = back
            end
        end
        c:SetFrameLevel(f:GetFrameLevel() + 1)
        local axis, dir = AnchorUtil.FlowLayoutAxis, AnchorUtil.FlowDirection
        local bars = st.style == "bars"
        c:SetFlowLayoutAnchorPoint("TOPLEFT")
        c:SetFlowLayoutGrowthDirection(dir.Right, dir.Down)
        c:SetFlowLayoutAxis(bars and axis.Vertical or axis.Horizontal)
        c:SetFlowLayoutMaximumLineSize((bars and g.perCol or g.n) * ((bars and g.rowH or g.colW) + g.gap) + 0.5)   -- (with the gap after the last one: else a full line can wrap early)
        local place = { elementWidth = g.colW, elementHeight = g.rowH, elementSpacing = g.gap,
            lineSpacing = g.colGap, groupSpacing = 0, groupLineSpacing = g.colGap }
        local dress = bars and DressBar or DressIcon
        local cancel = unit == "player" and not g.harmful
        local function dresser(own, weapon)
            return function(b)
                -- (an error in here would cost the whole list its buttons)
                local fine, why = pcall(dress, b, st, g, own, weapon)
                if not fine then s.err = s.err or why end
                if cancel and not weapon then pcall(b.SetCancelAuraButtons, b, "RightButtonUp")
                else pcall(b.SetMouseClickEnabled, b, false) end
            end
        end
        local sort, way = Order(st)
        local function group(key, own)
            s.groups[#s.groups + 1] = key
            local whose, most = Whose(Filter(st, unit), key, g.n)
            c:AddAuraGroup(key, whose, { maxFrameCount = most, sortMethod = sort, sortDirection = way,
                initializeFrame = dresser(own), layout = place })
        end
        s.marks = not bars and unit ~= "player" and not g.harmful and Setting("auras.own", true) ~= false
        if s.marks then group("own", true) group("others", false) else group("all") end
        if cancel and AuraContainerItemEnchantmentSlot then
            local after = CustomAuraContainerItemEnchantmentPlacement
            c:SetItemEnchantmentLayout({ placement = after and after.AfterAuraGroups, elementWidth = g.colW, elementHeight = g.rowH,
                elementSpacing = g.gap, lineSpacing = g.colGap, groupSpacing = 0, groupLineSpacing = g.colGap })
            for _, slot in ipairs({ "MainHand", "OffHand", "Ranged" }) do
                local id = AuraContainerItemEnchantmentSlot[slot]
                if id then pcall(c.AddItemEnchantment, c, id, { hidePermanent = true, initializeFrame = dresser(false, true) }) end
            end
        end
        s.filter, s.sort, s.way = Filter(st, unit), sort, way
        c:SetUnit(unit)
        c:UpdateAllAuras()
    end)
    if not good then f:Hide() return nil, err end
    if s.err then S.Warn("auraseal", "The look of buffs and debuffs in instances is incomplete: " .. tostring(s.err)) end
    return s
end

-- Settings and units that changed since
local function Follow(st, s, unit)
    local c = s.box
    if s.unit ~= unit then   -- (told of another unit, the game still shows the old one's until it is asked to read)
        s.unit = unit
        pcall(c.SetUnit, c, unit)
        pcall(c.UpdateAllAuras, c)
    end
    local filter = Filter(st, unit)
    if s.filter ~= filter then
        s.filter = filter
        for _, key in ipairs(s.groups) do
            local whose, most = Whose(filter, key, s.most)
            pcall(c.SetAuraGroupFilterString, c, key, whose)
            pcall(c.SetAuraGroupMaxFrameCount, c, key, most)
        end
    end
    local sort, way = Order(st)
    if s.sort ~= sort or s.way ~= way then
        s.sort, s.way = sort, way
        for _, key in ipairs(s.groups) do pcall(c.SetAuraGroupSortMethod, c, key, sort, way) end
    end
    if s.back then s.back:SetAlpha(W.AuraBackHow(st.l) == "grow" and 1 or 0) end
end

local function Locked(f) return InCombatLockdown() and f.IsProtected and f:IsProtected() end
local function Off(st)
    st.sealed = false
    for key, s in pairs(st.seals or {}) do
        if s.on then
            s.on = false
            s.frame:SetAlpha(0)
            if not Locked(s.frame) then s.frame:Hide()
            else
                S.AfterCombat(function() if not s.on then s.frame:Hide() end end)
            end
        end
    end
end
local function On(st, unit)
    st.seals = st.seals or {}
    local s = st.seals[st.key]
    if s and not s.on and not s.frame:IsShown() and Locked(s.frame) then s = nil end   -- (can't be shown now: a new one can)
    if not s then
        local err
        s, err = Build(st, unit)
        if not s then
            if err then
                Seal.dead = true
                S.Warn("auraseal", "Buffs and debuffs can't be shown in dungeon and raid fights: " .. tostring(err))
            end
            return
        end
        st.seals[st.key] = s
    end
    for key, other in pairs(st.seals) do
        if other ~= s and other.on then other.on = false other.frame:SetAlpha(0) if not Locked(other.frame) then other.frame:Hide() end end
    end
    if not s.on then
        s.on = true
        if not s.frame:IsShown() then s.frame:Show() end
        s.frame:SetAlpha(1)
    end
    Follow(st, s, unit)
    st.sealed = true
end

-- New ones are made one per frame, so that entering a raid never stalls the game.
local queue, waiting = {}, {}
local worker = CreateFrame("Frame")
worker:Hide()
function Seal.Work(many)
    for _ = 1, many or 1 do
        local st = table.remove(queue, 1)
        if not st then worker:Hide() return end
        local unit = waiting[st]
        waiting[st] = nil
        if Seal.Wanted() then
            On(st, unit)
        end
    end
end
worker:SetScript("OnUpdate", function() Seal.Work(1) end)

-- Is this layer shown by the game's own buttons now? Called by each update of a list; makes and switches them.
function W.Sealed(st, unit)
    if not Seal.Wanted() then
        if st.sealed then Off(st) end
        return false
    end
    local s = st.seals and st.seals[st.key]
    if s and (s.on or s.frame:IsShown() or not Locked(s.frame)) then
        On(st, unit)
        return st.sealed == true
    end
    if not waiting[st] and (not st.lf.IsVisible or st.lf:IsVisible()) then
        waiting[st] = unit
        queue[#queue + 1] = st
        worker:Show()
    end
    return false
end

-- Another unit behind the same name: read it again. (And a buff renewed by a new one of its kind can leave a dead
-- button behind, so the player's own are read again now and then.)
local function Again(match)
    for _, st in ipairs(W.auraStates) do
        local s = st.sealed and st.seals[st.key]
        if s and s.on and match(s.unit) then pcall(s.box.UpdateAllAuras, s.box) end
    end
end
local EVENTS = {
    PLAYER_TARGET_CHANGED = function(u) return u:find("target", 1, true) ~= nil end,
    PLAYER_FOCUS_CHANGED = function(u) return u:find("focus", 1, true) ~= nil end,
    UNIT_TARGET = function(u) return u:find("target", 1, true) ~= nil and u ~= "target" end,
    UNIT_PET = function(u) return u:find("pet", 1, true) ~= nil end,
    GROUP_ROSTER_UPDATE = function(u) return u:find("^party") ~= nil or u:find("^raid") ~= nil end,
    INSTANCE_ENCOUNTER_ENGAGE_UNIT = function(u) return u:find("^boss") ~= nil end,
    ARENA_OPPONENT_UPDATE = function(u) return u:find("^arena") ~= nil end,
    PLAYER_ENTERING_WORLD = function() return true end,
}
local ev = CreateFrame("Frame")
for e in pairs(EVENTS) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e) if EVENTS[e] then Again(EVENTS[e]) end end)
local since = 0
ev:SetScript("OnUpdate", function(_, dt)
    since = since + (dt or 0)
    if since < 2 then return end
    since = 0
    Again(function(u) return u == "player" end)
end)
