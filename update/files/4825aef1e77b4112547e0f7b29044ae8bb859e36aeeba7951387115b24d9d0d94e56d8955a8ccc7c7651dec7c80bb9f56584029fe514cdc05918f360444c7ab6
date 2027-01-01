-- Formalize: what single windows of the game need besides the general reskin (Skins.lua, part 2). Each entry runs after its
-- window was reskinned, every time it shows. Only pictures and colours change; the controls stay the game's own and keep
-- working. Every name is looked up carefully: what a client doesn't have is left out.
local S = Formalize
local G = S.Skins.Generic
local SCOPE = "generic"
local E = {}
G.EXTRA = E
local weak = { __mode = "k" }
local done = setmetatable({}, weak)

local function Key(o, ...)
    for _, k in ipairs({ ... }) do
        if type(o) ~= "table" then return nil end
        o = rawget(o, k)
    end
    return type(o) == "table" and o or nil
end
local function Kit() return G.Kit() end

-- Art out of sight: a picture, or a whole frame of pictures (NineSlice). Never one that holds controls or texts, whatever its name.
local function Off(o)
    if type(o) == "table" and o.SetAlpha and S.Style.IsArt(o) then S.Style.StripRegion(o, SCOPE) end
end
local function OffKeys(o, ...) for _, k in ipairs({ ... }) do Off(Key(o, k)) end end
-- A page: its own art gone, one inset of the kit behind it.
local function Page(o, kit, inset)
    if type(o) ~= "table" or not o.GetObjectType then return end
    local Y = S.Style
    Y.StripBlizzard(o, { scope = SCOPE })
    OffKeys(o, "NineSlice", "Background", "BackgroundNineSlice", "MinimalBackground", "Border", "BorderFrame", "Bg", "InsetFrame")
    if inset then
        local ok, lvl = pcall(o.GetFrameLevel, o)
        Y.Apply(o, "inset", kit, { scope = SCOPE, level = ok and type(lvl) == "number" and math.max(0, lvl - 1) or nil })
    end
end
local function MaxMin(mm, kit)
    if type(mm) ~= "table" then return end
    S.Style.StripBlizzard(mm, { scope = SCOPE })
    local up, down = Key(mm, "MaximizeButton"), Key(mm, "MinimizeButton")
    if up then pcall(S.Style.SkinArrow, up, kit, "up", { scope = SCOPE }) end
    if down then pcall(S.Style.SkinArrow, down, kit, "down", { scope = SCOPE }) end
end
local function IconTabs(kit, ...)
    for _, t in ipairs({ ... }) do if type(t) == "table" then pcall(S.Style.SkinIconTab, t, kit, { scope = SCOPE }) end end
end
local function Tabs(kit, ...)
    for _, t in ipairs({ ... }) do if type(t) == "table" then pcall(S.Style.SkinTab, t, kit, { scope = SCOPE }) end end
end
local function Buttons(o, kit, ...)
    for _, k in ipairs({ ... }) do
        local b = Key(o, k)
        if b then pcall(S.Style.SkinButton, b, kit, { scope = SCOPE }) end
    end
end
-- fn runs after a function of the game (once hooked, only while a UI is in use), a moment later.
local function After(o, name, fn)
    local at = type(o) == "table" and o or _G
    if type(at[name]) ~= "function" or not hooksecurefunc then return end
    done[at] = done[at] or {}
    if done[at][name] then return end
    done[at][name] = true
    local waiting
    local function run()
        if waiting or not G.on then return end
        waiting = true
        S.After(0, function() waiting = nil if G.on then pcall(fn) end end)
    end
    if at == _G then pcall(hooksecurefunc, name, run) else pcall(hooksecurefunc, at, name, run) end
end

