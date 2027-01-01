// The Effects on the graphics card: each does what its file in Render/Fx does, pixel for pixel, so a picture looks the
// same whichever of the two made it (SelfTestFxCard.cpp compares them). Build/shaders.sh makes Effects.inc of this.
cbuffer C : register(b0) {
    int2 size;            // the picture
    int kind, flags;
    float4 a, b, c, d, e, f;
    float4 c0, c1, c2;
};
Texture2D<float4> T0 : register(t0);
Texture2D<float4> T1 : register(t1);
Texture2D<float4> T2 : register(t2);
RWTexture2D<float4> O : register(u0);
SamplerState unused : register(s0);

static const float PI = 3.14159265358979;

float4 GetIn(Texture2D<float4> T, int2 p, int2 n) { return any(p < 0) || any(p >= n) ? 0 : T.Load(int3(p, 0)); }
float4 Get(Texture2D<float4> T, int2 p) { return GetIn(T, p, size); }
float4 SampleIn(Texture2D<float4> T, float2 p, int2 n) {
    const float2 q = floor(p), t = p - q;
    const int2 i = (int2)clamp(q, -4, (float2)n + 4);
    return lerp(lerp(GetIn(T, i, n), GetIn(T, i + int2(1, 0), n), t.x), lerp(GetIn(T, i + int2(0, 1), n), GetIn(T, i + int2(1, 1), n), t.x), t.y);
}
float4 Sample(Texture2D<float4> T, float2 p) { return SampleIn(T, p, size); }

uint Mix(uint h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }
float Rnd(int x, int y, int z) {
    uint h = Mix((uint)x * 0x9E3779B1u + 0x1234567u);
    h = Mix(h ^ ((uint)y * 0x85EBCA77u + 0x89ABCDEu));
    h = Mix(h ^ ((uint)z * 0xC2B2AE3Du + 0x3C6EF37u));
    return h * 2.3283064365386963e-10;
}
float Noise3(float3 p, int seed) {
    const float3 q = floor(p), r = p - q, t = r * r * (3 - 2 * r);
    const int3 i = (int3)q;
#define AT(X_, Y_, Z_) Rnd((i.x + (X_)) * 73856093 + seed, i.y + (Y_), i.z + (Z_))
    const float z0 = lerp(lerp(AT(0, 0, 0), AT(1, 0, 0), t.x), lerp(AT(0, 1, 0), AT(1, 1, 0), t.x), t.y);
    const float z1 = lerp(lerp(AT(0, 0, 1), AT(1, 0, 1), t.x), lerp(AT(0, 1, 1), AT(1, 1, 1), t.x), t.y);
    return lerp(z0, z1, t.z);
}
float Smooth(float e0, float e1, float x) {
    if (e1 <= e0) return x < e0 ? 0 : 1;
    const float t = saturate((x - e0) / (e1 - e0));
    return t * t * (3 - 2 * t);
}
float2 Turn(float2 p, float2 m, float sn, float cs) { const float2 q = p - m; return m + float2(q.x * cs - q.y * sn, q.x * sn + q.y * cs); }
float2 Turn(float2 p, float2 m, float by) { float sn, cs; sincos(by, sn, cs); return Turn(p, m, sn, cs); }
float2 Perp(float2 v) { return float2(-v.y, v.x); }

// 0 over, 1 add, 2 screen, 3 sub, 4 mul, 5 key
float4 Blend(float4 x, float4 s, int mode) {
    if (mode == 1) {
        x.rgb = min(1, x.rgb + s.rgb);
        x.a = min(1, max(x.a, max(x.r, max(x.g, x.b))));
        return x;
    }
    if (mode == 2) {
        x.rgb = x.rgb + s.rgb - x.rgb * s.rgb;
        x.a = max(x.a, max(x.r, max(x.g, x.b)));
        return x;
    }
    if (mode == 3) { x.rgb = max(0, x.rgb - s.rgb * x.a); return x; }
    if (mode == 4) {
        x.rgb *= 1 - s.a + s.rgb;
        const float dark = s.a - (s.r + s.g + s.b) / 3;
        x.a = min(1, x.a + max(0, dark) * (1 - x.a));
        return x;
    }
    if (mode == 5) {
        if (s.a < 0.5) return x;
        s = float4(s.rgb / s.a, 1);
    }
    return s + x * (1 - s.a);
}

