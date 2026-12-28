// The C library for every Windows from XP to 11. Today's one (ucrtbase.dll, api-ms-win-crt-*.dll) is only a part of
// Windows since 10; msvcrt.dll is on all of them. So the program uses that one (Core/msvcrt.def lists what even XP's
// has), and what is newer than it is answered here, the way today's library does it: always the plain "C" language, no
// matter what the computer speaks.
//
// As in OldWindows.cpp: nothing here may use what it stands in for, and no trace (it runs before the program does).
#ifdef __MINGW32__   // (Visual C++ links its own C library in, for Windows 10 on)
#include <windows.h>
#include <cstdarg>
#include <cstdint>

// FZ_RUN(answer, name, (arguments)) { … }: the function and the entry a DLL's one would have
#define FZ_RUN(ret, name, args)                                              \
    extern "C" ret __cdecl fzc_##name args __asm__(#name);              \
    extern "C" void* const fzci_##name __asm__("__imp_" #name);         \
    __attribute__((used)) void* const fzci_##name = (void*)&fzc_##name;      \
    extern "C" ret __cdecl fzc_##name args

using File = void;   // (msvcrt's own FILE: only its size matters here)
struct Tm { int sec, min, hour, mday, mon, year, wday, yday, isdst; };
using Locale = void*;

extern "C" {
// msvcrt's own, under names nothing else has (see msvcrt.def)
__declspec(dllimport) extern char fzm_iob[];
__declspec(dllimport) extern int fzm_argc;
__declspec(dllimport) extern wchar_t** fzm_wargv;
__declspec(dllimport) extern wchar_t** fzm_wenviron;
__declspec(dllimport) extern wchar_t* fzm_wcmdln;
__declspec(dllimport) extern int fzm_fmode;
__declspec(dllimport) extern int fzm_commode;
__declspec(dllimport) extern int fzm_nerr;
__declspec(dllimport) extern const unsigned short* fzm_pctype;
__declspec(dllimport) int __cdecl fzm_wgetmainargs(int*, wchar_t***, wchar_t***, int, int*);
__declspec(dllimport) void __cdecl fzm_set_app_type(int);
__declspec(dllimport) __attribute__((noreturn)) void __cdecl fzm_exit(int);
__declspec(dllimport) void __cdecl fzm_cexit();
__declspec(dllimport) void* __cdecl fzm_onexit(int(__cdecl*)());
__declspec(dllimport) int* __cdecl fzm_errno();
__declspec(dllimport) char* __cdecl fzm_strerror(int);
__declspec(dllimport) File* __cdecl fzm_wfopen(const wchar_t*, const wchar_t*);
__declspec(dllimport) File* __cdecl fzm_wfreopen(const wchar_t*, const wchar_t*, File*);
__declspec(dllimport) int __cdecl fzm_fgetpos(File*, long long*);
__declspec(dllimport) int __cdecl fzm_fsetpos(File*, const long long*);
__declspec(dllimport) int __cdecl fzm_fileno(File*);
__declspec(dllimport) long long __cdecl fzm_filelengthi64(int);
__declspec(dllimport) int __cdecl fzm_fflush(File*);
__declspec(dllimport) size_t __cdecl fzm_fwrite(const void*, size_t, size_t, File*);
__declspec(dllimport) int __cdecl fzm_fputws(const wchar_t*, File*);
__declspec(dllimport) Tm* __cdecl fzm_gmtime64(const long long*);
__declspec(dllimport) size_t __cdecl fzm_strftime(char*, size_t, const char*, const Tm*);
__declspec(dllimport) void* __cdecl fzm_malloc(size_t);
__declspec(dllimport) void __cdecl fzm_free(void*);
__declspec(dllimport) double __cdecl fzm_hypot(double, double);
__declspec(dllimport) int __cdecl fzm_iswctype(unsigned short, unsigned short);
__declspec(dllimport) unsigned short __cdecl fzm_towlower(unsigned short);
__declspec(dllimport) unsigned short __cdecl fzm_towupper(unsigned short);
// the compiler's own
double __cdecl __mingw_strtod(const char*, char**);
float __cdecl __mingw_strtof(const char*, char**);
int __cdecl __mingw_vsnprintf(char*, size_t, const char*, va_list);
int __cdecl __mingw_vsnwprintf(wchar_t*, size_t, const wchar_t*, va_list);
int __cdecl __mingw_vsscanf(const char*, const char*, va_list);
int __cdecl __mingw_vfscanf(File*, const char*, va_list);
}

