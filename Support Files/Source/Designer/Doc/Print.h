// A number for everything it is given: the same for the same, whatever else happens. What is worked out for a picture
// is kept under it, and made again when anything of it has changed.
#pragma once
#include "Anim/Pose.h"
#include "Doc/Node.h"
#include <cstdint>
#include <cstring>
#include <string>

namespace fz {

struct Print {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    void Word(uint64_t v) { h = (h ^ v) * 0xff51afd7ed558ccdull; h ^= h >> 32; }
    void Bytes(const void* p, size_t n) {
        const char* c = (const char*)p;
        Word(n);
        for (; n >= 8; c += 8, n -= 8) { uint64_t v; std::memcpy(&v, c, 8); Word(v); }
        if (n) { uint64_t v = 0; std::memcpy(&v, c, n); Word(v); }
    }
    void Num(double v) { uint64_t u; std::memcpy(&u, &v, 8); Word(u); }
    void Str(const std::string& s) { Bytes(s.data(), s.size()); }
    void Tint(const Color& c) { Num(c.r); Num(c.g); Num(c.b); Num(c.a); }
    void Place(Vec2 v) { Num(v.x); Num(v.y); }
    void Box(const Rect& r) { Num(r.l); Num(r.t); Num(r.r); Num(r.b); }
    void At(const anim::Pose& p) { for (const double v : { p.a, p.b, p.c, p.d, p.e, p.f, p.opacity }) Num(v); Word(p.moved); }
    void Drawn(const Shape& s) {   // everything of a Shape that is drawn
        Word(s.points.size());
        for (const PathPoint& p : s.points) { Place(p.p); Place(p.in); Place(p.out); }
        Word(s.barPath.size());
        for (const Vec2& p : s.barPath) Place(p);
        Word((uint64_t)s.closed | (uint64_t)s.fillOn << 1 | (uint64_t)s.strokeOn << 2 | (uint64_t)s.cap << 8 | (uint64_t)s.gradient.type << 16);
        Tint(s.fill); Tint(s.stroke); Num(s.strokeWidth);
        Place(s.gradient.from); Place(s.gradient.to);
        for (const GradientStop& q : s.gradient.stops) { Num(q.offset); Tint(q.color); Num(q.opacity); }
    }
    void Settings(const Node* n) {
        for (const auto& kv : n->props) { Str(kv.first); Str(kv.second); }
        Str(n->name); Str(n->frameType);
        Word((uint64_t)n->action | (uint64_t)n->visible << 1 | (uint64_t)n->level << 8);
    }
};

} // namespace fz
