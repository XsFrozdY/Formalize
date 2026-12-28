// Windows XP and Vista don't have the encryption (TLS 1.2) that GitHub and the store ask for. There, everything that
// needs it is switched off until TLS 1.2 is proven: the user chooses the folder it is installed in, the folder is
// searched for the files it takes, and then a real TLS 1.2 connection has to work. Two kinds are known:
//   - Windows' own, updated: schannel.dll, secur32.dll, crypt32.dll and winhttp.dll (Windows\System32)
//   - libcurl, 64-bit, with every library it was built with and its list of certificates (ca-bundle.crt or alike)
// The folder is remembered; its files are looked for again at each start.
#pragma once
#include <string>
#include <vector>

namespace fz::tls {

constexpr const wchar_t* kNeeds = L"Needs TLS 1.2, which Windows XP and Vista don't have. If you have it installed on this PC, choose its folder in the Store window.";

bool Old();                    // a Windows without TLS 1.2
bool Locked();                 // Old, and nothing proven yet: what goes online is switched off
bool Unlock(const std::wstring& folder, std::wstring& say);   // searches, connects and remembers; takes a while
void Forget();

// curls: every libcurl with all it takes; curl: the one that lacks least, and what it lacks.
struct Found { std::vector<std::wstring> curls; std::wstring curl, certificates; bool windows = false; std::vector<std::wstring> missing; };
Found Scan(const std::wstring& folder);   // only looks

// Through libcurl instead of Windows, once it was chosen (Core/NetCurl.cpp).
bool ByCurl();
void SetOldForTest(int old);   // 1: like XP with nothing chosen, 2: like XP just started, 0: like this PC again (nothing remembered is touched)

} // namespace fz::tls
