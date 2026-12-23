// One report format for the Designer, Bridge and Addon (checklist 0.7):
//
//   [1] Error in Send while running Upload at 04:16, 14 Jun 2026   (1-8G5hA73f)
//   Lines: Send 47, Upload 25
//   File: .../Networking.cpp
//   Design element: Blade UI > Player Unit Frame > Health Bar (k3Hq9ZpA)
//
// Part numbers: 1 = Designer, 2 = Bridge, 3 = Addon.
#pragma once
#include "Core/Trace.h"
#include <string>
#include <vector>

namespace fz {

enum class ReportKind { Error, Missing, Timing };

struct Report {
    int part = 1;
    ReportKind kind = ReportKind::Error;
    std::vector<TraceFrame> chain;     // innermost last
    std::string message;               // what went wrong, in plain words
    std::string elementPath;           // "Blade UI > Player Unit Frame > Health Bar"
    std::string elementId;             // the element's 8-character ID
    std::string missingWhat;           // for ReportKind::Missing: "text id {uf.player.foo}"
    double ms = 0;                     // for ReportKind::Timing
    std::string Format() const;
};

namespace report {
constexpr const char* kSuggestUrl = "https://github.com/XsFrozdY/Formalize/issues";

Report Make(const std::string& message);   // filled with the current trail
void Save(const Report& r);                // Support Files\Logs\reports.log
void Show(const Report& r);                // saved + shown to the user
void SetQuiet(bool on);                    // reports are only saved (automated runs)
void Error(const std::string& message, const std::string& elementPath = "", const std::string& elementId = "");
void Missing(const std::string& what, const std::string& elementPath = "", const std::string& elementId = "");
void Timing(const TraceFrame& f, double ms);
std::string TimeStamp();                   // "04:16, 14 Jun 2026"
// Every report saved this session (newest last), for the bug list.
std::vector<std::string> Recent();
// A store report (part 4) in the same format as every other report (checklist Part 6 / 0.7):
//   [4] Bug report on Blade UI from bob at 10:00, 22 Dec 2026   (4-e3)
//   <text>
//   Design element: Blade UI > Player Unit Frame > Cast Bar (k3Hq9ZpA)
//   Attached report: [1] Error in ...
// kind: "Bug report", "Report", "Appeal" ...; isoTime "YYYY-MM-DDTHH:MM:SSZ" (shown as UTC).
std::string StoreFormat(const std::string& kind, const std::string& entryName, const std::string& entryId, const std::string& from,
                        const std::string& isoTime, const std::string& text, const std::string& elementPath = "",
                        const std::string& elementId = "", const std::string& attached = "");
} // namespace report

} // namespace fz
