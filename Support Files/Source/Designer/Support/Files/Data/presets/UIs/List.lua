---------------------------------------------------------------------- the complete UIs
-- One package per UI in Presets\Store: design.fpf (one UI, a Window per pack holding its Widgets) and info.txt.
-- The generator writes plans; the Designer's own tools draw them (--make-ui), and thumbnail.png after that.
-- Every UI has a Static and an Animated version, and both have the three layouts, switched in game.
FULL = { 1920, 1080 }
UIS = {
    { "Slant", "Slant", "#8A6BFF", "A leaning card with four stacked bars and no portrait." },
    { "Crest", "Crest", "#4ABBFF", "The leaning card with a portrait on its left." },
    { "Halo", "Halo", "#E04AFF", "Rings round a circular portrait, open at the bottom where the numbers stand." },
    { "Plume", "Plume", "#4AFFFF", "Rings that leave the portrait and fan out into straight bars." },
    { "Facet", "Facet", "#4DFF82", "Stepped, faceted bars that carry their percentage on a notch." },
    { "Vesper", "Vesper", "#8FD3FF", "Soft glass panels and capsule bars over a line of light." },
    { "Bastion", "Bastion", "#FFB347", "Cut-corner plates, rivets and a shield round the portrait." },
    { "Rift", "Rift", "#FF4D6A", "Blades that point at the enemy: hexagon portrait and arrowhead bars." },
    { "Crescent", "Vesper", "#5FE0D0", "Curved bars on both sides of your character: you and your pet to the left, your target, its target and your focus to the right.", bowed = true },
    { "Minimal", "Thin", "#E8EEF5", "Almost nothing to see out of combat: hairline bars that fade in when they matter.", minimal = true },
    { "Healer", "Vesper", "#5CFFB0", "Your group large beside your character, debuffs large at the top.", healer = true },
    { "Tank", "Bastion", "#6FA8FF", "Threat, cooldowns and name plates up front.", tank = true },
    { "PvP", "Rift", "#FFA23A", "Large arena frames, diminishing returns and enemy cast bars.", pvp = true },
    { "Refined", "Regal", "#FFD24A", "The familiar layout, finished properly." , show = "Blizzard" },
    { "Context", "Vesper", "#B48CFF", "Changes its layout by itself: in the world, in a dungeon, in a raid and in PvP.", context = true },
    { "Ultrawide", "Regal", "#4AD0FF", "For 21:9 screens.", page = { 2560, 1080, "21:9" } },
    { "Superwide", "Regal", "#4AFFC0", "For 32:9 screens.", page = { 3840, 1080, "32:9" } },
    { "Vertical", "Regal", "#FF9ECF", "For a screen standing on its side (9:16).", page = { 1080, 1920, "9:16" }, places = "vertical" },
    { "Small Screen", "Regal", "#C8E06A", "For 1280 x 720: fewer Widgets, everything large enough to read.", page = { 1280, 720, "16:9" }, places = "small" },
}