// ------------------------------------------------------------------ blurs, moves

// One box pass: a.x = the radius; kind 1 = along rows; flags 1 = the edge goes on
[numthreads(8, 8, 1)] void Box(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const int2 by = kind ? int2(1, 0) : int2(0, 1);
    const int r = (int)a.x, n = kind ? size.x : size.y, at = kind ? id.x : id.y;
    float4 sum = 0;
    if (flags & 1) {
        for (int k = -r; k <= r; ++k) sum += T0.Load(int3(clamp(id.xy + by * k, 0, size - 1), 0));
        sum += (T0.Load(int3(clamp(id.xy - by * (r + 1), 0, size - 1), 0)) + T0.Load(int3(clamp(id.xy + by * (r + 1), 0, size - 1), 0))) * (a.x - r);
    } else {
        const int from = max(-r, -at), to = min(r, n - 1 - at);
        for (int k = from; k <= to; ++k) sum += T0.Load(int3(id.xy + by * k, 0));
        sum += (Get(T0, id.xy - by * (r + 1)) + Get(T0, id.xy + by * (r + 1))) * (a.x - r);
    }
    O[id.xy] = sum / (2 * a.x + 1);
}

// Every pixel from where the matrix says (a: its four numbers, b.xy: its move)
[numthreads(8, 8, 1)] void Affine(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    O[id.xy] = Sample(T0, float2(id.x * a.x + id.y * a.z, id.x * a.y + id.y * a.w) + b.xy);
}

// Half of a smear (Fx.h's Smear). kind 0: moved by a.xy; 1: turned about a.xy (a.zw = sine, cosine); 2: grown about
// a.xy by a.z; 3: grown in waves (b: t, zoom, radius, strength; c.xy direction, c.z 1 = along it, c.w seed's number)
// flags: 0 the average, 1 the brightest, 2 the darkest
[numthreads(8, 8, 1)] void Smear(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const float2 p = id.xy;
    float2 o = p + a.xy;
    if (kind == 1) o = Turn(p, a.xy, a.z, a.w);
    if (kind == 2) o = a.xy + (p - a.xy) / a.z;
    if (kind == 3) {
        const float along = c.z > 0 ? dot(p - a.xy, c.xy) : distance(p, a.xy);
        const float k = b.y * b.x * (1 + b.w * sin(2 * PI * (along / b.z + c.w)) + b.w * (Noise3(float3(p / b.z, 0), (int)d.x) - 0.5));
        o = a.xy + (p - a.xy) / max(0.05, 1 + k);
    }
    const float4 q = Sample(T0, o), x = T0.Load(int3(id.xy, 0));
    if (flags == 0) { O[id.xy] = (x + q) / 2; return; }
    const float lq = q.r + q.g + q.b, lx = x.r + x.g + x.b;
    O[id.xy] = (flags == 1 ? lq > lx : lq < lx || (lq == lx && q.a < x.a)) ? q : x;
}

// ------------------------------------------------------------------ glow and shadow

float Bend(float t, float mid) { return t < mid ? t / mid * 0.5 : 0.5 + (t - mid) / (1 - mid) * 0.5; }

