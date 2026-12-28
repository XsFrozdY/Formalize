// The clock in the store's window (and wherever else one is shown): GitHub's time (Core/Clock.h) as it is in the
// user's country. A click changes between 24 hours and AM/PM; a right click chooses the country and the time zone.
// Country and zone stay on this PC (Support Files\Settings\clock.json), for each account on its own.
#pragma once
#include "Ui/Panel.h"
#include <string>

namespace fz {

class ClockFace {
public:
    // Draws it with its right edge at r.r; how wide it is. profileCountry: what the account's About page says.
    double Paint(Panel& p, Gfx& g, const Rect& r, const std::string& login, const std::string& profileCountry);
    // About once a second: true when it has to be drawn again.
    bool Tick();
    // Asks for the country, once for each account, when neither the account nor this PC knows it.
    void AskOnce(Panel& p, const std::string& login, const std::string& profileCountry);
    void Choose(Panel& p, const Rect& at, const std::string& login);
    const std::wstring& Shown() const { return shown_; }
    static std::wstring Text(long long utc, const std::string& zone, bool hours24);   // "23:12" / "11:12 PM"; utc -1: "Syncing"
    // The zone for an account: what was chosen here, else its country's only one. "" = not known (UTC is shown).
    static std::string ZoneFor(const std::string& login, const std::string& profileCountry, std::string* country = nullptr);
private:
    std::wstring shown_;                      // as last drawn
    std::string zone_;
};

} // namespace fz
