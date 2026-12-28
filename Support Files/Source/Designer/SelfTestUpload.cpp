// Self-test steps (--selftest) for upload security (checklist 1.12): the crypto vectors, the
// policy being up to date, every shipped design and Store package accepted and rebuilt the same,
// a corpus of hostile files refused for the right reason, the chained audit log, release
// signing and the install identity.
#include "SelfTestKit.h"
#include "Store/Refresh.h"
#include "Upload/ed25519.h"
#include "Upload/manifest.h"
#include "Core/Json.h"
#include "Core/Installed.h"
#include "Core/Net.h"
#include "Store/Package.h"
#include "Store/Protocol.h"
#include "Store/Signing.h"
#include "Store/Client.h"
#include "Store/Batch.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/CheckDesign.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/Presets.h"
#include "Upload/identity.h"
#include "Upload/LocalScan.h"
#include "Upload/PolicyGen.h"
#include "Upload/policy.h"
#include "Upload/selftest.h"
#include "Upload/sha512.h"
#include "Upload/UploadCli.h"
#include "Upload/validate.h"
#include "Upload/zip.h"
#include <algorithm>
#include <filesystem>
#include <windows.h>

namespace fz::selftest::kit {

namespace {

upload::Policy g_policy;
bool g_policyOk = false;

upload::Bytes ToBytes(const std::string& s) { FZ_TRACE(); return upload::Bytes(s.begin(), s.end()); }

std::string Folder() {
    FZ_TRACE();
    std::wstring f = paths::Join(S.folder, L"Upload");
    paths::EnsureDir(f);
    return Narrow(f);
}

// A small design with one Component; props is the inside of its "props" object.
std::string Doc(const std::string& props, const std::string& top = "", const std::string& point = "{\"p\":[10,10]}") {
    FZ_TRACE();
    return "{" + top + "\"format\":\"Formalize Project File\",\"version\":1,\"screen\":{\"res\":1080,\"aspect\":\"16:9\",\"width\":1920,\"height\":1080},"
           "\"tree\":[{\"id\":\"Wd000001\",\"level\":\"widget\",\"name\":\"W\",\"frameType\":\"Custom Element\",\"children\":["
           "{\"id\":\"Cp000001\",\"level\":\"component\",\"kind\":\"visual\",\"name\":\"C\",\"props\":{" + props + "},"
           "\"shape\":{\"points\":[{\"p\":[0,0]},{\"p\":[10,0]}," + point + "],\"closed\":true,\"fillOn\":true,\"fill\":\"#FF0000\"}}]}]}";
}

} // namespace

// Runs a program hidden with its output in a file; returns the exit code (-1: didn't start, -2: timed out).
std::wstring Root() {
    FZ_TRACE();
    std::wstring at = paths::Support();
    for (int up = 0; up < 6; ++up) {
        at = paths::Parent(at);
        if (paths::Exists(paths::Join(at, L"Build\\Tools\\lua.exe"))) return at;
    }
    return paths::Parent(paths::Parent(paths::Support()));
}

int RunToFile(const std::wstring& exe, const std::wstring& args, const std::wstring& outFile) {
    FZ_TRACE();
    SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE };
    HANDLE out = CreateFileW(outFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return -1;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = si.hStdError = out;
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + exe + L"\" " + args;
    int rc = -1;
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(pi.hProcess, &code);
            rc = (int)code;
        } else {
            TerminateProcess(pi.hProcess, 1);
            rc = -2;
        }
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    CloseHandle(out);
    return rc;
}

std::vector<int> RunManyToFiles(const std::wstring& exe, const std::vector<RunJob>& jobs, const std::wstring& label) {
    FZ_TRACE();
    std::vector<int> rc(jobs.size(), -1);
    struct Live { size_t job; HANDLE proc, out; ULONGLONG started; };
    std::vector<Live> live;
    SYSTEM_INFO si{}; GetSystemInfo(&si);
    const size_t width = std::max<size_t>(2, si.dwNumberOfProcessors);
    size_t next = 0, done = 0;
    auto title = [&] { SetTitleProgress(label + L" " + std::to_wstring(done) + L" of " + std::to_wstring(jobs.size())); };
    title();
    while (done < jobs.size()) {
        while (next < jobs.size() && live.size() < width) {
            const RunJob& j = jobs[next];
            SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE };
            HANDLE out = CreateFileW(j.outFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            STARTUPINFOW st{}; st.cb = sizeof st;
            st.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; st.wShowWindow = SW_HIDE;
            st.hStdOutput = st.hStdError = out;
            PROCESS_INFORMATION pi{};
            std::wstring cmd = L"\"" + exe + L"\" " + j.args;
            if (out != INVALID_HANDLE_VALUE &&
                CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &st, &pi)) {
                CloseHandle(pi.hThread);
                live.push_back({ next, pi.hProcess, out, GetTickCount64() });
            } else {
                if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
                ++done;
            }
            ++next;
        }
        if (live.empty()) continue;
        std::vector<HANDLE> hs;
        for (auto& l : live) hs.push_back(l.proc);
        const DWORD w = WaitForMultipleObjects((DWORD)hs.size(), hs.data(), FALSE, 1000);
        for (size_t i = 0; i < live.size();) {
            Live& l = live[i];
            const bool ended = WaitForSingleObject(l.proc, 0) == WAIT_OBJECT_0;
            const bool late = !ended && GetTickCount64() - l.started > 60000;
            if (!ended && !late) { ++i; continue; }
            if (late) { TerminateProcess(l.proc, 1); rc[l.job] = -2; }
            else { DWORD code = 0; GetExitCodeProcess(l.proc, &code); rc[l.job] = (int)code; }
            CloseHandle(l.proc); CloseHandle(l.out);
            live.erase(live.begin() + i);
            ++done;
            title();
        }
        (void)w;
    }
    return rc;
}

