// Timeline under the canvas (checklist 1.1, 1.13): everything of the selected item that can be
// animated, one row each - its transform, each of its Effects with their settings, and every single
// point of its shape. A row has its value, a keyframe diamond and its keyframes (drag, right-click
// cycles the mode, Delete removes). The wheel scrolls the rows over the names and the time over the
// track. Plus a playhead with H:M:S;ms times, play / pause, item mode, and a graph editor.
#pragma once
#include "Ui/Panel.h"
#include "Anim/Keyframes.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace fz {

class TimelinePanel : public Panel {
    friend struct SelfTestAccess;
public:
    TimelinePanel();
    double playhead = 0;          // ms
    bool playing = false;
    void Tick();                  // called by the main window's timer while playing
    // Where the keyframe at `ms` on channel row `row` is drawn (panel DIPs; group titles don't
    // count): the self-test clicks there.
    Vec2 KeyPoint(int row, double ms) const;
    bool GraphShown() const { return graph_; }

    struct Row {
        enum class Kind { Group, Channel, Point, Item } kind = Kind::Channel;
        std::string id;                       // unique among the rows
        std::string nodeId;                   // whose keyframes
        std::vector<std::string> channels;    // a point has two (x and y)
        std::wstring label;
        int point = 0;                        // the point's id
        double lo = 0, hi = 100, step = 1;
        std::wstring unit;
        double y = 0;                         // from the top of the list
        std::string segNode;                  // whose segment the row shows ("" = none)
        std::vector<std::string> segChannels; // the keyframes that segment spans
    };
    std::vector<Row> Rows() const;            // what is unfolded now
    // When a row's item plays, as a bar on the track. open: it has no end of its own.
    struct Segment { double from = 0, to = 0; bool open = false, loops = false, moves = false; std::wstring label; };
    bool SegmentOf(const Row& r, Segment& s) const;
    Rect SegmentRect(const std::string& rowId) const;   // where it is drawn (panel DIPs): the self-test drags it

protected:
    void Paint(Gfx& g, const Rect& content) override;
    bool Locked() const override;
    void HeaderExtras(Gfx& g, Rect& r) override;
    void MouseDown(Vec2 p, int b, int mods) override;
    void MouseUp(Vec2 p, int b, int mods) override;
    void MouseMove(Vec2 p, int mods) override;
    void MouseWheel(Vec2 p, int delta, int mods) override;
    bool Key(UINT vk, int mods, bool down) override;

private:
    double TimeToX(double ms) const;
    double XToTime(double x) const;
    Rect Track() const;
    Rect Body() const;            // below the ruler
    double Visible() const;       // visible span in ms
    double LabelW() const;
    double MaxScroll() const;
    void ShowRow(const std::string& id);   // scrolls it into view
    void FollowSelection();       // the picked point or Effect is unfolded and in view
    bool Highlighted(const Row& r) const;
    void DrawNames(Gfx& g, const std::vector<Row>& rows);
    void DrawSegment(Gfx& g, const Row& r, double y);
    void DrawGraph(Gfx& g, const std::vector<Row>& rows);
    void ClickRow(const Row& r, int mods);
    std::vector<double> Times(const Row& r) const;

    double viewStart_ = 0, msPerPx_ = 10;
    double scroll_ = 0;           // the rows
    std::set<std::string> folded_;
    bool graph_ = false;
    std::string graphRow_;        // "<node>|<channel>"
    bool scrubbing_ = false, barDrag_ = false;
    double barFrom_ = 0;
    std::string dragRow_, selRow_;   // a keyframe being dragged / picked
    double dragMs_ = 0, selMs_ = -1;
    bool dragged_ = false;
    std::string segDrag_;         // the item whose segment is being moved
    std::vector<std::string> segDragChannels_;
    std::map<std::string, std::string> segWas_;   // its settings before
    double segFrom_ = 0, segMin_ = 0;
    std::string followed_;        // the selection FollowSelection last scrolled to
    double lastTick_ = 0;
};

} // namespace fz