// kind 0: what glows (a.x threshold; flags 1 = by colour). kind 1: its colour (a: intensity, loops, phase, middle;
// flags 0 as it is, 1 one colour, 2 black to white, 3 c0 to c1, 4 three colours in the order b.xyz)
[numthreads(8, 8, 1)] void Glow(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    float4 p = T0.Load(int3(id.xy, 0));
    if (kind == 0) {
        const float v = flags & 1 ? max(p.r, max(p.g, p.b)) : p.a;
        O[id.xy] = p * (a.x <= 0 ? 1 : saturate((v - a.x) / max(0.02, 1 - a.x)));
        return;
    }
    if (p.a > 0) {
        const float v = saturate(p.a), al = saturate(v * a.x), t = frac((1 - v) * a.y + a.z);
        if (flags == 0) p.rgb = saturate(p.rgb * a.x);
        else if (flags == 1) p.rgb = c0.rgb * al;
        else if (flags == 2) p.rgb = v * al;
        else if (flags == 3) p.rgb = lerp(c0.rgb, c1.rgb, Bend(t, a.w)) * al;
        else {
            const float3 all[3] = { c0.rgb, c1.rgb, c2.rgb };
            const float u = t * 3;
            const int k = min(2, (int)u), from = (int)(k == 0 ? b.x : k == 1 ? b.y : b.z), to = (int)(k == 0 ? b.y : k == 1 ? b.z : b.x);
            p.rgb = lerp(all[from], all[to], Bend(u - k, a.w)) * al;
        }
        p.a = al;
    }
    O[id.xy] = p;
}

// T0 = the shadow, T1 = the Component. a: spread, noise, opacity; kind = the blend mode
[numthreads(8, 8, 1)] void Shadow(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    float v = T0.Load(int3(id.xy, 0)).a;
    if (a.x > 0) v = saturate(v / max(0.02, 1 - a.x));
    if (a.y > 0) v *= 1 - a.y * Rnd(id.x, id.y, 0);
    const float al = saturate(v * a.z), sum = (c0.r + c0.g + c0.b) / 3;
    float4 x = 0;
    if (kind == 1 || kind == 2) x = Blend(x, float4(c0.rgb * al, 0), kind);
    else if (kind == 3) x.a = saturate(al * sum);
    else if (kind == 4) x.a = saturate(al * (1 - sum));
    else x = Blend(x, float4(c0.rgb * al, al), kind);
    O[id.xy] = Blend(x, T1.Load(int3(id.xy, 0)), 0);
}

// ------------------------------------------------------------------ colours

float3 ToHsl(float3 v) {
    const float mx = max(v.r, max(v.g, v.b)), mn = min(v.r, min(v.g, v.b)), q = mx - mn, l = (mx + mn) / 2;
    if (q < 1e-7) return float3(0, 0, l);
    const float h = mx == v.r ? fmod((v.g - v.b) / q + 6, 6) : mx == v.g ? (v.b - v.r) / q + 2 : (v.r - v.g) / q + 4;
    return float3(h * 60, q / (1 - abs(2 * l - 1) + 1e-7), l);
}
float3 ToRgb(float3 v) {
    const float h = fmod(fmod(v.x, 360) + 360, 360) / 60, q = (1 - abs(2 * v.z - 1)) * v.y, x = q * (1 - abs(fmod(h, 2) - 1)), m = v.z - q / 2;
    const int k = min(5, (int)h);
    const float3 o = k == 0 ? float3(q, x, 0) : k == 1 ? float3(x, q, 0) : k == 2 ? float3(0, q, x) : k == 3 ? float3(0, x, q) : k == 4 ? float3(x, 0, q) : float3(q, 0, x);
    return o + m;
}
float Level(float v) { return b.x + (b.y - b.x) * pow(saturate((v - a.x) / (abs(a.y - a.x) < 1e-4 ? 1e-4 : a.y - a.x)), a.z); }

