#include "Tools/Modes.h"
#include "Core/Trace.h"
#include "Lua/LiveGame.h"

namespace fz::modes {

namespace {

struct Rule { const char* id; bool in[3]; const wchar_t* why; };

const wchar_t* const kLive = L"Live runs the addon itself and can't be edited.";

const Rule kRules[] = {
    //             Edit   Preview Live
    { "navigate", { true, true,  true  }, L"" },
    { "select",   { true, true,  false }, kLive },
    { "draw",     { true, false, false }, L"Drawing needs the outlines and handles, which only Edit shows." },
    { "text",     { true, true,  false }, kLive },
    { "pathing",  { true, false, false }, L"A bar's path only shows in Edit." },
    { "stretch",  { true, false, false }, L"Stretching changes a shape's proportions, which is only done in Edit." },
    { "element",  { true, true,  false }, kLive },
    { "vfx",      { true, true,  false }, kLive },
    { "undo",     { true, true,  false }, kLive },
    { "redo",     { true, true,  false }, kLive },
    { "paste",    { true, true,  false }, kLive },
    { "delete",   { true, true,  false }, kLive },
    { "screen",   { true, true,  false }, kLive },   // the page's aspect ratio and resolution
    { "panels",   { true, true,  false }, kLive },   // Structure, Properties and the timeline
};

const Rule* Of(const std::string& id) {
    for (auto& r : kRules) if (id == r.id) return &r;
    return nullptr;
}

} // namespace

Mode Now() { return app().opt.codeMode ? Mode::Edit : live::On() ? Mode::Live : Mode::Preview; }

const wchar_t* Name(Mode m) { return m == Mode::Edit ? L"Edit" : m == Mode::Preview ? L"Preview" : L"Live"; }

const char* IdOf(ToolId t) {
    switch (t) {
    case ToolId::Navigate: return "navigate";
    case ToolId::Draw: return "draw";
    case ToolId::Text: return "text";
    case ToolId::Pathing: return "pathing";
    case ToolId::Stretch: return "stretch";
    case ToolId::Element: return "element";
    case ToolId::Vfx: return "vfx";
    default: return "select";
    }
}

bool Allowed(const std::string& id, Mode m) { const Rule* r = Of(id); return !r || r->in[(int)m]; }

bool May(const std::string& id) {
    FZ_TRACE();
    const Mode m = Now();
    if (Allowed(id, m)) return true;
    app().SetStatus(Why(id, m));
    return false;
}

std::wstring Why(const std::string& id, Mode m) {
    FZ_TRACE();
    const Rule* r = Of(id);
    if (!r || r->in[(int)m]) return L"";
    return std::wstring(r->why) + (r->in[1] && m == Mode::Live ? L" Click Edit or Preview above the canvas." : L" Click Edit above the canvas.");
}

std::wstring WorksIn(const std::string& id) {
    FZ_TRACE();
    std::wstring s;
    for (int m = 0; m < 3; ++m) if (Allowed(id, (Mode)m)) s += (s.empty() ? L"" : m == 2 ? L" and " : Allowed(id, Mode::Live) ? L", " : L" and ") + std::wstring(Name((Mode)m));
    return L"Works in " + s + L".";
}

std::wstring Letters(const std::string& id) {
    FZ_TRACE();
    std::wstring s;
    for (int m = 0; m < 3; ++m) if (Allowed(id, (Mode)m)) { if (!s.empty()) s += L' '; s += Name((Mode)m)[0]; }
    return s;
}

} // namespace fz::modes
