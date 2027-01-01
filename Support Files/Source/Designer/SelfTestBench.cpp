// What a design costs to show (--bench <project.fpf> <folder> [frames]; Build/bench.sh does it for every preset).
// Every design is shown in a window of the same size at the same moments of its first ten seconds, three times over,
// as fast as it goes: in Preview, and in Live, where the addon goes on by one step for every picture. Written as
// <folder>\<name>.json, with pictures of fixed moments beside it to compare one build with another.
#include "SelfTest.h"
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Lua/LiveGame.h"
#include "Tools/Modes.h"
#include "Ui/CanvasPanel.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <dwmapi.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <thread>

namespace fz::selftest {

using namespace kit;

namespace {

constexpr int kRuns = 3, kWarm = 8;
constexpr double kLength = 10000;   // ms of the design's time

double Now() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000 / (double)f.QuadPart;
}

double PrivateMb() {
    FZ_TRACE();
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    using Get = BOOL(WINAPI*)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    const Get get = (Get)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo");
    return get && get(GetCurrentProcess(), (PPROCESS_MEMORY_COUNTERS)&m, sizeof m) ? (double)m.PrivateUsage / 1048576 : 0;
}

double VideoMb() {
    FZ_TRACE();
    static IDXGIAdapter3* a3 = [] {
        IDXGIAdapter3* out = nullptr;
        IDXGIFactory1* f = nullptr;
        IDXGIAdapter1* a = nullptr;
        using Make = HRESULT(WINAPI*)(REFIID, void**);
        const HMODULE m = LoadLibraryW(L"dxgi.dll");
        const Make make = m ? (Make)(void*)GetProcAddress(m, "CreateDXGIFactory1") : nullptr;
        if (make && SUCCEEDED(make(__uuidof(IDXGIFactory1), (void**)&f)) && SUCCEEDED(f->EnumAdapters1(0, &a))) a->QueryInterface(__uuidof(IDXGIAdapter3), (void**)&out);
        if (a) a->Release();
        if (f) f->Release();
        return out;
    }();
    DXGI_QUERY_VIDEO_MEMORY_INFO i{};
    return a3 && SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &i)) ? (double)i.CurrentUsage / 1048576 : 0;
}

// FZ_PROFILE=<file>: where the time goes. A second thread looks every millisecond where this one is and writes the
// chain of traced functions, innermost first; Build/Lua/profile.lua makes shares of it.
class Profile {
public:
    Profile() {
        wchar_t path[1024] = {};
        if (!GetEnvironmentVariableW(L"FZ_PROFILE", path, 1024)) return;
        file_ = path;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &who_, 0, FALSE, DUPLICATE_SAME_ACCESS);
        out_.reserve(1 << 26);
        thread_ = std::thread([this] { while (!stop_) { if (on) Look(); Sleep(1); } });
    }
    ~Profile() {
        if (!who_) return;
        stop_ = true;
        thread_.join();
        CloseHandle(who_);
        paths::WriteFileAtomic(file_, out_);
    }
    std::atomic<bool> on{ false };
private:
    void Look() {
        const TraceFrame* at[96];
        TraceFrame copy[96];
        size_t n = 0;
        if (SuspendThread(who_) == (DWORD)-1) return;
        CONTEXT c{};   // (asking for it waits until the thread really stands still; nothing here may take a lock)
        c.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(who_, &c)) {
            n = std::min<size_t>(trail_->size(), 96);
            for (size_t k = 0; k < n; ++k) copy[k] = (*trail_)[trail_->size() - n + k];
        }
        ResumeThread(who_);
        for (size_t k = n; k-- > 0;) {
            at[k] = &copy[k];
            const char* file = std::max(std::strrchr(at[k]->file, '/'), std::strrchr(at[k]->file, '\\'));
            out_ += std::string(file ? file + 1 : at[k]->file) + ":" + at[k]->fn + " ";
        }
        HMODULE in = nullptr;   // (and whose code it was in: the driver's, Direct2D's, ours)
        wchar_t name[MAX_PATH] = {};
        if (c.Rip && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)c.Rip, &in) && GetModuleFileNameW(in, name, MAX_PATH))
            out_ += "in:" + Narrow(paths::FileName(name));
        out_ += "\n";
    }
    HANDLE who_ = nullptr;
    const std::vector<TraceFrame>* trail_ = trace::Mine();
    std::thread thread_;
    std::atomic<bool> stop_{ false };
    std::wstring file_;
    std::string out_;
};

