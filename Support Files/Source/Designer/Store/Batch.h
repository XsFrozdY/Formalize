// The store's gate (checklist 0.10 Layer 1, Part 6): what GitHub Actions runs for a batch of
// waiting issues, in issue-number order (the issue number is the queue number). Nothing in the
// Designer decides what enters the store; this does, on GitHub's machines.
//
// Public store folder (the store repository, read by every Designer):
//   index.json                     every entry, for browsing
//   entries/<id>/package.zip       the checked (rebuilt) package, plus thumbnail.png, info.txt
//   entries/<id>/meta.json         owner, versions, likes, comments
//   parts.json                     every UI/Window/Widget ID -> its entry, owner and content hash
//   keys.json                      Designer ID -> public key and GitHub login (linked)
//   users/<login>.json             About page: profile, likes and comments given, mentions, inbox, sent
//   bans.json                      which logins / entries are banned and whether that can be appealed,
//                                  and who may not do what ("restricted")
//   verified.json                  who has the Verified badge, and what it takes (Store/Badge.h)
//   renames.json                   name changes the Formalize Manager asked for: { logins: {}, entries: {} }
// Private admin folder (Admin\ in the private Formalize_Store_Host repository):
//   bans.json                      logins / ids / entries: { reason, until ("" = for good), appeal }
//   people.json                    the days people came, the News they read, their strikes (Store/Standing.h)
//   trusted.json                   { ids: [ Designer IDs ] }: their uploads carry the badge, and native plugins
//                                  don't wait for a review (every other check still runs)
//   malicious.txt                  known-malicious SHA-512s: an exact match is a perma-ban
//   nonces.txt                     used nonces (no replays)
//   review.jsonl                   pulled entries and reports for the Formalize Manager
//   quarantine/<issue>.json        pulled uploads kept for review (native plugins wait here for approval)
//   removed.txt                    SHA-512s of content the Formalize Manager took out: never accepted again
//   log.jsonl                      one line per issue handled
#pragma once
#include "Upload/policy.h"
#include <map>
#include <string>
#include <vector>

namespace fz::store {

struct Issue {
    int number = 0;
    std::string login;                                 // the issue's author, from GitHub
    std::string body;
    std::string gistOwner;                             // the gist named in the request, as fetched by the job
    std::string packageBase64;                         // its "package.zip.b64" file
    std::string created;                               // when it was opened, by GitHub's clock ("": the run's own time counts)
};

struct Outcome {
    int number = 0;
    bool accepted = false;
    std::string comment;                               // posted on the issue before it's closed
    std::string label;                                 // accepted / rejected / review / banned / restricted
};

struct BatchResult {
    std::vector<Outcome> outcomes;
    bool storeChanged = false, adminChanged = false;
};

// now: "YYYY-MM-DDTHH:MM:SSZ" (UTC), as the job's clock says; the request's timestamp must be
// within 7 days of it.
BatchResult RunBatch(const std::vector<Issue>& issues, const std::string& storeDir, const std::string& adminDir,
                     const upload::Policy& policy, const std::string& now);

// The whole-store sweep (0.10): every entry is checked again against policy, at most maxEntries
// in one run; admin/sweep.json remembers where it got to, and a new policy version starts over.
// A known-malicious SHA-512 deletes the entry and bans its login and Designer ID for good (no
// appeal); anything else that no longer passes is pulled for the Formalize Manager.
struct SweepResult { int checked = 0, total = 0, malicious = 0, pulled = 0; bool done = false; };
SweepResult Sweep(const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy, const std::string& now, int maxEntries);

// The Formalize Manager approves a quarantined native plugin upload (admin quarantine/<number>.json):
// the rest of the package is checked as usual, then the entry is filed with its plugins.
bool ApproveQuarantined(int number, const std::string& storeDir, const std::string& adminDir, const upload::Policy& policy,
                        const std::string& now, std::string& message);

// The command line form for the workflow:
//   --store-batch <issues.json> <store folder> <admin folder> <outcomes.json> [policy.json]
// issues.json: [ { "number", "login", "body", "gist_owner", "package_b64" }, ... ]
int RunBatchCli(const std::vector<std::string>& args, std::string& log);

} // namespace fz::store
