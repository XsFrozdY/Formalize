#include "Ui/Dialogs.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Ui/Panel.h"
#include "Ui/Theme.h"
#include "Ui/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <vector>

namespace fz::dialogs {

// ------------------------------------------------------------ Formalize dialog
// Questions are a Formalize window (a Panel in its own owned window, like the undocked
// panels): the title row, the question, and the buttons in rows of up to 3 (6 buttons =
// 2 rows of 3). Modal: the Designer waits; Esc or the window's close = Cancel, Enter = the
// first button.
namespace {
class DialogPanel : public Panel {
public:
    DialogPanel(const std::wstring& title, const std::wstring& text, const std::vector<std::wstring>& buttons)
        : Panel(title, "dialog", false), text_(text), buttons_(buttons),
          textH_(std::max(18.f, std::ceil(gfx::MeasureTextHeight(text, W - 2 * Pad, 13.f)))) { reading_ = true; }
    int result = -1;
    bool done = false;
    bool settled = false;   // painted at its final size
    // Sections, top to bottom, each its own band (never overlapping, whatever the window size):
    //   title row (the panel header) | question | divider | buttons (rows of up to 3)
    static constexpr float W = 460.f, Pad = 18.f, BtnH = 30.f, Gap = 8.f;
    int Cols() const { return (int)std::min<size_t>(3, std::max<size_t>(1, buttons_.size())); }
    int Rows() const { return (int)((buttons_.size() + Cols() - 1) / Cols()); }
    float ButtonsH() const { return Rows() * BtnH + (Rows() - 1) * Gap; }
    // the whole window's client height (DIPs), known before the window exists
    float NeededHeight() const { return 30.f + Pad + textH_ + Pad + 1.f + Pad + ButtonsH() + Pad; }
    void Finish(int r) { result = r; done = true; }
protected:
    void Paint(Gfx& g, const Rect& c) override {
        const Theme& t = T();
        g.FillRect(c, t.panel);
        settled = true;
        // question section
        const float th = textH_;
        Rect q{ c.l + Pad, c.t + Pad, c.r - Pad, c.t + Pad + th };
        g.Text(text_, q, 13.f, t.text, Align::Left, false, false, true);
        // divider between the question and the buttons
        const float dy = q.b + Pad + 0.5f;
        g.Line({ c.l, dy }, { c.r, dy }, t.border);
        // button section, rows of up to 3
        const int cols = Cols();
        const float bw = (float)((c.W() - 2 * Pad - (cols - 1) * Gap) / cols);
        const float top = dy + 0.5f + Pad;
        for (size_t i = 0; i < buttons_.size(); ++i) {
            int row = (int)i / cols, col = (int)i % cols;
            Rect r{ c.l + Pad + col * (bw + Gap), top + row * (BtnH + Gap), 0, 0 };
            r.r = r.l + bw; r.b = r.t + BtnH;
            std::wstring label = buttons_[i];
            for (size_t k; (k = label.find(L"&&")) != std::wstring::npos;) label.replace(k, 2, L"&");
            ui.Button(g, r, label, [this, i] { Finish((int)i); }, i == 0);
        }
    }
    bool Key(UINT vk, int, bool down) override {
        if (!down) return false;
        if (vk == VK_ESCAPE) { Finish(-1); return true; }
        if (vk == VK_RETURN) { Finish(0); return true; }
        return false;
    }
    LRESULT Message(UINT m, WPARAM, LPARAM, bool& handled) override {
        if (m == WM_CLOSE) { Finish(-1); handled = true; return 0; }
        handled = false;
        return 0;
    }
private:
    std::wstring text_;
    std::vector<std::wstring> buttons_;
    float textH_;
};
} // namespace

int Choose(HWND owner, const std::wstring& title, const std::wstring& text, const std::vector<std::wstring>& buttons) {
    FZ_TRACE();
    if (g_testInfo) { g_testInfoSeen.push_back(text); return 0; }
    DialogPanel d(title, text, buttons);
    // made like an undocked panel: a child of the Designer first, then its own window owned by it
    HWND h = d.Create(owner ? owner : GetDesktopWindow());
    if (!h) return -1;
    ShowWindow(h, SW_HIDE);
    SetParent(h, nullptr);
    SetWindowLongPtrW(h, GWL_STYLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN);
    SetWindowLongPtrW(h, GWLP_HWNDPARENT, (LONG_PTR)owner);
    SetWindowTextW(h, (L"Formalize Designer \u2014 " + title).c_str());
    frame::Apply(h);
    const float sc = (owner ? GetDpiForWindow(owner) : GetDpiForSystem()) / 96.f;
    // created at its final size: the client is exactly its sections (title row, question, divider, buttons)
    RECT o{};
    if (owner) GetWindowRect(owner, &o); else SystemParametersInfoW(SPI_GETWORKAREA, 0, &o, 0);
    const UINT dpi = (UINT)std::lround(sc * 96.f);
    RECT want{ 0, 0, (LONG)std::lround(DialogPanel::W * sc), (LONG)std::lround(d.NeededHeight() * sc) };
    AdjustWindowRectExForDpi(&want, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE), dpi);
    const int w = want.right - want.left, hh = want.bottom - want.top;
    SetWindowPos(h, HWND_TOP, o.left + ((o.right - o.left) - w) / 2, o.top + ((o.bottom - o.top) - hh) / 2, w, hh,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_FRAME);
    DwmFlush();   // on screen as drawn before anything goes on
    SetForegroundWindow(h);
    SetFocus(h);
    // Self-test: answered through the window's own buttons; never a modal wait (an unanswered
    // dialog is recorded and closes as Cancel).
    if (g_testDialog) {
        g_testDialogSeen.push_back(text);
        g_testDialog(d);
        if (!d.done) g_testDialogUnanswered.push_back(text);
        return d.done ? d.result : -1;
    }
    const bool ownerWasOn = owner && IsWindowEnabled(owner);
    if (ownerWasOn) EnableWindow(owner, FALSE);
    MSG m;
    bool quit = false;
    WPARAM quitCode = 0;
    while (!d.done) {
        BOOL got = GetMessageW(&m, nullptr, 0, 0);
        if (got <= 0) { quit = true; quitCode = m.wParam; break; }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (ownerWasOn) EnableWindow(owner, TRUE);
    ShowWindow(h, SW_HIDE);
    if (owner) SetForegroundWindow(owner);
    if (quit) PostQuitMessage((int)quitCode);
    return d.result;
}

Unsaved UnsavedChanges(HWND owner) {
    FZ_TRACE();
    if (g_testUnsaved >= 0) { Unsaved u = (Unsaved)g_testUnsaved; g_testUnsaved = -1; return u; }
    int r = Choose(owner, L"There are unsaved changes.", L"What should happen to them?",
                   { L"Save", L"Save As", L"Save && Export", L"Save As && Export", L"Clear (discard them)", L"Cancel" });
    switch (r) {
    case 0: return Unsaved::Save;
    case 1: return Unsaved::SaveAs;
    case 2: return Unsaved::SaveExport;
    case 3: return Unsaved::SaveAsExport;
    case 4: return Unsaved::Clear;
    default: return Unsaved::Cancel;
    }
}

bool Confirm(HWND owner, const std::wstring& title, const std::wstring& q) {
    FZ_TRACE();
    if (g_testConfirm >= 0) { g_testLastQuestion = q; bool yes = g_testConfirm == 1; g_testConfirm = -1; return yes; }
    return Choose(owner, title, q, { L"Yes", L"No" }) == 0;
}

void Info(HWND owner, const std::wstring& title, const std::wstring& text) { Choose(owner, title, text, { L"OK" }); }

// ----------------------------------------------------------------- AskText

namespace {
struct AskState { std::wstring title, prompt, value; bool ok = false; };

INT_PTR CALLBACK AskProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    AskState* s = (AskState*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_INITDIALOG: {
        s = (AskState*)l;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)s);
        SetWindowTextW(h, s->title.c_str());
        SetDlgItemTextW(h, 10, s->prompt.c_str());
        SetDlgItemTextW(h, 11, s->value.c_str());
        HWND e = GetDlgItem(h, 11);
        SendMessageW(e, EM_SETSEL, 0, -1);
        SetFocus(e);
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(w) == IDOK) {
            int n = GetWindowTextLengthW(GetDlgItem(h, 11));
            s->value.assign(n, L'\0');
            GetDlgItemTextW(h, 11, s->value.data(), n + 1);
            s->ok = true;
            EndDialog(h, 1);
            return TRUE;
        }
        if (LOWORD(w) == IDCANCEL) { EndDialog(h, 0); return TRUE; }
        break;
    }
    return FALSE;
}

