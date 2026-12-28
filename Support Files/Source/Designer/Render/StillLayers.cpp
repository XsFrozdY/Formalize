#include "Render/StillLayers.h"
#include "Core/Trace.h"
#include "Doc/Print.h"
#include <algorithm>
#include <cmath>

namespace fz {

namespace {
constexpr int kRests = 2;           // pictures a piece stays the same before it goes into a layer,
constexpr int kRestsAgain = 40;     // and once it has changed (a bar that stands still for a moment); longer each time
constexpr double kMostLayers = 14;  // all layers together: this many times the canvas
Rect Join(const Rect& a, const Rect& b) { return { std::min(a.l, b.l), std::min(a.t, b.t), std::max(a.r, b.r), std::max(a.b, b.b) }; }
} // namespace

void StillLayers::Clear() {
    for (auto& kv : kept_) { SafeRelease(kv.second.bmp); SafeRelease(kv.second.rt); }
    kept_.clear();
    seen_.clear();
    view_ = 0;
}

void StillLayers::Begin(uint64_t view) {
    ++turn_;
    if (view != view_) Clear();   // (while the view moves there is nothing to keep)
    view_ = view;
}

StillLayers::Piece StillLayers::See(uint64_t id, uint64_t print, const std::function<Rect()>& covers) {
    Seen& s = seen_[id];
    const bool fresh = !s.used;
    if (s.used + 1 != turn_ || s.print != print || !print) {
        if (!fresh && s.print != print) s.changes = std::min(s.changes + 1, 6);
        s.print = print;
        s.same = 0;
    } else ++s.same;
    const int need = s.changes ? kRestsAgain << (s.changes - 1) : kRests;
    Piece p;
    p.print = print;
    p.rests = print && s.same >= need;
    // What moves keeps the whole way it has been seen on, so the layers settle.
    if (fresh || !p.rests || s.same == need) {
        const Rect at = covers().Inset(-2);
        s.on = fresh || p.rests ? at : Join(s.on, at);
    }
    s.used = turn_;
    p.on = s.on;
    return p;
}

void StillLayers::Draw(Gfx& g, const Rect& c, const std::vector<Piece>& all, const D2D1_MATRIX_3X2_F& view,
                       const std::function<bool(Gfx&, size_t, const D2D1_MATRIX_3X2_F&)>& draw, uint64_t ground, const std::function<void(Gfx&)>& paintGround) {
    FZ_TRACE();
    FLOAT dx = 96, dy = 96;
    g.rt()->GetDpi(&dx, &dy);
    // The order things are drawn in: single pieces, and layers of what rests. A piece goes into the lowest layer it can
    // get down to without passing something it touches.
    struct Step { bool one = false; std::vector<size_t> in; Rect on; };
    std::vector<Step> steps;
    for (size_t n = 0; n < all.size(); ++n) {
        const Piece& p = all[n];
        size_t into = steps.size();
        if (p.rests)
            for (size_t i = steps.size(); i-- > 0;) {
                const Step& s = steps[i];
                const bool touches = s.on.Intersects(p.on);
                if (s.one) { if (touches) break; continue; }
                into = i;
                if (touches && std::any_of(s.in.begin(), s.in.end(), [&](size_t q) { return all[q].on.Intersects(p.on); })) break;
            }
        if (into == steps.size()) { steps.emplace_back(); steps.back().on = p.on; steps.back().one = !p.rests; }
        steps[into].in.push_back(n);
        steps[into].on = Join(steps[into].on, p.on);
    }

    const D2D1_SIZE_U whole = g.rt()->GetPixelSize();
    double room = kMostLayers * std::max(1u, whole.width) * std::max(1u, whole.height);
    std::vector<uint64_t> torn;
    for (Step& s : steps) {
        if (s.one) { draw(g, s.in[0], view); continue; }
        const bool lowest = ground && &s == &steps.front();
        if (lowest) s.on = c;
        const Rect on{ std::max(s.on.l, c.l), std::max(s.on.t, c.t), std::min(s.on.r, c.r), std::min(s.on.b, c.b) };
        if (on.r <= on.l || on.b <= on.t) continue;
        const D2D1_RECT_U px{ (UINT32)std::max(0.0, std::floor(on.l * dx / 96)), (UINT32)std::max(0.0, std::floor(on.t * dy / 96)),
                              std::min(whole.width, (UINT32)std::max(0.0, std::ceil(on.r * dx / 96))), std::min(whole.height, (UINT32)std::max(0.0, std::ceil(on.b * dy / 96))) };
        if (px.right <= px.left || px.bottom <= px.top) continue;
        const D2D1_SIZE_U size{ px.right - px.left, px.bottom - px.top };
        room -= (double)size.width * size.height;
        Print key;
        if (lowest) key.Word(ground);
        key.Bytes(&px, sizeof px);
        for (const size_t n : s.in) key.Word(all[n].print);
        auto it = kept_.find(key.h);
        const D2D1_POINT_2F at{ px.left * 96 / dx, px.top * 96 / dy };
        if (it == kept_.end() && room >= 0) {
            Layer made;
            const D2D1_SIZE_F dips{ size.width * 96 / dx, size.height * 96 / dy };
            if (SUCCEEDED(g.rt()->CreateCompatibleRenderTarget(&dips, &size, nullptr, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &made.rt)) && made.rt) {
                bool full = true;
                made.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                made.rt->BeginDraw();
                made.rt->Clear(D2D1::ColorF(0, 0, 0, 0));
                {
                    Gfx own(made.rt);
                    if (lowest) {
                        made.rt->SetTransform(D2D1::Matrix3x2F::Translation(-at.x, -at.y));
                        paintGround(own);
                    }
                    const D2D1_MATRIX_3X2_F there = D2D1::Matrix3x2F(view._11, view._12, view._21, view._22, view._31, view._32) * D2D1::Matrix3x2F::Translation(-at.x, -at.y);
                    for (const size_t n : s.in) if (!draw(own, n, there)) full = false;
                }
                if (SUCCEEDED(made.rt->EndDraw()) && SUCCEEDED(made.rt->GetBitmap(&made.bmp))) { it = kept_.emplace(key.h, made).first; if (!full) torn.push_back(key.h); }
                else SafeRelease(made.rt);
            }
        }
        if (it == kept_.end()) { for (const size_t n : s.in) draw(g, n, view); continue; }
        it->second.used = turn_;
        g.rt()->SetTransform(D2D1::Matrix3x2F::Identity());
        g.rt()->DrawBitmap(it->second.bmp, D2D1::RectF(at.x, at.y, at.x + size.width * 96 / dx, at.y + size.height * 96 / dy), 1.f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    }
    for (const uint64_t k : torn) kept_[k].used = 0;   // (something of it was still being made)
    for (auto it = kept_.begin(); it != kept_.end();) {
        if (it->second.used == turn_) { ++it; continue; }
        SafeRelease(it->second.bmp);
        SafeRelease(it->second.rt);
        it = kept_.erase(it);
    }
    if (turn_ % 300 == 0) for (auto it = seen_.begin(); it != seen_.end();) { if (it->second.used == turn_) ++it; else it = seen_.erase(it); }
    g.rt()->SetTransform(view);
}

} // namespace fz
