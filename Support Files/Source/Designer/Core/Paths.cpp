#include "Core/Paths.h"
#include "Core/Trace.h"
#include <windows.h>
#include <vector>

namespace fz::paths {

static std::wstring g_exeDir, g_exePath;

void Init() {
    FZ_TRACE();
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
    g_exePath.assign(buf.data(), n);
    g_exeDir = Parent(g_exePath);
    const wchar_t* subs[] = { L"Interface", L"Icons", L"Data", L"Presets\\Elements", L"Presets\\Store",
                              L"Presets\\Templates", L"Addon\\Formalize_Addon", L"Projects", L"Shared",
                              L"Settings", L"Cache", L"Logs", L"Licenses" };
    for (auto s : subs) EnsureDir(Support(s));
    EnsureDir(Plugins(L"Designer"));
    EnsureDir(Plugins(L"Bridge"));
    EnsureDir(Plugins(L"Addon"));
}

const std::wstring& ExeDir() { return g_exeDir; }
const std::wstring& ExePath() { return g_exePath; }

std::wstring Join(const std::wstring& a, const std::wstring& b) {
    FZ_TRACE();
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

std::wstring Support(const std::wstring& sub) { return Join(Join(g_exeDir, L"Support Files"), sub); }
std::wstring Plugins(const std::wstring& sub) { return Join(Join(g_exeDir, L"Plugins"), sub); }

bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool IsDir(const std::wstring& p) {
    FZ_TRACE();
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool EnsureDir(const std::wstring& p) {
    FZ_TRACE();
    if (p.empty() || IsDir(p)) return true;
    std::wstring parent = Parent(p);
    if (!parent.empty() && parent != p) EnsureDir(parent);
    return CreateDirectoryW(p.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

std::wstring FileName(const std::wstring& p) {
    FZ_TRACE();
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}
std::wstring Stem(const std::wstring& p) {
    FZ_TRACE();
    std::wstring f = FileName(p);
    size_t d = f.find_last_of(L'.');
    return d == std::wstring::npos ? f : f.substr(0, d);
}
std::wstring Parent(const std::wstring& p) {
    FZ_TRACE();
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s);
}

bool ReadFile(const std::wstring& p, std::string& out) {
    FZ_TRACE();
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    out.resize((size_t)size.QuadPart);
    DWORD got = 0;
    BOOL ok = out.empty() ? TRUE : ::ReadFile(h, out.data(), (DWORD)out.size(), &got, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(got);
    return true;
}

// Another program (a virus scanner, the game, a backup) often holds a file for a moment: that is waited out, for up to a
// second, before a file counts as one that can't be written.
bool WaitWhileInUse(int& tries) {
    const DWORD e = GetLastError();
    if ((e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION && e != ERROR_LOCK_VIOLATION && e != ERROR_USER_MAPPED_FILE) || tries >= 12) return false;
    Sleep(static_cast<DWORD>(10 + 13 * tries++));
    return true;
}

bool MoveOver(const std::wstring& from, const std::wstring& to) {
    int tries = 0;
    BOOL moved = FALSE;
    do moved = MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    while (!moved && WaitWhileInUse(tries));
    return moved != FALSE;
}

bool WriteFileAtomic(const std::wstring& p, const std::string& data) {
    FZ_TRACE();
    EnsureDir(Parent(p));
    std::wstring tmp = p + L".fztmp";
    int tries = 0;
    HANDLE h = INVALID_HANDLE_VALUE;
    do h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    while (h == INVALID_HANDLE_VALUE && WaitWhileInUse(tries));
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    BOOL ok = data.empty() ? TRUE : WriteFile(h, data.data(), (DWORD)data.size(), &put, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || put != data.size()) { DeleteFileW(tmp.c_str()); return false; }
    BOOL moved = FALSE;
    do moved = MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    while (!moved && WaitWhileInUse(tries));
    if (!moved) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

bool WriteIfMissing(const std::wstring& p, const std::string& data) {
    FZ_TRACE();
    if (Exists(p)) return true;
    return WriteFileAtomic(p, data);
}

} // namespace fz::paths
