// Windows XP to 11 with one program. A function that an older Windows doesn't have would keep the program from starting
// at all, since Windows looks every imported name up before the first line runs. So those names are answered here: each
// asks Windows for the real one the first time, and does the work itself where there is none.
//
// This takes the place of the import libraries' entries (the linker takes a name from an object before it looks in a
// library), so the C++ library's own calls come through here too. Nothing in this file may use what it stands in for: no
// locks, no guarded statics, no trace.
#ifdef __MINGW32__   // (Visual C++ links its own C library in, for Windows 10 on)
#include <windows.h>
#include <d2d1.h>
#include <shobjidl.h>
#include <cmath>

namespace {

// (several threads may ask at once: they all find the same)
FARPROC Find(const wchar_t* dll, const char* name, FARPROC& kept, LONG& asked) {
#ifdef FZ_FORCE_OLD   // (a trial exe that does without everywhere, to test this file on a newer Windows: Build/old.sh)
    if (dll[0] != L'n' && !(name[0] == 'S' && name[1] == 'y')) return nullptr;
#endif
    if (!InterlockedCompareExchange(&asked, 0, 0)) {
        HMODULE m = GetModuleHandleW(dll);
        if (!m) m = LoadLibraryW(dll);
        kept = m ? GetProcAddress(m, name) : nullptr;
        InterlockedExchange(&asked, 1);
    }
    return kept;
}

int ScreenDpi() {
    HDC dc = GetDC(nullptr);
    const int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    return dpi > 0 ? dpi : 96;
}

} // namespace

// FZ_OLD(answer, name, (arguments), (their names), L"dll") { what to do without it }
#define FZ_OLD(ret, name, args, pass, dll)                                              \
    static ret WINAPI Without_##name args;                                                     \
    extern "C" ret WINAPI fz_##name args __asm__(#name);                        \
    extern "C" ret WINAPI fz_##name args {                                                     \
        static FARPROC kept;                                                                   \
        static LONG asked;                                                                     \
        using Fn = ret(WINAPI*) args;                                                          \
        if (const Fn real = (Fn)(void*)Find(dll, #name, kept, asked)) return real pass;        \
        return Without_##name pass;                                                            \
    }                                                                                          \
    extern "C" void* const fzi_##name __asm__("__imp_" #name);                            \
    __attribute__((used)) void* const fzi_##name = (void*)&fz_##name;                          \
    static ret WINAPI Without_##name args

// ---- Windows 10 on: the size of things on a sharp screen

FZ_OLD(UINT, GetDpiForSystem, (), (), L"user32.dll") { return (UINT)ScreenDpi(); }
FZ_OLD(UINT, GetDpiForWindow, (HWND w), (w), L"user32.dll") {
    // Windows 8.1 knows it per screen already
    static FARPROC kept;
    static LONG asked;
    using Fn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    if (const Fn fn = (Fn)(void*)Find(L"shcore.dll", "GetDpiForMonitor", kept, asked)) {
        UINT x = 0, y = 0;
        if (SUCCEEDED(fn(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), 0, &x, &y)) && x) return x;
    }
    return (UINT)ScreenDpi();
}
FZ_OLD(BOOL, AdjustWindowRectExForDpi, (LPRECT r, DWORD style, BOOL menu, DWORD ex, UINT dpi), (r, style, menu, ex, dpi), L"user32.dll") {
    (void)dpi;
    return AdjustWindowRectEx(r, style, menu, ex);
}
FZ_OLD(BOOL, SetProcessDpiAwarenessContext, (DPI_AWARENESS_CONTEXT c), (c), L"user32.dll") {
    (void)c;
    static FARPROC kept, kept2;
    static LONG asked, asked2;
    using Per = HRESULT(WINAPI*)(int);
    if (const Per fn = (Per)(void*)Find(L"shcore.dll", "SetProcessDpiAwareness", kept, asked)) return SUCCEEDED(fn(2));   // 8.1: per screen
    using All = BOOL(WINAPI*)();
    if (const All fn = (All)(void*)Find(L"user32.dll", "SetProcessDPIAware", kept2, asked2)) return fn();                  // Vista, 7, 8
    return TRUE;
}

// ---- Windows 8 on

