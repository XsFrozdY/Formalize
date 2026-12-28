// Self-test (--selftest, and by itself --live-check <project.fpf> <folder>): the live preview (checklist 1.15,
// Lua/LiveGame.h) runs the real addon on a design; and the UI builder from uploads (1.12, Store/UiBuilder.h).
#include "SelfTestKit.h"
#include "Tools/Modes.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Lua/LiveGame.h"
#include "Render/Gfx.h"
#include "Render/ImageOut.h"
#include "Store/Meta.h"
#include "Store/UiBuilder.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/StorePanel.h"
#include <algorithm>
#include <filesystem>
#include <map>

namespace fz::selftest::kit {

namespace {

bool Wait(const std::function<bool()>& done, int ms) {
    for (const ULONGLONG t0 = GetTickCount64(); !done(); Sleep(15)) if (GetTickCount64() - t0 > (ULONGLONG)ms) return false;
    return true;
}

bool Picture(const std::wstring& png, int w, int h) {
    return imageout::SavePng(png, w, h, [&](ID2D1RenderTarget* rt) {
        Gfx g(rt);
        g.FillRect({ 0, 0, (double)w, (double)h }, Color::Rgb(0x20262E));
        live::Draw(g, 1, true);
    });
}

} // namespace

bool LiveCheck(const Document& doc, const std::wstring& folder, std::string& report) {
    FZ_TRACE();
    paths::EnsureDir(folder);
    const ULONGLONG t0 = GetTickCount64();
    live::Start(doc);
    const bool ran = Wait([] { return live::Now() == live::State::Running || live::Now() == live::State::Failed; }, 60000) && live::Now() == live::State::Running;
    report += "started after " + std::to_string(GetTickCount64() - t0) + " ms: " + Narrow(live::Say()) + "\n";
    if (!ran) { live::Stop(); return false; }
    // ten seconds of the fight: what moves, and when
    bool combat = false, cast = false;
    double low = 1, high = 0;
    std::map<std::string, std::pair<float, float>> reach;   // each clipped picture: its narrowest and widest visible part
    std::map<std::string, std::vector<std::string>> said;   // texts by place
    size_t most = 0;
    const unsigned from = live::Count();
    // when to take a picture; FZ_LIVE_SHOTS=ms,ms,... picks others (the second round begins at 40000)
    std::vector<ULONGLONG> shots = { 1500, 5000, 9500 };
    if (const char* own = std::getenv("FZ_LIVE_SHOTS")) { shots.clear(); for (const std::string& s : Split(own, ',')) shots.push_back((ULONGLONG)std::atoi(s.c_str())); }
    const ULONGLONG length = std::max<ULONGLONG>(10000, shots.empty() ? 0 : shots.back() + 1500);
    size_t shot = 0;
    const ULONGLONG t1 = GetTickCount64();
    while (GetTickCount64() - t1 < length) {
        const auto s = live::Latest();
        if (live::Now() != live::State::Running || !s) break;
        combat |= s->combat; cast |= s->casting;
        low = std::min(low, s->health); high = std::max(high, s->health);
        most = std::max(most, s->items.size());
        for (const live::Item& i : s->items) {
            const std::string at = std::to_string((int)i.l) + "," + std::to_string((int)i.t);
            if (i.kind == live::Item::Picture && (i.cl > 0 || i.ct > 0)) {
                const float w = (std::min(i.cr, i.l + i.w) - std::max(i.cl, i.l)) + (std::min(i.cb, i.t + i.h) - std::max(i.ct, i.t));
                auto r = reach.emplace(i.what + at, std::make_pair(w, w)).first;
                r->second = { std::min(r->second.first, w), std::max(r->second.second, w) };
            } else if (i.kind == live::Item::Text) { auto& v = said[at]; if (v.size() < 9 && std::find(v.begin(), v.end(), i.what) == v.end()) v.push_back(i.what); }
        }
        const ULONGLONG at = GetTickCount64() - t1;
        if (shot < shots.size() && at > shots[shot]) { ++shot; Picture(paths::Join(folder, L"live_" + std::to_wstring(shot) + L".png"), doc.screen.width, doc.screen.height); }
        Sleep(40);
    }
    const double fps = (live::Count() - from) / std::max(0.1, (GetTickCount64() - t1) / 1000.0);
    int bars = 0, texts = 0;
    for (auto& r : reach) bars += r.second.second - r.second.first > 1 ? 1 : 0;
    for (auto& v : said) texts += v.second.size() > 1 ? 1 : 0;
    const std::string errors = live::Errors();
    report += std::to_string(most) + " things on the screen, " + FormatNumber(fps, 1) + " pictures a second, " + std::to_string(bars) + " bar pieces moved, " + std::to_string(texts) +
              " texts changed, combat " + (combat ? "yes" : "no") + ", cast " + (cast ? "yes" : "no") + ", health " + FormatNumber(low * 100, 0) + " to " + FormatNumber(high * 100, 0) + " %\n";
    if (!errors.empty()) report += "ERRORS\n" + errors + "\n";
    live::Stop();
    return combat && cast && low < 0.85 && high > 0.9 && most > 3 && fps > 4 && errors.empty();
}

void AddLiveSteps() {
    FZ_TRACE();
    // The header's own button, on a small design: a health bar, a cast bar and texts.
    S.steps.push_back([] {
        App& a = app();
        const std::string kept = a.doc.ToJson().Dump();
        Document d;
        std::string err, text;
        Json j;
        bool read = false;
        std::error_code ec;
        for (auto& f : std::filesystem::directory_iterator(paths::Support(L"Presets\\Elements\\1 Frames\\1 Unit Frames"), ec))
            if (!read && f.path().filename().wstring().find(L"Player Frame") != std::wstring::npos) read = paths::ReadFile(f.path().wstring(), text) && Json::Parse(text, j) && d.FromJson(j, err);
        std::string report;
        const bool good = read && LiveCheck(d, paths::Join(S.folder, L"live"), report);
        Check(good, "Live: the addon plays a Player Frame of the Element menu in the Designer: a fight, casts, falling health, no errors", report + err);
        // the button starts it, an edit exports again, a tool ends it
        CanvasPanel& c = S.win->canvas;
        c.SetLive(true);
        const bool on = live::On() && !a.opt.codeMode;
        a.SetTool(ToolId::Draw);
        const bool refused = a.tool == ToolId::Select && live::On();
        a.EnterMode(modes::Mode::Edit);
        RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        const bool off = refused && !live::On() && a.opt.codeMode;
        a.SetTool(ToolId::Select);
        bool button = false;
        for (auto& h : c.ui.Hits()) button |= h.id == "mode:live";
        Check(on && off && button, "Live: a button beside Edit and Preview; tools that edit are refused in it, Edit ends it", std::string(on ? "" : "not on; ") + (off ? "" : "not off again; ") + (button ? "" : "no button"));
        if (Json::Parse(kept, j)) a.doc.FromJson(j, err);
        a.hist.Reset();
        a.Refresh();
    });
    // The UI builder: its list is the store's, only the store's parts are offered, and only a full list makes a UI.
    S.steps.push_back([] {
        namespace b = store::builder;
        std::error_code ec;
        const std::wstring file = paths::Support(L"Settings\\store_builder.json");
        std::string kept;
        const bool had = paths::ReadFile(file, kept);
        b::Clear("");
        const size_t all = b::Slots().size();   // with the shipped rules
        Json r;
        std::string err;
        rules::ParseRules(R"({"format":"formalize-upload-requirements-1","widgets":[{"name":"Player Frame Widget","types":["Player Frame"],"requires":[]},
            {"name":"Window Widget","types":["Bag Window","Mail"],"requires":[]}],"ui":{"requires_widgets":["Player Frame Widget"],"requires_every_type_of":"Window Widget"}})", r, err);
        rules::SetRulesForTest(&r);
        // two people's uploads, as downloads leave them
        std::map<std::string, std::string> hash;
        std::vector<store::Entry> index;
        auto upload = [&](const char* id, const char* by, std::vector<std::pair<Level, const char*>> parts) {
            Document d;
            store::Entry e;
            e.id = id; e.name = id; e.author = e.login = by; e.section = "UI";
            for (auto& p : parts) {
                Node* n = d.Create(p.first, nullptr, -1, std::string(by) + "'s " + p.second);
                n->frameType = p.second;
                Node* c = d.Create(Level::Component, p.first == Level::Window ? d.Create(Level::Widget, n, -1, "Inside") : n, -1, "Plate");
                c->shape = std::make_unique<Shape>();
                hash[n->id] = n->ToJson().Dump(false);
                e.frames.push_back({ n->id, n->name, n->frameType });
            }
            paths::EnsureDir(paths::Support(L"Downloads\\" + Widen(id)));
            paths::WriteFileAtomic(paths::Support(L"Downloads\\" + Widen(id) + L"\\design.fpf"), d.ToJson().Dump(true));
            index.push_back(e);
        };
        upload("zzB1", "alice", { { Level::Widget, "Player Frame" }, { Level::Window, "Bag Window" } });
        upload("zzB2", "bob", { { Level::Window, "Bag Window" }, { Level::Window, "Mail" } });
        StorePanel& sp = Store();
        sp.index_ = index;
        sp.Go(StorePanel::Page::Builder);
        const auto slots = b::Slots();
        const bool offers = slots.size() == 3 && b::Offers(slots[0], index).size() == 1 && b::Offers(slots[1], index).size() == 2 && b::Offers(slots[2], index).size() == 1;
        g_menuTestPick = "0"; sp.ChoosePart("widget:Player Frame Widget", {});
        g_menuTestPick = "1"; sp.ChoosePart("window:Bag Window", {});
        std::string e1, e2, e3;
        const bool early = b::Make(L"zz Builder Test", e1).empty() && e1.find("Mail") != std::string::npos && !b::Full();
        RedrawWindow(sp.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Shot("store_builder", sp.hwnd());
        g_menuTestPick = "0"; sp.ChoosePart("window:Mail", {});
        const std::wstring dir = b::Make(L"zz Builder Test", e2);
        Document made;
        std::string text;
        Json j;
        bool same = !dir.empty() && b::Full() && paths::ReadFile(paths::Join(dir, L"design.fpf"), text) && Json::Parse(text, j) && made.FromJson(j, err) && made.roots.size() == 1 && made.roots[0]->children.size() == 3;
        if (same) for (auto& n : made.roots[0]->children) same = same && hash.count(n->id) && hash[n->id] == n->ToJson().Dump(false);
        // a part that isn't in its entry any more
        b::Choose({ "window:Mail", "zzB1", "nothere1", "Old Mail", "alice" });
        const bool gone = b::Make(L"zz Builder Test", e3).empty() && e3.find("any more") != std::string::npos;
        Check(all > 40 && offers && early && same && gone, "UI Builder: a line for all a UI needs, filled from the store only; no UI before the list is full; the parts stay exactly as uploaded",
              std::to_string(all) + " lines; " + e1 + "; " + e2 + "; " + e3);
        rules::SetRulesForTest(nullptr);
        for (const wchar_t* f : { L"Downloads\\zzB1", L"Downloads\\zzB2", L"Shared\\zz Builder Test" }) std::filesystem::remove_all(paths::Support(f), ec);
        if (had) paths::WriteFileAtomic(file, kept); else std::filesystem::remove(file, ec);
        sp.index_.clear();
        sp.Go(StorePanel::Page::Generated);
    });
}

} // namespace fz::selftest::kit
