#include "Core/Report.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include <windows.h>
#include <cstdio>
#include <mutex>

namespace fz {

namespace {
std::mutex g_lock;
std::vector<std::string> g_recent;
const char* kMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

std::string ShortFile(const char* file) {
    std::string f = file ? file : "";
    for (auto& c : f) if (c == '/') c = '\\';
    size_t p = f.rfind('\\');
    if (p == std::string::npos) return f;
    size_t q = f.rfind('\\', p - 1);
    return "...\\" + f.substr(q == std::string::npos ? 0 : q + 1);
}
} // namespace

std::string report::TimeStamp() {
    SYSTEMTIME t; GetLocalTime(&t);
    char buf[64];
    snprintf(buf, sizeof buf, "%02u:%02u, %u %s %u", t.wHour, t.wMinute, t.wDay, kMonths[(t.wMonth + 11) % 12], t.wYear);
    return buf;
}

std::string report::StoreFormat(const std::string& kind, const std::string& entryName, const std::string& entryId, const std::string& from,
                                const std::string& iso, const std::string& text, const std::string& elementPath, const std::string& elementId,
                                const std::string& attached) {
    FZ_TRACE();
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    std::string when = iso;
    if (std::sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d", &y, &mo, &d, &h, &mi) == 5 && mo >= 1 && mo <= 12) {
        char b[64];
        snprintf(b, sizeof b, "%02d:%02d, %d %s %d UTC", h, mi, d, kMonths[mo - 1], y);
        when = b;
    }
    std::string out = "[4] " + kind + (entryName.empty() && entryId.empty() ? std::string() : " on " + (entryName.empty() ? entryId : entryName)) +
                      (from.empty() ? std::string() : " from " + from) + " at " + when + "   (4-" + (entryId.empty() ? std::string("store") : entryId) + ")";
    if (!text.empty()) out += "\n" + text;
    if (!elementPath.empty()) out += "\nDesign element: " + elementPath + (elementId.empty() ? "" : " (" + elementId + ")");
    if (!attached.empty()) out += "\nAttached report: " + attached;
    return out;
}

std::string Report::Format() const {
    std::string out;
    const TraceFrame* inner = chain.empty() ? nullptr : &chain.back();
    const TraceFrame* outer = chain.size() >= 2 ? &chain[chain.size() - 2] : nullptr;
    std::string code = std::to_string(part) + "-" + (inner ? inner->id : "00000000");
    char head[512];
    if (kind == ReportKind::Timing) {
        snprintf(head, sizeof head, "[%d] %s at %s: %.1f ms   (%s)", part, inner ? inner->fn : "?", report::TimeStamp().c_str(), ms, code.c_str());
        return head;
    }
    const char* what = kind == ReportKind::Missing ? "Missing" : "Error";
    if (outer)
        snprintf(head, sizeof head, "[%d] %s in %s while running %s at %s   (%s)", part, what, inner->fn, outer->fn, report::TimeStamp().c_str(), code.c_str());
    else
        snprintf(head, sizeof head, "[%d] %s in %s at %s   (%s)", part, what, inner ? inner->fn : "Formalize", report::TimeStamp().c_str(), code.c_str());
    out += head;
    if (!message.empty()) out += "\n" + message;
    if (!chain.empty()) {
        out += "\nLines: ";
        for (size_t i = chain.size(); i-- > 0;) {
            out += std::string(chain[i].fn) + " " + std::to_string(chain[i].line);
            if (i) out += ", ";
        }
        out += "\nFile: " + ShortFile(inner->file);
    }
    if (!elementPath.empty()) out += "\nDesign element: " + elementPath + (elementId.empty() ? "" : " (" + elementId + ")");
    if (kind == ReportKind::Missing) {
        out += "\n" + missingWhat + " doesn't exist. Suggest adding it: " + report::kSuggestUrl;
    }
    return out;
}

Report report::Make(const std::string& message) {
    Report r;
    r.chain = trace::Snapshot();
    r.message = message;
    return r;
}

void report::Save(const Report& r) {
    std::string text = r.Format();
    std::lock_guard<std::mutex> g(g_lock);
    if (r.kind != ReportKind::Timing) g_recent.push_back(text);
    std::wstring file = paths::Support(r.kind == ReportKind::Timing ? L"Logs\\profile.log" : L"Logs\\reports.log");
    HANDLE h = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    text += "\r\n\r\n";
    DWORD put = 0;
    WriteFile(h, text.data(), (DWORD)text.size(), &put, nullptr);
    CloseHandle(h);
}

static bool g_quiet = false;
void report::SetQuiet(bool on) { g_quiet = on; }

void report::Show(const Report& r) {
    Save(r);
    if (g_quiet) return;   // (self-test and command-line runs: saved only)
    std::wstring body = Widen(r.Format());
    MessageBoxW(GetActiveWindow(), body.c_str(), L"Formalize Designer - problem report", MB_OK | MB_ICONWARNING);
}

void report::Error(const std::string& message, const std::string& elementPath, const std::string& elementId) {
    Report r = Make(message);
    r.elementPath = elementPath;
    r.elementId = elementId;
    Show(r);
}

void report::Missing(const std::string& what, const std::string& elementPath, const std::string& elementId) {
    Report r = Make("");
    r.kind = ReportKind::Missing;
    r.missingWhat = what;
    r.elementPath = elementPath;
    r.elementId = elementId;
    Save(r);
}

void report::Timing(const TraceFrame& f, double ms) {
    if (ms < 1.0) return;   // (every function is traced: only the ones worth looking at are logged)
    Report r;
    r.kind = ReportKind::Timing;
    r.chain.push_back(f);
    r.ms = ms;
    Save(r);
}

std::vector<std::string> report::Recent() {
    std::lock_guard<std::mutex> g(g_lock);
    return g_recent;
}

} // namespace fz
