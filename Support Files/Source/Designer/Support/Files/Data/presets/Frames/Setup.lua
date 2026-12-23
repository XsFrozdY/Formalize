BARS = {   -- what each bar of a unit frame shows
    health = { "Health Bar", "health", function() return HEALTH end, function() return HP_PROPS end },
    power = { "Resource Bar", "power", function() return MANA end, function() return POWER_PROPS end },
    xp = { "XP Bar", "xp", function() return XP end, function() return XP_PROPS end },
    cast = { "Cast Bar", "cast", function() return CAST end, function() return CAST_PROPS end },
}