// kind 0 tint, 1 hue and saturation, 2 levels, 3 gradient map, 4 posterize
[numthreads(8, 8, 1)] void Colours(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    float4 p = T0.Load(int3(id.xy, 0));
    if (p.a > 1e-5) {
        float4 v = float4(p.rgb / p.a, p.a);
        const float lum = dot(v.rgb, float3(0.299, 0.587, 0.114));
        if (kind == 0) v.rgb += (lerp(c0.rgb, c1.rgb, lum) - v.rgb) * a.x;
        if (kind == 1) {   // a: hue, saturation, light; flags 1 = one colour
            float3 h = ToHsl(v.rgb);
            if (flags & 1) { h.x = a.x; h.y = saturate(0.5 + a.y / 2); }
            else { h.x += a.x; h.y = saturate(a.y < 0 ? h.y * (1 + a.y) : h.y + (1 - h.y) * a.y * (h.y > 0.01 ? 1 : 0)); }
            h.z = a.z < 0 ? h.z * (1 + a.z) : h.z + (1 - h.z) * a.z;
            v.rgb = ToRgb(h);
        }
        if (kind == 2) {
            if (flags & 1) v.r = Level(v.r);
            if (flags & 2) v.g = Level(v.g);
            if (flags & 4) v.b = Level(v.b);
            if (flags & 8) v.a = Level(v.a);
        }
        if (kind == 3) v.rgb += ((lum < a.x ? lerp(c0.rgb, c1.rgb, lum / a.x) : lerp(c1.rgb, c2.rgb, (lum - a.x) / (1 - a.x))) - v.rgb) * a.y;
        if (kind == 4) v.rgb = floor(v.rgb * a.x + 0.5) / a.x;
        const float al = saturate(v.a);
        p = float4(saturate(v.rgb) * al, al);
    }
    O[id.xy] = p;
}

// ------------------------------------------------------------------ distortions: a = the box in the picture (left, top, width, height)

float Free(float2 p, int pin) {   // 0 none, 1 centre, 2 left, 3 right, 4 top, 5 bottom, 6 all
    if (pin == 0) return 1;
    const float2 u = (p - a.xy) / a.zw;
    if (pin == 1) return saturate(length(u - 0.5) * 2);
    float k = 1;
    if (pin == 2 || pin == 6) k = min(k, u.x / 0.2);
    if (pin == 3 || pin == 6) k = min(k, (1 - u.x) / 0.2);
    if (pin == 4 || pin == 6) k = min(k, u.y / 0.2);
    if (pin == 5 || pin == 6) k = min(k, (1 - u.y) / 0.2);
    return saturate(k);
}
float WaveOf(int type, float p) {
    const float q = frac(p), u2 = frac(p * 2) * 2 - 1, u1 = q * 2 - 1;
    switch (type) {
    case 1: return q < 0.5 ? 1 : -1;
    case 2: return 1 - 4 * abs(frac(p + 0.25) - 0.5);
    case 3: return 2 * q - 1;
    case 4: return (q < 0.5 ? 1 : -1) * sqrt(max(0, 1 - u2 * u2));
    case 5: return 2 * sqrt(max(0, 1 - u1 * u1)) - 1;
    case 6: return (q < 0.5 ? 1 : -1) * (1 - sqrt(max(0, 1 - u2 * u2)));
    case 7: return Rnd((int)floor(p * 8), 0, 0) * 2 - 1;
    case 8: return Noise3(float3(p * 4, 0, 0), 7) * 2 - 1;
    }
    return sin(2 * PI * q);
}
float Rough(float2 p, int k) {   // b: amount, size, evolution, base; c.x octaves, c.y seed
    float v = 0, am = 1, sum = 0, q = 1 / b.w;
    for (int o = 0; o < (int)c.x; ++o) { v += (Noise3(float3(p * q, b.z + o * 9), (int)c.y + k * 131 + o) * 2 - 1) * am; sum += am; am *= 0.5; q *= 2; }
    return v / sum;
}
float2 From(float2 p) {
    if (kind == 0) {   // wave: b: height, width, phase, type; c.xy direction; flags = pinned edge
        const float off = b.x * WaveOf((int)b.w, dot(p - a.xy, c.xy) / b.y - b.z) * Free(p, flags);
        return p + Perp(c.xy) * off;
    }
    if (kind == 1) {   // turbulent displace: c.z type (0 both, 1 v, 2 h, 3 bulge, 4 twist)
        const int type = (int)c.z;
        float2 o = 0;
        if (type == 3) o = (p - (floor(p / b.y) + 0.5) * b.y) / b.y * Rough(p, 0) * b.x;
        else if (type == 4) o = Turn(p, a.xy + a.zw / 2, Rough(p, 0) * b.x / max(a.z, a.w) * 3) - p;
        else { if (type != 1) o.x = Rough(p, 0) * b.x; if (type != 2) o.y = Rough(p, 1) * b.x; }
        return p + o * Free(p, flags);
    }
    if (kind == 2) {   // twirl: b: middle, radius, angle
        const float q = distance(p, b.xy);
        return q >= b.z ? p : Turn(p, b.xy, -b.w * (1 - q / b.z) * (1 - q / b.z));
    }
    if (kind == 3) {   // bulge: b: middle, radii; c: height, taper; flags 1 = all edges pinned
        const float q = length((p - b.xy) / b.zw);
        if (q >= 1 + c.y) return p;
        float k = q < 1 ? 1 - q * q : 0;
        if (c.y > 0) k *= 1 - Smooth(1 - c.y, 1, q);
        if (flags & 1) k *= saturate(min(min(p.x - a.x, a.x + a.z - p.x), min(p.y - a.y, a.y + a.w - p.y)) / (0.2 * min(a.z, a.w)));
        return b.xy + (p - b.xy) * (c.x >= 0 ? 1 / (1 + c.x * k) : 1 - c.x * k);
    }
    // ripple: b: middle, radius, width; c: height, phase; flags 1 = symmetric
    const float q = distance(p, b.xy);
    if (q > b.z || q < 1e-6) return p;
    const float k = c.x * sin(2 * PI * frac(q / b.w - c.y)) * Smooth(0, 0.25, 1 - q / b.z);
    const float2 n = (p - b.xy) / q;
    return flags & 1 ? p + n * k : p + n * (k * 0.6) + Perp(n) * (k * 0.8);
}
[numthreads(8, 8, 1)] void Distort(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    O[id.xy] = Sample(T0, From(id.xy));
}

