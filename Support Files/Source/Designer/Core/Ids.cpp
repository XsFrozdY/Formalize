#include "Core/Ids.h"
#include <windows.h>
#include <bcrypt.h>

namespace fz {

std::string NewId() {
    unsigned char raw[8];
    if (BCryptGenRandom(nullptr, raw, sizeof raw, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        LARGE_INTEGER t; QueryPerformanceCounter(&t);
        for (int i = 0; i < 8; ++i) raw[i] = (unsigned char)((t.QuadPart >> (i * 7)) ^ (GetTickCount() >> i));
    }
    std::string id(8, '0');
    for (int i = 0; i < 8; ++i) id[i] = detail::kAlphabet[raw[i] % 62];
    return id;
}

bool IsValidId(const std::string& id) {
    if (id.size() != 8) return false;
    for (char c : id)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
    return true;
}

} // namespace fz
