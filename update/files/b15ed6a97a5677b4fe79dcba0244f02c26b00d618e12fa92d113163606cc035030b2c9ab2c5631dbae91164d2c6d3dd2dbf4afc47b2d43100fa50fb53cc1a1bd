-- Formalize: window skins.
--
-- 1. Skin parents (a parent with `skin = { frames = {...}, strip = true }`). A skin parent is
-- never shown at login. Whenever its Blizzard window shows (the first name in `frames` that
-- exists; load-on-demand windows are looked for again after each ADDON_LOADED), the parent is
-- shown behind it: parented to the window (so it moves, scales and hides with it), at the
-- window's own frame level (below its content), covering the window. Layer boxes follow the
-- window's size: with `stretch = "fit"` every layer keeps its distance to the nearest window
-- edges (wide layers stretch, small ones keep their size; shapes with `nine` keep their
-- corners), with `stretch = "scroll"` the design keeps its proportions at the window's width and what
-- doesn't fit below scrolls with the mouse wheel; otherwise every box is scaled by window size / parent
-- size (0.4.0). With strip =
-- true the window's own background art is set to alpha 0 (and again on every OnShow). Two
-- skin parents on the same window: the first one in use shows.
--
-- 2. The generic reskin (Formalize 0.5.0): while a complete UI is in use (S.Style.InUse), every
-- standard Blizzard window that appears (list below), StaticPopups, tooltips, dropdown/context
-- menus and Edit Mode get Formalize's style kit (S.Style): Blizzard art at alpha 0, and (0.6.0)
-- exactly ONE kit panel behind each window, anchored to the window's corners and grown by the
-- room its Blizzard border pieces (NineSlice, corners, edges) took, plus a kit title bar when
-- the window has a title region. Each real control (button, checkbox, slider, dropdown, edit
-- box, tab, scroll bar) gets its one kit art sized to the control. Border pieces, insets,
-- Left/Middle/Right textures and other decoration are only made invisible, never given kit
-- art. Pooled ScrollBox rows are reskinned too. Only cosmetic changes are made to Blizzard
-- frames; a protected window met in combat is finished when combat ends. Turning the design
-- off gives Blizzard's art back.

local S = Formalize
local K = {}
S.Skins = K

local pending = {}   -- skin parent frames whose window doesn't exist yet
local owners = {}    -- Blizzard window -> the skin parent frame drawn behind it

