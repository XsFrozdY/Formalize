-- Formalize: Ed25519 signature checks for store content (checklist 0.10 "Signatures").
--
-- The store signs every approved entry: its package, every Custom Code layer and every plugin.
-- The Designer checks those signatures when it installs an entry and writes them into the
-- export; before running downloaded Custom Code, the addon checks them again here, so code
-- that was changed after the store approved it doesn't run.
--
-- Pure Lua 5.1 (the game's), no tables of precomputed points: a port of TweetNaCl's
-- crypto_sign_open. Field numbers are 16 limbs of 16 bits held in doubles, which stay exact
-- (the largest sum is below 2^53). The curve constants are worked out once on load; only the
-- SHA-512 round constants are written out (generated from the Designer's sha512.cpp).
-- One check takes a few hundred milliseconds in the game, so results are remembered per
-- signature for the session.

local S = Formalize
local V = {}
if S then S.Verify = V end

local floor = math.floor
local bit = bit
local band, bor, bxor, bnot, lshift, rshift
if bit then
    local U = 4294967296
    band = function(a, b) return bit.band(a, b) % U end
    bor = function(a, b) return bit.bor(a, b) % U end
    bxor = function(a, b) return bit.bxor(a, b) % U end
    bnot = function(a) return bit.bnot(a) % U end
    lshift = function(a, n) return bit.lshift(a, n) % U end
    rshift = function(a, n) return bit.rshift(a, n) % U end
else
    -- no bit library (an offline test): the same operations in plain arithmetic
    local function op(a, b, f)
        local r, p = 0, 1
        for _ = 1, 32 do
            local x, y = a % 2, b % 2
            if f(x, y) then r = r + p end
            a, b, p = (a - x) / 2, (b - y) / 2, p * 2
        end
        return r
    end
    band = function(a, b) return op(a, b, function(x, y) return x == 1 and y == 1 end) end
    bor = function(a, b) return op(a, b, function(x, y) return x == 1 or y == 1 end) end
    bxor = function(a, b) return op(a, b, function(x, y) return x ~= y end) end
    bnot = function(a) return 4294967295 - a end
    lshift = function(a, n) return (a * 2 ^ n) % 4294967296 end
    rshift = function(a, n) return floor(a / 2 ^ n) end
end

---------------------------------------------------------------------------
-- SHA-512 (64-bit words as hi, lo pairs of 32 bits)
---------------------------------------------------------------------------
local K = {
    0x428a2f98, 0xd728ae22, 0x71374491, 0x23ef65cd,
    0xb5c0fbcf, 0xec4d3b2f, 0xe9b5dba5, 0x8189dbbc,
    0x3956c25b, 0xf348b538, 0x59f111f1, 0xb605d019,
    0x923f82a4, 0xaf194f9b, 0xab1c5ed5, 0xda6d8118,
    0xd807aa98, 0xa3030242, 0x12835b01, 0x45706fbe,
    0x243185be, 0x4ee4b28c, 0x550c7dc3, 0xd5ffb4e2,
    0x72be5d74, 0xf27b896f, 0x80deb1fe, 0x3b1696b1,
    0x9bdc06a7, 0x25c71235, 0xc19bf174, 0xcf692694,
    0xe49b69c1, 0x9ef14ad2, 0xefbe4786, 0x384f25e3,
    0x0fc19dc6, 0x8b8cd5b5, 0x240ca1cc, 0x77ac9c65,
    0x2de92c6f, 0x592b0275, 0x4a7484aa, 0x6ea6e483,
    0x5cb0a9dc, 0xbd41fbd4, 0x76f988da, 0x831153b5,
    0x983e5152, 0xee66dfab, 0xa831c66d, 0x2db43210,
    0xb00327c8, 0x98fb213f, 0xbf597fc7, 0xbeef0ee4,
    0xc6e00bf3, 0x3da88fc2, 0xd5a79147, 0x930aa725,
    0x06ca6351, 0xe003826f, 0x14292967, 0x0a0e6e70,
    0x27b70a85, 0x46d22ffc, 0x2e1b2138, 0x5c26c926,
    0x4d2c6dfc, 0x5ac42aed, 0x53380d13, 0x9d95b3df,
    0x650a7354, 0x8baf63de, 0x766a0abb, 0x3c77b2a8,
    0x81c2c92e, 0x47edaee6, 0x92722c85, 0x1482353b,
    0xa2bfe8a1, 0x4cf10364, 0xa81a664b, 0xbc423001,
    0xc24b8b70, 0xd0f89791, 0xc76c51a3, 0x0654be30,
    0xd192e819, 0xd6ef5218, 0xd6990624, 0x5565a910,
    0xf40e3585, 0x5771202a, 0x106aa070, 0x32bbd1b8,
    0x19a4c116, 0xb8d2d0c8, 0x1e376c08, 0x5141ab53,
    0x2748774c, 0xdf8eeb99, 0x34b0bcb5, 0xe19b48a8,
    0x391c0cb3, 0xc5c95a63, 0x4ed8aa4a, 0xe3418acb,
    0x5b9cca4f, 0x7763e373, 0x682e6ff3, 0xd6b2b8a3,
    0x748f82ee, 0x5defb2fc, 0x78a5636f, 0x43172f60,
    0x84c87814, 0xa1f0ab72, 0x8cc70208, 0x1a6439ec,
    0x90befffa, 0x23631e28, 0xa4506ceb, 0xde82bde9,
    0xbef9a3f7, 0xb2c67915, 0xc67178f2, 0xe372532b,
    0xca273ece, 0xea26619c, 0xd186b8c7, 0x21c0c207,
    0xeada7dd6, 0xcde0eb1e, 0xf57d4f7f, 0xee6ed178,
    0x06f067aa, 0x72176fba, 0x0a637dc5, 0xa2c898a6,
    0x113f9804, 0xbef90dae, 0x1b710b35, 0x131c471b,
    0x28db77f5, 0x23047d84, 0x32caab7b, 0x40c72493,
    0x3c9ebe0a, 0x15c9bebc, 0x431d67c4, 0x9c100d4c,
    0x4cc5d4be, 0xcb3e42b6, 0x597f299c, 0xfc657e2a,
    0x5fcb6fab, 0x3ad6faec, 0x6c44198c, 0x4a475817,
}
local H0 = {
    0x6a09e667, 0xf3bcc908, 0xbb67ae85, 0x84caa73b,
    0x3c6ef372, 0xfe94f82b, 0xa54ff53a, 0x5f1d36f1,
    0x510e527f, 0xade682d1, 0x9b05688c, 0x2b3e6c1f,
    0x1f83d9ab, 0xfb41bd6b, 0x5be0cd19, 0x137e2179,
}

local U32 = 4294967296
local function rotr(h, l, n)
    if n >= 32 then h, l, n = l, h, n - 32 end
    if n == 0 then return h, l end
    return bor(rshift(h, n), lshift(l, 32 - n)), bor(rshift(l, n), lshift(h, 32 - n))
end
local function shr(h, l, n)
    return rshift(h, n), bor(rshift(l, n), lshift(h, 32 - n))
end

local function block(H, w)
    for t = 17, 80 do
        local ah, al = w[2 * (t - 15) - 1], w[2 * (t - 15)]
        local r1h, r1l = rotr(ah, al, 1)
        local r8h, r8l = rotr(ah, al, 8)
        local s7h, s7l = shr(ah, al, 7)
        local s0h, s0l = bxor(bxor(r1h, r8h), s7h), bxor(bxor(r1l, r8l), s7l)
        local bh, bl = w[2 * (t - 2) - 1], w[2 * (t - 2)]
        local r19h, r19l = rotr(bh, bl, 19)
        local r61h, r61l = rotr(bh, bl, 61)
        local s6h, s6l = shr(bh, bl, 6)
        local s1h, s1l = bxor(bxor(r19h, r61h), s6h), bxor(bxor(r19l, r61l), s6l)
        local lo = s1l + w[2 * (t - 7)] + s0l + w[2 * (t - 16)]
        local hi = s1h + w[2 * (t - 7) - 1] + s0h + w[2 * (t - 16) - 1] + floor(lo / U32)
        w[2 * t - 1], w[2 * t] = hi % U32, lo % U32
    end
    local ah, al, bh, bl, ch, cl, dh, dl = H[1], H[2], H[3], H[4], H[5], H[6], H[7], H[8]
    local eh, el, fh, fl, gh, gl, hh, hl = H[9], H[10], H[11], H[12], H[13], H[14], H[15], H[16]
    for t = 1, 80 do
        local x1h, x1l = rotr(eh, el, 14)
        local x2h, x2l = rotr(eh, el, 18)
        local x3h, x3l = rotr(eh, el, 41)
        local S1h, S1l = bxor(bxor(x1h, x2h), x3h), bxor(bxor(x1l, x2l), x3l)
        local chh = bxor(band(eh, fh), band(bnot(eh), gh))
        local chl = bxor(band(el, fl), band(bnot(el), gl))
        local lo = hl + S1l + chl + K[2 * t] + w[2 * t]
        local t1h = (hh + S1h + chh + K[2 * t - 1] + w[2 * t - 1] + floor(lo / U32)) % U32
        local t1l = lo % U32
        local y1h, y1l = rotr(ah, al, 28)
        local y2h, y2l = rotr(ah, al, 34)
        local y3h, y3l = rotr(ah, al, 39)
        local S0h, S0l = bxor(bxor(y1h, y2h), y3h), bxor(bxor(y1l, y2l), y3l)
        local mjh = bxor(bxor(band(ah, bh), band(ah, ch)), band(bh, ch))
        local mjl = bxor(bxor(band(al, bl), band(al, cl)), band(bl, cl))
        local lo2 = S0l + mjl
        local t2h, t2l = (S0h + mjh + floor(lo2 / U32)) % U32, lo2 % U32
        hh, hl, gh, gl, fh, fl = gh, gl, fh, fl, eh, el
        lo = dl + t1l
        eh, el = (dh + t1h + floor(lo / U32)) % U32, lo % U32
        dh, dl, ch, cl, bh, bl = ch, cl, bh, bl, ah, al
        lo = t1l + t2l
        ah, al = (t1h + t2h + floor(lo / U32)) % U32, lo % U32
    end
    local v = { ah, al, bh, bl, ch, cl, dh, dl, eh, el, fh, fl, gh, gl, hh, hl }
    for i = 1, 16, 2 do
        local lo = H[i + 1] + v[i + 1]
        H[i] = (H[i] + v[i] + floor(lo / U32)) % U32
        H[i + 1] = lo % U32
    end
end

-- SHA-512 of a byte string; returns the 64 bytes as a string.
function V.Sha512(msg)
    local H = {}
    for i = 1, 16 do H[i] = H0[i] end
    local len = #msg
    local padded = msg .. "\128" .. string.rep("\0", (111 - len) % 128)
    -- the length in bits, 128 bits big-endian (messages here are far below 2^53 bits)
    local bits = len * 8
    local tail = {}
    for i = 16, 1, -1 do tail[i] = string.char(bits % 256); bits = floor(bits / 256) end
    padded = padded .. table.concat(tail)
    local w = {}
    for pos = 1, #padded, 128 do
        for i = 0, 31 do
            local a, b, c, d = padded:byte(pos + 4 * i, pos + 4 * i + 3)
            w[i + 1] = ((a * 256 + b) * 256 + c) * 256 + d
        end
        block(H, w)
    end
    local out = {}
    for i = 1, 16 do
        local x = H[i]
        out[i] = string.char(floor(x / 16777216) % 256, floor(x / 65536) % 256, floor(x / 256) % 256, x % 256)
    end
    return table.concat(out)
end

local function tohex(s) return (s:gsub(".", function(c) return string.format("%02x", c:byte()) end)) end
local function fromhex(h)
    if type(h) ~= "string" or #h % 2 ~= 0 or h:find("[^0-9a-fA-F]") then return nil end
    return (h:gsub("..", function(x) return string.char(tonumber(x, 16)) end))
end
V.ToHex, V.FromHex = tohex, fromhex
function V.Sha512Hex(msg) return tohex(V.Sha512(msg)) end

---------------------------------------------------------------------------
-- The field GF(2^255 - 19): 16 limbs of 16 bits, indexes 0..15
---------------------------------------------------------------------------
local function gf(init)
    local r = {}
    for i = 0, 15 do r[i] = init and init[i + 1] or 0 end
    return r
end
local function set(r, a) for i = 0, 15 do r[i] = a[i] end end
local function car(o)
    local c = 1
    for i = 0, 15 do
        local v = o[i] + c + 65535
        c = floor(v / 65536)
        o[i] = v - c * 65536
    end
    o[0] = o[0] + c - 1 + 37 * (c - 1)
end
local function A(o, a, b) for i = 0, 15 do o[i] = a[i] + b[i] end end
local function Z(o, a, b) for i = 0, 15 do o[i] = a[i] - b[i] end end
local T = {}
local function M(o, a, b)
    for i = 0, 30 do T[i] = 0 end
    for i = 0, 15 do
        local ai = a[i]
        if ai ~= 0 then
            for j = 0, 15 do T[i + j] = T[i + j] + ai * b[j] end
        end
    end
    for i = 0, 14 do T[i] = T[i] + 38 * T[i + 16] end
    for i = 0, 15 do o[i] = T[i] end
    car(o)
    car(o)
end
local function Sq(o, a) M(o, a, a) end
local function sel(p, q, b)
    if b == 1 then for i = 0, 15 do p[i], q[i] = q[i], p[i] end end
end
local function pack25519(n)
    local t, m = gf(), gf()
    set(t, n)
    car(t); car(t); car(t)
    for _ = 1, 2 do
        m[0] = t[0] - 0xffed
        for i = 1, 14 do
            local borrow = m[i - 1] < 0 and 1 or 0
            m[i] = t[i] - 0xffff - borrow
            m[i - 1] = m[i - 1] % 65536
        end
        local borrow = m[14] < 0 and 1 or 0
        m[15] = t[15] - 0x7fff - borrow
        local b = m[15] < 0 and 1 or 0
        m[14] = m[14] % 65536
        sel(t, m, 1 - b)
    end
    local o = {}
    for i = 0, 15 do o[2 * i] = t[i] % 256; o[2 * i + 1] = floor(t[i] / 256) end
    return o
end
local function neq(a, b)
    local x, y = pack25519(a), pack25519(b)
    for i = 0, 31 do if x[i] ~= y[i] then return true end end
    return false
end
local function par(a) return pack25519(a)[0] % 2 end
local function unpack25519(n)   -- n: bytes 0..31
    local o = gf()
    for i = 0, 15 do o[i] = n[2 * i] + 256 * n[2 * i + 1] end
    o[15] = o[15] % 32768
    return o
end
local function inv(o, i)
    local c = gf()
    set(c, i)
    for a = 253, 0, -1 do
        Sq(c, c)
        if a ~= 2 and a ~= 4 then M(c, c, i) end
    end
    set(o, c)
end
local function pow2523(o, i)
    local c = gf()
    set(c, i)
    for a = 250, 0, -1 do
        Sq(c, c)
        if a ~= 1 then M(c, c, i) end
    end
    set(o, c)
end

local gf0, gf1 = gf(), gf({ 1 })
-- d = -121665 / 121666, 2d, sqrt(-1) = 2^((p - 1) / 4), worked out on load
local D, D2, I = gf(), gf(), gf()
do
    local den = gf({ 121666 })
    inv(den, den)
    Z(D, gf0, gf({ 56129, 1 }))     -- -121665 (= 56129 + 65536)
    M(D, D, den)
    A(D2, D, D)
    -- (p - 1) / 4 = 2 * (2^252 - 3) + 1
    pow2523(I, gf({ 2 }))
    Sq(I, I)
    M(I, I, gf({ 2 }))
end

---------------------------------------------------------------------------
-- Points (extended coordinates X, Y, Z, T)
---------------------------------------------------------------------------
local function add(p, q)
    local a, b, c, d, e, f, g, h, t = gf(), gf(), gf(), gf(), gf(), gf(), gf(), gf(), gf()
    Z(a, p[2], p[1]); Z(t, q[2], q[1]); M(a, a, t)
    A(b, p[1], p[2]); A(t, q[1], q[2]); M(b, b, t)
    M(c, p[4], q[4]); M(c, c, D2)
    M(d, p[3], q[3]); A(d, d, d)
    Z(e, b, a); Z(f, d, c); A(g, d, c); A(h, b, a)
    M(p[1], e, f); M(p[2], h, g); M(p[3], g, f); M(p[4], e, h)
end
local function cswap(p, q, b) for i = 1, 4 do sel(p[i], q[i], b) end end
local function packPoint(p)
    local tx, ty, zi = gf(), gf(), gf()
    inv(zi, p[3]); M(tx, p[1], zi); M(ty, p[2], zi)
    local r = pack25519(ty)
    r[31] = r[31] + par(tx) * 128
    return r
end
local function scalarmult(p, q, s)   -- s: bytes 0..31
    set(p[1], gf0); set(p[2], gf1); set(p[3], gf1); set(p[4], gf0)
    for i = 255, 0, -1 do
        local b = floor(s[floor(i / 8)] / 2 ^ (i % 8)) % 2
        cswap(p, q, b)
        add(q, p)
        add(p, p)
        cswap(p, q, b)
    end
end
-- -A from its 32 bytes (TweetNaCl unpackneg); nil if it isn't a point
local function unpackneg(pb)
    local r = { gf(), gf(), gf(), gf() }
    local t, chk, num, den, den2, den4, den6 = gf(), gf(), gf(), gf(), gf(), gf(), gf()
    set(r[3], gf1)
    r[2] = unpack25519(pb)
    Sq(num, r[2]); M(den, num, D); Z(num, num, r[3]); A(den, r[3], den)
    Sq(den2, den); Sq(den4, den2); M(den6, den4, den2); M(t, den6, num); M(t, t, den)
    pow2523(t, t); M(t, t, num); M(t, t, den); M(t, t, den); M(r[1], t, den)
    Sq(chk, r[1]); M(chk, chk, den)
    if neq(chk, num) then M(r[1], r[1], I) end
    Sq(chk, r[1]); M(chk, chk, den)
    if neq(chk, num) then return nil end
    if par(r[1]) == floor(pb[31] / 128) then Z(r[1], gf0, r[1]) end
    M(r[4], r[1], r[2])
    return r
end

-- the base point: y = 4/5, x even (unpackneg of y with the sign bit set gives the even x)
local BX, BY = gf(), gf()
do
    local five = gf({ 5 })
    inv(five, five)
    M(BY, gf({ 4 }), five)
    local yb = pack25519(BY)
    yb[31] = yb[31] + 128
    local b = unpackneg(yb)
    set(BX, b[1])
end

local Lb = { [0] = 0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10 }
local function modL(x)   -- x: 64 numbers 0..63, returns bytes 0..31
    for i = 63, 32, -1 do
        local carry = 0
        local j = i - 32
        while j < i - 12 do
            x[j] = x[j] + carry - 16 * x[i] * Lb[j - (i - 32)]
            carry = floor((x[j] + 128) / 256)
            x[j] = x[j] - carry * 256
            j = j + 1
        end
        x[j] = x[j] + carry
        x[i] = 0
    end
    local carry = 0
    for j = 0, 31 do
        x[j] = x[j] + carry - floor(x[31] / 16) * Lb[j]
        carry = floor(x[j] / 256)
        x[j] = x[j] % 256
    end
    for j = 0, 31 do x[j] = x[j] - carry * Lb[j] end
    local r = {}
    for i = 0, 31 do
        x[i + 1] = (x[i + 1] or 0) + floor(x[i] / 256)
        r[i] = x[i] % 256
    end
    return r
end

local function bytes(s, from, n)
    local t = {}
    for i = 0, n - 1 do t[i] = s:byte(from + i) end
    return t
end

local memo = {}
-- Checks an Ed25519 signature: pub (32 bytes), msg (string), sig (64 bytes), all raw strings.
function V.Ed25519(pub, msg, sig)
    if type(pub) ~= "string" or #pub ~= 32 or type(sig) ~= "string" or #sig ~= 64 or type(msg) ~= "string" then return false end
    local key = pub .. sig .. V.Sha512(msg)
    if memo[key] ~= nil then return memo[key] end
    local s = bytes(sig, 33, 32)
    -- s must be below L (no second signature for the same message)
    local below = false
    for i = 31, 0, -1 do
        if s[i] ~= Lb[i] then below = s[i] < Lb[i]; break end
    end
    local ok = false
    local q = below and unpackneg(bytes(pub, 1, 32))
    if q then
        local h = V.Sha512(sig:sub(1, 32) .. pub .. msg)
        local hx = {}
        for i = 0, 63 do hx[i] = h:byte(i + 1) end
        local hs = modL(hx)
        local p = { gf(), gf(), gf(), gf() }
        scalarmult(p, q, hs)
        local b = { gf(), gf(), gf1 and gf({ 1 }), gf() }
        set(b[1], BX); set(b[2], BY); M(b[4], BX, BY)
        local sb = { gf(), gf(), gf(), gf() }
        scalarmult(sb, b, s)
        add(p, sb)
        local t = packPoint(p)
        ok = true
        for i = 0, 31 do if t[i] ~= sig:byte(i + 1) then ok = false; break end end
    end
    memo[key] = ok
    return ok
end

-- The same, from hex text.
function V.Ed25519Hex(pubHex, msg, sigHex)
    local pub, sig = fromhex(pubHex), fromhex(sigHex)
    return pub ~= nil and sig ~= nil and V.Ed25519(pub, msg, sig)
end

return V
