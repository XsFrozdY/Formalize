#include "Ui/TlsNotice.h"
#include "Core/Clock.h"
#include "Core/Text.h"
#include "Core/Tls.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Store/Pages.h"
#include "Ui/Dialogs.h"
#include "Ui/Panel.h"
#include "Ui/Theme.h"
#include <memory>

namespace fz::tlsnotice {

namespace { bool g_looking = false; }

double Height() { return tls::Locked() ? 66 : 0; }

void Choose(Panel& p, std::function<void()> unlocked) {
    FZ_TRACE();
    if (g_looking) return;
    const std::wstring folder = dialogs::PickFolder(p.hwnd(), L"Choose the folder TLS 1.2 is installed in", L"");
    if (folder.empty()) return;
    g_looking = true;
    p.Invalidate();
    auto say = std::make_shared<std::wstring>();
    auto ok = std::make_shared<bool>(false);
    Panel* owner = &p;
    store::pages::Run([folder, say, ok] { *ok = tls::Unlock(folder, *say); }, [owner, say, ok, unlocked] {
        g_looking = false;
        owner->Invalidate();
        if (*ok) { clock::Retry(); if (unlocked) unlocked(); }
        dialogs::Info(owner->hwnd(), L"TLS 1.2", *say);
    });
}

void Paint(Panel& p, Gfx& g, const Rect& r, std::function<void()> unlocked) {
    FZ_TRACE();
    if (!tls::Locked()) return;
    const Theme& t = T();
    const Rect box{ r.l, r.t, r.r, r.t + Height() - 10 };
    g.FillRound(box, 6, t.panel);
    g.DrawRound(box, 6, t.danger);
    g.Text(L"Everything online needs TLS 1.2", { box.l + 14, box.t + 6, box.r - 210, box.t + 28 }, 13.5f, t.text, Align::Left, true);
    g.Text(L"Windows XP and Vista don't have it. If you installed it yourself, choose its folder: it is checked, and then all of this unlocks.",
           { box.l + 14, box.t + 27, box.r - 210, box.b - 3 }, 11.f, t.muted, Align::Left, false, false, true);
    p.ui.Button(g, { box.r - 194, box.t + 15, box.r - 14, box.t + 41 }, g_looking ? L"Checking\u2026" : L"Choose its folder\u2026",
                [&p, unlocked] { Choose(p, unlocked); }, true, !g_looking, L"Looks through the folder for the files TLS 1.2 takes, then tries it with a real connection.");
}

} // namespace fz::tlsnotice