-- The `frames` of a skin: a list, or one string with names separated by ";".
function K.Names(def)
    local skin = type(def) == "table" and def.skin
    if type(skin) ~= "table" then return {} end
    local list = {}
    local function add(s)
        for n in tostring(s):gmatch("[^;]+") do
            n = n:gsub("^%s+", ""):gsub("%s+$", "")
            if n ~= "" then list[#list + 1] = n end
        end
    end
    if type(skin.frames) == "table" then
        for _, s in ipairs(skin.frames) do add(s) end
    elseif type(skin.frames) == "string" then
        add(skin.frames)
    elseif type(skin.frame) == "string" then
        add(skin.frame)
    end
    return list
end

function K.Target(f)
    for _, n in ipairs(K.Names(f.FormalizeDef)) do
        local fr = S.Widgets and S.Widgets.Resolve(n) or _G[n]
        if type(fr) == "table" and fr.HookScript and fr.GetWidth then return fr end
        -- a Formalize window is made the first time it opens: wait for it (K.WindowMade)
        -- rather than take the Blizzard window listed after it
        if n:match("^Formalize") then return nil end
    end
    return nil
end

local ART_KEYS = { "NineSlice", "Bg", "Background", "BG", "TitleBg", "TopTileStreaks", "PortraitContainer",
    "PortraitFrame", "portrait", "Portrait", "PortraitButton", "Border", "TitleContainer" }
local ART_SUFFIX = { "Bg", "TitleBg", "Portrait", "PortraitFrame", "TopTileStreaks", "InsetBg", "BgTop", "BgBottom" }
local INSETS = { "Inset", "LeftInset", "RightInset", "BottomInset" }

-- The window's own background art (not its buttons, texts or content frames).
function K.Art(t)
    local list, seen = {}, {}
    local function add(o)
        if type(o) == "table" and o.SetAlpha and not seen[o] then
            -- keep the title text and close button of a TitleContainer
            seen[o] = true
            list[#list + 1] = o
        end
    end
    for _, k in ipairs(ART_KEYS) do
        if k ~= "TitleContainer" then add(t[k]) end
    end
    for _, k in ipairs(INSETS) do
        local inset = t[k]
        if type(inset) == "table" then add(inset.Bg); add(inset.NineSlice); add(inset.Background) end
    end
    local name = t.GetName and t:GetName()
    if name then
        for _, s in ipairs(ART_SUFFIX) do add(_G[name .. s]) end
    end
    -- older windows draw their art as textures directly on the window
    if t.GetRegions then
        for _, r in ipairs({ t:GetRegions() }) do
            if r.GetObjectType and r:GetObjectType() == "Texture" and not (S.Style and S.Style.IsOwn(r)) then add(r) end
        end
    end
    return list
end

local function Strip(f, on)
    local t = f.FormalizeSkinTarget
    if not t then return end
    f.FormalizeStripped = f.FormalizeStripped or {}
    local Y = S.Style
    if on then
        for _, o in ipairs(K.Art(t)) do
            -- (one shared record with the generic reskin, so the original alpha is kept once)
            if Y and Y.StripRegion then
                f.FormalizeStripped[o] = true
                Y.StripRegion(o, "skin")
            else
                if f.FormalizeStripped[o] == nil then f.FormalizeStripped[o] = o.GetAlpha and o:GetAlpha() or 1 end
                pcall(o.SetAlpha, o, 0)
            end
        end
    else
        for o, a in pairs(f.FormalizeStripped) do
            if Y and Y.Unstrip and a == true then Y.Unstrip(o) else pcall(o.SetAlpha, o, a == true and 1 or a) end
        end
        f.FormalizeStripped = {}
    end
end

-- "TOP" + "LEFT" -> "TOPLEFT", "CENTER" + "LEFT" -> "LEFT" ...
local function PointName(v, h)
    if v == "CENTER" and h == "CENTER" then return "CENTER" end
    if v == "CENTER" then return h end
    if h == "CENTER" then return v end
    return v .. h
end

-- stretch = "fit": one axis of a layer box -> "stretch" / "start" / "center" / "end".
local function FitMode(pos, size, total)
    if size >= total * 0.5 then return "stretch" end
    local c = pos + size / 2
    if math.abs(c - total / 2) < total * 0.1 then return "center" end
    return c < total / 2 and "start" or "end"
end
K.FitMode = FitMode

-- Anchors a layer frame inside its skin parent so it keeps its distances to the nearest edges.
function K.FitLayer(lf, f, l, p)
    local pw, ph = math.max(1, p.w or 1), math.max(1, p.h or 1)
    local x, y, w, h = l.x or 0, l.y or 0, l.w or pw, l.h or ph
    local hm, vm = FitMode(x, w, pw), FitMode(y, h, ph)
    local HREF = { start = { "LEFT", 0 }, center = { "CENTER", pw / 2 }, ["end"] = { "RIGHT", pw } }
    local VREF = { start = { "TOP", 0 }, center = { "CENTER", ph / 2 }, ["end"] = { "BOTTOM", ph } }
    local h1 = hm == "stretch" and HREF.start or HREF[hm]
    local h2 = hm == "stretch" and HREF["end"] or HREF[hm]
    local v1 = vm == "stretch" and VREF.start or VREF[vm]
    local v2 = vm == "stretch" and VREF["end"] or VREF[vm]
    lf:ClearAllPoints()
    lf:SetPoint("TOPLEFT", f, PointName(v1[1], h1[1]), x - h1[2], -(y - v1[2]))
    lf:SetPoint("BOTTOMRIGHT", f, PointName(v2[1], h2[1]), x + w - h2[2], -(y + h - v2[2]))
end

-- Stretches every layer box by window size / parent size (or fits it, stretch = "fit").
function K.Layout(f)
    local t = f.FormalizeSkinTarget
    local p = f.FormalizeDef
    if not t then return end
    if p.stretch == "fit" then
        for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
            local l = lf.FormalizeLayerDef
            if l then K.FitLayer(lf, f, l, p) end
        end
        return
    end
    local bw, bh = t:GetWidth(), t:GetHeight()
    if not bw or bw <= 0 or not bh or bh <= 0 then return end
    local out = f.FormalizeOut
    if out then bw, bh = bw + out[1] + out[3], bh + out[2] + out[4] end
    local sx, sy = bw / math.max(1, p.w or bw), bh / math.max(1, p.h or bh)
    local up = 0
    if p.stretch == "scroll" then
        sy = sx
        f.FormalizeScrollMax = math.max(0, (p.h or bh) * sy - bh)
        up = math.max(0, math.min(f.FormalizeScroll or 0, f.FormalizeScrollMax))
        f.FormalizeScroll = up
        if f.SetClipsChildren then f:SetClipsChildren(true) end
        if not f.FormalizeWheel then
            f.FormalizeWheel = true
            f:SetScript("OnMouseWheel", function(self, d)
                if InCombatLockdown() and self:IsProtected() then return end
                self.FormalizeScroll = (self.FormalizeScroll or 0) - d * 40
                K.Layout(self)
            end)
        end
        f:EnableMouseWheel(f.FormalizeScrollMax > 0)   -- (nothing to scroll: the wheel stays Blizzard's)
    end
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        if l then
            lf:ClearAllPoints()
            lf:SetPoint("TOPLEFT", f, "TOPLEFT", (l.x or 0) * sx, up - (l.y or 0) * sy)
            lf:SetSize(math.max(1, (l.w or p.w or 1) * sx), math.max(1, (l.h or p.h or 1) * sy))
        end
    end
end

-- Puts our frames between the window's level and its lowest content frame, so the window's
-- buttons and texts draw on top. Layers keep their order when there is room; otherwise
-- they all share the window's level.
local function Level(f, t)
    local base = t:GetFrameLevel()
    local art = {}
    for _, o in ipairs(K.Art(t)) do art[o] = true end
    local lowest = 1e6   -- never math.huge: WoW Forever stops at sums with infinity
    for _, c in ipairs({ t:GetChildren() }) do
        if c ~= f and not art[c] and c.GetFrameLevel and not (S.Style and S.Style.IsOwn(c)) then
            lowest = math.min(lowest, c:GetFrameLevel())
        end
    end
    local layers = f.FormalizeLayerFrames or {}
    local room = lowest - base - 1
    local function set(fr, level)
        if fr.SetFrameLevel then pcall(fr.SetFrameLevel, fr, level) end
        if fr.GetChildren then
            for _, c in ipairs({ fr:GetChildren() }) do set(c, level) end
        end
    end
    pcall(f.SetFrameLevel, f, base)
    for i, lf in ipairs(layers) do
        set(lf, (room >= #layers) and (base + i) or base)
    end
end

local G = {}          -- the generic reskin (part 2)
K.Generic = G

-- The design's background covers the window and the room its eight border pieces (corners, sides, top,
-- bottom) took: those pieces are never drawn again, the background reaches out over their place.
function K.Cover(f, t)
    local l, r, tp, b = 0, 0, 0, 0
    if not t.FormalizeWindow and S.Style and S.Style.Outset then
        local spec = G.SPECIAL[t.GetName and t:GetName() or ""] or {}
        local af = spec.frame and type(rawget(t, spec.frame)) == "table" and rawget(t, spec.frame) or nil
        l, tp, r, b = S.Style.Outset(t, G.Pieces(t, af))
    end
    f.FormalizeOut = { l, tp, r, b }
    f:ClearAllPoints()
    f:SetPoint("TOPLEFT", t, "TOPLEFT", -l, tp)
    f:SetPoint("BOTTOMRIGHT", t, "BOTTOMRIGHT", r, -b)
end

-- The close button a window of the game has (an X, not the button with "Close" written on it), or nil.
function K.CloseOf(t)
    local n = t.GetName and t:GetName()
    local function key(o, k) return type(o) == "table" and rawget(o, k) or nil end
    local bf, tc = key(t, "BorderFrame"), key(t, "TitleContainer")
    local tc2 = key(bf, "TitleContainer")
    for _, b in ipairs({ key(t, "ClosePanelButton") or false, key(t, "CloseButton") or false, n and _G[n .. "CloseButton"] or false,
        key(tc, "CloseButton") or false, key(bf, "CloseButton") or false, key(tc2, "CloseButton") or false }) do
        if type(b) == "table" and b.GetObjectType and not G.HasWords(b) then return b end
    end
end

-- A window without one gets ours, which closes it. Questions and rolls have none: those are answered.
local NOCLOSE = { "popup", "dialog", "roll", "ready", "queue", "ghost", "ticket", "talking", "toast", "editmode", "bonus", "split" }
function K.OwnClose(f, t)
    if t.FormalizeWindow then return end
    local n = (t.GetName and t:GetName() or ""):lower()
    for _, w in ipairs(NOCLOSE) do if n:find(w, 1, true) then return end end
    -- (a part of another window goes with it, like the quest log in the map: nothing closes it by itself)
    local up = t.GetParent and t:GetParent()
    for _ = 1, 6 do
        if type(up) ~= "table" or up == UIParent then break end
        if owners[up] or K.CloseOf(up) then if f.FormalizeOwnClose then f.FormalizeOwnClose:Hide() end return end
        up = up.GetParent and up:GetParent()
    end
    local b = f.FormalizeOwnClose
    if K.CloseOf(t) then if b then b:Hide() end return end
    if not b then
        b = CreateFrame("Button", nil, f)
        if S.Style then S.Style.Own(b) end
        b:SetSize(22, 22)
        b:SetPoint("TOPRIGHT", f, "TOPRIGHT", -9, -9)
        b:SetScript("OnClick", function()
            local win = f.FormalizeSkinTarget
            if not win or (InCombatLockdown() and win.IsProtected and win:IsProtected()) then return end
            if type(HideUIPanel) == "function" then pcall(HideUIPanel, win) end
            if win:IsShown() then pcall(win.Hide, win) end
        end)
        f.FormalizeOwnClose = b
    end
    b:SetFrameLevel(math.min(9990, t:GetFrameLevel() + 60))
    if S.Style then S.Style.Apply(b, "close", S.Style.KitOf(f.FormalizeLayout) or G.Kit(), { scope = "skin", level = b:GetFrameLevel() }) end
    b:Show()
end

function K.Attach(f)
    local t = f.FormalizeSkinTarget
    if not f.FormalizeSkinOn or not t then return end
    if owners[t] and owners[t] ~= f and owners[t].FormalizeSkinOn then return end
    owners[t] = f
    if InCombatLockdown() and f.IsProtected and f:IsProtected() then
        K.waiting = true
        return
    end
    local ok = pcall(function()
        if f:GetParent() ~= t then f:SetParent(t) end
        f:SetClampedToScreen(false)   -- (it goes where its window goes, over the edge of the screen too)
        f:SetScale(1)
        K.Cover(f, t)
        f:SetFrameStrata(t:GetFrameStrata())
        Level(f, t)
    end)
    if not ok then return end
    K.Layout(f)
    if f.FormalizeDef.skin.strip ~= false then Strip(f, true) end
    f.FormalizeOn = true
    f:Show()
    K.OwnClose(f, t)
    f.FormalizeBy = f:GetFrameLevel() - t:GetFrameLevel()
    -- a Formalize window: its plain style-kit panel steps aside for the design
    if t.FormalizeWindow and t.SetDesigned then pcall(t.SetDesigned, t, true) end
    -- the design draws this window's background: the generic kit panel steps aside
    if G.on then pcall(G.Reskin, t) end
end

-- A design's art stays with its window: another window opened, clicked or raised can leave it behind (hidden, in another
-- layer, under the window's own level). Looked at a few times a second, and put back.
function K.Lost(f, t)
    if not t:IsShown() then return false end
    if f:GetParent() ~= t or not f:IsShown() or f:GetFrameStrata() ~= t:GetFrameStrata() then return true end
    local by = f:GetFrameLevel() - t:GetFrameLevel()
    return f.FormalizeBy ~= nil and by ~= f.FormalizeBy
end
function K.Keep()
    if InCombatLockdown() then return 0 end
    local n = 0
    for t, f in pairs(owners) do
        if f.FormalizeSkinOn and f.FormalizeOn then
            local ok, lost = pcall(K.Lost, f, t)
            local now = GetTime and GetTime() or 0
            if ok and lost and now >= (f.FormalizeAgain or 0) then
                K.Attach(f)
                n = n + 1
                -- (one that will not stay: tried again now and then, not all the time)
                local ok2, still = pcall(K.Lost, f, t)
                f.FormalizeAgain = ok2 and still and now + 5 or nil
            end
        end
    end
    return n
end
do
    local watch, since = CreateFrame("Frame"), 0
    watch:SetScript("OnUpdate", function(_, dt)
        since = since + (dt or 0)
        if since < 0.2 then return end
        since = 0
        K.Keep()
    end)
end

local skinHooked = setmetatable({}, { __mode = "k" })   -- (no keys written into Blizzard windows)
local function Hook(f, t)
    if skinHooked[t] then return end
    skinHooked[t] = true
    t:HookScript("OnShow", function(self)
        local owner = owners[self]
        if owner and owner.FormalizeSkinOn then
            K.Attach(owner)
            return
        end
        -- the first skin parent in use for this window
        for _, layout in ipairs(S.layouts) do
            for _, other in ipairs(layout.frames or {}) do
                if other.FormalizeSkin and other.FormalizeSkinOn and other.FormalizeSkinTarget == self then
                    owners[self] = other
                    K.Attach(other)
                    return
                end
            end
        end
    end)
    t:HookScript("OnSizeChanged", function(self)
        local owner = owners[self]
        if owner and owner.FormalizeSkinOn and owner:GetParent() == self then
            if not InCombatLockdown() or not owner:IsProtected() then pcall(K.Cover, owner, self) end
            K.Layout(owner)
        end
    end)
end

-- The skin parent is in use (design on, not turned off in the settings).
function K.Enable(f)
    f.FormalizeSkinOn = true
    local t = f.FormalizeSkinTarget or K.Target(f)
    if not t then
        pending[f] = true
        return
    end
    pending[f] = nil
    f.FormalizeSkinTarget = t
    Hook(f, t)
    if not owners[t] or not owners[t].FormalizeSkinOn then owners[t] = f end
    if owners[t] == f and t:IsShown() then K.Attach(f) end
end

-- Not in use: back on the page, hidden, the window's art restored.
function K.Disable(f)
    f.FormalizeSkinOn = false
    f.FormalizeOn = false
    pending[f] = nil
    local t = f.FormalizeSkinTarget
    if t and owners[t] == f then owners[t] = nil end
    if t and t.FormalizeWindow and t.SetDesigned then pcall(t.SetDesigned, t, false) end
    Strip(f, false)
    if InCombatLockdown() and f.IsProtected and f:IsProtected() then return end
    pcall(function()
        if f.FormalizeRoot and f:GetParent() ~= f.FormalizeRoot then f:SetParent(f.FormalizeRoot) end
        f:Hide()
    end)
end

-- The skin parent drawing window t now, or nil.
function K.OwnerOf(t) local f = owners[t] return f and f.FormalizeSkinOn and f or nil end

-- A load-on-demand window may exist now.
function K.OnAddonLoaded()
    for f in pairs(pending) do
        if f.FormalizeSkinOn then K.Enable(f) end
    end
end
-- A Formalize window was just made (Designs.lua D.UI.Window): a design may be waiting for it.
K.WindowMade = K.OnAddonLoaded

---------------------------------------------------------------------------
-- 2. The generic reskin
---------------------------------------------------------------------------
local SCOPE = "generic"
local weak = { __mode = "k" }
local tracked = setmetatable({}, weak)    -- window -> true (OnShow hooked)
local queue = setmetatable({}, weak)      -- protected frames met in combat
local showHooked = setmetatable({}, weak)
local boxHooked = setmetatable({}, weak)
local itemHooked = setmetatable({}, weak)
local listHooked = setmetatable({}, weak)
G.on = false

-- Every standard window (contract §5) plus a few common dialogs. Missing names are skipped;
-- load-on-demand ones are looked for again after each ADDON_LOADED.
G.WINDOWS = { "GameMenuFrame", "CharacterFrame", "PlayerSpellsFrame", "SpellBookFrame", "ClassTalentFrame",
    "PlayerTalentFrame", "TalentFrame", "QuestLogFrame", "WorldMapFrame", "FriendsFrame", "CommunitiesFrame",
    "GuildFrame", "PVEFrame", "LFGParentFrame", "LFDParentFrame", "PVPUIFrame", "PVPFrame", "CollectionsJournal",
    "CalendarFrame", "BankFrame", "GuildBankFrame", "MailFrame", "MerchantFrame", "AuctionHouseFrame",
    "AuctionFrame", "TradeFrame", "GossipFrame", "QuestFrame", "LootFrame", "ProfessionsFrame", "TradeSkillFrame",
    "CraftFrame", "MacroFrame", "SettingsPanel", "InterfaceOptionsFrame", "VideoOptionsFrame", "KeyBindingFrame",
    "EditModeManagerFrame", "EditModeSystemSettingsDialog", "EditModeNewLayoutDialog", "EditModeImportLayoutDialog",
    "EditModeUnsavedChangesDialog", "DressUpFrame", "InspectFrame", "HelpFrame", "StableFrame", "PetStableFrame",
    "ClassTrainerFrame", "AchievementFrame", "EncounterJournal", "StaticPopup1", "StaticPopup2", "StaticPopup3",
    "StaticPopup4", "ChatConfigFrame", "AddonList", "ColorPickerFrame", "QuestLogPopupDetailFrame", "TabardFrame",
    "PetitionFrame", "TaxiFrame", "ItemTextFrame", "ReadyCheckFrame", "LFGDungeonReadyDialog", "RaidInfoFrame",
    "ChannelFrame", "ItemSocketingFrame", "BarberShopFrame", "ReportFrame",
    -- popups inside other windows, and loot rolls
    "CommunitiesFrame.GuildMemberDetailFrame", "GuildMemberDetailFrame", "GroupLootFrame1", "GroupLootFrame2",
    "GroupLootFrame3", "GroupLootFrame4", "GroupLootHistoryFrame", "LootHistoryFrame", "BonusRollFrame",
    "OpenMailFrame", "FriendsFriendsFrame", "AddFriendFrame", "GuildInfoFrame",
    -- everything else the client can open (names a client doesn't have are skipped)
    "LegacySystemFrame", "FlightMapFrame", "TransmogFrame", "WardrobeFrame", "StackSplitFrame", "TimeManagerFrame", "StopwatchFrame",
    "LFGListInviteDialog", "LFGInvitePopup", "LFGListApplicationDialog", "LFGDungeonReadyStatus", "RolePollPopup", "QueueStatusFrame", "TalkingHeadFrame",
    "GhostFrame", "TicketStatusFrame", "PlayerChoiceFrame", "WeeklyRewardsFrame", "ChallengesKeystoneFrame", "ItemUpgradeFrame",
    "ItemInteractionFrame", "ArchaeologyFrame", "SocialUIFrame", "DelvesDifficultyPickerFrame", "DelvesCompanionConfigurationFrame",
    "HousingDashboardFrame", "ProfessionsCustomerOrdersFrame", "ProfessionsBookFrame", "InspectRecipeFrame", "GearManagerPopupFrame",
    "MacroPopupFrame", "CommunitiesAddDialog", "CommunitiesCreateCommunityDialog", "CommunitiesSettingsDialog", "CommunitiesGuildLogFrame",
    "CommunitiesGuildNewsFiltersFrame", "CommunitiesAvatarPickerDialog", "ClassTalentLoadoutImportDialog", "ClassTalentLoadoutEditDialog",
    "ClassTalentLoadoutCreateDialog", "CalendarViewHolidayFrame", "CalendarViewEventFrame", "CalendarViewRaidFrame", "CalendarCreateEventFrame",
    "CalendarEventPickerFrame", "AuctionHouseMultisellProgressFrame", "BattleTagInviteFrame", "RecruitAFriendFrame", "SplashFrame",
    "WorldStateScoreFrame", "PVPMatchResults", "PVPMatchScoreboard", "BattlefieldFrame", "ArenaFrame", "MinigameFrame", "GuildRegistrarFrame",
    "GuildControlUI", "BNToastFrame", "TutorialFrame", "WorldMapQuestDetailFrame", "ReputationDetailFrame", "TokenFramePopup", "KeyringFrame",
    "FriendsFrame.IgnoreListWindow", "QuickKeybindFrame", "EquipmentFlyoutFrame", "LootFrameTutorial", "EventTraceFrame", "UIOptionsFrame", "AudioOptionsFrame", "WhoFrameDialog" }
G.TOOLTIPS = { "GameTooltip", "ItemRefTooltip", "ShoppingTooltip1", "ShoppingTooltip2", "ItemRefShoppingTooltip1",
    "ItemRefShoppingTooltip2", "EmbeddedItemTooltip", "FriendsTooltip", "LFGBrowseSearchEntryTooltip" }
-- Notices with a frame of their own that comes and goes (a world about to be refreshed).
G.NOTICES = { "ShardTransferImminentFrame" }
-- Per window: frame = the child holding the window's art and title/close (the map keeps its
-- canvas: only that child is stripped), walk = false (don't reskin the content), extra = a
-- function finishing the window (G.WorldMap).
-- (the flight master's window: its points and the map stay the game's; FlightMap.lua draws the map)
G.SPECIAL = { SocialUIFrame = { walk = false }, WorldMapFrame = { frame = "BorderFrame", walk = false, extra = "WorldMap" }, TaxiFrame = { walk = false } }

-- Border pieces of a window (keys / name suffixes): made invisible, and the one kit panel grows
-- to cover the room they took. Never given kit art themselves.
G.PIECE_KEYS = { "NineSlice", "Border", "BorderFrame", "Bg", "Background", "BG", "DialogBG", "Backdrop", "TitleBg",
    "TopLeftCorner", "TopRightCorner", "BottomLeftCorner", "BottomRightCorner", "TopEdge", "BottomEdge", "LeftEdge",
    "RightEdge", "TopBorder", "BottomBorder", "LeftBorder", "RightBorder", "Center" }
G.PIECE_SUFFIX = { "Bg", "TitleBg", "Border", "TopLeftCorner", "TopRightCorner", "BotLeftCorner", "BotRightCorner",
    "BottomLeftCorner", "BottomRightCorner", "TopBorder", "BottomBorder", "LeftBorder", "RightBorder" }
-- Child frames that are only decoration (skipped by the walk: no control lives in them).
G.DECOR_FRAMES = { "NineSlice", "Bg", "Background", "BG", "DialogBG", "Backdrop", "TopTileStreaks", "PortraitContainer",
    "PortraitFrame", "Shadow", "Shadows", "Center", "TitleBg", "Glow" }

local function St() return S.Style end
function G.Kit() return St() and St().Active() or nil end

local function Resolve(n)
    if S.Widgets and S.Widgets.Resolve then return S.Widgets.Resolve(n) end
    local f = _G[n]
    return type(f) == "table" and f or nil
end

local function IsProtected(f)
    local ok, p = pcall(f.IsProtected, f)
    return ok and p
end

local function NameOf(c)
    local ok, n = pcall(c.GetName, c)
    return ok and type(n) == "string" and n or nil
end

local function ObjType(c)
    if type(c) ~= "table" or not c.GetObjectType then return nil end
    local ok, t = pcall(c.GetObjectType, c)
    return ok and t or nil
end

-- One of Formalize's own frames (design parents, layers, kit art)?
local function IsOurs(c)
    if St() and St().IsOwn(c) then return true end
    return rawget(c, "FormalizeKey") ~= nil or rawget(c, "FormalizeLayerDef") ~= nil or rawget(c, "FormalizeDef") ~= nil
end

-- Something another addon put into a window of the game (a button on the map, a line on the character's page)? It keeps the
-- look its maker gave it.
local foreign = setmetatable({}, weak)
function G.IsForeign(c, parent)
    local v = foreign[c]
    if v ~= nil then return v end
    v = false
    if type(issecurevariable) == "function" then
        local n, ok, sec, by = NameOf(c), nil, nil, nil
        if n and rawget(_G, n) == c then
            ok, sec, by = pcall(issecurevariable, n)
        elseif type(parent) == "table" and c.GetParentKey then
            local okk, key = pcall(c.GetParentKey, c)
            if okk and type(key) == "string" and rawget(parent, key) == c then ok, sec, by = pcall(issecurevariable, parent, key) end
        end
        v = ok and sec == false and type(by) == "string" and by ~= "" and not by:find("^Formalize") and not by:find("^Blizzard_")
            and not by:find("^%*") or false
    end
    foreign[c] = v
    return v
end

local SKIP = { Model = true, PlayerModel = true, DressUpModel = true, ModelScene = true, CinematicModel = true,
    TabardModel = true, Minimap = true, Cooldown = true, MovieFrame = true, SimpleHTML = true, ColorSelect = true,
    Browser = true, ScrollingMessageFrame = true, MessageFrame = true, GameTooltip = true }

local function HasIcon(c)
    for _, k in ipairs({ "icon", "Icon", "IconTexture" }) do
        if type(rawget(c, k)) == "table" then return true end
    end
    local n = NameOf(c)
    return n ~= nil and (type(_G[n .. "IconTexture"]) == "table" or type(_G[n .. "Icon"]) == "table")
end

local function HasTriple(c)
    if type(rawget(c, "Left")) == "table" and type(rawget(c, "Right")) == "table" then return true end
    local n = NameOf(c)
    return n ~= nil and type(_G[n .. "Left"]) == "table" and type(_G[n .. "Right"]) == "table"
end

local function ButtonArt(c)
    if not c.GetNormalTexture then return false end
    local ok, t = pcall(c.GetNormalTexture, c)
    if not ok or type(t) ~= "table" then return false end
    local s = ""
    if t.GetAtlas then local ok2, a = pcall(t.GetAtlas, t); if ok2 and type(a) == "string" then s = s .. a end end
    if t.GetTexture then local ok2, f = pcall(t.GetTexture, t); if ok2 and type(f) == "string" then s = s .. " " .. f end end
    return s:lower():find("button", 1, true) ~= nil
end

-- Page and step arrows (merchant, spellbook, mail, books): "left" / "right" / nil.
local function ArrowDir(c)
    local n = ((NameOf(c) or "") .. " " .. (St().DebugName(c):match("([^%.]+)$") or "")):lower()
    local art = ""
    if c.GetNormalTexture then
        local ok, t = pcall(c.GetNormalTexture, c)
        if ok and type(t) == "table" then
            for _, get in ipairs({ "GetAtlas", "GetTexture" }) do
                if t[get] then
                    local ok2, a = pcall(t[get], t)
                    if ok2 and type(a) == "string" then art = art .. " " .. a:lower() end
                end
            end
        end
    end
    for _, w in ipairs({ "prevpage", "previouspage", "prevbutton", "previousbutton", "backbutton-arrow" }) do
        if n:find(w, 1, true) or art:find(w, 1, true) then return "left" end
    end
    for _, w in ipairs({ "nextpage", "nextbutton" }) do
        if n:find(w, 1, true) or art:find(w, 1, true) then return "right" end
    end
    return nil
end

-- Does a button say something ("Close", "Accept")?
G.IsOurs = IsOurs
function G.HasWords(b)
    local fs = St().TextOf(b)
    if not fs or not fs.GetText then return false end
    local ok, t = pcall(fs.GetText, fs)
    if ok and issecretvalue and issecretvalue(t) then return true end
    return ok and type(t) == "string" and t:find("%a%a") ~= nil
end
-- A tab that is an icon (the side tabs of the character, professions and quest windows, the paper doll's tabs).
local function IsIconTab(c, n, key)
    local icon = rawget(c, "Icon") or rawget(c, "icon") or (n ~= "" and _G[n .. "Icon"])
    if type(icon) ~= "table" or rawget(c, "LeftActive") or rawget(c, "ActiveLeft") or HasTriple(c) then return false end
    if rawget(c, "SelectedTexture") or rawget(c, "TabGlow") then return n:find("Tab") ~= nil or key:find("tab", 1, true) ~= nil or rawget(c, "TabGlow") ~= nil end
    return n:match("Tab%d*$") ~= nil or key:match("tab%d*$") ~= nil
end
-- A line of a list: an icon and a text, much wider than high.
local function IsRow(c)
    if not G.HasWords(c) then return false end
    local ok, w, h = pcall(function() return c:GetWidth(), c:GetHeight() end)
    if not ok or type(w) ~= "number" or type(h) ~= "number" or (issecretvalue and (issecretvalue(w) or issecretvalue(h))) then return false end
    return w > 80 and w > h * 2
end

-- What kind of control a child frame is (nil = a plain container).
function G.Classify(c)
    local Y = St()
    local ot = ObjType(c)
    if not ot then return nil end
    local n = NameOf(c) or ""
    local key = (Y.DebugName(c):match("([^%.]+)$") or ""):lower()
    if (ot == "Button" or ot == "CheckButton" or ot == "Frame") and IsIconTab(c, n, key) then return "icontab" end
    local big = false   -- (a list or a page that can also open a menu is not a dropdown, whatever it has in common with one)
    do
        local ok, w, h = pcall(function() return c:GetWidth(), c:GetHeight() end)
        if ok and type(w) == "number" and type(h) == "number" and not (issecretvalue and (issecretvalue(w) or issecretvalue(h))) then big = h > 56 and w > 56 end
    end
    if big and (ot == "Button" or ot == "DropdownButton" or ot == "Frame") and (Y.IsModernDropdown(c) or Y.IsOldDropdown(c) or ArrowDir(c)) then return nil end
    if ot == "CheckButton" then
        if n:match("Tab%d*$") then return "tab" end
        if HasIcon(c) then return "slot" end
        return "check"
    elseif ot == "Slider" then
        if n:match("ScrollBar$") or key == "scrollbar" or type(rawget(c, "ScrollUpButton")) == "table"
            or (n ~= "" and type(_G[n .. "ScrollUpButton"]) == "table") then
            return "scrollbar"
        end
        return "slider"
    elseif ot == "EditBox" then
        return "editbox"
    elseif ot == "StatusBar" then
        return "statusbar"
    elseif ot == "Button" or ot == "DropdownButton" then
        if Y.IsModernDropdown(c) then return "dropdown" end
        if n:match("CloseButton$") or key == "closebutton" or key == "closepanelbutton" then return G.HasWords(c) and "button" or "close" end
        if key == "maximizebutton" or n:match("MaximizeButton$") then return "arrowup" end
        if key == "minimizebutton" or n:match("MinimizeButton$") then return "arrowdown" end
        if rawget(c, "LeftActive") or rawget(c, "MiddleActive") or rawget(c, "ActiveLeft") or n:match("Tab%d+$")
            or (n ~= "" and type(_G[n .. "LeftDisabled"]) == "table") then
            return "tab"
        end
        local dir = ArrowDir(c)
        if dir then return "arrow" .. dir end
        if HasIcon(c) then return IsRow(c) and "row" or "slot" end
        if Y.TextOf(c) and (HasTriple(c) or ButtonArt(c)) then return "button" end
        return nil
    elseif ot == "Frame" then
        local track = rawget(c, "Track")
        if type(track) == "table" and (rawget(c, "Back") or rawget(c, "Forward") or rawget(track, "Thumb") or rawget(c, "Thumb")) then
            return "scrollbar"
        end
        local sl = rawget(c, "Slider")
        if type(sl) == "table" and ObjType(sl) == "Slider" then return "slider" end
        if Y.IsOldDropdown(c) then return "dropdown" end
        if type(rawget(c, "ScrollTarget")) == "table" then return "scrollbox" end
    end
    return nil
end

local SKIN = { tab = "SkinTab", check = "SkinCheckButton", slot = "SkinSlot", scrollbar = "SkinScrollBar",
    slider = "SkinSlider", editbox = "SkinEditBox", dropdown = "SkinDropdown", close = "SkinClose", button = "SkinButton",
    icontab = "SkinIconTab", row = "SkinRow" }

-- A bar inside a window (skill ranks, reputation, casts, loot roll timers, the breath bar): a dark
-- groove behind it to read it against, a plain fill in the colour the game gave it, no frame art.
local barHooked = setmetatable({}, weak)
local PLAIN = "Interface\\Buttons\\WHITE8X8"
function G.StatusBar(bar, kit)
    local Y = St()
    local ok, fill = pcall(bar.GetStatusBarTexture, bar)
    fill = ok and type(fill) == "table" and fill or nil
    Y.StripBlizzard(bar, { scope = SCOPE, keep = { fill } })
    local ok2, lvl = pcall(bar.GetFrameLevel, bar)
    Y.Apply(bar, "slider.track", kit, { scope = SCOPE, inset = -1, level = ok2 and tonumber(lvl) and math.max(0, lvl - 1) or nil })
    local busy = false
    local function plain(self)
        if busy or not G.on then return end
        busy = true
        pcall(self.SetStatusBarTexture, self, PLAIN)
        busy = false
    end
    plain(bar)
    if not barHooked[bar] then
        barHooked[bar] = true
        if hooksecurefunc then pcall(hooksecurefunc, bar, "SetStatusBarTexture", plain) end
    end
    for _, r in ipairs({ bar:GetRegions() }) do
        if ObjType(r) == "FontString" then Y.StyleText(r, kit, "text") end
    end
end

local OWN = {
    statusbar = function(c, kit) G.StatusBar(c, kit) end,
    arrowleft = function(c, kit, o) St().SkinArrow(c, kit, "left", o) end,
    arrowright = function(c, kit, o) St().SkinArrow(c, kit, "right", o) end,
    arrowup = function(c, kit, o) St().SkinArrow(c, kit, "up", o) end,
    arrowdown = function(c, kit, o) St().SkinArrow(c, kit, "down", o) end,
}

function G.SkinWidget(c, kind, kit)
    -- one look per control: a control keeps the kind it was first skinned as (so it never
    -- carries the art of two kinds); one skinned by a special path (arrows ...) is left alone
    local prev = St().Skinned(c)
    if prev and prev.kind ~= kind then
        if prev.kind == "arrow" and kind:find("^arrow") then prev = nil
        elseif not SKIN[prev.kind] then return end
        if prev then kind = prev.kind end
    end
    local fn = SKIN[kind] and St()[SKIN[kind]] or OWN[kind]
    if fn then
        local ok, err = pcall(fn, c, kit, { scope = SCOPE })
        if not ok then S.Debug("Reskin " .. tostring(kind) .. ": " .. tostring(err)) end
    end
    -- the X that clears a filter
    local reset = rawget(c, "ResetButton")
    if kind ~= "close" and type(reset) == "table" and reset.GetObjectType then G.SkinWidget(reset, "close", kit) end
end

-- Decoration textures of a plain container (by name; anonymous textures may be content).
local DECOR = { "bg", "background", "border", "frame", "corner", "edge", "divider", "streak", "inset", "shadow",
    "trim", "ornament", "filigree", "backdrop", "tile", "header", "top", "bottom", "left", "right", "middle" }
-- Unnamed art is known by its picture: the parts the game builds its frames from.
local ART_FILES = { "nineslice", "ui-frame", "uiframe", "ui%-background", "framegeneral", "parchment", "questbg", "scrollframe%-border", "tooltip%-border",
    "dialogframe", "dialogbox", "corner", "marble", "stonebackground", "woodframe", "metalframe", "tilestreak", "insetframe", "divider", "filigree",
    "%-border", "border%-", "recipe%-background", "professions%-background", "spellbook%-background", "questlog%-frame", "questdetails", "_border", "%-bg", "bg%-", "_bg", "backgroundtile", "%-background", "background%-", "shadow" }
local function ArtFile(r)
    local s = ""
    for _, get in ipairs({ "GetAtlas", "GetTexture" }) do
        if r[get] then
            local ok, v = pcall(r[get], r)
            if ok and type(v) == "string" and not (issecretvalue and issecretvalue(v)) then s = s .. " " .. v:lower() end
        end
    end
    if s == "" or s:find("icon", 1, true) or s:find("portrait", 1, true) or s:find("highlight", 1, true) then return false end
    for _, w in ipairs(ART_FILES) do if s:find(w) then return true end end
    return false
end
G.ArtFile = ArtFile
-- Pictures that are what a page shows (an instance, a boss), though their names sound like art.
local PICTURE = { "bgimage", "creature", "lorebg" }
local function IsDecor(r)
    local Y = St()
    local last = (Y.DebugName(r):match("([^%.]+)$") or ""):lower()
    if Y.IsIcon(r) then return false end
    for _, w in ipairs(PICTURE) do if last:find(w, 1, true) then return false end end
    if last == "" or last:find("anon", 1, true) or last:find("^%$") or last:find("^0x") or last:find("^%x+$") then return ArtFile(r) end
    for _, w in ipairs(DECOR) do
        if last:find(w, 1, true) then return true end
    end
    return false
end

-- Text the game wrote for its parchment (nearly black) would vanish on a dark kit: it takes the
-- kit's text colour, and again whenever the game sets it dark. Every other colour stays.
local inkHooked = setmetatable({}, weak)
local fonted = setmetatable({}, weak)     -- text -> the kit its font came from
local LATIN = { enUS = true, enGB = true, deDE = true, frFR = true, esES = true, esMX = true, itIT = true, ptBR = true, ptPT = true }
local function Font(fs)
    if fonted[fs] == G.Kit() or IsOurs(fs) then return end
    if type(GetLocale) == "function" and not LATIN[GetLocale() or "enUS"] then return end   -- (the kit's fonts have no other letters)
    fonted[fs] = G.Kit()
    St().StyleText(fs, G.Kit(), nil)
end
-- A colour written into the text itself wins over the text's colour: the game writes black and dark grey that way for its
-- parchment. Those two become light; every other colour (item links, quest difficulty) stays, and so does a link of any colour.
local BAKED = { ["000000"] = "ffffff", ["414141"] = "b8b8b8" }
local bakedHooked = setmetatable({}, weak)
local function Baked(fs)
    if not G.on or not fs.GetText then return end
    local ok, t = pcall(fs.GetText, fs)
    if not ok or (issecretvalue and issecretvalue(t)) or type(t) ~= "string" or not t:find("|c", 1, true) then return end
    local new, n = t:gsub("|c[fF][fF](%x%x%x%x%x%x)()", function(hex, at)
        local to = BAKED[hex:lower()]
        if to and t:sub(at, at + 1) ~= "|H" then return "|cff" .. to end
    end)
    if n > 0 and new ~= t then pcall(fs.SetText, fs, new) end
end
-- Pages written in the game's small HTML (letters, books, the adventure guide) have a colour for each kind of paragraph.
-- The game sets them again for every page it turns, so they are kept.
local htmlHooked, htmlBusy = setmetatable({}, weak), false
local function Html(c)
    if not G.on or not c.SetTextColor or htmlBusy then return end
    local kr, kg, kb = St().Color(G.Kit(), "text")
    if 0.3 * kr + 0.59 * kg + 0.11 * kb < 0.5 then return end
    for _, el in ipairs({ "P", "H1", "H2", "H3" }) do
        htmlBusy = true
        pcall(c.SetTextColor, c, el, kr, kg, kb)
        htmlBusy = false
    end
    if not htmlHooked[c] and hooksecurefunc then
        htmlHooked[c] = true
        pcall(hooksecurefunc, c, "SetTextColor", Html)
    end
end
G.Html = Html
local function Ink(fs)
    if not G.on then return end
    Font(fs)
    local ok, r, g, b = pcall(fs.GetTextColor, fs)
    if not ok or type(r) ~= "number" or (issecretvalue and (issecretvalue(r) or issecretvalue(g) or issecretvalue(b))) then return end
    local kr, kg, kb = St().Color(G.Kit(), "text")
    if 0.3 * kr + 0.59 * kg + 0.11 * kb < 0.5 then return end   -- (a light kit keeps dark text)
    if 0.3 * r + 0.59 * g + 0.11 * b < 0.33 then pcall(fs.SetTextColor, fs, kr, kg, kb) end
    if St().IsQuiet(fs) then return end
    Baked(fs)
    if not bakedHooked[fs] then
        bakedHooked[fs] = true
        local busy = false
        if hooksecurefunc then
            pcall(hooksecurefunc, fs, "SetText", function(self) if not busy then busy = true Baked(self) busy = false end end)
        end
    end
    if not inkHooked[fs] then
        inkHooked[fs] = true
        if hooksecurefunc then pcall(hooksecurefunc, fs, "SetTextColor", Ink) end
    end
end
G.Ink = Ink

-- A plain container inside a window: its decoration made invisible. No kit art (0.6.0: the
-- window's one panel is the only background; sub-panels and insets just lose their art).
function G.Container(c)
    local Y = St()
    Y.StripBlizzard(c, { scope = SCOPE, regions = false })
    for _, r in ipairs({ c:GetRegions() }) do
        local ot = ObjType(r)
        if ot == "Texture" and IsDecor(r) then Y.StripRegion(r, SCOPE)
        elseif ot == "FontString" then Ink(r) end
    end
end

-- The breath / fatigue bars, old frames (MirrorTimer1-3) and new (MirrorTimerContainer).
function G.MirrorTimers()
    if not G.on then return end
    local Y, kit, list = St(), G.Kit(), {}
    for i = 1, 3 do list[#list + 1] = Resolve("MirrorTimer" .. i) end
    local box = Resolve("MirrorTimerContainer")
    for _, t in ipairs(box and type(rawget(box, "mirrorTimers")) == "table" and rawget(box, "mirrorTimers") or {}) do
        list[#list + 1] = t
    end
    for _, t in ipairs(list) do
        if type(t) == "table" and t.GetObjectType then
            Y.StripBlizzard(t, { scope = SCOPE })
            local n = NameOf(t)
            local bar = rawget(t, "StatusBar") or (n and _G[n .. "StatusBar"])
            if type(bar) == "table" and bar.SetStatusBarTexture then G.StatusBar(bar, kit) end
            for _, r in ipairs({ t:GetRegions() }) do
                if ObjType(r) == "FontString" then Y.StyleText(r, kit, "text") end
            end
        end
    end
end

-- The countdown before a battleground starts, and a group leader's: its bar gets the design's look (the big numbers stay).
function G.Countdowns()
    if not G.on then return end
    local list = type(_G.TimerTracker) == "table" and rawget(_G.TimerTracker, "timerList")
    for _, t in ipairs(type(list) == "table" and list or {}) do
        local bar = rawget(t, "bar")
        if type(bar) == "table" and bar.SetStatusBarTexture then G.StatusBar(bar, G.Kit()) end
    end
end

-- The enemies carrying a flag or an orb in a battleground (the game's old arena frames): the design's bars and text, their
-- class and talent pictures kept. They are secure buttons in a column the game lays out: only faded, coloured and drawn on.
local carrierBars = setmetatable({}, weak)
function G.Carriers()
    if not G.on then return end
    if InCombatLockdown() then G.carriersWait = true return end
    G.carriersWait = nil
    local Y, kit = St(), G.Kit()
    for i = 1, 5 do
        for _, n in ipairs({ "ArenaEnemyMatchFrame" .. i, "ArenaEnemyMatchFrame" .. i .. "PetFrame" }) do
            local f = _G[n]
            if type(f) == "table" and f.GetObjectType then
                for _, k in ipairs({ "Texture", "Background", "SpecBorder", "Flash" }) do
                    local t = _G[n .. k]
                    if type(t) == "table" then Y.StripRegion(t, SCOPE) end
                end
                for _, k in ipairs({ "HealthBar", "ManaBar" }) do
                    local bar = _G[n .. k]
                    if type(bar) == "table" and bar.SetStatusBarTexture then
                        G.StatusBar(bar, kit)
                        carrierBars[bar] = k
                        for _, side in ipairs({ "Text", "TextLeft", "TextRight" }) do Y.StyleText(_G[n .. k .. side], kit, "text") end
                    end
                end
                Y.StyleText(_G[n .. "Name"], kit, "text")
            end
        end
    end
    -- the game draws some powers with a coloured picture and a white bar; on our plain fill the colour has to come back
    if not G.carriersHooked and hooksecurefunc and type(UnitFrameManaBar_UpdateTypeOld) == "function" then
        G.carriersHooked = true
        hooksecurefunc("UnitFrameManaBar_UpdateTypeOld", function(bar)
            if not G.on or not bar or carrierBars[bar] ~= "ManaBar" or bar.lockColor then return end
            local token = bar.powerToken
            if type(token) ~= "string" or (issecretvalue and issecretvalue(token)) then return end
            local c = type(PowerBarColor) == "table" and PowerBarColor[token]
            if type(c) == "table" and c.atlas and c.r then pcall(bar.SetStatusBarColor, bar, c.r, c.g, c.b) end
        end)
    end
end

-- A notice that slides in (loot received, new recipe, achievement ...): one kit panel, its icon and
-- text kept, its art invisible.
function G.Toast(f)
    if not G.on or type(f) ~= "table" or not f.GetObjectType or IsOurs(f) then return end
    if InCombatLockdown() and IsProtected(f) then return end
    local Y, kit = St(), G.Kit()
    Y.StripBlizzard(f, { scope = SCOPE })
    G.NoGlow(f)
    Y.Apply(f, "panel", kit, { scope = SCOPE, inset = 6 })
    for _, r in ipairs({ f:GetRegions() }) do
        if ObjType(r) == "FontString" then Ink(r) end
    end
end
-- The flash over a notice is moved by an animation of its own, which wins over an alpha of 0: it loses its picture instead.
function G.NoGlow(f)
    for _, k in ipairs({ "glow", "shine", "Glow", "Shine" }) do
        local t = rawget(f, k)
        if type(t) == "table" and ObjType(t) == "Texture" then St().StripRegion(t, SCOPE) pcall(t.SetTexture, t, "") end
    end
end
local toastHooked = false
function G.HookToasts()
    if toastHooked or not hooksecurefunc or type(AlertFrame_ShowNewAlert) ~= "function" then return end
    toastHooked = true
    pcall(hooksecurefunc, "AlertFrame_ShowNewAlert", function(f) pcall(G.Toast, f) end)
end

-- Is child `c` of `parent` one of its decoration frames (NineSlice, Bg ...)?
function G.IsDecorFrame(c, parent)
    for _, k in ipairs(G.DECOR_FRAMES) do
        if rawget(parent, k) == c then return true end
    end
    local pn, cn = NameOf(parent), NameOf(c)
    if pn and cn then
        for _, s in ipairs(G.PIECE_SUFFIX) do
            if cn == pn .. s then return true end
        end
    end
    return false
end

-- Pooled rows (ScrollBox): skin each row as the list initialises it.
function G.HookScrollBox(box)
    if boxHooked[box] then return end
    boxHooked[box] = true
    if select(3, G.RowsOf(box)) then St().Quiet(box) end
    if ScrollUtil and ScrollUtil.AddInitializedFrameCallback then
        pcall(ScrollUtil.AddInitializedFrameCallback, box, function(a, b)
            local frame = (type(b) == "table" and b.GetObjectType) and b or a
            if G.on and type(frame) == "table" and frame.GetObjectType then
                local fn, only, isQuiet = G.RowsOf(box)
                local function paint()
                    if not G.on then return end
                    if not only then G.SkinTree(frame) end
                    if fn then pcall(fn, frame, G.Kit()) end
                end
                if isQuiet then S.After(0, paint) else paint() end   -- (never inside the game's own filling of such a list)
            end
        end, {}, true)
    end
end
-- G.ROWS: frame name -> { fn, only, quiet }: how the rows of its list (key ScrollBox) look; only = nothing else touches
-- them; quiet = nothing of ours may run inside that list (Style.lua Y.Quiet), nor inside its scroll bar.
G.ROWS = {}
function G.RowsOf(box)
    for name, r in pairs(G.ROWS) do
        local f = _G[name]
        if type(f) == "table" and rawget(f, "ScrollBox") == box then return r[1], r[2], r[3] end
    end
end
-- Lists the game must fill without anything of ours in it: one of them moves currency between characters, which a single
-- hook of an addon in the list forbids. Their art goes; nothing else.
G.LEAVE = { TokenFrame = true, CurrencyTransferMenu = true, CurrencyTransferLog = true }
function G.Leave(frame, kit)
    local Y = St()
    Y.StripBlizzard(frame, { scope = SCOPE })
    local bar = rawget(frame, "ScrollBar")
    if type(bar) == "table" then G.SkinWidget(bar, "scrollbar", kit) end
end

-- Places nothing of ours may enter.
-- The list of guild members: a line read back with a width or a hook of an addon in it makes the game refuse notes, ranks and
-- whispers for the rest of the session. Only its art goes; its lines, their size and their scripts are the game's.
-- The talents' buttons: hundreds of the game's own, all of them content.
local rosterHooked = setmetatable({}, weak)
function G.Roster(list, kit)
    local Y = St()
    local inset = rawget(list, "InsetFrame")
    if type(inset) == "table" then Y.StripBlizzard(inset, { scope = SCOPE }) end
    if type(rawget(list, "ScrollBar")) == "table" then G.SkinWidget(list.ScrollBar, "scrollbar", kit) end
    if type(rawget(list, "MemberCount")) == "table" then Ink(list.MemberCount) end
    local check = rawget(list, "ShowOfflineButton")
    if type(check) == "table" then G.SkinWidget(check, "check", kit) end
    local function heads()
        local cd = rawget(list, "ColumnDisplay")
        if not G.on or type(cd) ~= "table" or not cd.GetChildren then return end
        for _, o in ipairs({ cd, cd:GetChildren() }) do
            for _, r in ipairs({ o:GetRegions() }) do
                if ObjType(r) == "Texture" then Y.StripRegion(r, SCOPE) elseif ObjType(r) == "FontString" then Ink(r) end
            end
        end
    end
    heads()
    if not rosterHooked[list] and hooksecurefunc and type(list.RefreshListDisplay) == "function" then
        rosterHooked[list] = true
        pcall(hooksecurefunc, list, "RefreshListDisplay", function() S.After(0, heads) end)
    end
end
-- The game's widgets (progress of an event, the choices' reputation bars): their values are secret, and anything an addon
-- writes in there makes the game fail when it lays them out. A frame that will not even be asked is one of them.
local WIDGET_MARKS = { "OnAcquireWidget", "widgetPools", "widgetSetID", "widgetContainer", "widgetType", "RegisterForWidgetSet" }
function G.IsWidget(c)
    for _, k in ipairs(WIDGET_MARKS) do
        local ok, v = pcall(rawget, c, k)
        if not ok or v ~= nil then return true end
    end
    return false
end
local trainerRows = setmetatable({}, weak)
function G.TrainerRow(row, kit)
    local Y = St()
    for _, a in pairs(Y.Arts(row)) do a:Hide() end
    if row.GetNormalTexture then
        local ok, t = pcall(row.GetNormalTexture, row)
        if ok and type(t) == "table" then Y.StripRegion(t, SCOPE) end
    end
    Y.StripRegion(rawget(row, "disabledBG"), SCOPE)
    for _, k in ipairs({ "name", "subText", "nameSubText", "alternateCost" }) do if type(rawget(row, k)) == "table" then Ink(rawget(row, k)) end end
    if trainerRows[row] then return end
    trainerRows[row] = true
    local r, g, b = Y.Color(kit, "accent")
    local lit = { rawget(row, "selectedTex") or false }
    if row.GetHighlightTexture then
        local ok, t = pcall(row.GetHighlightTexture, row)
        if ok and type(t) == "table" then lit[2] = t end
    end
    for i, t in ipairs(lit) do if t and t.SetColorTexture then pcall(t.SetColorTexture, t, r or 1, g or 1, b or 1, i == 1 and 0.22 or 0.12) end end
end
-- (the green glow of a trade that was accepted says something: it is no decoration)
local KEPT = { TradeHighlightPlayer = true, TradeHighlightRecipient = true, TradeHighlightPlayerEnchant = true, TradeHighlightRecipientEnchant = true }
function G.HandsOff(c, kit)
    local okF, no = pcall(function() return c.IsForbidden and c:IsForbidden() end)
    if not okF or no or KEPT[NameOf(c) or ""] or G.IsWidget(c) then return true end
    local cf, ps = _G.CommunitiesFrame, _G.PlayerSpellsFrame
    if type(cf) == "table" and rawget(cf, "MemberList") == c then G.Roster(c, kit) return true end
    -- the lines of a trainer: text and picture on the window's own ground, nothing behind each of them
    if type(rawget(c, "disabledBG")) == "table" and type(rawget(c, "money")) == "table" and type(rawget(c, "icon")) == "table" then G.TrainerRow(c, kit) return true end
    -- the trees to choose from in Progress Legacy: round pictures in a ring. Only the card behind them goes.
    local ring = rawget(c, "ringAtlas")
    if type(ring) == "string" and ring:find("^Legacy%-Tree") then
        if type(rawget(c, "Background")) == "table" then St().StripRegion(rawget(c, "Background"), SCOPE) end
        return true
    end
    local tf = type(ps) == "table" and rawget(ps, "TalentsFrame")
    return type(tf) == "table" and rawget(tf, "ButtonsParent") == c
end

-- Reskins one frame (a row, a page) and everything in it.
function G.SkinTree(frame, kit)
    if not G.on or type(frame) ~= "table" or IsOurs(frame) then return end
    if InCombatLockdown() and IsProtected(frame) then queue[frame] = true return end
    kit = kit or G.Kit()
    if G.HandsOff(frame, kit) then return end
    local kind = G.Classify(frame)
    if kind and kind ~= "scrollbox" then
        G.SkinWidget(frame, kind, kit)
        return
    end
    if kind == "scrollbox" then G.HookScrollBox(frame) end
    if kind == nil then G.Container(frame) end   -- (a line of a list: its own art too)
    G.Walk(frame, kit, 0)
end

function G.Walk(frame, kit, depth)
    depth = depth or 0
    if depth > 14 or not frame.GetChildren then return end
    for _, c in ipairs({ frame:GetChildren() }) do
        if type(c) == "table" and not IsOurs(c) and not G.IsDecorFrame(c, frame) and not G.IsForeign(c, frame) then
            local ot = ObjType(c)
            if ot == "SimpleHTML" then Html(c) end
            if ot and not SKIP[ot] and not G.HandsOff(c, kit) then
                local kind = G.Classify(c)
                local fn, only
                if kind == "scrollbox" then fn, only = G.RowsOf(c) end
                if kind == "scrollbar" and (G.ROWS[NameOf(frame) or ""] or {})[3] then Y.Quiet(c) end
                if G.LEAVE[NameOf(c) or ""] then
                    G.Leave(c, kit)
                elseif fn then
                    G.HookScrollBox(c)
                    if not only then G.Walk(c, kit, depth + 1) end
                    if c.ForEachFrame then pcall(c.ForEachFrame, c, function(row) pcall(fn, row, kit) end) end
                elseif kind == "scrollbox" then
                    G.HookScrollBox(c)
                    G.Walk(c, kit, depth + 1)
                elseif kind then
                    G.SkinWidget(c, kind, kit)
                else
                    G.Container(c)
                    -- pages shown later (tabs) are reskinned when they show
                    if depth <= 3 and not showHooked[c] and c.HookScript then
                        showHooked[c] = true
                        pcall(c.HookScript, c, "OnShow", function(self) if G.on then G.SkinTree(self) end end)
                    end
                    G.Walk(c, kit, depth + 1)
                end
            end
        end
    end
end


-- The border pieces of a window (and of its art frame `af`): their rects decide how far the
-- one kit panel reaches out. NineSlice frames add their corner/edge textures too.
function G.Pieces(win, af)
    local list, seen = {}, {}
    local function add(o)
        if type(o) == "table" and o.GetObjectType and not seen[o] and not IsOurs(o) then
            seen[o] = true
            list[#list + 1] = o
        end
    end
    local function from(f)
        if type(f) ~= "table" then return end
        for _, k in ipairs(G.PIECE_KEYS) do add(rawget(f, k)) end
        local n = NameOf(f)
        if n then
            for _, s in ipairs(G.PIECE_SUFFIX) do add(_G[n .. s]) end
        end
        local ns = rawget(f, "NineSlice") or (ObjType(rawget(f, "Border")) == "Frame" and rawget(f, "Border")) or nil
        if type(ns) == "table" then
            for _, k in ipairs({ "TopLeftCorner", "TopRightCorner", "BottomLeftCorner", "BottomRightCorner", "TopEdge",
                "BottomEdge", "LeftEdge", "RightEdge", "Center" }) do
                add(rawget(ns, k))
            end
        end
    end
    from(win)
    if af and af ~= win then add(af); from(af) end
    return list
end

local sizeHooked = setmetatable({}, weak)

-- Anchors the window's one kit panel: its corners on the window's corners, grown by the room
-- the border pieces took (so it follows every size change, e.g. Edit Mode's Advanced Options).
function G.PlacePanel(win, kit)
    local Y = St()
    local name = NameOf(win) or ""
    local spec = G.SPECIAL[name] or {}
    local af = spec.frame and type(rawget(win, spec.frame)) == "table" and rawget(win, spec.frame) or nil
    local l, t, r, b = Y.Outset(win, G.Pieces(win, af))
    return Y.Apply(win, "panel", kit, { scope = SCOPE, inset = { -l, -t, -r, -b } })
end

-- The name the game writes on a window. A design has a title of its own: the game's is then out of sight (never hidden, the
-- game asks for it), and where it says something the design can't know (the page open, who is talked to) the design's says it.
G.FOLLOW = { CharacterFrame = true, InspectFrame = true, LFGParentFrame = true, PVEFrame = true, ProfessionsFrame = true, TradeSkillFrame = true,
    CraftFrame = true, GossipFrame = true, QuestFrame = true, MerchantFrame = true, ItemTextFrame = true, ClassTrainerFrame = true, FriendsFrame = true,
    PlayerSpellsFrame = true, TaxiFrame = true, BankFrame = true, CommunitiesFrame = true, TradeFrame = true }
G.CENTRED = { LFGParentFrame = true, PVEFrame = true, CommunitiesFrame = true }
G.NOTITLE = { LFGParentFrame = true }   -- (its tabs say what is open)
local titleHooked = setmetatable({}, weak)
function G.TitlesOf(win)
    local n, list, seen = NameOf(win) or "", {}, {}
    local function add(o)
        if type(o) == "table" and not seen[o] and ObjType(o) == "FontString" then seen[o] = true; list[#list + 1] = o end
    end
    local function of(f)
        if type(f) ~= "table" or not f.GetObjectType then return end
        local tc = rawget(f, "TitleContainer")
        if type(tc) == "table" then add(rawget(tc, "TitleText")) end
        add(rawget(f, "TitleText")); add(rawget(f, "Title"))
        for _, k in ipairs({ "NineSlice", "Header" }) do
            local o = rawget(f, k)
            if type(o) == "table" then add(rawget(o, "Text")); add(rawget(o, "Title")) end
        end
    end
    of(win); of(rawget(win, "BorderFrame"))
    if n == "LFGParentFrame" then for _, k in ipairs({ "LFGListingFrame", "LFGBrowseFrame", "LFGWhoListFrame" }) do of(_G[k]) end end
    if n == "ReadyCheckFrame" then of(_G.ReadyCheckListenerFrame) end   -- (all there is to see of it is on that one)
    if n ~= "" then add(_G[n .. "TitleText"]); add(_G[n .. "HeaderText"]) end
    return list
end
G.RIGHTSETS = setmetatable({}, weak)   -- a tab set whose tabs belong to one page -> true
local leftSet = setmetatable({}, weak)  -- window -> the tab set of the game that stands at the left of the row
-- The text that is the title of a window now: the design's, or the game's own.
local OwnTitle
function G.TitleNow(win)
    local f = owners[win]
    local mine = f and f.FormalizeSkinOn and OwnTitle(f)
    return mine and mine.FormalizeFS or G.TitlesOf(win)[1]
end
function OwnTitle(f)
    for _, lf in ipairs(f and f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        if l and lf.FormalizeFS and (l.id == "title_text" or tostring(l.name or ""):lower() == "title text") then return lf end
    end
end
function G.Title(win, kit)
    local Y = St()
    local f = owners[win]
    local mine = f and f.FormalizeSkinOn and OwnTitle(f) or nil
    local silent = G.NOTITLE[NameOf(win) or ""]
    if silent and mine then mine.FormalizeFS:SetText("") end
    for _, fs in ipairs(G.TitlesOf(win)) do
        if silent then Y.StripRegion(fs, SCOPE)
        elseif not mine then
            Y.Unstrip(fs)
            Y.StyleText(fs, kit, "text")
        else
            Y.StripRegion(fs, SCOPE)
            local function say()
                local o = owners[win]
                local at = o and o.FormalizeSkinOn and OwnTitle(o)
                if not at or not G.on or not G.FOLLOW[NameOf(win) or ""] then return end
                local ok, t = pcall(fs.GetText, fs)
                if ok and type(t) == "string" and (issecretvalue and issecretvalue(t) or t ~= "") then pcall(at.FormalizeFS.SetText, at.FormalizeFS, t) end
                if G.Titled then pcall(G.Titled, win) end
            end
            say()
            if not titleHooked[fs] and hooksecurefunc then
                titleHooked[fs] = true
                for _, m in ipairs({ "SetText", "SetFormattedText" }) do if fs[m] then pcall(hooksecurefunc, fs, m, say) end end
            end
        end
    end
    if mine and G.CENTRED[NameOf(win) or ""] then mine.FormalizeFS:SetJustifyH("CENTER") end
end

-- The tabs of a window: one row under it. Those that change the page stand at its left, those that only belong to a page at
-- its right (a second row when there is no room). The room round the names shrinks first, then the names.
local homes = setmetatable({}, weak)       -- tab -> where the game had it
local rowHooked = setmetatable({}, weak)
local TAB_H = 26
local function Num(v) return type(v) == "number" and not (issecretvalue and issecretvalue(v)) and v or nil end
local function WindowOf(o)
    local p = o
    for _ = 1, 12 do
        local ok, up = pcall(p.GetParent, p)
        if not ok or type(up) ~= "table" then return nil end
        p = up
        if tracked[p] then return p end
    end
end
G.WindowOf = WindowOf
local function Home(t)
    if homes[t] then return end
    local h = { w = Num(t:GetWidth()), h = Num(t:GetHeight()) }
    for i = 1, t:GetNumPoints() or 0 do h[i] = { t:GetPoint(i) } end
    homes[t] = h
end
function G.TabsHome()
    for t, h in pairs(homes) do
        homes[t] = nil
        if h[1] and not (InCombatLockdown() and IsProtected(t)) then
            pcall(t.ClearAllPoints, t)
            for _, p in ipairs(h) do pcall(t.SetPoint, t, unpack(p)) end
            if h.w and h.h then pcall(t.SetSize, t, h.w, h.h) end
        end
    end
end
G.PAGETABS = { PaperDollSidebarTab1 = true, PaperDollSidebarTab2 = true, PaperDollSidebarTab3 = true, PaperDollSidebarTab4 = true, PaperDollSidebarTab5 = true,
    PaperDollSidebarTab6 = true, overviewTab = true, lootTab = true, bossTab = true, modelTab = true }
local function Later(win)
    if rowHooked[win] == "soon" then return end
    rowHooked[win] = "soon"
    S.After(0, function() rowHooked[win] = true if G.on then pcall(G.TabRow, win) end end)
end
G.TabsLater = Later
function G.TabRow(win)
    local Y = St()
    local left, right = {}, {}
    local function add(t, fs, isRight)
        if not rowHooked[t] then
            rowHooked[t] = true
            for _, sc in ipairs({ "OnShow", "OnHide" }) do pcall(t.HookScript, t, sc, function() if G.on then Later(win) end end) end
        end
        local ok, up = pcall(t.IsVisible, t)
        if not ok or not up then return end
        if fs and fs.SetWidth then pcall(fs.SetWidth, fs, 0) end
        local w = Num(fs and fs:GetStringWidth()) or 40
        local list = isRight and right or left
        list[#list + 1] = { t = t, fs = fs, w = w }
    end
    local found = {}
    for t, d in pairs(Y.NameTabs()) do if Y.Skinned(t) and Y.Skinned(t).kind == "nametab" and WindowOf(t) == win then found[#found + 1] = { t, d } end end
    table.sort(found, function(a, b) return a[2].n < b[2].n end)
    -- the window's own tabs with words (Friends, Who ...)
    local n, words = NameOf(win) or "", {}
    for i = 1, 12 do
        local t = (type(rawget(win, "Tabs")) == "table" and rawget(win, "Tabs")[i]) or (n ~= "" and _G[n .. "Tab" .. i]) or nil
        if type(t) == "table" and t.GetObjectType and Y.Skinned(t) and Y.Skinned(t).kind == "tab" and t:GetParent() == win then words[#words + 1] = t end
    end
    for _, t in ipairs(words) do add(t, Y.TextOf(t), false) end
    for _, q in ipairs(found) do
        local key = NameOf(q[1]) or Y.DebugName(q[1]):match("([^%.]+)$") or ""
        add(q[1], q[2].label, G.PAGETABS[key] or G.RIGHTSETS[q[1]:GetParent()] or false)
    end
    if #left + #right == 0 then return 0 end
    if InCombatLockdown() then queue[win] = true return 0 end
    local ww = Num(win:GetWidth())
    if not ww or ww < 80 then return 0 end
    local low = owners[win] and owners[win].FormalizeSkinOn and owners[win].FormalizeOut and owners[win].FormalizeOut[4] or select(4, Y.Outset(win, G.Pieces(win)))
    low = Num(low) or 0
    -- (a map over the whole screen has no room under it)
    local inside = false
    if win.IsMaximized then local ok, m = pcall(win.IsMaximized, win) inside = ok and m == true end
    local function text(list) local s = 0 for _, q in ipairs(list) do s = s + q.w end return s end
    local GAP, room = 2, ww - 24
    -- (the game's own tab set at the left of the row: what comes here stands beside it, or in the row below it)
    local set, taken, rowH = leftSet[win], 0, TAB_H
    if set and #left == 0 and set:IsVisible() then
        taken = Num(set:GetWidth()) or 0
        if taken > 0 then rowH = math.max(TAB_H, Num(set:GetHeight()) or 0) end
    end
    local function pad(list, space) return #list == 0 and 14 or math.min(14, ((space - (#list - 1) * GAP) - text(list)) / (2 * #list)) end
    local one = #right == 0 or #left == 0
    local both = math.min(14, (room - 16 - (#left + #right - 2) * GAP - text(left) - text(right)) / (2 * (#left + #right)))
    local together = one or both >= 6
    local below = taken > 0 and ((room - taken - 16) - (#right - 1) * GAP - text(right)) / (2 * math.max(1, #right)) < 6 or false
    local function place(list, row, p, atRight)
        local fit = 1
        if p < 5 then
            p = 5
            fit = math.max(0.3, (room - (#list - 1) * GAP - 2 * p * #list) / math.max(1, text(list)))
        end
        local x, y = 12, -low + 1 - row * (rowH + 1)
        local from, to, step = 1, #list, 1
        if atRight then from, to, step = #list, 1, -1 end
        for i = from, to, step do
            local q = list[i]
            if not IsProtected(q.t) or not InCombatLockdown() then
                Home(q.t)
                local w = math.max(16, q.w * fit + 2 * p)
                q.t:ClearAllPoints()
                if inside then q.t:SetPoint(atRight and "BOTTOMRIGHT" or "BOTTOMLEFT", win, atRight and "BOTTOMRIGHT" or "BOTTOMLEFT", atRight and -x or x, 2 + row * TAB_H)
                else q.t:SetPoint(atRight and "TOPRIGHT" or "TOPLEFT", win, atRight and "BOTTOMRIGHT" or "BOTTOMLEFT", atRight and -x or x, y) end
                q.t:SetSize(w, TAB_H)
                if q.t.SetHitRectInsets then pcall(q.t.SetHitRectInsets, q.t, 0, 0, 0, 0) end
                if q.fs then
                    q.fs:ClearAllPoints()
                    q.fs:SetPoint("CENTER", q.t, "CENTER", 0, 0)
                    if fit < 1 then q.fs:SetWidth(math.max(1, q.w * fit)) end
                end
                x = x + w + GAP
            end
        end
    end
    if taken > 0 then
        place(right, below and 1 or 0, pad(right, below and room or room - taken - 16), true)
    elseif together then
        local p = one and pad(#left > 0 and left or right, room) or both
        place(left, 0, p, false); place(right, 0, p, true)
    else
        place(left, 0, pad(left, room), false); place(right, 1, pad(right, room), true)
    end
    return #left + #right
end
-- A whole set of tabs the game lays out itself (TabSystem): moved as one.
function G.TabSet(win, set, atRight)
    if type(set) ~= "table" or not set.GetNumPoints then return end
    if InCombatLockdown() then queue[win] = true return end
    if not atRight then leftSet[win] = set end
    Home(set)
    local low = owners[win] and owners[win].FormalizeSkinOn and owners[win].FormalizeOut and owners[win].FormalizeOut[4] or 0
    set:ClearAllPoints()
    set:SetPoint(atRight and "TOPRIGHT" or "TOPLEFT", win, atRight and "BOTTOMRIGHT" or "BOTTOMLEFT", atRight and -12 or 12, -(Num(low) or 0) + 1)
end

-- Kit panel (+ title bar) behind a window, its art stripped, its controls reskinned.
function G.Reskin(win)
    if not G.on or type(win) ~= "table" or not win.GetObjectType then return end
    local Y = St()
    local name = NameOf(win) or ""
    -- the bank window waits until the game has finished opening it (Bags.lua B.BankReady, U1 1.5)
    if name == "BankFrame" and S.Bags and (not S.Bags.bankReady or (S.Bags.BlizzardBankTucked and S.Bags.BlizzardBankTucked())) then return end
    local spec = G.SPECIAL[name] or {}
    -- the frame holding the window's art, title and close button (the window itself, or the
    -- map's BorderFrame: then only that frame is stripped, the map canvas stays)
    local af = spec.frame and type(rawget(win, spec.frame)) == "table" and rawget(win, spec.frame) or win
    Y.StripBlizzard(af, { scope = SCOPE })
    if InCombatLockdown() and IsProtected(win) then
        -- only alpha changes now; our frames are made when combat ends
        queue[win] = true
        return
    end
    queue[win] = nil
    local kit = G.Kit()
    local designed = owners[win] and owners[win].FormalizeSkinOn
    local tc = rawget(af, "TitleContainer") or rawget(af, "TitleBg") or (name ~= "" and _G[name .. "TitleBg"]) or nil
    if designed then
        -- the design's skin parent draws the background
        for _, a in ipairs({ Y.Art(win, "panel"), Y.Art(af, "panel"), type(tc) == "table" and Y.Art(tc, "titlebar") or nil }) do
            if a then a:Hide() end
        end
    else
        G.PlacePanel(win, kit)
        if type(tc) == "table" then
            local ok, lvl = pcall(af.GetFrameLevel, af)
            Y.Apply(tc, "titlebar", kit, { scope = SCOPE, parent = af, level = ok and lvl or nil })
        end
        if not sizeHooked[win] and win.HookScript then
            sizeHooked[win] = true
            pcall(win.HookScript, win, "OnSizeChanged", function(self)
                local o = owners[self]
                if G.on and not (o and o.FormalizeSkinOn) and Y.Art(self, "panel") then pcall(G.PlacePanel, self, G.Kit()) end
            end)
        end
    end
    -- insets and sub-panels: art invisible, no kit art of their own
    for _, k in ipairs(INSETS) do
        local inset = rawget(af, k)
        if type(inset) == "table" and inset.GetObjectType and not IsOurs(inset) then
            Y.StripBlizzard(inset, { scope = SCOPE })
        end
    end
    local tcf = type(rawget(af, "TitleContainer")) == "table" and rawget(af, "TitleContainer") or nil
    local close = K.CloseOf(win)
    if close then
        local before = Y.Skinned(close)
        if before and before.kind == "button" then for _, a in pairs(Y.Arts(close)) do a:Hide() end end
        pcall(Y.SkinClose, close, kit, { scope = SCOPE })
    end
    G.Title(win, kit)
    if spec.walk ~= false then
        for _, r in ipairs({ win:GetRegions() }) do
            if ObjType(r) == "FontString" then Ink(r) end
        end
        G.Walk(win, kit, 0)
    end
    if spec.extra and G[spec.extra] then
        local ok, err = pcall(G[spec.extra], win, kit)
        if not ok then S.Debug("Reskin " .. name .. ": " .. tostring(err)) end
    end
    local more = G.EXTRA and G.EXTRA[name]   -- what one window needs besides (SkinWindows.lua)
    if more then
        local ok, err = pcall(more, win, kit)
        if not ok then S.Debug("Reskin " .. name .. ": " .. tostring(err)) end
    end
    do
        local ok, err = pcall(G.TabRow, win)
        if not ok then S.Debug("Tabs " .. name .. ": " .. tostring(err)) end
    end
    if name == "EditModeManagerFrame" then pcall(G.EditModeSelections, kit) end
    if name:match("^StaticPopup%d$") then pcall(G.PopupButtons, win, kit) end
end

-- StaticPopup buttons always get the kit button (also an empty / hidden one the walk skipped):
-- button1-4 / extraButton (classic names) and ButtonContainer.Button1-4 (11.x). Textures only;
-- nothing is written into the popup (its OnClick runs protected actions).
function G.PopupButtons(win, kit)
    local name = NameOf(win) or ""
    local list = {}
    for _, k in ipairs({ "button1", "button2", "button3", "button4", "extraButton" }) do
        list[#list + 1] = rawget(win, k)
    end
    for i = 1, 4 do list[#list + 1] = _G[name .. "Button" .. i] end
    local bc = rawget(win, "ButtonContainer")
    if type(bc) == "table" then
        for i = 1, 4 do list[#list + 1] = rawget(bc, "Button" .. i) end
    end
    local seen = {}
    for _, b in ipairs(list) do
        if type(b) == "table" and b.GetObjectType and not seen[b] and not IsOurs(b) then
            seen[b] = true
            G.SkinWidget(b, "button", kit)
        end
    end
end

---------------------------------------------------------------------------
-- World map: only the kit panel and the map itself remain
---------------------------------------------------------------------------
local mapHooked = setmetatable({}, weak)
local glyphs = setmetatable({}, weak)

-- A button that is an icon (the map's tracking / pin buttons): kit button, Blizzard icon kept.
local function IconButton(b, kit)
    local Y = St()
    local keep = {}
    for _, k in ipairs({ "Icon", "icon", "IconOverlay", "ActiveTexture" }) do
        local o = rawget(b, k)
        if type(o) == "table" then keep[#keep + 1] = o end
    end
    local prev = Y.Skinned(b)
    if prev and prev.kind ~= "button" then return end   -- one look per control
    pcall(Y.SkinButton, b, kit, { scope = SCOPE, keep = keep })
end

-- The breadcrumb bar ("where you are"): its art invisible, its texts in the kit font on ONE
-- kit title bar; the buttons keep working.
function G.MapNav(nav, kit)
    if type(nav) ~= "table" or not nav.GetObjectType then return end
    local Y = St()
    kit = kit or G.Kit()
    Y.StripBlizzard(nav, { scope = SCOPE })
    for _, k in ipairs({ "overlay", "Overlay" }) do
        local o = rawget(nav, k)
        if type(o) == "table" and o.GetObjectType and not IsOurs(o) then Y.StripBlizzard(o, { scope = SCOPE }) end
    end
    Y.Apply(nav, "titlebar", kit, { scope = SCOPE })
    local buttons = {}
    for _, k in ipairs({ "home", "homeButton", "overflow", "overflowButton" }) do
        local b = rawget(nav, k)
        if type(b) == "table" then buttons[#buttons + 1] = b end
    end
    for _, b in ipairs(type(rawget(nav, "navList")) == "table" and rawget(nav, "navList") or {}) do
        buttons[#buttons + 1] = b
    end
    local r, g, bb = Y.Color(kit, "text")
    for _, b in ipairs(buttons) do
        if type(b) == "table" and b.GetObjectType and not IsOurs(b) then
            Y.StripBlizzard(b, { scope = SCOPE, widget = true })
            local fs = Y.TextOf(b)
            if fs then Y.StyleText(fs, kit, "text") end
            local arrow = rawget(b, "MenuArrowButton")
            if type(arrow) == "table" and arrow.GetObjectType then
                Y.StripBlizzard(arrow, { scope = SCOPE, widget = true })
                if not glyphs[arrow] and Y.Glyph then
                    glyphs[arrow] = Y.Glyph(arrow, "down", r, g, bb, 1, 0.5)
                end
            end
        end
    end
end

function G.WorldMap(win, kit)
    local Y = St()
    kit = kit or G.Kit()
    local bf = rawget(win, "BorderFrame")
    -- border / title art (the map's own frame art)
    for _, holder in ipairs({ win, bf }) do
        if type(holder) == "table" then
            for _, k in ipairs({ "NineSlice", "TitleCanvas", "InsetBorderTop" }) do
                local o = rawget(holder, k)
                if type(o) == "table" and o.GetObjectType and not IsOurs(o) then
                    if ObjType(o) == "Texture" then Y.StripRegion(o, SCOPE) else Y.StripBlizzard(o, { scope = SCOPE }) end
                end
            end
        end
    end
    -- maximize / minimize: small kit buttons (they keep working)
    local mm = (type(bf) == "table" and rawget(bf, "MaximizeMinimizeFrame")) or rawget(win, "MaximizeMinimizeFrame")
    if type(mm) == "table" and mm.GetObjectType then
        Y.StripBlizzard(mm, { scope = SCOPE })
        local maxB, minB = rawget(mm, "MaximizeButton"), rawget(mm, "MinimizeButton")
        if type(maxB) == "table" then pcall(Y.SkinArrow, maxB, kit, "up", { scope = SCOPE }) end
        if type(minB) == "table" then pcall(Y.SkinArrow, minB, kit, "down", { scope = SCOPE }) end
    end
    -- quest log toggle on the map's edge
    local spt = rawget(win, "SidePanelToggle")
    if type(spt) == "table" and spt.GetObjectType then
        Y.StripBlizzard(spt, { scope = SCOPE })
        local o, c = rawget(spt, "OpenButton"), rawget(spt, "CloseButton")
        if type(o) == "table" then pcall(Y.SkinArrow, o, kit, "right", { scope = SCOPE }) end
        if type(c) == "table" then pcall(Y.SkinArrow, c, kit, "left", { scope = SCOPE }) end
    end
    -- breadcrumb bar
    local nav = rawget(win, "NavBar") or (type(bf) == "table" and rawget(bf, "NavBar")) or nil
    if type(nav) == "table" then G.MapNav(nav, kit) end
    -- overlay buttons: the tracking / filter dropdown (kit dropdown or kit button + its icon) and
    -- its reset X (kit close button)
    for _, f in ipairs(type(rawget(win, "overlayFrames")) == "table" and rawget(win, "overlayFrames") or {}) do
        if type(f) == "table" and f.GetObjectType and not IsOurs(f) then
            local ot = ObjType(f)
            local hasText = Y.TextOf(f) ~= nil
            local reset = rawget(f, "ResetButton")
            if type(reset) == "table" and HasIcon(f) then
                -- (the filter: its "icon" is the whole of Blizzard's button)
                pcall(Y.SkinArrow, f, kit, "down", { scope = SCOPE })
                Y.StripRegion(rawget(f, "Icon") or rawget(f, "icon"), SCOPE)
            elseif (ot == "Button" or ot == "DropdownButton") and HasIcon(f) and not (hasText and Y.IsModernDropdown(f)) then
                IconButton(f, kit)
            elseif Y.IsModernDropdown(f) or Y.IsOldDropdown(f) then
                G.SkinWidget(f, "dropdown", kit)
            elseif ot == "Button" and hasText then
                G.SkinWidget(f, "button", kit)
            end
            if type(reset) == "table" and reset.GetObjectType then G.SkinWidget(reset, "close", kit) end
        end
    end
    if not mapHooked[win] and hooksecurefunc then
        mapHooked[win] = true
        local again = function() S.After(0, function() if G.on and win:IsShown() then pcall(G.Reskin, win) end end) end
        for _, fn in ipairs({ "Maximize", "Minimize", "SynchronizeDisplayState", "OnMapChanged" }) do
            if type(win[fn]) == "function" then pcall(hooksecurefunc, win, fn, again) end
        end
        for _, fn in ipairs({ "NavBar_AddButton", "NavBar_Reset" }) do
            if type(_G[fn]) == "function" then
                pcall(hooksecurefunc, fn, function(bar)
                    if G.on and bar == nav then S.After(0, function() pcall(G.MapNav, bar) end) end
                end)
            end
        end
    end
end

-- Watches a window: reskinned whenever it shows (and once more just after, for rows filled late).
function G.Track(win)
    if type(win) ~= "table" or not win.HookScript or tracked[win] then return end
    tracked[win] = true
    -- (never inside the show itself: OnShow runs inside the game's ShowUIPanel, and art made
    -- there taints the rest of the panel layout. Next frame, then once more for late rows.)
    win:HookScript("OnShow", function(self)
        S.After(0, function() if self:IsShown() and S.Stack then S.Stack.Window(self) end end)
        if not G.on then return end
        S.After(0, function() if G.on and self:IsShown() then pcall(G.Reskin, self) end end)
        S.After(0.05, function() if G.on and self:IsShown() then pcall(G.Reskin, self) end end)
    end)
    if win:IsShown() then pcall(G.Reskin, win) end
end

-- Edit Mode: the dialog refills its controls per system; the selection boxes get kit hover art.
local emHooked = false
function G.EditModeSelections(kit)
    local m = EditModeManagerFrame
    if InCombatLockdown() or type(m) ~= "table" then return end
    local Y = St()
    kit = kit or G.Kit()
    local list = rawget(m, "registeredSystemFrames")
    for _, sys in ipairs(type(list) == "table" and list or {}) do
        local sel = type(sys) == "table" and rawget(sys, "Selection")
        if type(sel) == "table" and sel.GetObjectType then
            Y.StripBlizzard(sel, { scope = SCOPE })
            Y.Apply(sel, "button.hover", kit, { scope = SCOPE, levelOffset = 0 })
            local label = rawget(sel, "Label")
            if type(label) == "table" and label.SetTextColor then Y.StyleText(label, kit, "text") end
        end
    end
    if not emHooked and hooksecurefunc then
        emHooked = true
        local d = EditModeSystemSettingsDialog
        if type(d) == "table" then
            for _, fn in ipairs({ "UpdateDialog", "AttachToSystemFrame" }) do
                if type(d[fn]) == "function" then
                    pcall(hooksecurefunc, d, fn, function(self)
                        S.After(0, function() if G.on then pcall(G.Reskin, self) end end)
                    end)
                end
            end
        end
    end
end

-- Tooltips: Blizzard's NineSlice / backdrop at alpha 0, kit `tooltip` behind the text.
function G.Tooltip(tip)
    if type(tip) ~= "table" or not tip.GetObjectType then return end
    if rawget(tip, "IsEmbedded") then return end   -- (lies on another window's own ground)
    local Y = St()
    Y.StripBlizzard(tip, { scope = SCOPE, regions = false })
    Y.Apply(tip, "tooltip", G.Kit(), { scope = SCOPE })
    local tn = NameOf(tip)
    local bar = rawget(tip, "StatusBar") or (tn and _G[tn .. "StatusBar"])
    if type(bar) == "table" and bar.SetStatusBarTexture and not itemHooked[bar] then
        itemHooked[bar] = true
        pcall(bar.SetStatusBarTexture, bar, "Interface\\Buttons\\WHITE8X8")
    end
end

-- The bars inside a tooltip (a quest's progress, a standing): the game takes them from a pool each time one is asked for.
function G.TipBars(tip)
    if not G.on or type(tip) ~= "table" then return end
    local Y, kit = St(), G.Kit()
    for _, k in ipairs({ "progressBarPool", "statusBarPool" }) do
        local pool = rawget(tip, k)
        if type(pool) == "table" and pool.EnumerateActive then
            for f in pool:EnumerateActive() do
                local bar = rawget(f, "Bar") or f
                Y.StripBlizzard(f, { scope = SCOPE, regions = bar ~= f })
                if bar.SetStatusBarTexture then pcall(G.StatusBar, bar, kit) end
            end
        end
    end
end
local tipBars = false
function G.HookTipBars()
    if tipBars or not hooksecurefunc then return end
    tipBars = true
    for _, fn in ipairs({ "GameTooltip_AddProgressBar", "GameTooltip_AddStatusBar" }) do
        if type(_G[fn]) == "function" then
            pcall(hooksecurefunc, fn, function(tip) S.After(0, function() pcall(G.TipBars, tip) end) end)
        end
    end
end

-- The items to choose from beside a slot of the character: the game lays more strips of its art behind them as they grow.
function G.Flyout()
    local f = _G.EquipmentFlyoutFrame
    if not G.on or type(f) ~= "table" then return end
    local Y, kit = St(), G.Kit()
    if type(rawget(f, "Highlight")) == "table" then Y.StripRegion(f.Highlight, SCOPE) end
    for _, k in ipairs({ "buttonFrame", "NavigationFrame" }) do
        local box = rawget(f, k)
        if type(box) == "table" and box.GetRegions then
            for _, r in ipairs({ box:GetRegions() }) do if ObjType(r) == "Texture" then Y.StripRegion(r, SCOPE) end end
            Y.Apply(box, "panel", kit, { scope = SCOPE })
        end
    end
    for _, b in ipairs(type(rawget(f, "buttons")) == "table" and rawget(f, "buttons") or {}) do pcall(G.SkinWidget, b, "slot", kit) end
end
local flyout = false
function G.HookFlyout()
    if flyout or not hooksecurefunc or type(_G.EquipmentFlyout_UpdateItems) ~= "function" then return end
    flyout = true
    pcall(hooksecurefunc, "EquipmentFlyout_UpdateItems", function() pcall(G.Flyout) end)
end

function G.HookNotices()
    for _, n in ipairs(G.NOTICES) do
        local f = Resolve(n)
        if f and not listHooked[f] then
            listHooked[f] = true
            pcall(f.HookScript, f, "OnShow", function(self) pcall(G.Toast, self) end)
            if f:IsShown() then pcall(G.Toast, f) end
        end
    end
    local b = Resolve("ShardTransferImminentMinimizeButton")
    if b then pcall(G.SkinWidget, b, "arrowdown", G.Kit()) end
end

-- Menus. Modern Menu system (unit frame right-click, dropdowns): reskinned when a menu opens.
-- (Cosmetic only: the secure "togglemenu" path of unit frames is untouched.)
-- Blizzard_Menu's frames refuse CreateTexture / CreateFontString / CreateAnimationGroup (U1 1.2:
-- "Use of function 'CreateTexture' is disallowed"), so nothing is ever created ON them: their own
-- art is hidden and Formalize's own frames lie over them, a background covering the menu and a
-- highlight that follows the hovered row.
local covers = setmetatable({}, { __mode = "k" })
local function Cover(m)
    local c = covers[m]
    if c then return c end
    c = CreateFrame("Frame", nil, UIParent)
    c.FormalizeOwn = true
    c.menu = m
    c.hl = CreateFrame("Frame", nil, c)
    c.hl:Hide()
    c:SetScript("OnUpdate", function(self)
        local mm = self.menu
        if not (mm and mm.IsShown and mm:IsShown()) then self:Hide() end
    end)
    covers[m] = c
    return c
end
local function ShowCover(m, kit)
    local Y = St()
    local c = Cover(m)
    c:ClearAllPoints()
    c:SetPoint("TOPLEFT", m, "TOPLEFT", -2, 2)
    c:SetPoint("BOTTOMRIGHT", m, "BOTTOMRIGHT", 2, -2)
    pcall(c.SetFrameStrata, c, m:GetFrameStrata())
    pcall(c.SetFrameLevel, c, math.max(0, (m:GetFrameLevel() or 1) - 1))
    Y.Apply(c, "menu", kit, { scope = SCOPE })
    Y.Apply(c.hl, "menu.highlight", kit, { scope = SCOPE })
    c:Show()
    return c
end
local itemMenu = setmetatable({}, { __mode = "k" })   -- menu item -> its menu (side table)
local function MenuItem(b, kit, m)
    local Y = St()
    for _, r in ipairs({ b:GetRegions() }) do
        local ot = ObjType(r)
        if ot == "Texture" then
            local n = Y.DebugName(r):lower()
            local atlas = ""
            if r.GetAtlas then local ok, a = pcall(r.GetAtlas, r); if ok and type(a) == "string" then atlas = a:lower() end end
            if n:find("highlight", 1, true) or atlas:find("highlight", 1, true) or atlas:find("hilight", 1, true) then
                Y.StripRegion(r, SCOPE)
            end
        elseif ot == "FontString" and not m then
            Y.StyleText(r, kit, nil)   -- (the texts of the new menus refuse another font)
        end
    end
    if b.GetHighlightTexture then
        local ok, t = pcall(b.GetHighlightTexture, b)
        if ok and type(t) == "table" then Y.StripRegion(t, SCOPE) end
    end
    if m then
        itemMenu[b] = m
    else
        Y.Apply(b, "menu.highlight", kit, { scope = SCOPE, hidden = true })   -- (old dropdown lists allow it)
    end
    if not itemHooked[b] then
        itemHooked[b] = true
        St().OnHover(b, function(self)
            local c = itemMenu[self] and covers[itemMenu[self]]
            if c and G.on then
                c.hl:ClearAllPoints()
                c.hl:SetAllPoints(self)
                c.hl:Show()
            else
                local h = Y.Art(self, "menu.highlight")
                if h and G.on then h:Show() end
            end
            S.After(0.05, function() pcall(G.Menus) end)   -- a submenu may open
        end, function(self)
            local c = itemMenu[self] and covers[itemMenu[self]]
            if c then c.hl:Hide() end
            local h = Y.Art(self, "menu.highlight")
            if h then h:Hide() end
        end)
    end
end

local function IsMenu(f)
    return type(f) == "table" and (type(rawget(f, "GetMenuDescription")) == "function"
        or type(rawget(f, "SetMenuDescription")) == "function")
end

function G.Menu(m, kit)
    local Y = St()
    kit = kit or G.Kit()
    Y.StripBlizzard(m, { scope = SCOPE })
    for _, c in ipairs({ m:GetChildren() }) do
        if not IsOurs(c) then
            local ot = ObjType(c)
            if IsMenu(c) then
                G.Menu(c, kit)
            elseif ot == "Button" or ot == "CheckButton" then
                MenuItem(c, kit, m)
            elseif ot then
                -- the menu style's background frame
                Y.StripBlizzard(c, { scope = SCOPE })
            end
        end
    end
    ShowCover(m, kit)
end

function G.Menus()
    if not G.on then return end
    local kit = G.Kit()
    local man = G.manager
    if man and man.GetOpenMenu then
        local ok, m = pcall(man.GetOpenMenu, man)
        if ok and type(m) == "table" and m.GetObjectType then pcall(G.Menu, m, kit) end
    end
    -- submenus and other open menus
    if UIParent and UIParent.GetChildren then
        for _, c in ipairs({ UIParent:GetChildren() }) do
            if IsMenu(c) and c.IsShown and c:IsShown() then pcall(G.Menu, c, kit) end
        end
    end
end

-- Old UIDropDownMenu lists (DropDownList1..3).
function G.OldMenu(list)
    if not G.on or type(list) ~= "table" then return end
    local Y = St()
    local kit = G.Kit()
    local name = NameOf(list)
    if not name then return end
    for _, k in ipairs({ "Backdrop", "MenuBackdrop" }) do
        local o = _G[name .. k] or rawget(list, k)
        if type(o) == "table" then Y.StripRegion(o, SCOPE) end
    end
    Y.StripBlizzard(list, { scope = SCOPE })
    Y.Apply(list, "menu", kit, { scope = SCOPE })
    for j = 1, tonumber(UIDROPDOWNMENU_MAXBUTTONS) or 32 do
        local b = _G[name .. "Button" .. j]
        if type(b) ~= "table" then break end
        local hl = _G[name .. "Button" .. j .. "Highlight"]
        if type(hl) == "table" then Y.StripRegion(hl, SCOPE) end
        MenuItem(b, kit)
    end
end

local menusHooked = false
function G.HookMenus()
    if menusHooked or not hooksecurefunc then return end
    menusHooked = true
    if type(Menu) == "table" and type(Menu.GetManager) == "function" then
        local ok, man = pcall(Menu.GetManager)
        if ok and type(man) == "table" then
            G.manager = man
            for _, fn in ipairs({ "OpenMenu", "OpenContextMenu" }) do
                if type(man[fn]) == "function" then
                    pcall(hooksecurefunc, man, fn, function() S.After(0, function() pcall(G.Menus) end) end)
                end
            end
        end
    end
    -- (a menu that opens beside another one is never asked for at the manager)
    for _, n in ipairs({ "MenuStyle1Mixin", "MenuStyle2Mixin" }) do
        local mixin = rawget(_G, n)
        if type(mixin) == "table" and type(mixin.Generate) == "function" then
            pcall(hooksecurefunc, mixin, "Generate", function() S.After(0, function() pcall(G.Menus) end) end)
        end
    end
    if type(UnitPopup_OpenMenu) == "function" then
        pcall(hooksecurefunc, "UnitPopup_OpenMenu", function() S.After(0, function() pcall(G.Menus) end) end)
    end
    for i = 1, tonumber(UIDROPDOWNMENU_MAXLEVELS) or 3 do
        local list = _G["DropDownList" .. i]
        if type(list) == "table" and list.HookScript and not listHooked[list] then
            listHooked[list] = true
            list:HookScript("OnShow", function(self) pcall(G.OldMenu, self) end)
        end
    end
end

-- Forever's own windows (names containing "Legacy").
local lastScan = -1
function G.ScanLegacy()
    local now = GetTime and GetTime() or 0
    if lastScan >= 0 and now - lastScan < 1 then return end
    lastScan = now
    for name, v in pairs(_G) do
        if type(name) == "string" and type(v) == "table" and not tracked[v] and name:find("Legacy", 1, true) then
            local ok, isFrame = pcall(function()
                return v.GetObjectType ~= nil and v:GetObjectType() == "Frame" and v:GetParent() == UIParent
            end)
            if ok and isFrame then G.Track(v) end
        end
    end
end

-- The extra action and zone ability buttons: the ornament behind them goes, the button takes the kit's slot.
function G.ExtraButtons()
    if not G.on then return end
    local Y, kit = St(), G.Kit()
    local list = { Resolve("ExtraActionButton1") }
    local zone = Resolve("ZoneAbilityFrame")
    if zone then
        for _, k in ipairs({ "Style", "SpellButton" }) do
            local o = rawget(zone, k)
            if type(o) == "table" then if k == "Style" then Y.StripRegion(o, SCOPE) else list[#list + 1] = o end end
        end
    end
    local pool = zone and rawget(zone, "SpellButtonContainer")
    if type(pool) == "table" and pool.EnumerateActive then
        pcall(function() for b in pool:EnumerateActive() do list[#list + 1] = b end end)
    end
    if zone and not listHooked[zone] and hooksecurefunc and type(zone.UpdateDisplayedZoneAbilities) == "function" then
        listHooked[zone] = true
        pcall(hooksecurefunc, zone, "UpdateDisplayedZoneAbilities", function() S.After(0, function() pcall(G.ExtraButtons) end) end)
    end
    for _, b in ipairs(list) do
        local style = rawget(b, "style") or rawget(b, "Style")
        if type(style) == "table" then Y.StripRegion(style, SCOPE) end
        if not (InCombatLockdown() and IsProtected(b)) then G.SkinWidget(b, "slot", kit) end
    end
end

-- Hooks every window / tooltip / menu that exists now.
function G.HookAll()
    for _, n in ipairs(G.WINDOWS) do
        local f = Resolve(n)
        if f then G.Track(f) end
    end
    pcall(G.ScanLegacy)
    for _, n in ipairs(G.TOOLTIPS) do
        local t = Resolve(n)
        if t then pcall(G.Tooltip, t) end
    end
    pcall(G.MirrorTimers)
    pcall(G.Carriers)
    pcall(G.Countdowns)
    G.HookToasts()
    G.HookNotices()
    G.HookTipBars()
    G.HookFlyout()
    G.HookMenus()
    pcall(G.ExtraButtons)
end

-- After every change of the designs in use: on, off, or another kit.
function G.Refresh()
    local Y = St()
    if not Y then return end
    local on = Y.InUse()
    if on then
        Y.Resume(SCOPE)
        local kit = G.Kit()
        local changed = not G.on or kit ~= G.lastKit
        G.on = true
        G.lastKit = kit
        G.HookAll()
        if changed then
            for win in pairs(tracked) do
                if win:IsShown() then pcall(G.Reskin, win) end
            end
        end
    elseif G.on then
        G.on = false
        G.lastKit = nil
        Y.Release(SCOPE)
        pcall(Y.UpdateIconTabs)
        pcall(G.TabsHome)
    end
end

if hooksecurefunc and type(S.ApplyActive) == "function" then
    hooksecurefunc(S, "ApplyActive", function() pcall(G.Refresh) end)
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("ADDON_LOADED")
ev:RegisterEvent("PLAYER_REGEN_ENABLED")
pcall(ev.RegisterEvent, ev, "MIRROR_TIMER_START")
pcall(ev.RegisterEvent, ev, "START_TIMER")
pcall(ev.RegisterEvent, ev, "START_PLAYER_COUNTDOWN")
ev:SetScript("OnEvent", function(_, event)
    if event == "MIRROR_TIMER_START" then
        S.After(0, function() pcall(G.MirrorTimers) end)
        return
    end
    if event == "START_TIMER" or event == "START_PLAYER_COUNTDOWN" then
        S.After(0, function() pcall(G.Countdowns) end)   -- (the game makes the bar in the same moment)
        return
    end
    if event == "ADDON_LOADED" then
        if S.built then K.OnAddonLoaded() end
        if G.on then pcall(G.HookAll) end
    else
        if G.carriersWait then pcall(G.Carriers) end
        if K.waiting then
            K.waiting = false
            for t, f in pairs(owners) do
                if f.FormalizeSkinOn and t:IsShown() then K.Attach(f) end
            end
        end
        for f in pairs(queue) do
            queue[f] = nil
            if G.on and f:IsShown() then
                if tracked[f] then pcall(G.Reskin, f) else pcall(G.SkinTree, f) end
            end
        end
    end
end)