------------------------------------------------------------------ Character
-- The side tabs (Character, Reputation, Skills, Player vs. Player, Currency, Statistics) and those over the stats
-- (Character Status, Equipment Manager, Titles, Pet).
function E.CharacterFrame(win, kit)
    local Y = S.Style
    local mode = Key(win, "ModeTabs")
    if mode then
        Y.StripBlizzard(mode, { scope = SCOPE })
        for _, t in ipairs(Key(mode, "Tabs") or { mode:GetChildren() }) do IconTabs(kit, t) end
        IconTabs(kit, Key(mode, "CharacterTab"))
        for _, fn in ipairs({ "UpdateTabLayout", "UpdateTabs", "InitializeModeTabLayout" }) do After(win, fn, function() G.TabRow(win) end) end
    end
    local top = _G.PaperDollSidebarTabs
    if type(top) == "table" then
        Y.StripBlizzard(top, { scope = SCOPE })
        OffKeys(top, "DecorLeft", "DecorRight")
        for i = 1, 6 do IconTabs(kit, _G["PaperDollSidebarTab" .. i]) end
        for _, fn in ipairs({ "PaperDollFrame_UpdateSidebarTabs", "PaperDollFrame_SetSidebar", "PaperDollFrame_UpdateSidebarTabLayout" }) do
            After(nil, fn, function() Y.UpdateIconTabs() G.TabRow(win) end)
        end
    end
    for _, n in ipairs({ "ReputationFrame", "SkillsFrame", "StatisticsFrame" }) do
        local page = _G[n]
        if type(page) == "table" then
            Page(page, kit)
            for _, k in ipairs({ "ReputationDetailFrame", "SkillDetailFrame", "DetailFrame" }) do E.Detail(Key(page, k), kit) end
        end
    end
    for _, k in ipairs({ "RightPaneToggleButton", "LeftPaneToggleButton", "ExpandButton" }) do
        local b = Key(win, k)
        if b and not Y.Skinned(b) then pcall(Y.SkinArrow, b, kit, k:find("Left") and "left" or "right", { scope = SCOPE }) end
    end
    -- the class picture and the stone behind the stats, and what frames both halves of the window
    local function bare(o)
        for _, r in ipairs({ o:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Y.StripRegion(r, SCOPE) end end
    end
    for _, n in ipairs({ "CharacterFrameRightPaneHost", "CharacterFrameLeftPaneHost", "CharacterStatsPaneScrollBox", "CharacterStatsPanePetScrollBox" }) do
        local o = _G[n]
        if type(o) == "table" and o.GetRegions then
            bare(o)
            if n:find("PaneHost") then
                for _, c in ipairs({ o:GetChildren() }) do
                    if not Y.IsOwn(c) and c.GetRegions and not (c.GetName and c:GetName()) and select("#", c:GetChildren()) == 0 then bare(c) end   -- (the line between them)
                end
            end
        end
    end
    E.Side(win)
    E.Level(win)
    for _, n in ipairs({ "CharacterStatsPane", "CharacterModelScene", "CharacterModelFrame", "PaperDollInnerBorder" }) do
        local o = _G[n]
        if type(o) == "table" then OffKeys(o, "ClassBackground", "BackgroundOverlay", "Background") end
    end
    for _, n in ipairs({ "BackgroundTopLeft", "BackgroundTopRight", "BackgroundBotLeft", "BackgroundBotRight", "BackgroundOverlay" }) do
        Off(_G["CharacterModelFrame" .. n])
        Off(Key(_G.CharacterModelScene, n))
    end
    for _, n in ipairs({ "TopLeft", "TopRight", "BottomLeft", "BottomRight", "Left", "Right", "Top", "Bottom", "Bottom2" }) do Off(_G["PaperDollInnerBorder" .. n]) end
end

-- The button that folds the stats away belongs to the character's page alone.
function E.Side(win)
    local b, page = Key(win, "RightPaneToggleButton"), _G.PaperDollFrame
    if not b or type(page) ~= "table" then return end
    local function set()
        if not (InCombatLockdown() and b.IsProtected and b:IsProtected()) then b:SetShown(not G.on or page:IsShown() == true) end
    end
    if not done[b] then
        done[b] = {}
        for _, sc in ipairs({ "OnShow", "OnHide" }) do pcall(page.HookScript, page, sc, set) end
    end
    set()
end
-- "Level 12 Warrior" stands behind the name in the title, however long the name is.
function E.Level(win)
    local fs = G.TitleNow(win)
    if not G.on or not fs or not fs.GetStringWidth then return end
    local function num(v) return type(v) == "number" and not (issecretvalue and issecretvalue(v)) and v or nil end
    local wide, box = num(fs:GetStringWidth()), num(fs:GetWidth()) or 0
    if not wide then return end
    local j = fs.GetJustifyH and fs:GetJustifyH() or "LEFT"
    local x = j == "CENTER" and (math.max(box, wide) + wide) / 2 or j == "RIGHT" and math.max(box, wide) or wide
    for host, text in pairs({ PaperDollLevelInfo = "CharacterLevelText", PaperDollPetLevelInfo = "PetCharacterLevelText" }) do
        local h, t = _G[host], _G[text]
        if type(h) == "table" and type(t) == "table" and not (InCombatLockdown() and h.IsProtected and h:IsProtected()) then
            h:ClearAllPoints()
            h:SetPoint("LEFT", fs, "LEFT", x + 10, 0)
            t:ClearAllPoints()
            t:SetPoint("LEFT", h, "LEFT", 0, 0)
            if t.SetJustifyH then t:SetJustifyH("LEFT") end
        end
    end
end
function G.Titled(win) if win == _G.CharacterFrame then E.Level(win) end end

E.InspectFrame = function(win, kit)
    local mode = Key(win, "ModeTabs")
    if not mode then return end
    S.Style.StripBlizzard(mode, { scope = SCOPE })
    for _, t in ipairs(Key(mode, "Tabs") or { mode:GetChildren() }) do IconTabs(kit, t) end
    for _, fn in ipairs({ "UpdateTabs", "InitializeModeTabLayout" }) do After(win, fn, function() G.TabRow(win) end) end
end

-- The lists of reputations, skills and statistics: a group is a bar of the kit with a sign that says whether it is open, a
-- line has its texts in the kit's font and its progress as our bar.
local function Texts(o, kit)
    if type(o) ~= "table" or not o.GetRegions then return end
    for _, r in ipairs({ o:GetRegions() }) do
        if r.GetObjectType and r:GetObjectType() == "FontString" then G.Ink(r) end
    end
end
local bars = setmetatable({}, weak)
local PLAIN = "Interface\\Buttons\\WHITE8X8"
function E.Bar(bar, kit, ownColour)
    if type(bar) ~= "table" or not bar.GetRegions then return end
    if bar.GetStatusBarTexture and bar.GetObjectType and bar:GetObjectType() == "StatusBar" then return G.StatusBar(bar, kit) end
    local Y, fill, area = S.Style, Key(bar, "Fill"), Key(bar, "FillArea")
    if not fill then return end
    for _, r in ipairs({ bar:GetRegions() }) do
        if r ~= fill and r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end
    end
    if area and area.GetRegions then for _, r in ipairs({ area:GetRegions() }) do if r ~= fill and r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end end end
    if Key(bar, "Mask") and fill.RemoveMaskTexture then pcall(fill.RemoveMaskTexture, fill, bar.Mask) end
    local function paint()
        if not G.on then return end
        pcall(fill.SetTexture, fill, PLAIN)
        if not ownColour then pcall(fill.SetVertexColor, fill, Y.Color(Kit(), "accent")) end
    end
    paint()
    Y.Apply(bar, "slider.track", kit, { scope = SCOPE, levelOffset = -1, anchor = function(art)
        local at = area or bar
        art:SetPoint("LEFT", at, "LEFT", -1, 0)
        art:SetPoint("RIGHT", at, "RIGHT", 1, 0)
        local h = fill:GetHeight()
        art:SetHeight((type(h) == "number" and not (issecretvalue and issecretvalue(h)) and h > 2 and h or 10) + 2)
    end })
    Texts(bar, kit)
    if not bars[bar] then
        bars[bar] = true
        if bar.UpdateBarColor and hooksecurefunc then pcall(hooksecurefunc, bar, "UpdateBarColor", paint) end
    end
end
-- Is a group closed? The row's own data says so; the names of its pictures only help out.
local function Closed(row)
    local function of(t)
        if type(t) ~= "table" then return nil end
        if t.isCollapsed ~= nil then return t.isCollapsed == true end
        if t.isHeaderExpanded ~= nil then return t.isHeaderExpanded ~= true end
    end
    local node = Key(row, "treeNode")
    if node and node.IsCollapsed then local ok, v = pcall(node.IsCollapsed, node) if ok then return v == true end end
    local v = of(rawget(row, "elementData"))
    if v == nil and row.GetElementData then
        local ok, d = pcall(row.GetElementData, row)
        if ok and type(d) == "table" then
            v = of(d)
            if v == nil and d.IsCollapsed then local good, c = pcall(d.IsCollapsed, d) if good then v = c == true end end
            if v == nil then v = of(d.factionData) end
            if v == nil then v = of(d.data) end
        end
    end
    return v
end
local signs = setmetatable({}, weak)   -- row -> { open, closed, on }
local function Sign(row, at, kit)
    local Y = S.Style
    local s = signs[row]
    if not s then
        local host = CreateFrame("Frame", nil, row)
        Y.Own(host)
        host:SetSize(16, 16)
        local r, g, b = Y.Color(kit, "text")
        s = { host = host, open = Y.Glyph(host, "minus", r, g, b, 1, 0.8), closed = Y.Glyph(host, "plus", r, g, b, 1, 0.8) }
        signs[row] = s
        local again = function() S.After(0, function() if G.on then Sign(row, at, Kit()) end end) end
        pcall(row.HookScript, row, "OnClick", again)
        pcall(row.HookScript, row, "OnMouseUp", again)
        if at.HookScript then pcall(at.HookScript, at, "OnClick", again) end
        if at.RefreshIcon and hooksecurefunc then pcall(hooksecurefunc, at, "RefreshIcon", again) end
    end
    s.host:ClearAllPoints()
    s.host:SetPoint("CENTER", at, "CENTER", 0, 0)
    local shut = Closed(row) == true
    s.open:SetShown(not shut)
    s.closed:SetShown(shut)
    s.host:Show()
    return s
end
E.Signs = signs
local rowsHooked = setmetatable({}, weak)
function E.Row(row, kit)
    if type(row) ~= "table" or not row.GetRegions or (InCombatLockdown() and row.IsProtected and row:IsProtected()) then return end
    local Y = S.Style
    local toggle, state = Key(row, "ToggleCollapseButton"), Key(row, "StateIcon")
    local content = Key(row, "Content")
    local head = toggle ~= nil or state ~= nil or (Key(row, "Middle") ~= nil and not content)
    Y.StripBlizzard(row, { scope = SCOPE, widget = true })
    if state then Off(state) end
    Texts(row, kit)
    if head then
        Y.Apply(row, "row", kit, { scope = SCOPE })
        if toggle then
            Y.StripBlizzard(toggle, { scope = SCOPE, widget = true })
            for _, r in ipairs({ toggle:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end end
        end
        Sign(row, toggle or state or Key(row, "Right"), kit)
    end
    if content then
        local hl = Key(content, "BackgroundHighlight")
        if hl then Off(hl) end
        for _, r in ipairs({ content:GetRegions() }) do
            if r.GetObjectType and r:GetObjectType() == "Texture" and not Y.IsIcon(r) then Off(r) end
        end
        Texts(content, kit)
        E.Bar(Key(content, "ReputationBar"), kit, true)
        E.Bar(Key(content, "SkillsBar"), kit)
        local war = Key(content, "AtWarIndicator") or Key(content, "AccountWideIcon")
        if war and S.Style.IsStripped(war) then Y.Unstrip(war) end
    end
    Y.Apply(row, "menu.highlight", kit, { scope = SCOPE, hidden = true })
    if not rowsHooked[row] then
        rowsHooked[row] = true
        Y.OnHover(row, function(self) local h = Y.Art(self, "menu.highlight") if h and G.on then h:Show() end end,
            function(self) local h = Y.Art(self, "menu.highlight") if h then h:Hide() end end)
    end
end
for _, n in ipairs({ "ReputationFrame", "SkillsFrame", "StatisticsFrame" }) do G.ROWS[n] = { E.Row, true } end
-- What is told about the line picked.
function E.Detail(o, kit)
    if not o then return end
    Page(o, kit)
    OffKeys(o, "Divider", "BackgroundArt")
    Texts(o, kit)
    E.Bar(Key(o, "StandingBar"), kit, true)
    E.Bar(Key(o, "RankBar"), kit)
    local d = Key(o, "Description")
    if d and d.GetFontString then local ok, fs = pcall(d.GetFontString, d) if ok and type(fs) == "table" then G.Ink(fs) end end
    local pools = Key(o, "rowPools")
    if pools and pools.EnumerateActive then
        pcall(function()
            for r in pools:EnumerateActive() do
                OffKeys(r, "Background", "IconSlot")
                Texts(r, kit)
            end
        end)
    end
end

------------------------------------------------------------------ Friends
-- "Invite to group" behind a friend: a button of the kit with a plus. The friends lists are the game's own to run: nothing here
-- but paint, put on again each time the game fills a line (Style.lua Y.Quiet).
local invites = setmetatable({}, weak)
local function Invite(b, kit)
    if type(b) ~= "table" or not b.GetRegions then return end
    local Y = S.Style
    for _, r in ipairs({ b:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Y.StripRegion(r, SCOPE) end end
    local a = Y.Apply(b, "button", kit, { scope = SCOPE }) or Y.Art(b, "button")
    Y.Apply(b, "button.hover", kit, { scope = SCOPE, hidden = true })
    if not a then return end
    if not invites[b] then
        local r, g, bl = Y.Color(kit, "text")
        invites[b] = Y.Glyph(a, "plus", r, g, bl, 1, 0.5)
        Y.OnHover(b, function(self)
            local ok, en = pcall(self.IsEnabled, self)
            local h = Y.Art(self, "button.hover")
            if h and G.on and (not ok or en) then h:Show() end
        end, function(self)
            local h = Y.Art(self, "button.hover")
            if h then h:Hide() end
        end)
    end
    local ok, en = pcall(b.IsEnabled, b)
    a:SetAlpha((not ok or en) and 1 or 0.45)
end
local function Card(card, kit)
    if type(card) ~= "table" or not card.GetRegions then return end
    local Y = S.Style
    Y.Quiet(card)
    if Key(card, "Background") then Y.StripRegion(Key(card, "Background"), SCOPE) end
    if card.GetHighlightTexture then
        local ok, t = pcall(card.GetHighlightTexture, card)
        if ok and type(t) == "table" then Y.StripRegion(t, SCOPE) end
    end
    Y.Apply(card, "inset", kit, { scope = SCOPE })
    Invite(Key(card, "PartyButton") or Key(card, "travelPassButton"), kit)
end
function E.Friend(row, kit)
    S.Style.Quiet(row)
    Invite(Key(row, "travelPassButton"), kit)
end
G.ROWS.FriendsListFrame = { E.Friend, true, true }
function E.FriendsFrame(win, kit)
    Off(_G.FriendsFrameIcon)
    local head = Key(win, "FriendsTabHeader")
    if head and Key(head, "TabSystem") then Tabs(kit, unpack(Key(head, "TabSystem", "tabs") or {})) end
end

-- The Social window of the newer clients. Only the parts named here are ours: its lists and their lines stay the game's.
-- The cards (friends, recent allies, requests) are painted after the game filled them.
local PAGES = { "FriendsList", "RecentAlliesList", "QuickJoinFrame", "FriendRequestsList", "RecruitAFriendFrame" }
local cards = {}   -- mixin of a card -> hooked
function E.SocialCards()
    if not hooksecurefunc then return end
    local found = {}
    for k, v in pairs(_G) do
        if type(k) == "string" and k:find("SocialCardMixin$") and type(v) == "table" and type(rawget(v, "Initialize")) == "function" then found[#found + 1] = v end
    end
    for _, m in ipairs(found) do
        if not cards[m] then
            cards[m] = true
            pcall(hooksecurefunc, m, "Initialize", function(card) if G.on then pcall(Card, card, G.Kit()) end end)
        end
    end
end
function E.SocialUIFrame(win, kit)
    local Y = S.Style
    OffKeys(win, "TopFade", "BottomFade", "TopTileStreaks")
    local skip = {}
    for _, k in ipairs(PAGES) do
        local page = Key(win, k)
        if page then
            skip[page] = true
            for _, l in ipairs({ "ScrollBox", "ScrollBar" }) do if Key(page, l) then Y.Quiet(Key(page, l)) end end
            OffKeys(page, "TopDivider", "BottomDivider")
            Buttons(page, kit, "ActionButton")
            local bar = Key(page, "FilterBar")
            if bar then
                if Key(bar, "SearchBar") then pcall(Y.SkinEditBox, Key(bar, "SearchBar"), kit, { scope = SCOPE }) end
                if Key(bar, "SearchFilterDropdown") then pcall(Y.SkinDropdown, Key(bar, "SearchFilterDropdown"), kit, { scope = SCOPE }) end
            end
            if Key(page, "ScrollBar") then pcall(Y.SkinScrollBar, Key(page, "ScrollBar"), kit, { scope = SCOPE }) end
        end
    end
    local raid = Key(win, "RaidFrame")
    if raid then skip[raid] = true; G.Walk(raid, kit, 0) end
    local net = Key(win, "BattleNetBar")
    if net then
        skip[net] = true
        OffKeys(net, "Background")
        local cc = Key(net, "ControlsContainer")
        OffKeys(cc, "BattleNetBackground")
        if Key(cc, "OnlineStatusDropdown") then pcall(Y.SkinDropdown, Key(cc, "OnlineStatusDropdown"), kit, { scope = SCOPE }) end
        local more = Key(cc, "BattleNetMenuButton")
        if more then pcall(Y.SkinButton, more, kit, { scope = SCOPE, keep = { Key(more, "Icon") } }) end
    end
    -- its tabs, wherever they hang
    local function tabs(o, depth)
        if not o.GetChildren then return end
        for _, c in ipairs({ o:GetChildren() }) do
            if type(c) == "table" and c.GetObjectType and not skip[c] and not G.IsOurs(c) and not G.HandsOff(c, kit) then
                local was = Y.Skinned(c)
                local kind = G.Classify(c)
                if kind == "icontab" or (was and was.kind == "nametab") then IconTabs(kit, c)
                elseif kind == "tab" then Tabs(kit, c)
                elseif kind == nil and depth < 2 then tabs(c, depth + 1) end
            end
        end
    end
    tabs(win, 0)
    E.SocialCards()
end
do  -- (before the first card is made: it copies its functions then)
    local ev = CreateFrame("Frame")
    ev:RegisterEvent("ADDON_LOADED")
    ev:RegisterEvent("PLAYER_LOGIN")
    ev:SetScript("OnEvent", function(_, event, name)
        if event == "PLAYER_LOGIN" or name == "Blizzard_SocialUI" then pcall(E.SocialCards) end
    end)
end

------------------------------------------------------------------ Group finder
-- The eye over the title is a button of its own over the window's corner: out of sight, and nothing to click there.
function E.LFGParentFrame(win, kit)
    local eye = _G.LFGParentFramePortrait
    if type(eye) == "table" and eye.SetAlpha then
        S.Style.StripRegion(eye, SCOPE)
        if eye.EnableMouse then pcall(eye.EnableMouse, eye, false) end
    end
    IconTabs(kit, Key(win, "ListingTab"), Key(win, "BrowsingTab"), Key(win, "WhoListingTab"))
    for _, n in ipairs({ "LFGListingFrame", "LFGBrowseFrame", "LFGWhoListFrame", "LFGListingFrameCategoryView", "LFGListingFrameActivityView", "LFGListingFrameLockedView" }) do
        Texts(_G[n], kit)
    end
end
-- The players found: "Invite" looks like the one of the friends.
G.ROWS.LFGWhoListFrame = { function(row, kit) Invite(Key(row, "InviteButton"), kit) end }

------------------------------------------------------------------ Guild and communities
-- Nothing behind the list of members at the right, neither the game's nor ours.
function E.CommunitiesFrame(win)
    local Y, list = S.Style, Key(win, "MemberList")
    if not list then return end
    if Key(list, "WatermarkFrame", "Watermark") then Y.StripRegion(Key(list, "WatermarkFrame", "Watermark"), SCOPE) end
    OffKeys(Key(list, "ScrollBar"), "Background")
    OffKeys(Key(list, "InsetFrame"), "Bg", "NineSlice")
    E.NoGround(list, 2)
end
-- No plate of the kit behind a frame and what is in it: pictures, texts and controls stay.
local PLATE = { row = true, slot = true, inset = true, panel = true }
function E.NoGround(o, depth)
    local Y = S.Style
    if type(o) ~= "table" or not o.GetChildren or Y.IsOwn(o) then return end
    local s = Y.Skinned(o)
    local ok, w = pcall(o.GetWidth, o)
    local wide = ok and type(w) == "number" and not (issecretvalue and issecretvalue(w)) and w > 90
    if not s or (PLATE[s.kind] and wide) then
        for part, a in pairs(Y.Arts(o)) do
            if part ~= "button.hover" and part ~= "slider.track" then a:SetAlpha(0) end
        end
    end
    if depth > 0 then for _, c in ipairs({ o:GetChildren() }) do E.NoGround(c, depth - 1) end end
end

------------------------------------------------------------------ Collections
-- The pet journal's right half: no ground of ours behind it.
function E.CollectionsJournal()
    local j = _G.PetJournal
    if type(j) ~= "table" then return end
    for _, k in ipairs({ "RightInset", "PetCardInset", "PetCard", "loadoutBorder", "Loadout", "SpellSelect" }) do E.NoGround(Key(j, k), 3) end
    if not done[j] then
        done[j] = {}
        pcall(j.HookScript, j, "OnShow", function() S.After(0.06, function() if G.on then pcall(E.CollectionsJournal) end end) end)
    end
end

function E.LegacySystemFrame(win, kit) IconTabs(kit, Key(win, "LegacyRewardTrackTab"), Key(win, "LegacyChallengeTab"), Key(win, "LegacyTreeTab")) end
-- The pages of a boss: named tabs at the window's right.
function E.EncounterJournal(win, kit)
    local info = Key(win, "encounter", "info") or _G.EncounterJournalEncounterFrameInfo
    for _, k in ipairs({ "overviewTab", "lootTab", "bossTab", "modelTab" }) do
        local t = Key(info, k)
        if t then pcall(S.Style.SkinNameTab, t, kit, S.Style.TabName(t) or k, { scope = SCOPE }) end
    end
end

------------------------------------------------------------------ The game menu
function E.GameMenuFrame(win, kit)
    local designed = S.Skins.OwnerOf(win) ~= nil
    OffKeys(win, "Border", "NineSlice", "Bg")
    local head = Key(win, "Header")
    if head then
        for _, r in ipairs({ head:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end end
        if designed and Key(head, "Text") then S.Style.StripRegion(head.Text, SCOPE) end
    end
end

------------------------------------------------------------------ Spellbook and talents
function E.PlayerSpellsFrame(win, kit)
    MaxMin(Key(win, "MaximizeMinimizeButton") or Key(win, "MaxMinButtonFrame") or Key(win, "MaximizeMinimizeFrame"), kit)
    local book = Key(win, "SpellBookFrame")
    if book then
        OffKeys(book, "BookBGLeft", "BookBGRight", "BookBGHalved", "TopBar", "BookCornerFlipbook", "Bookmark")
        local helpers = Key(book, "AssistedCombatRotationSpellFrame")
        if helpers then S.Style.StripBlizzard(helpers, { scope = SCOPE }) end
        for _, v in ipairs({ "View1", "View2" }) do
            local page = Key(book, "PagedSpellsFrame", v)
            if page then S.Style.StripBlizzard(page, { scope = SCOPE }) end
        end
        for _, sys in ipairs({ Key(win, "TabSystem") or false, Key(win, "TalentsFrame", "TabSystem") or false }) do
            if sys then Tabs(kit, unpack(Key(sys, "tabs") or {})) end
        end
        -- one tab for each line of skills: small pictures the game lays out in a row, each with a name. Each gets its name on
        -- it and its own place under the window (G.TabRow). The game makes them anew and lays them out again as it likes.
        local cats = Key(book, "CategoryTabSystem")
        if cats then
            G.RIGHTSETS[cats] = true
            local function dress() IconTabs(Kit(), unpack(Key(cats, "tabs") or {})) end
            dress()
            for _, fn in ipairs({ "AddTab", "AddIconTab", "RemoveAllTabs", "SetTabShown" }) do After(cats, fn, function() dress() G.TabRow(win) end) end
            After(cats, "Layout", function()
                for _, t in ipairs(Key(cats, "tabs") or {}) do
                    if select(2, t:GetPoint(1)) ~= win then return G.TabRow(win) end
                end
            end)
            done[cats] = done[cats] or {}
            if not done[cats].size then
                done[cats].size = true
                pcall(win.HookScript, win, "OnSizeChanged", function() if G.on then G.TabsLater(win) end end)
            end
        end
    end
    local talents = Key(win, "TalentsFrame")
    if talents then
        OffKeys(talents, "BottomBar", "Background", "ClassBackground", "BackgroundBorder", "OverlayBackgroundRight", "OverlayBackgroundMid")
        -- the search field and the button beside it: a button's width further left, once
        local box, more = Key(talents, "SearchBox"), Key(talents, "SearchOptionsDropdown")
        if box and more and not done[box] and not (InCombatLockdown() and box.IsProtected and box:IsProtected()) then
            local by = more:GetWidth()
            if type(by) == "number" and not (issecretvalue and issecretvalue(by)) and by > 1 then
                local function follows(a, b)
                    for i = 1, a:GetNumPoints() or 0 do local _, rel = a:GetPoint(i) if rel == b then return true end end
                    return false
                end
                local move = follows(more, box) and { box } or follows(box, more) and { more } or { box, more }
                for _, o in ipairs(move) do
                    local at = {}
                    for i = 1, o:GetNumPoints() or 0 do at[i] = { o:GetPoint(i) } end
                    if #at > 0 then
                        o:ClearAllPoints()
                        for _, p in ipairs(at) do o:SetPoint(p[1], p[2], p[3], (p[4] or 0) - by, p[5] or 0) end
                    end
                end
                done[box], done[more] = {}, {}
            end
        end
    end
    G.TabSet(win, Key(win, "TabSystem"), false)
    if talents then G.TabSet(win, Key(talents, "TabSystem"), true) end
end
E.SpellBookFrame = function(win, kit)
    MaxMin(Key(win, "MaximizeMinimizeButton") or Key(win, "MaxMinButtonFrame"), kit)
end

------------------------------------------------------------------ Professions
-- Every text of a page in sight: what holds one is never art, whatever it is called, and none is dark on dark.
local function InSight(o, kit, depth)
    if type(o) ~= "table" or not o.GetRegions then return false end
    local Y, any = S.Style, false
    for _, r in ipairs({ o:GetRegions() }) do
        if r.GetObjectType and r:GetObjectType() == "FontString" and not Y.IsOwn(r) then
            if Y.IsStripped(r) then Y.Unstrip(r) end
            G.Ink(r)
            any = true
        end
    end
    if depth < 6 and o.GetChildren then
        for _, c in ipairs({ o:GetChildren() }) do if not Y.IsOwn(c) and InSight(c, kit, depth + 1) then any = true end end
    end
    if any and Y.IsStripped(o) then Y.Unstrip(o) end
    return any
end
local function Professions(win, kit)
    local Y = S.Style
    MaxMin(Key(win, "MaximizeMinimize") or Key(win, "MaximizeMinimizeButton"), kit)
    local crafting = Key(win, "CraftingPage")
    if crafting then
        local form = Key(crafting, "SchematicForm")
        -- the recipe picked: its materials and quality on one inset of the kit
        Page(form, kit, true)
        Page(Key(form, "Details"), kit)
        Page(Key(crafting, "RecipeList"), kit, true)
        Page(Key(crafting, "CraftingOutputLog"), kit)
        Page(Key(crafting, "GuildFrame"), kit)
        Buttons(crafting, kit, "CreateButton", "CreateAllButton", "ViewGuildCraftersButton")
        if form then
            for _, fn in ipairs({ "Init", "Refresh", "SetNineSlice", "UpdateRecipeInfo" }) do After(form, fn, function() Page(form, Kit(), true) InSight(form, Kit(), 0) end) end
        end
        InSight(crafting, kit, 0)
    end
    local tree = Key(win, "SpecPage")
    if tree then
        OffKeys(tree, "PanelFooter", "TopDivider", "VerticalDivider")
        Page(Key(tree, "DetailedView"), kit)
        Buttons(tree, kit, "ViewTreeButton", "UnlockTabButton", "ApplyButton", "ViewPreviewButton", "BackToFullTreeButton", "BackToPreviewButton")
    end
    local orders = Key(win, "OrdersPage") or Key(win, "OrderView")
    if orders then Page(orders, kit) Page(Key(orders, "BrowseFrame"), kit) Page(Key(orders, "OrderView"), kit) end
    G.TabSet(win, Key(win, "TabSystem"), false)
    Y.UpdateIconTabs()
end
E.ProfessionsFrame, E.TradeSkillFrame = Professions, Professions
-- The professions book: what it tells about each profession is written for its parchment (dark, and for one not learned nearly
-- the colour of our background): every text of it in the kit's own colour, whatever the game sets.
local BOOK = { "PrimaryProfession1", "PrimaryProfession2", "SecondaryProfession1", "SecondaryProfession2", "SecondaryProfession3" }
local function BookTexts(o, kit, depth)
    if type(o) ~= "table" or not o.GetRegions then return end
    local Y = S.Style
    for _, r in ipairs({ o:GetRegions() }) do
        if r.GetObjectType and r:GetObjectType() == "FontString" then
            if Y.IsStripped(r) then Y.Unstrip(r) end
            G.Ink(r)
            Y.Readable(r, kit, SCOPE)
        end
    end
    if depth < 3 and o.GetChildren then for _, c in ipairs({ o:GetChildren() }) do BookTexts(c, kit, depth + 1) end end
end
local function Book()
    local win, kit, Y = _G.ProfessionsBookFrame, Kit(), S.Style
    if type(win) ~= "table" then return end
    for _, n in ipairs({ "ProfessionsBookPage1", "ProfessionsBookPage2" }) do Off(_G[n]) end
    local host = Key(win, "ProfessionsContentFrame")
    for _, n in ipairs(BOOK) do
        local row = Key(host, n) or Key(win, n) or _G[n]
        if type(row) == "table" and row.GetRegions then
            if Y.IsStripped(row) then Y.Unstrip(row) end
            BookTexts(row, kit, 0)
        end
    end
end
E.ProfessionsBookFrame = function(win, kit)
    MaxMin(Key(win, "MaximizeMinimize"), kit)
    Book()
    After(nil, "ProfessionsBookFrame_Update", Book)
    After(win, "Update", Book)
end

------------------------------------------------------------------ The game's settings
function E.SettingsPanel(win, kit)
    local Y = S.Style
    -- the frame's art; its name stays in place, unseen, where the design has one (the X belongs to the same frame)
    local slice = Key(win, "NineSlice")
    if slice then
        for _, r in ipairs({ slice:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end end
        if S.Skins.OwnerOf(win) and Key(slice, "Text") then Y.StripRegion(slice.Text, SCOPE) end
    end
    OffKeys(win, "Bg", "Background")
    local tabs = { Key(win, "GameTab"), Key(win, "AddOnsTab") }
    Buttons(win, kit, "ApplyButton", "CloseButton")   -- (this CloseButton says "Close": Skins.lua finds the X)
    Tabs(kit, Key(win, "GameTab"), Key(win, "AddOnsTab"))
    After(win, "SetCurrentCategory", function() for _, t in pairs(tabs) do Y.UpdateTab(t) end end)
    Page(Key(win, "CategoryList"), kit, true)
    Page(Key(win, "Container"), kit, true)
    local list = Key(win, "Container", "SettingsList")
    if list then
        Page(list, kit)
        local head = Key(list, "Header")
        if head then
            Buttons(head, kit, "DefaultsButton")
            Y.StyleText(Key(head, "Title"), kit, "text")
        end
    end
end

------------------------------------------------------------------ Auction house, crafting orders
-- Their tabs don't know which one is open: the window does (what it shows, or which page is up).
local function States(win, kit, tabs, fns, state)
    local Y = S.Style
    local function again() for _, t in pairs(tabs) do Y.UpdateTab(t) end end
    for i, t in pairs(tabs) do Y.TabState[t] = function(o) return state(o, i) end end
    Tabs(kit, unpack(tabs))
    for _, fn in ipairs(fns) do After(win, fn, again) end
    again()
end
local function Shown(o) return type(o) == "table" and o.IsShown and o:IsShown() == true end
function E.AuctionHouseFrame(win, kit)
    local tabs = Key(win, "Tabs")
    if not tabs then return end
    States(win, kit, tabs, { "SetDisplayMode" }, function(t)
        if type(win.GetDisplayMode) ~= "function" or t.displayMode == nil then return nil end
        local mode = win:GetDisplayMode()
        if mode == t.displayMode then return true end
        -- (what is being sold has a page for each kind of thing: they all belong to "Sell")
        local modes = _G.AuctionHouseFrameDisplayMode
        if type(modes) == "table" and t.displayMode == modes.ItemSell then
            return Shown(Key(win, "ItemSellFrame")) or Shown(Key(win, "CommoditiesSellFrame")) or Shown(Key(win, "WoWTokenSellFrame"))
        end
        return false
    end)
end
function E.ProfessionsCustomerOrdersFrame(win, kit)
    local tabs = Key(win, "Tabs")
    if not tabs then return end
    States(win, kit, tabs, { "SelectMode" }, function(_, i)
        local browse, mine = Key(win, "BrowseOrders"), Key(win, "MyOrdersPage")
        if not browse or not mine or i > 2 then return nil end
        if i == 1 then return Shown(browse) end
        return Shown(mine)
    end)
end

------------------------------------------------------------------ Ready check, notices, choices
-- The whole window is on a child which the game hides for the one who asked: a background of ours alone would stay as an
-- empty block in the middle of the screen, for that player only.
function E.ReadyCheckFrame(win)
    local body = _G.ReadyCheckListenerFrame
    if type(body) ~= "table" or not body.HookScript then return end
    local function follow()
        local a = Shown(body) and 1 or 0
        local mine, panel = S.Skins.OwnerOf(win), S.Style.Art(win, "panel")
        if mine then mine:SetAlpha(a) end
        if panel then panel:SetAlpha(a) end
    end
    if not done[body] then
        done[body] = {}
        body:HookScript("OnShow", follow)
        body:HookScript("OnHide", follow)
    end
    follow()
end
-- (a friend who comes online)
function E.BNToastFrame(win) G.NoGlow(win) end
-- The game dresses every choice again each time it has new ones.
function E.PlayerChoiceFrame(win)
    for _, fn in ipairs({ "SetupOptions", "SetupOptionsAsGrid", "SetupFrame" }) do
        After(win, fn, function() if win:IsShown() then S.Style.StripBlizzard(win, { scope = SCOPE }) G.Walk(win, Kit(), 0) end end)
    end
end

------------------------------------------------------------------ Chat
function E.ChatConfigFrame(win, kit)
    -- every box is a frame of its own with settings in it: one inset each
    for _, n in ipairs({ "ChatConfigCategoryFrame", "ChatConfigBackgroundFrame" }) do Page(_G[n], kit, true) end
    local tabs = {}
    for i = 1, 8 do tabs[#tabs + 1] = _G["CombatConfigTab" .. i] end
    Tabs(kit, unpack(tabs))
    for i = 1, 10 do
        local b = _G["ChatConfigCategoryFrameButton" .. i]
        if type(b) == "table" then S.Style.SkinRow(b, kit, { scope = SCOPE }) end
    end
end

-- The list of channels: its headings and lines are buttons of the game with pictures of their own.
local function Channels()
    local kit, Y = Kit(), S.Style
    local list = Key(_G.ChannelFrame, "ChannelList")
    if not list then return end
    Page(list, kit)
    local child = Key(list, "Child") or (list.GetScrollChild and list:GetScrollChild())
    if type(child) ~= "table" then return end
    for _, b in ipairs({ child:GetChildren() }) do
        if b.GetObjectType and b:GetObjectType() == "Button" then
            for _, get in ipairs({ "GetNormalTexture", "GetPushedTexture" }) do
                local ok, t = pcall(b[get], b)
                if ok and type(t) == "table" then Off(t) end
            end
            for _, r in ipairs({ b:GetRegions() }) do if G.ArtFile(r) then Off(r) end end
            Y.SkinRow(b, kit, { scope = SCOPE })
            if Key(b, "Collapsed") or Key(b, "CollapsedTexture") then Y.Apply(b, "row", kit, { scope = SCOPE }) end
        end
    end
end
function E.ChannelFrame(win, kit)
    Page(Key(win, "LeftInset"), kit, true)
    Page(Key(win, "RightInset"), kit, true)
    Page(Key(win, "ChannelRoster"), kit)
    Buttons(win, kit, "NewButton", "SettingsButton")
    Channels()
    After(Key(win, "ChannelList"), "Update", Channels)
end

------------------------------------------------------------------ Talking to somebody, quests
-- The answers and quests of an NPC are lines of a list (Skins.lua "row"); the greeting is a text in the same list.
local function Talk(box)
    if type(box) ~= "table" or not box.ForEachFrame then return end
    local kit = Kit()
    pcall(box.ForEachFrame, box, function(row)
        local ok, ot = pcall(row.GetObjectType, row)
        if ok and ot == "Button" then S.Style.SkinRow(row, kit, { scope = SCOPE })
        elseif ok then
            S.Style.Readable(Key(row, "GreetingText"), kit, SCOPE)
            for _, r in ipairs({ row:GetRegions() }) do
                if r.GetObjectType and r:GetObjectType() == "FontString" then S.Style.Readable(r, kit, SCOPE) end
            end
        end
    end)
end
function E.GossipFrame(win)
    local box = Key(win, "GreetingPanel", "ScrollBox")
    OffKeys(win, "Background")
    Off(_G.GossipFrameBg)
    if not box then return end
    Talk(box)
    After(box, "Update", function() Talk(box) end)
end

-- The texts of a quest: headings in the accent, the rest in the kit's colour.
local HEADS = { "QuestInfoTitleHeader", "QuestInfoDescriptionHeader", "QuestInfoObjectivesHeader" }
local BODY = { "QuestInfoDescriptionText", "QuestInfoObjectivesText", "QuestInfoGroupSize", "QuestInfoRewardText", "GreetingText", "QuestProgressText",
    "QuestProgressTitleText", "QuestProgressRequiredItemsText", "QuestProgressRequiredMoneyText", "CurrentQuestsText", "AvailableQuestsText",
    "QuestInfoQuestType" }
-- What lies deeper in the rewards (a spell learned, a page of its own): dark text becomes light, an item's name keeps the
-- colour of its quality.
local function Deep(o, depth)
    if type(o) ~= "table" or not o.GetRegions or depth > 4 then return end
    for _, r in ipairs({ o:GetRegions() }) do
        if r.GetObjectType and r:GetObjectType() == "FontString" then G.Ink(r) end
    end
    for _, c in ipairs({ o:GetChildren() }) do
        if c.GetObjectType and c:GetObjectType() == "SimpleHTML" then G.Html(c) end
        Deep(c, depth + 1)
    end
end
local function QuestTexts()
    local Y, kit = S.Style, Kit()
    for _, n in ipairs(BODY) do Y.Readable(_G[n], kit, SCOPE) end
    for _, n in ipairs(HEADS) do
        local fs = _G[n]
        if type(fs) == "table" and fs.SetTextColor then fs:SetTextColor(Y.Color(kit, "accent")) end
    end
    for _, o in ipairs(Key(_G.QuestInfoObjectivesFrame, "Objectives") or {}) do Y.Readable(o, kit, SCOPE) end
    for _, f in ipairs({ _G.QuestInfoRewardsFrame or false, _G.MapQuestInfoRewardsFrame or false }) do
        if f and f.GetRegions then
            for _, r in ipairs({ f:GetRegions() }) do
                if r.GetObjectType and r:GetObjectType() == "FontString" then Y.Readable(r, kit, SCOPE) end
            end
            for _, k in ipairs({ "MoneyFrame", "XPFrame", "HonorFrame", "SkillPointFrame", "PlayerTitleFrame", "ArtifactXPFrame" }) do
                OffKeys(Key(f, k), "NameFrame", "IconBorder", "Border")
            end
            for _, b in ipairs(Key(f, "RewardButtons") or {}) do OffKeys(b, "NameFrame") end
            Deep(f, 0)
        end
    end
end
-- Somebody with several quests: the game darkens the page after it has shown it, and the lines come from a pool.
local function Greeting()
    QuestTexts()
    Off(_G.QuestGreetingFrameHorizontalBreak)
    local pool = Key(_G.QuestFrameGreetingPanel, "titleButtonPool")
    if type(pool) ~= "table" or not pool.EnumerateActive then return end
    for b in pool:EnumerateActive() do S.Style.Readable(b.GetFontString and b:GetFontString(), Kit(), SCOPE) end
end
function E.QuestFrame()
    for _, n in ipairs({ "QuestFrameDetailPanel", "QuestFrameProgressPanel", "QuestFrameRewardPanel", "QuestFrameGreetingPanel" }) do
        local p = _G[n]
        if type(p) == "table" then
            S.Style.StripBlizzard(p, { scope = SCOPE })
            OffKeys(p, "Bg", "SealMaterialBG", "MaterialTopLeft", "MaterialTopRight", "MaterialBotLeft", "MaterialBotRight")
        end
    end
    Greeting()
    After(nil, "QuestInfo_Display", QuestTexts)
    After(nil, "QuestFrameGreetingPanel_OnShow", Greeting)
    After(nil, "QuestFrameProgressItems_Update", QuestTexts)
end

------------------------------------------------------------------ The quest log beside the world map
-- How far an objective is: "3/10 Wolf pelts" as a bar under its words, like the quest list on the screen.
local function Progress(row)
    local Y, kit = S.Style, Kit()
    local fs = Key(row, "Text") or Y.TextOf(row)
    local ok, text = false, nil
    if fs and fs.GetText then ok, text = pcall(fs.GetText, fs) end
    local have, need
    if ok and type(text) == "string" and not (issecretvalue and issecretvalue(text)) then
        have, need = text:gsub("|c%x%x%x%x%x%x%x%x", ""):match("(%d+)%s*/%s*(%d+)")
        have, need = tonumber(have), tonumber(need)
    end
    local track, fill = Y.Art(row, "slider.track"), Y.Art(row, "slider.fill")
    if not need or need <= 0 then
        if track then track:Hide() end
        if fill then fill:Hide() end
        return
    end
    local share = math.max(0, math.min(1, have / need))
    track = Y.Apply(row, "slider.track", kit, { scope = SCOPE, levelOffset = 0, anchor = function(art, f)
        art:SetPoint("BOTTOMLEFT", fs, "BOTTOMLEFT", 0, -4)
        art:SetPoint("RIGHT", f, "RIGHT", -8, 0)
        art:SetHeight(3)
    end })
    Y.Apply(row, "slider.fill", kit, { scope = SCOPE, levelOffset = 1, hidden = share <= 0, anchor = function(art)
        art:SetPoint("TOPLEFT", track, "TOPLEFT", 0, 0)
        art:SetPoint("BOTTOMLEFT", track, "BOTTOMLEFT", 0, 0)
        art:SetWidth(math.max(1, (track:GetWidth() or 0) * share))
    end })
end

local function Pool(o, name, fn)
    local p = Key(o, name)
    if p and p.EnumerateActive then pcall(function() for f in p:EnumerateActive() do fn(f) end end) end
end
local function LogRows()
    local log, Y, kit = _G.QuestScrollFrame, S.Style, Kit()
    if type(log) ~= "table" then return end
    for _, name in ipairs({ "headerFramePool", "campaignHeaderFramePool", "campaignHeaderMinimalFramePool" }) do
        Pool(log, name, function(b)
            for _, get in ipairs({ "GetNormalTexture", "GetPushedTexture", "GetHighlightTexture" }) do
                if b[get] then local ok, t = pcall(b[get], b) if ok and type(t) == "table" then Off(t) end end
            end
            OffKeys(b, "Background", "TopFiligree", "Divider", "HighlightTexture", "SelectedHighlight")
            Y.Apply(b, "row", kit, { scope = SCOPE })
            local fold = Key(b, "CollapseButton")
            if fold and not Y.Skinned(fold) then
                Y.StripBlizzard(fold, { scope = SCOPE, widget = true })
                OffKeys(fold, "Icon")
                pcall(Y.SkinArrow, fold, kit, "down", { scope = SCOPE })
            end
        end)
    end
    Pool(log, "objectiveFramePool", Progress)
end

local function QuestLog(kit)
    local Y = S.Style
    local map, log = _G.QuestMapFrame, _G.QuestScrollFrame
    if type(map) ~= "table" then return end
    OffKeys(map, "VerticalSeparator", "Background")
    if type(log) == "table" then
        OffKeys(log, "Edge", "Background", "Center", "BorderFrame")
        OffKeys(Key(log, "Contents"), "Separator")
        OffKeys(Key(log, "Contents", "StoryHeader"), "TopFiligree", "Divider", "Background")
        if Key(log, "SearchBox") then pcall(Y.SkinEditBox, Key(log, "SearchBox"), kit, { scope = SCOPE }) end
        if Key(log, "ScrollBar") then pcall(Y.SkinScrollBar, Key(log, "ScrollBar"), kit, { scope = SCOPE }) end
        local cog = Key(log, "SettingsDropdown")
        if cog then pcall(Y.SkinButton, cog, kit, { scope = SCOPE, keep = { Key(cog, "Icon") } }) end
        if type(_G.QuestLogCount) == "table" then Page(_G.QuestLogCount, kit) end
        LogRows()
        After(nil, "QuestLogQuests_Update", LogRows)
    end
    -- one quest opened: the bar with the way back, its texts and its buttons
    local one = Key(map, "DetailsFrame") or Key(map, "QuestsFrame", "DetailsFrame")
    if one then
        Page(one, kit)
        OffKeys(one, "SealMaterialBG", "BorderFrame")
        local back = Key(one, "BackFrame")
        if back then
            for _, r in ipairs({ back:GetRegions() }) do if r.GetObjectType and r:GetObjectType() == "Texture" then Off(r) end end
            Y.Apply(back, "titlebar", kit, { scope = SCOPE })
            Buttons(back, kit, "BackButton")
        end
        Buttons(one, kit, "AbandonButton", "ShareButton", "TrackButton")
        for _, k in ipairs({ "RewardsFrameContainer", "RewardsFrame" }) do
            local r = Key(one, k)
            if r then Page(r, kit) Page(Key(r, "RewardsFrame"), kit) end
        end
        local scroll = _G.QuestMapDetailsScrollFrame
        if Key(scroll, "ScrollBar") then pcall(Y.SkinScrollBar, Key(scroll, "ScrollBar"), kit, { scope = SCOPE }) end
        QuestTexts()
        After(nil, "QuestInfo_Display", QuestTexts)
    end
    for _, k in ipairs({ "CampaignOverview", "EventsFrame", "MapLegend", "QuestSessionManagement" }) do
        local o = Key(map, k) or Key(map, "QuestsFrame", k)
        if o then Page(o, kit) if Key(o, "ScrollBar") then pcall(Y.SkinScrollBar, Key(o, "ScrollBar"), kit, { scope = SCOPE }) end end
    end
    -- the tabs that stick out at its side
    IconTabs(kit, Key(map, "QuestsTab"), Key(map, "EventsTab"), Key(map, "MapLegendTab"))
    for _, c in ipairs({ map:GetChildren() }) do
        if G.Classify(c) == "icontab" then IconTabs(kit, c) end
    end
end
function E.WorldMapFrame(_, kit) QuestLog(kit) end
E.QuestLogFrame = function(_, kit) QuestLog(kit) QuestTexts() After(nil, "QuestInfo_Display", QuestTexts) end
