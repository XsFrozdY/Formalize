// The time, from GitHub and never from this PC: the Date of its answers over HTTPS, carried on by a counter
// that runs since Windows started (sleep included) and that no clock setting touches. Bans are judged by it,
// the clock in the store's window shows it. Until the first answer there is no time at all: Seconds() is -1
// and Utc() is "", and with those every ban counts as still in force (Store/Standing.h).
#pragma once
#include <string>

namespace fz::clock {

// One clock (apart, so that a test can play days in a moment). Times: seconds since 1970, UTC. Ticks: milliseconds.
class Trusted {
public:
    // What a server said, and the ticks when it was asked and when it answered. False: not believed.
    bool Learn(long long utc, long long asked, long long answered);
    long long Now(long long tick);            // -1 before the first Learn; never less than what it said before
    bool Synced() const { return synced_; }
private:
    bool synced_ = false;
    long long base_ = 0, said_ = 0;           // milliseconds: UTC at tick 0, and the latest time given out
};

long long Ticks();                            // since Windows started, sleep and hibernation too
long long Slept();                            // how much of that it slept
bool Synced();
long long Seconds();
long long SecondsOrPc();                      // for what no ban hangs on (waiting times, "3 days ago"): this PC's clock until the time is known
std::string Utc();                            // "2026-12-28T14:12:49Z"
std::string Iso(long long utc);               // "" for a time below 0
long long Parse(const std::string& httpDate); // "Mon, 28 Dec 2026 14:12:49 GMT"; -1 when it isn't one

// Keeps it right from now on, in the background: at once, every 15 minutes, right after sleep, and again and
// again (5 seconds, growing to a minute) while there is no answer.
void Keep();
bool Sync();                                  // asks now and waits for the answer (not on the UI thread)
void Retry();                                 // the background asks again at once
// The network layer tells every answer of GitHub's API here. `age`, `cache`: the headers of a kept answer.
void Heard(const std::string& date, const std::string& age, const std::string& cache, long long asked, long long answered);

// For the self-tests: this time (going on from now), -1 = not synced; and where Sync asks ("" = GitHub).
void SetForTest(long long utc);
void SetSourceForTest(const std::string& url);

} // namespace fz::clock