// ------------------------------------------------------------------ drawn into what is there: a = the box

float4 Ramp(float4 p, float2 at, int2 id) {   // b: from, to; c: scatter, mix, length2; flags 1 = round
    float2 q = at;
    if (c.x > 0) q += (float2(Rnd(id.x, id.y, 0), Rnd(id.y, id.x, 1)) - 0.5) * c.x;
    const float3 v = lerp(c0.rgb, c1.rgb, saturate(flags & 1 ? distance(q, b.xy) / sqrt(c.z) : dot(q - b.xy, b.zw - b.xy) / c.z));
    p.rgb += (v * p.a - p.rgb) * (1 - c.y);
    return p;
}
float4 Grain(float4 p, float2 at) {   // b: amount, size, picture; flags 1 colour, 2 clip
    float3 n;
    for (int k = 0; k < 3; ++k) n[k] = Rnd((int)(at.x / b.y), (int)(at.y / b.y), (int)b.z * 3 + (flags & 1 ? k : 0));
    float3 v = p.rgb / p.a + (n * 2 - 1) * b.x;
    if (!(flags & 2)) v = v > 1 ? v - 1 : v < 0 ? v + 1 : v;
    p.rgb = saturate(v) * p.a;
    return p;
}
float4 Clouds(float4 p, float2 at) {   // b: size, contrast, brightness, share below; c: finer, evolution, opacity, turn; d: move, octaves, seed; flags 1 invert; e.x type, e.y blend mode (6 = opaque)
    const int type = (int)e.x;   // 0 basic, 1 turbulent, 2 turbulent sharp, 3 turbulent smooth, 4 max, 5 strings, 6 dynamic, 7 cloudy
    const float2 q = Turn(at, a.xy, -c.w) - a.xy - d.xy;
    float v = 0, am = 1, sum = 0, k = 1 / b.x;
    for (int o = 0; o < (int)d.z; ++o) {
        float n = Noise3(float3(q.x * k + (type == 6 ? v * 2 : 0), q.y * k * (type == 5 ? 0.15 : 1), c.y * (type == 7 ? 0.4 : 1) + o * 5), (int)d.w + o * 17);
        if (type >= 1 && type <= 4) n = abs(2 * n - 1);
        if (type == 2) n = sqrt(n);
        if (type == 3) n = n * n * (3 - 2 * n);
        if (type == 4) { v = max(v, n * am); sum = 1; } else { v += n * am; sum += am; }
        am *= b.w; k *= c.x;
    }
    v = saturate((v / max(1e-6, sum) - 0.5) * b.y * 1.6 + 0.5 + b.z);
    if (flags & 1) v = 1 - v;
    const float keep = p.a, l = saturate(c.z) * keep;
    if (e.y > 5.5) p.rgb += (c0.rgb * v * keep - p.rgb) * saturate(c.z);
    else p = Blend(p, float4(c0.rgb * v * l, e.y > 4.5 ? v * l : l), (int)e.y);
    return float4(min(p.rgb, keep), keep);
}
float4 Gleam(float4 p, float2 at) {   // b: where, width, soft, strength; c.x lean
    const float q = abs(at.x - a.x + (at.y - a.y - a.w / 2) * c.x - b.x) / (b.y / 2);
    if (q >= 1) return p;
    const float v = saturate((b.z > 0 ? Smooth(0, b.z, 1 - q) : 1) * b.w) * p.a;
    p.rgb = min(p.a, p.rgb + c0.rgb * v);
    return p;
}
float3 Nb(int2 p) { return Get(T0, p).rgb; }
float4 Edges(float4 p, int2 i) {   // b.x mix; flags 1 invert
    const float3 tl = Nb(i + int2(-1, -1)), t = Nb(i + int2(0, -1)), tr = Nb(i + int2(1, -1)), l = Nb(i + int2(-1, 0)), r = Nb(i + int2(1, 0)),
                 bl = Nb(i + int2(-1, 1)), m = Nb(i + int2(0, 1)), br = Nb(i + int2(1, 1));
    const float3 gx = tr + 2 * r + br - tl - 2 * l - bl, gy = bl + 2 * m + br - tl - 2 * t - tr, v = saturate(sqrt(gx * gx + gy * gy) / 2);
    p.rgb = p.rgb * b.x + (flags & 1 ? 1 - v : v) * p.a * (1 - b.x);
    return p;
}
float4 Relief(float4 p, float2 at) {   // b: mix, contrast, direction
    const float v = saturate(0.5 + (dot(Sample(T0, at - b.zw), 1) - dot(Sample(T0, at + b.zw), 1)) / 4 * b.y);
    p.rgb = p.rgb * b.x + v * p.a * (1 - b.x);
    return p;
}
[numthreads(8, 8, 1)] void Drawn(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    float4 p = T0.Load(int3(id.xy, 0));
    if (p.a > 0) {
        switch (kind) {
        case 0: p = Ramp(p, id.xy, id.xy); break;
        case 1: p = Grain(p, id.xy); break;
        case 2: p = Clouds(p, id.xy); break;
        case 3: p = Gleam(p, id.xy); break;
        case 4: p = Edges(p, id.xy); break;
        case 5: p = Relief(p, id.xy); break;
        }
    }
    O[id.xy] = p;
}

