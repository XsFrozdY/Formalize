-- PROClaim (built in) custom media catalog, from PROClaim2's Custom\Media.lua (0BSD).
-- Put art files in Media\PROClaim\Art\ and sound files in Media\PROClaim\Sound\.
-- Each entry becomes one selectable button in the corresponding options grid.
-- Every entry is GLOBAL by default. Its Global checkbox is checked on first load.
-- Uncheck that entry's Global checkbox to restrict it to affected spell IDs below.
-- The checkbox state is saved in FormalizeDB.proclaim and can be changed in the options UI.
--
-- Entry format:
--   { file = "circle.tga", global = true }
--   { file = "special.tga", global = false, affectedSpellIDs = { 12345, 67890 } }
--
-- For restricted entries, affectedSpellIDs may contain proc/buff IDs and/or
-- affected ability spell IDs. A restricted entry with no matching IDs is not
-- applied. These media restrictions do NOT remove or filter any proc definitions.
-- Static art: .tga or .blp. Animated sprite: .tga/.blp sprite sheet.
-- Sound: .ogg. Include the extension in every filename.

Formalize.PROClaimMedia = {
    global = {
        -- Add as many selectable art entries as needed:
        art = {
            -- { file = "circle.tga", global = true },
            -- { file = "glow.tga", global = true },
            -- Restricted example:
            -- { file = "mage-only.tga", global = false, affectedSpellIDs = { 12345, 67890 } },

            -- Animated sprite example:
            -- { file = "animated.tga", global = true,
            --   sprite = { file = "animated.tga", columns = 4, rows = 4, fps = 12, loop = true } },
            {
				file = "Circle.tga",
				global = true,
				sprite = {
					file = "Circle.tga",
					columns = 5,
					rows = 2,
					fps = 15,
					loop = true
				}
			},
            {
				file = "Square.tga",
				global = true,
				sprite = {
					file = "Square.tga",
					columns = 5,
					rows = 2,
					fps = 15,
					loop = true
				}
			},
        },
        sound = {
            -- { file = "proc.ogg", global = true },
            -- Restricted example:
            -- { file = "mage-proc.ogg", global = false, affectedSpellIDs = { 12345, 67890 } },
        },
    },

    -- Optional legacy per-proc overrides. These do not alter proc coverage.
    spells = {
        -- [12345] = { art = "special.tga", sound = "special.ogg" },
    },
}
