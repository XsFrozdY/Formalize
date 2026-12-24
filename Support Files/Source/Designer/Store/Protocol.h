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
// like, dislike (fields: entry, and comment for one comment)  toggles; one takes the other's place
// comment (fields: entry, text)
// report  (fields: entry or user, reason)
// Reports (about an entry, a user, one comment or one message) reach the Formalize Manager:
//   entry | user | entry + comment (its number) | message (the number of a message you sent or got)
// With a type they are a message to an entry's uploader (or to a user), which lands in the Inbox:
//   type=bug       a bug report (optional: element, element_id, attached = a Formalize report)
//   type=request   a feature request; the Formalize Manager sees both, in case the Designer has to change first
//   type=message   a few words, also an answer (answers = the message's number)
//   type=cant      (message) the uploader can't: the Designer doesn't have what a request needs
// visit   (fields: day, posts "n1,n2")                       a day in the store, News read to the end (Store/Standing.h)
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
