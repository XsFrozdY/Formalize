// A light trail of the function IDs currently running (checklist 0.7), kept in
// release builds too, so a failure can report the exact chain.
//
//   void Upload() { FZ_TRACE(); ... }
//
// With profiling switched on in Options, every traced function also logs its time
// in the shared report format.
#pragma once
#include "Core/Ids.h"
#include <string>
#include <vector>

namespace fz {

struct TraceFrame {
    const char* id;    // 8-character function ID
    const char* fn;    // function name
    const char* file;  // source file
    int line;          // line of the FZ_TRACE in that function
};

class TraceScope {
public:
    TraceScope(const char* id, const char* fn, const char* file, int line);
    ~TraceScope();
    TraceScope(const TraceScope&) = delete;
    TraceScope& operator=(const TraceScope&) = delete;
private:
    long long start_ = 0;
};

namespace trace {
std::vector<TraceFrame> Snapshot();              // innermost last
const std::vector<TraceFrame>* Mine();           // this thread's own trail (a profiler reads it while the thread stands still)
size_t Depth();                                  // how many functions are on the trail
void Truncate(size_t depth);                     // drops frames a crash-guarded call skipped
void SetProfiling(bool on);
bool Profiling();
// Every traced function (listed at build time by FnIdGen), for "Go to ID".
bool Lookup(const std::string& id, TraceFrame& out);
std::vector<TraceFrame> Known();
} // namespace trace

} // namespace fz

#define FZ_TRACE_CAT2(a, b) a##b
#define FZ_TRACE_CAT(a, b) FZ_TRACE_CAT2(a, b)
#define FZ_TRACE()                                                                                  \
    static const ::fz::detail::FnIdText FZ_TRACE_CAT(fz_fnid_, __LINE__) =                          \
        ::fz::detail::MakeFnId(FZ_FN_HASH());      \
    ::fz::TraceScope FZ_TRACE_CAT(fz_trace_, __LINE__)(FZ_TRACE_CAT(fz_fnid_, __LINE__).c, __func__, \
                                                       __FILE__, __LINE__)