// Builds a small dialog template in memory: a prompt, an edit box, OK and Cancel.
std::vector<WORD> AskTemplate() {
    FZ_TRACE();
    std::vector<WORD> t;
    auto align = [&] { if (t.size() % 2) t.push_back(0); };
    auto str = [&](const wchar_t* s) { while (*s) t.push_back(*s++); t.push_back(0); };
    auto dword = [&](DWORD d) { t.push_back(LOWORD(d)); t.push_back(HIWORD(d)); };
    dword(DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU);
    dword(0);
    t.push_back(4);                  // items
    t.push_back(0); t.push_back(0); t.push_back(230); t.push_back(70);
    t.push_back(0); t.push_back(0);  // menu, class
    str(L"");                        // title (set later)
    t.push_back(9); str(L"Segoe UI");
    auto item = [&](DWORD style, short x, short y, short cx, short cy, WORD id, WORD cls, const wchar_t* text) {
        while (t.size() % 2) t.push_back(0);
        if ((t.size() * 2) % 4) t.push_back(0);
        dword(style | WS_CHILD | WS_VISIBLE);
        dword(0);
        t.push_back((WORD)x); t.push_back((WORD)y); t.push_back((WORD)cx); t.push_back((WORD)cy);
        t.push_back(id);
        t.push_back(0xFFFF); t.push_back(cls);
        str(text);
        t.push_back(0);
    };
    align();
    item(SS_LEFT, 8, 8, 214, 10, 10, 0x0082, L"");
    item(ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 8, 22, 214, 14, 11, 0x0081, L"");
    item(BS_DEFPUSHBUTTON | WS_TABSTOP, 118, 46, 50, 16, IDOK, 0x0080, L"OK");
    item(BS_PUSHBUTTON | WS_TABSTOP, 172, 46, 50, 16, IDCANCEL, 0x0080, L"Cancel");
    return t;
}
} // namespace

