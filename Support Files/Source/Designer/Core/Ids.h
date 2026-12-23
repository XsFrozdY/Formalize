// Permanent 8-character IDs (0-9, a-z, A-Z), checklist 0.7.
//  - NewId(): a random ID for a UI, Window, Widget, Component, Effect or shape.
//  - FnId(): a function's ID, fixed when the code is built (a compile-time hash of
//    the file and function name), so it costs nothing while running.
#pragma once
#include <cstdint>
#include <string>

namespace fz {

std::string NewId();
bool IsValidId(const std::string& id);

namespace detail {
constexpr char kAlphabet[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr uint64_t Fnv(const char* s, uint64_t h = 1469598103934665603ull) {
    return *s ? Fnv(s + 1, (h ^ (uint64_t)(unsigned char)*s) * 1099511628211ull) : h;
}
// The file name from Source\Designer on (Ui/Bars.cpp), so the ID is the same on every machine.
constexpr const char* RelFile(const char* s) {
    const char* r = s;
    for (const char* p = s; *p; ++p)
        if (p[0] == 'D' && p[1] == 'e' && p[2] == 's' && p[3] == 'i' && p[4] == 'g' && p[5] == 'n' && p[6] == 'e' &&
            p[7] == 'r' && (p[8] == '/' || p[8] == '\\'))
            r = p + 9;
    return r;
}
constexpr uint64_t FnvPath(const char* s, uint64_t h) {
    return *s ? FnvPath(s + 1, (h ^ (uint64_t)(unsigned char)(*s == '\\' ? '/' : *s)) * 1099511628211ull) : h;
}
struct FnIdText { char c[9]; };
constexpr FnIdText MakeFnId(uint64_t h) {
    FnIdText t{};
    for (int i = 0; i < 8; ++i) { t.c[i] = kAlphabet[h % 62]; h /= 62; }
    t.c[8] = 0;
    return t;
}
} // namespace detail

} // namespace fz

// The function ID of the current function: same text every build unless the
// function is renamed or moved to another file.
#define FZ_FN_HASH() ::fz::detail::Fnv("|", ::fz::detail::FnvPath(::fz::detail::RelFile(__FILE__), ::fz::detail::Fnv(__func__)))
#define FZ_FN_ID() (::fz::detail::MakeFnId(FZ_FN_HASH()).c)
