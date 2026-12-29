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
    end
    local top = _G.PaperDollSidebarTabs
    if type(top) == "table" then
        Y.StripBlizzard(top, { scope = SCOPE })
        OffKeys(top, "DecorLeft", "DecorRight")
        for i = 1, 6 do IconTabs(kit, _G["PaperDollSidebarTab" .. i]) end
        for _, fn in ipairs({ "PaperDollFrame_UpdateSidebarTabs", "PaperDollFrame_SetSidebar", "PaperDollFrame_UpdateSidebarTabLayout" }) do
            After(nil, fn, Y.UpdateIconTabs)
        end
    end
    for _, k in ipairs({ "RightPaneToggleButton", "LeftPaneToggleButton", "ExpandButton" }) do
        local b = Key(win, k)
        if b and not Y.Skinned(b) then pcall(Y.SkinArrow, b, kit, k:find("Left") and "left" or "right", { scope = SCOPE }) end
    end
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
        for _, sys in ipairs({ Key(book, "CategoryTabSystem") or false, Key(win, "TabSystem") or false, Key(win, "TalentsFrame", "TabSystem") or false }) do
            if sys then Tabs(kit, unpack(Key(sys, "tabs") or {})) end
        end
    end
    local talents = Key(win, "TalentsFrame")
    if talents then OffKeys(talents, "BottomBar", Key(talents, "ClassBackground") and "Background" or nil) end
end
E.SpellBookFrame = function(win, kit)
    MaxMin(Key(win, "MaximizeMinimizeButton") or Key(win, "MaxMinButtonFrame"), kit)
end

------------------------------------------------------------------ Professions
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
            for _, fn in ipairs({ "Init", "Refresh", "SetNineSlice", "UpdateRecipeInfo" }) do After(form, fn, function() Page(form, Kit(), true) end) end
        end
    end
    local tree = Key(win, "SpecPage")
    if tree then
        OffKeys(tree, "PanelFooter", "TopDivider", "VerticalDivider")
        Page(Key(tree, "DetailedView"), kit)
        Buttons(tree, kit, "ViewTreeButton", "UnlockTabButton", "ApplyButton", "ViewPreviewButton", "BackToFullTreeButton", "BackToPreviewButton")
    end
    local orders = Key(win, "OrdersPage") or Key(win, "OrderView")
    if orders then Page(orders, kit) Page(Key(orders, "BrowseFrame"), kit) Page(Key(orders, "OrderView"), kit) end
    Y.UpdateIconTabs()
end
E.ProfessionsFrame, E.TradeSkillFrame = Professions, Professions
E.ProfessionsBookFrame = function(win, kit) MaxMin(Key(win, "MaximizeMinimize"), kit) end

------------------------------------------------------------------ The game's settings
function E.SettingsPanel(win, kit)
    local Y = S.Style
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
    "QuestProgressTitleText", "QuestProgressRequiredItemsText" }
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
        end
    end
end
function E.QuestFrame()
    for _, n in ipairs({ "QuestFrameDetailPanel", "QuestFrameProgressPanel", "QuestFrameRewardPanel", "QuestFrameGreetingPanel" }) do
        local p = _G[n]
        if type(p) == "table" then
            S.Style.StripBlizzard(p, { scope = SCOPE })
            OffKeys(p, "Bg", "SealMaterialBG", "MaterialTopLeft", "MaterialTopRight", "MaterialBotLeft", "MaterialBotRight")
        end
    end
    QuestTexts()
    After(nil, "QuestInfo_Display", QuestTexts)
end

------------------------------------------------------------------ The quest log beside the world map
local LOG_SHIFT = 10   -- half of the "?" in front of each quest: it stands inside the log, not over its edge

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
        -- half an icon to the right, once
        if not done[log] and not (InCombatLockdown() and log.IsProtected and log:IsProtected()) and (log:GetNumPoints() or 0) > 0 then
            local at = {}
            for i = 1, log:GetNumPoints() do at[i] = { log:GetPoint(i) } end
            if #at == log:GetNumPoints() then
                done[log] = {}
                log:ClearAllPoints()
                for _, p in ipairs(at) do log:SetPoint(p[1], p[2], p[3], (p[4] or 0) + LOG_SHIFT, p[5] or 0) end
            end
        end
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
