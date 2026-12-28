#include "Ui/TimelinePanel.h"
#include "Tools/Modes.h"
#include "App.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Anim/Trigger.h"
#include "Tools/Transform.h"
#include <algorithm>
#include <cmath>

namespace fz {

namespace {
const double kRuler = 24, kRow = 22;
const char* kModes = "once=Once,loop=Loop,continuous=Continuous,endless=Endless";
} // namespace

TimelinePanel::TimelinePanel() : Panel(L"Timeline", "timeline", true) { readable_ = false; }

Rect TimelinePanel::Track() const {
    FZ_TRACE();
    Rect c = Content();
    return { c.l + LabelW(), c.t, c.r - 14, c.b };
}
double TimelinePanel::Visible() const { return Track().W() * msPerPx_; }
double TimelinePanel::TimeToX(double ms) const { return Track().l + (ms - viewStart_) / msPerPx_; }
double TimelinePanel::XToTime(double x) const { return std::max(0.0, viewStart_ + (x - Track().l) * msPerPx_); }

void TimelinePanel::Tick() {
    FZ_TRACE();
    if (!playing) return;
    double now = (double)GetTickCount64();
    if (lastTick_ > 0) playhead += now - lastTick_;
    lastTick_ = now;
    Node* n = app().Primary();
    double len = 0;
    if (n) len = anim::Length(n);
    else for (auto& r : app().doc.roots) len = std::max(len, anim::Length(r.get()));
    // No fixed end: the timeline is as long as its animations; playback wraps there.
    if (len > 0 && playhead > len) playhead = 0;
    app().Refresh();
}

void TimelinePanel::HeaderExtras(Gfx& g, Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    Rect pb{ r.r - 28, r.t + 3, r.r - 4, r.b - 3 };
    ui.IconButton(g, pb, playing ? "pause" : "play", playing ? L"Pause" : L"Play", [this] {
        playing = !playing; lastTick_ = 0;
    }, playing, true, L"Plays the animations (Space while the timeline has focus).");
    Rect gb{ pb.l - 28, pb.t, pb.l - 4, pb.b };
    ui.IconButton(g, gb, "graph", L"Graph editor", [this] { graph_ = !graph_; Invalidate(); }, graph_, true,
                  L"Value and speed graph of a channel's keyframes.");
    Rect tb{ gb.l - 104, pb.t, gb.l - 6, pb.b };
    g.FillRound(tb, 3, t.panel2);
    ui.TextField(g, tb, L"", anim::FormatTime(playhead), [this](const std::wstring& v) {
        double ms; if (anim::ParseTime(v, ms)) { playhead = ms; app().Refresh(); }
    }, false, L"0:00:00;000", L"Playhead time as H:M:S;ms. Click to type a time.");
    r.r = tb.l - 4;
    Node* n = app().Primary();
    if (n) {
        Rect mb{ r.r - 120, pb.t, r.r, pb.b };
        std::string cur = n->Prop("anim.mode", "once");
        std::wstring label = cur == "loop" ? L"Loop" : cur == "continuous" ? L"Continuous" : cur == "endless" ? L"Endless" : L"Once";
        ui.Dropdown(g, mb, L"", label, [this, n](const Rect& s) {
            std::vector<MenuItem> items;
            for (auto& part : Split(kModes, ',')) {
                auto kv = Split(part, '=');
                MenuItem m; m.label = Widen(kv[1]); m.value = kv[0]; m.checked = n->Prop("anim.mode", "once") == kv[0];
                items.push_back(m);
            }
            std::string pick;
            if (ShowMenu(hwnd(), s, items, pick, s.W())) { n->PutProp("anim.mode", pick); app().Changed("Animation mode"); }
        }, L"Loop: repeats between its start and end. Continuous: runs on (particles). Endless: loops a timed part and keeps generating.");
        r.r = mb.l - 4;
    }
}

double TimelinePanel::LabelW() const { return std::clamp(Content().W() * 0.32, 190.0, 300.0); }
Rect TimelinePanel::Body() const { Rect c = Content(); return { c.l, std::min(c.t + kRuler, c.b), c.r, c.b }; }

// The Component an Effect sits in shows its whole timeline, with that Effect marked.
static Node* Owner() {
    Node* n = app().Primary();
    return n && n->level == Level::Effect && n->parent ? n->parent : n;
}

// The channels of an item that hold keyframes; points: only its points' ones, or only the others.
static std::vector<std::string> Keyed(const Node* n, bool points) {
    std::vector<std::string> out;
    if (points) {
        if (anim::HasPointKeys(n)) for (auto& p : n->shape->points) for (bool y : { false, true })
            if (auto c = anim::PointChannel(p.id, y); !anim::Read(n, c).empty()) out.push_back(c);
        return out;
    }
    for (auto& kv : n->props) if (kv.first != "anim.points" && anim::IsKeyProp(kv.first) && !kv.second.empty()) out.push_back(kv.first.substr(5));
    return out;
}

std::vector<TimelinePanel::Row> TimelinePanel::Rows() const {
    FZ_TRACE();
    std::vector<Row> out;
    const Node* n = Owner();
    double y = 2;
    auto put = [&](Row r) { r.y = y; y += kRow; out.push_back(std::move(r)); };
    auto group = [&](const std::string& id, const std::wstring& label, const std::string& node) {
        Row r; r.kind = Row::Kind::Group; r.id = id; r.label = label; r.nodeId = node;
        put(r);
        return !folded_.count(id);
    };
    // Everything that plays inside `top` (or in the whole project), under the Widget that holds it.
    auto playing = [&](const Node* top) {
        std::vector<std::pair<const Node*, std::vector<Row>>> held;
        app().doc.Walk([&](Node* q) {
            if (q == top || (top && !top->IsAncestorOf(q))) return;
            const auto own = Keyed(q, false), pts = Keyed(q, true);
            if (q->level != Level::Effect && own.empty() && pts.empty()) return;
            const Node* w = q;
            while (w->parent && w->level != Level::Widget) w = w->parent;
            Row r; r.kind = Row::Kind::Item; r.id = "item:" + q->id; r.nodeId = r.segNode = q->id;
            r.channels = own;
            r.channels.insert(r.channels.end(), pts.begin(), pts.end());
            r.segChannels = r.channels;
            r.label = q == w ? L"(all of it)" : q->level == Level::Effect && q->parent ? Widen(q->parent->name) + L" \u203A " + Widen(q->name) : Widen(q->name);
            if (held.empty() || held.back().first != w) held.push_back({ w, {} });
            held.back().second.push_back(std::move(r));
        });
        for (auto& h : held)
            if (group("in:" + h.first->id, Widen(h.first->name) + L" (" + std::to_wstring(h.second.size()) + L")", "")) for (auto& r : h.second) put(r);
    };
    if (!n) { playing(nullptr); return out; }
    auto segment = [&](const Node* q, std::vector<std::string> chs) { out.back().segNode = q->id; out.back().segChannels = std::move(chs); };
    auto channels = [&](const Node* q) {
        for (auto& c : anim::Channels(q)) {
            Row r; r.id = q->id + "|" + c.id; r.nodeId = q->id; r.channels = { c.id }; r.label = c.label;
            r.lo = c.lo; r.hi = c.hi; r.step = c.step; r.unit = c.unit;
            put(r);
        }
    };
    if (n->level != Level::Effect) {
        const bool open = group("transform", L"Transform", "");
        if (const auto k = Keyed(n, false); !k.empty()) segment(n, k);
        if (open) channels(n);
    } else channels(n);
    if (n->IsContainer()) { playing(n); return out; }
    for (auto& c : n->children) if (c->level == Level::Effect) {
        const bool open = group("fx:" + c->id, L"Effect: " + Widen(c->name), c->id);
        segment(c.get(), Keyed(c.get(), false));
        if (open) channels(c.get());
    }
    if (!n->shape || n->shape->points.empty()) return out;
    const bool open = group("points", L"Points (" + std::to_wstring(n->shape->points.size()) + L")", "");
    if (const auto k = Keyed(n, true); !k.empty()) segment(n, k);
    if (open) {
        int i = 0;
        for (auto& p : n->shape->points) {
            ++i;
            Row r; r.kind = Row::Kind::Point; r.nodeId = n->id; r.point = p.id; r.label = L"Point " + std::to_wstring(i);
            r.channels = { anim::PointChannel(p.id, false), anim::PointChannel(p.id, true) };
            r.id = n->id + "|point" + std::to_string(p.id);
            r.lo = -20000; r.hi = 20000; r.unit = L"px";
            put(r);
        }
    }
    return out;
}

bool TimelinePanel::SegmentOf(const Row& r, Segment& s) const {
    FZ_TRACE();
    const Node* n = r.segNode.empty() ? nullptr : app().doc.Find(r.segNode);
    if (!n) return false;
    double lo = 1e18, hi = -1e18;
    for (auto& c : r.segChannels) for (auto& k : anim::Read(n, c)) { lo = std::min(lo, k.ms); hi = std::max(hi, k.ms); }
    const double a = n->PropNum("anim.start", 0), b = n->PropNum("anim.end", 0);
    const anim::Mode m = anim::ItemMode(n);
    const bool ends = b - a >= 1, keys = hi >= lo;
    s.loops = m == anim::Mode::Loop || m == anim::Mode::Endless;
    s.moves = keys || ends;
    if (ends) { s.from = a; s.to = b; }
    else if (keys) { s.from = std::min(a, lo); s.to = hi; }
    else { s.from = std::max(0.0, a); s.to = s.from; s.open = true; }
    if (n->level == Level::Effect && keys && !ends && !s.loops) s.open = true;   // an Effect goes on after its last keyframe
    std::wstring how = anim::Describe(anim::TriggerOf(n));
    if (how.rfind(L", ", 0) == 0) how = how.substr(2);
    if (!how.empty()) how[0] = (wchar_t)towupper(how[0]);
    s.label = (n->level == Level::Effect ? Widen(n->name) + L"  \u2022  " : L"") + how + (s.loops ? L", looping" : L"");
    return true;
}

Rect TimelinePanel::SegmentRect(const std::string& id) const {
    FZ_TRACE();
    for (auto& r : Rows()) if (Segment s; r.id == id && SegmentOf(r, s)) {
        const double y = Body().t + r.y - scroll_, x0 = TimeToX(s.from), x1 = s.open ? std::max(Track().r, x0) : std::max(TimeToX(s.to), x0 + 4);
        return { x0, y + 3, x1, y + kRow - 3 };
    }
    return {};
}

double TimelinePanel::MaxScroll() const {
    const auto rows = Rows();
    return rows.empty() ? 0 : std::max(0.0, rows.back().y + kRow + 4 - Body().H());
}

void TimelinePanel::ShowRow(const std::string& id) {
    FZ_TRACE();
    for (auto& r : Rows()) if (r.id == id) {
        if (r.y < scroll_) scroll_ = std::max(0.0, r.y - 2);
        else if (r.y + kRow > scroll_ + Body().H()) scroll_ = r.y + kRow + 2 - Body().H();
    }
}

void TimelinePanel::FollowSelection() {
    FZ_TRACE();
    const Node* p = app().Primary();
    const Node* n = Owner();
    std::string want, open;
    if (p && p->level == Level::Effect) { want = open = "fx:" + p->id; }
    else if (n && n->shape && !app().selPoints.empty()) {
        const int i = app().selPoints.back();
        if (i >= 0 && i < (int)n->shape->points.size()) { want = n->id + "|point" + std::to_string(n->shape->points[(size_t)i].id); open = "points"; }
    }
    const std::string now = (n ? n->id : "") + ">" + want;
    if (now == followed_) return;
    if (followed_.substr(0, followed_.find('>')) != (n ? n->id : "")) { scroll_ = 0; selMs_ = -1; }
    followed_ = now;
    if (want.empty()) return;
    folded_.erase(open);
    ShowRow(want);
}

bool TimelinePanel::Highlighted(const Row& r) const {
    const Node* p = app().Primary();
    if (!p) return false;
    if (r.kind == Row::Kind::Point && p->shape && p->id == r.nodeId) {
        const int i = p->shape->IndexOf(r.point);
        return std::find(app().selPoints.begin(), app().selPoints.end(), i) != app().selPoints.end();
    }
    return p->level == Level::Effect && r.nodeId == p->id && r.kind == Row::Kind::Group;
}

std::vector<double> TimelinePanel::Times(const Row& r) const {
    FZ_TRACE();
    std::vector<double> t;
    if (const Node* n = app().doc.Find(r.nodeId))
        for (auto& c : r.channels) for (auto& k : anim::Read(n, c)) t.push_back(k.ms);
    std::sort(t.begin(), t.end());
    t.erase(std::unique(t.begin(), t.end()), t.end());
    return t;
}

static void DrawKey(Gfx& g, Vec2 p, Color col, bool picked) {
    const float s = 5.5f;
    ID2D1PathGeometry* geo = nullptr;
    ID2D1GeometrySink* sk = nullptr;
    gfx::Factory()->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sk))) {
        sk->BeginFigure(gfx::P({ p.x, p.y - s }), D2D1_FIGURE_BEGIN_FILLED);
        sk->AddLine(gfx::P({ p.x + s, p.y })); sk->AddLine(gfx::P({ p.x, p.y + s })); sk->AddLine(gfx::P({ p.x - s, p.y }));
        sk->EndFigure(D2D1_FIGURE_END_CLOSED);
        sk->Close(); sk->Release();
        g.FillGeometry(geo, col);
        if (picked) g.DrawGeometry(geo, T().accent, 2.5f);
    }
    SafeRelease(geo);
}

