-- Formalize: restedicon (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call
local UnitOf = X.UnitOf

-- The game's own rested art. Newer clients have it as a flipbook (42 pictures, 7 rows of 6, over
-- 1.5 seconds); every client has the still one from the player frame. opts.look: "animated" (the
-- default; without the flipbook the still picture breathes) or "still".
local REST_BOOK, REST_ROWS, REST_COLS, REST_FRAMES, REST_TIME = "UI-HUD-UnitFrame-Player-Rest-Flipbook", 7, 6, 42, 1.5
local REST_TEX = "Interface\\CharacterFrame\\UI-StateIcon"
local function RestBook()
    local get = C_Texture and C_Texture.GetAtlasInfo
    local info = get and Call(get, REST_BOOK)
    if type(info) ~= "table" or not (info.file or info.filename) or not info.leftTexCoord then return nil end
    return info
end
local function RestFrame(e, i)   -- picture i (from 0) of the flipbook
    local b = e.book
    local w = (b.rightTexCoord - b.leftTexCoord) / REST_COLS
    local h = (b.bottomTexCoord - b.topTexCoord) / REST_ROWS
    local l, t = b.leftTexCoord + (i % REST_COLS) * w, b.topTexCoord + math.floor(i / REST_COLS) * h
    e.tex:SetTexCoord(l, l + w, t, t + h)
end
X.Define("restedicon", {
    build = function(e)
        e.tex = e.lf:CreateTexture(nil, "ARTWORK")
        e.tex:SetAllPoints(e.lf)
        e.still = e.opts.look == "still"
        e.book = not e.still and RestBook() or nil
        if e.book then
            e.tex:SetTexture(e.book.file or e.book.filename)
            RestFrame(e, 0)
        else
            e.tex:SetTexture(REST_TEX)
            e.tex:SetTexCoord(0, 0.5, 0, 0.421875)   -- its resting half; the other is the crossed swords
        end
        if e.still then return end
        e.t0 = X.Now()
        e.lf:SetScript("OnUpdate", function()
            if (e.lf:GetAlpha() or 0) <= 0 then return end
            local t = X.Now() - e.t0
            if e.book then
                local i = math.floor((t % REST_TIME) / REST_TIME * REST_FRAMES)
                if i ~= e.frame then e.frame = i; RestFrame(e, i) end
            else
                e.tex:SetAlpha(0.7 + 0.3 * math.cos(t * math.pi))   -- one breath in 2 seconds
            end
        end)
    end,
    preview = function(e) e.lf:SetAlpha(1) end,
    events = { "PLAYER_UPDATE_RESTING", "PLAYER_ENTERING_WORLD", "PLAYER_TARGET_CHANGED", "UNIT_TARGET", "GROUP_ROSTER_UPDATE" },
    poll = "slow",
    update = function(e)
        local u = UnitOf(e)
        local resting = (u == "player" or X.Is(UnitIsUnit, u, "player")) and X.Is(IsResting)
        e.lf:SetAlpha(resting and 1 or 0)
    end,
})