// Mosaic: the average along one way, then the other. a: the first edge, the blocks' size; kind 1 = along rows; flags 1 = sharp
[numthreads(8, 8, 1)] void Blocks(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const int at = kind ? id.x : id.y, n = kind ? size.x : size.y;
    int k = (int)floor((at - a.x) / a.y);
    if (at < (int)floor(a.x + k * a.y + 0.5)) --k;
    if (at >= (int)floor(a.x + (k + 1) * a.y + 0.5)) ++k;
    const int from = max(0, (int)floor(a.x + k * a.y + 0.5)), to = min(n, (int)floor(a.x + (k + 1) * a.y + 0.5));
    if (flags & 1) { const int m = (from + to) / 2; O[id.xy] = Get(T0, kind ? int2(m, id.y) : int2(id.x, m)); return; }
    float4 sum = 0;
    for (int q = from; q < to; ++q) sum += T0.Load(int3(kind ? int2(q, id.y) : int2(id.x, q), 0));
    O[id.xy] = sum / max(1, to - from);
}

// Transitions: kind 0 wipe (b: direction, edge, feather; c.x half the span), 1 blocks (b: size, soft, done; c.x seed),
// 2 iris (b: middle, radius, feather; c: points, inner, turn), 3 blinds (b as the wipe; c.x width)
[numthreads(8, 8, 1)] void Gone(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const float2 p = id.xy;
    float k;
    if (kind == 0) k = 1 - Smooth(b.z, b.z + b.w, dot(p - a.xy - a.zw / 2, b.xy) + c.x);
    else if (kind == 1) {
        const float r = Rnd((int)(p.x / b.x), (int)(p.y / b.y), (int)c.x);
        k = Smooth(r * (1 + b.z) - b.z - 1e-6, r * (1 + b.z) + 1e-6, b.w * (1 + b.z) - 1e-4);
    } else if (kind == 2) {
        const float2 q = p - b.xy;
        const float an = (q.x == 0 && q.y == 0 ? 0 : atan2(q.x, -q.y)) - c.z, t = abs(frac(an / (2 * PI) * c.x + 0.5) - 0.5) * 2;
        const float edge = c.y >= 0.999 ? cos(PI / c.x) / cos((1 - t) * PI / c.x) : 1 + (c.y - 1) * t;
        k = 1 - Smooth(b.z, b.z + b.w, length(q) / edge);
    } else k = 1 - Smooth(b.z, b.z + b.w, frac(dot(p - a.xy, b.xy) / c.x) * c.x);
    O[id.xy] = T0.Load(int3(id.xy, 0)) * (1 - saturate(k));
}

