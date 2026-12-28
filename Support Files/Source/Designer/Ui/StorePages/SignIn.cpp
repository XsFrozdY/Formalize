// The Store window: signing in.
#include "Core/Clock.h"
#include "Core/Tls.h"
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintLogin(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, Color{ 0, 0, 0, 0.55f });
    Rect box{ c.Center().x - 220, c.Center().y - 120, c.Center().x + 220, c.Center().y + 120 };
    g.FillRound(box, 8, t.panel);
    g.DrawRound(box, 8, t.border);
    ui.Add(c, "login-modal");   // nothing under it reacts
    g.Text(L"Log in with GitHub", { box.l + 20, box.t + 14, box.r - 20, box.t + 40 }, 16.f, t.text, Align::Left, true);
    if (login_.userCode.empty()) {
        g.Text(loginStatus_, { box.l + 20, box.t + 50, box.r - 20, box.b - 60 }, 12.f, t.muted, Align::Left, false, false, true);
    } else {
        g.Text(L"Open github.com/login/device and enter this code:", { box.l + 20, box.t + 48, box.r - 20, box.t + 68 }, 12.f, t.muted);
        g.Text(Widen(login_.userCode), { box.l + 20, box.t + 72, box.r - 20, box.t + 112 }, 30.f, t.accent, Align::Center, true);
        ui.Button(g, { box.l + 20, box.t + 122, box.l + 210, box.t + 150 }, L"Open github.com", [this] {
            store::safetext::OpenLink(hwnd(), login_.verificationUri);
        }, true);
        ui.Button(g, { box.l + 220, box.t + 122, box.r - 20, box.t + 150 }, L"Copy the code", [this] {
            if (OpenClipboard(hwnd())) {
                EmptyClipboard();
                std::wstring w = Widen(login_.userCode);
                HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
                if (h) { memcpy(GlobalLock(h), w.c_str(), (w.size() + 1) * sizeof(wchar_t)); GlobalUnlock(h); SetClipboardData(CF_UNICODETEXT, h); }
                CloseClipboard();
            }
        });
        g.Text(loginStatus_, { box.l + 20, box.t + 158, box.r - 20, box.t + 196 }, 11.f, t.muted, Align::Left, false, false, true);
    }
    ui.Button(g, { box.r - 110, box.b - 38, box.r - 20, box.b - 12 }, L"Close", [this] { loggingIn_ = false; Invalidate(); });
}

void StorePanel::StartSignIn() {
    FZ_TRACE();
    if (tls::Locked()) { status_ = Narrow(tls::kNeeds); Invalidate(); return; }
    loggingIn_ = true;
    login_ = store::DeviceCode{};
    loginStatus_ = L"Asking GitHub\u2026";
    auto dc = std::make_shared<store::DeviceCode>();
    auto err = std::make_shared<std::string>();
    store::pages::Run([dc, err] { store::StartLogin(*dc, *err); }, [this, dc, err] {
        if (dc->userCode.empty()) { loginStatus_ = Widen(*err); Invalidate(); return; }
        login_ = *dc;
        loginStatus_ = L"Waiting for GitHub\u2026";
        Invalidate();
        auto who = std::make_shared<std::string>();
        auto why = std::make_shared<std::string>();
        store::DeviceCode d = *dc;
        store::pages::Run([d, who, why, this] {
            long long until = clock::Ticks() / 1000 + d.expiresIn;
            while (clock::Ticks() / 1000 < until && loggingIn_) {
                Sleep((DWORD)d.interval * 1000);
                if (store::PollLogin(d, *who, *why)) return;
                if (*why != "pending") return;
            }
            if (who->empty() && why->empty()) *why = "The code ran out; start again.";
        }, [this, who, why] {
            if (!who->empty()) { loggingIn_ = false; status_ = "Logged in as " + *who + "."; }
            else loginStatus_ = Widen(*why);
            Invalidate();
        });
    });
    Invalidate();
}

} // namespace fz