// The bar of a row: when its item plays. A loop's repeats follow it, fainter; one without an end runs off the track.
void TimelinePanel::DrawSegment(Gfx& g, const Row& r, double y) {
    Segment s;
    if (!SegmentOf(r, s)) return;
    const Theme& t = T();
    const Rect tr = Track();
    const Node* n = app().doc.Find(r.segNode);
    const Color col = anim::TriggerOf(n).mode == "always" ? t.accent : t.warn;
    const double x0 = TimeToX(s.from), x1 = s.open ? std::max(tr.r + 8, x0) : std::max(TimeToX(s.to), x0 + 4);
    const Rect bar{ std::max(x0, tr.l - 8), y + 3, std::min(x1, tr.r + 8), y + kRow - 3 };
    if (s.loops && !s.open && x1 - x0 >= 4)
        for (double x = x1; x < tr.r; x += x1 - x0) g.FillRound({ std::max(x + 1, tr.l - 8), bar.t + 2, std::min(x + x1 - x0, tr.r + 8), bar.b - 2 }, 3, col.WithAlpha(0.14f));
    if (bar.r <= bar.l) return;
    g.FillRound(bar, 3, col.WithAlpha(0.38f));
    g.DrawRound(bar, 3, col, 1.f);
    if (const double l = std::max(bar.l, tr.l) + 10; bar.r - l > 40) g.Text(s.label, { l, bar.t, bar.r - 6, bar.b }, 10.5f, t.text);
}

