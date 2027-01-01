// Shared pieces of the scripted self-test (--selftest): the step list, results, and helpers
// that send real mouse and key messages to the Designer's panels. Steps live in SelfTest.cpp
// and SelfTestTools.cpp (each file stays small, checklist 0.12).
#pragma once
#include "App.h"
#include "Ui/MainWindow.h"
#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

// The Designer's classes let the self-test reach a few private parts.
struct SelfTestAccess {
    static void Float(MainWindow& w, Panel* p) { w.Float(p); }
    static void Dock(MainWindow& w, Panel* p) { w.Dock(p); }
    static void Collapse(MainWindow& w, Panel* p) { w.ToggleCollapse(p); }
    static RECT LeftR(MainWindow& w) { return w.leftR_; }
    static RECT CanvasR(MainWindow& w) { return w.canvasR_; }
    static double& LeftW(MainWindow& w) { return w.leftW_; }
    static void PanelMoved(MainWindow& w, Panel* p, POINT c) { w.PanelMoved(p, c); }
    static void RestoreFloating(MainWindow& w) { w.RestoreFloating(); }
    static void Unpaced(Panel& p) { Panel::unpaced = true; p.DropTarget(); }   // its next paint makes a target that doesn't wait for the screen
    static std::wstring Frames(StatusPanel& s) { return s.frames_; }
    static HWND EditBox(Panel& p) { return p.edit_; }
    static std::vector<std::string>& Clip(App& a) { return a.clipboard_; }
    static HCURSOR CursorAt(Panel& p, Vec2 dip) { return p.Cursor(dip); }   // what WM_SETCURSOR would show there
    static size_t RowCount(StructurePanel& t) { t.BuildRows(); return t.rows_.size(); }
    static Rect Page(const CanvasPanel& c) { return c.PageOnScreen(); }
    static double TreeScroll(StructurePanel& t) { return t.scroll_; }
    static double& PropsScroll(PropertiesPanel& p) { return p.scroll_; }
    static Rect TreeList(StructurePanel& t) { return t.ListRect(); }
    // A Structure row's box and depth (false when it isn't shown).
    static bool RowBox(StructurePanel& t, const std::string& name, Rect& r, int& depth) {
        t.BuildRows();
        for (auto& row : t.rows_) if (row.node->name == name) { r = row.r; depth = row.depth; return true; }
        return false;
    }
    // Middle of a Structure row, and of its eye, in panel DIPs.
    static bool Row(StructurePanel& t, const std::string& name, Vec2& mid, Vec2& eye) {
        t.BuildRows();   // (scrolled to it, as somebody would)
        for (size_t i = 0; i < t.rows_.size(); ++i) if (t.rows_[i].node->name == name) { t.ScrollTo((int)i); t.BuildRows(); break; }
        for (auto& r : t.rows_) if (r.node->name == name) {
            double cy = (r.r.t + r.r.b) / 2;
            mid = { r.r.l + 6 + r.depth * 16 + 70, cy };
            eye = { r.r.l + 6 + r.depth * 16 + 24, cy };
            return true;
        }
        return false;
    }
};

