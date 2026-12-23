// The store's write side (checklist Part 6 "No server of our own"): everything that changes
// the store is a signed action the Designer posts as a GitHub Issue on the store repository.
// The issue's author (GitHub's own, unforgeable) is the login; the action carries the Designer
// ID, its public key and an ed25519 signature over a fixed text. GitHub Actions verifies it
// (Store/Batch) before anything is filed.
//
// Issue body:
//   <!-- formalize-store-v1 -->
//   (a line for people)
//   ```json
//   { "scheme": "formalize-store-v1", "kind": "upload", "designer_id": ..., "public_key": ...,
//     "fields": { ... }, "nonce": ..., "timestamp": ..., "signature": ... }
//   ```
#pragma once
#include "Upload/common.h"
#include "Upload/identity.h"
#include <map>
#include <string>

namespace fz::store {

// upload  (fields: name, section, sha512, bytes, gist)       new entry; the package is in a gist
// update  (fields: entry, sha512, bytes, gist)                new version of your own entry
// delete  (fields: entry)                                     your own entry only
// like    (fields: entry)                                     toggles
// comment (fields: entry, text)
// report  (fields: entry or user, reason)
// bug report: a report with type=bug and an entry (optional: element, element_id, attached = a Formalize
//             report); it reaches the uploader's Inbox (and the Formalize Manager), shown in the 0.7 report format
// appeal  (fields: entry or user, text)
// profile (fields: name, age, country, languages, note)      your About page, all optional
// view, download (fields: entry, or several "e1,e2")        counted once per GitHub login
// rename  (fields: name, and entry for an entry)             answers the Formalize Manager's name change
struct Action {
    std::string kind;
    std::map<std::string, std::string> fields;   // sorted: the signed text is fixed
    std::string designerId, publicKey, nonce, timestamp, signature;
};

const char* kScheme();
bool KnownKind(const std::string& kind);
// The exact text that is signed.
std::string SignedText(const Action& a);
// Fills designerId, publicKey, nonce, timestamp, signature. Fields must be single lines (text
// may hold line breaks: comments), at most 4000 characters each.
bool Sign(const upload::InstallIdentity& id, Action& a, std::string& error);
// The issue's title and body.
std::string IssueTitle(const Action& a);
std::string IssueBody(const Action& a);
// Server side: finds the action in an issue body and checks its signature and that the ID
// belongs to the key. Freshness, replays and bans are Store/Batch's job.
bool ParseAndVerify(const std::string& issueBody, Action& a, std::string& error);

std::string Base64(const upload::Bytes& b);
bool FromBase64(const std::string& s, upload::Bytes& out);

} // namespace fz::store