bool TimelinePanel::Locked() const { return !modes::Allowed("panels", modes::Now()); }

void TimelinePanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, t.panel);
    Rect tr = Track();
    FollowSelection();
    scroll_ = std::clamp(scroll_, 0.0, MaxScroll());

    // Ruler with H:M:S;ms ticks.
    Rect ruler{ tr.l, c.t, tr.r, c.t + kRuler };
    g.FillRect({ c.l, c.t, c.r, c.t + kRuler }, t.header);
    double stepMs = 1;
    const double steps[] = { 1, 5, 10, 50, 100, 250, 500, 1000, 2000, 5000, 10000, 30000, 60000, 300000, 600000, 3600000 };
    for (double s : steps) { stepMs = s; if (s / msPerPx_ >= 76) break; }
    double first = std::floor(viewStart_ / stepMs) * stepMs;
    g.PushClip(ruler);
    for (double ms = first; ms < viewStart_ + Visible() + stepMs; ms += stepMs) {
        double x = TimeToX(ms);
        g.Line({ x, ruler.b - 7 }, { x, ruler.b }, t.muted);
        g.Text(anim::FormatTime(ms), { x + 3, ruler.t, x + 90, ruler.b - 4 }, 10.f, t.muted);
        double sub = stepMs / 5;
        for (int k = 1; k < 5; ++k) { double sx = TimeToX(ms + sub * k); g.Line({ sx, ruler.b - 3 }, { sx, ruler.b }, t.border); }
    }
    g.PopClip();

    const Rect body = Body();
    const auto rows = Rows();
    if (rows.empty()) {
        g.Text(L"Nothing is animated yet. Select an item to animate it: every level has a transform, a Component also its Effects and every point of its shape. What plays shows here as bars with keyframes.",
               body.Inset(12, 8), 12.f, t.muted, Align::Left, false, false, true);
    } else if (body.H() > 4) {
        g.PushClip(body);
        DrawNames(g, rows);
        if (graph_) DrawGraph(g, rows);
        else for (auto& r : rows) {
            const double y = body.t + r.y - scroll_;
            if (y + kRow < body.t || y > body.b) continue;
            g.Line({ tr.l, y + kRow }, { tr.r, y + kRow }, t.border);
            if (r.kind == Row::Kind::Group) g.FillRect({ tr.l, y, tr.r, y + kRow }, t.header.WithAlpha(0.5f));
            if (!r.segNode.empty()) {
                g.PushClip({ tr.l, std::max(y, body.t), tr.r, std::min(y + kRow, body.b) });
                DrawSegment(g, r, y);
                g.PopClip();
            }
            if (r.kind == Row::Kind::Group) continue;
            const auto times = Times(r);
            if (times.empty()) continue;
            const Node* n = app().doc.Find(r.nodeId);
            g.PushClip({ tr.l, std::max(y, body.t), tr.r, std::min(y + kRow, body.b) });
            const double cy = y + kRow / 2;
            if (r.kind != Row::Kind::Item && times.size() > 1) {
                const Rect bar{ TimeToX(times.front()), y + 5, TimeToX(times.back()), y + kRow - 5 };
                g.FillRound(bar, 3, t.accent.WithAlpha(0.45f));
                g.DrawRound(bar, 3, t.accent, 1.f);
            }
            for (double ms : times) {
                anim::Interp mode = anim::Interp::Linear;
                for (auto& ch : r.channels) for (auto& k : anim::Read(n, ch)) if (k.ms == ms) mode = k.mode;
                DrawKey(g, { TimeToX(ms), cy }, mode == anim::Interp::Hold ? t.warn : mode == anim::Interp::Linear ? t.text : t.accentHot,
                        selRow_ == r.id && selMs_ == ms);
            }
            g.PopClip();
        }
        g.PopClip();
        // Scrollbar of the rows.
        if (const double most = MaxScroll(); most > 0) {
            const Rect lane{ c.r - 11, body.t + 2, c.r - 3, body.b - 2 };
            const double h = std::max(18.0, lane.H() * body.H() / (body.H() + most)), sy = lane.t + (lane.H() - h) * scroll_ / most;
            g.FillRound(lane, 4, t.panel2);
            g.FillRound({ lane.l, sy, lane.r, sy + h }, 4, ui.Hot(lane) || barDrag_ ? t.accent : t.muted);
        }
    }
    g.Line({ tr.l, c.t }, { tr.l, c.b }, t.border);
    // Playhead
    double px = TimeToX(playhead);
    if (px >= tr.l && px <= tr.r) {
        g.Line({ px, c.t }, { px, c.b }, t.danger, 1.5f);
        g.FillRound({ px - 5, c.t, px + 5, c.t + 8 }, 2, t.danger);
    }
}

