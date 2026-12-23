// The background download (see Fetch.h).
#include "Store/Fetch.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <mutex>
#include <windows.h>

namespace fz::store {

namespace {
std::mutex g_lock;
std::string g_way;

long long SizeOf(const std::wstring& path) {
    FZ_TRACE();
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((long long)d.nFileSizeHigh << 32) | d.nFileSizeLow;
}

// This program's environment with the script's few values added (they never pass a command line, so
// nothing in them can be read as a command).
std::wstring Environment(const std::vector<std::pair<std::wstring, std::wstring>>& add) {
    FZ_TRACE();
    std::wstring out;
    if (wchar_t* all = GetEnvironmentStringsW()) {
        for (const wchar_t* p = all; *p; p += wcslen(p) + 1) if (_wcsnicmp(p, L"FZ_GET_", 7) != 0) out.append(p).push_back(L'\0');
        FreeEnvironmentStringsW(all);
    }
    for (auto& a : add) out.append(a.first + L"=" + a.second).push_back(L'\0');
    out.push_back(L'\0');
    return out;
}

// -1: the script couldn't run here.
int RunScript(const std::string& url, const std::wstring& out, long long size, long long most,
              const std::function<void(const net::Progress&)>& progress, std::atomic<bool>* cancel) {
    FZ_TRACE();
    const std::wstring bat = paths::Support(L"Data\\get_file.bat");
    if (!paths::Exists(bat)) return -1;
    wchar_t sys[MAX_PATH];
    if (!GetSystemDirectoryW(sys, MAX_PATH)) return -1;
    std::wstring env = Environment({ { L"FZ_GET_BAT", bat }, { L"FZ_GET_URL", Widen(url) }, { L"FZ_GET_OUT", out },
                                     { L"FZ_GET_MOST", std::to_wstring(most) },
                                     { L"FZ_GET_PROTO", url.rfind("http://127.0.0.1", 0) == 0 ? L"=http" : L"=https" } });
    std::wstring line = L"\"" + std::wstring(sys) + L"\\cmd.exe\" /d /s /c \"\"%FZ_GET_BAT%\"\"";
    STARTUPINFOW si{ sizeof si };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    // the job ends the script and what it started together, also when the Designer closes
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, env.data(), paths::Parent(out).c_str(), &si, &pi)) {
        if (job) CloseHandle(job);
        return -1;
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    const ULONGLONG start = GetTickCount64();
    DWORD code = 1;
    while (WaitForSingleObject(pi.hProcess, 80) == WAIT_TIMEOUT) {
        if (cancel && *cancel) { if (job) TerminateJobObject(job, 91); else TerminateProcess(pi.hProcess, 91); WaitForSingleObject(pi.hProcess, 2000); break; }
        if (!progress) continue;
        net::Progress p;
        p.done = SizeOf(out);
        p.total = size > 0 ? size : -1;
        p.bytesPerSecond = (double)p.done * 1000.0 / (double)std::max<ULONGLONG>(1, GetTickCount64() - start);
        progress(p);
    }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (job) CloseHandle(job);
    return code == 90 ? -1 : (int)code;   // 90: Windows' own curl isn't there
}
} // namespace

const std::string& LastWay() { FZ_TRACE(); return g_way; }

bool PlainUrl(const std::string& url) {
    FZ_TRACE();
    if (url.rfind("https://", 0) != 0 && url.rfind("http://127.0.0.1:", 0) != 0) return false;
    for (char c : url) if (!std::isalnum((unsigned char)c) && !std::strchr(":/._-", c)) return false;
    return url.find("..") == std::string::npos;
}

bool GetFile(const std::string& url, long long size, long long most, std::string& data, std::string& error,
             const std::function<void(const net::Progress&)>& progress, std::atomic<bool>* cancel) {
    FZ_TRACE();
    if (!PlainUrl(url)) { error = "a bad store address"; return false; }
    static std::atomic<int> n{ 0 };
    const std::wstring dir = paths::Support(L"Downloads"), out = paths::Join(dir, L"get_" + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(++n) + L".part");
    paths::EnsureDir(dir);
    DeleteFileW(out.c_str());
    const int code = RunScript(url, out, size, most, progress, cancel);
    if (cancel && *cancel) { DeleteFileW(out.c_str()); error = "cancelled"; return false; }
    if (code >= 0) {
        { std::lock_guard<std::mutex> l(g_lock); g_way = "script"; }
        const bool ok = code == 0 && SizeOf(out) <= most && paths::ReadFile(out, data);
        DeleteFileW(out.c_str());
        if (ok) { if (progress) { net::Progress p; p.done = p.total = (long long)data.size(); progress(p); } return true; }
        error = code == 22 ? "the store doesn't have this file (any more)" : code == 63 ? "the file is larger than allowed"
              : code == 6 || code == 7 || code == 28 ? "GitHub couldn't be reached" : "the download script stopped (" + std::to_string(code) + ")";
        return false;
    }
    DeleteFileW(out.c_str());
    { std::lock_guard<std::mutex> l(g_lock); g_way = "designer"; }
    net::Request r;
    r.url = url;
    r.cancel = cancel;
    r.onProgress = progress;
    r.maxBytes = most;
    net::Response res = net::Send(r);
    if (!res.Ok()) { error = res.error; return false; }
    data = std::move(res.body);
    return true;
}

} // namespace fz::store
