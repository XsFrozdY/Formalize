BARS = {   -- what each bar of a unit frame shows; last: the colour of its percentage
    health = { "Health Bar", "health", function() return HEALTH_BAR end, function() return HP_PROPS end, function() return HEALTH end },
    power = { "Resource Bar", "power", function() return MANA_BAR end, function() return POWER_PROPS end, function() return MANA end },
    xp = { "XP Bar", "xp", function() return XP_BAR end, function() return XP_PROPS end, function() return XP end },
    cast = { "Cast Bar", "cast", function() return CAST end, function() return CAST_PROPS end, function() return CAST end },
}