// The rows' names, values and keyframe diamonds.
void TimelinePanel::DrawNames(Gfx& g, const std::vector<Row>& rows) {
    FZ_TRACE();
    const Theme& t = T();
    const Rect body = Body(), tr = Track();
    for (auto& r : rows) {
        const double y = body.t + r.y - scroll_;
        if (y + kRow < body.t || y > body.b) continue;
        const Rect row{ body.l, y, tr.l, y + kRow };
        const bool lit = Highlighted(r), graphed = graph_ && !r.channels.empty() && graphRow_ == r.nodeId + "|" + r.channels[0];
        if (r.kind == Row::Kind::Group) g.FillRect(row, t.header);
        if (lit || graphed) { g.FillRect(row, t.accentDim); g.FillRect({ row.l, row.t, row.l + 3, row.b }, t.accentHot); }
        // Rows cut by the edge can be seen but not used: nothing reaches under the ruler.
        const bool usable = y + kRow / 2 > body.t && y + kRow / 2 < body.b;
        const Row copy = r;
        if (usable) {
            Hit& h = ui.Add(row, (r.kind == Row::Kind::Group ? "group:" : r.kind == Row::Kind::Point ? "point:" + std::to_string(r.point) + ":" : "gch:") + (r.channels.empty() ? r.id : r.channels[0]));
            h.click = [this, copy] { ClickRow(copy, CurrentMods()); };
            if (r.kind == Row::Kind::Point) { h.tipTitle = r.label; h.tip = L"Click to pick this point on the canvas (Shift adds)."; }
        }
        if (r.kind == Row::Kind::Group) {
            const bool shut = folded_.count(r.id) > 0;
            const Vec2 a{ row.l + 13, y + kRow / 2 };
            if (shut) { g.Line(a + Vec2{ -2, -4 }, a + Vec2{ 2, 0 }, t.text, 1.5f); g.Line(a + Vec2{ 2, 0 }, a + Vec2{ -2, 4 }, t.text, 1.5f); }
            else { g.Line(a + Vec2{ -4, -2 }, a + Vec2{ 0, 2 }, t.text, 1.5f); g.Line(a + Vec2{ 0, 2 }, a + Vec2{ 4, -2 }, t.text, 1.5f); }
            g.Text(r.label, { row.l + 24, y, row.r - 6, row.b }, 11.5f, t.text, Align::Left, true);
            continue;
        }
        const Node* n = app().doc.Find(r.nodeId);
        if (!n) continue;
        if (r.kind == Row::Kind::Item) {
            g.Text(r.label, { row.l + 24, y, row.r - 6, row.b }, g.TextWidth(r.label, 11.5f) > row.W() - 32 ? 9.5f : 11.5f, t.text);
            continue;
        }
        const double bw = r.channels.size() > 1 ? std::clamp(row.W() * 0.24, 46.0, 62.0) : std::clamp(row.W() * 0.3, 60.0, 84.0);
        const double left = row.r - 26 - (bw + 3) * r.channels.size();
        g.Text(r.label, { row.l + 24, y, left - 2, row.b }, g.TextWidth(r.label, 11.5f) > left - row.l - 26 ? 9.5f : 11.5f, t.text);
        if (!usable) continue;
        for (size_t k = 0; k < r.channels.size(); ++k) {
            const Rect box{ left + (bw + 3) * k, y + 2, left + (bw + 3) * k + bw, row.b - 2 };
            const std::string ch = r.channels[k], node = r.nodeId;
            const std::wstring what = r.kind == Row::Kind::Point ? r.label + (k ? L" Y" : L" X") : r.label;
            ui.NumberBox(g, box, "val:" + r.id + "/" + ch, what, transform::Value(n, ch, playhead), r.lo, r.hi, r.step, r.kind == Row::Kind::Point || bw < 70 ? L"" : r.unit,
                         [this, node, ch, what](double v, bool fin) {
                app().Guard("Change value", [&] {
                    Node* q = app().doc.Find(node);
                    if (!q) return;
                    transform::SetValue(q, ch, v, playhead);
                    if (fin) app().Changed("Change " + Narrow(what)); else app().Refresh();
                });
            });
        }
        bool here = false, any = false;
        for (auto& ch : r.channels) { here = here || anim::KeyAt(n, ch, playhead); any = any || !anim::Read(n, ch).empty(); }
        ui.Diamond(g, { row.r - 24, y + 1, row.r - 4, row.b - 1 }, "icon:keyframe", here, any, [this, copy, here] {
            app().Guard("Keyframe", [&] {
                Node* q = app().doc.Find(copy.nodeId);
                if (!q) return;
                for (auto& ch : copy.channels) if (here) anim::RemoveKey(q, ch, playhead); else transform::AddKey(q, ch, playhead);
                app().Changed(here ? "Remove keyframe" : "Add keyframe");
            });
        }, here ? L"Removes the keyframe at the playhead." : L"Adds a keyframe at the playhead with the current value.");
    }
}