namespace {
constexpr int kRange = 34, kInvalid = 22, kBadText = 42;   // ERANGE, EINVAL, EILSEQ
constexpr size_t kMost = 0x7ffffff0;

template <class C> bool Space(C c) { return c == ' ' || (c >= 9 && c <= 13); }
template <class C> unsigned long long Whole(const C* s, C** end, int base, bool sign) {
    const C *p = s, *from = nullptr;
    while (Space(*p)) ++p;
    const bool minus = *p == '-';
    if (*p == '-' || *p == '+') ++p;
    const auto digit = [](C c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99; };
    if ((base == 0 || base == 16) && *p == '0' && (p[1] == 'x' || p[1] == 'X') && digit(p[2]) < 16) { p += 2; base = 16; }
    if (base == 0) base = *p == '0' ? 8 : 10;
    unsigned long long v = 0;
    bool over = false;
    for (int d; (d = digit(*p)) < base; ++p) {
        from = p;
        if (v > (~0ULL - (unsigned)d) / (unsigned)base) over = true;
        else v = v * (unsigned)base + (unsigned)d;
    }
    if (end) *end = const_cast<C*>(from ? p : s);
    if (sign) {
        const unsigned long long most = minus ? 1ULL << 63 : (1ULL << 63) - 1;
        if (over || v > most) { *fzm_errno() = kRange; return most; }
    } else if (over) { *fzm_errno() = kRange; return ~0ULL; }
    return minus ? 0 - v : v;
}

// What today's library understands and the compiler's writer does differently: %p, and in a wide text %s means wide.
template <class C> C* Said(const C* f, bool wideText, C* room, size_t size) {
    size_t n = 0;
    while (f[n]) ++n;
    C* out = n * 3 + 16 <= size ? room : (C*)fzm_malloc((n * 3 + 16) * sizeof(C));
    if (!out) return nullptr;
    C* o = out;
    const auto add = [&](const char* t) { while (*t) *o++ = (C)*t++; };
    while (*f) {
        *o++ = *f;
        if (*f++ != '%') continue;
        if (*f == '%') { *o++ = *f++; continue; }
        while (*f == '-' || *f == '+' || *f == ' ' || *f == '#' || *f == '.' || *f == '*' || (*f >= '0' && *f <= '9')) *o++ = *f++;
        if (*f == 'p') { add("016I64X"); ++f; continue; }
        if (wideText && (*f == 's' || *f == 'c')) { add(*f == 's' ? "ls" : "lc"); ++f; continue; }
        if (wideText && (*f == 'S' || *f == 'C')) { add(*f == 'S' ? "hs" : "hc"); ++f; continue; }
        if (*f) *o++ = *f++;
    }
    *o = 0;
    return out;
}
// (its options: 1 = no end when just full, 2 = answers what it would have needed)
template <class C, class Write> int Print(unsigned long long options, C* to, size_t size, const C* f, bool wideText, const Write& write) {
    C room[512], none[1];
    C* said = Said(f, wideText, room, 512);
    if (!said) return -1;
    if (size > kMost) size = kMost;
    const int n = to && size ? write(to, size, said) : write(none, 1, said);
    if (said != room) fzm_free(said);
    if (n < 0 || !to || !size) return n;
    if ((size_t)n < size) return n;
    return (options & 2) ? n : -1;
}

typedef void(WINAPI* ThreadEnd)(HANDLE, DWORD, LPVOID);
ThreadEnd g_end = nullptr;
int g_new = 0;
wchar_t** g_args = nullptr;
void End() { if (const ThreadEnd e = g_end) { g_end = nullptr; e(nullptr, DLL_PROCESS_DETACH, nullptr); } }

struct Conv { char *point, *thousands, *grouping, *intSymbol, *symbol, *monPoint, *monThousands, *monGrouping, *plus, *minus; char rest[8]; wchar_t* wide[8]; };
char g_point[] = ".", g_none[] = "";
wchar_t g_wpoint[] = L".", g_wnone[] = L"";
Conv g_conv = { g_point, g_none, g_none, g_none, g_none, g_none, g_none, g_none, g_none, g_none,
                { 127, 127, 127, 127, 127, 127, 127, 127 }, { g_wpoint, g_wnone, g_wnone, g_wnone, g_wnone, g_wnone, g_wnone, g_wnone } };

int Order(int a, int b) { return a < b ? -1 : a > b; }
template <class C> int Compare(const C* a, const C* b) { while (*a && *a == *b) { ++a; ++b; } return Order((int)*a, (int)*b); }
template <class C> size_t Copy(C* to, const C* from, size_t size) {
    size_t n = 0;
    for (; from[n]; ++n) if (n < size) to[n] = from[n];
    if (n < size) to[n] = 0;
    return n;
}
bool Is(int c, unsigned short what) { return fzm_iswctype((unsigned short)c, what) != 0; }
size_t One(wchar_t* to, const char* s, size_t n) {
    if (!s) return 0;
    if (!n) return (size_t)-2;
    if (to) *to = (unsigned char)*s;
    return *s ? 1 : 0;
}
} // namespace

