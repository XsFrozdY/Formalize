// The self-test's part for a Windows without TLS 1.2 (FZ_TEST_ONLY=tls): what goes online is there but switched off,
// a folder is only accepted with every file it takes and a connection that works, and then everything unlocks.
#include "SelfTestKit.h"
#include "Core/Net.h"
#include "Core/NetCurl.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Tls.h"
#include "Core/Trace.h"
#include "Ui/Dialogs.h"
#include "Ui/StorePanel.h"

namespace fz::selftest::kit {

namespace {

const wchar_t* const kGit = L"C:\\Program Files\\Git\\mingw64\\bin";   // (a libcurl to try it with, when this PC has one)

// The buttons of what is drawn: how many are switched off for want of TLS 1.2, and whether one of these isn't.
int Shut(Panel& p, const std::vector<std::string>& must, std::string& open) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    int n = 0;
    for (const Hit& h : p.ui.Hits()) if (!h.enabled && h.tip == tls::kNeeds) ++n;
    for (const std::string& m : must) {
        bool found = false;
        for (const Hit& h : p.ui.Hits()) if (h.id.find(m) != std::string::npos) { found = true; if (h.enabled) open += m + " is on; "; }
        if (!found) open += m + " isn't there; ";
    }
    return n;
}

} // namespace

void AddTlsSteps() {
    FZ_TRACE();
    static std::string kept, keptLibrary;
    S.steps.push_back([] {
        kept = settings::Str("tls.folder");
        keptLibrary = settings::Str("tls.library");
        tls::SetOldForTest(1);
        StorePanel& p = Store();
        p.Open(S.win->hwnd());
        std::string bad;
        p.Go(StorePanel::Page::Generated);
        Shut(p, { "Login", "Register", "Refresh" }, bad);
        Shot("tls_store", p.hwnd());
        p.Go(StorePanel::Page::MyStuff);
        Shut(p, { "Update All", "Update Selected", "Upload a package" }, bad);
        Shot("tls_my_stuff", p.hwnd());
        const std::string before = bad;
        std::string none;
        if (Shut(p, { "Delete All" }, none) < 3 || none.find("Delete All is on") == std::string::npos) bad += "what works without the net is off too; ";
        Shut(S.win->top, { "icon:update" }, bad);
        p.StartSignIn();
        if (p.loggingIn_) bad += "a sign-in started; ";
        bool choose = false;
        for (const Hit& h : p.ui.Hits()) if (h.id.find("Choose its folder") != std::string::npos && h.enabled) choose = true;
        if (!choose) bad += "no button to choose the folder; ";
        const DWORD t0 = GetTickCount();
        const net::Response r = net::Get("https://api.github.com/rate_limit");
        if (r.status != 0 || r.error.find("TLS 1.2") == std::string::npos || GetTickCount() - t0 > 500) bad += "a request went out; ";
        Check(bad.empty(), "TLS 1.2: without it everything online is there, switched off and says why; the rest works", bad);
    });
    S.steps.push_back([] {
        std::string bad;
        std::wstring say;
        const std::wstring empty = paths::Join(S.folder, L"tls_empty"), part = paths::Join(S.folder, L"tls_part");
        paths::EnsureDir(empty);
        paths::EnsureDir(part);
        if (tls::Unlock(empty, say) || say.find(L"wasn't found") == std::wstring::npos || !tls::Locked()) bad += "an empty folder; ";
        paths::WriteFileAtomic(paths::Join(part, L"libcurl-x64.dll"), "MZ no library at all");
        if (tls::Unlock(part, say) || say.find(L"missing") == std::wstring::npos || !tls::Locked()) bad += "a file that only has the name; ";
        std::string dll;
        const bool git = paths::ReadFile(paths::Join(kGit, L"libcurl-openssl-4.dll"), dll);
        std::string note = "no libcurl on this PC to try";
        if (git) {
            paths::WriteFileAtomic(paths::Join(part, L"libcurl-x64.dll"), dll);
            if (tls::Unlock(part, say) || say.find(L"libssl") == std::wstring::npos || say.find(L"ca-bundle.crt") == std::wstring::npos || !tls::Locked()) bad += "libcurl alone (" + Narrow(say) + "); ";
            note = Narrow(say);
        }
        Check(bad.empty(), "TLS 1.2: a folder without all it takes stays refused, and the missing files are named", bad.empty() ? note.substr(0, 400) : bad);
    });
    S.steps.push_back([] {
        std::string bad, why, note;
        std::wstring say;
        if (!paths::IsDir(kGit)) note = "no libcurl on this PC to try";
        else {
            if (!tls::Unlock(kGit, say)) bad += "refused: " + Narrow(say) + "; ";
            else {
                note = net::curl::Name();
                if (net::curl::WindowsKind()) bad += "the libcurl that needs Windows was taken; ";
                if (tls::Locked() || !tls::ByCurl()) bad += "still locked; ";
                std::string open;
                StorePanel& p = Store();
                p.Go(StorePanel::Page::Generated);
                if (Shut(p, {}, open) != 0) bad += "buttons are still off; ";
                Shot("tls_unlocked", p.hwnd());
                const net::Response a = net::Get("https://api.github.com/zen"), b = net::Get("https://api.github.com/this/is/nowhere");
                if (a.status != 200 && a.status != 403 && a.status != 429) bad += "an answer: " + std::to_string(a.status) + " " + a.error + "; ";
                if (a.Header("content-type").empty() || a.body.empty()) bad += "no headers or no body; ";
                if (b.Ok() || b.status == 0) bad += "a page that isn't there: " + std::to_string(b.status) + "; ";
                net::Request small;
                small.url = "https://api.github.com/meta";
                small.maxBytes = 100;
                small.retries = 0;
                if (net::Send(small).error != "the reply is too big") bad += "the limit of a reply; ";
                // remembered: the same after a new start
                tls::SetOldForTest(1);
                const std::wstring library = Widen(settings::Str("tls.library"));
                if (settings::Str("tls.folder") != Narrow(kGit) || !paths::Exists(library)) bad += "not remembered; ";
                tls::SetOldForTest(2);
                if (tls::Locked() || !tls::ByCurl()) bad += "locked again after a new start; ";
                // a server whose certificate nobody on the list vouches for
                const std::wstring other = paths::Join(S.folder, L"other.crt");
                paths::WriteFileAtomic(other, "# nobody\n");
                std::string x;
                net::curl::Load(L"", other, x);
                if (net::curl::Proof(why)) bad += "an unknown certificate was taken; ";
                const tls::Found f = tls::Scan(kGit);
                net::curl::Load(library, f.certificates, x);
            }
        }
        Check(bad.empty(), "TLS 1.2: proven by a real connection, everything unlocks, and certificates are checked", bad.empty() ? note : bad);
        settings::Set("tls.folder", kept);
        settings::Set("tls.library", keptLibrary);
        settings::Save();
        tls::SetOldForTest(0);
        ShowWindow(Store().hwnd(), SW_HIDE);
    });
}

} // namespace fz::selftest::kit
