function aura_icons(name, x, y, count, size, debuff)
    local w = count * (size + 3) - 3
    return { flat(name, rect(x, y, x + w, y + size), BG, { role = "aura", ["aura.filter"] = debuff and "HARMFUL" or "HELPFUL", ["aura.count"] = tostring(count), ["aura.style"] = "icons", ["auras.back"] = "none" },
        debuff and THREAT or EDGE, 0.6) }
end