// ---- numbers from text

FZ_RUN(double, strtod, (const char* s, char** e)) { return __mingw_strtod(s, e); }
FZ_RUN(float, strtof, (const char* s, char** e)) { return __mingw_strtof(s, e); }
FZ_RUN(double, _strtod_l, (const char* s, char** e, Locale)) { return __mingw_strtod(s, e); }
FZ_RUN(float, _strtof_l, (const char* s, char** e, Locale)) { return __mingw_strtof(s, e); }
FZ_RUN(double, atof, (const char* s)) { return __mingw_strtod(s, nullptr); }
FZ_RUN(double, wcstod, (const wchar_t* s, wchar_t** e)) {
    // (a number is plain letters: read as such)
    const wchar_t* p = s;
    while (Space(*p)) ++p;
    char room[400];
    int n = 0;
    while (n < 399 && p[n] > 32 && p[n] < 127) { room[n] = (char)p[n]; ++n; }
    room[n] = 0;
    char* to = nullptr;
    const double v = __mingw_strtod(room, &to);
    if (e) *e = const_cast<wchar_t*>(to == room ? s : p + (to - room));
    return v;
}
FZ_RUN(double, _wtof, (const wchar_t* s)) { return fzc_wcstod(s, nullptr); }
FZ_RUN(long long, strtoll, (const char* s, char** e, int b)) { return (long long)Whole(s, e, b, true); }
FZ_RUN(unsigned long long, strtoull, (const char* s, char** e, int b)) { return Whole(s, e, b, false); }
FZ_RUN(long long, _strtoi64_l, (const char* s, char** e, int b, Locale)) { return (long long)Whole(s, e, b, true); }
FZ_RUN(unsigned long long, _strtoui64_l, (const char* s, char** e, int b, Locale)) { return Whole(s, e, b, false); }
FZ_RUN(long long, _strtoi64, (const char* s, char** e, int b)) { return (long long)Whole(s, e, b, true); }
FZ_RUN(unsigned long long, _strtoui64, (const char* s, char** e, int b)) { return Whole(s, e, b, false); }
FZ_RUN(long long, atoll, (const char* s)) { return (long long)Whole(s, (char**)nullptr, 10, true); }

// ---- letters and wide letters

FZ_RUN(size_t, mbrtowc, (wchar_t* to, const char* s, size_t n, int*)) { return One(to, s, n); }
FZ_RUN(size_t, mbrlen, (const char* s, size_t n, int*)) { return One(nullptr, s, n); }
FZ_RUN(int, _mbtowc_l, (wchar_t* to, const char* s, size_t n, Locale)) { return (int)One(to, s, n); }
FZ_RUN(size_t, mbsrtowcs, (wchar_t* to, const char** s, size_t n, int*)) {
    size_t i = 0;
    for (;; ++i) {
        if (to && i == n) { *s += i; return i; }
        if (to) to[i] = (unsigned char)(*s)[i];
        if (!(*s)[i]) break;
    }
    if (to) *s = nullptr;
    return i;
}
FZ_RUN(size_t, wcrtomb, (char* to, wchar_t c, int*)) {
    if (!to) return 1;
    if (c > 255) { *fzm_errno() = kBadText; return (size_t)-1; }
    *to = (char)c;
    return 1;
}
FZ_RUN(int, wcrtomb_s, (size_t* n, char* to, size_t size, wchar_t c, int*)) {
    if (c > 255) { if (n) *n = (size_t)-1; if (to && size) *to = 0; return *fzm_errno() = kBadText; }
    if (to && !size) return kRange;
    if (to) *to = (char)c;
    if (n) *n = 1;
    return 0;
}

