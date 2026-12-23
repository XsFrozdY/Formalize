#include "Platform/FileAssoc.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Render/ImageOut.h"
#include <shlobj.h>
#include <string>
#include <windows.h>

namespace fz::fileassoc {

namespace {
struct Ext { const wchar_t* ext; const wchar_t* progId; const wchar_t* desc; bool opens; };
const Ext kExts[] = {
    { L".fpf", L"Formalize.Project", L"Formalize Project File", true },
    { L".fbf", L"Formalize.Bridge", L"Formalize Bridge File", false },
    { L".faf", L"Formalize.Addon", L"Formalize Addon File", false },
    { L".fdpi", L"Formalize.DesignerPlugin", L"Formalize Designer Plugin", false },
    { L".fbpi", L"Formalize.BridgePlugin", L"Formalize Bridge Plugin", false },
    { L".fapi", L"Formalize.AddonPlugin", L"Formalize Addon Plugin", false },
};

bool SetValue(const std::wstring& key, const wchar_t* name, const std::wstring& value) {
    FZ_TRACE();
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    LONG r = RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}
std::wstring GetValue(const std::wstring& key) {
    FZ_TRACE();
    wchar_t buf[1024];
    DWORD sz = sizeof buf;
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, buf, &sz) != ERROR_SUCCESS) return L"";
    return buf;
}
} // namespace

bool IsRegistered() {
    FZ_TRACE();
    std::wstring cmd = GetValue(L"Software\\Classes\\Formalize.Project\\shell\\open\\command");
    return !cmd.empty() && cmd.find(paths::ExePath()) != std::wstring::npos;
}

bool Register() {
    FZ_TRACE();
    std::wstring icons = paths::Support(L"Icons");
    paths::EnsureDir(icons);
    std::wstring exe = paths::ExePath();
    bool ok = true;
    for (const Ext& e : kExts) {
        std::wstring cls = std::wstring(L"Software\\Classes\\") + e.progId;
        const std::wstring name = std::wstring(L"file_") + (e.ext + 1);   // each kind of file its own icon
        const std::wstring fileIco = paths::Join(icons, name + L".ico");
        imageout::SvgToIco(Narrow(name), fileIco);
        ok &= SetValue(std::wstring(L"Software\\Classes\\") + e.ext, nullptr, e.progId);
        ok &= SetValue(cls, nullptr, e.desc);
        ok &= SetValue(cls + L"\\DefaultIcon", nullptr, L"\"" + fileIco + L"\"");
        if (e.opens) ok &= SetValue(cls + L"\\shell\\open\\command", nullptr, L"\"" + exe + L"\" \"%1\"");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return ok;
}

bool Unregister() {
    FZ_TRACE();
    bool ok = true;
    for (const Ext& e : kExts) {
        std::wstring ext = std::wstring(L"Software\\Classes\\") + e.ext;
        if (GetValue(ext) == e.progId) RegDeleteTreeW(HKEY_CURRENT_USER, ext.c_str());
        LONG r = RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\") + e.progId).c_str());
        if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) ok = false;
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return ok;
}

} // namespace fz::fileassoc
