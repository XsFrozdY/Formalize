// The store's signed actions (see Protocol.h).
#include "Core/Clock.h"
#include "Store/Protocol.h"
#include "Core/Json.h"
#include "Core/Trace.h"
#include "Upload/ed25519.h"

namespace fz::store {

const char* kScheme() { FZ_TRACE(); return "formalize-store-v1"; }

bool KnownKind(const std::string& k) {
    FZ_TRACE();
    return k == "upload" || k == "update" || k == "delete" || k == "like" || k == "comment" || k == "report" || k == "appeal" || k == "profile" || k == "view" || k == "download" || k == "rename" || k == "dislike" || k == "visit";
}

std::string SignedText(const Action& a) {
    FZ_TRACE();
    std::string t = std::string(kScheme()) + "\n" + a.kind + "\n" + a.designerId + "\n" + a.publicKey + "\n";
    for (auto& f : a.fields) t += f.first + "=" + std::to_string(f.second.size()) + ":" + f.second + "\n";   // length-prefixed: no field can fake another
    return t + a.nonce + "\n" + a.timestamp + "\n";
}

bool Sign(const upload::InstallIdentity& id, Action& a, std::string& error) {
    FZ_TRACE();
    if (id.seed.size() != 32 || id.publicKey.size() != 32) { error = "no Designer identity"; return false; }
    if (!KnownKind(a.kind)) { error = "unknown action"; return false; }
    for (auto& f : a.fields) {
        if (f.second.size() > 4000 || !upload::ValidUtf8(f.second) || (f.first != "text" && f.first != "attached" && f.second.find('\n') != std::string::npos)) {
            error = "the field \"" + f.first + "\" is too long or not one line";
            return false;
        }
    }
    uint8_t nonce[16];
    if (!upload::SecureRandom(nonce, 16)) { error = "the system random source failed"; return false; }
    a.designerId = id.installId;
    a.publicKey = upload::Hex(id.publicKey);
    a.nonce = upload::Hex(nonce, 16);
    a.timestamp = clock::Synced() ? clock::Utc() : upload::UtcNow();
    std::string text = SignedText(a);
    uint8_t sig[64];
    upload::Ed25519Sign(id.seed.data(), id.publicKey.data(), (const uint8_t*)text.data(), text.size(), sig);
    a.signature = upload::Hex(sig, 64);
    return true;
}

std::string IssueTitle(const Action& a) {
    FZ_TRACE();
    std::string what = a.fields.count("name") ? a.fields.at("name") : a.fields.count("entry") ? a.fields.at("entry") : a.fields.count("user") ? a.fields.at("user") : "";
    std::string t = "[formalize] " + a.kind + (what.empty() ? "" : " " + what);
    for (char& c : t) if (c == '\r' || c == '\n') c = ' ';
    return t.size() > 120 ? t.substr(0, 120) : t;
}

std::string IssueBody(const Action& a) {
    FZ_TRACE();
    Json j = Json::Object();
    j.Set("scheme", kScheme());
    j.Set("kind", a.kind);
    j.Set("designer_id", a.designerId);
    j.Set("public_key", a.publicKey);
    Json f = Json::Object();
    for (auto& kv : a.fields) f.Set(kv.first, kv.second);
    j.Set("fields", f);
    j.Set("nonce", a.nonce);
    j.Set("timestamp", a.timestamp);
    j.Set("signature", a.signature);
    return "<!-- formalize-store-v1 -->\nSent by Formalize Designer. The store's checks handle this issue and close it.\n\n```json\n" + j.Dump(true) + "\n```\n";
}

bool ParseAndVerify(const std::string& body, Action& a, std::string& error) {
    FZ_TRACE();
    if (body.size() > 65536) { error = "the issue is too long"; return false; }
    size_t open = body.find("```json\n"), close = open == std::string::npos ? open : body.find("\n```", open + 8);
    if (body.find("<!-- formalize-store-v1 -->") == std::string::npos || open == std::string::npos || close == std::string::npos) {
        error = "not a Formalize store request";
        return false;
    }
    Json j;
    std::string perr;
    if (!Json::Parse(body.substr(open + 8, close - open - 8), j, &perr) || !j.IsObject()) { error = "the request isn't valid JSON"; return false; }
    if (j.Get("scheme").Str() != kScheme()) { error = "unknown request format"; return false; }
    a = Action{};
    a.kind = j.Get("kind").Str();
    a.designerId = j.Get("designer_id").Str();
    a.publicKey = j.Get("public_key").Str();
    a.nonce = j.Get("nonce").Str();
    a.timestamp = j.Get("timestamp").Str();
    a.signature = j.Get("signature").Str();
    if (!KnownKind(a.kind)) { error = "unknown action \"" + upload::Quote(a.kind) + "\""; return false; }
    for (auto& kv : j.Get("fields").Members()) {
        if (!kv.second.IsString()) { error = "a field isn't text"; return false; }
        a.fields[kv.first] = kv.second.Str();
    }
    upload::Bytes pub, sig;
    if (!upload::FromHex(a.publicKey, pub) || pub.size() != 32 || !upload::FromHex(a.signature, sig) || sig.size() != 64) {
        error = "the signature or key is malformed";
        return false;
    }
    if (upload::DeriveInstallId(pub) != a.designerId) { error = "the Designer ID doesn't belong to the key"; return false; }
    std::string text = SignedText(a);
    if (!upload::Ed25519Verify(pub.data(), (const uint8_t*)text.data(), text.size(), sig.data())) { error = "the signature doesn't match"; return false; }
    return true;
}

std::string Base64(const upload::Bytes& b) {
    FZ_TRACE();
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((b.size() + 2) / 3 * 4);
    for (size_t i = 0; i < b.size(); i += 3) {
        uint32_t v = (uint32_t)b[i] << 16 | (i + 1 < b.size() ? (uint32_t)b[i + 1] << 8 : 0) | (i + 2 < b.size() ? b[i + 2] : 0);
        out += k[v >> 18 & 63];
        out += k[v >> 12 & 63];
        out += i + 1 < b.size() ? k[v >> 6 & 63] : '=';
        out += i + 2 < b.size() ? k[v & 63] : '=';
    }
    return out;
}

bool FromBase64(const std::string& s, upload::Bytes& out) {
    FZ_TRACE();
    out.clear();
    uint32_t v = 0;
    int bits = 0, pad = 0;
    for (char c : s) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
        else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+') d = 62;
        else if (c == '/') d = 63;
        else if (c == '=') { ++pad; continue; }
        else if (c == '\n' || c == '\r' || c == ' ') continue;
        else return false;
        if (pad) return false;
        v = v << 6 | (uint32_t)d;
        bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)(v >> bits & 0xFF)); }
    }
    return pad <= 2;
}

} // namespace fz::store