struct Runs {
    std::vector<double> average, worst;
    double memory = 0, video = 0;
    void Add(const std::vector<double>& ms) {
        double sum = 0;
        for (double v : ms) sum += v;
        average.push_back(sum / std::max<size_t>(1, ms.size()));
        worst.push_back(ms.empty() ? 0 : *std::max_element(ms.begin(), ms.end()));
    }
    static double Middle(std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? 0 : v[v.size() / 2]; }
    Json ToJson() const {
        const auto r = [](double v) { return std::round(v * 100) / 100; };
        Json j = Json::Object();
        j.Set("average_ms", r(Middle(average)));
        j.Set("worst_ms", r(Middle(worst)));
        j.Set("spread_ms", r(average.empty() ? 0 : *std::max_element(average.begin(), average.end()) - *std::min_element(average.begin(), average.end())));
        j.Set("memory_mb", r(memory));
        j.Set("video_mb", r(video));
        return j;
    }
};

} // namespace

void Bench(MainWindow& win, const std::wstring& project, const std::wstring& folder, int frames) {
    FZ_TRACE();
    S.win = &win;
    S.folder = folder;
    DisableProcessWindowsGhosting();   // (busy for seconds: Windows would show a stand-in, and nothing here be painted)
    paths::EnsureDir(folder);
    CanvasPanel& c = win.canvas;
    const std::wstring name = paths::FileName(paths::Parent(project));
    SetWindowPos(win.hwnd(), HWND_TOP, 0, 0, 1600, 900, SWP_NOACTIVATE);
    SelfTestAccess::Unpaced(c);
    const double was = PrivateMb();
    Profile profile;
    Json out = Json::Object();
    out.Set("name", Narrow(name));
    out.Set("frames", frames);
    if (!app().Load(project)) { out.Set("error", "could not be opened"); paths::WriteFileAtomic(paths::Join(folder, name + L".json"), out.Dump(true)); return; }
    out.Set("items", CountNodes());
    app().SelectNone();
    double at = 0;
    c.previewTime = [&at](double& ms) { ms = at; return true; };
    const auto paint = [&] { const double t = Now(); RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); return Now() - t; };
    const auto shot = [&](const wchar_t* mode, int k) { paint(); GdiFlush(); DwmFlush(); CaptureWindow(c.hwnd(), paths::Join(folder, name + L" " + mode + L" " + std::to_wstring(k) + L".png")); };
    {
        app().EnterMode(modes::Mode::Preview);
        c.ResetView();
        Runs r;
        at = 0;
        out.Set("preview_first_ms", std::round(paint() * 100) / 100);
        for (int k = 0; k < kWarm; ++k) { at = k * kLength / kWarm; paint(); }
        profile.on = !GetEnvironmentVariableW(L"FZ_PROFILE_LIVE", nullptr, 0);   // (or only Live's drawing)
        for (int run = 0; run < kRuns; ++run) {
            std::vector<double> ms;
            for (int k = 0; k < frames; ++k) { at = k * kLength / frames; ms.push_back(paint()); }
            r.Add(ms);
            r.memory = std::max(r.memory, PrivateMb() - was);
            r.video = std::max(r.video, VideoMb());
        }
        profile.on = false;
        out.Set("preview", r.ToJson());
        for (int k = 0; k < 4; ++k) { at = 700 + k * 2350; shot(L"preview", k + 1); }
    }
    {
        at = 0;
        live::SetManual(true);
        c.SetLive(true);
        const double t0 = Now();
        unsigned seen = 0;
        const auto step = [&] {
            const auto before = live::Latest();
            live::Step();
            while (live::Latest() == before && live::Now() != live::State::Failed && Now() - t0 < 100000) Sleep(0);
            seen = live::Count();
        };
        step();
        const bool ran = live::Now() == live::State::Running;
        out.Set("live_start_ms", std::round(Now() - t0));
        if (ran) {
            Runs draw, game;
            for (int k = 0; k < 40 + kWarm; ++k) { step(); paint(); }
            for (int run = 0; run < kRuns; ++run) {
                std::vector<double> d, l;
                for (int k = 0; k < frames; ++k) {
                    step();
                    if (const auto s = live::Latest()) l.push_back(s->ms);
                    profile.on = GetEnvironmentVariableW(L"FZ_PROFILE_LIVE", nullptr, 0) > 0;
                    d.push_back(paint());
                    profile.on = false;
                }
                draw.Add(d);
                game.Add(l);
                draw.memory = std::max(draw.memory, PrivateMb() - was);
                draw.video = std::max(draw.video, VideoMb());
                shot(L"live", run + 1);
            }
            if (const auto s = live::Latest()) out.Set("live_things", (int)s->items.size());
            out.Set("live", draw.ToJson());
            out.Set("live_addon", game.ToJson());
        } else out.Set("live_error", Narrow(live::Say()));
        if (!live::Errors().empty()) out.Set("live_errors", live::Errors());
        c.SetLive(false);
        live::SetManual(false);
    }
    c.previewTime = nullptr;
    paths::WriteFileAtomic(paths::Join(folder, name + L".json"), out.Dump(true));
}

} // namespace fz::selftest