std::wstring AskText(HWND owner, const std::wstring& title, const std::wstring& prompt, const std::wstring& start) {
    FZ_TRACE();
    if (!g_testTexts.empty() || !g_testText.empty()) g_testLastPrompt = prompt;
    if (!g_testTexts.empty()) { std::wstring t = g_testTexts.front(); g_testTexts.erase(g_testTexts.begin()); return t; }
    if (!g_testText.empty()) { std::wstring t; t.swap(g_testText); return t; }
    AskState s{ title, prompt, start };
    std::vector<WORD> tpl = AskTemplate();
    // DLGTEMPLATE must be DWORD aligned: copy into an aligned buffer.
    std::vector<DWORD> buf((tpl.size() + 1) / 2 + 1);
    memcpy(buf.data(), tpl.data(), tpl.size() * sizeof(WORD));
    DialogBoxIndirectParamW(GetModuleHandleW(nullptr), (LPCDLGTEMPLATEW)buf.data(), owner, AskProc, (LPARAM)&s);
    return s.ok ? s.value : L"";
}

// -------------------------------------------------------------- file dialogs

// Windows XP's own ones: it hasn't got the newer
static std::wstring OldFileDialog(HWND owner, bool save, const std::wstring& folder, const std::wstring& name,
                                  const wchar_t* filterName, const wchar_t* filterSpec, bool pickFolder, const std::wstring& title) {
    FZ_TRACE();
    wchar_t path[MAX_PATH * 4] = {};
    if (pickFolder) {
        BROWSEINFOW b{};
        b.hwndOwner = owner;
        b.pszDisplayName = path;
        b.lpszTitle = title.c_str();
        b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        b.lParam = (LPARAM)folder.c_str();
        b.lpfn = [](HWND w, UINT msg, LPARAM, LPARAM start) -> int { if (msg == BFFM_INITIALIZED && *(const wchar_t*)start) SendMessageW(w, BFFM_SETSELECTIONW, TRUE, start); return 0; };
        const LPITEMIDLIST id = SHBrowseForFolderW(&b);
        path[0] = 0;
        const bool ok = id && SHGetPathFromIDListW(id, path);
        if (id) CoTaskMemFree(id);
        return ok ? path : L"";
    }
    std::wstring filter = std::wstring(filterName) + L'\0' + filterSpec + L'\0' + L"All files" + L'\0' + L"*.*" + L'\0';
    lstrcpynW(path, name.c_str(), MAX_PATH);
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = filter.c_str();
    o.lpstrFile = path;
    o.nMaxFile = MAX_PATH * 4;
    o.lpstrInitialDir = folder.empty() ? nullptr : folder.c_str();
    o.lpstrTitle = title.empty() ? nullptr : title.c_str();
    o.lpstrDefExt = L"fpf";
    o.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    return (save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o)) ? path : L"";
}