FZ_RUN(Conv*, localeconv, ()) { return &g_conv; }
FZ_RUN(Locale, _create_locale, (int, const char* name)) {   // there is only the plain one
    // (the compiler's own _isdigit_l and the like look inside: the table of letters, and how many bytes one has at most)
    static struct Inside { const unsigned short* letters; int most; unsigned page; char rest[400]; } inside{ fzm_pctype, 1, 0, {} };
    static struct { Inside* in; void* multi; } plain{ &inside, nullptr };
    return name && ((name[0] == 'C' && !name[1]) || !name[0]) ? &plain : nullptr;
}
FZ_RUN(void, _free_locale, (Locale)) {}
FZ_RUN(int, _configthreadlocale, (int)) { return 2; }
FZ_RUN(const unsigned short*, __pctype_func, ()) { return fzm_pctype; }
FZ_RUN(int, _isctype_l, (int c, int what, Locale)) { return c >= -1 && c < 256 ? fzm_pctype[c] & what : 0; }
FZ_RUN(int, _iswupper_l, (int c, Locale)) { return Is(c, 0x1); }
FZ_RUN(int, _iswlower_l, (int c, Locale)) { return Is(c, 0x2); }
FZ_RUN(int, _iswdigit_l, (int c, Locale)) { return Is(c, 0x4); }
FZ_RUN(int, _iswspace_l, (int c, Locale)) { return Is(c, 0x8); }
FZ_RUN(int, _iswpunct_l, (int c, Locale)) { return Is(c, 0x10); }
FZ_RUN(int, _iswcntrl_l, (int c, Locale)) { return Is(c, 0x20); }
FZ_RUN(int, _iswxdigit_l, (int c, Locale)) { return Is(c, 0x80); }
FZ_RUN(int, _iswalpha_l, (int c, Locale)) { return Is(c, 0x103); }
FZ_RUN(int, _iswprint_l, (int c, Locale)) { return Is(c, 0x157); }
FZ_RUN(int, _tolower_l, (int c, Locale)) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
FZ_RUN(int, _toupper_l, (int c, Locale)) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
FZ_RUN(unsigned short, _towlower_l, (int c, Locale)) { return fzm_towlower((unsigned short)c); }
FZ_RUN(unsigned short, _towupper_l, (int c, Locale)) { return fzm_towupper((unsigned short)c); }
FZ_RUN(int, _strcoll_l, (const char* a, const char* b, Locale)) { return Compare((const unsigned char*)a, (const unsigned char*)b); }
FZ_RUN(int, _wcscoll_l, (const wchar_t* a, const wchar_t* b, Locale)) { return Compare(a, b); }
FZ_RUN(size_t, _strxfrm_l, (char* to, const char* from, size_t n, Locale)) { return Copy(to, from, n); }
FZ_RUN(size_t, _wcsxfrm_l, (wchar_t* to, const wchar_t* from, size_t n, Locale)) { return Copy(to, from, n); }

// ---- sums

FZ_RUN(double, hypot, (double x, double y)) { return fzm_hypot(x, y); }
FZ_RUN(double, nearbyint, (double x)) {   // (to the even one when just between)
    constexpr double k = 4503599627370496.0;
    if (!(x < k && x > -k)) return x;
    volatile double t = x < 0 ? x - k : x + k;
    t = x < 0 ? t + k : t - k;
    return t == 0 && x < 0 ? -0.0 : (double)t;
}
namespace {
long long Nearest(double x) { const long long w = (long long)x; const double rest = x - (double)w; return rest >= 0.5 ? w + 1 : rest <= -0.5 ? w - 1 : w; }
}
FZ_RUN(long long, llround, (double x)) { return Nearest(x); }
FZ_RUN(long, lround, (double x)) { return (long)Nearest(x); }
FZ_RUN(long, lroundf, (float x)) { return (long)Nearest(x); }

// ---- writing and reading text