// Value graph (solid) and speed graph (dashed) of one row; a point shows X and Y.
void TimelinePanel::DrawGraph(Gfx& g, const std::vector<Row>& rows) {
    FZ_TRACE();
    const Theme& t = T();
    const Rect body = Body(), tr = Track();
    const Row* row = nullptr;
    for (auto& r : rows) if (!r.channels.empty() && (!row || r.nodeId + "|" + r.channels[0] == graphRow_)) row = &r;
    const Node* n = row ? app().doc.Find(row->nodeId) : nullptr;
    if (!n) return;
    const Rect gr{ tr.l + 1, body.t + 4, tr.r, body.b - 4 };
    g.FillRect(gr, t.bg);
    const int count = (int)row->channels.size();
    std::vector<std::vector<anim::Key>> keys;
    std::vector<double> def;
    double lo = 1e18, hi = -1e18, smax = 1;
    for (auto& ch : row->channels) {
        keys.push_back(anim::Read(n, ch));
        def.push_back(row->kind == Row::Kind::Point ? 0 : anim::ChannelNamed(n, ch).def);
        lo = std::min(lo, def.back()); hi = std::max(hi, def.back());
        for (auto& k : keys.back()) { lo = std::min(lo, k.value); hi = std::max(hi, k.value); }
        for (double x = gr.l; x <= gr.r; x += 2) smax = std::max(smax, std::fabs(anim::Speed(keys.back(), XToTime(x), def.back())));
    }
    if (hi - lo < 1) { hi += 1; lo -= 1; }
    const double pad = (hi - lo) * 0.1;
    lo -= pad; hi += pad;
    auto Y = [&](double v) { return gr.b - (v - lo) / (hi - lo) * gr.H(); };
    g.PushClip(gr);
    for (int c = 0; c < count; ++c) {
        const Color col = c ? t.ok : t.accent;
        Vec2 prev{}, prevS{};
        for (double x = gr.l; x <= gr.r; x += 2) {
            const double ms = XToTime(x);
            const Vec2 p{ x, Y(anim::Evaluate(keys[c], ms, def[c])) };
            const Vec2 s{ x, gr.b - std::fabs(anim::Speed(keys[c], ms, def[c])) / smax * gr.H() * 0.9 };
            if (x > gr.l) { g.Line(prev, p, col, 2.f); g.Line(prevS, s, t.warn, 1.f, Gfx::Dashed()); }
            prev = p; prevS = s;
        }
        for (auto& k : keys[c]) g.FillCircle({ TimeToX(k.ms), Y(k.value) }, 4.5f, t.text);
    }
    g.PopClip();
    g.Text(row->label + (count > 1 ? L": X blue, Y green (from where it is drawn); speed dashed" : L": value (solid) and speed (dashed)"), { gr.l + 6, gr.t + 2, gr.r, gr.t + 18 }, 10.5f, t.muted);
}