static std::wstring RunFileDialog(HWND owner, bool save, const std::wstring& folder, const std::wstring& name,
                                  const wchar_t* filterName, const wchar_t* filterSpec, bool pickFolder, const std::wstring& title) {
    FZ_TRACE();
    IFileDialog* d = nullptr;
    if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                save ? IID_IFileSaveDialog : IID_IFileOpenDialog, (void**)&d)))
        return OldFileDialog(owner, save, folder, name, filterName, filterSpec, pickFolder, title);
    DWORD opts = 0;
    d->GetOptions(&opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
    if (pickFolder) opts |= FOS_PICKFOLDERS;
    d->SetOptions(opts);
    if (!title.empty()) d->SetTitle(title.c_str());
    if (!pickFolder) {
        COMDLG_FILTERSPEC spec[] = { { filterName, filterSpec }, { L"All files", L"*.*" } };
        d->SetFileTypes(2, spec);
        d->SetDefaultExtension(L"fpf");
    }
    if (!folder.empty()) {
        IShellItem* f = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(folder.c_str(), nullptr, IID_PPV_ARGS(&f)))) { d->SetFolder(f); f->Release(); }
    }
    if (!name.empty()) d->SetFileName(name.c_str());
    std::wstring out;
    if (SUCCEEDED(d->Show(owner))) {
        IShellItem* r = nullptr;
        if (SUCCEEDED(d->GetResult(&r))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(r->GetDisplayName(SIGDN_FILESYSPATH, &p))) { out = p; CoTaskMemFree(p); }
            r->Release();
        }
    }
    d->Release();
    return out;
}

std::wstring OpenFile(HWND owner, const std::wstring& folder, const wchar_t* fn, const wchar_t* fs) {
    FZ_TRACE();
    if (!g_testFile.empty()) { std::wstring t; t.swap(g_testFile); return t; }
    return RunFileDialog(owner, false, folder, L"", fn, fs, false, L"");
}

std::wstring SaveFile(HWND owner, const std::wstring& startPath) {
    FZ_TRACE();
    if (!g_testFile.empty()) { std::wstring t; t.swap(g_testFile); return t; }
    return RunFileDialog(owner, true, paths::Parent(startPath), paths::FileName(startPath), L"Formalize Project File", L"*.fpf", false, L"");
}

std::wstring PickFolder(HWND owner, const std::wstring& title, const std::wstring& start) {
    FZ_TRACE();
    if (!g_testFolder.empty()) { std::wstring t; t.swap(g_testFolder); return t; }
    return RunFileDialog(owner, false, start, L"", L"", L"", true, title);
}

} // namespace fz::dialogs
