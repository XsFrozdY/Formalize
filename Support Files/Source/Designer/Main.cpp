// Formalize Designer entry point: start-up, command line (checklist 1.15) and
// the crash guard (checklist 0.7: a crash writes a recovery copy and a report,
// and the Designer restarts offering to restore).
#include "App.h"
#include "Anim/Happening.h"
#include "Data/PresetCopies.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Export/Export.h"
#include "Lua/LiveGame.h"
#include "Lua/AddonTester.h"
#include "Lua/PresetGen.h"
#include "Store/Update.h"
#include "Ui/UpdateWindow.h"
#include "Ui/UiMaker.h"
#include "Plugins/PluginHost.h"
#include "Render/Gfx.h"
#include "Render/ImageOut.h"
#include "Render/SvgIcon.h"
#include "SelfTest.h"
#include "SelfTestKit.h"
#include "Support/Defaults.h"
#include "Ui/Dialogs.h"
#include "Ui/MainWindow.h"
#include "Ui/Presets.h"
#include "Ui/Theme.h"
#include "Upload/PolicyGen.h"
#include "Upload/UploadCli.h"
#include "Tools/Layouts.h"
#include "Store/Batch.h"
#include "Store/Refresh.h"
#include "Store/Client.h"
#include <objbase.h>
#include <shellapi.h>

using namespace fz;

