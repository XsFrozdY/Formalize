-- Formalize: the in-game test checklist (checklist 4.20)
-- ("First things to test in game", 0.4.0 - 0.6.0) and brought up to date for Formalize.
-- /formalize checklist opens it: one tick box per test, kept in FormalizeDB.testChecklist, a
-- report (what's ticked, what isn't, and which client functions this client has) that can be
-- copied, and "Test mode" to fake values while checking (/formalize test).
local S = Formalize
local T = {}
S.TestChecklist = T

T.ITEMS = {
    { "Designs", {
        "First login with several designs: the chooser asks (whole UI / per widget); nothing from another design overlaps.",
        "Two designs that both have a player frame: the conflict window shows both, and the choice stays after /reload.",
        "A design made for 21:9 or 2K is scaled to the screen and centred.",
    } },
    { "No blocked actions", {
        "No \"Formalize has been blocked\" popup (if one shows: /formalize taint stack, then report it).",
        "Every button opens its window without \"action blocked\", in and out of combat.",
    } },
    { "Chat", {
        "Formalize's own tabs and text; links; a whisper, /cast and /target from the same box; combat log filters; arrows without Alt.",
        "The chat with all its tabs sits inside the box, the edit box in the input box; new messages, scrolling and new chat windows work.",
    } },
    { "Edit Mode, windows and skins", {
        "Edit Mode (also with Advanced Options open) and the world map: one Formalize background per window and control, no Blizzard pieces left.",
        "No Blizzard art on the character, spellbook, talents, social and settings windows, right-click menus, tooltips, chat tabs, action / micro / bag buttons.",
        "Window skins: the design shows behind the character window, its art gone; load-on-demand windows (talents, professions) too.",
        "Quest windows: the text is readable (light on the dark panel).",
    } },
    { "Bars and unit frames", {
        "Health bar green > lime > yellow > orange > red; the resource bar coloured by power type; XP text with rested %, 20 segments with every fifth mark in gold.",
        "A curved or zig-zag Pathing bar fills smoothly, without gaps, at 0 %, 50 % and 100 %.",
        "In combat (secret values) bars and texts like {uf.player.health.percent} keep updating; heals and shields show out of combat.",
        "Pet bar only with a pet; no stance strip on a class without forms (the player frame gets shorter).",
        "Clicking a unit frame targets it; right-click opens its menu.",
        "The portrait is round; the minimap is moved into its box and round.",
        "Layers with opacity look as in the Designer.",
    } },
    { "Cast bar", {
        "Casting: the cast bar appears, fills, shows the red lag zone at its end and the spark, and hides when the cast ends.",
        "A channel has its lag zone at the start; the cast icon shows; the target's cast bar works where the client allows it.",
    } },
    { "Action bars", {
        "Keys and clicks cast (Activate on press / release / both).",
        "Buttons big and square, one bar per layer; keys, drag and drop, cooldowns and range tint work.",
        "Bar 1 pages in cat / bear form, stealth and vehicles; pet and stance bars show the right buttons.",
        "The Blizzard action bars, micro menu, bags, objective tracker and buff frame stay gone (after /reload, Edit Mode layout changes, a fight) and come back when the design is off.",
        "Hover-to-bind (/formalize bind) binds keys to Formalize's and the game's buttons.",
    } },
    { "Gear score", {
        "/formalize gearscore: the window; a pasted BiS list fills the slots; stats and resistances match the character sheet.",
        "Item levels on the character sheet and the inspect window; hovering a stat shows Current and BiS under it.",
    } },
    { "Settings", {
        "The settings window: every tab, checkbox, slider, dropdown, scroll area and the Frames list work; OK / Cancel / Reset.",
        "/formalize settings: show / hide and size work and stay after /reload.",
        "A settings window drawn outside the page is hidden at login and centred when opened.",
    } },
    { "Buffs and quests", {
        "Buffs and debuffs: right row, time left, stacks, tooltip, debuff colours; right-click cancels a buff; weapon enhancements purple.",
        "Quest list: all quests, scroll, fold, click, Shift-click, right-click menu, quest item buttons.",
    } },
    { "Meters", {
        "The meter: click the title for the 13 modes; numbers during a fight, for party members and pets.",
        "Click a player: their abilities; click again: back. Right-click: Settings, Overall, Past sessions, Reset.",
        "Open world: two fights, then Past sessions > Open world lists both, named by the enemy, and Overall is their sum.",
        "Dungeon: a boss fight has the boss's name with (kill) or (wipe). Die and run back in: the same session goes on.",
        "Raid: a fight goes on after your own death until the raid is out of combat; pets count for their owner.",
        "Battleground: fights have the place's name; after the match the session says won or lost.",
        "Arena: each fight is named vs the opponents; every match is a session of its own.",
        "/reload during a fight, and logging out and in during a run: the session goes on, nothing is there twice.",
        "Leave a dungeon early: its session ends there, the next fight is in Open world.",
        "Reset > this fight: only that one goes. Reset all data: everything, after a Yes.",
        "Deaths: the number for each player is right (the game's list of deaths is counted line by line).",
        "Threat shows only with an attackable target.",
    } },
    { "One-bag", {
        "B opens it: sections, sort, virtual stacks, special bags filled first, bank, other characters, sell junk.",
    } },
    { "Party and raid", {
        "Join a party and a raid (also in combat): the right frames show.",
    } },
}