FZ_RUN(int, __stdio_common_vsprintf, (unsigned long long options, char* to, size_t size, const char* f, Locale, va_list a)) {
    return Print(options, to, size, f, false, [&](char* t, size_t n, const char* said) { return __mingw_vsnprintf(t, n, said, a); });
}
FZ_RUN(int, __stdio_common_vswprintf, (unsigned long long options, wchar_t* to, size_t size, const wchar_t* f, Locale, va_list a)) {
    if (to && size) {
        const int n = Print(options, to, size, f, (options & 4) != 0, [&](wchar_t* t, size_t k, const wchar_t* said) { return __mingw_vsnwprintf(t, k, said, a); });
        if (n < 0) to[size - 1] = 0;
        return n;
    }
    // (how much it would need: the wide writer doesn't say, so it is tried)
    for (size_t k = 1024; k < kMost; k *= 4) {
        wchar_t* room = (wchar_t*)fzm_malloc(k * sizeof(wchar_t));
        if (!room) return -1;
        va_list b;
        va_copy(b, a);
        const int n = Print(0, room, k, f, (options & 4) != 0, [&](wchar_t* t, size_t q, const wchar_t* said) { return __mingw_vsnwprintf(t, q, said, b); });
        va_end(b);
        fzm_free(room);
        if (n >= 0) return n;
    }
    return -1;
}
FZ_RUN(int, __stdio_common_vfprintf, (unsigned long long, File* to, const char* f, Locale, va_list a)) {
    char room[1024];
    char* said = Said(f, false, room, 1024);
    if (!said) return -1;
    char text[2048];
    va_list b;
    va_copy(b, a);
    int n = __mingw_vsnprintf(text, sizeof text, said, b);
    va_end(b);
    if (n >= 0 && (size_t)n < sizeof text) n = (int)fzm_fwrite(text, 1, (size_t)n, to);
    else if (n >= 0) {
        char* all = (char*)fzm_malloc((size_t)n + 1);
        if (all) { __mingw_vsnprintf(all, (size_t)n + 1, said, a); n = (int)fzm_fwrite(all, 1, (size_t)n, to); fzm_free(all); } else n = -1;
    }
    if (said != room) fzm_free(said);
    return n;
}
FZ_RUN(int, __stdio_common_vfwprintf, (unsigned long long options, File* to, const wchar_t* f, Locale none, va_list a)) {
    va_list b;
    va_copy(b, a);
    const int n = fzc___stdio_common_vswprintf(options, nullptr, 0, f, none, b);
    va_end(b);
    wchar_t* all = n >= 0 ? (wchar_t*)fzm_malloc(((size_t)n + 1) * sizeof(wchar_t)) : nullptr;
    if (!all) return -1;
    fzc___stdio_common_vswprintf(options, all, (size_t)n + 1, f, none, a);
    const int r = fzm_fputws(all, to);
    fzm_free(all);
    return r < 0 ? -1 : n;
}
FZ_RUN(int, __stdio_common_vsscanf, (unsigned long long, const char* s, size_t n, const char* f, Locale, va_list a)) {
    if (n > kMost) return __mingw_vsscanf(s, f, a);
    char* cut = (char*)fzm_malloc(n + 1);   // (only so much of it may be read)
    if (!cut) return -1;
    size_t i = 0;
    for (; i < n && s[i]; ++i) cut[i] = s[i];
    cut[i] = 0;
    const int k = __mingw_vsscanf(cut, f, a);
    fzm_free(cut);
    return k;
}
FZ_RUN(int, __stdio_common_vfscanf, (unsigned long long, File* from, const char* f, Locale, va_list a)) { return __mingw_vfscanf(from, f, a); }

FZ_RUN(File*, __acrt_iob_func, (unsigned i)) { return fzm_iob + i * 48u; }
FZ_RUN(int*, __p__fmode, ()) { return &fzm_fmode; }
FZ_RUN(int*, __p__commode, ()) { return &fzm_commode; }
FZ_RUN(int, _wfopen_s, (File** to, const wchar_t* name, const wchar_t* how)) { *to = fzm_wfopen(name, how); return *to ? 0 : *fzm_errno(); }
FZ_RUN(int, _wfreopen_s, (File** to, const wchar_t* name, const wchar_t* how, File* f)) { *to = fzm_wfreopen(name, how, f); return *to ? 0 : *fzm_errno(); }
FZ_RUN(long long, _ftelli64, (File* f)) { long long at = 0; return fzm_fgetpos(f, &at) ? -1 : at; }
FZ_RUN(int, _fseeki64, (File* f, long long by, int from)) {
    long long at = 0;
    if (from == 1) { if (fzm_fgetpos(f, &at)) return -1; }
    else if (from == 2) { fzm_fflush(f); at = fzm_filelengthi64(fzm_fileno(f)); if (at < 0) return -1; }
    at += by;
    if (at < 0) { *fzm_errno() = kInvalid; return -1; }
    return fzm_fsetpos(f, &at) ? -1 : 0;
}

// ---- time

