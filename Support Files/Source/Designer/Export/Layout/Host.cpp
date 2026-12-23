// Formalize: what sUIte's plugin host gave the exporter (sUIte's Plugin.cpp),
// now answered by the Designer itself.
#include "Export/Layout/Model.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Text.h"
#include "Export/Export.h"

namespace sx {

void Box::Add(double x, double y) {
    FZ_TRACE();
    if (empty) {
        x0 = x1 = x;
        y0 = y1 = y;
        empty = false;
        return;
    }
    if (x < x0) x0 = x;
    if (x > x1) x1 = x;
    if (y < y0) y0 = y;
    if (y > y1) y1 = y;
}

void Box::Add(const Box& other) {
    FZ_TRACE();
    if (other.empty) return;
    Add(other.x0, other.y0);
    Add(other.x1, other.y1);
}

// level: 0 info, 1 warning, 2 error. Warnings and errors always reach the export log.
void Log(uint32_t level, const std::wstring& message) {
    FZ_TRACE();
    if (level == 0 && !fz::exporter::Diagnostics()) return;
    std::string p;
    std::wstring log = fz::paths::Support(L"Logs\\export.log");
    fz::paths::ReadFile(log, p);
    p += fz::report::TimeStamp() + (level >= 2 ? "  error: " : level == 1 ? "  note: " : "  ") + fz::Narrow(message) + "\n";
    fz::paths::WriteFileAtomic(log, p);
}

bool DiagnosticsOn() { return fz::exporter::Diagnostics(); }

// The catalogues live in Support Files\Data (Build.cpp looks in <ModuleFolder>\..\..\data
// and <AppRoot>\objects\data, so AppRoot points there).
std::wstring ModuleFolder() { return L""; }
std::wstring AppRoot() { return L""; }
void* HostWindow() { return nullptr; }

} // namespace sx