namespace {

std::wstring RecoveryPath() { return paths::Support(L"Cache\\recovery.fpf"); }

LONG WINAPI CrashGuard(EXCEPTION_POINTERS* ep) {
    FZ_TRACE();
    static bool inside = false;
    if (inside) return EXCEPTION_CONTINUE_SEARCH;
    inside = true;
    const bool test = std::wcsstr(GetCommandLineW(), L"--selftest") != nullptr;   // (nobody's work: no copy to restore, and no window in front of anybody)
    // Recovery copy first (the most valuable thing), then the report.
    if (!test) try { paths::WriteFileAtomic(RecoveryPath(), app().doc.ToJson().Dump()); } catch (...) {}
    if (!test) try { paths::WriteFileAtomic(paths::Support(L"Cache\\recovery.txt"), Narrow(app().filePath)); } catch (...) {}   // which file it was
    try {
        char code[32];
        snprintf(code, sizeof code, "0x%08lX", ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0UL);
        Report r = report::Make(std::string("The Designer stopped unexpectedly (code ") + code + ").");
        report::Save(r);
    } catch (...) {}
    if (test) return EXCEPTION_EXECUTE_HANDLER;
    // Restart, offering to restore.
    std::wstring cmd = L"\"" + paths::ExePath() + L"\" --recover";
    STARTUPINFOW si{ sizeof si };
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

// --icons <png>: every toolbar icon plus a help bubble, for checking.
int WriteIconSheet(const std::wstring& png) {
    FZ_TRACE();
    static const char* names[] = { "navigate", "select", "draw", "text", "pathing", "stretch", "element", "vfx", "new", "save", "save_as",
                                   "load", "export", "presets", "share", "undo", "redo", "copy", "paste", "check", "help", "options",
                                   "eye", "eye_off", "undock", "dock", "timeline", "keyframe", "graph", "trigger", "play", "pause",
                                   "stack", "plus", "remove", "store", "update", "tutorial", "designer_app", "addon_app", "file_fpf", "file_fbf", "file_faf", "file_fdpi", "file_fbpi", "file_fapi" };
    const int n = (int)(sizeof names / sizeof names[0]), cols = 10, cell = 64;
    int rows = (n + cols - 1) / cols;
    int w = cols * cell, h = rows * cell + 110;
    bool ok = imageout::SavePng(png, w, h, [&](ID2D1RenderTarget* rt) {
        Gfx g(rt);
        const Theme& t = T();
        g.FillRect({ 0, 0, (double)w, (double)h }, t.toolbar);
        for (int i = 0; i < n; ++i) {
            double x = (i % cols) * cell, y = (i / cols) * cell;
            g.FillRound({ x + 8, y + 4, x + 56, y + 44 }, 5, t.panel2);
            g.Icon(names[i], { x + 16, y + 8, x + 48, y + 40 });
            g.Text(Widen(names[i]), { x, y + 44, x + cell, y + 60 }, 9.f, t.muted, Align::Center);
        }
        // A help bubble as shown in the Designer.
        Rect b{ 12, rows * cell + 12.0, 420, rows * cell + 96.0 };
        g.FillRound(b, 6, t.panel);
        g.DrawRound(b, 6, t.accent, 1);
        g.Text(L"Draw", { b.l + 12, b.t + 8, b.r - 12, b.t + 28 }, 13.f, t.text, Align::Left, true);
        g.Text(L"Pen: click for corners, drag for curves. Click the first point to close a Region.", { b.l + 12, b.t + 30, b.r - 12, b.b - 8 },
               12.f, t.muted, Align::Left, false, false, true);
    });
    return ok ? 0 : 1;
}

// --thumbnail <file> <png> [w h]
int WriteThumbnail(const std::wstring& file, const std::wstring& png, int w, int h, const std::string& layout = "") {
    FZ_TRACE();
    if (!app().Load(file)) return 2;
    MainWindow win;   // only for the canvas drawing code; no window is shown
    app().canvas = &win.canvas;
    if (Node* ui = layout.empty() ? nullptr : layouts::Current(app().doc, nullptr))
        for (const auto& e : layouts::Of(ui)) if (e.name == layout) layouts::Switch(app().doc, ui, e.id);
    // (for checking: FZ_ACT = fight / everything / quiet, FZ_AT = ms, what Preview shows at that moment)
    wchar_t v[32];
    if (GetEnvironmentVariableW(L"FZ_ACT", v, 32)) happening::Set(happening::Of(Narrow(v)));
    if (GetEnvironmentVariableW(L"FZ_AT", v, 32)) { const double at = _wtof(v); win.canvas.previewTime = [at](double& ms) { ms = at; return true; }; }
    return presets::WriteThumbnail(png, w, h) ? 0 : 1;
}

// One complete UI from its plan; thumbnail.png (960 x 540, Preview mode) beside it, the log in Support Files\Logs.
int MakeUi(const std::wstring& plan, const std::wstring& out) {
    FZ_TRACE();
    std::string log;
    int rc;
    {
        MainWindow win;
        if (!win.Create(SW_HIDE)) return 2;
        rc = uimaker::Make(win, plan, out, log);
        app().hist.MarkSaved();
        app().onRefresh = nullptr;
        app().onTitle = nullptr;
        app().onEndEdits = nullptr;
        app().playMs = nullptr;
        app().mainWnd = nullptr;
        app().canvas = nullptr;
        DestroyWindow(win.hwnd());
    }
    if (rc < 2 && WriteThumbnail(out, paths::Join(paths::Parent(out), L"thumbnail.png"), 960, 540) != 0) rc = 2;
    paths::EnsureDir(paths::Support(L"Logs\\UI maker"));
    paths::WriteFileAtomic(paths::Support(L"Logs\\UI maker\\" + paths::FileName(paths::Parent(out)) + L".log"), log);
    return rc;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int nCmdShow) {
    FZ_TRACE();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;
    SetUnhandledExceptionFilter(CrashGuard);
    // Windows hides crashes inside timer callbacks by default; let them reach the crash guard.
    {
        BOOL suppress = FALSE;
        SetUserObjectInformationW(GetCurrentProcess(), 7 /* UOI_TIMERPROC_EXCEPTION_SUPPRESSION */, &suppress, sizeof suppress);
    }
    paths::Init();
    defaults::Restore();           // puts back any missing Support file from the copies built into the program
    settings::Load();
    if (!gfx::Init()) {
        MessageBoxW(nullptr, L"Direct2D could not start, so the Designer can't draw. Please update Windows or your graphics driver.",
                    L"Formalize Designer", MB_ICONERROR);
        return 1;
    }
    App theApp;
    theApp.opt.Load();
    SetCustomAccent(Color::Hex(settings::Str("customAccent", "#3A86D9"), Color::Rgb(0x3A86D9)));
    SetTheme(theApp.opt.theme);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> args;
    for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
    LocalFree(argv);

    int rc = -1;
    if (!args.empty() && args[0] == L"--icons" && args.size() >= 2) rc = WriteIconSheet(args[1]);
    else if (!args.empty() && args[0] == L"--make-ico" && args.size() >= 2)
        rc = imageout::SvgToIco(args.size() >= 3 ? Narrow(args[2]) : "designer_app", args[1]) ? 0 : 1;
    else if (!args.empty() && args[0] == L"--thumbnail" && args.size() >= 3)
        rc = WriteThumbnail(args[1], args[2], args.size() >= 5 ? _wtoi(args[3].c_str()) : 960, args.size() >= 5 ? _wtoi(args[4].c_str()) : 540,
                            args.size() >= 6 ? Narrow(args[5]) : "");   // the layout to show
    else if (!args.empty() && args[0] == L"--export" && args.size() >= 3) {
        if (std::find(args.begin(), args.end(), L"--diagnostics") != args.end()) exporter::SetDiagnostics(true);
        // --profile: every traced function of the export logs its time (as Options -> Profiling does)
        if (std::find(args.begin(), args.end(), L"--profile") != args.end()) trace::SetProfiling(true);
        rc = exporter::Silent(args[1], args[2], args.size() >= 4 && args[3] != L"--diagnostics" && args[3] != L"--profile" ? args[3] : L"");
    }
    // --export-live <project.fpf> <folder> <name>: the export behind the live preview (Lua/LiveGame.cpp).
    else if (args.size() >= 4 && args[0] == L"--export-live") {
        exporter::SetPrivate(true);
        rc = exporter::Silent(args[1], args[2], args[3]);
    }
    // --live-check <project.fpf> <folder>: the live preview of a design: pictures and report.txt.
    else if (args.size() >= 3 && args[0] == L"--live-check") {
        std::string out, text, err;
        Json j;
        Document doc;
        rc = paths::ReadFile(args[1], text) && Json::Parse(text, j) && doc.FromJson(j, err) && selftest::kit::LiveCheck(doc, args[2], out) ? 0 : 1;
        paths::EnsureDir(args[2]);
        paths::WriteFileAtomic(paths::Join(args[2], L"report.txt"), out);
    }
    // --make-presets <Elements folder>: the built-in preset generator; report in Support Files\Logs\preset_gen.log.
    else if (!args.empty() && args[0] == L"--make-presets" && args.size() >= 2) {
        std::string out;
        std::vector<presetgen::UiPlan> uis;
        rc = presetgen::Run(args[1], out, &uis, args.size() >= 3 ? args[2] : L"");
        // Each complete UI is built from its plan with the Designer's tools. With a plans folder given only the
        // plans are written, for --make-ui (several can then be built side by side).
        if (args.size() < 3) for (const presetgen::UiPlan& ui : uis) if (MakeUi(ui.plan, ui.out) != 0 && rc == 0) rc = 1;
    }
    // --make-ui <plan.fpf> <design.fpf>: one complete UI, built with the Designer's tools (Ui/UiMaker.h);
    // its thumbnail.png and make.log go beside it.
    else if (!args.empty() && args[0] == L"--make-ui" && args.size() >= 3) {
        rc = MakeUi(args[1], args[2]);
    }
    // --test-addon <addon folder> [Export.lua]: the addon tester; report in Support Files\Logs\addon_test.log.
    else if (!args.empty() && args[0] == L"--test-addon" && args.size() >= 2) {
        std::string out;
        rc = addontest::Run(args[1], args.size() >= 3 ? args[2] : L"", out);
    }
    // --make-policy [<out file>]: the upload policy generator; report in Support Files\Logs\policy_gen.log.
    // --addon-policy <out file>: the addon's Policy.lua from the shared upload policy.
    else if (!args.empty() && args[0] == L"--addon-policy" && args.size() >= 2) {
        std::string pol;
        const std::string luaPol = paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), pol) ? upload::AddonPolicyLua(pol) : "";
        rc = !luaPol.empty() && paths::WriteFileAtomic(args[1], luaPol) ? 0 : 1;
    }
    else if (!args.empty() && args[0] == L"--make-policy") {
        std::string out;
        rc = upload::MakePolicy(args.size() >= 2 ? args[1] : paths::Support(L"Data\\upload_policy.json"), out);
        paths::EnsureDir(paths::Support(L"Logs"));
        paths::WriteFileAtomic(paths::Support(L"Logs\\policy_gen.log"), out);
    }
    // --make-prints <presets folder> <file>: what the store knows Formalize's presets by (Data/PresetCopies.h).
    else if (args.size() >= 3 && args[0] == L"--make-prints") rc = copies::MakePrints(args[1], args[2]) > 0 ? 0 : 1;
    // --fx-check <folder> [kind]: every Effect as the game will show it, next to the Preview (pictures and report.txt).
    else if (args.size() >= 2 && args[0] == L"--fx-check") {
        std::string out;
        rc = (args.size() > 2 && args[2] == L"moved" ? selftest::kit::FxMoveCheck(args[1], out) : selftest::kit::FxGameCheck(args[1], args.size() > 2 ? Narrow(args[2]) : "", out)) ? 0 : 1;
        paths::WriteFileAtomic(paths::Join(args[1], L"report.txt"), out);
    }
    // --card-check <file>: every Effect by the graphics card, next to the processor's.
    else if (args.size() >= 2 && args[0] == L"--card-check") {
        std::string out;
        rc = selftest::kit::FxCardCheck(out) ? 0 : 1;
        paths::WriteFileAtomic(args[1], out);
    }
    // --upload <command> ...: the upload checks and release signing; report in Support Files\Logs\upload.log.
    else if (!args.empty() && args[0] == L"--upload") {
        std::vector<std::string> a;
        for (size_t i = 1; i < args.size(); ++i) a.push_back(Narrow(args[i]));
        std::string out;
        rc = upload::RunUploadCli(a, out);
        paths::EnsureDir(paths::Support(L"Logs"));
        paths::WriteFileAtomic(paths::Support(L"Logs\\upload.log"), out);
    }
    // --store-batch <issues.json> <store> <admin> <outcomes.json> [policy.json]: the store's gate,
    // run by GitHub Actions (Store/Batch.h); the policy defaults to the shipped one.
    // --store-refresh <store> <admin> [entries]: the scheduled policy refresh and store sweep (Store/Refresh.h).
    else if (!args.empty() && args[0] == L"--store-refresh") {
        std::vector<std::string> a;
        for (size_t i = 1; i < args.size(); ++i) a.push_back(Narrow(args[i]));
        std::string out;
        rc = store::RunRefreshCli(a, out);
        std::fwrite(out.data(), 1, out.size(), stdout);
        paths::EnsureDir(paths::Support(L"Logs"));
        paths::WriteFileAtomic(paths::Support(L"Logs\\store_refresh.log"), out);
    }
    // --make-update <program folder> <store repository folder>: the files the update button fetches (Store/Update.h).
    else if (args.size() >= 3 && args[0] == L"--make-update") {
        std::string out;
        rc = update::Make(args[1], args[2], out) ? 0 : 1;
        paths::EnsureDir(paths::Support(L"Logs"));
        paths::WriteFileAtomic(paths::Support(L"Logs\\make_update.log"), out);
    }
    // --update <process id> [project]: the "Updating" window. --update-picture <png> <parts> [failed]: how it looks.
    else if (args.size() >= 2 && args[0] == L"--update") rc = update::RunWindow(std::wcstoul(args[1].c_str(), nullptr, 10), args.size() >= 3 ? args[2] : L"");
    else if (args.size() >= 3 && args[0] == L"--update-picture") rc = update::Picture(args[1], std::clamp(_wtoi(args[2].c_str()), 1, 3), args.size() >= 4);
    else if (!args.empty() && args[0] == L"--store-batch") {
        std::vector<std::string> a;
        for (size_t i = 1; i < args.size(); ++i) a.push_back(Narrow(args[i]));
        if (a.size() == 4) a.push_back(Narrow(paths::Support(L"Data\\upload_policy.json")));
        std::string out;
        rc = store::RunBatchCli(a, out);
        std::fwrite(out.data(), 1, out.size(), stdout);
        paths::EnsureDir(paths::Support(L"Logs"));
        paths::WriteFileAtomic(paths::Support(L"Logs\\store_batch.log"), out);
    }
    if (rc >= 0) {
        gfx::Shutdown();
        CoUninitialize();
        return rc;
    }

