// Store signatures (checklist 0.10 "Signatures tie it together").
//
// The store gate signs every entry it approves with the store's Ed25519 key (a GitHub secret,
// STORE_SIGN_KEY, handed to the checker as FZ_STORE_SIGN_KEY: the key file `--upload keygen`
// writes). Next to package.zip it writes signature.json:
//   { "format": "formalize-store-signature-1", "key": "<public key hex>",
//     "package": "<sig of fz-entry-v1\n<entry>\n<sha512 of package.zip>>",
//     "code":    { "<sha512 of the code>": "<sig of fz-code-v1\n<entry>\n<sha512>>" },
//     "plugins": { "<file>": { "sha512": "...", "sig": "<sig of fz-plugin-v1\n<entry>\n<file>\n<sha512>>" } } }
// The Designer checks the package and plugin signatures before it installs anything (the
// store's public key ships as Support Files\Data\store_sign.pub), and writes each Custom Code
// layer's signature into the export, where the addon checks it again before running the code
// (Verify.lua). A forked Designer can skip its own checks, but it can't make a signature.
#pragma once
#include "Upload/common.h"
#include <string>

namespace fz { class Json; }

namespace fz::store::sign {

std::string EntryMessage(const std::string& entry, const std::string& packageSha);
std::string CodeMessage(const std::string& entry, const std::string& codeSha);
std::string PluginMessage(const std::string& entry, const std::string& file, const std::string& sha);
// SHA-512 (hex) of Custom Code as the addon sees it: UTF-8, line ends as "\n".
std::string CodeSha(const std::string& code);

// The gate's key, from FZ_STORE_SIGN_KEY; false when the store isn't set up to sign.
bool GateKey(upload::Bytes& seed, upload::Bytes& publicKey);
std::string SignHex(const upload::Bytes& seed, const upload::Bytes& publicKey, const std::string& msg);

// The store's public key (Support Files\Data\store_sign.pub); false when none ships yet.
bool StoreKey(upload::Bytes& publicKey);
bool VerifyHex(const upload::Bytes& publicKey, const std::string& msg, const std::string& sigHex);

// A downloaded entry's signature.json is good: its key is the store's and the package
// signature checks. error says why not.
bool CheckEntry(const Json& sig, const upload::Bytes& storeKey, const std::string& entry, const std::string& packageSha, std::string& error);

// The store's signature for this code, from the installed entries (Support Files\Downloads\
// <entry>\signature.json). false: the code isn't from the store (or was changed).
bool SignedCode(const std::string& codeUtf8, std::string& entry, std::string& sigHex);

} // namespace fz::store::sign
