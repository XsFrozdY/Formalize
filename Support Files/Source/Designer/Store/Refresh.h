// The store's scheduled policy refresh (checklist 0.10 "The checks keep themselves up to date").
//
// The store-refresh workflow runs hourly: `--store-refresh <store folder> <admin folder> [entries]`.
// 1. Sources: admin/feeds.json lists where updates come from:
//      { "sources": [ { "name": "...", "url": "https://...", "kind": "bad_hashes" | "denied_names" | "denied_text",
//                       one of  "sha512": "<pinned SHA-512 of the file>",
//                               "sha512_url": "<a published SHA-512 checksum of it>",
//                               "pub": "<Ed25519 public key hex>", "sig_url": "<its signature, hex>" } ] }
//    A file is one entry per line ('#' comments). A source that can't be verified is skipped, not
//    merged, and the run says so. admin/policy_extra.json ({"denied_names":[], "denied_text":[]})
//    adds the store's own entries the same way.
// 2. Bad hashes join the gate's known-malicious list (admin/malicious.txt). Names and text join
//    the shipped policy's custom code lists; the result is the live policy, store/policy.json,
//    with its own version ("<shipped version>+<hash of the additions>") and, when the store's key
//    is set, store/policy.sig (Ed25519 over "fz-policy-v1\n<sha512 of policy.json>").
// 3. The whole store is swept against the live policy (Batch.h Sweep), split across runs; the
//    run's last line says "sweep: more" while entries are left, so the workflow starts again.
// Designers fetch the new version on their next visit to the store (Client.h) and pass it on to
// the addon (Policy.lua) with the next export.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace fz::store {

using FetchFn = std::function<bool(const std::string& url, std::string& body, std::string& error)>;

struct RefreshResult {
    bool ok = false;
    std::string version;        // the live policy's version
    bool changed = false;       // store/policy.json was written
    int sourcesUsed = 0, sourcesSkipped = 0, newBadHashes = 0;
    std::string log;
};

// basePolicyText: the shipped upload_policy.json. fetch defaults to the network.
RefreshResult RefreshPolicy(const std::string& storeDir, const std::string& adminDir, const std::string& basePolicyText,
                            const std::string& now, FetchFn fetch = {});
std::string PolicyMessage(const std::string& policySha);   // "fz-policy-v1\n<sha>"

int RunRefreshCli(const std::vector<std::string>& args, std::string& log);

} // namespace fz::store