FZ_OLD(void, GetSystemTimePreciseAsFileTime, (LPFILETIME t), (t), L"kernel32.dll") { GetSystemTimeAsFileTime(t); }

// ---- Windows 7 on

FZ_OLD(BOOL, QueryUnbiasedInterruptTime, (PULONGLONG t), (t), L"kernel32.dll") {
    LARGE_INTEGER now, per;
    if (!t || !QueryPerformanceCounter(&now) || !QueryPerformanceFrequency(&per) || per.QuadPart <= 0) return FALSE;
    *t = (ULONGLONG)((double)now.QuadPart * 1e7 / (double)per.QuadPart);
    return TRUE;
}

// ---- Vista on

FZ_OLD(ULONGLONG, GetTickCount64, (), (), L"kernel32.dll") {
    // (GetTickCount starts again after 49 days: counted on here. Whoever asks more often than that gets no step back.)
    static volatile LONGLONG last;
    for (;;) {
        const LONGLONG was = InterlockedCompareExchange64(&last, 0, 0);
        const DWORD now = GetTickCount();
        LONGLONG is = (was & ~0xFFFFFFFFll) | now;
        if (now < (DWORD)was) { if ((DWORD)was - now < 0x80000000u) return (ULONGLONG)was; is += 0x100000000ll; }
        if (InterlockedCompareExchange64(&last, is, was) == was) return (ULONGLONG)is;
    }
}

// Locks: a number that is 1 while someone holds it. Those who wait give way, and after a while sleep.
FZ_OLD(BOOLEAN, TryAcquireSRWLockExclusive, (PSRWLOCK l), (l), L"kernel32.dll") { return InterlockedCompareExchangePointer(&l->Ptr, (PVOID)1, nullptr) == nullptr; }
FZ_OLD(void, AcquireSRWLockExclusive, (PSRWLOCK l), (l), L"kernel32.dll") {
    for (int n = 0; InterlockedCompareExchangePointer(&l->Ptr, (PVOID)1, nullptr) != nullptr; ++n) {
        if (n < 50) YieldProcessor(); else if (n < 200) SwitchToThread(); else Sleep(1);
    }
}
FZ_OLD(void, ReleaseSRWLockExclusive, (PSRWLOCK l), (l), L"kernel32.dll") { InterlockedExchangePointer(&l->Ptr, nullptr); }

// Waiting for news: a number that goes up with every call. (Waking all where one was meant is allowed: they look again.)
FZ_OLD(BOOL, SleepConditionVariableSRW, (PCONDITION_VARIABLE v, PSRWLOCK l, DWORD ms, ULONG flags), (v, l, ms, flags), L"kernel32.dll") {
    (void)flags;
    PVOID const seen = InterlockedCompareExchangePointer(&v->Ptr, nullptr, nullptr);
    ReleaseSRWLockExclusive(l);
    const DWORD from = GetTickCount();
    BOOL told = TRUE;
    while (InterlockedCompareExchangePointer(&v->Ptr, nullptr, nullptr) == seen) {
        if (ms != INFINITE && GetTickCount() - from >= ms) { told = FALSE; break; }
        Sleep(1);
    }
    AcquireSRWLockExclusive(l);
    if (!told) SetLastError(ERROR_TIMEOUT);
    return told;
}
FZ_OLD(void, WakeAllConditionVariable, (PCONDITION_VARIABLE v), (v), L"kernel32.dll") {
    for (;;) {
        PVOID const was = InterlockedCompareExchangePointer(&v->Ptr, nullptr, nullptr);
        if (InterlockedCompareExchangePointer(&v->Ptr, (PVOID)((ULONG_PTR)was + 1), was) == was) return;
    }
}
FZ_OLD(void, WakeConditionVariable, (PCONDITION_VARIABLE v), (v), L"kernel32.dll") { WakeAllConditionVariable(v); }

FZ_OLD(BOOL, InitOnceExecuteOnce, (PINIT_ONCE once, PINIT_ONCE_FN fn, PVOID with, LPVOID* context), (once, fn, with, context), L"kernel32.dll") {
    for (;;) {
        PVOID const was = InterlockedCompareExchangePointer(&once->Ptr, (PVOID)1, nullptr);
        if (was == (PVOID)2) return TRUE;
        if (was == nullptr) {
            const BOOL ok = fn(once, with, context);
            InterlockedExchangePointer(&once->Ptr, ok ? (PVOID)2 : nullptr);
            return ok;
        }
        Sleep(1);
    }
}