-- Client functions that may be missing: name -> how to find it
T.FUNCTIONS = {
    "UnitCastingInfo", "UnitChannelInfo", "GetNetStats", "C_CurveUtil", "UnitHealthPercent", "UnitGetIncomingHeals",
    "UnitGetTotalAbsorbs", "UnitHealthMissing", "SetOverrideBindingClick", "C_UnitAuras", "C_Map", "C_QuestLog",
    "C_Container", "C_Reputation", "C_DamageMeter", "C_ActionBar", "GetOverrideBarIndex", "GetVehicleBarIndex",
    "GetTempShapeshiftBarIndex", "UnitDetailedThreatSituation", "GetQuestDifficultyColor", "C_TooltipInfo",
    "TooltipDataProcessor", "GetWeaponEnchantInfo", "C_PartyInfo", "C_TradeSkillUI",
}

function T.Key(g, i) return g .. "#" .. i end
function T.DB()
    FormalizeDB.testChecklist = type(FormalizeDB.testChecklist) == "table" and FormalizeDB.testChecklist or {}
    return FormalizeDB.testChecklist
end
function T.Toggle(key) local db = T.DB(); db[key] = (not db[key]) or nil; if T.window and T.window:IsShown() then T.Draw() end end

function T.Count()
    local done, total = 0, 0
    for _, grp in ipairs(T.ITEMS) do
        for i in ipairs(grp[2]) do
            total = total + 1
            if T.DB()[T.Key(grp[1], i)] then done = done + 1 end
        end
    end
    return done, total
end

