// The program's own options as rows.
#include "Ui/Rows/Rows.h"
#include "Core/Shortcuts.h"

namespace fz {

double PropertiesPanel::DrawOption(Gfx& g, const PropRow& row, double y, const Rect& a) {
    FZ_TRACE();
    const Theme& t = T();
    Options& o = app().opt;
    Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string k = row.key;
    auto save = [] { app().opt.Save(); app().Refresh(); };
    switch (row.kind) {
    case RowKind::Heading:
        g.Line({ r.l, y + 8 }, { r.r, y + 8 }, t.border);
        ui.Heading(g, { r.l, y + 12, r.r, y + 32 }, row.label);
        return 32;
    case RowKind::Check: {
        bool v = k == "opt.snap" ? o.snapOn : k == "opt.link" ? o.snapLink : k == "opt.solo" ? o.solo : k == "opt.guides" ? o.guides : k == "opt.fitPage" ? o.fitPage : k == "opt.help" ? o.help : o.profiling;
        ui.Checkbox(g, r, row.label, v, [k, save](bool nv) {
            Options& op = app().opt;
            if (k == "opt.snap") op.snapOn = nv; else if (k == "opt.link") op.snapLink = nv; else if (k == "opt.solo") op.solo = nv; else if (k == "opt.guides") op.guides = nv; else if (k == "opt.fitPage") op.fitPage = nv;
            else if (k == "opt.help") { op.help = nv; tooltip::SetEnabled(nv); } else { op.profiling = nv; trace::SetProfiling(nv); }
            save();
        }, row.tip);
        return 28;
    }
    case RowKind::Number: {
        Spec s = ParseNum(row.spec);
        double v = k == "opt.snapW" ? o.snapW : k == "opt.snapH" ? o.snapH : o.snapTolerance;
        bool disabled = k == "opt.snapH" && o.snapLink;
        Rect sr{ r.l, y, r.r, y + 32 };
        ui.Slider(g, sr, row.label + std::wstring(disabled ? L" (linked)" : L""), disabled ? o.snapW : v, s.lo, s.hi, s.step, s.unit,
                  [k, save](double nv, bool fin) {
                      Options& op = app().opt;
                      if (k == "opt.snapW") op.snapW = (int)nv; else if (k == "opt.snapH") op.snapH = (int)nv; else op.snapTolerance = (int)nv;
                      if (fin) save(); else app().Refresh();
                  }, row.tip);
        return 36;
    }
    case RowKind::Special: break;
    default: return 0;
    }
    std::string spec = row.spec;
    if (spec == "theme") {
        std::wstring cur;
        for (auto& th : Themes()) if (th.id == o.theme) cur = Widen(th.label);
        ui.Dropdown(g, r, row.label, cur, [this, save](const Rect& s) {
            std::vector<MenuItem> items;
            for (auto& th : Themes()) { MenuItem m; m.label = Widen(th.label); m.value = th.id; m.checked = th.id == app().opt.theme; items.push_back(m); }
            std::string pick;
            if (ShowMenu(hwnd(), s, items, pick, s.W())) { app().opt.theme = pick; SetTheme(pick); save(); }
        }, row.tip);
        return 30;
    }
    if (spec == "accent") {
        Color c = Color::Hex(settings::Str("customAccent", "#3A86D9"), Color::Rgb(0x3A86D9));
        ui.ColorField(g, r, row.label, c, [save](Color nc) {
            settings::Set("customAccent", nc.ToHex());
            SetCustomAccent(nc);
            if (app().opt.theme == "custom") SetTheme("custom");
            save();
        });
        return 30;
    }
    if (spec == "plugins") {
        double used = 0;
        auto& list = plugins::List();
        if (list.empty()) {
            g.Text(L"No plugins found in Plugins\\Designer (.fdpi).", { r.l, y, r.r, y + 22 }, 12.f, t.muted);
            used = 26;
        }
        for (auto& p : list) {
            Rect cr{ r.l, y + used, r.r, y + used + 26 };
            std::wstring label = p.name + (p.error.empty() ? L"" : L"  (" + p.error + L")");
            std::wstring file = p.file;
            ui.Checkbox(g, cr, label, p.enabled, [file](bool v) { plugins::SetEnabled(file, v); app().Refresh(); },
                        p.error.empty() ? p.description : p.error);
            used += 28;
        }
        Rect ob{ r.l, y + used, r.r, y + used + 26 };
        ui.Button(g, ob, L"Open the plugin folder", [] {
            std::wstring dir = paths::Plugins(L"Designer");
            paths::EnsureDir(dir);
            ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        });
        return used + 30;
    }
    if (spec == "keys") {
        double at = y;
        for (auto& c : shortcuts::All()) {
            const std::string id = c.id, key = shortcuts::Key(id);
            const bool waits = keyFor_ == id;
            g.Text(c.label, { r.l, at, r.r - 126, at + 26 }, 12.5f, t.text);
            ui.Button(g, { r.r - 120, at + 1, r.r, at + 25 }, waits ? L"Press a key\u2026" : key.empty() ? L"None" : Widen(key), [this, id] {
                keyFor_ = keyFor_ == id ? "" : id;
                SetFocus(hwnd());
                Invalidate();
            }, waits, true, row.tip);
            at += 28;
        }
        ui.Button(g, { r.l, at + 2, r.r, at + 28 }, L"Back to the usual keys", [this] { keyFor_.clear(); shortcuts::Reset(); app().Refresh(); });
        return at + 34 - y;
    }
    if (spec == "assoc") {
        bool on = fileassoc::IsRegistered();
        ui.Button(g, r, on ? L"Remove file icons" : L"Use Formalize file icons", [on] {
            bool ok = on ? fileassoc::Unregister() : fileassoc::Register();
            dialogs::Info(app().mainWnd, L"File icons", ok ? (on ? L"Formalize files are no longer linked to this Designer." : L"Formalize files now open with this Designer and show its icons.")
                                                       : L"Windows refused the change. Nothing was changed.");
            app().Refresh();
        }, false, true, row.tip);
        return 30;
    }
    if (spec == "reports") {
        ui.Button(g, r, L"Open the report log", [] {
            std::wstring p = paths::Support(L"Logs\\reports.log");
            if (!paths::Exists(p)) paths::WriteIfMissing(p, "");
            ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }, false, true, row.tip);
        return 30;
    }
    return 0;
}

} // namespace fz