void TimelinePanel::ClickRow(const Row& r, int mods) {
    FZ_TRACE();
    if (r.kind == Row::Kind::Group) {
        // An Effect that isn't selected yet is; everything else folds or unfolds.
        const Node* p = app().Primary();
        if (!r.nodeId.empty() && !(p && p->id == r.nodeId)) { if (Node* n = app().doc.Find(r.nodeId)) app().Select(n); app().Refresh(); return; }
        if (!r.nodeId.empty()) app().ShowSelected();
        if (!folded_.erase(r.id)) folded_.insert(r.id);
        Invalidate();
        return;
    }
    if (r.kind == Row::Kind::Item) { if (Node* n = app().doc.Find(r.nodeId)) app().Select(n); app().Refresh(); return; }
    if (!r.channels.empty()) graphRow_ = r.nodeId + "|" + r.channels[0];
    if (r.kind == Row::Kind::Point) {
        Node* n = app().doc.Find(r.nodeId);
        const int i = n && n->shape ? n->shape->IndexOf(r.point) : -1;
        if (i < 0) return;
        if (!(app().Primary() == n)) app().Select(n);
        else app().ShowSelected();
        auto& sel = app().selPoints;
        auto at = std::find(sel.begin(), sel.end(), i);
        if (HasMod(mods, Mods::Shift) || HasMod(mods, Mods::Ctrl)) { if (at != sel.end()) sel.erase(at); else sel.push_back(i); }
        else sel = { i };
        app().Refresh();
    }
    Invalidate();
}

