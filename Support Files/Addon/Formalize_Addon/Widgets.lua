-- Formalize: layer kinds that show game data or move real Blizzard widgets into a design.
--   aura        a row of the unit's buffs (filter HELPFUL) or debuffs (HARMFUL)
--   questlist   a scrollable list of every quest in the quest log, by zone
--   chat        Formalize's own chat (tabs, messages mirrored from Blizzard's chat frames): Chat.lua
--   chatinput   the box Blizzard's chat edit box is placed in: Chat.lua
--   button      a clickable picture that opens a game window or a Formalize window
--   micromenu   Formalize's own micro menu buttons (kit slots, game icons) opening the game windows
--   bags        the real bag buttons, moved into the box (backpack last)
-- Kinds that move Blizzard frames do it while the layer is in use (lf.FormalizeActivate) and
-- put everything back when the design is turned off.

local S = Formalize
local W = {}
S.Widgets = W
-- (each kind is a file of its own in Kinds\)
