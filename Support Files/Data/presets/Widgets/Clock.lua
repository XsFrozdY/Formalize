function clock(S, x, y)
    local L = S:plate("Clock Plate", x, y, x + 132, y + 36, 0.92)
    L[#L + 1] = label("Time Text", x + 12, y + 4, x + 72, y + 32, "{clock.time}", 17, "CENTER")
    L[#L + 1] = label("Date Text", x + 72, y + 4, x + 122, y + 32, "{clock.date}", 11, "CENTER", SUB)
    return L
end

CUSTOM_CODE = "-- Custom Element. 'frame' is this element's frame (the size of its shape).\n"
    .. "-- Runs locked down: no files, no web addresses, no chat sending.\n"
    .. "local text = frame:CreateFontString(nil, \"OVERLAY\", \"GameFontNormalLarge\")\n"
    .. "text:SetPoint(\"CENTER\")\n"
    .. "text:SetText(\"Hello from Formalize\")\n"
    .. "local elapsedTotal = 0\n"
    .. "frame:SetScript(\"OnUpdate\", function(self, elapsed)\n"
    .. "  elapsedTotal = elapsedTotal + elapsed\n"
    .. "  text:SetAlpha(0.65 + 0.35 * math.abs(math.sin(elapsedTotal * 2)))\n"
    .. "end)\n"