namespace {

} // namespace

void AddUploadSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    // 0.10 Signatures: the gate signs an approved entry (package, Custom Code, plugins) with the
    // store key; the Designer installs it only when the store's signature checks, puts its signed
    // plugin in place, and writes the code's signature into the export; the addon's own Lua
    // Ed25519 checks a signature the C++ made, runs the signed code and refuses it once changed.
    st.push_back([] {
        namespace fsys = std::filesystem;
        const std::wstring root = paths::Join(S.folder, L"Signatures");
        std::error_code ec;
        fsys::remove_all(root, ec);
        const std::string storeDir = Narrow(paths::Join(root, L"store")), adminDir = Narrow(paths::Join(root, L"admin"));
        fsys::create_directories(fsys::u8path(adminDir), ec);
        const upload::Policy* pol = upload::LocalPolicy();
        if (!pol) { Check(false, "Store signatures (no policy)"); return; }
        std::string trail;
        // the store's key: the gate gets it the way GitHub hands it the secret
        upload::SigningKey key;
        std::string err;
        upload::GenerateSigningKey(key, err);
        SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", Widen(upload::SigningKeyJson(key)).c_str());
        const std::string code = "frame:SetText(\"signed\")";
        const std::wstring pkgDir = paths::Join(root, L"pkg");
        paths::EnsureDir(pkgDir);
        paths::WriteFileAtomic(paths::Join(pkgDir, L"design.fpf"), Doc("\"role\":\"custom\",\"custom.code\":\"frame:SetText(\\\"signed\\\")\""));
        paths::WriteFileAtomic(paths::Join(pkgDir, L"FzSigTest.fapi"), "local x = 1\nreturn x\n");
        upload::Bytes pkg = store::ZipPackage(pkgDir);
        upload::InstallIdentity A;
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id_alice")), A, err);
        store::Action a;
        a.kind = "upload";
        a.fields = { { "name", "Signed One" }, { "sha512", upload::Sha512Hex(pkg) }, { "bytes", std::to_string(pkg.size()) }, { "gist", "g1" } };
        store::Sign(A, a, err);
        store::Issue is;
        is.number = 1; is.login = "alice"; is.body = store::IssueBody(a); is.gistOwner = "alice"; is.packageBase64 = store::Base64(pkg);
        auto o = store::RunBatch({ is }, storeDir, adminDir, *pol, TestNow()).outcomes;
        SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", nullptr);
        const bool filed = o.size() == 1 && o[0].accepted;
        if (!filed) trail += "gate: " + (o.empty() ? std::string("nothing") : o[0].comment) + "; ";
        const std::string id = "e1";
        std::string sigText, zipText;
        paths::ReadFile(Widen(storeDir) + L"\\entries\\e1\\signature.json", sigText);
        paths::ReadFile(Widen(storeDir) + L"\\entries\\e1\\package.zip", zipText);
        Json sig;
        Json::Parse(sigText, sig);
        const std::string zipSha = upload::Sha512Hex(upload::Bytes(zipText.begin(), zipText.end()));
        std::string why;
        const bool gateSigned = store::sign::CheckEntry(sig, key.publicKey, id, zipSha, why) &&
                                store::sign::VerifyHex(key.publicKey, store::sign::CodeMessage(id, store::sign::CodeSha(code)), sig.Get("code").Get(store::sign::CodeSha(code)).Str()) &&
                                !sig.Get("plugins").Get("FzSigTest.fapi").Get("sig").Str().empty();
        if (!gateSigned) trail += "gate signature: " + why + " " + sigText.substr(0, 200) + "; ";
        // the Designer, with the store's key shipped
        const std::wstring pubFile = paths::Support(L"Data\\store_sign.pub");
        std::string pubBefore;
        const bool hadPub = paths::ReadFile(pubFile, pubBefore);
        paths::WriteFileAtomic(pubFile, upload::Hex(key.publicKey) + "\n");
        bool forge = false;
        std::string forged = sigText;
        {
            auto at = forged.find("\"package\": \"");
            if (at != std::string::npos) forged[at + 12] = forged[at + 12] == '0' ? '1' : '0';
        }
        net::TestServer srv([&](const std::string&, const std::string& path, const std::string&, int& status, std::string& reply,
                                std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            const std::string b = "/S/store/main/";
            if (path == b + "store/entries/e1/package.zip") reply = zipText;
            else if (path == b + "store/entries/e1/signature.json") reply = forge ? forged : sigText;
            else { status = 404; reply = "{}"; }
        });
        store::Config cfg;
        cfg.repo = "S/store"; cfg.branch = "main";
        cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(srv.Port());
        store::SetConfigForTest(&cfg);
        store::Entry e;
        e.id = id; e.name = "Signed One"; e.section = "UI"; e.sha512 = zipSha; e.package = "store/entries/e1/package.zip";
        const std::wstring plugin = paths::Join(paths::Plugins(L"Addon"), L"FzSigTest.fapi");
        DeleteFileW(plugin.c_str());
        forge = true;
        std::string dlErr1, dlErr2;
        const bool refused = !store::Download(e, dlErr1) && dlErr1.find("signature") != std::string::npos && !paths::Exists(plugin);
        forge = false;
        const bool installed = store::Download(e, dlErr2) && paths::Exists(plugin) && paths::Exists(paths::Support(L"Downloads\\e1\\signature.json"));
        store::SetConfigForTest(nullptr);
        if (!refused) trail += "forged: " + dlErr1 + "; ";
        if (!installed) trail += "install: " + dlErr2 + "; ";
        std::string entry, codeSig, e2, s2;
        const bool found = store::sign::SignedCode(code, entry, codeSig) && entry == id;
        const bool changed = !store::sign::SignedCode(code + " ", e2, s2);
        if (!found) trail += "export doesn't find the signed code; ";
        if (!changed) trail += "changed code still signed; ";
        // the addon: its Lua Ed25519 against the C++ signature, and the sandbox running signed code
        bool luaOk = true;
        const std::wstring rootDir = Root();
        const std::wstring lua = paths::Join(rootDir, L"Build\\Tools\\lua.exe");
        if (paths::Exists(lua) && found) {
            const std::wstring msgFile = paths::Join(root, L"msg.bin"), fixture = paths::Join(root, L"signed.txt"), out1 = paths::Join(root, L"verify.txt"),
                               out2 = paths::Join(root, L"sandbox.txt");
            paths::WriteFileAtomic(msgFile, store::sign::CodeMessage(id, store::sign::CodeSha(code)));
            paths::WriteFileAtomic(fixture, upload::Hex(key.publicKey) + "\n" + id + "\n" + codeSig + "\n" + code);
            int r1 = RunToFile(lua, L"\"" + paths::Join(rootDir, L"Build\\Test\\lua\\check_verify.lua") + L"\" \"" + paths::Support(L"Addon\\Formalize_Addon\\Verify.lua") +
                                        L"\" \"" + Widen(upload::Sha512Hex(upload::Bytes(200, 'a'))) + L"\" " + Widen(upload::Hex(key.publicKey)) + L" \"" + msgFile + L"\" " + Widen(codeSig),
                               out1);
            int r2 = RunToFile(lua, L"\"" + paths::Join(rootDir, L"Build\\Test\\lua\\check_sandbox.lua") + L"\" \"" + paths::Support(L"Addon\\Formalize_Addon\\Sandbox.lua") +
                                        L"\" \"" + fixture + L"\"", out2);
            std::string t1, t2;
            paths::ReadFile(out1, t1);
            paths::ReadFile(out2, t2);
            luaOk = r1 == 0 && r2 == 0 && t1.find("made by the Designer's C++ code") != std::string::npos && t2.find("changed store code doesn't run") != std::string::npos;
            if (!luaOk) {
                trail += "lua rc=" + std::to_string(r1) + "," + std::to_string(r2) + " ";
                for (auto& l : Split(t1 + "\n" + t2, '\n')) if (l.rfind("FAIL", 0) == 0) trail += l + "; ";
            }
        }
        // the user's own files come back as they were
        if (hadPub) paths::WriteFileAtomic(pubFile, pubBefore); else DeleteFileW(pubFile.c_str());
        DeleteFileW(plugin.c_str());
        installed::Remove("store", id);
        fsys::remove_all(fsys::path(paths::Support(L"Downloads\\e1")), ec);
        Check(filed && gateSigned && refused && installed && found && changed && luaOk,
              "Store signatures: the gate signs entries, code and plugins; the Designer installs only what the store signed; the addon checks signed code", trail);
    });

    // 0.10 the scheduled refresh: verified sources only (pinned SHA-512, Ed25519), merged into a new
    // live policy version signed by the store key; the whole store swept against it over two runs
    // (a known-malicious package: deleted, login and Designer ID banned for good; a newly blocked
    // name: pulled for review); a Designer fetches the signed policy and its addon gets the rules.
    st.push_back([] {
        namespace fsys = std::filesystem;
        const std::wstring root = paths::Join(S.folder, L"Refresh");
        std::error_code ec;
        fsys::remove_all(root, ec);
        const std::string storeDir = Narrow(paths::Join(root, L"store")), adminDir = Narrow(paths::Join(root, L"admin"));
        fsys::create_directories(fsys::u8path(adminDir), ec);
        const upload::Policy* pol = upload::LocalPolicy();
        if (!pol) { Check(false, "Store refresh (no policy)"); return; }
        std::string trail, err;
        upload::SigningKey key, feedKey;
        upload::GenerateSigningKey(key, err);
        upload::GenerateSigningKey(feedKey, err);
        SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", Widen(upload::SigningKeyJson(key)).c_str());
        upload::InstallIdentity A;
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id_alice")), A, err);
        // three entries: plain, one using UnitName (fine today), one that will turn out malicious
        auto pack = [&](const wchar_t* name, const std::string& props, const std::string& tag) {
            const std::wstring dir = paths::Join(root, name);
            paths::EnsureDir(dir);
            std::string d = Doc(props);
            for (const char* id : { "Wd000001", "Cp000001" }) {
                std::string to = std::string(id).substr(0, 2) + tag;
                for (size_t at; (at = d.find(id)) != std::string::npos;) d.replace(at, 8, to);
            }
            paths::WriteFileAtomic(paths::Join(dir, L"design.fpf"), d);
            return store::ZipPackage(dir);
        };
        std::vector<upload::Bytes> pkgs = { pack(L"p1", "\"role\":\"custom\",\"custom.code\":\"frame:SetText('one')\"", "aaaaaa"),
                                            pack(L"p2", "\"role\":\"custom\",\"custom.code\":\"frame:SetText(UnitName('player'))\"", "bbbbbb"),
                                            pack(L"p3", "\"role\":\"custom\",\"custom.code\":\"frame:SetText('three')\"", "cccccc") };
        std::vector<store::Issue> issues;
        for (size_t i = 0; i < pkgs.size(); ++i) {
            store::Action a;
            a.kind = "upload";
            a.fields = { { "name", "Entry " + std::to_string(i + 1) }, { "sha512", upload::Sha512Hex(pkgs[i]) }, { "bytes", std::to_string(pkgs[i].size()) },
                         { "gist", "g" + std::to_string(i) } };
            store::Sign(A, a, err);
            store::Issue is;
            is.number = (int)i + 1; is.login = "alice"; is.body = store::IssueBody(a); is.gistOwner = "alice"; is.packageBase64 = store::Base64(pkgs[i]);
            issues.push_back(is);
        }
        auto o = store::RunBatch(issues, storeDir, adminDir, *pol, TestNow()).outcomes;
        int accepted = 0;
        for (auto& x : o) if (x.accepted) ++accepted; else trail += "upload: " + x.comment + "; ";
        std::string zip3;
        paths::ReadFile(Widen(storeDir) + L"\\entries\\e3\\package.zip", zip3);
        const std::string bad = upload::Sha512Hex(upload::Bytes(zip3.begin(), zip3.end()));
        // the sources
        const std::string names = "# blocked names\nUnitName\n", hashes = "# known bad\n" + bad + "\n", evil = "loadstring\n";
        uint8_t sig[64];
        upload::Ed25519Sign(feedKey.seed.data(), feedKey.publicKey.data(), (const uint8_t*)hashes.data(), hashes.size(), sig);
        const std::string hashSig = upload::Hex(sig, 64);
        if (!store::sign::VerifyHex(feedKey.publicKey, hashes, hashSig)) trail += "own feed signature doesn't verify; ";
        net::TestServer srv([&](const std::string&, const std::string& path, const std::string&, int& status, std::string& reply,
                                std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            if (path == "/names.txt") reply = names;
            else if (path == "/hashes.txt") reply = hashes;
            else if (path == "/hashes.sig") reply = hashSig + "\n";
            else if (path == "/evil.txt") reply = evil;
            else if (path == "/evil.sha512") reply = std::string(128, '0') + "  evil.txt\n";
            else if (path == "/policy.json" || path == "/policy.sig") {
                std::string f;
                paths::ReadFile(Widen(storeDir) + (path == "/policy.json" ? L"\\policy.json" : L"\\policy.sig"), f);
                reply = f;
            } else { status = 404; reply = "{}"; }
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(srv.Port());
        paths::WriteFileAtomic(Widen(adminDir) + L"\\feeds.json",
            "{\"sources\":[{\"name\":\"names\",\"url\":\"" + base + "/names.txt\",\"kind\":\"denied_names\",\"sha512\":\"" +
            upload::Sha512Hex(upload::Bytes(names.begin(), names.end())) + "\"},"
            "{\"name\":\"hashes\",\"url\":\"" + base + "/hashes.txt\",\"kind\":\"bad_hashes\",\"pub\":\"" + upload::Hex(feedKey.publicKey) + "\",\"sig_url\":\"" + base + "/hashes.sig\"},"
            "{\"name\":\"tampered\",\"url\":\"" + base + "/evil.txt\",\"kind\":\"denied_text\",\"sha512_url\":\"" + base + "/evil.sha512\"},"
            "{\"name\":\"unverified\",\"url\":\"" + base + "/evil.txt\",\"kind\":\"denied_text\"}]}");
        std::string shipped;
        paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), shipped);
        store::RefreshResult rr = store::RefreshPolicy(storeDir, adminDir, shipped, TestNow(3600));
        SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", nullptr);
        upload::Policy live;
        std::string liveText, liveSig;
        paths::ReadFile(Widen(storeDir) + L"\\policy.json", liveText);
        paths::ReadFile(Widen(storeDir) + L"\\policy.sig", liveSig);
        while (!liveSig.empty() && (liveSig.back() == '\n' || liveSig.back() == '\r')) liveSig.pop_back();
        upload::ParsePolicy(liveText, live, err);
        const bool refreshed = rr.ok && rr.changed && rr.sourcesUsed == 2 && rr.sourcesSkipped == 2 && rr.newBadHashes == 1 &&
                               live.version == rr.version && live.version.rfind(pol->version + "+", 0) == 0 && live.code.deniedNames.count("UnitName") &&
                               std::find(live.code.deniedText.begin(), live.code.deniedText.end(), "loadstring") == live.code.deniedText.end() &&
                               store::sign::VerifyHex(key.publicKey, store::PolicyMessage(upload::Sha512Hex(upload::Bytes(liveText.begin(), liveText.end()))), liveSig);
        if (!refreshed) trail += "refresh: " + rr.log + "; ";
        std::string malicious;
        paths::ReadFile(Widen(adminDir) + L"\\malicious.txt", malicious);
        const bool listed = malicious.find(bad) != std::string::npos;
        // the sweep, two entries per run
        store::SweepResult s1 = store::Sweep(storeDir, adminDir, live, TestNow(3600), 2);
        store::SweepResult s2 = store::Sweep(storeDir, adminDir, live, TestNow(3900), 2);
        store::SweepResult s3 = store::Sweep(storeDir, adminDir, live, TestNow(4200), 2);
        Json bans;
        Json::Parse([&] { std::string b; paths::ReadFile(Widen(adminDir) + L"\\bans.json", b); return b; }(), bans);
        const bool split = !s1.done && s1.checked == 2 && s2.done && s2.checked == 1 && s3.done && s3.checked == 0 && s1.total == 3;
        const bool deleted = !fsys::exists(fsys::u8path(storeDir) / "entries" / "e3") && bans.Get("logins").Has("alice") &&
                             !bans.Get("logins").Get("alice").Get("appeal").AsBool(true) && bans.Get("ids").Has(A.installId);
        const bool pulled = fsys::exists(fsys::u8path(storeDir) / "entries" / "e2") && bans.Get("entries").Has("e2") &&
                            bans.Get("entries").Get("e2").Get("appeal").AsBool(false) && !bans.Get("entries").Has("e1");
        if (!split) trail += "sweep runs " + std::to_string(s1.checked) + "/" + std::to_string(s2.checked) + "/" + std::to_string(s3.checked) + "; ";
        if (!deleted) trail += "malicious entry not removed/banned; ";
        if (!pulled) trail += "flagged entry not pulled; ";
        // a Designer with the store's key fetches the signed live policy; its addon gets the rules
        const std::wstring pubFile = paths::Support(L"Data\\store_sign.pub");
        std::string pubBefore;
        const bool hadPub = paths::ReadFile(pubFile, pubBefore);
        paths::WriteFileAtomic(pubFile, upload::Hex(key.publicKey) + "\n");
        store::Config cfg;
        cfg.repo = "S/store"; cfg.branch = "main";
        cfg.rawBase = cfg.apiBase = cfg.webBase = base;
        // the client asks for /S/store/main/store/policy.json; point the files at our server's root
        store::SetConfigForTest(&cfg);
        const std::string url = store::FileUrl("store/policy.json");
        const bool reachable = url.find("/policy.json") != std::string::npos;
        net::TestServer srv2([&](const std::string&, const std::string& path, const std::string&, int& status, std::string& reply,
                                 std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            if (path.size() >= 17 && path.compare(path.size() - 17, 17, "store/policy.json") == 0) reply = liveText;
            else if (path.size() >= 16 && path.compare(path.size() - 16, 16, "store/policy.sig") == 0) reply = liveSig + "\n";
            else { status = 404; reply = "{}"; }
        });
        cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(srv2.Port());
        store::SetConfigForTest(&cfg);
        const bool fetched = reachable && store::UpdatePolicy(live.version) && upload::LocalPolicy() && upload::LocalPolicy()->version == live.version;
        const bool addonRules = upload::AddonPolicyLua(upload::LocalPolicyText()).find("\"UnitName\"") != std::string::npos;
        store::SetConfigForTest(nullptr);
        if (!fetched) trail += "the Designer didn't take the live policy; ";
        if (!addonRules) trail += "the addon's Policy.lua lacks the new rule; ";
        // the user's own files come back as they were
        DeleteFileW(paths::Support(L"Settings\\store_policy.json").c_str());
        upload::ReloadLocalPolicy();
        if (hadPub) paths::WriteFileAtomic(pubFile, pubBefore); else DeleteFileW(pubFile.c_str());
        const bool restored = upload::LocalPolicy() && upload::LocalPolicy()->version == pol->version;
        if (!restored) trail += "the shipped policy didn't come back; ";
        Check(accepted == 3 && refreshed && listed && split && deleted && pulled && fetched && addonRules && restored,
              "Store refresh: verified sources only, a signed new policy version, a whole-store sweep over runs, Designers and the addon follow it", trail);
    });

    // 0.10 one shared policy: the addon's Policy.lua is the live upload_policy.json's rules, and an
    // addon install writes it from the policy the Designer has now.
    st.push_back([] {
        std::string pol, shipped;
        paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), pol);
        paths::ReadFile(paths::Support(L"Addon\\Formalize_Addon\\Policy.lua"), shipped);
        const std::string want = upload::AddonPolicyLua(pol);
        upload::Policy p;
        std::string err;
        upload::LoadPolicy(Narrow(paths::Support(L"Data\\upload_policy.json")), p, err);
        Check(!want.empty() && shipped == want && want.find(p.version) != std::string::npos,
              "Shared policy: the addon's Policy.lua matches upload_policy.json (" + p.version + ")",
              shipped == want ? err : "out of date: run --addon-policy \"Support Files\\Source\\Addon\\Formalize_Addon\\Policy.lua\"");
    });

    // 0.10 Layer 2: the addon's custom code sandbox, driven offline by Lua 5.1 (the game's) with
    // stand-ins for the game: blocked names, no way to other frames or secure actions, and the
    // time limit (an endless loop, a runaway script, a pcall that tries to swallow it).
    st.push_back([] {
        const std::wstring root = Root();
        const std::wstring lua = paths::Join(root, L"Build\\Tools\\lua.exe"), check = paths::Join(root, L"Build\\Test\\lua\\check_sandbox.lua");
        if (!paths::Exists(lua) || !paths::Exists(check)) { Check(true, "Addon sandbox (skipped: no development Lua here)"); return; }
        const std::wstring outFile = paths::Join(S.folder, L"sandbox.txt");
        int rc = RunToFile(lua, L"\"" + check + L"\" \"" + paths::Support(L"Addon\\Formalize_Addon\\Sandbox.lua") + L"\"", outFile);
        std::string out;
        paths::ReadFile(outFile, out);
        std::string fails;
        for (auto& l : Split(out, '\n')) if (l.rfind("FAIL", 0) == 0) fails += l + "; ";
        auto last = out.rfind(" passed, ");
        Check(rc == 0 && last != std::string::npos && out.find("FAIL") == std::string::npos,
              "Addon sandbox: no files, network, _G, secure or protected calls; endless loops and runaway scripts are stopped",
              "rc=" + std::to_string(rc) + " " + fails + (last == std::string::npos ? out.substr(0, 300) : ""));
    });

    // The SHA-512 and Ed25519 known-answer vectors.
    st.push_back([] {
        int fails = upload::RunCryptoSelfTest(false);
        Check(fails == 0, "Upload: SHA-512 and Ed25519 test vectors", std::to_string(fails) + " failures");
    });

    // The shipped policy is what --make-policy builds now (never drifts from the Designer), and reads.
    st.push_back([] {
        std::string built, log, shipped, err;
        bool ok = upload::BuildPolicy(built, log);
        paths::ReadFile(paths::Support(L"Data\\upload_policy.json"), shipped);
        g_policyOk = upload::ParsePolicy(shipped, g_policy, err);
        Check(ok && built == shipped && g_policyOk && g_policy.props.size() > 100,
              "Upload: the shipped policy is up to date and reads", g_policy.version + " " + err + (built == shipped ? "" : " (differs: run --make-policy)"));
    });

    // Every shipped design is accepted, and its rebuilt form is accepted again unchanged.
    st.push_back([] {
        if (!g_policyOk) { Check(false, "Upload: shipped designs (no policy)"); return; }
        int files = 0, accepted = 0, stable = 0;
        std::string firstBad;
        std::error_code ec;
        for (auto it = std::filesystem::recursive_directory_iterator(paths::Support(L"Presets"), ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (it->path().extension() != L".fpf") continue;
            std::string text;
            paths::ReadFile(it->path().wstring(), text);
            ++files;
            upload::ValidationResult v = upload::ValidateUpload(ToBytes(text), g_policy);
            if (!v.Accepted()) {
                if (firstBad.empty()) firstBad = Narrow(it->path().filename().wstring()) + ": " + (v.report.Findings().empty() ? "" : v.report.Findings()[0].code);
                continue;
            }
            ++accepted;
            upload::ValidationResult again = upload::ValidateUpload(v.canonical, g_policy);
            if (again.Accepted() && again.canonical == v.canonical) ++stable;
        }
        Check(files >= 280 && accepted == files && stable == files, "Upload: every shipped design is accepted and rebuilt the same",
              std::to_string(accepted) + "/" + std::to_string(files) + " accepted, " + std::to_string(stable) + " stable " + firstBad);
    });

    // A Store package (design.fpf, thumbnail.png, info.txt) is accepted; broken or hostile ones are not.
    st.push_back([] {
        if (!g_policyOk) { Check(false, "Upload: Store packages (no policy)"); return; }
        std::wstring dir = paths::Support(L"Presets\\Store\\Slant Static");
        std::vector<std::pair<std::string, upload::Bytes>> files;
        for (const wchar_t* f : { L"design.fpf", L"thumbnail.png", L"info.txt" }) {
            std::string b;
            paths::ReadFile(paths::Join(dir, f), b);
            files.push_back({ Narrow(f), ToBytes(b) });
        }
        upload::ValidationResult good = upload::ValidateUpload(upload::WriteStoredZip(files), g_policy);
        upload::ValidationResult again = upload::ValidateUpload(good.canonical, g_policy);
        auto without = files;
        without.erase(without.begin());
        upload::ValidationResult noDesign = upload::ValidateUpload(upload::WriteStoredZip(without), g_policy);
        auto exe = files;
        exe.push_back({ "run.exe", ToBytes(std::string("MZ\x90\x00", 4) + std::string(200, 'x')) });
        upload::ValidationResult withExe = upload::ValidateUpload(upload::WriteStoredZip(exe), g_policy);
        auto slip = files;
        slip.push_back({ "../evil.fpf", files[0].second });
        upload::ValidationResult zipSlip = upload::ValidateUpload(upload::WriteStoredZip(slip), g_policy);
        auto badInfo = files;
        badInfo[2].second = ToBytes("Name: Slant Static\nPassword: x\n");
        upload::ValidationResult info = upload::ValidateUpload(upload::WriteStoredZip(badInfo), g_policy);
        Check(good.Accepted() && again.Accepted() && again.canonical == good.canonical && !noDesign.Accepted() && !withExe.Accepted() &&
              !zipSlip.Accepted() && !info.Accepted(),
              "Upload: a Store package is accepted; no design, an .exe inside, a ../ path or an unknown info line are refused",
              std::string(good.Accepted() ? "" : good.report.Findings()[0].code) + " noDesign=" + (noDesign.Accepted() ? "accepted" : "refused") +
              " exe=" + (withExe.Accepted() ? "accepted" : "refused") + " slip=" + (zipSlip.Accepted() ? "accepted" : "refused") +
              " info=" + (info.Accepted() ? "accepted" : "refused"));
    });

    // Hostile and broken files are refused, each for its own reason.
    st.push_back([] {
        if (!g_policyOk) { Check(false, "Upload: hostile files (no policy)"); return; }
        const std::string text = "\"role\":\"text\",\"text.value\":\"Hi {uf.player.name}\"";
        const std::string code = "\"role\":\"custom\",\"custom.code\":";
        struct Case { const char* name; std::string bytes; const char* code; };
        const Case cases[] = {
            { "a fine design", Doc(text), "" },
            { "an unknown top-level key", Doc(text, "\"evil\":1,"), "FPF_KEY_UNKNOWN" },
            { "a key given twice", Doc(text, "\"version\":1,"), "FPF_DUPLICATE_KEY" },
            { "an unknown property", Doc(text + ",\"zzz\":\"1\""), "FPF_PROP_UNKNOWN" },
            { "a property on the wrong kind of item", Doc(text + ",\"bar.source\":\"uf.player.health\""), "FPF_PROP_SCOPE" },
            { "a WoW colour escape in a text", Doc("\"role\":\"text\",\"text.value\":\"|cffff0000red|r\""), "FPF_STRING_ESCAPE" },
            { "a direction-changing character", Doc("\"role\":\"text\",\"text.value\":\"a\\u202eb\""), "FPF_STRING_CHARS" },
            { "an unknown text source", Doc("\"role\":\"text\",\"text.value\":\"{uf.player.bogus}\""), "FPF_TEXT_TOKEN" },
            { "a colour that isn't one", Doc(text + ",\"text.color\":\"red\""), "FPF_PROP_VALUE" },
            { "loadstring in custom code", Doc(code + "\"loadstring('x')()\""), "CODE_DENIED_NAME" },
            { "an endless loop", Doc(code + "\"while true do end\""), "CODE_ENDLESS_LOOP" },
            { "a web link in code", Doc(code + "\"local u = 'http://example.com'\""), "CODE_DENIED_TEXT" },
            { "SetAttribute in code", Doc(code + "\"frame:SetAttribute('a', 1)\""), "CODE_DENIED_FIELD" },
            { "an unknown point type", Doc(text, "", "{\"p\":[10,10],\"type\":9}"), "FPF_NUMBER" },
            { "a coordinate far off", Doc(text, "", "{\"p\":[1e9,10]}"), "FPF_NUMBER" },
            { "a Component straight in a UI", "{\"format\":\"Formalize Project File\",\"version\":1,\"tree\":[{\"id\":\"Ui000001\",\"level\":\"ui\",\"name\":\"U\","
                                              "\"children\":[{\"id\":\"Cp000001\",\"level\":\"component\",\"kind\":\"visual\",\"name\":\"C\"}]}]}", "FPF_TREE" },
            { "a ready-made effect: a file of nothing but Effects", "{\"format\":\"Formalize Project File\",\"version\":1,\"tree\":[{\"id\":\"Fx000001\",\"level\":\"effect\",\"kind\":\"effect\",\"name\":\"F\",\"props\":{\"effect.kind\":\"sparks\"}},{\"id\":\"Fx000002\",\"level\":\"effect\",\"kind\":\"effect\",\"name\":\"F\",\"props\":{\"effect.kind\":\"glow\"}}]}", "" },
            { "Effects beside a Widget at the top", "{\"format\":\"Formalize Project File\",\"version\":1,\"tree\":[{\"id\":\"Fx000001\",\"level\":\"effect\",\"kind\":\"effect\",\"name\":\"F\",\"props\":{\"effect.kind\":\"sparks\"}},{\"id\":\"Wd000001\",\"level\":\"widget\",\"name\":\"W\"}]}", "FPF_TREE" },
            { "an unknown property in a ready-made effect", "{\"format\":\"Formalize Project File\",\"version\":1,\"tree\":[{\"id\":\"Fx000001\",\"level\":\"effect\",\"kind\":\"effect\",\"name\":\"F\",\"props\":{\"zzz\":\"1\"}}]}", "FPF_PROP_UNKNOWN" },
            { "a Windows program", std::string("MZ\x90\x00", 4) + std::string(100, 'x'), "TYPE_FORBIDDEN" },
            { "not a design at all", "hello", "TYPE_UNKNOWN" },
        };
        int right = 0;
        std::string wrong;
        for (const Case& c : cases) {
            upload::ValidationResult v = upload::ValidateUpload(ToBytes(c.bytes), g_policy);
            bool ok = *c.code ? (!v.Accepted() && v.report.Has(c.code)) : v.Accepted();
            if (ok) { ++right; continue; }
            wrong += std::string(" [") + c.name + ": " + (v.report.Findings().empty() ? "accepted" : v.report.Findings()[0].code) + "]";
        }
        Check(right == (int)(sizeof cases / sizeof cases[0]), "Upload: hostile and broken files are refused for the right reason",
              std::to_string(right) + "/" + std::to_string(sizeof cases / sizeof cases[0]) + wrong);
        // A file over the size limit never gets parsed.
        upload::ValidationResult big = upload::ValidateUpload(upload::Bytes(g_policy.limits.maxUploadBytes + 1, ' '), g_policy);
        Check(!big.Accepted() && big.report.Has("INPUT_TOO_LARGE"), "Upload: an upload over the size limit is refused unread");
    });

    // The audit log: one JSON line per decision, each chained to the one before by its SHA-512.
    st.push_back([] {
        if (!g_policyOk) { Check(false, "Upload: audit log (no policy)"); return; }
        std::string log = Folder() + "\\upload_audit.jsonl", err, one, two;
        std::filesystem::remove(std::filesystem::u8path(log));
        upload::ValidationResult good = upload::ValidateUpload(ToBytes(Doc("\"role\":\"text\"")), g_policy);
        upload::ValidationResult bad = upload::ValidateUpload(ToBytes("hello"), g_policy);
        bool a = upload::AppendAudit(good, g_policy, "good.fpf", "tester", 1.0, log, one, err);
        bool b = upload::AppendAudit(bad, g_policy, "bad.fpf", "tester", 1.0, log, two, err);
        std::string file;
        paths::ReadFile(Widen(log), file);
        std::string prev = upload::Sha512Hex(ToBytes(one));
        Check(a && b && file == one + "\n" + two + "\n" && one.find("\"decision\":\"accept\"") != std::string::npos &&
              two.find("\"decision\":\"reject\"") != std::string::npos && two.find("\"prev_sha512\":\"" + prev + "\"") != std::string::npos,
              "Upload: the audit log records accept and reject, each line chained to the last", err);
    });

    // Release signing: keygen, manifest, sign, verify; one changed byte fails the check.
    st.push_back([] {
        std::string dir = Folder(), rel = dir + "\\release", out;
        std::error_code ec;
        std::filesystem::remove_all(std::filesystem::u8path(rel), ec);
        std::filesystem::remove(std::filesystem::u8path(dir + "\\release.key"), ec);
        std::filesystem::remove(std::filesystem::u8path(dir + "\\release.pub"), ec);
        paths::EnsureDir(Widen(rel));
        paths::WriteFileAtomic(Widen(rel + "\\Formalize.toc"), "## Interface: 11508\n");
        int k = upload::RunUploadCli({ "keygen", dir + "\\release.key", dir + "\\release.pub" }, out);
        int again = upload::RunUploadCli({ "keygen", dir + "\\release.key", dir + "\\release.pub" }, out);
        int m = upload::RunUploadCli({ "manifest", rel, "--policy-version", g_policy.version }, out);
        int s = upload::RunUploadCli({ "sign", rel, "--key", dir + "\\release.key" }, out);
        int v = upload::RunUploadCli({ "verify", rel, "--pub", dir + "\\release.pub" }, out);
        paths::WriteFileAtomic(Widen(rel + "\\Formalize.toc"), "## Interface: 11509\n");
        int tampered = upload::RunUploadCli({ "verify", rel, "--pub", dir + "\\release.pub" }, out);
        Check(k == 0 && again == 2 && m == 0 && s == 0 && v == 0 && tampered == 1,
              "Upload: release signing verifies, a changed file fails, keys are never overwritten",
              std::to_string(k) + std::to_string(again) + std::to_string(m) + std::to_string(s) + std::to_string(v) + std::to_string(tampered));
    });

    // The local scan (0.10 Layer 3): Share and opening a preset warn about what the store would
    // refuse (and can be stopped there); Check design lists risky custom code; clean files pass quietly.
    st.push_back([] {
        const std::wstring keep = paths::Join(S.folder, L"before_localscan.fpf"), keepPath = app().filePath;
        paths::WriteFileAtomic(keep, app().doc.ToJson().Dump());
        const std::string risky = Doc("\"role\":\"custom\",\"custom.code\":\"frame:SetAttribute('a', 1)\"");
        const std::wstring riskyFile = paths::Join(S.folder, L"Upload\\risky.fpf");
        paths::WriteFileAtomic(riskyFile, risky);
        bool loaded = app().Load(riskyFile);
        bool flagged = false;
        for (auto& f : CheckDesign(app().doc)) if (f.text.find("store would refuse") != std::string::npos) flagged = true;
        dialogs::g_testNoOpen = true;
        dialogs::g_testConfirm = 0;   // "Share anyway?" No
        bool shared = presets::Share(S.win->hwnd());
        bool asked = dialogs::g_testLastQuestion.find(L"convenience check") != std::wstring::npos;
        dialogs::g_testLastQuestion.clear();
        // Opening it from the Presets menu asks too; No leaves the project as it was.
        const std::wstring pkg = paths::Join(paths::Support(L"Shared"), L"Self Test Risky");
        paths::EnsureDir(pkg);
        paths::WriteFileAtomic(paths::Join(pkg, L"design.fpf"), risky);
        app().Load(keep);
        const int before = CountNodes();
        g_menuTestPick = Narrow(paths::Join(pkg, L"design.fpf"));
        dialogs::g_testConfirm = 0;   // "Open it anyway?" No
        ClickButton(S.win->toolbar, "presets");
        bool askedOpen = dialogs::g_testLastQuestion.find(L"convenience check") != std::wstring::npos;
        bool notOpened = CountNodes() == before;
        dialogs::g_testConfirm = -1;
        DeleteFileW(paths::Join(pkg, L"design.fpf").c_str());
        RemoveDirectoryW(pkg.c_str());
        std::string clean;
        paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), L"design.fpf"), clean);
        bool quiet = upload::ScanFile(clean).empty();
        dialogs::g_testNoOpen = false;
        app().Load(keep);
        app().filePath = keepPath;
        app().hist.Reset();
        Check(loaded && flagged && !shared && asked && askedOpen && notOpened && quiet,
              "Upload: the local scan warns before Share and before opening a risky preset; Check design flags risky code",
              std::string(flagged ? "" : "not flagged; ") + (shared ? "shared; " : "") + (asked ? "" : "Share didn't ask; ") +
              (askedOpen ? "" : "open didn't ask; ") + (notOpened ? "" : "opened; ") + (quiet ? "" : "clean preset warned"));
    });

    // The install identity: made once, kept, and signs upload requests the server can check.
    st.push_back([] {
        std::string dir = Folder() + "\\Identity", err, json, who;
        upload::InstallIdentity a, b;
        bool made = upload::LoadOrCreateIdentity(dir, a, err);
        bool kept = upload::LoadOrCreateIdentity(dir, b, err) && a.installId == b.installId;
        upload::UploadRequest req;
        req.account = "tester";
        req.fileSha512 = upload::Sha512Hex(ToBytes("x"));
        req.fileBytes = 1;
        req.designerVersion = "test";
        bool signedOk = upload::SignUploadRequest(a, req, json, err);
        bool verified = upload::VerifyUploadRequest(json, who, err) && who == a.installId;
        std::string forged = json;
        size_t at = forged.find("tester");
        if (at != std::string::npos) forged.replace(at, 6, "mallor");
        std::string who2;
        bool forgedFails = !upload::VerifyUploadRequest(forged, who2, err);
        Check(made && kept && signedOk && verified && forgedFails, "Upload: the install identity is kept and signs requests; a changed request fails", err);
    });
}

} // namespace fz::selftest::kit
