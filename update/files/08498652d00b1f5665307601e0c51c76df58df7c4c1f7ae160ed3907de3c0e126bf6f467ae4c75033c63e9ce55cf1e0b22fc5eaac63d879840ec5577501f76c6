-- Formalize: gold and currencies (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

-- Money (with this session's change) and the currencies shown on the backpack.
local startMoney
local function Coins(copper)
    copper = Num(copper) or 0
    local coins = S.Api("GetCoinTextureString")
    if coins then return Call(coins, math.abs(copper)) or "" end
    return ("%dg %ds %dc"):format(math.floor(copper / 10000), math.floor(copper % 10000 / 100), copper % 100)
end
X.Define("gold", {
    build = function(e) e.rows = X.Rows(e, 4, 12) end,
    preview = function(e) e.rows.Fill({ "123g 45s 6c", "+12g this session" }) end,
    events = { "PLAYER_MONEY", "CURRENCY_DISPLAY_UPDATE", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local money = Num(Call(GetMoney)) or 0
        startMoney = startMoney or money
        local list = { Coins(money) }
        local diff = money - startMoney
        if diff ~= 0 then list[#list + 1] = (diff > 0 and "+" or "-") .. Coins(diff) .. " this session" end
        local CI = C_CurrencyInfo
        if CI and CI.GetBackpackCurrencyInfo then
            for i = 1, 3 do
                local c = Call(CI.GetBackpackCurrencyInfo, i)
                if type(c) == "table" and type(c.name) ~= "nil" and type(c.quantity) ~= "nil" then list[#list + 1] = ("%s: %s"):format(c.name, c.quantity) end
            end
        end
        e.rows.Fill(list)
    end,
})
