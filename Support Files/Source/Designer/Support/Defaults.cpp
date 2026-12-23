#include "Support/Defaults.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include <string>

namespace fz::defaults {

int Restore() {
    FZ_TRACE();
    int n = 0;
    for (size_t i = 0; i < kFileCount; ++i) {
        if (!kFiles[i].path) continue;
        std::wstring p = paths::Support(kFiles[i].path);
        if (paths::Exists(p)) continue;
        paths::EnsureDir(paths::Parent(p));
        if (paths::WriteIfMissing(p, std::string((const char*)kFiles[i].data, kFiles[i].size))) ++n;
    }
    return n;
}

} // namespace fz::defaults
