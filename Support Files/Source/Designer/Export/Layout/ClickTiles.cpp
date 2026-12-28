// The addon export: where a line is clicked. A frame of the game is clicked inside an upright rectangle and
// nothing else, and may not be moved or switched by an addon in combat, so a line is covered by rectangles that
// stand still: they work in combat like any other button.
#include "Parts/Parts.h"

namespace sx {

namespace {

struct Run { int from, to, a, b; };   // rows (or columns) from..to: covered from a up to b (px)

// The line cut into bands of `step` px across: each band's covered stretches at its middle, equal neighbours joined.
std::vector<Run> Bands(const std::vector<Poly>& lines, const std::vector<bool>& closed, double width, uint32_t cap, const Box& box, int step, bool columns) {
    FZ_TRACE();
    const int u0 = static_cast<int>(std::floor(columns ? box.y0 : box.x0)), u1 = static_cast<int>(std::ceil(columns ? box.y1 : box.x1));
    const int v0 = static_cast<int>(std::floor(columns ? box.x0 : box.y0)), v1 = static_cast<int>(std::ceil(columns ? box.x1 : box.y1));
    std::vector<Run> done, open;
    std::vector<char> on(static_cast<size_t>(std::max(1, u1 - u0)));
    for (int v = v0; v < v1; v += step) {
        const double mid = v + step / 2.0;
        std::fill(on.begin(), on.end(), 0);
        for (size_t i = 0; i < lines.size(); ++i) {
            const Poly& p = lines[i];
            const size_t segs = closed[i] ? p.size() : p.size() - 1;
            for (size_t k = 0; k < segs; ++k) {   // only near its pieces
                const Pt a = p[k], b = p[(k + 1) % p.size()];
                const double av = columns ? a.x : a.y, bv = columns ? b.x : b.y, au = columns ? a.y : a.x, bu = columns ? b.y : b.x;
                if (std::min(av, bv) - width > mid || std::max(av, bv) + width < mid) continue;
                const int f = std::max(u0, static_cast<int>(std::floor(std::min(au, bu) - width))), t = std::min(u1, static_cast<int>(std::ceil(std::max(au, bu) + width)));
                for (int u = f; u < t; ++u) {
                    char& c = on[static_cast<size_t>(u - u0)];
                    if (c) continue;
                    const Pt q = columns ? Pt{mid, u + 0.5} : Pt{u + 0.5, mid};
                    const Poly piece = {a, b};
                    const bool first = !closed[i] && k == 0, last = !closed[i] && k + 1 == segs;
                    // inside the line a piece ends round (a bend); at the line's own ends as the line does
                    if (!OnLine(piece, false, width, 0, q)) { if (!(first || last) || cap != 2 || !OnLine(p, false, width, cap, q)) continue; }
                    else if ((first || last) && !OnLine(p, false, width, cap, q)) continue;
                    c = 1;
                }
            }
        }
        std::vector<Run> now;
        for (int u = u0; u < u1;) {
            if (!on[static_cast<size_t>(u - u0)]) { ++u; continue; }
            int e = u;
            while (e < u1 && on[static_cast<size_t>(e - u0)]) ++e;
            Run r{v, v + step, u, e};
            for (auto it = open.begin(); it != open.end(); ++it)
                if (it->a == r.a && it->b == r.b) { r.from = it->from; open.erase(it); break; }
            now.push_back(r);
            u = e;
        }
        done.insert(done.end(), open.begin(), open.end());
        open = std::move(now);
    }
    done.insert(done.end(), open.begin(), open.end());
    return done;
}

}  // namespace

bool OnLine(const Poly& p, bool closed, double width, uint32_t cap, Pt q) {
    const double r = width / 2;
    const size_t segs = closed ? p.size() : p.size() - 1;
    for (size_t k = 0; k < segs; ++k) {
        const Pt a = p[k], b = p[(k + 1) % p.size()];
        const double dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
        if (len < 1e-9) { if (std::hypot(q.x - a.x, q.y - a.y) <= r && (cap == 0 || closed)) return true; continue; }
        const double along = ((q.x - a.x) * dx + (q.y - a.y) * dy) / len, off = std::fabs((q.x - a.x) * dy - (q.y - a.y) * dx) / len;
        if (along >= 0 && along <= len) { if (off <= r) return true; continue; }
        const double past = along < 0 ? -along : along - len;
        const bool end = !closed && (along < 0 ? k == 0 : k + 1 == segs);
        if (!end || cap == 0) { if (std::hypot(past, off) <= r) return true; }   // a bend, or a rounded end
        else if (cap == 2) { if (past <= r && off <= r) return true; }           // squared
        else if (cap == 3) { if (past + off <= r) return true; }                 // pointed
    }
    return false;
}

std::vector<ClickTile> ClickTiles(const std::vector<const Shape*>& shapes, double width, uint32_t cap, int x0, int y0) {
    FZ_TRACE();
    std::vector<Poly> lines;
    std::vector<bool> closed;
    Box box;
    for (const Shape* s : shapes) {
        bool c = false;
        Poly p = Flatten(*s, c);
        if (p.size() < 2) continue;
        for (const Pt& q : p) { box.Add(q.x - width / 2, q.y - width / 2); box.Add(q.x + width / 2, q.y + width / 2); }
        lines.push_back(std::move(p));
        closed.push_back(c);
    }
    std::vector<ClickTile> out;
    if (lines.empty()) return out;
    for (int step = 1;; ++step) {
        const std::vector<Run> rows = Bands(lines, closed, width, cap, box, step, false), cols = Bands(lines, closed, width, cap, box, step, true);
        const bool upright = cols.size() < rows.size();
        const std::vector<Run>& best = upright ? cols : rows;
        if (best.size() > kMostClickTiles && step < 64) continue;
        for (const Run& r : best)
            out.push_back(upright ? ClickTile{r.from - x0, r.a - y0, r.to - r.from, r.b - r.a} : ClickTile{r.a - x0, r.from - y0, r.b - r.a, r.to - r.from});
        return out;
    }
}

}  // namespace sx