Vec2 TimelinePanel::KeyPoint(int row, double ms) const {
    FZ_TRACE();
    int k = 0;
    for (auto& r : Rows()) if (r.kind != Row::Kind::Group && k++ == row) return { TimeToX(ms), Body().t + r.y - scroll_ + kRow / 2 };
    return { -1, -1 };
}

void TimelinePanel::MouseDown(Vec2 p, int b, int) {
    FZ_TRACE();
    Rect c = Content(), tr = Track(), body = Body();
    if (p.x > tr.r && p.y > body.t && MaxScroll() > 0) { barDrag_ = true; barFrom_ = p.y; return; }
    if (p.y < c.t + kRuler && p.x >= tr.l) { scrubbing_ = true; playhead = XToTime(p.x); app().Refresh(); return; }
    if (graph_ || p.x < tr.l || p.y < body.t) return;
    for (auto& r : Rows()) {
        const double y = body.t + r.y - scroll_;
        if (r.channels.empty() || p.y < y || p.y >= y + kRow) continue;
        double best = 7.01, at = -1;
        for (double ms : Times(r)) if (std::fabs(TimeToX(ms) - p.x) < best) { best = std::fabs(TimeToX(ms) - p.x); at = ms; }
        if (at < 0) break;
        selRow_ = r.id; selMs_ = at;
        Node* n = app().doc.Find(r.nodeId);
        if (b == 1 && n) {   // right-click cycles the keyframe's mode
            anim::Interp mode = anim::Interp::Linear;
            bool got = false;
            for (auto& ch : r.channels) {
                auto keys = anim::Read(n, ch);
                for (auto& k : keys) if (k.ms == at) { if (!got) { mode = anim::NextInterp(k.mode); got = true; } k.mode = mode; }
                anim::Write(n, ch, keys);
            }
            app().Changed("Keyframe mode");
            app().SetStatus(std::wstring(L"Keyframe: ") + anim::InterpName(mode));
            return;
        }
        dragRow_ = r.id; dragMs_ = at; dragged_ = false;
        Invalidate();
        return;
    }
    selMs_ = -1;
    // On a segment: drag it to another time (all its keyframes, its start and its end); a click selects its item.
    if (b == 0) for (auto& r : Rows()) {
        Segment s;
        if (r.segNode.empty() || !SegmentRect(r.id).Contains(p) || !SegmentOf(r, s)) continue;
        const Node* n = app().doc.Find(r.segNode);
        segDrag_ = r.segNode; segDragChannels_ = r.segChannels; segWas_ = n->props;
        segFrom_ = XToTime(p.x); segMin_ = s.from; dragged_ = false;
        if (!s.moves) segDragChannels_.clear();
        return;
    }
    if (b == 0) { scrubbing_ = true; playhead = XToTime(p.x); app().Refresh(); }
}