// ------------------------------------------------------------------ two pictures

// kind 0: T1 over T0 by the blend mode `flags`, T1 times a.x; 1: T0 and T1 mixed, a.x of T1; 2: T0 times a.x;
// 3: T0 times T1's cover; 4: T1 - T0; 5: T0 + T1, kept a colour; 6: a matte (flags 1 by light, 2 the other way; a.x strength);
// 7: T0 and T1 mixed inside a moved box (a: the matrix back, b.xy its middle, b.zw half its size, c.x its scale, c.yz the move);
// 8: the brighter of T0 and T1 times a.x; 9: a stroke's ink T1 on T0 (a.x; flags 0 on it, 1 only it, 2 shows what is under it)
[numthreads(8, 8, 1)] void Two(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const float4 x = T0.Load(int3(id.xy, 0)), y = T1.Load(int3(id.xy, 0));
    float4 o = x;
    switch (kind) {
    case 0: o = Blend(x, y * a.x, flags); break;
    case 1: o = lerp(x, y, a.x); break;
    case 2: o = x * a.x; break;
    case 3: o = x * y.a; break;
    case 4: o = y - x; break;
    case 5: { const float al = saturate(x.a + y.a); o = float4(clamp(x.rgb + y.rgb, 0, al), al); break; }
    case 6: {
        float v = flags & 1 ? (y.a > 1e-5 ? dot(y.rgb, float3(0.299, 0.587, 0.114)) : 0) : y.a;
        if (flags & 2) v = 1 - v;
        o = x * (1 - a.x + a.x * v);
        break;
    }
    case 7: {
        const float2 q = float2(id.x * a.x + id.y * a.z, id.x * a.y + id.y * a.w) + c.yz - b.xy;
        o = lerp(x, y, saturate((b.z - abs(q.x)) * c.x + 0.5) * saturate((b.w - abs(q.y)) * c.x + 0.5));
        break;
    }
    case 8: o = max(x, y * a.x); break;
    case 9: {
        const float al = y.a * a.x;
        if (flags == 2) { o = x * al; break; }
        o = Blend(flags == 1 ? 0 : x, float4(c0.rgb * al, al), 0);
        break;
    }
    }
    O[id.xy] = o;
}

