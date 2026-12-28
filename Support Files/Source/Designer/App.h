// The Designer's shared state: the open project, selection, active tool,
// options and the commands the toolbar and keys run.
#pragma once
#include "Doc/Document.h"
#include "Doc/History.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

enum class ToolId { Navigate, Select, Draw, Text, Pathing, Stretch, Element, Vfx, Count };
const char* ToolName(ToolId t);

class Tool;
class CanvasPanel;
namespace modes { enum class Mode; }

struct Options {
    std::string theme = "dark";
    bool snapOn = true;
    int snapW = 10, snapH = 10;
    bool snapLink = true;
    int snapTolerance = 3;      // screen px
    bool solo = false;          // hide others while editing
    bool codeMode = true;      // Edit (tokens) vs Preview (sample values)
    bool fitPage = true;        // another aspect ratio moves and resizes the UI to fit
    bool guides = true;         // the recommended sizes left of the page
    bool help = true;           // help bubbles
    bool profiling = false;
    void Load();
    void Save() const;
};

class App {
public:
    App();
    ~App();

    Document doc;
    History hist{ doc };
    Options opt;
    HWND mainWnd = nullptr;
    CanvasPanel* canvas = nullptr;

    // Selection: tree items, plus point indices inside the primary Component.
    std::vector<std::string> selected;
    std::vector<int> selPoints;
    Node* Primary() const;                      // first selected item
    std::vector<Node*> Selection() const;
    bool IsSelected(const Node* n) const;
    void Select(Node* n, bool add = false);
    void SelectNone();
    void SetSelection(const std::vector<Node*>& nodes);
    void ShowSelected() { if (onPicked) onPicked(); }   // something was picked: its settings are what is wanted now
    std::function<void()> onPicked;

    // Tools
    ToolId tool = ToolId::Select;
    void SetTool(ToolId t);                     // refused when the tool doesn't work in this mode (Tools/Modes.h)
    void EnterMode(modes::Mode m);              // Edit, Preview or Live (CanvasPanel::SetLive starts the addon)
    Tool* ActiveTool();

    // Status bar
    std::wstring status = L"Ready";
    std::wstring hint;
    void SetStatus(const std::wstring& s) { status = s; Refresh(); }

    // After every change: commit an undo step (if anything changed) and repaint.
    // In Live nothing is changed: it goes back to how it was, unless only another view of it was chosen.
    void Changed(const std::string& label, bool viewOnly = false);
    void Refresh();                             // repaint every panel
    std::function<double()> playMs;             // the timeline's playhead
    double PlayMs() const { return playMs ? playMs() : 0; }
    std::function<void()> onRefresh;
    std::function<void()> onTitle;
    std::function<void(bool)> onEndEdits;      // closes inline edit boxes (true = keep the text)

    // Runs an action with claw-back: if it fails, the document returns to the last
    // good state, the report is shown and work carries on (checklist 0.7).
    bool Guard(const char* label, const std::function<void()>& fn);

    // Project commands
    std::wstring filePath;                      // empty = never saved
    std::wstring ProjectName() const;
    bool New();                                 // asks first when there are unsaved changes
    bool Save();
    bool SaveAs();
    bool SaveTo(const std::wstring& path);
    bool Load(const std::wstring& path);
    bool LoadDialog();
    bool LoadLatest();
    bool ConfirmDiscard();                      // Save / Save As / ... / Cancel
    std::wstring DefaultFolder() const;

    void Undo();
    void Redo();
    void Copy();
    void Paste(bool atPointer, Vec2 pointerWorld = {});
    bool CanPaste() const { return !clipboard_.empty(); }
    void DeleteSelection();

    // Creating items
    Node* NewItem(Level level, Node* holder);   // with a sensible default name
    Node* EnsureComponentHolder();              // a Widget to draw into
    std::string Autosave();                     // to Support Files\Cache

private:
    std::vector<std::unique_ptr<Tool>> tools_;
    std::vector<std::string> clipboard_;        // copied items as JSON
    friend struct SelfTestAccess;
};

App& app();

} // namespace fz
