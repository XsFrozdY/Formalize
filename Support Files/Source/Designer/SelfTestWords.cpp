// The self-test's part for selecting text: a news post, a change log's code, a card that is clicked, a
// question's window and a slider, each with the real mouse and Ctrl+C.
#include "SelfTestKit.h"
#include "Core/Net.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/Client.h"
#include "Store/Pages.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/StorePanel.h"
#include <algorithm>
#include <memory>

namespace fz::selftest::kit {

namespace {
void Draw(Panel& p) { FZ_TRACE(); RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
std::wstring Clipboard() {
    FZ_TRACE();
    std::wstring s;
    if (!OpenClipboard(nullptr)) return s;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* t = (const wchar_t*)GlobalLock(h)) { s = t; GlobalUnlock(h); }
    CloseClipboard();
    return s;
}
std::wstring Copied(Panel& p) { FZ_TRACE(); CopyText(p.hwnd(), L"-"); WithKeys({ VK_CONTROL }, [&] { Key(p, 'C'); }); return Clipboard(); }
const TextRun* Run(Panel& p, const std::function<bool(const TextRun&)>& is) { FZ_TRACE(); for (auto& r : p.words.runs) if (r.pick && r.seen && r.ink.t >= r.clip.t && r.ink.b <= r.clip.b && is(r)) return &r; return nullptr; }
std::wstring g_mine;   // what the user had copied
std::unique_ptr<net::TestServer> g_none;   // a store that has nothing: only what comes with Formalize shows

void Settle(const std::function<bool()>& done) {
    FZ_TRACE();
    StorePanel& sp = Store();
    const ULONGLONG until = GetTickCount64() + 6000;
    MSG m;
    do {
        while (PeekMessageW(&m, sp.hwnd(), 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        store::pages::Pump();
        Draw(sp);
        Sleep(5);
    } while (GetTickCount64() < until && (store::pages::Busy() || !done()));
}
void Open(const char* id) {
    FZ_TRACE();
    StorePanel& sp = Store();
    if (!g_none) {
        g_mine = Clipboard();
        g_none = std::make_unique<net::TestServer>([](const std::string&, const std::string&, const std::string&, int& status, std::string&, std::vector<std::pair<std::string, std::string>>&) { status = 404; });
        store::Config cfg = store::GetConfig();
        cfg.repo = "S/store"; cfg.branch = "main"; cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(g_none->Port());
        store::SetConfigForTest(&cfg);
        sp.Open(S.win->hwnd());
        Settle([] { return true; });
        std::string err;
        store::pages::FetchPosts(sp.posts_, err);
    }
    sp.Go(StorePanel::Page::Home);
    sp.OpenPost(id);
    Settle([&] { return sp.postId_ == id && !sp.postPieces_.empty(); });
}
} // namespace

void AddWordSteps() {
    FZ_TRACE();
    auto& st = S.steps;
    st.push_back([] { Open("w-tools"); });
    st.push_back([] {
        StorePanel& sp = Store();
        sp.Scroll(-1e6);
        Draw(sp);
        // from the middle of one line to the middle of another further down
        const TextRun* a = Run(sp, [](const TextRun& r) { return !r.code && r.text.size() > 4 && r.r.l > 240 && r.ink.t > 200; });
        const TextRun* b = a ? Run(sp, [&](const TextRun& r) { return r.text.size() > 4 && r.ink.t > a->ink.b + 60 && r.clip.t == a->clip.t; }) : nullptr;
        if (!Check2(a && b, "The page has text to select")) return;
        std::wstring first = a->text, last = b->text;
        while (last.back() == L' ') last.pop_back();
        const Vec2 p{ a->ink.l + 1, a->ink.t + 6 }, q{ b->ink.r - 1, b->ink.b - 6 };
        Drag(sp, p, q);
        const std::wstring got = Copied(sp);
        Check(got.rfind(first, 0) == 0 && got.size() > last.size() && got.compare(got.size() - last.size(), last.size(), last) == 0 && got.find(L"  ") == std::wstring::npos && got.find(L"\r\n") != std::wstring::npos, "Dragging over a post marks its text; Ctrl+C copies it, line by line", Narrow(got.substr(0, 90)));
        Shot("words_post", sp.hwnd());
        // part of a line, right to left
        Draw(sp);
        Drag(sp, { p.x + 90, p.y }, { p.x + 20, p.y });
        const std::wstring part = Copied(sp);
        Check(part.size() > 4 && part.size() < 30 && got.find(part) != std::wstring::npos, "Also only a few letters, and backwards", Narrow(part));
        // scrolling keeps what is marked
        sp.Scroll(40);
        Draw(sp);
        Check(sp.words.Text() == part, "Scrolling keeps it marked", Narrow(sp.words.Text()));
        sp.Scroll(-1e6);
        Draw(sp);
        // a double-click takes a word
        Mouse(sp, WM_LBUTTONDBLCLK, { p.x + 6, p.y }, MK_LBUTTON);
        const std::wstring word = sp.words.Text();
        Check(word.size() > 3 && word.find(L' ') == std::wstring::npos && first.rfind(word, 0) == 0, "A double-click marks a word", Narrow(word));
        // the right button's menu
        g_menuTestPick = "piece";
        Mouse(sp, WM_RBUTTONDOWN, { p.x + 6, p.y }, MK_RBUTTON);
        Mouse(sp, WM_RBUTTONUP, { p.x + 6, p.y });
        Check(Clipboard().size() > first.size() * 3 && Clipboard().find(first) != std::wstring::npos && Clipboard().find(L'\n') == std::wstring::npos && g_menuTestSeen.size() == 3, "The right button copies the whole paragraph", Narrow(Clipboard().substr(0, 60)));
        WithKeys({ VK_CONTROL }, [&] { Key(sp, 'A'); });
        const std::wstring all = Copied(sp);
        Check(all.size() > got.size() && all.find(first) != std::wstring::npos && all.find(last) != std::wstring::npos, "Ctrl+A marks the whole page, also what isn't in view", std::to_string(all.size()));
    });
    // a card with text on it: a click still opens it, a drag marks
    st.push_back([] {
        StorePanel& sp = Store();
        sp.Go(StorePanel::Page::Home);
        Draw(sp);
        const Hit* card = nullptr;
        const TextRun* t = nullptr;
        for (auto& h : sp.ui.Hits()) {
            if (h.id.rfind("btn:", 0) == 0 || !h.click || h.drag) continue;
            const Rect box = h.r;
            if ((t = Run(sp, [&](const TextRun& r) { return r.text.size() > 12 && r.ink.W() > 60 && box.Contains(r.ink.Center()) && sp.ui.At(r.ink.Center()) == &h; }))) { card = &h; break; }
        }
        if (!Check2(card && t, "Home has a card with text")) return;
        const std::wstring text = t->text;
        const Vec2 m = t->ink.Center(), l{ t->ink.l + 1, m.y }, r{ t->ink.r - 1, m.y };
        const auto state = [&] { return std::to_string((int)sp.Current()) + sp.postId_ + std::to_string(sp.words.runs.size()); };
        const std::string before = state();
        Drag(sp, l, r);
        const std::wstring got = Copied(sp);
        Draw(sp);
        const bool stayed = state() == before;
        Check(stayed && got == text, "Dragging over a card marks its text and doesn't open it", Narrow(got) + " | " + Narrow(text));
        Click(sp, m);
        Settle([] { return true; });
        Check(state() != before, "Clicking it still opens it", before + " " + state());
    });
    st.push_back([] {
        StorePanel& sp = Store();
        Open("log-d19");
        for (auto& h : sp.ui.Hits()) if (h.id.rfind("btn:Code", 0) == 0) { auto f = h.click; f(); break; }
        Settle([&] { return !sp.codeFiles_.empty(); });
        sp.OpenCodeFile(0);
        Settle([&] { return !sp.codeRows_.empty(); });
    });
    st.push_back([] {
        StorePanel& sp = Store();
        for (int i = 0; i < 60 && !Run(sp, [](const TextRun& r) { return r.code && r.text.size() > 25; }); ++i) { sp.Scroll(150); Draw(sp); }
        const TextRun* a = Run(sp, [](const TextRun& r) { return r.code && r.text.size() > 25; });
        const TextRun* b = a ? Run(sp, [&](const TextRun& r) { return r.code && r.r.l == a->r.l && r.r.t > a->r.t + 60 && r.text.size() > 5; }) : nullptr;
        if (!Check2(a && b, "The change log has code")) return;
        const std::wstring first = a->text;
        Drag(sp, { a->r.l + 1, a->r.Center().y }, { b->r.r - 2, b->r.Center().y });
        const std::wstring got = Copied(sp);
        Check(got.rfind(first, 0) == 0 && std::count(got.begin(), got.end(), L'\n') >= 2, "Code is copied line by line, without the line numbers", Narrow(got.substr(0, 160)));
        Shot("words_code", sp.hwnd());
        const auto scroll = sp.words.Text();
        sp.Scroll(900);
        Draw(sp);
        Check(sp.words.Text() == scroll, "and stays marked when it is scrolled out of view");
        ShowWindow(sp.hwnd(), SW_HIDE);
    });
    // a question's window; a slider is still a slider
    st.push_back([] {
        auto old = dialogs::g_testDialog;
        std::wstring got;
        dialogs::g_testDialog = [&](Panel& p) { Draw(p); Key(p, 0); WithKeys({ VK_CONTROL }, [&] { Key(p, 'A'); }); got = Copied(p); AnswerDialog(p); };
        dialogs::Choose(S.win->hwnd(), L"Release", L"The upload didn't work: send: it took too long", { L"OK" });
        dialogs::g_testDialog = old;
        Check(got.find(L"it took too long") != std::wstring::npos && got.find(L"OK") == std::wstring::npos, "The text of a message window can be copied, without its buttons", Narrow(got));
        Panel& p = S.win->props;
        Draw(p);
        const Hit* s = nullptr;
        for (auto& h : p.ui.Hits()) if (h.drag && h.r.W() > 40) { s = &h; break; }
        if (s) { const Vec2 c = s->r.Center(); Mouse(p, WM_LBUTTONDOWN, c, MK_LBUTTON); Mouse(p, WM_MOUSEMOVE, c + Vec2(12, 0), MK_LBUTTON); }
        const bool marks = p.words.Marking();
        if (s) Mouse(p, WM_LBUTTONUP, s->r.Center());
        Check(!marks && !p.words.Any(), "Dragging a slider or a number marks nothing", s ? "" : "(nothing selected to drag)");
        if (!g_mine.empty()) CopyText(nullptr, g_mine);
        Store().ClosePost();
        Store().posts_.clear();
        store::SetConfigForTest(nullptr);
        g_none.reset();
    });
}

} // namespace fz::selftest::kit
