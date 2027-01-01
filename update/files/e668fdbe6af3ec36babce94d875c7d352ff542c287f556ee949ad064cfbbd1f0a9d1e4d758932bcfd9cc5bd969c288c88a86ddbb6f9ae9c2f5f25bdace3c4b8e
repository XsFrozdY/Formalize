-- Formalize: layer kind "aura": the unit's buffs (filter HELPFUL) or debuffs (HARMFUL).
local S = Formalize
local W = S.Widgets
local FONT, IsSecret, NUMBER_FONT, Setting, Vector = W.FONT, W.IsSecret, W.NUMBER_FONT, W.Setting, W.Vector

-- The aura filter of a layer. Exports from before 0.4.0 have none: a layer in a
-- "Debuff Bar" parent, or whose name says "debuff", shows debuffs.
function W.AuraFilter(l, parentType)
    local f = type(l.filter) == "string" and l.filter:upper() or nil
    if f == "HELPFUL" or f == "HARMFUL" then return f end
    local name = tostring(l.name or l.id or ""):lower()
    if tostring(parentType or ""):lower() == "debuff bar" or name:find("debuff", 1, true) then return "HARMFUL" end
    return "HELPFUL"
end

-- Buffs on unit frames (U1 5.3): the target (and focus, bosses, arena) shows all its auras;
-- player, party and raid frames show your own buffs and the debuffs you can remove. Buff and
-- Debuff Bar Widgets are not touched (they show everything). Setting auras.mine (on).
if S.Config then
    S.Config.Define("auras.mine", { kind = "bool", default = true, label = "Player / party / raid frames: only your buffs and debuffs you can remove", section = "unitframes", combat = true })
end
if S.Config then
    S.Config.Define("auras.own", { kind = "bool", default = true, label = "Mark the buffs you cast on others", section = "unitframes", combat = true })
end
W.secureAuras = setmetatable({}, { __mode = "k" })   -- secure cancel button -> { unit, filter, parentType }
function W.FrameFilter(filter, unit, parentType)
    local pt = tostring(parentType or ""):lower()
    if pt:find("buff bar", 1, true) then return filter end
    if S.Config and S.Config.Get("auras.mine") == false then return filter end
    local u = tostring(unit or "")
    if u == "player" or u:match("^party%d") or u:match("^raid%d") then
        return filter == "HARMFUL" and "HARMFUL|RAID" or "HELPFUL|PLAYER"
    end
    return filter
end
local function RefreshSecureAuras()
    if InCombatLockdown and InCombatLockdown() then return false end
    for b, d in pairs(W.secureAuras) do pcall(b.SetAttribute, b, "filter", W.FrameFilter(d[2], d[1], d[3])) end
    return true
end
W.RefreshSecureAuras = RefreshSecureAuras
if S.Config and S.Config.OnChange then
    S.Config.OnChange("auras.mine", function()
        if not RefreshSecureAuras() and S.Extras and S.Extras.OutOfCombat then S.Extras.OutOfCombat(RefreshSecureAuras) end
    end)
end

-- name, icon, count, dispelType, duration, expirationTime, auraInstanceID of aura i, or nil.
function W.AuraAt(unit, i, filter)
    if C_UnitAuras and C_UnitAuras.GetAuraDataByIndex then
        local ok, d = pcall(C_UnitAuras.GetAuraDataByIndex, unit, i, filter)
        if ok then
            if type(d) ~= "table" then return nil end
            return d.name, d.icon, d.applications, d.dispelName, d.duration, d.expirationTime, d.auraInstanceID, d
        end
    end
    if UnitAura then
        local name, icon, count, dtype, duration, expires = UnitAura(unit, i, filter)
        return name, icon, count, dtype, duration, expires
    end
    local fn = tostring(filter):find("HARMFUL", 1, true) and UnitDebuff or UnitBuff
    if fn then
        local rest = tostring(filter):gsub("HELPFUL", ""):gsub("HARMFUL", ""):gsub("^|", "")
        local name, icon, count, dtype, duration, expires = fn(unit, i, rest ~= "" and rest or nil)
        return name, icon, count, dtype, duration, expires
    end
    return nil
end