    MainWindow win;
    if (!win.Create(nCmdShow)) { report::Error("The main window could not be created."); return 1; }
    plugins::LoadAll();
    update::CleanUp();
    if (args.empty() || args[0].rfind(L"--", 0) != 0 || args[0] == L"--updated") update::LookLater(win.hwnd());
    store::IdentityOnStart();   // User state: the Designer ID, once, in the background (Part 6)

    // --screenshot <png>: opens the Designer, captures its window after it has drawn, and exits (for checking).
    if (!args.empty() && args[0] == L"--screenshot" && args.size() >= 2) {
        if (args.size() >= 3) theApp.Load(args[2]);
        static std::wstring shotPath = args[1];
        SetTimer(win.hwnd(), 77, 1500, [](HWND h, UINT, UINT_PTR, DWORD) {
            KillTimer(h, 77);
            selftest::CaptureWindow(h, shotPath);
            app().hist.MarkSaved();
            DestroyWindow(h);
        });
    }
    // --crash-test <project.fpf>: loads it, then crashes on purpose, to check the crash guard
    // (recovery copy, report, restart with --recover). Never used otherwise.
    if (!args.empty() && args[0] == L"--crash-test" && args.size() >= 2) {
        theApp.Load(args[1]);
        theApp.Changed("Unsaved change");
        SetTimer(win.hwnd(), 76, 800, [](HWND, UINT, UINT_PTR, DWORD) {
            volatile int* nothing = nullptr;
            *nothing = 1;
        });
    }
    // --bench <project.fpf> <folder> [frames]: what one design costs to show, in Preview and in Live (SelfTestBench.cpp).
    if (args.size() >= 3 && args[0] == L"--bench") {
        static std::vector<std::wstring> job = args;
        static MainWindow* on = &win;
        SetTimer(win.hwnd(), 74, 700, [](HWND h, UINT, UINT_PTR, DWORD) {
            KillTimer(h, 74);
            selftest::Bench(*on, job[1], job[2], job.size() >= 4 ? _wtoi(job[3].c_str()) : 100);
            app().hist.MarkSaved();
            DestroyWindow(h);
        });
    }
    // --selftest <folder> [project.fpf]: scripted check of the running Designer.
    if (!args.empty() && args[0] == L"--selftest" && args.size() >= 2) {
        if (args.size() >= 3) theApp.Load(args[2]);
        selftest::Start(win, args[1]);
    }
    bool recover = !args.empty() && args[0] == L"--recover";
    if (recover && paths::Exists(RecoveryPath())) {
        if (dialogs::Confirm(win.hwnd(), L"Formalize Designer", L"The Designer closed unexpectedly. A report was saved.\n\nRestore the work you had open?")) {
            theApp.Load(RecoveryPath());
            std::string was;
            paths::ReadFile(paths::Support(L"Cache\\recovery.txt"), was);
            theApp.filePath = Widen(was);   // back to its own file (empty: it was never saved)
            theApp.Changed("Restored");
        }
        DeleteFileW(RecoveryPath().c_str());
        DeleteFileW(paths::Support(L"Cache\\recovery.txt").c_str());
    } else if (!args.empty() && (args[0] == L"--updated" || args[0] == L"--not-updated")) {   // back from the Updating window
        if (args.size() >= 2) theApp.Load(args[1]);
        if (args[0] == L"--updated") theApp.SetStatus(L"Formalize is up to date. What changed is in the Store under Home.");
    } else if (!args.empty() && args[0].rfind(L"--", 0) != 0) {
        theApp.Load(args[0]);
    }

    int code = win.Run();
    live::Stop();
    plugins::UnloadAll();
    settings::Save();
    gfx::Shutdown();
    CoUninitialize();
    // Everything is saved and stopped. A normal end unloads Windows' text input parts, which sometimes never
    // finishes (a Designer without a window kept running, and an update couldn't replace it).
    fflush(nullptr);
    TerminateProcess(GetCurrentProcess(), (UINT)code);
    return code;
}
