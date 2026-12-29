// Every path is worked out at runtime from where the .exe is (checklist 0.4).
#pragma once
#include <string>

namespace fz::paths {

void Init();                              // call once at start
const std::wstring& ExeDir();             // folder holding "Formalize Designer.exe"
const std::wstring& ExePath();
std::wstring Support(const std::wstring& sub = L"");   // "Support Files\<sub>"
std::wstring Plugins(const std::wstring& sub = L"");   // "Plugins\<sub>"
std::wstring Join(const std::wstring& a, const std::wstring& b);
bool Exists(const std::wstring& p);
bool IsDir(const std::wstring& p);
bool EnsureDir(const std::wstring& p);   // creates every missing level
std::wstring FileName(const std::wstring& p);
std::wstring Stem(const std::wstring& p);
std::wstring Parent(const std::wstring& p);

bool ReadFile(const std::wstring& p, std::string& out);
// Writes through a temporary file and swaps it in, so a failed write keeps the old file.
bool WaitWhileInUse(int& tries);   // after a failed file call: true = another program holds it, waited a moment, try again
bool MoveOver(const std::wstring& from, const std::wstring& to);   // replaces `to`, waiting while it is in use
bool WriteFileAtomic(const std::wstring& p, const std::string& data);
// Writes only when the file doesn't exist yet (defaults never overwrite user files).
bool WriteIfMissing(const std::wstring& p, const std::string& data);

} // namespace fz::paths