// For the window: a colour never brighter than its cover
[numthreads(8, 8, 1)] void Last(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const float4 p = T0.Load(int3(id.xy, 0));
    const float al = saturate(p.a);
    O[id.xy] = float4(clamp(p.rgb, 0, al), al);
}

// ------------------------------------------------------------------ many small things, in their order

struct Thing { float2 p, q; float r0, r1, soft, alpha; float4 c0, c1; int kind, mode; float turn; int tint; };
StructuredBuffer<Thing> Things : register(t3);
StructuredBuffer<uint> Starts : register(t4);   // for every 16 x 16 pixels, where its things begin in List
StructuredBuffer<uint> List : register(t5);

// T0 = what they are laid on (flags 1 = nothing), T1 = their own shape (a.xy its size)
[numthreads(8, 8, 1)] void Put(int3 id : SV_DispatchThreadID) {
    if (any(id.xy >= size)) return;
    const float2 at = id.xy;
    float4 x = flags & 1 ? 0 : T0.Load(int3(id.xy, 0));
    const uint tile = (uint)(id.y >> 4) * (uint)((size.x + 15) >> 4) + (uint)(id.x >> 4);
    for (uint n = Starts[tile], end = Starts[tile + 1]; n < end; ++n) {
        const Thing t = Things[List[n]];
        if (t.kind == 0) {   // a round-ended line
            const float2 w = t.q - t.p;
            const float l2 = dot(w, w), u = l2 > 0 ? saturate(dot(at - t.p, w) / max(1e-9, l2)) : 0;
            const float r = lerp(t.r0, t.r1, u), q = distance(at, t.p + w * u);
            if (q > r + 1) continue;
            const float cover = (r < 0.5 ? r * 2 : 1) * saturate((r + 0.5 - q) / max(1, r * t.soft));
            if (cover <= 0) continue;
            const float4 col = lerp(t.c0, t.c1, u);
            const float al = saturate(cover * t.alpha * col.a);
            x = Blend(x, float4(col.rgb * al, al), t.mode);
        } else if (t.kind == 1 || t.kind == 2) {   // a square, a star
            if (any(at < max(0, trunc(t.p - t.r0 * 1.5))) || any(at > trunc(t.p + t.r0 * 1.5) + 1)) continue;
            const float2 q = Turn(at, t.p, -t.turn) - t.p;
            float in_;
            if (t.kind == 1) in_ = t.r0 + 0.5 - max(abs(q.x), abs(q.y));
            else in_ = t.r0 * (1 - 1.1 * abs(frac((q.x == 0 && q.y == 0 ? 0 : atan2(q.x, -q.y)) / (2 * PI) * 5 + 0.5) - 0.5)) + 0.5 - length(q);
            const float al = saturate(saturate(in_) * t.alpha * t.c0.a);
            if (al > 0) x = Blend(x, float4(t.c0.rgb * al, al), t.mode);
        } else if (t.kind == 3) {   // a shape of its own
            const float2 g = (Turn(at, t.p, -t.turn) - t.p) * (a.x / max(0.8, 2 * t.r0)) + a.xy / 2;
            if (any(g < -1) || any(g > a.xy)) continue;
            const float4 v = SampleIn(T1, g, (int2)a.xy);
            if (v.a > 0) x = Blend(x, float4(t.tint ? t.c0.rgb * v.rgb : v.rgb, v.a) * t.alpha, t.mode);
        } else {   // a stroke's ink: the strongest cover wins
            const float2 w = t.q - t.p;
            const float q = distance(at, t.p + w * saturate(dot(at - t.p, w) / max(1e-9, dot(w, w))));
            x.a = max(x.a, saturate((t.r0 + 0.5 - q) / max(1, t.r0 * t.soft)));
        }
    }
    O[id.xy] = x;
}