namespace selftest::kit {

// The real time now (+ seconds), as the store's batches read it ("2026-12-22T12:00:00Z"): the
// requests the tests sign carry the PC's clock, so the batch's "now" must too.
inline std::string TestNow(long long addSeconds = 0) {
    std::time_t t = std::time(nullptr) + (std::time_t)addSeconds;
    std::tm g{};
    gmtime_s(&g, &t);
    char b[32];
    std::strftime(b, sizeof(b), "%Y-%m-%dT%H:%M:%SZ", &g);
    return b;
}


struct Script {
    MainWindow* win = nullptr;
    std::wstring folder, project;   // where the results go; the design the tests run on
    std::string barId;             // its player's health bar
    int items = 0;                 // how many it holds
    std::vector<std::function<void()>> steps;
    size_t next = 0;
    std::string results;
    int passed = 0, failed = 0;
    int shotNo = 0;
    int toolShotNo = 0;   // "Tool use" shots, one after every tool action on the canvas
};
extern Script S;

void Check(bool ok, const std::string& name, const std::string& detail = "");
inline bool Check2(bool ok, const std::string& name) { if (!ok) Check(false, name); return ok; }   // something the next checks need: only told when it is missing
void Shot(const std::string& name, HWND h = nullptr);
int CountNodes();
Node* ByName(const std::string& name);
// The design the tests run on is a preset (Build/quick.sh: the heaviest one measured). In every preset the player's own
// frame comes first, so ByName("Health Bar") is that frame's.
Node* Plate();                     // the picture behind the player's frame
Vec2 On(Node* n, Node* picked = nullptr);   // a spot of it that nothing covers (world), nor the handles of what is picked
bool Free(double w, double h, Vec2& at);   // a place of this size with nothing on it, the nearest to the middle of the page (its top left)
inline Vec2 OnBar() { return On(ByName("Health Bar")); }
void Mouse(Panel& p, UINT msg, Vec2 dip, WPARAM keys = 0);
void Click(Panel& p, Vec2 dip);
void Drag(Panel& p, Vec2 a, Vec2 b);
Vec2 W(double x, double y);   // world -> canvas DIPs
void Key(Panel& p, UINT vk);
void SetTitleProgress(const std::wstring& what);
Rect Bounds(Node* n);
// Holds modifier keys (VK_SHIFT, VK_CONTROL, VK_MENU) down for this thread while fn runs.
void WithKeys(std::initializer_list<int> keys, const std::function<void()>& fn);
// The colour a panel shows at a point (panel DIPs), drawn into a bitmap.
COLORREF PixelAt(Panel& p, Vec2 dip);

bool ClickButton(Panel& p, const std::string& icon);   // a toolbar button by its icon name
// A Formalize dialog window: clicks its button `label` (empty: the first button) through its own controls.
bool AnswerDialog(Panel& p, const std::wstring& label = L"");
void AddToolSteps();      // SelfTestTools.cpp
void AddWalkSteps();      // SelfTestWalk.cpp (every tool through its toolbar button)
void AddPathingSteps();   // SelfTestPathing.cpp
void AddStretchSteps();   // SelfTestStretch.cpp
void AddLevelSteps();     // SelfTestLevels.cpp
void AddAddonCheckSteps(); // SelfTestLevels.cpp (the addon's Lua checks, after the export steps)
// Runs a program hidden with its output in a file; returns the exit code (SelfTestUpload.cpp).
std::wstring OwnPackage();   // a folder with a complete design that is nobody's preset (SelfTestFit.cpp)
std::wstring Root();   // the folder with Build\Tools, from the finished program and from the quick build alike
int RunToFile(const std::wstring& exe, const std::wstring& args, const std::wstring& outFile);
// Many runs of exe side by side (one per CPU core); each job's output to its own file. Returns
// each exit code in order (-1 could not start, -2 timed out). The title shows "label n of m".
struct RunJob { std::wstring args, outFile; };
std::vector<int> RunManyToFiles(const std::wstring& exe, const std::vector<RunJob>& jobs, const std::wstring& label);
// A store with a key of its own while it lives (the real store's public key comes back afterwards).
struct TestKey {
    TestKey();
    ~TestKey();
    std::string Signature(const std::string& entry, const std::string& packageSha) const;   // an entry's signature.json
    std::string secret, publicHex, before;
    bool had = false;
};
void AddProjectSteps();   // SelfTestProject.cpp
void AddOptionsSteps();   // SelfTestOptions.cpp
void AddTreeSteps();      // SelfTestTree.cpp
void AddShapeSteps();     // SelfTestShapes.cpp
void AddPanelSteps();     // SelfTestPanels.cpp
void AddCanvasSteps();    // SelfTestCanvas.cpp
void AddRoleSteps();      // SelfTestRoles.cpp
void AddExportSteps();    // SelfTestExport.cpp
void AddUploadSteps();    // SelfTestUpload.cpp
void AddTimelineSteps();  // SelfTestTimeline.cpp
void AddLiveSteps();      // SelfTestLive.cpp
void AddStoreSteps();     // SelfTestStore.cpp
void AddTalkSteps();      // SelfTestTalk.cpp
void AddClockSteps();     // SelfTestClock.cpp
void AddStatusSteps();    // SelfTestStatus.cpp (the status bar: frame rate, tool, zoom)
void AddFitSteps();       // SelfTestFit.cpp (every preset on every aspect ratio)
void AddTlsSteps();       // SelfTestTls.cpp (a Windows without TLS 1.2)
void AddGuideSteps();     // SelfTestGuides.cpp (the recommended sizes left of the page)
void AddSuiteSteps();     // SelfTestSuite.cpp (the animation suite: every tool, channel, Effect and trigger, on the preset)
void AddActionSteps();    // SelfTestActions.cpp (Blank Actions, and lines that are clicked)
void AddFrontSteps();     // SelfTestFront.cpp (the front of a bar's fill, on every kind of path)
void AddAnchorSteps();    // SelfTestAnchors.cpp (what turns, turns alone: groups, anchored Widgets)
void AddModeSteps();      // SelfTestModes.cpp (the Options make room; what works in Edit, Preview and Live)
void AddAdditionSteps();  // SelfTestAddition.cpp
void AddProofSteps();     // SelfTestProof.cpp
void AddFxGameSteps();    // SelfTestFxGame.cpp
void AddFxCardSteps();    // SelfTestFxCard.cpp
bool FxCardCheck(std::string& report);
void AddShippedSteps();   // SelfTestShipped.cpp
void AddHomeSteps();      // SelfTestHome.cpp
void AddWordSteps();      // SelfTestWords.cpp
void AddLogicSteps();     // SelfTestLogic.cpp
void AddLiveSteps();      // SelfTestLive.cpp
bool LiveCheck(const Document& doc, const std::wstring& folder, std::string& report);
bool FxGameCheck(const std::wstring& folder, const std::string& only, std::string& report);
bool FxMoveCheck(const std::wstring& folder, std::string& report);

} // namespace selftest::kit
} // namespace fz