void TimelinePanel::MouseMove(Vec2 p, int mods) {
    FZ_TRACE();
    if (barDrag_) {
        const double h = Body().H();
        scroll_ = std::clamp(scroll_ + (p.y - barFrom_) * (h + MaxScroll()) / std::max(1.0, h), 0.0, MaxScroll());
        barFrom_ = p.y;
        Invalidate();
        return;
    }
    if (scrubbing_) { playhead = XToTime(p.x); app().Refresh(); return; }
    if (!segDrag_.empty()) {
        Node* n = app().doc.Find(segDrag_);
        if (!n) return;
        double by = XToTime(p.x) - segFrom_;
        if (!HasMod(mods, Mods::Shift)) by = std::round(by / 10) * 10;
        by = std::max(std::round(by), -segMin_);
        if (!dragged_ && std::fabs(by) / msPerPx_ < 3) return;
        n->props = segWas_;
        for (auto& ch : segDragChannels_) {
            auto keys = anim::Read(n, ch);
            for (auto& k : keys) k.ms += by;
            anim::Write(n, ch, keys);
        }
        if (n->PropNum("anim.end", 0) - n->PropNum("anim.start", 0) >= 1)
            for (const char* e : { "anim.start", "anim.end" }) n->PutProp(e, FormatNumber(std::max(0.0, n->PropNum(e, 0) + by), 0));
        dragged_ = true;
        app().Refresh();
        return;
    }
    if (dragRow_.empty()) return;
    double ms = XToTime(p.x);
    if (!HasMod(mods, Mods::Shift)) ms = std::round(ms / 10) * 10;   // 10 ms steps; Shift = free
    ms = std::max(0.0, std::round(ms));
    if (ms == dragMs_ || (!dragged_ && std::fabs(TimeToX(dragMs_) - p.x) < 3)) return;
    for (auto& r : Rows()) if (r.id == dragRow_) {
        const auto times = Times(r);
        if (std::find(times.begin(), times.end(), ms) != times.end()) return;   // never onto another one
        Node* n = app().doc.Find(r.nodeId);
        if (!n) return;
        for (auto& ch : r.channels) {
            auto keys = anim::Read(n, ch);
            for (auto& k : keys) if (k.ms == dragMs_) k.ms = ms;
            anim::Write(n, ch, keys);
        }
        dragMs_ = selMs_ = ms;
        dragged_ = true;
        app().Refresh();
        return;
    }
}

void TimelinePanel::MouseUp(Vec2, int, int) {
    FZ_TRACE();
    if (!dragRow_.empty() && dragged_) app().Changed("Move keyframe");
    if (!segDrag_.empty()) {
        Node* n = app().doc.Find(segDrag_);
        const bool moved = n && dragged_ && n->props != segWas_;
        if (moved) app().Changed("Move segment");
        else if (n && !dragged_) { if (app().Primary() != n) app().Select(n); else app().ShowSelected(); app().Refresh(); }
        segDrag_.clear();
    }
    dragRow_.clear();
    dragged_ = scrubbing_ = barDrag_ = false;
    Invalidate();
}

void TimelinePanel::MouseWheel(Vec2 p, int delta, int mods) {
    FZ_TRACE();
    const bool names = p.x < Track().l || p.x > Track().r;
    if (HasMod(mods, Mods::Ctrl)) {
        double at = XToTime(p.x);
        msPerPx_ = std::clamp(msPerPx_ * (delta > 0 ? 0.8 : 1.25), 0.05, 20000.0);
        viewStart_ = std::max(0.0, at - (p.x - Track().l) * msPerPx_);
    } else if (names || HasMod(mods, Mods::Shift)) {
        scroll_ = std::clamp(scroll_ - delta / 120.0 * kRow * 2, 0.0, MaxScroll());
    } else {
        viewStart_ = std::max(0.0, viewStart_ - delta / 120.0 * 60 * msPerPx_);
    }
    Invalidate();
}

bool TimelinePanel::Key(UINT vk, int, bool down) {
    FZ_TRACE();
    if (!down) return false;
    if (vk == VK_SPACE) { playing = !playing; lastTick_ = 0; return true; }
    if (vk == VK_DELETE && selMs_ >= 0) {
        for (auto& r : Rows()) if (r.id == selRow_) {
            if (Node* n = app().doc.Find(r.nodeId))
                for (auto& ch : r.channels) {
                    auto keys = anim::Read(n, ch);
                    keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const anim::Key& k) { return k.ms == selMs_; }), keys.end());
                    anim::Write(n, ch, keys);
                }
            app().Changed("Delete keyframe");
        }
        selMs_ = -1;
        return true;
    }
    if (vk == VK_HOME) { playhead = 0; app().Refresh(); return true; }
    return false;
}

} // namespace fz
