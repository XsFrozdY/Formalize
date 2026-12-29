-- Formalize: layer kind "questlist": every quest in the quest log, by zone, scrollable.
local S = Formalize
local W = S.Widgets
local FONT, IsSecret, NUMBER_FONT, Setting, Vector = W.FONT, W.IsSecret, W.NUMBER_FONT, W.Setting, W.Vector

---------------------------------------------------------------------------
-- questlist: "[25] The Hermit" coloured by difficulty under its zone, then the
-- objectives ("0/10 Ghoul Fang", or "Quest Complete!" in green). Mouse wheel scrolls,
-- a thin scrollbar shows when it overflows. Left-click a title opens the quest log at
-- it, shift-click tracks / untracks it, a click on a zone folds it.
---------------------------------------------------------------------------
local function Objective(text, done, have, need)
    if type(text) ~= "string" then text = "" end
    -- "Ghoul Fang: 0/10" -> "0/10 Ghoul Fang"
    local what, a, b = text:match("^(.-):%s*(%d+)%s*/%s*(%d+)%s*$")
    if what and what ~= "" then return a .. "/" .. b .. " " .. what end
    if text == "" and have and need then return tostring(have) .. "/" .. tostring(need) end
    return text
end
W.Objective = Objective

-- One objective: text (as above), done, and for a progress bar name + have / need ("3/10 Ghoul
-- Fang", "Ghoul Fang: 3/10") or pct (progress bar objectives, 0-100).
function W.ObjectiveInfo(text, done, have, need, otype, questID)
    local o = { text = Objective(text, done, have, need), done = done == true }
    local raw = type(text) == "string" and text or ""
    local what, a, b = raw:match("^(.-):%s*(%d+)%s*/%s*(%d+)%s*$")
    if not (what and what ~= "") then a, b, what = raw:match("^%s*(%d+)%s*/%s*(%d+)%s+(.+)$") end
    if raw == "" and tonumber(have) and tonumber(need) then a, b, what = have, need, "" end
    if a and tonumber(b) and tonumber(b) > 0 then
        o.name, o.have, o.need = what, tonumber(a), tonumber(b)
    elseif otype == "progressbar" and questID and GetQuestProgressBarPercent then
        local ok, pct = pcall(GetQuestProgressBarPercent, questID)
        if ok and type(pct) == "number" and not IsSecret(pct) then o.name, o.pct = raw ~= "" and raw or "Progress", pct end
    end
    return o
end

-- Every quest in the log: { { zone = "Duskwood", quests = { {title, level, id, index, complete, objectives={...}} } } }
-- Failed state, time left and the quest's usable item, read the same way on every client.
local function SafeCall(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function Extras(q)
    if q.id and C_QuestLog and C_QuestLog.IsFailed then q.failed = SafeCall(C_QuestLog.IsFailed, q.id) == true end
    -- time left: the modern per-quest call, else the old timer list (classic clients)
    if q.id and C_QuestLog and C_QuestLog.GetTimeAllowed then
        local total, elapsed = SafeCall(C_QuestLog.GetTimeAllowed, q.id)
        total, elapsed = tonumber(total), tonumber(elapsed)
        if total and elapsed and total > 0 then q.timeLeft, q.timeTotal = math.max(0, total - elapsed), total end
    end
    if not q.timeLeft and q.index and GetQuestTimers and GetQuestIndexForTimer then
        local timers = { SafeCall(GetQuestTimers) }
        for t, left in ipairs(timers) do
            if SafeCall(GetQuestIndexForTimer, t) == q.index then q.timeLeft = tonumber(left) end
        end
    end
    -- the usable quest item (by log index)
    if q.index and GetQuestLogSpecialItemInfo then
        local link, tex, charges, showComplete = SafeCall(GetQuestLogSpecialItemInfo, q.index)
        if link and (not q.complete or showComplete) then q.item = { link = link, texture = tex, charges = charges } end
    end
    return q
end
W.QuestExtras = Extras

-- Quest item buttons beside their quest (checklist 4.9, U1 9.5): the game's secure item button,
-- so the press uses the item. They are made, given their item and placed only out of combat, at a
-- fixed spot on the screen (never anchored to the list's rows, so scrolling stays free in combat);
-- in combat they stay where they are and are placed again when it ends.
W.questItemButtons = {}
local itemPending
local function ItemButton(i)
    local b = W.questItemButtons[i]
    if b then return b end
    b = CreateFrame("Button", nil, UIParent, "SecureActionButtonTemplate")
    b:SetSize(22, 22)
    if b.RegisterForClicks then b:RegisterForClicks("AnyUp", "AnyDown") end
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetAllPoints(b)
    b:SetScript("OnEnter", function(self)
        if GameTooltip and self.link then GameTooltip:SetOwner(self, "ANCHOR_LEFT"); pcall(GameTooltip.SetHyperlink, GameTooltip, self.link); GameTooltip:Show() end
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    W.questItemButtons[i] = b
    return b
end
function W.LayoutQuestItems(state)
    if InCombatLockdown() then
        if not itemPending and S.AfterCombat then
            itemPending = true
            S.AfterCombat(function() itemPending = nil; pcall(W.LayoutQuestItems, state) end)
        end
        return
    end
    local QM = S.QuestMenu
    local used = 0
    local scale = (state.lf.GetEffectiveScale and state.lf:GetEffectiveScale() or 1) / (UIParent.GetEffectiveScale and UIParent:GetEffectiveScale() or 1)
    for _, row in ipairs(state.rows) do
        local line = row.line
        local q = line and line.kind == "quest" and line.quest
        if q and q.item and row:IsShown() and not (QM and QM.IconsHidden(q)) and not state.hidden then
            local left, top, bottom = row:GetLeft(), row:GetTop(), row:GetBottom()
            if left and top and bottom then
                used = used + 1
                local b = ItemButton(used)
                b.link, b.quest = q.item.link, q
                b:SetAttribute("type", "item")
                b:SetAttribute("item", q.item.link)
                b.icon:SetTexture(q.item.texture)
                b:ClearAllPoints()
                b:SetPoint("RIGHT", UIParent, "BOTTOMLEFT", left * scale - 2, (top + bottom) / 2 * scale)
                b:Show()
            end
        end
    end
    for i = used + 1, #W.questItemButtons do
        local b = W.questItemButtons[i]
        b:Hide(); b.link, b.quest = nil, nil
        b:SetAttribute("item", nil)
    end
    state.itemButtons = used
end

-- Time left as text and its urgency colour: white, then yellow under half (or 5 minutes), red
-- under a fifth (or the last minute).
function W.TimerText(left, total)
    left = math.max(0, math.floor(tonumber(left) or 0))
    local text = left >= 3600 and ("%d:%02d:%02d"):format(math.floor(left / 3600), math.floor(left / 60) % 60, left % 60)
        or ("%d:%02d"):format(math.floor(left / 60), left % 60)
    local frac = total and total > 0 and left / total or nil
    if left <= 60 or (frac and frac <= 0.2) then return text, 1, 0.25, 0.2 end
    if left <= 300 or (frac and frac <= 0.5) then return text, 1, 0.85, 0.2 end
    return text, 1, 1, 1
end

function W.ReadQuests()
    local zones, zone = {}, nil
    local function addZone(name)
        zone = { zone = name or "", quests = {} }
        zones[#zones + 1] = zone
    end
    local function addQuest(q)
        if not zone then addZone("") end
        zone.quests[#zone.quests + 1] = Extras(q)
    end
    if C_QuestLog and C_QuestLog.GetNumQuestLogEntries and C_QuestLog.GetInfo then
        local n = C_QuestLog.GetNumQuestLogEntries() or 0
        for i = 1, n do
            local info = C_QuestLog.GetInfo(i)
            if type(info) == "table" then
                if info.isHeader then
                    addZone(info.title)
                elseif not info.isHidden and info.title then
                    local id = info.questID
                    local complete = info.isComplete
                    if complete == nil and id and C_QuestLog.IsComplete then complete = C_QuestLog.IsComplete(id) end
                    local objs = {}
                    local list = id and C_QuestLog.GetQuestObjectives and C_QuestLog.GetQuestObjectives(id)
                    for _, o in ipairs(type(list) == "table" and list or {}) do
                        objs[#objs + 1] = W.ObjectiveInfo(o.text, o.finished == true, o.numFulfilled, o.numRequired, o.type, id)
                    end
                    addQuest({ title = info.title, level = info.difficultyLevel or info.level, id = id, index = i,
                        complete = complete == true or complete == 1, group = info.suggestedGroup, objectives = objs })
                end
            end
        end
    elseif GetNumQuestLogEntries and GetQuestLogTitle then
        local n = GetNumQuestLogEntries() or 0
        for i = 1, n do
            local title, level, group, isHeader, _, isComplete, _, questID = GetQuestLogTitle(i)
            if isHeader then
                addZone(title)
            elseif title then
                local objs = {}
                local num = GetNumQuestLeaderBoards and GetNumQuestLeaderBoards(i) or 0
                for j = 1, num do
                    local text, _, finished = GetQuestLogLeaderBoard(j, i)
                    objs[#objs + 1] = W.ObjectiveInfo(text, finished == true or finished == 1)
                end
                addQuest({ title = title, level = level, id = questID, index = i, complete = isComplete == 1 or isComplete == true,
                    failed = isComplete == -1, group = group, objectives = objs })
            end
        end
    end
    -- drop empty zones (collapsed headers)
    local out = {}
    for _, z in ipairs(zones) do
        if #z.quests > 0 then out[#out + 1] = z end
    end
    return out
end

function W.QuestColor(level)
    level = tonumber(level)
    if level and GetQuestDifficultyColor then
        local ok, c = pcall(GetQuestDifficultyColor, level)
        if ok and type(c) == "table" and c.r then return c.r, c.g, c.b end
    end
    local me = UnitLevel and tonumber(UnitLevel("player")) or level or 1
    local d = (level or me) - me
    if d >= 5 then return 1, 0.1, 0.1 elseif d >= 3 then return 1, 0.5, 0.25
    elseif d >= -2 then return 1, 0.82, 0 elseif d >= -8 then return 0.25, 0.75, 0.25 end
    return 0.5, 0.5, 0.5
end

local function OpenQuest(q)
    if q.id and QuestMapFrame_OpenToQuestDetails then
        if pcall(QuestMapFrame_OpenToQuestDetails, q.id) then return end
    end
    pcall(function()
        if QuestLogFrame and not QuestLogFrame:IsShown() then
            if ShowUIPanel then ShowUIPanel(QuestLogFrame) elseif ToggleQuestLog then ToggleQuestLog() end
        elseif not QuestLogFrame and ToggleQuestLog then
            ToggleQuestLog()
        end
        if QuestLog_SetSelection then QuestLog_SetSelection(q.index)
        elseif SelectQuestLogEntry then SelectQuestLogEntry(q.index) end
        if QuestLog_Update then QuestLog_Update() end
    end)
end

W.OpenQuest = OpenQuest

-- Untrack only (the menu's "Untrack quest").
function W.Untrack(q)
    pcall(function()
        if q.id and C_QuestLog and C_QuestLog.RemoveQuestWatch then C_QuestLog.RemoveQuestWatch(q.id)
        elseif q.index and RemoveQuestWatch then RemoveQuestWatch(q.index); if QuestWatch_Update then QuestWatch_Update() end end
    end)
end

local function ToggleTrack(q)
    pcall(function()
        if q.id and C_QuestLog and C_QuestLog.GetQuestWatchType and C_QuestLog.AddQuestWatch then
            if C_QuestLog.GetQuestWatchType(q.id) ~= nil then C_QuestLog.RemoveQuestWatch(q.id)
            else C_QuestLog.AddQuestWatch(q.id) end
        elseif IsQuestWatched and AddQuestWatch then
            if IsQuestWatched(q.index) then RemoveQuestWatch(q.index) else AddQuestWatch(q.index) end
            if QuestWatch_Update then QuestWatch_Update() end
        end
    end)
end

-- With quest.bars (setting, and the layer's `bars` unless false) an objective with numbers
-- ("3/10 Ghoul Fang") is drawn as its name with a progress bar under it: the parent's cloned
-- `quest.progress` template bar, or a kit `row` with an accent fill; "3/10" and "30%" sit ON the
-- bar. quest.zones off: no zone headings (quests in quest log order).
function W.BuildQuestList(lf, layout, l, preview, ctx)
    Vector(lf, layout, l)
    local Rr = S.Render
    local size = tonumber(l.size) or 12
    local r0, g0, b0 = Rr.ParseColor(l.color or "#E6EDF3", 0.9, 0.93, 0.95, 1)
    local w, h = lf:GetWidth(), lf:GetHeight()
    local lineH = math.max(8, math.floor(size * 1.3 + 0.5))
    local tl = Rr.FindTemplate(ctx and ctx.parentDef, "quest.progress")
    local kit = Rr.Kit(layout)
    local barH = math.floor(tonumber(tl and tl.h) or math.max(8, size * 1.1 + 0.5))
    if barH < 6 then barH = 6 elseif barH > size * 2.5 then barH = math.floor(size * 2.5) end
    local objIndent = math.floor(size * 1.6)
    local barW = math.max(1, w - 6 - objIndent - 4)
    local ar, ag, ab = Rr.KitAccent(kit)
    local track = lf:CreateTexture(nil, "OVERLAY")
    track:SetPoint("TOPRIGHT", lf, "TOPRIGHT", 0, 0)
    track:SetSize(3, h)
    track:SetColorTexture(1, 1, 1, 0.08)
    local thumb = lf:CreateTexture(nil, "OVERLAY")
    thumb:SetColorTexture(1, 1, 1, 0.45)
    thumb:SetWidth(3)

    local rows = {}
    local state = { offset = 0, lines = {}, folded = {}, rows = rows, visible = 0, lf = lf }
    lf.FormalizeQuestList = state
    local rebuild, render

    local function wheel(_, delta)
        state.offset = state.offset - (delta or 0) * 3
        render()
    end
    local function Row(i)
        local row = rows[i]
        if row then return row end
        row = CreateFrame("Button", nil, lf)
        row:SetSize(math.max(1, w - 6), lineH)
        if row.RegisterForClicks then row:RegisterForClicks("LeftButtonUp", "RightButtonUp") end
        local fs = row:CreateFontString(nil, "OVERLAY")
        fs:SetFont(FONT, size, "OUTLINE")
        fs:SetJustifyH("LEFT")
        if fs.SetJustifyV then fs:SetJustifyV("MIDDLE") end
        if fs.SetWordWrap then fs:SetWordWrap(false) end
        if fs.SetNonSpaceWrap then fs:SetNonSpaceWrap(false) end
        if fs.SetMaxLines then fs:SetMaxLines(1) end
        row.fs = fs
        row:EnableMouseWheel(true)
        row:SetScript("OnMouseWheel", wheel)
        row:SetScript("OnClick", function(self, button)
            local line = self.line
            if not line or preview then return end
            if button == "RightButton" then
                if line.quest and S.QuestMenu then S.QuestMenu.Open(self, line.quest, state) end
                return
            end
            if line.kind == "header" then
                local view = S.QuestMenu and S.QuestMenu.View()
                if view then view.collapsed = not view.collapsed or nil end
                rebuild()
            elseif line.kind == "zone" then
                state.folded[line.zone] = not state.folded[line.zone] or nil
                rebuild()
            elseif line.quest then
                if IsShiftKeyDown and IsShiftKeyDown() then ToggleTrack(line.quest) else OpenQuest(line.quest) end
            end
        end)
        if state.hidden and row.EnableMouse then row:EnableMouse(false) end
        rows[i] = row
        return row
    end
    -- Every objective bar has the same size (barW x barH, worked out once above) and place (under
    -- its name, at the objective indent); its numbers end the name's line, never on the bar, and neither a long
    -- objective name nor long numbers can change it.
    state.barW, state.barH = barW, barH
    local function Bar(row)
        local bar = row.bar
        if not bar then
            if tl then
                bar = Rr.CloneBar(row, layout, tl, barW, barH, row:GetFrameLevel() + 1)
            else
                bar = Rr.KitBar(row, layout, kit, barW, barH, row:GetFrameLevel() + 1, 1)
            end
            local over = CreateFrame("Frame", nil, bar.frame)
            over:SetSize(barW, lineH)
            over:SetPoint("TOPRIGHT", row, "TOPRIGHT", -2, 0)
            over:SetFrameLevel(bar.frame:GetFrameLevel() + 12)
            local fsz = math.max(7, size - 1)
            bar.pct = over:CreateFontString(nil, "OVERLAY")
            Rr.KitFont(bar.pct, layout, kit, fsz, "OUTLINE", NUMBER_FONT)
            bar.pct:SetPoint("RIGHT", over, "RIGHT", 0, 0)
            bar.pct:SetJustifyH("RIGHT")
            bar.pct:SetSize(math.min(math.floor(fsz * 3), math.max(1, math.floor(barW / 2))), lineH)
            bar.nums = over:CreateFontString(nil, "OVERLAY")
            Rr.KitFont(bar.nums, layout, kit, fsz, "OUTLINE", NUMBER_FONT)
            bar.nums:SetPoint("RIGHT", bar.pct, "LEFT", -2, 0)
            bar.nums:SetHeight(lineH)
            bar.nums:SetJustifyH("RIGHT")
            bar.fsz = fsz
            for _, fs in ipairs({ bar.nums, bar.pct }) do
                if fs.SetWordWrap then fs:SetWordWrap(false) end
                if fs.SetMaxLines then fs:SetMaxLines(1) end
            end
            row.bar = bar
        end
        bar.frame:ClearAllPoints()
        bar.frame:SetPoint("TOPLEFT", row, "TOPLEFT", 2 + objIndent, -lineH - 3)   -- (clear of the name's tails)
        bar.frame:SetSize(barW, barH)
        return bar
    end

    local function Height(line) return line.kind == "objbar" and (lineH + barH + 5) or lineH end

    render = function()
        local lines = state.lines
        -- the furthest offset that still fills the box
        local acc, maxOff = 0, #lines
        for i = #lines, 1, -1 do
            acc = acc + Height(lines[i])
            if acc > h then break end
            maxOff = i - 1
        end
        if state.offset > maxOff then state.offset = maxOff end
        if state.offset < 0 then state.offset = 0 end
        local y, k = 0, 0
        for i = state.offset + 1, #lines do
            local line = lines[i]
            local lh = Height(line)
            if y + lh > h and k > 0 then break end
            k = k + 1
            local row = Row(k)
            row.line = line
            row:ClearAllPoints()
            row:SetPoint("TOPLEFT", lf, "TOPLEFT", 0, -y)
            row:SetSize(math.max(1, w - 6), lh)
            row.fs:ClearAllPoints()
            row.fs:SetPoint("TOPLEFT", row, "TOPLEFT", 2 + (line.indent or 0), 0)
            row.fs:SetSize(math.max(1, w - 6 - 4 - (line.indent or 0)), lineH)   -- one clipped line
            row.fs:SetText(line.kind == "objbar" and line.name or line.text)
            row.fs:SetTextColor(line.r, line.g, line.b, 1)
            if line.kind == "objbar" then
                local bar = Bar(row)
                local frac = line.pct and line.pct / 100 or (line.have / line.need)
                Rr.SetClone(bar, frac)
                if line.done then Rr.TintClone(bar, 0.25, 0.75, 0.3, 0.8) else Rr.TintClone(bar, ar, ag, ab, 0.8) end
                bar.nums:SetText(line.need and (line.have .. "/" .. line.need) or "")
                -- the objective's name gives way to them
                local most = math.floor((w - 10 - objIndent) * 0.55)
                local digits = line.need and #(line.have .. "/" .. line.need) or 0
                bar.nums:SetWidth(math.max(1, math.min(most, math.ceil(digits * bar.fsz * 0.62) + 2)))
                row.fs:SetWidth(math.max(1, w - 10 - (line.indent or 0) - bar.pct:GetWidth() - bar.nums:GetWidth() - 6))
                bar.pct:SetText(string.format("%d%%", math.floor(math.min(1, math.max(0, frac)) * 100 + 0.5)))
                bar.frame:Show()
            elseif row.bar then
                row.bar.frame:Hide()
            end
            row:Show()
            y = y + lh
        end
        for i = k + 1, #rows do
            rows[i].line = nil
            rows[i].fs:SetText("")
            rows[i]:Hide()
        end
        state.visible = k
        if not preview and S.Extras and S.Extras.Fit then pcall(S.Extras.Fit, lf, w, #lines > 0 and math.min(h, y + 2) or 0, true) end
        if not preview and W.LayoutQuestItems then pcall(W.LayoutQuestItems, state) end
        if #lines > k and #lines > 0 then
            local th = math.max(8, h * k / #lines)
            thumb:SetHeight(th)
            thumb:ClearAllPoints()
            thumb:SetPoint("TOPRIGHT", lf, "TOPRIGHT", 0, -(h - th) * state.offset / math.max(1, maxOff))
            track:Show()
            thumb:Show()
        else
            track:Hide()
            thumb:Hide()
        end
    end
    state.render = render

    rebuild = function()
        local lines = {}
        local zones = preview and {
            { zone = "Duskwood", quests = { { title = "The Hermit", level = 25, complete = true, objectives = {} },
                { title = "The Totem of Infliction", level = 25, objectives = { W.ObjectiveInfo("Ghoul Fang: 3/10") } } } },
        } or W.ReadQuests()
        local zonesOn = Setting("quest.zones", true) ~= false
        local barsOn = Setting("quest.bars", true) ~= false and l.bars ~= false
        local total = 0
        -- ignored quests are left out; the focused quest comes first, in a zone of its own
        local QM, IG = S.QuestMenu, S.QuestIgnore
        local kept, focus = {}, nil
        for _, z in ipairs(zones) do
            local list = {}
            for _, q in ipairs(z.quests) do
                if not (IG and IG.IsIgnored(q.id, q.title)) then
                    if QM and QM.IsFocus(q) then focus = q else list[#list + 1] = q end
                end
            end
            if #list > 0 then kept[#kept + 1] = { zone = z.zone, quests = list } end
        end
        if focus then table.insert(kept, 1, { zone = "Focus", quests = { focus } }) end
        -- the header: "Quests 8/25" (quests in the log / how many you can have); a click folds the
        -- whole list to this one line
        local inLog = 0
        for _, z in ipairs(zones) do inLog = inLog + #z.quests end
        local maxQ = (C_QuestLog and C_QuestLog.GetMaxNumQuestsCanAccept and select(2, pcall(C_QuestLog.GetMaxNumQuestsCanAccept)))
            or MAX_QUESTLOG_QUESTS or 25
        local view = QM and QM.View() or {}
        lines[1] = { kind = "header", text = ("Quests %d/%s"):format(inLog, tostring(maxQ)) .. (view.collapsed and "  (+)" or ""),
            r = 1, g = 0.82, b = 0.25, indent = 0 }
        state.inLog, state.maxQ = inLog, maxQ
        zones = view.collapsed and {} or kept
        for _, z in ipairs(zones) do
            if zonesOn then
                lines[#lines + 1] = { kind = "zone", text = z.zone ~= "" and z.zone or "Quests", zone = z.zone,
                    r = 0.95, g = 0.95, b = 0.95, indent = 0 }
            end
            total = total + #z.quests
            if not (zonesOn and state.folded[z.zone]) then
                for _, q in ipairs(z.quests) do
                    local lvl = tonumber(q.level)
                    local tag = (tonumber(q.group) and q.group > 1) and "+" or ""
                    local r, g, b = W.QuestColor(lvl)
                    lines[#lines + 1] = { kind = "quest", quest = q, indent = zonesOn and math.floor(size * 0.6) or 0,
                        text = (lvl and ("[" .. lvl .. tag .. "] ") or "") .. tostring(q.title), r = r, g = g, b = b }
                    local qline = lines[#lines]
                    if q.timeLeft then
                        local t, tr, tg, tb = W.TimerText(q.timeLeft, q.timeTotal)
                        lines[#lines + 1] = { kind = "obj", quest = q, text = "Time left " .. t, indent = objIndent, r = tr, g = tg, b = tb, timer = true }
                    end
                    if QM and QM.IsMinimized(q) then
                        qline.text = qline.text .. "  (+)"
                    elseif q.failed then
                        lines[#lines + 1] = { kind = "obj", quest = q, text = "Failed", indent = objIndent, r = 1, g = 0.25, b = 0.2, failed = true }
                    elseif q.complete then
                        lines[#lines + 1] = { kind = "obj", quest = q, text = "Quest Complete!", indent = objIndent,
                            r = 0.25, g = 0.9, b = 0.3 }
                    else
                        for _, o in ipairs(q.objectives) do
                            local dim = o.done and 0.6 or 1
                            local line = { kind = "obj", quest = q, text = o.text, indent = objIndent,
                                r = r0 * dim, g = g0 * dim, b = b0 * dim, done = o.done }
                            if barsOn and (o.need or o.pct) then
                                line.kind, line.name, line.have, line.need, line.pct = "objbar", o.name or o.text, o.have, o.need, o.pct
                            end
                            lines[#lines + 1] = line
                        end
                    end
                end
            end
        end
        state.lines, state.total = lines, total
        render()
    end
    state.rebuild = rebuild

    lf:EnableMouseWheel(true)
    lf:SetScript("OnMouseWheel", wheel)
    if preview then rebuild() return end
    -- hide to one button: the whole tracker goes away, a small button stays to bring it back
    local hideBtn = CreateFrame("Button", nil, UIParent)
    hideBtn:SetSize(18, 18)
    hideBtn:SetPoint("TOPRIGHT", lf, "TOPRIGHT", 0, 0)
    hideBtn:SetFrameStrata(lf:GetFrameStrata() or "MEDIUM")
    hideBtn:SetFrameLevel((lf:GetFrameLevel() or 0) + 20)
    hideBtn.fs = hideBtn:CreateFontString(nil, "OVERLAY")
    hideBtn.fs:SetFont(FONT, size, "OUTLINE")
    hideBtn.fs:SetPoint("CENTER")
    state.hideBtn = hideBtn
    function state.SetHidden(on)
        local view = S.QuestMenu and S.QuestMenu.View() or {}
        view.hidden = on and true or nil
        if on then lf:SetAlpha(0); hideBtn.fs:SetText("Q") else lf:SetAlpha(1); hideBtn.fs:SetText("-") end
        for _, r in ipairs(rows) do if r.EnableMouse then r:EnableMouse(not on) end end
        state.hidden = on and true or nil
    end
    hideBtn:SetScript("OnClick", function() state.SetHidden(not state.hidden) end)
    state.SetHidden(S.QuestMenu and S.QuestMenu.View().hidden)
    W.questLists = W.questLists or {}
    W.questLists[#W.questLists + 1] = state
    S.Bindings.Register({ name = l.name, frame = lf, poll = "slow",
        events = { QUEST_LOG_UPDATE = true, QUEST_WATCH_LIST_CHANGED = true, UNIT_QUEST_LOG_CHANGED = true,
                   PLAYER_LEVEL_UP = true, PLAYER_ENTERING_WORLD = true, QUEST_ACCEPTED = true, QUEST_REMOVED = true },
        update = function() rebuild() end })
end