FZ_RUN(double, _difftime64, (long long a, long long b)) { return (double)(a - b); }
FZ_RUN(int, _gmtime64_s, (Tm* to, const long long* t)) {
    const Tm* g = to && t && *t >= 0 ? fzm_gmtime64(t) : nullptr;
    if (!g) return kInvalid;
    *to = *g;
    return 0;
}
FZ_RUN(long long, _mkgmtime64, (Tm* t)) {
    long long y = 1900LL + t->year + t->mon / 12, m = t->mon % 12;
    if (m < 0) { m += 12; --y; }
    m += 1;
    const long long q = y - (m <= 2), era = (q >= 0 ? q : q - 399) / 400, ye = q - era * 400, days = era * 146097 + ye * 365 + ye / 4 - ye / 100 + (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + t->mday - 1 - 719468;
    const long long v = days * 86400 + t->hour * 3600LL + t->min * 60LL + t->sec;
    if (v < 0) return -1;
    if (const Tm* g = fzm_gmtime64(&v)) *t = *g;   // (brings the rest in order, like the real one)
    return v;
}
FZ_RUN(size_t, strftime, (char* to, size_t size, const char* f, const Tm* t)) {
    // (the newer signs are said with the older ones)
    char room[512];
    size_t n = 0;
    const auto add = [&](const char* s) { while (*s && n < sizeof room - 1) room[n++] = *s++; };
    for (; *f && n < sizeof room - 1; ++f) {
        if (*f != '%' || !f[1]) { room[n++] = *f; continue; }
        switch (*++f) {
            case 'F': add("%Y-%m-%d"); break;
            case 'T': add("%H:%M:%S"); break;
            case 'R': add("%H:%M"); break;
            case 'D': add("%m/%d/%y"); break;
            case 'h': add("%b"); break;
            case 'n': add("\n"); break;
            case 't': add("\t"); break;
            default: room[n++] = '%'; if (n < sizeof room - 1) room[n++] = *f;
        }
    }
    room[n] = 0;
    return fzm_strftime(to, size, room, t);
}
FZ_RUN(size_t, _strftime_l, (char* to, size_t size, const char* f, const Tm* t, Locale)) { return fzc_strftime(to, size, f, t); }

// ---- beginning and end

FZ_RUN(int, _configure_wide_argv, (int)) {
    int start = g_new, n = 0;
    wchar_t** env = nullptr;
    return fzm_wgetmainargs(&n, &g_args, &env, 0, &start);
}
FZ_RUN(int, _initialize_wide_environment, ()) { return 0; }   // (done together with the arguments)
FZ_RUN(int, _set_new_mode, (int m)) { const int was = g_new; g_new = m; return was; }
FZ_RUN(int*, __p___argc, ()) { return &fzm_argc; }
FZ_RUN(wchar_t***, __p___wargv, ()) { return &fzm_wargv; }
FZ_RUN(wchar_t***, __p__wenviron, ()) { return &fzm_wenviron; }
FZ_RUN(wchar_t**, __p__wcmdln, ()) { return &fzm_wcmdln; }
FZ_RUN(int*, __sys_nerr, ()) { return &fzm_nerr; }
FZ_RUN(void, _set_app_type, (int t)) { fzm_set_app_type(t); }
FZ_RUN(void*, _set_invalid_parameter_handler, (void*)) { return nullptr; }
FZ_RUN(int, _crt_atexit, (void(__cdecl* f)())) { return fzm_onexit((int(__cdecl*)())(void*)f) ? 0 : -1; }
FZ_RUN(void, _register_thread_local_exe_atexit_callback, (ThreadEnd e)) { g_end = e; }
extern "C" __attribute__((noreturn)) void __cdecl fzc_exit(int) __asm__("exit");
extern "C" void* const fzci_exit __asm__("__imp_" "exit");
__attribute__((used)) void* const fzci_exit = (void*)&fzc_exit;
extern "C" void __cdecl fzc_exit(int code) { End(); fzm_exit(code); }
FZ_RUN(void, _cexit, ()) { End(); fzm_cexit(); }
FZ_RUN(int, _initterm_e, (int(__cdecl** a)(), int(__cdecl** b)())) {
    for (; a < b; ++a) if (*a) if (const int r = (*a)()) return r;
    return 0;
}
FZ_RUN(int, strerror_s, (char* to, size_t size, int e)) {
    if (!to || !size) return kInvalid;
    const char* s = fzm_strerror(e);
    size_t i = 0;
    for (; s[i] && i + 1 < size; ++i) to[i] = s[i];
    to[i] = 0;
    return 0;
}
#endif
