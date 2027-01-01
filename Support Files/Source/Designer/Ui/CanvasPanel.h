// The canvas (checklist 1.2): an unlimited drawing area with a grid of "+" marks,
// the in-game screen bounds, pan / zoom and the active tool.
#pragma once
#include <functional>
#include <unordered_map>
#include "Core/FrameMeter.h"
#include "Ui/Panel.h"
#include "Tools/Tool.h"

namespace fz {

class CanvasPanel : public Panel {
    friend struct SelfTestAccess;
public:
    CanvasPanel();

    // View
    Vec2 offset{ 0, 0 };     // screen DIP position of world (0,0)
    double zoom = 0.5;
    Vec2 ToScreen(Vec2 w) const { return { offset.x + w.x * zoom, offset.y + w.y * zoom }; }
    Vec2 ToWorld(Vec2 s) const { return { (s.x - offset.x) / zoom, (s.y - offset.y) / zoom }; }
    void ZoomAt(Vec2 screen, double factor);
    void ZoomIn();
    void ZoomOut();
    void ResetView();          // fits the screen bounds
    void OpeningView();        // the same, and what stands beside the page (the windows) comes into view with it
    // Animation preview: the timeline's moment (ms) while it is playing or scrubbed away from 0.
    std::function<bool(double& ms)> previewTime;
    // The moment the canvas shows: the timeline's playhead; in Preview mode with the timeline resting
    // at its start, a clock of its own, so Effects and animations simply play as they do in game.
    double ShownMs() const;
    bool Previewing() const;                        // Preview or Live: no guides or outlines
    void RestartPreview();
    // Live: the real addon plays the design (Lua/LiveGame.h). It is a kind of Preview; Edit and Preview end it.
    void SetLive(bool on);
    void WatchLive();                               // after an edit: exports again once the edits have settled
    bool Animates() const;                          // something on the canvas moves by itself now
    double lastPaintMs = 0;                         // how long the last paint took
    Vec2 PoseShift(const Node* n) const;            // how far its keyframes move an item now
    Shape PosedShape(const Node* n) const;          // a Component's shape where it is drawn now
    Vec2 Unpose(const Node* n, Vec2 v) const;       // a distance on the canvas -> one in the shape
    std::function<void()> onPreview;                // Preview starts over (the timeline goes to its start)
    int drawnLastPaint = 0;    // Components drawn last paint (only those near the view are)
    FrameMeter frames;             // how often it is redrawn (the status bar says so)
    bool drawEverything = false;   // RenderPreview: the whole page, whatever the panel shows
    void CenterOn(const Rect& world);   // moves the view so this area is in the middle (zoom kept)
    bool Panning() const { return panning_; }
    double PxToWorld(double screenPx) const { return screenPx / zoom; }

    // Snaps to a "+" within the tolerance (Shift = off).
    Vec2 Snap(Vec2 world, int mods) const;
    double Marks(double step) const;                // the grid's marks: how far apart they are drawn
    bool blocked_ = false;                          // this click is not for the tool (the tutorial's lock)

    // Hit testing, topmost first.
    Node* ComponentAt(Vec2 world, bool includeHidden = false) const;
    bool ShapeContains(const Node* n, Vec2 world, double tolWorld) const;
    std::vector<Node*> ComponentsIn(const Rect& world) const;
    Rect SelectionBounds() const;           // bounds of everything selected, world
    Rect NodeBounds(const Node* n) const;   // a holder covers its contents
    ~CanvasPanel() override;
protected:
    void TargetGone() override;             // (what was made for it goes with it)
private:
    struct Still;                           // the page, grid and bounds as last drawn, for as long as nothing of them changes
    Still* still_ = nullptr;
    mutable std::unordered_map<const Node*, Rect> boxes_;   // while painting: every item's box is asked for many times
    bool painting_ = false;
public:
    // Draws the design fitted into w x h (thumbnails, --thumbnail), in Preview mode.
    void RenderPreview(Gfx& g, double w, double h);

    Vec2 lastMouse{};          // canvas DIPs
    std::wstring pointerLabel;
    bool playing = false;      // animation preview
    // The element a report from the game names ("Import from game"): outlined in red with the
    // report's first line until the next click on the canvas.
    std::string problemId;
    std::wstring problemLabel;

protected:
    void Paint(Gfx& g, const Rect& content) override;
    void HeaderExtras(Gfx& g, Rect& r) override;
    void MouseDown(Vec2 p, int b, int mods) override;
    void MouseUp(Vec2 p, int b, int mods) override;
    void MouseMove(Vec2 p, int mods) override;
    void MouseWheel(Vec2 p, int delta, int mods) override;
    void DoubleClick(Vec2 p, int mods) override;
    bool Key(UINT vk, int mods, bool down) override;
    HCURSOR Cursor(Vec2 p) override;
    void Resized() override;

private:
    ToolInput Input(Vec2 p, int b, int mods) const;
    void DrawGrid(Gfx& g, const Rect& view);
    void DrawBounds(Gfx& g);
    void DrawGuides(Gfx& g, const Rect& view);      // the recommended sizes left of the page (Ui/SizeGuides.h)
    void DrawBackground(Gfx& g, const Rect& c);
    void PaintBackground(Gfx& g, const Rect& c);
    Rect PageOnScreen() const;
    int row_ = -1;                                  // DrawPart: only this row of a list's template bar
    int member_ = 0;    // which one of a group is being drawn (Preview)
    bool outsideOnly_ = false;                      // DrawDesign: only what is beside the page
    void DrawDesign(Gfx& g);                        // Ui/DesignLayers.cpp
    struct Piece;                                   // one Component of the picture being drawn
    struct Layers;                                  // what rests from picture to picture, drawn already
    Layers* layers_ = nullptr;
    uint64_t GroundPrint() const;                   // a number for the background as it is kept now (0: it isn't)
    void DropLayers();
    void FreeLayers();
    uint64_t LooksOf(const Node* n, bool bar, double ms);
    void DrawPiece(Gfx& g, const Piece& p, double ms, const D2D1_MATRIX_3X2_F& view);
    void DrawInLayers(Gfx& g, std::vector<Piece>& all, double ms, const D2D1_MATRIX_3X2_F& view);
    Rect Covers(const Piece& p, double ms) const;   // where it may draw (design px)
    uint64_t PrintOf(const Piece& p, double ms) const;
    static void DrawMarks(Gfx& g, const Node* n, double ms, float a);
    static double PreviewShare(const Node* bar, double ms);
    void DrawText(Gfx& g, const Node* n, float alpha);
    // One Component in design px. part: 0 = all, 1 = a bar's background, 2 = its fill and line.
    void DrawPart(Gfx& g, const Node* n, int part, double ms, float alpha);
    double previewFrom_ = -1;
    unsigned liveShown_ = 0;                        // live::Count() of the picture on the canvas
    bool liveWhole_ = false;                        // every picture of it was there
    std::string liveOf_, liveSeen_;                 // the document it plays, and the one last seen
    ULONGLONG liveSince_ = 0;                       // since when that one hasn't changed
    void DrawSelection(Gfx& g);
    void DrawPathGuides(Gfx& g);
    const Node* Absent() const;                     // boss or arena frames that Preview leaves out
    double held_ = -1;                              // the moment Preview stands still at while something is dragged
    ULONGLONG heldSince_ = 0;
    void Hold(bool on);
    bool panning_ = false;
    bool spacePan_ = false;
    Vec2 panStart_{}, panOffset_{};
    bool firstLayout_ = true;
};

} // namespace fz