-- Which of the client functions exist here: { have = {...}, missing = {...} }
function T.Functions()
    local have, missing = {}, {}
    for _, n in ipairs(T.FUNCTIONS) do
        if _G[n] ~= nil then have[#have + 1] = n else missing[#missing + 1] = n end
    end
    return { have = have, missing = missing }
end

function T.Report()
    local lines = {}
    local done, total = T.Count()
    lines[#lines + 1] = ("Formalize in-game tests: %d / %d ticked"):format(done, total)
    local build = (GetBuildInfo and select(1, GetBuildInfo())) or "?"
    lines[#lines + 1] = "Client " .. tostring(build)
    for _, grp in ipairs(T.ITEMS) do
        lines[#lines + 1] = ""
        lines[#lines + 1] = grp[1]
        for i, text in ipairs(grp[2]) do
            lines[#lines + 1] = (T.DB()[T.Key(grp[1], i)] and "[x] " or "[ ] ") .. text
        end
    end
    local fn = T.Functions()
    lines[#lines + 1] = ""
    lines[#lines + 1] = "Client functions present: " .. table.concat(fn.have, ", ")
    lines[#lines + 1] = "Missing (their features are off): " .. (#fn.missing > 0 and table.concat(fn.missing, ", ") or "none")
    return table.concat(lines, "\n")
end

-------------------------------------------------------------------- the window
local W, H, ROW = 640, 520, 20
local function Flat()
    local out = {}
    for _, grp in ipairs(T.ITEMS) do
        out[#out + 1] = { header = grp[1] }
        for i, text in ipairs(grp[2]) do out[#out + 1] = { key = T.Key(grp[1], i), text = text } end
    end
    return out
end

function T.Draw()
    local f = T.window
    if not f then return end
    local list = Flat()
    for i, r in ipairs(f.rows) do
        local e = list[f.offset + i]
        if e then
            r.key = e.key
            if e.header then r.text:SetText("|cffffd200" .. e.header .. "|r")
            else r.text:SetText((T.DB()[e.key] and "|cff40ff40[x]|r " or "[  ] ") .. e.text) end
            r:Show()
        else
            r:Hide()
        end
    end
    local done, total = T.Count()
    f.count:SetText(("%d / %d ticked"):format(done, total))
end

function T.Open()
    if not T.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeTestChecklist", W, H, "In-game tests")
        f.offset, f.rows = 0, {}
        for i = 1, math.floor((H - 90) / ROW) do
            local r = CreateFrame("Button", nil, f)
            r:SetSize(W - 24, ROW)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40 - (i - 1) * ROW)
            r.text = UI.Text(r, 12)
            r.text:SetPoint("LEFT")
            r.text:SetWidth(W - 30)
            if r.RegisterForClicks then r:RegisterForClicks("AnyUp") end
            r:SetScript("OnClick", function(self) if self.key then T.Toggle(self.key) end end)
            f.rows[i] = r
        end
        f:EnableMouseWheel(true)
        f:SetScript("OnMouseWheel", function(_, d)
            f.offset = math.max(0, math.min(math.max(0, #Flat() - #f.rows), f.offset - d * 3))
            T.Draw()
        end)
        f.count = UI.Text(f, 12)
        f.count:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 14, 18)
        f.copy = UI.Button(f, "Report", 90, 24, function() T.ShowReport() end)
        f.copy:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -12, 12)
        f.test = UI.Button(f, "Test mode", 100, 24, function() if S.Test then S.Test.Toggle() end end)
        f.test:SetPoint("RIGHT", f.copy, "LEFT", -6, 0)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        T.window = f
    end
    T.Draw()
    T.window:Show()
    return T.window
end

-- The report in a box, selected for Ctrl+C.
function T.ShowReport()
    local f = T.window
    if not f then return end
    if not f.box then
        local sf = CreateFrame("ScrollFrame", nil, f)
        sf:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40)
        sf:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -12, 44)
        local eb = CreateFrame("EditBox", nil, sf)
        eb:SetMultiLine(true)
        eb:SetAutoFocus(false)
        eb:SetWidth(W - 30)
        if eb.SetFontObject then pcall(eb.SetFontObject, eb, "ChatFontNormal") end
        sf:SetScrollChild(eb)
        eb:SetScript("OnEscapePressed", function() sf:Hide() for _, r in ipairs(f.rows) do r:SetAlpha(1) end end)
        f.box, f.boxScroll = eb, sf
    end
    for _, r in ipairs(f.rows) do r:SetAlpha(0) end
    f.boxScroll:Show()
    f.box:SetText(T.Report())
    f.box:SetFocus()
    f.box:HighlightText()
    S.Print("The report is selected: press Ctrl+C. Escape goes back to the list.")
end

if S.AddCommand then
    S.AddCommand({ "checklist", "tests" }, "the in-game test checklist", function() T.Open() end)
end