-- Weapon enhancements (poisons, oils, stones, shaman imbues) on the player: they aren't auras,
-- so they're read from the weapon slots and shown after the buffs as half-dark purple buffs.
-- { { slot = 16|17, name, icon, count, expires, duration, weapon = true }, ... }
local weaponMax = {}   -- the longest time seen per slot: the bar's full length
-- WoW Forever tells every enhancement of a weapon (a shaman's imbue and an oil can be on one), the older question
-- knows one per hand.
local function WeaponLists()
    local WS = Enum and Enum.WeaponSlot
    if not (WS and C_Item and C_Item.GetWeaponEnchantInfo) then return nil end
    local out, now = {}, (GetTime and GetTime()) or 0
    for _, hand in ipairs({ { "MainHand", 16, "Main hand" }, { "OffHand", 17, "Off hand" }, { "Ranged", 18, "Ranged" } }) do
        local ok, list = false, nil
        if WS[hand[1]] ~= nil then ok, list = pcall(C_Item.GetWeaponEnchantInfo, WS[hand[1]]) end
        if ok and not IsSecret(list) and type(list) == "table" then
            local link = GetInventoryItemLink and GetInventoryItemLink("player", hand[2])
            local name = link and GetItemInfo and select(1, GetItemInfo(link)) or hand[3]
            for _, e in ipairs(list) do
                local ms, icon = e.timeLeft, e.enchantIconID
                if not IsSecret(e.hasEnchant) and e.hasEnchant and not IsSecret(ms) and (tonumber(ms) or 0) > 0 then
                    local left = ms / 1000
                    local key = hand[2] .. ":" .. (IsSecret(e.enchantID) and "?" or tostring(e.enchantID))
                    if left > (weaponMax[key] or 0) then weaponMax[key] = left end
                    if IsSecret(icon) or not tonumber(icon) or icon == 0 then icon = GetInventoryItemTexture and GetInventoryItemTexture("player", hand[2]) end
                    out[#out + 1] = { slot = hand[2], weapon = true, name = tostring(name), count = not IsSecret(e.charges) and tonumber(e.charges) or 0,
                        icon = icon, expires = now + left, duration = weaponMax[key], left = left }
                end
            end
        end
    end
    return out
end
function W.WeaponEnchants()
    local lists = WeaponLists()
    if lists then return lists end
    if type(GetWeaponEnchantInfo) ~= "function" then return {} end
    local ok, hasMain, mainMs, mainCharges, _, hasOff, offMs, offCharges = pcall(GetWeaponEnchantInfo)
    if not ok then return {} end
    local out, now = {}, (GetTime and GetTime()) or 0
    local function add(slot, has, ms, charges)
        if not has or IsSecret(has) or IsSecret(ms) then return end
        local left = (tonumber(ms) or 0) / 1000
        if left > (weaponMax[slot] or 0) then weaponMax[slot] = left end
        local link = GetInventoryItemLink and GetInventoryItemLink("player", slot)
        local name = link and GetItemInfo and select(1, GetItemInfo(link)) or (slot == 16 and "Main hand" or "Off hand")
        out[#out + 1] = { slot = slot, weapon = true, name = tostring(name), count = tonumber(charges) or 0,
            icon = GetInventoryItemTexture and GetInventoryItemTexture("player", slot),
            expires = left > 0 and now + left or nil, duration = left > 0 and weaponMax[slot] or nil, left = left > 0 and left or nil }
    end
    add(16, hasMain, mainMs, mainCharges)
    add(17, hasOff, offMs, offCharges)
    return out
end
W.WEAPON_RGB = { 0.55, 0.25, 0.85 }

-- The colour of a debuff whose type the game keeps secret: the game picks it from ours. nil = it can't.
local typeCurves = {}
local TYPE_IDS = { [0] = false, [1] = "Magic", [2] = "Curse", [3] = "Disease", [4] = "Poison" }
function W.SecretDebuffRGB(u, auraID)
    local ask = C_UnitAuras and C_UnitAuras.GetAuraDispelTypeColor
    if not (ask and type(auraID) ~= "nil" and C_CurveUtil and C_CurveUtil.CreateColorCurve and CreateColor) then return nil end
    local pal = S.Palette.Name()
    local c = typeCurves[pal]
    if c == nil then
        local ok, made = pcall(C_CurveUtil.CreateColorCurve)
        c = ok and made or false
        if c then
            if c.SetType and Enum and Enum.LuaCurveType and Enum.LuaCurveType.Step then pcall(c.SetType, c, Enum.LuaCurveType.Step) end
            for id = 0, 4 do
                local r, g, b = S.Palette.Debuff(TYPE_IDS[id] or nil)
                c:AddPoint(id, CreateColor(r, g, b, 1))
            end
            local r, g, b = S.Palette.Debuff(nil)
            c:AddPoint(5, CreateColor(r, g, b, 1))
        end
        typeCurves[pal] = c
    end
    if not c then return nil end
    local ok, col = pcall(ask, u, auraID, c)
    if ok and type(col) == "table" and col.GetRGB then return col:GetRGB() end
end

-- Did the player (or the player's pet) put aura i on the unit?
function W.AuraMine(unit, i, filter)
    local yes
    if C_UnitAuras and C_UnitAuras.GetAuraDataByIndex then
        local ok, d = pcall(C_UnitAuras.GetAuraDataByIndex, unit, i, filter)
        if not ok or type(d) ~= "table" then return false end
        yes = d.sourceUnit   -- (isFromPlayerOrPlayerPet is true for every player's aura, not only yours)
        if (type(yes) == "nil" or IsSecret(yes)) and C_UnitAuras.IsAuraFilteredOutByInstanceID and d.auraInstanceID then
            local okF, out = pcall(C_UnitAuras.IsAuraFilteredOutByInstanceID, unit, d.auraInstanceID, filter .. "|PLAYER")
            if okF and not IsSecret(out) then return out == false end
        end
    else
        local fn = UnitAura
        local ok, _, _, _, _, _, _, source = pcall(fn or function() end, unit, i, filter)
        yes = ok and source or nil
    end
    if type(yes) == "nil" or IsSecret(yes) then return false end
    return yes == "player" or yes == "pet" or yes == "vehicle"
end

function W.FormatTime(left)
    if left >= 3600 then return string.format("%dh", math.floor(left / 3600 + 0.5)) end
    if left >= 60 then return string.format("%dm", math.floor(left / 60 + 0.5)) end
    if left >= 10 then return string.format("%d", math.floor(left + 0.5)) end
    return string.format("%.1f", left)
end

-- Icons style (0.4.0): icons in a row inside `host` (a frame covering the layer).
local function BuildAuraIcons(lf, host, layout, l, unit, preview, ctx)
    local filter = W.AuraFilter(l, ctx and ctx.parentType)
    local w, h = lf:GetWidth(), lf:GetHeight()
    local gap = math.max(1, math.floor(h * 0.08 + 0.5))
    local fits = math.max(1, math.floor((w + gap) / (h + gap)))
    local n = math.floor(tonumber(l.count) or fits)
    if n > fits then n = fits end
    if n < 1 then n = 1 elseif n > 40 then n = 40 end
    lf.FormalizeAuraFilter = filter
    local st = lf.FormalizeAura
    W.AuraGrid(st, { n = n, perCol = n, rowH = h, colW = h, gap = gap, colGap = gap, harmful = filter == "HARMFUL" })   -- (AuraSeal)
    local parentType = ctx and ctx.parentType
    local function Query(u) return W.FrameFilter(filter, u or unit, parentType) end
    local cancel = unit == "player" and filter == "HELPFUL"
    local marks = unit ~= "player" and filter == "HELPFUL"
    local icons = {}
    for i = 1, n do
        local b
        if cancel and not preview then
            local ok, made = pcall(CreateFrame, "Button", nil, host, "SecureActionButtonTemplate")
            if ok and made then
                b = made
                b:SetAttribute("type2", "cancelaura")
                b:SetAttribute("unit", "player")
                b:SetAttribute("index", i)
                b:SetAttribute("filter", Query())
                W.secureAuras[b] = { unit, filter, parentType }
                -- acts once, on release, whatever ActionButtonUseKeyDown says (ActionBars.SetupClicks)
                if not (S.ActionBars and S.ActionBars.SetupClicks
                    and S.ActionBars.SetupClicks(b, "mouse", nil, { "RightButton" })) then
                    b:RegisterForClicks("RightButtonUp")
                end
                b.FormalizeSecure = true
            end
        end
        b = b or CreateFrame("Button", nil, host)
        b:SetSize(h, h)
        b:SetPoint("TOPLEFT", host, "TOPLEFT", (i - 1) * (h + gap), 0)
        -- everything visible sits in a plain holder, so empty icons can be hidden in combat
        local holder = CreateFrame("Frame", nil, b)
        holder:SetAllPoints(b)
        local border = holder:CreateTexture(nil, "BACKGROUND")
        border:SetAllPoints(holder)
        border:SetColorTexture(0, 0, 0, 0.8)
        local inset = math.max(1, math.floor(h / 20 + 0.5))
        local tex = holder:CreateTexture(nil, "ARTWORK")
        tex:SetPoint("TOPLEFT", holder, "TOPLEFT", inset, -inset)
        tex:SetPoint("BOTTOMRIGHT", holder, "BOTTOMRIGHT", -inset, inset)
        if tex.SetTexCoord then tex:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
        local cd
        local okC, made = pcall(CreateFrame, "Cooldown", nil, holder, "CooldownFrameTemplate")
        if okC and made then
            cd = made
            cd:SetAllPoints(tex)
            if cd.SetReverse then cd:SetReverse(true) end
            if cd.SetHideCountdownNumbers then cd:SetHideCountdownNumbers(true) end
            if cd.SetDrawEdge then cd:SetDrawEdge(false) end
        end
        local over = CreateFrame("Frame", nil, holder)
        over:SetAllPoints(holder)
        over:SetFrameLevel(holder:GetFrameLevel() + 3)
        local fsize = math.max(7, math.floor(h * 0.32 + 0.5))
        local count = over:CreateFontString(nil, "OVERLAY")
        count:SetFont(NUMBER_FONT, fsize + 1, "OUTLINE")
        count:SetPoint("TOPRIGHT", holder, "TOPRIGHT", -inset, -inset)
        local time = over:CreateFontString(nil, "OVERLAY")
        time:SetFont(NUMBER_FONT, fsize, "OUTLINE")
        time:SetPoint("BOTTOM", holder, "BOTTOM", 0, inset)
        if preview then
            tex:SetColorTexture(0.3, 0.3, 0.35, 0.8)
        else
            holder:Hide()
            if not b.FormalizeSecure then b:Hide() end
        end
        icons[i] = { button = b, holder = holder, border = border, tex = tex, cd = cd, count = count, time = time, index = i }
        b:SetScript("OnEnter", function(self)
            local ic = icons[i]
            if not GameTooltip or not ic.has then return end
            S.TooltipPos.Own(GameTooltip, self, "ANCHOR_BOTTOMLEFT")
            if ic.weapon then
                if pcall(GameTooltip.SetInventoryItem, GameTooltip, "player", ic.weapon.slot) then GameTooltip:Show() end
                return
            end
            local ok = pcall(GameTooltip.SetUnitAura, GameTooltip, ic.unit, i, Query(ic.unit))
            if not ok and ic.auraID and GameTooltip.SetUnitBuffByAuraInstanceID then
                ok = pcall(filter == "HARMFUL" and GameTooltip.SetUnitDebuffByAuraInstanceID or GameTooltip.SetUnitBuffByAuraInstanceID,
                    GameTooltip, ic.unit, ic.auraID)
            end
            if ok then GameTooltip:Show() else GameTooltip:Hide() end
        end)
        b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    end
    lf.FormalizeAuraIcons = icons
    if preview then return end

    local function setIcon(ic, u, name, icon, cnt, dtype, duration, expires, auraID)
        ic.unit, ic.auraID = u, auraID
        if type(name) == "nil" then
            ic.has = false
            ic.holder:Hide()
            -- (secure cancel buttons always stay shown: showing them again in combat is not allowed,
            -- and an empty one does nothing when clicked)
            if not ic.button.FormalizeSecure then ic.button:Hide() end
            return
        end
        ic.has = true
        ic.tex:SetTexture(icon)
        if IsSecret(cnt) then
            local shown = false
            if auraID and C_UnitAuras and C_UnitAuras.GetAuraApplicationDisplayCount then
                local ok, s = pcall(C_UnitAuras.GetAuraApplicationDisplayCount, u, auraID, 2, 999)
                shown = ok and pcall(ic.count.SetText, ic.count, s)
            end
            if not shown then ic.count:SetText("") end
        else
            cnt = tonumber(cnt) or 0
            ic.count:SetText(cnt > 1 and tostring(cnt) or "")
        end
        if filter == "HARMFUL" then
            local r, g, b
            if IsSecret(dtype) then r, g, b = W.SecretDebuffRGB(u, auraID) end
            if type(r) == "nil" then r, g, b = S.Palette.Debuff(not IsSecret(dtype) and dtype or nil) end
            ic.border:SetColorTexture(r, g, b, 1)
        else
            ic.border:SetColorTexture(0, 0, 0, 0.8)
        end
        local clock = (IsSecret(duration) or IsSecret(expires)) and S.Bindings.AuraClock(u, auraID) or nil
        if not IsSecret(duration) and not IsSecret(expires) and tonumber(duration) and duration > 0 and tonumber(expires) then
            ic.expires = expires
            if ic.cd then pcall(ic.cd.SetCooldown, ic.cd, expires - duration, duration) end
        elseif clock then   -- (times only the game may read: it turns the swipe and writes the time)
            ic.expires = nil
            if ic.cd and ic.cd.SetCooldownFromDurationObject then pcall(ic.cd.SetCooldownFromDurationObject, ic.cd, clock) end
        else
            ic.expires = nil
            if ic.cd then
                if ic.cd.Clear then pcall(ic.cd.Clear, ic.cd) else pcall(ic.cd.SetCooldown, ic.cd, 0, 0) end
            end
        end
        if S.Bindings.ClockText(ic.time, clock) then
            -- (the game writes it)
        elseif ic.expires then
            local left = ic.expires - GetTime()
            ic.time:SetText(left > 0 and W.FormatTime(left) or "")
        else
            ic.time:SetText("")
        end
        -- a weapon enhancement: purple border, the lower half darkened purple
        if ic.weapon then
            local c = W.WEAPON_RGB
            ic.border:SetColorTexture(c[1], c[2], c[3], 1)
            if not ic.shade then
                ic.shade = ic.holder:CreateTexture(nil, "OVERLAY")
                ic.shade:SetPoint("BOTTOMLEFT", ic.tex, "BOTTOMLEFT")
                ic.shade:SetPoint("BOTTOMRIGHT", ic.tex, "BOTTOMRIGHT")
                ic.shade:SetPoint("TOP", ic.tex, "CENTER")
            end
            ic.shade:SetColorTexture(0.2, 0.05, 0.35, 0.6)
            ic.shade:Show()
        elseif ic.shade then
            ic.shade:Hide()
        end
        -- one you cast on somebody else: a ring in the UI's accent lies over it, with a glow inside
        local mine = marks and Setting("auras.own", true) ~= false and W.AuraMine(u, ic.index, Query(u))
        if mine and not ic.own then
            local o = CreateFrame("Frame", nil, ic.holder)
            o:SetPoint("TOPLEFT", ic.holder, "TOPLEFT", -1, 1)
            o:SetPoint("BOTTOMRIGHT", ic.holder, "BOTTOMRIGHT", 1, -1)
            o:SetFrameLevel(ic.holder:GetFrameLevel() + 2)   -- (over the icon, under its numbers)
            ic.own, o.sides = o, {}
            local thick = math.max(2, math.floor(h / 9 + 0.5))
            for s, p in ipairs({ { "TOPLEFT", "TOPRIGHT" }, { "BOTTOMLEFT", "BOTTOMRIGHT" }, { "TOPLEFT", "BOTTOMLEFT" }, { "TOPRIGHT", "BOTTOMRIGHT" } }) do
                local t = o:CreateTexture(nil, "OVERLAY")
                t:SetPoint(p[1], o, p[1])
                t:SetPoint(p[2], o, p[2])
                if s < 3 then t:SetHeight(thick) else t:SetWidth(thick) end
                o.sides[s] = t
            end
            o.glow = o:CreateTexture(nil, "ARTWORK")
            o.glow:SetAllPoints(o)
        end
        if mine then
            local r, g, b = S.Render.KitAccent(S.Render.Kit(layout))
            if S.Style and S.Style.Color then r, g, b = S.Style.Color(S.Render.Kit(layout), "accent") end
            for _, t in ipairs(ic.own.sides) do t:SetColorTexture(r, g, b, 1) end
            ic.own.glow:SetColorTexture(r, g, b, 0.18)
        end
        ic.mine = mine
        if ic.own then ic.own:SetShown(mine) end
        ic.holder:Show()
        if not ic.button.FormalizeSecure then ic.button:Show() end
    end

    S.Bindings.Register({ name = l.name, unit = unit, units = { [unit] = true }, frame = host, poll = "fast",
        events = { UNIT_AURA = true, PLAYER_ENTERING_WORLD = true, WEAPON_ENCHANT_CHANGED = true, WEAPON_SLOT_CHANGED = true },
        clear = function() for _, ic in ipairs(icons) do setIcon(ic, unit, nil) end end,
        update = function(wg)
            if st and W.Sealed(st, wg.unit) then   -- (the game shows them: AuraSeal)
                for _, ic in ipairs(icons) do if ic.has ~= false then ic.weapon = nil setIcon(ic, wg.unit, nil) end end
                W.AuraBackground(lf)
                return
            end
            local weapons = (filter == "HELPFUL" and wg.unit == "player") and W.WeaponEnchants() or {}
            local k, used = 1, 0
            while k <= #icons do
                local name, icon, cnt, dtype, duration, expires, auraID = W.AuraAt(wg.unit, k, Query(wg.unit))
                if type(name) == "nil" then break end
                icons[k].weapon = nil
                setIcon(icons[k], wg.unit, name, icon, cnt, dtype, duration, expires, auraID)
                k = k + 1
            end
            for j = k, #icons do
                local e = weapons[j - k + 1]
                local ic = icons[j]
                if e then
                    ic.weapon = e
                    setIcon(ic, wg.unit, e.name, e.icon, e.count, nil, e.duration, e.expires)
                else
                    ic.weapon = nil
                    setIcon(ic, wg.unit, nil)
                end
            end
            local listed = math.min(#icons, k - 1 + #weapons)
            W.AuraBackground(lf, listed > 0 and listed * (h + gap) - gap or 0, h)
        end })
end

---------------------------------------------------------------------------
-- aura, bars style (Elkano's Buff Bars style, the default): one row per aura from top to
-- bottom: the icon on the left (square, row height, stacks on it), then the parent's
-- cloned `aura.time` template bar (or a kit `row` with an accent fill) filling with the time
-- left, the aura name on the left and the time on the right of the bar, never on it. The background stays
-- transparent; each row shows the kit `row` faintly. Debuff rows are coloured by type.
-- Right-click cancels a player buff (secure "cancelaura" button over the row). Sorted by the
-- setting buffs.sort (time / name / added). The secure buttons can't change in combat: entering
-- combat sets them back to the game's order, and in combat each row shows the aura its button
-- cancels, so a right-click always cancels the buff under the mouse.
-- The setting buffs.style (once the player picks it) or the layer's `style` picks bars / icons.
-- buffs.columns: one or two columns (left first, top to bottom). More auras than fit: the mouse
-- wheel scrolls (out of combat; the secure buttons can't change in it).
-- buffs.background: behind the list, growing and shrinking with it, behind each one, or none. Never an empty
-- box: with nothing listed nothing shows. "design" = what the UI chose (the layer's `back`).
---------------------------------------------------------------------------

local AURA_SORTS = {
    -- permanent auras first, then the most time left (the next to run out at the bottom)
    time = function(a, b)
        local ra, rb = a.left or math.huge, b.left or math.huge
        if ra ~= rb then return ra > rb end
        return a.index < b.index
    end,
    name = function(a, b)
        if a.name ~= b.name then return tostring(a.name) < tostring(b.name) end
        return a.index < b.index
    end,
}

-- Where a list's background goes: "grow" (with what is listed), "each" (behind every one) or "none".
function W.AuraBackHow(l)
    local how = Setting("buffs.background", "design")
    if how == "design" then how = type(l) == "table" and type(l.back) == "string" and l.back or "grow" end
    if how == "each" or how == "none" then return how end
    return "grow"
end
-- The design's background behind a list, as large as what is listed (w, h). Nothing listed: no background.
function W.AuraBackground(lf, w, h)
    local back = lf.FormalizeAuraBack
    if not back then return end
    if W.AuraBackHow(lf.FormalizeAura and lf.FormalizeAura.l) ~= "grow" or (w or 0) <= 0 or (h or 0) <= 0 then back:Hide() return end
    back:Show()
    back:ClearAllPoints()
    back:SetPoint("TOPLEFT", lf, "TOPLEFT", 0, 0)
    back:SetPoint("BOTTOMRIGHT", lf, "TOPLEFT", w, -h)
end

-- Where a layer's list stands and how large its parts are (per look: st.key), for the game's own buttons (AuraSeal.lua).
function W.AuraGrid(st, grid)
    if not st then return end
    st.grids = st.grids or {}
    st.grids[st.building or st.key or ""] = grid
end
function W.Sealed() return false end   -- (AuraSeal.lua)

W.auraStates = {}   -- every aura layer: { lf, l, hosts = { bars = frame, icons = frame }, style, ... }

local function BuildAuraBars(lf, host, layout, l, unit, preview, ctx, st)
    local Rr = S.Render
    local filter = W.AuraFilter(l, ctx and ctx.parentType)
    local tl = Rr.FindTemplate(ctx and ctx.parentDef, "aura.time")
    local kit = Rr.Kit(layout)
    local w, h = lf:GetWidth(), lf:GetHeight()
    local rowH = math.floor(tonumber(tl and tl.h) or 20)
    if rowH < 8 then rowH = 8 end
    if rowH > h then rowH = math.max(1, math.floor(h)) end
    local gap = math.max(1, math.floor(rowH * 0.15 + 0.5))
    local fits = math.max(1, math.floor((h + gap) / (rowH + gap)))
    local cols = st and st.cols or 1
    local colGap = cols > 1 and 6 or 0
    local colW = (w - colGap) / cols
    if cols < 2 then colW = w end
    local n = math.floor(tonumber(l.count) or fits)
    if cols > 1 then n = fits * cols end
    if n > fits * cols then n = fits * cols end
    if n < 1 then n = 1 elseif n > 40 then n = 40 end
    local perCol = math.ceil(n / cols)
    local cancel = unit == "player" and filter == "HELPFUL" and not preview
    local fsize = math.max(8, math.min(14, math.floor(rowH * 0.55 + 0.5)))
    local barX, barW, nameX, nameW, timeW = Rr.RowLane(colW, rowH, tl, l, fsize)
    local tr, tg, tb = Rr.KitTextColor(kit)
    W.AuraGrid(st, { n = n, perCol = perCol, rowH = rowH, colW = colW, gap = gap, colGap = colGap, harmful = filter == "HARMFUL",
        tl = tl, fsize = fsize, barX = barX, barW = barW, nameX = nameX, nameW = nameW, timeW = timeW })   -- (AuraSeal)
    local rows = {}
    for i = 1, n do
        local b
        if cancel then
            local ok, made = pcall(CreateFrame, "Button", nil, host, "SecureActionButtonTemplate")
            if ok and made then
                b = made
                b:SetAttribute("type2", "cancelaura")
                b:SetAttribute("unit", "player")
                b:SetAttribute("index", i)
                b:SetAttribute("filter", "HELPFUL")
                -- acts once, on release, whatever ActionButtonUseKeyDown says (ActionBars.SetupClicks)
                if not (S.ActionBars and S.ActionBars.SetupClicks
                    and S.ActionBars.SetupClicks(b, "mouse", nil, { "RightButton" })) then
                    b:RegisterForClicks("RightButtonUp")
                end
                b.FormalizeSecure = true
            end
        end
        b = b or CreateFrame("Button", nil, host)
        b:SetSize(colW, rowH)
        b:SetPoint("TOPLEFT", host, "TOPLEFT", math.floor((i - 1) / perCol) * (colW + colGap), -((i - 1) % perCol) * (rowH + gap))
        local holder = CreateFrame("Frame", nil, b)
        holder:SetAllPoints(b)
        holder:SetSize(colW, rowH)
        local faint = Rr.KitPart(holder, "row", kit)
        if faint and faint.SetAlpha then faint:SetAlpha(W.AuraBackHow(l) == "each" and 0.6 or 0) end
        local iconBox = CreateFrame("Frame", nil, holder)
        iconBox:SetSize(rowH, rowH)
        iconBox:SetPoint("TOPLEFT", holder, "TOPLEFT", 0, 0)
        iconBox:SetFrameLevel(holder:GetFrameLevel() + 1)
        local border = iconBox:CreateTexture(nil, "BACKGROUND")
        border:SetAllPoints(iconBox)
        border:SetColorTexture(0, 0, 0, 0.8)
        local inset = math.max(1, math.floor(rowH / 20 + 0.5))
        local tex = iconBox:CreateTexture(nil, "ARTWORK")
        tex:SetPoint("TOPLEFT", iconBox, "TOPLEFT", inset, -inset)
        tex:SetPoint("BOTTOMRIGHT", iconBox, "BOTTOMRIGHT", -inset, inset)
        if tex.SetTexCoord then tex:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
        local bar
        if tl then
            bar = Rr.CloneBar(holder, layout, tl, barW, rowH, holder:GetFrameLevel() + 1)
        else
            bar = Rr.KitBar(holder, layout, kit, barW, rowH, holder:GetFrameLevel() + 1, 0)
        end
        bar.frame:SetPoint("TOPLEFT", holder, "TOPLEFT", barX, 0)
        local over = CreateFrame("Frame", nil, holder)
        over:SetAllPoints(holder)
        over:SetFrameLevel(bar.frame:GetFrameLevel() + 12)
        local name = over:CreateFontString(nil, "OVERLAY")
        Rr.KitFont(name, layout, kit, fsize, "OUTLINE", FONT)
        name:SetPoint("LEFT", holder, "LEFT", nameX, 0)
        name:SetWidth(math.max(1, nameW))
        name:SetJustifyH("LEFT")
        name:SetTextColor(tr, tg, tb, 1)
        if name.SetWordWrap then name:SetWordWrap(false) end
        local time = over:CreateFontString(nil, "OVERLAY")
        Rr.KitFont(time, layout, kit, fsize, "OUTLINE", NUMBER_FONT)
        time:SetPoint("RIGHT", holder, "RIGHT", 0, 0)
        time:SetWidth(math.max(1, timeW))
        if time.SetWordWrap then time:SetWordWrap(false) end
        time:SetJustifyH("RIGHT")
        time:SetTextColor(tr, tg, tb, 1)
        local count = over:CreateFontString(nil, "OVERLAY")
        count:SetFont(NUMBER_FONT, math.max(7, fsize), "OUTLINE")
        count:SetPoint("BOTTOMRIGHT", iconBox, "BOTTOMRIGHT", -1, 1)
        local row = { button = b, holder = holder, border = border, tex = tex, bar = bar, name = name, time = time,
            count = count, secure = b.FormalizeSecure == true, index = i, faint = faint }
        rows[i] = row
        if tl and S.FxPlay and not preview then row.fx = S.FxPlay.BuildRow(bar.frame, layout, tl, bar.widget, barW, rowH) end
        if preview then
            tex:SetColorTexture(0.3, 0.3, 0.35, 0.8)
            name:SetText(i == 1 and "Arcane Intellect" or "Aura " .. i)
            time:SetText(i == 1 and "28m" or "")
            Rr.SetClone(bar, 1 - (i - 1) / math.max(1, n))
        else
            holder:Hide()
            if not row.secure then b:Hide() end
        end
        b:SetScript("OnEnter", function(self)
            local e = row.entry
            if not GameTooltip or not e then return end
            S.TooltipPos.Own(GameTooltip, self, "ANCHOR_BOTTOMLEFT")
            if e.weapon then
                if pcall(GameTooltip.SetInventoryItem, GameTooltip, "player", e.slot) then GameTooltip:Show() end
                return
            end
            local ok = pcall(GameTooltip.SetUnitAura, GameTooltip, row.unit, e.index, filter)
            if not ok and e.auraID and GameTooltip.SetUnitBuffByAuraInstanceID then
                ok = pcall(filter == "HARMFUL" and GameTooltip.SetUnitDebuffByAuraInstanceID or GameTooltip.SetUnitBuffByAuraInstanceID,
                    GameTooltip, row.unit, e.auraID)
            end
            if ok then GameTooltip:Show() else GameTooltip:Hide() end
        end)
        b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    end
    lf.FormalizeAuraBars = rows
    if preview then return end

    local function tick(row, now)
        local e = row.entry
        if not e then return end
        if e.expires then
            local left = e.expires - now
            if left < 0 then left = 0 end
            row.frac = (tonumber(e.duration) or 0) > 0 and left / e.duration or 0
            S.Render.SetClone(row.bar, row.frac)
            row.time:SetText(left > 0 and W.FormatTime(left) or "")
        elseif e.clock then
            row.frac = 1
            local share = S.Bindings.ClockShare(e.clock, true)
            if type(share) ~= "nil" then S.Render.SetClone(row.bar, share, S.Bindings.ClockFn(e.clock, true)) end
        else
            row.frac = 1
            S.Render.SetClone(row.bar, 1)
            row.time:SetText("")
        end
    end

    local function setRow(row, u, e)
        row.unit = u
        row.entry = e
        if not e then
            row.holder:Hide()
            if not row.secure then row.button:Hide() end
            return
        end
        row.tex:SetTexture(e.icon)
        if not pcall(row.name.SetFormattedText, row.name, "%s", e.name) then row.name:SetText("") end
        local cnt = e.count
        if IsSecret(cnt) then
            local shown = false
            if e.auraID and C_UnitAuras and C_UnitAuras.GetAuraApplicationDisplayCount then
                local ok, s = pcall(C_UnitAuras.GetAuraApplicationDisplayCount, u, e.auraID, 2, 999)
                shown = ok and pcall(row.count.SetText, row.count, s)
            end
            if not shown then row.count:SetText("") end
        else
            cnt = tonumber(cnt) or 0
            row.count:SetText(cnt > 1 and tostring(cnt) or "")
        end
        if filter == "HARMFUL" then
            local c = { S.Palette.Debuff(not IsSecret(e.dtype) and e.dtype or nil) }
            row.border:SetColorTexture(c[1], c[2], c[3], 1)
            -- its own kind of damage in colour, a little darker than its skulls; one that only weakens: its type's
            local look = S.Damage and S.Damage.Look(e.kind, e.dtype) or "none"
            local d = S.Damage and S.Damage.RGB[look]
            local z = d and S.Damage.SHADE or 0.62
            if not S.Palette.IsNormal() or not d then d = c end
            if S.Palette.IsNormal() then S.Render.PaintClone(row.bar, layout, tl or {}, look, d[1] * z, d[2] * z, d[3] * z)
            else S.Render.PaintClone(row.bar, layout, {}, look .. S.Palette.Name(), d[1] * z, d[2] * z, d[3] * z) end
            if not IsSecret(e.dtype) then row.border:SetColorTexture(d[1], d[2], d[3], 1)
            else
                local r, g, b = W.SecretDebuffRGB(u, e.auraID)
                if type(r) ~= "nil" then row.border:SetColorTexture(r, g, b, 1) end
            end
        elseif e.weapon then
            -- a weapon enhancement: purple border, the bar darkened purple
            local c = W.WEAPON_RGB
            row.border:SetColorTexture(c[1], c[2], c[3], 1)
            S.Render.TintClone(row.bar, c[1] * 0.6, c[2] * 0.6, c[3] * 0.6, 0.9)
            row.wasWeapon = true
        elseif row.wasWeapon then
            row.wasWeapon = nil
            row.border:SetColorTexture(0, 0, 0, 0.8)
            S.Render.TintClone(row.bar, 1, 1, 1, 1)
        end
        if e.weapon then
            -- (its secure button cancels nothing: a weapon enhancement isn't an aura)
        elseif row.secure and not InCombatLockdown() and row.button:GetAttribute("index") ~= e.index then
            row.button:SetAttribute("index", e.index)
        end
        if not S.Bindings.ClockText(row.time, e.clock) and e.clock then row.time:SetText("") end
        tick(row, GetTime())
        row.holder:Show()
        if not row.secure then row.button:Show() end
    end

    local function collect(u)
        local list, now, sortable = {}, GetTime(), true
        for i = 1, 40 do
            local name, icon, cnt, dtype, duration, expires, auraID, data = W.AuraAt(u, i, filter)
            if type(name) == "nil" then break end
            local e = { index = i, name = name, icon = icon, count = cnt, dtype = dtype, auraID = auraID }
            if S.Damage and data then e.kind = S.Damage.Kind(u, data, filter == "HELPFUL") end
            if IsSecret(name) then sortable = false end
            if IsSecret(duration) or IsSecret(expires) then
                sortable = false
                e.clock = S.Bindings.AuraClock(u, auraID)
            elseif tonumber(duration) and duration > 0 and tonumber(expires) then
                e.duration, e.expires, e.left = duration, expires, expires - now
            end
            list[#list + 1] = e
        end
        local how = Setting("buffs.sort", "time")
        if sortable and AURA_SORTS[how] then
            table.sort(list, AURA_SORTS[how])
        end
        if filter == "HELPFUL" and u == "player" then
            for _, e in ipairs(W.WeaponEnchants()) do list[#list + 1] = e end
        end
        return list
    end

    local acc = 0
    -- what plays on a row: only what fits its aura (a poison's skulls on the poison's bar)
    local function plays(row)
        local e = row.entry
        if not e then return nil end
        return function(trigger)
            trigger = tostring(trigger)
            if trigger:sub(1, 3) == "dot" then return e.kind ~= nil and trigger == "dot" .. e.kind end
            if trigger == "hot" then return e.kind == "hot" end
            return true
        end
    end
    st.plays = plays
    host:SetScript("OnUpdate", function(_, elapsed)
        if S.FxPlay and S.Anim then
            local ms, calm = S.Anim.Now(), S.Motion and not S.Motion.Effects()
            for _, row in ipairs(rows) do
                if row.fx and (row.entry or row.played) then
                    row.played = row.entry ~= nil
                    pcall(S.FxPlay.StepRow, row.bar.frame, ms, row.frac or 1, not calm and plays(row) or nil)
                end
            end
        end
        acc = acc + (elapsed or 0)
        if acc < 0.05 then return end
        acc = 0
        local now = GetTime()
        for _, row in ipairs(rows) do
            if row.entry and (row.entry.expires or row.entry.clock) then tick(row, now) end
        end
    end)

    -- the wheel: more auras than rows
    local offset, listed = 0, 0
    local function wheel(_, delta)
        if cancel and InCombatLockdown() then return end
        offset = math.max(0, math.min(listed - #rows, offset - (delta or 0)))
        S.Bindings.Update(st.barsWidget)
    end
    host:EnableMouseWheel(true)
    host:SetScript("OnMouseWheel", wheel)
    st.wheel = wheel

    -- entering combat: the secure buttons go back to the game's order (row k = aura k)
    st.enterCombat = function()
        offset = 0
        if not cancel or InCombatLockdown() then return end
        for _, row in ipairs(rows) do
            if row.secure then row.button:SetAttribute("index", row.index) end
        end
    end
    st.barsWidget = S.Bindings.Register({ name = l.name, unit = unit, units = { [unit] = true }, frame = host, poll = "fast",
        events = { UNIT_AURA = true, PLAYER_ENTERING_WORLD = true, WEAPON_ENCHANT_CHANGED = true, WEAPON_SLOT_CHANGED = true },
        clear = function() for _, row in ipairs(rows) do setRow(row, unit, nil) end end,
        update = function(wg)
            if W.Sealed(st, wg.unit) then   -- (the game shows them: AuraSeal)
                for _, row in ipairs(rows) do if row.entry or row.holder:IsShown() then setRow(row, wg.unit, nil) end end
                W.AuraBackground(lf)
                return
            end
            local list = collect(wg.unit)
            if cancel and InCombatLockdown() then
                -- in combat the secure buttons can't change: each row shows the aura its button cancels
                local byIndex = {}
                for _, e in ipairs(list) do if e.index then byIndex[e.index] = e end end
                for k = 1, #rows do
                    local row = rows[k]
                    setRow(row, wg.unit, byIndex[row.secure and tonumber(row.button:GetAttribute("index")) or k])
                end
                return
            end
            listed = #list
            offset = math.max(0, math.min(listed - #rows, offset))
            for k = 1, #rows do setRow(rows[k], wg.unit, list[k + offset]) end
            local tall = math.min(perCol, #list - offset)
            W.AuraBackground(lf, w, tall > 0 and tall * (rowH + gap) - gap or 0)
            for _, row in ipairs(rows) do if row.faint and row.faint.SetAlpha then row.faint:SetAlpha(W.AuraBackHow(l) == "each" and 0.6 or 0) end end
        end })
end

-- bars or icons for a layer: the setting buffs.style once the player picked it, else the layer's
-- `style`; exports from before 0.5.0 (no style) keep icons unless the box holds 3 bar rows.
-- (the row of icons on a unit frame stays one: that setting is for the buff and debuff bars)
function W.AuraStyle(l, lf, parentType)
    local pt = tostring(parentType or ""):lower()
    if pt:find("frame", 1, true) and l.style == "icons" then return "icons" end
    if S.Render and S.Render.SettingChosen and S.Render.SettingChosen("buffs.style") then
        local s = Setting("buffs.style", "bars")
        if s == "bars" or s == "icons" then return s end
    end
    local s = type(l.style) == "string" and l.style:lower() or nil
    if s == "bars" or s == "icons" then return s end
    return (lf:GetHeight() or 0) >= 54 and "bars" or "icons"
end

-- Shows the layer's current style (built the first time it is needed; waits for the end of combat).
function W.ShowAuraStyle(st)
    local style = W.AuraStyle(st.l, st.lf, st.ctx and st.ctx.parentType)
    local cols = style == "bars" and tonumber(Setting("buffs.columns", 1)) == 2 and 2 or 1
    local key = cols == 2 and "bars2" or style
    if st.key == key then return end
    if st.style and InCombatLockdown() then
        st.pending = true
        return
    end
    st.pending = nil
    st.cols = cols
    local host = st.hosts[key]
    if not host then
        host = CreateFrame("Frame", nil, st.lf)
        host:SetPoint("TOPLEFT", st.lf, "TOPLEFT", 0, 0)
        host:SetSize(st.lf:GetWidth(), st.lf:GetHeight())
        host:SetFrameLevel(st.lf:GetFrameLevel())
        st.hosts[key] = host
        st.building = key
        if style == "bars" then
            BuildAuraBars(st.lf, host, st.layout, st.l, st.unit, st.preview, st.ctx, st)
            st.built = st.built or {}
            st.built[key] = { st.enterCombat, st.barsWidget, st.wheel, st.lf.FormalizeAuraBars }
        else
            BuildAuraIcons(st.lf, host, st.layout, st.l, st.unit, st.preview, st.ctx)
        end
    end
    for s, other in pairs(st.hosts) do
        if s ~= key then other:Hide() end
    end
    host:Show()
    st.style, st.key = style, key
    local built = st.built and st.built[key]
    if built then
        st.enterCombat, st.barsWidget, st.wheel, st.lf.FormalizeAuraBars = built[1], built[2], built[3], built[4]
        if st.barsWidget then pcall(S.Bindings.Update, st.barsWidget) end
    else W.AuraBackground(st.lf) end
    st.lf.FormalizeAuraStyle = style
end

function W.BuildAura(lf, layout, l, unit, preview, ctx)
    lf.FormalizeAuraBack = Vector(lf, layout, l)
    lf.FormalizeAuraFilter = W.AuraFilter(l, ctx and ctx.parentType)
    local st = { lf = lf, layout = layout, l = l, unit = unit, preview = preview, ctx = ctx, hosts = {} }
    lf.FormalizeAura = st
    if not preview then W.auraStates[#W.auraStates + 1] = st end
    W.ShowAuraStyle(st)
end

local auraEvents = CreateFrame("Frame")
auraEvents:RegisterEvent("PLAYER_REGEN_DISABLED")
auraEvents:RegisterEvent("PLAYER_REGEN_ENABLED")
auraEvents:SetScript("OnEvent", function(_, event)
    for _, st in ipairs(W.auraStates) do
        st.combat = event == "PLAYER_REGEN_DISABLED"
        if st.combat then
            if st.enterCombat then pcall(st.enterCombat) end
        elseif st.pending then
            pcall(W.ShowAuraStyle, st)
        end
        if st.barsWidget then S.Bindings.Update(st.barsWidget) end
    end
end)
