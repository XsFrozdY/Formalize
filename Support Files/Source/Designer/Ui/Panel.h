// A dockable section of the Designer (checklist 1.1): its own window and
// Direct2D target, a title row with collapse and undock / dock icons, and
// immediate-mode controls. Docked it's a child of the main window; undocked it's
// a real OS window (any monitor, Windows snapping, resizable edges).
#pragma once
#include "Render/Gfx.h"
#include "Ui/TextSelect.h"
#include "Ui/UiCtx.h"
#include <functional>
#include <string>
#include <windows.h>

namespace fz::card { class Window; }
namespace fz {

enum class Mods { None = 0, Shift = 1, Ctrl = 2, Alt = 4 };
// The keys held as the UI maker says, not as they really are (-1): typing meanwhile changes nothing.
inline int& HeldMods() { static int held = -1; return held; }
inline int CurrentMods() {
    if (HeldMods() >= 0) return HeldMods();
    int m = 0;
    if (GetKeyState(VK_SHIFT) & 0x8000) m |= (int)Mods::Shift;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= (int)Mods::Ctrl;
    if (GetKeyState(VK_MENU) & 0x8000) m |= (int)Mods::Alt;
    return m;
}
inline bool HasMod(int mods, Mods m) { return (mods & (int)m) != 0; }

class Panel {
    friend struct SelfTestAccess;
public:
    Panel(std::wstring title, std::string section, bool dockable);
    virtual ~Panel();

    HWND Create(HWND parent);
    HWND hwnd() const { return hwnd_; }
    const std::string& Section() const { return section_; }
    const std::wstring& Title() const { return title_; }

    void Invalidate();
    float Scale() const { return scale_; }
    Rect Client() const;                      // whole panel in DIPs
    Rect Content() const;                     // below the title row
    float HeaderHeight() const { return showHeader_ ? 30.f : 0.f; }
    Rect ToScreen(const Rect& r) const;       // DIP rect -> screen pixels
    Vec2 ScreenToDip(POINT p) const;

    static bool unpaced;                      // measuring: a paint doesn't wait for the screen's next picture
    bool floating = false;
    bool collapsed = false;
    bool dockable = true;
    std::function<void(Panel*)> onToggleDock;      // set by the dock manager
    std::function<void(Panel*)> onToggleCollapse;
    std::function<void(Panel*)> onMoved;            // a floating panel finished moving / sizing
    std::function<bool(UINT, int)> onUnhandledKey;  // shortcuts reach the main window

    // Inline text editing on top of the panel (an EDIT control styled to match).
    void BeginEdit(const Rect& r, const std::wstring& text, std::function<void(const std::wstring&, bool)> done,
                   bool multiline = false, float fontSize = 13.f);
    void EndEdit(bool commit);
    bool Editing() const { return edit_ != nullptr; }

    UiCtx ui{ this };
    TextSelect words;                         // the text marked with the mouse

protected:
    virtual void Paint(Gfx& g, const Rect& content) = 0;
    virtual void MouseDown(Vec2, int /*button*/, int /*mods*/) {}
    virtual void MouseUp(Vec2, int /*button*/, int /*mods*/) {}
    virtual void MouseMove(Vec2, int /*mods*/) {}
    virtual void MouseWheel(Vec2, int /*delta*/, int /*mods*/) {}
    virtual void DoubleClick(Vec2, int /*mods*/) {}
    virtual bool Key(UINT /*vk*/, int /*mods*/, bool /*down*/) { return false; }
    virtual void Char(wchar_t) {}
    virtual void MouseLeave() {}
    virtual HCURSOR Cursor(Vec2) { return nullptr; }
    virtual void HeaderExtras(Gfx&, Rect&) {}     // controls in the title row (shrinks the rect)
    virtual void Resized() {}
    virtual bool Locked() const { return false; }   // looks only: its content takes no clicks or keys (Live)
    virtual LRESULT Message(UINT, WPARAM, LPARAM, bool& handled) { handled = false; return 0; }
    bool showHeader_ = true;
    bool readable_ = true;                    // its text can be selected (off where dragging means something else)
    bool reading_ = false;                    // a window to read: Ctrl+A marks its text
    bool captureMouse_ = false;

public:
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
private:
    LRESULT Handle(UINT, WPARAM, LPARAM);
    void Render();
    void PaintHeader(Gfx& g);
    void UpdateTooltip(Vec2 p);
    bool EnsureTarget();
    void DropTarget();   // its next paint makes a new one
    void LetGo();        // what was made for it, and itself
protected:
    virtual void TargetGone() {}   // just before: what a panel made for its target must be let go
private:
    bool Words(UINT msg, WPARAM wp, Vec2 p);   // selecting text; true: the message was for that
    void WordsMenu(Vec2 p);

    std::wstring title_;
    std::string section_;
    HWND hwnd_ = nullptr;
    ID2D1RenderTarget* rt_ = nullptr;
    card::Window* window_ = nullptr;   // the target's own, on the graphics card (Render/Card.h); none: Direct2D's
    unsigned cardTurn_ = 0;
    float scale_ = 1.f;
    bool tracking_ = false;
    HWND edit_ = nullptr;
    HFONT editFont_ = nullptr;
    HBRUSH editBrush_ = nullptr;
    std::function<void(const std::wstring&, bool)> editDone_;
    WNDPROC editOldProc_ = nullptr;
    static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM);
    std::string tipId_;
};

// Help bubbles (checklist 1.5): shown after ~0.5 s, at once when moving between buttons.
namespace tooltip {
void SetEnabled(bool on);
bool Enabled();
void Hover(const std::string& id, const std::wstring& title, const std::wstring& text, POINT screen);
void Leave(const std::string& id);
void Hide();
} // namespace tooltip

} // namespace fz
