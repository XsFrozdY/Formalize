// Store signatures (see Signing.h).
#include "Store/Signing.h"
#include "Core/Installed.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Upload/ed25519.h"
#include "Upload/manifest.h"
#include "Upload/sha512.h"
#include <cstdlib>
#include <windows.h>

namespace fz::store::sign {

std::string EntryMessage(const std::string& entry, const std::string& sha) { FZ_TRACE(); return "fz-entry-v1\n" + entry + "\n" + sha; }
std::string CodeMessage(const std::string& entry, const std::string& sha) { FZ_TRACE(); return "fz-code-v1\n" + entry + "\n" + sha; }
std::string PluginMessage(const std::string& entry, const std::string& file, const std::string& sha) {
    FZ_TRACE();
    return "fz-plugin-v1\n" + entry + "\n" + file + "\n" + sha;
}

std::string CodeSha(const std::string& code) {
    FZ_TRACE();
    std::string c;
    c.reserve(code.size());
    for (size_t i = 0; i < code.size(); ++i) {
        if (code[i] == '\r' && i + 1 < code.size() && code[i + 1] == '\n') continue;
        c += code[i];
    }
    return upload::Sha512Hex(upload::Bytes(c.begin(), c.end()));
}

bool GateKey(upload::Bytes& seed, upload::Bytes& publicKey) {
    FZ_TRACE();
    wchar_t buf[2048];
    DWORD n = GetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", buf, 2048);
    if (n == 0 || n >= 2048) return false;
    upload::SigningKey k;
    std::string err;
    if (!upload::ParseSigningKey(Narrow(std::wstring(buf, n)), k, err)) return false;
    seed = k.seed;
    publicKey = k.publicKey;
    SecureZeroMemory(buf, sizeof buf);
    return true;
}

std::string SignHex(const upload::Bytes& seed, const upload::Bytes& publicKey, const std::string& msg) {
    FZ_TRACE();
    uint8_t sig[64];
    upload::Ed25519Sign(seed.data(), publicKey.data(), (const uint8_t*)msg.data(), msg.size(), sig);
    return upload::Hex(sig, 64);
}

bool StoreKey(upload::Bytes& publicKey) {
    FZ_TRACE();
    std::string text, err;
    if (!paths::ReadFile(paths::Support(L"Data\\store_sign.pub"), text)) return false;
    return upload::ParsePublicKey(text, publicKey, err) && publicKey.size() == 32;
}

bool VerifyHex(const upload::Bytes& publicKey, const std::string& msg, const std::string& sigHex) {
    FZ_TRACE();
    upload::Bytes sig;
    if (publicKey.size() != 32 || !upload::FromHex(sigHex, sig) || sig.size() != 64) return false;
    return upload::Ed25519Verify(publicKey.data(), (const uint8_t*)msg.data(), msg.size(), sig.data());
}

bool CheckEntry(const Json& sig, const upload::Bytes& storeKey, const std::string& entry, const std::string& packageSha, std::string& error) {
    FZ_TRACE();
    if (sig.Get("format").Str() != "formalize-store-signature-1") { error = "the store didn't sign this entry"; return false; }
    if (ToLower(sig.Get("key").Str()) != upload::Hex(storeKey)) { error = "the entry is signed with a key that isn't the store's"; return false; }
    if (!VerifyHex(storeKey, EntryMessage(entry, packageSha), sig.Get("package").Str())) { error = "the store's signature doesn't match the package"; return false; }
    return true;
}

bool SignedCode(const std::string& code, std::string& entry, std::string& sigHex) {
    FZ_TRACE();
    upload::Bytes key;
    if (!StoreKey(key)) return false;
    const std::string sha = CodeSha(code);
    for (auto& it : installed::List("store")) {
        std::string text;
        Json j;
        if (!paths::ReadFile(paths::Join(Widen(it.folder), L"signature.json"), text) || !Json::Parse(text, j)) continue;
        const std::string s = j.Get("code").Get(sha).Str();
        if (!s.empty() && ToLower(j.Get("key").Str()) == upload::Hex(key) && VerifyHex(key, CodeMessage(it.id, sha), s)) {
            entry = it.id;
            sigHex = s;
            return true;
        }
    }
    return false;
}

} // namespace fz::store::sign
