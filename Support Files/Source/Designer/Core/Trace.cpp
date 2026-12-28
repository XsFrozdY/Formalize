#include "Core/Trace.h"
#include "Core/Report.h"
#include <windows.h>
#include <map>
#include <mutex>

namespace fz {

namespace {
thread_local std::vector<TraceFrame> t_stack;
bool g_profiling = false;
// Every traced function, listed at build time by FnIdGen (Gen\FnIds.cpp).
} // namespace
namespace trace { extern const TraceFrame kAllFunctions[]; extern const int kAllFunctionCount; }
namespace {

long long Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
double Ms(long long ticks) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return ticks * 1000.0 / (double)f.QuadPart; }
} // namespace

TraceScope::TraceScope(const char* id, const char* fn, const char* file, int line) {
    TraceFrame fr{ id, fn, file, line };
    t_stack.push_back(fr);   // (no lock or copy: the list of functions is made at build time)
    if (g_profiling) start_ = Now();
}

TraceScope::~TraceScope() {
    if (g_profiling && start_ && !t_stack.empty()) {
        const TraceFrame& f = t_stack.back();
        report::Timing(f, Ms(Now() - start_));
    }
    if (!t_stack.empty()) t_stack.pop_back();
}

namespace trace {
const std::vector<TraceFrame>* Mine() { return &t_stack; }
std::vector<TraceFrame> Snapshot() { return t_stack; }
size_t Depth() { return t_stack.size(); }
void Truncate(size_t depth) { if (t_stack.size() > depth) t_stack.resize(depth); }
void SetProfiling(bool on) { g_profiling = on; }
bool Profiling() { return g_profiling; }
bool Lookup(const std::string& id, TraceFrame& out) {
    for (int i = 0; i < kAllFunctionCount; ++i)
        if (id == kAllFunctions[i].id) { out = kAllFunctions[i]; return true; }
    return false;
}
std::vector<TraceFrame> Known() {
    return std::vector<TraceFrame>(kAllFunctions, kAllFunctions + kAllFunctionCount);
}
} // namespace trace

} // namespace fz
