-- Formalize: proc overlay (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- The design's glow, shown while a spell lights up (any, or the one named in procoverlay.spell).
X.Define("procoverlay", {
    build = function(e)
        e.lf:SetAlpha(0)
        if e.preview then e.lf:SetAlpha(1) return end
        local want = e.opts.spell and tostring(e.opts.spell):lower() or nil
        if want == "" then want = nil end
        local active = {}
        local function Matches(id)
            if not want then return true end
            if tostring(id) == want then return true end
            local name = Call(GetSpellInfo, id) or (C_Spell and C_Spell.GetSpellName and Call(C_Spell.GetSpellName, id))
            return name and tostring(name):lower() == want
        end
        X.Listen(e, { "SPELL_ACTIVATION_OVERLAY_SHOW", "SPELL_ACTIVATION_OVERLAY_HIDE", "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW", "SPELL_ACTIVATION_OVERLAY_GLOW_HIDE" },
            function(_, event, id)
                if not Matches(id) then return end
                active[id or 0] = event:find("SHOW") and true or nil
                e.lf:SetAlpha(next(active) and 1 or 0)
            end)
    end,
})