// (without them nothing is told when a thread ends: what a thread kept there stays until the program does)
FZ_OLD(DWORD, FlsAlloc, (PFLS_CALLBACK_FUNCTION fn), (fn), L"kernel32.dll") { (void)fn; return TlsAlloc(); }
FZ_OLD(PVOID, FlsGetValue, (DWORD i), (i), L"kernel32.dll") { return TlsGetValue(i); }
FZ_OLD(BOOL, FlsSetValue, (DWORD i, PVOID v), (i, v), L"kernel32.dll") { return TlsSetValue(i, v); }

FZ_OLD(DWORD, GetThreadId, (HANDLE t), (t), L"kernel32.dll") {
    struct Basic { LONG status; PVOID teb; HANDLE process, thread; ULONG_PTR affinity; LONG priority, base; } b{};
    static FARPROC kept;
    static LONG asked;
    using Fn = LONG(WINAPI*)(HANDLE, int, PVOID, ULONG, PULONG);
    const Fn fn = (Fn)(void*)Find(L"ntdll.dll", "NtQueryInformationThread", kept, asked);
    return fn && fn(t, 0, &b, sizeof b, nullptr) >= 0 ? (DWORD)(ULONG_PTR)b.thread : 0;
}

// Files
FZ_OLD(DWORD, GetFinalPathNameByHandleW, (HANDLE f, LPWSTR out, DWORD room, DWORD flags), (f, out, room, flags), L"kernel32.dll") {
    // The kernel's own name (\Device\HarddiskVolume1\folder\file) with the drive's letter back in front.
    (void)flags;
    struct Name { USHORT bytes, size; PWSTR text; wchar_t room[4096]; };
    using Fn = LONG(WINAPI*)(HANDLE, int, PVOID, ULONG, PULONG);
    static FARPROC kept;
    static LONG asked;
    const Fn fn = (Fn)(void*)Find(L"ntdll.dll", "NtQueryObject", kept, asked);
    Name* n = (Name*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Name));
    DWORD length = 0;
    if (fn && n && fn(f, 1, n, sizeof(Name) - sizeof(wchar_t), nullptr) >= 0 && n->text) {
        n->text[n->bytes / 2] = 0;
        const wchar_t* front = nullptr;
        const wchar_t* rest = nullptr;
        wchar_t drive[] = L"\\\\?\\A:", device[512];
        for (wchar_t c = L'A'; c <= L'Z' && !front; ++c) {
            const wchar_t letter[] = { c, L':', 0 };
            if (!QueryDosDeviceW(letter, device, 512)) continue;
            const int k = lstrlenW(device);
            if (CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE, device, k, n->text, lstrlenW(n->text) < k ? lstrlenW(n->text) : k) != CSTR_EQUAL || n->text[k] != L'\\') continue;
            drive[4] = c; front = drive; rest = n->text + k;
        }
        for (const wchar_t* net : { L"\\Device\\Mup\\", L"\\Device\\LanmanRedirector\\" }) {   // a folder on another PC
            const int k = lstrlenW(net);
            if (front || lstrlenW(n->text) <= k || CompareStringW(LOCALE_INVARIANT, NORM_IGNORECASE, net, k, n->text, k) != CSTR_EQUAL) continue;
            front = L"\\\\?\\UNC\\"; rest = n->text + k;
            if (*rest == L';') { while (*rest && *rest != L'\\') ++rest; if (*rest) ++rest; }   // (";Z:0000…\" of a drive letter)
        }
        if (front) {
            length = (DWORD)(lstrlenW(front) + lstrlenW(rest));
            if (length < room) { lstrcpyW(out, front); lstrcatW(out, rest); } else ++length;   // (too small: how much it takes)
        }
    }
    if (n) HeapFree(GetProcessHeap(), 0, n);
    if (!length) SetLastError(ERROR_PATH_NOT_FOUND);
    return length;
}
FZ_OLD(BOOLEAN, CreateSymbolicLinkW, (LPCWSTR link, LPCWSTR to, DWORD flags), (link, to, flags), L"kernel32.dll") {
    (void)link; (void)to; (void)flags;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
FZ_OLD(BOOL, GetFileInformationByHandleEx, (HANDLE f, FILE_INFO_BY_HANDLE_CLASS what, LPVOID out, DWORD room), (f, what, out, room), L"kernel32.dll") {
    BY_HANDLE_FILE_INFORMATION i;
    if (what == FileAttributeTagInfo && room >= sizeof(FILE_ATTRIBUTE_TAG_INFO)) {
        if (!GetFileInformationByHandle(f, &i)) return FALSE;
        *(FILE_ATTRIBUTE_TAG_INFO*)out = { i.dwFileAttributes, 0 };
        return TRUE;
    }
    if (what == FileBasicInfo && room >= sizeof(FILE_BASIC_INFO)) {   // (what "is there such a file" asks for)
        if (!GetFileInformationByHandle(f, &i)) return FALSE;
        const auto time = [](const FILETIME& t) { LARGE_INTEGER n; n.LowPart = t.dwLowDateTime; n.HighPart = (LONG)t.dwHighDateTime; return n; };
        FILE_BASIC_INFO b{};
        b.CreationTime = time(i.ftCreationTime);
        b.LastAccessTime = time(i.ftLastAccessTime);
        b.LastWriteTime = b.ChangeTime = time(i.ftLastWriteTime);
        b.FileAttributes = i.dwFileAttributes;
        *(FILE_BASIC_INFO*)out = b;
        return TRUE;
    }
    if (what == FileStandardInfo && room >= sizeof(FILE_STANDARD_INFO)) {
        if (!GetFileInformationByHandle(f, &i)) return FALSE;
        FILE_STANDARD_INFO s{};
        s.EndOfFile.LowPart = i.nFileSizeLow; s.EndOfFile.HighPart = (LONG)i.nFileSizeHigh;
        s.AllocationSize = s.EndOfFile;
        s.NumberOfLinks = i.nNumberOfLinks;
        s.Directory = (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        *(FILE_STANDARD_INFO*)out = s;
        return TRUE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
FZ_OLD(BOOL, SetFileInformationByHandle, (HANDLE f, FILE_INFO_BY_HANDLE_CLASS what, LPVOID in, DWORD size), (f, what, in, size), L"kernel32.dll") {
    // The kernel's own function, which takes the same structures (deleting, times and attributes, the length).
    const int kind = what == FileBasicInfo ? 4 : what == FileDispositionInfo ? 13 : what == FileAllocationInfo ? 19 : what == FileEndOfFileInfo ? 20 : 0;
    static FARPROC kept;
    static LONG asked;
    using Fn = LONG(WINAPI*)(HANDLE, void*, PVOID, ULONG, int);
    const Fn fn = kind ? (Fn)(void*)Find(L"ntdll.dll", "NtSetInformationFile", kept, asked) : nullptr;
    if (!fn) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    ULONG_PTR status[2] = {};
    const LONG r = fn(f, status, in, size, kind);
    if (r >= 0) return TRUE;
    static FARPROC kept2;
    static LONG asked2;
    using Say = ULONG(WINAPI*)(LONG);
    const Say say = (Say)(void*)Find(L"ntdll.dll", "RtlNtStatusToDosError", kept2, asked2);
    SetLastError(say ? say(r) : ERROR_ACCESS_DENIED);
    return FALSE;
}

// The registry
FZ_OLD(LSTATUS, RegGetValueW, (HKEY root, LPCWSTR key, LPCWSTR name, DWORD flags, LPDWORD type, PVOID out, LPDWORD size), (root, key, name, flags, type, out, size), L"advapi32.dll") {
    HKEY k = nullptr;
    LSTATUS r = RegOpenKeyExW(root, key, 0, KEY_QUERY_VALUE, &k);
    if (r != ERROR_SUCCESS) return r;
    DWORD is = 0;
    r = RegQueryValueExW(k, name, nullptr, &is, (LPBYTE)out, size);
    RegCloseKey(k);
    if (type) *type = is;
    if (r != ERROR_SUCCESS) return r;
    const DWORD bit = is == REG_SZ ? RRF_RT_REG_SZ : is == REG_EXPAND_SZ ? (RRF_RT_REG_EXPAND_SZ | RRF_RT_REG_SZ) : is == REG_DWORD ? RRF_RT_REG_DWORD
                    : is == REG_QWORD ? RRF_RT_REG_QWORD : is == REG_BINARY ? RRF_RT_REG_BINARY : is == REG_MULTI_SZ ? RRF_RT_REG_MULTI_SZ : RRF_RT_REG_NONE;
    return (flags & RRF_RT_ANY) && !(flags & bit) ? ERROR_UNSUPPORTED_TYPE : ERROR_SUCCESS;
}
FZ_OLD(LSTATUS, RegDeleteTreeW, (HKEY root, LPCWSTR key), (root, key), L"advapi32.dll") {
    HKEY k = nullptr;
    LSTATUS r = RegOpenKeyExW(root, key, 0, KEY_ENUMERATE_SUB_KEYS | KEY_SET_VALUE | DELETE, &k);
    if (r != ERROR_SUCCESS) return r;
    wchar_t name[256];
    for (DWORD n = 256; RegEnumKeyExW(k, 0, name, &n, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; n = 256)
        if ((r = RegDeleteTreeW(k, name)) != ERROR_SUCCESS) break;   // (always the first: the one before it is gone)
    RegCloseKey(k);
    return r == ERROR_SUCCESS && key ? RegDeleteKeyW(root, key) : r;
}

// Numbers nobody can guess
FZ_OLD(LONG, BCryptGenRandom, (PVOID which, PUCHAR out, ULONG size, ULONG flags), (which, out, size, flags), L"bcrypt.dll") {
    (void)which; (void)flags;
    static FARPROC kept;
    static LONG asked;
    using Fn = BOOLEAN(WINAPI*)(PVOID, ULONG);   // RtlGenRandom
    const Fn fn = (Fn)(void*)Find(L"advapi32.dll", "SystemFunction036", kept, asked);
    return fn && fn(out, size) ? 0 : (LONG)0xC0000001;
}

// Two sums of Direct2D's that its header asks the DLL for
FZ_OLD(void, D2D1MakeRotateMatrix, (FLOAT angle, D2D1_POINT_2F m, D2D1_MATRIX_3X2_F* out), (angle, m, out), L"d2d1.dll") {
    const float r = angle * 3.14159265f / 180, c = std::cos(r), s = std::sin(r);
    out->_11 = c; out->_12 = s; out->_21 = -s; out->_22 = c;
    out->_31 = m.x - m.x * c + m.y * s; out->_32 = m.y - m.x * s - m.y * c;
}
FZ_OLD(BOOL, D2D1InvertMatrix, (D2D1_MATRIX_3X2_F* m), (m), L"d2d1.dll") {
    const D2D1_MATRIX_3X2_F a = *m;
    const double det = (double)a._11 * a._22 - (double)a._12 * a._21;
    if (std::fabs(det) < 1e-12) return FALSE;
    m->_11 = (float)(a._22 / det); m->_12 = (float)(-a._12 / det); m->_21 = (float)(-a._21 / det); m->_22 = (float)(a._11 / det);
    m->_31 = -(a._31 * m->_11 + a._32 * m->_21); m->_32 = -(a._31 * m->_12 + a._32 * m->_22);
    return TRUE;
}

// Windows' own looks: XP has none of it
FZ_OLD(HRESULT, DwmSetWindowAttribute, (HWND w, DWORD what, LPCVOID in, DWORD size), (w, what, in, size), L"dwmapi.dll") {
    (void)w; (void)what; (void)in; (void)size;
    return E_NOTIMPL;
}
FZ_OLD(HRESULT, DwmFlush, (), (), L"dwmapi.dll") { return E_NOTIMPL; }
FZ_OLD(HRESULT, SHCreateItemFromParsingName, (PCWSTR path, IBindCtx* ctx, REFIID iid, void** out), (path, ctx, iid, out), L"shell32.dll") {
    (void)path; (void)ctx; (void)iid;
    if (out) *out = nullptr;
    return E_NOTIMPL;
}
#endif
