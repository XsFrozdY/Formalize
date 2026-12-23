#include "Render/WindowPreview.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace fz::windowpreview {

namespace {

// How a window's content is laid out.
enum class Kind { Buttons, Doll, Icons, Tree, Split, List, Grid, Page, Map, Month, Options, Ask };
struct Look {
    Kind kind;
    std::vector<const wchar_t*> left;    // the buttons, tabs, list entries or lines
    std::vector<const wchar_t*> right;   // what stands beside them, or the buttons at the bottom
};

const std::map<std::string, Look>& Looks() {
    using K = Kind;
    static const std::map<std::string, Look> k = {
        { "Game Menu", { K::Buttons, { L"Options", L"Macros", L"AddOns", L"Help", L"Edit Mode", L"Log Out", L"Exit Game", L"Return to Game" }, {} } },
        { "Character Window", { K::Doll, { L"Strength  42", L"Agility  61", L"Stamina  88", L"Armor  1240" }, { L"Attack  214", L"Crit  8.4%", L"Dodge  6.1%", L"Hit  3%" } } },
        { "Inspect", { K::Doll, { L"Strength  120", L"Stamina  164" }, { L"Armor  4210", L"Item level  63" } } },
        { "Dressing Room", { K::Doll, {}, { L"Reset", L"Close" } } },
        { "Tabard Designer", { K::Doll, {}, { L"Icon", L"Border", L"Background" } } },
        { "Stable", { K::Doll, { L"Cat  60", L"Loyalty 6" }, { L"Boar  58", L"Empty" } } },
        { "Barber Shop", { K::Doll, {}, { L"Hair style", L"Hair colour", L"Apply" } } },
        { "Gear Profiles", { K::List, { L"Healing", L"Tanking", L"Fire resistance", L"PvP" }, { L"Equip", L"Save", L"New" } } },
        { "Spellbook", { K::Icons, { L"Healing Touch", L"Rejuvenation", L"Regrowth", L"Wrath", L"Moonfire", L"Entangling Roots", L"Mark of the Wild", L"Thorns", L"Bear Form", L"Cat Form", L"Travel Form", L"Barkskin" }, { L"Rank 11", L"Rank 7", L"Passive" } } },
        { "Trainer", { K::Icons, { L"Moonfire", L"Wrath", L"Regrowth", L"Thorns", L"Bash", L"Swipe" }, { L"2g 40s", L"4g", L"5g 10s" } } },
        { "Merchant", { K::Icons, { L"Healing Potion", L"Mana Potion", L"Arrows", L"Thread", L"Spring Water", L"Bread", L"Lockbox", L"Salt", L"Bandage", L"Vial" }, { L"5s", L"12s", L"1g 20s" } } },
        { "Talents", { K::Tree, { L"Balance  0", L"Feral  14", L"Restoration  37" }, {} } },
        { "Legacy Window", { K::Split, { L"Overview", L"Levels", L"Dungeons", L"Raids", L"Professions", L"Reputations" }, { L"Progress so far", L"Level 60", L"14 of 20 dungeons", L"3 of 7 raids", L"Two professions at 300" } } },
        { "Quest Log", { K::Split, { L"Teldrassil", L"  Webwood Venom", L"  Tumors", L"Darkshore", L"  Cats and Boars", L"  The Lost Pages", L"Dungeons", L"  Into the Depths" }, { L"Webwood Venom", L"Bring 10 venom sacs", L"to the alchemist.", L"", L"Venom Sacs: 6/10", L"", L"Reward: 1g 20s" } } },
        { "Quest Details", { K::Page, { L"Webwood Venom", L"", L"Bring ten venom sacs to the alchemist", L"in the village before nightfall.", L"", L"Venom Sacs: 6/10", L"", L"You receive: 1g 20s and 840 XP" }, { L"Close" } } },
        { "Quest Dialog", { K::Page, { L"Webwood Venom", L"", L"The spiders grow bolder. Bring me", L"their venom and I can brew a cure.", L"", L"You will be able to choose one of these:" }, { L"Accept", L"Decline" } } },
        { "Gossip", { K::Page, { L"Welcome, traveller. What can I do", L"for you today?", L"", L"  I want to browse your goods.", L"  Make this inn your home.", L"  Where is the bank?" }, { L"Goodbye" } } },
        { "Book", { K::Page, { L"The Long Road North", L"", L"We set out before dawn, with bread", L"for three days and little else.", L"The pass was clear, the river was not.", L"", L"Page 1 of 6" }, { L"Back", L"Next" } } },
        { "Petition", { K::Page, { L"Guild charter: Moonsong", L"", L"1. Aileena Falanaar", L"2. Thaelis Dawnwhisper", L"3. Brakka Stonefist", L"4. Not yet signed", L"5. Not yet signed" }, { L"Ask for a signature", L"Close" } } },
        { "Open Mail", { K::Page, { L"From: Thaelis Dawnwhisper", L"Subject: The potions you asked for", L"", L"Here they are. See you on Sunday!", L"", L"Attachments:" }, { L"Reply", L"Delete" } } },
        { "Help", { K::Split, { L"Knowledge base", L"My character is stuck", L"Report a bug", L"Send a suggestion" }, { L"How can we help?", L"Choose a topic on the left." } } },
        { "Social Window", { K::List, { L"Thaelis Dawnwhisper  \u2022  60 Paladin", L"Brakka Stonefist  \u2022  60 Warrior", L"Ilyra Moonvale  \u2022  58 Priest", L"Durn Ironbeard  \u2022  41 Hunter", L"Kael Emberfall  \u2022  offline", L"Mirelle Ashford  \u2022  offline" }, { L"Add Friend", L"Send Message" } } },
        { "Guild Window", { K::Split, { L"Moonsong", L"# general", L"# raids", L"# trades", L"Roster", L"News" }, { L"Thaelis Dawnwhisper: Raid on Sunday, 19:30", L"Brakka Stonefist: I bring the flasks", L"Ilyra Moonvale: Count me in", L"Durn Ironbeard: Running late" } } },
        { "Channels", { K::Split, { L"General", L"Trade", L"Local Defense", L"Looking for Group", L"World" }, { L"1. General", L"124 members" } } },
        { "Group Finder", { K::Split, { L"Dungeon Finder", L"Raid Finder", L"Premade Groups" }, { L"Random dungeon", L"Tank   Healer   Damage", L"", L"Reward: 19g 80s", L"Average wait: 6 min" } } },
        { "PvP Window", { K::Split, { L"Quick Match", L"Rated", L"Honor" }, { L"Warsong Gulch", L"Arathi Basin", L"Alterac Valley", L"", L"Honor this week: 12 400" } } },
        { "Collections", { K::Split, { L"Striped Nightsaber", L"Grey Wolf", L"Brown Horse", L"Swift Palomino", L"White Ram", L"Kodo" }, { L"Striped Nightsaber", L"A land mount", L"Speed 60%" } } },
        { "Wardrobe", { K::Grid, { L"Head", L"Shoulder", L"Chest", L"Hands", L"Legs", L"Feet" }, {} } },
        { "Achievements", { K::Split, { L"Summary", L"General", L"Quests", L"Exploration", L"Player vs. Player", L"Dungeons & Raids", L"Professions" }, { L"Level 60", L"Explore Teldrassil", L"100 quests done", L"Journeyman cook", L"Master of the wilds" } } },
        { "Calendar", { K::Month, {}, {} } },
        { "Bank", { K::Grid, {}, { L"Buy a slot: 10g" } } },
        { "Guild Bank", { K::Grid, { L"Raids", L"Potions", L"Trade goods" }, { L"Deposit", L"Withdraw" } } },
        { "Mail", { K::List, { L"The potions you asked for  \u2022  Thaelis Dawnwhisper", L"Auction won: Iron Bar  \u2022  Auction House", L"Auction sold: Silk Cloth  \u2022  Auction House", L"Sunday  \u2022  Brakka Stonefist" }, { L"Open all", L"Send Mail" } } },
        { "Auction House", { K::Split, { L"Weapons", L"Armor", L"Containers", L"Consumables", L"Trade Goods", L"Recipes", L"Miscellaneous" }, { L"Iron Bar  x20        4g 20s", L"Silk Cloth  x20        1g 80s", L"Healing Potion  x5        62s", L"Rough Arrow  x200        12s", L"Travel Pack        3g 10s" } } },
        { "Trade", { K::Icons, { L"Iron Bar", L"Healing Potion", L"Empty", L"Silk Cloth", L"Empty", L"Empty" }, { L"x20", L"x5", L"" } } },
        { "Loot Window", { K::Icons, { L"Linen Cloth", L"Healing Potion", L"Worn Dagger" }, { L"x3", L"", L"" } } },
        { "Loot Roll", { K::Ask, { L"Staff of the Grove" }, { L"Need", L"Greed", L"Pass" } } },
        { "Loot History", { K::List, { L"Staff of the Grove  \u2022  Aileena Falanaar 94", L"Worn Dagger  \u2022  Durn Ironbeard 61", L"Iron Bar  \u2022  Brakka Stonefist 38" }, {} } },
        { "Professions", { K::Split, { L"Healing Potion", L"Mana Potion", L"Elixir of Agility", L"Swiftness Potion", L"Flask" }, { L"Healing Potion", L"Needs:", L"1 Vial", L"2 Herbs", L"", L"Create   Create all" } } },
        { "Crafting", { K::Split, { L"Rod", L"Enchant Boots", L"Enchant Cloak", L"Enchant Weapon" }, { L"Enchant Cloak", L"Needs:", L"3 Dust", L"1 Essence" } } },
        { "Recipes and Materials", { K::Split, { L"Alchemy", L"Healing Potion", L"Mana Potion", L"Flask", L"Cooking", L"Stew" }, { L"Healing Potion", L"You have enough for 7", L"1 Vial  (12)", L"2 Herbs  (14)" } } },
        { "Shopping List", { K::List, { L"Vial  \u2022  8 of 20", L"Herbs  \u2022  14 of 40", L"Iron Bar  \u2022  20 of 20", L"Silk Cloth  \u2022  0 of 10" }, { L"Clear", L"Search" } } },
        { "Macros", { K::Grid, { L"General", L"Aileena Falanaar" }, { L"New", L"Delete", L"Save" } } },
        { "Game Settings", { K::Options, { L"Controls", L"Interface", L"Action Bars", L"Combat", L"Nameplates", L"Graphics", L"Audio", L"Language" }, { L"Auto loot", L"Interact key", L"Camera speed", L"UI scale", L"Resolution", L"Show names" } } },
        { "Chat Settings", { K::Options, { L"General", L"Guild", L"Combat log", L"Channels" }, { L"Say", L"Yell", L"Party", L"Guild", L"Font size", L"Fade" } } },
        { "Edit Mode Settings", { K::Options, {}, { L"Size", L"Opacity", L"Columns", L"Snap" } } },
        { "Edit Mode", { K::Options, {}, { L"Layout", L"Show grid", L"Grid spacing", L"Snap", L"Unit frames", L"Bars" } } },
        { "Gear Score", { K::Split, { L"Head  61", L"Neck  58", L"Shoulders  63", L"Chest  63", L"Hands  60", L"Weapon  65" }, { L"Your gear", L"Average item level  61.4", L"3 pieces to improve", L"Best next: Head" } } },
        { "In-game Tests", { K::List, { L"Passed  \u2022  Player Frame shows your health", L"Passed  \u2022  Action bars fire in combat", L"Passed  \u2022  Mini map turns", L"Waiting  \u2022  Join a group for the party test" }, { L"Run all", L"Copy the report" } } },
        { "Forever Bugs", { K::List, { L"No errors in this session", L"Earlier  \u2022  2 warnings" }, { L"Copy", L"Clear" } } },
        { "Design Chooser", { K::List, { L"Halo Animated", L"Plume Static", L"Healer Animated", L"Minimal Static" }, { L"Use this design" } } },
        { "Formalize Group Finder", { K::Split, { L"Everywhere  12", L"The Deadmines  4", L"Wailing Caverns  3", L"Scarlet Monastery  3", L"Uldaman  2" }, { L"The Deadmines  -  needs Healer", L"Wailing Caverns  -  needs Tank, Damage", L"Uldaman  -  Healer", L"", L"LF1M The Deadmines, need healer" } } },
        { "Alt Overview", { K::List, { L"Aileena Falanaar  \u2022  60 Druid  \u2022  1 284g", L"Nightpaw  \u2022  42 Hunter  \u2022  96g", L"Mirelle Ashford  \u2022  18 Mage  \u2022  4g" }, {} } },
        { "AddOn List", { K::Options, {}, { L"Formalize Addon", L"All characters", L"Load out of date AddOns" } } },
        { "Key Bindings", { K::List, { L"Move forward  \u2022  W", L"Jump  \u2022  Space", L"Action Button 1  \u2022  1", L"Action Button 2  \u2022  2", L"Open all bags  \u2022  B", L"World map  \u2022  M" }, { L"Unbind", L"Default", L"Okay" } } },
        { "Dungeon Journal", { K::Split, { L"Molten Core", L"Onyxia's Lair", L"Blackwing Lair", L"Zul'Gurub", L"Scholomance", L"Stratholme" }, { L"Molten Core", L"Ten bosses, 40 players", L"", L"Abilities", L"Loot" } } },
        { "Raid Info", { K::List, { L"Molten Core  \u2022  3d 4h", L"Onyxia's Lair  \u2022  1d 9h", L"Zul'Gurub  \u2022  9h" }, { L"Close" } } },
        { "Raid and Group Tools", { K::Buttons, { L"Ready check", L"Pull in 10", L"Role check", L"Markers" }, {} } },
        { "Flight Map", { K::Map, {}, {} } },
        { "Item Socketing", { K::Ask, { L"Choose the gems for this item" }, { L"Apply" } } },
        { "Ready Check", { K::Ask, { L"Brakka Stonefist asks: are you ready?" }, { L"Ready", L"Not ready" } } },
        { "Dungeon Ready", { K::Ask, { L"Your dungeon is ready", L"The Deadmines", L"Your role: Healer" }, { L"Enter", L"Leave the queue" } } },
        { "Group Invite", { K::Ask, { L"Thaelis Dawnwhisper invites you to a group.", L"Your role: Healer" }, { L"Accept", L"Decline" } } },
        { "Friend Request", { K::Ask, { L"Add a friend", L"Name: Thaelis Dawnwhisper" }, { L"Add", L"Cancel" } } },
        { "Report Player", { K::Ask, { L"What is the problem?", L"Spam", L"Cheating", L"Language" }, { L"Send", L"Cancel" } } },
        { "Prompts", { K::Ask, { L"Reload to use the new layout?" }, { L"Reload", L"Later" } } },
        { "Stack Split", { K::Ask, { L"\u2039   7   \u203A" }, { L"Okay", L"Cancel" } } },
        { "Stopwatch and Alarm", { K::Ask, { L"21:37", L"Alarm: 22:30", L"0:12:46" }, { L"Start", L"Reset" } } },
        { "Colour Picker", { K::Options, {}, { L"Red", L"Green", L"Blue", L"Opacity" } } },
        { "Action Bar Setup", { K::Options, {}, { L"Buttons", L"Rows", L"Show numbers" } } },
    };
    return k;
}

struct Painter {
    Gfx& g;
    float a;
    Color white, soft, gold, line, raised, accent;
    Painter(Gfx& gfx, float alpha) : g(gfx), a(alpha), white(Color::Rgb(0xF0F0F0, a)), soft(Color::Rgb(0xA8B0B8, a)), gold(Color::Rgb(0xFFD24A, a)),
        line(Color::Rgb(0x343A42, a)), raised(Color::Rgb(0x262B32, a)), accent(Color::Rgb(0x4A90C8, a)) {}

    void Text(const std::wstring& s, const Rect& r, const Color& c, Align al = Align::Left, double size = 12) {
        if (r.W() > 8 && r.H() > 6) g.Text(s, r, (float)std::min(size, r.H() * 0.8), c, al);
    }
    void Icon(const Rect& r, int i) {
        static const int k[] = { 0x8C4A3A, 0x3A6E8C, 0x5E8C3A, 0x7A4A8C, 0x8C7A3A, 0x3A8C78, 0x8C3A5E, 0x4A5A8C };
        g.FillRect(r, Color::Rgb(k[(i * 5 + i / 8) % 8], a));
        g.FillCircle(r.Center(), (float)(r.W() * 0.24), Color::Rgb(0xFFFFFF, 0.28f * a));
        g.DrawRect(r, Color::Rgb(0x000000, 0.9f * a), 1.f);
    }
    void Button(const Rect& r, const std::wstring& s) {
        g.FillRect(r, raised);
        g.DrawRect(r, line, 1.f);
        Text(s, { r.l + 3, r.t, r.r - 3, r.b }, white, Align::Center);
    }
    // Buttons side by side at the bottom; returns what is left above them.
    Rect Bottom(const Rect& b, const std::vector<const wchar_t*>& names) {
        if (names.empty()) return b;
        const double gap = 6, h = std::min(24.0, b.H() * 0.34), w = std::min(130.0, (b.W() - gap * (double)(names.size() - 1)) / (double)names.size());
        double x = b.r - w * (double)names.size() - gap * (double)(names.size() - 1);
        for (auto* n : names) { Button({ x, b.b - h, x + w, b.b }, n); x += w + gap; }
        return { b.l, b.t, b.r, b.b - h - 8 };
    }
    // Rows one below the other, the first or the picked one lit.
    void Entries(const Rect& b, const std::vector<const wchar_t*>& names, double step, int picked) {
        double y = b.t;
        int i = 0;
        for (auto* n : names) {
            if (y + step > b.b + 0.5) break;
            const Rect r{ b.l, y, b.r, y + step - 3 };
            g.FillRect(r, i == picked ? accent.WithAlpha(0.55f * a) : i % 2 ? raised.WithAlpha(0.45f * a) : raised.WithAlpha(0.75f * a));
            Text(n, { r.l + 8, r.t, r.r - 6, r.b }, i == picked ? white : soft);
            y += step;
            ++i;
        }
    }
    void Scroll(const Rect& b) {
        g.FillRect({ b.r - 6, b.t, b.r, b.b }, raised);
        g.FillRect({ b.r - 6, b.t, b.r, b.t + b.H() * 0.4 }, Color::Rgb(0x5A6470, a));
    }
    void Slots(const Rect& b, double cell, int most = 1000) {
        const int cols = std::max(1, (int)(b.W() / cell)), rows = std::max(1, (int)(b.H() / cell));
        const double x0 = b.l + (b.W() - cols * cell) / 2;
        for (int i = 0; i < std::min(most, cols * rows); ++i) {
            const Rect r{ x0 + (i % cols) * cell + 2, b.t + (i / cols) * cell + 2, x0 + (i % cols + 1) * cell - 2, b.t + (i / cols + 1) * cell - 2 };
            if (i % 5 == 3 || i > cols * rows * 3 / 4) { g.FillRect(r, Color::Rgb(0x0A0C0E, a)); g.DrawRect(r, line, 1.f); }
            else Icon(r, i);
        }
    }
    Rect Tabs(const Rect& b, const std::vector<const wchar_t*>& names) {
        if (names.empty()) return b;
        const double w = std::min(130.0, b.W() / (double)names.size());
        double x = b.l;
        for (size_t i = 0; i < names.size(); ++i, x += w) {
            const Rect r{ x, b.t, x + w - 4, b.t + 22 };
            g.FillRect(r, i ? raised : accent.WithAlpha(0.55f * a));
            Text(names[i], r, i ? soft : white, Align::Center, 11);
        }
        return { b.l, b.t + 30, b.r, b.b };
    }
};

void Body(Painter& p, const Look& k, Rect b) {
    Gfx& g = p.g;
    switch (k.kind) {
    case Kind::Buttons: {
        const double step = std::min(32.0, b.H() / (double)k.left.size());
        double y = b.t + (b.H() - step * (double)k.left.size()) / 2;
        for (auto* s : k.left) { p.Button({ b.l + 6, y + 2, b.r - 6, y + step - 3 }, s); y += step; }
        break;
    }
    case Kind::Doll: {
        const double cell = std::min(38.0, b.H() / 9.4), stats = k.left.empty() ? 30 : std::min(78.0, b.H() * 0.24);
        for (int i = 0; i < 16; ++i) {
            const double x = i < 8 ? b.l : b.r - cell, y = b.t + (i % 8) * cell;
            if (y + cell > b.b - (i % 8 > 5 ? 0 : 0)) continue;
            p.Icon({ x + 2, y + 2, x + cell - 2, y + cell - 2 }, i + 3);
        }
        const Rect m{ b.l + cell + 8, b.t + 2, b.r - cell - 8, b.b - stats - 6 };
        g.FillRect(m, Color::Rgb(0x161A20, p.a));
        const double u = std::min(m.W() * 0.9, m.H() * 0.55), cx = m.Center().x;
        g.PushClip(m);
        g.FillCircle({ cx, m.b + u * 0.12 }, (float)(u * 0.62), Color::Rgb(0x366E91, p.a));
        g.FillCircle({ cx, m.b - u * 0.72 }, (float)(u * 0.26), Color::Rgb(0xEBC0C8, p.a));
        g.PopClip();
        if (k.left.empty()) { p.Bottom({ m.l, m.b, m.r, b.b }, k.right); break; }
        const double step = std::min(18.0, stats / (double)std::max(k.left.size(), k.right.size()));
        for (size_t i = 0; i < k.left.size(); ++i) p.Text(k.left[i], { m.l + 2, m.b + 6 + step * i, cx - 4, m.b + 6 + step * (i + 1) }, p.soft, Align::Left, 11);
        for (size_t i = 0; i < k.right.size(); ++i) p.Text(k.right[i], { cx + 4, m.b + 6 + step * i, m.r, m.b + 6 + step * (i + 1) }, p.soft, Align::Left, 11);
        break;
    }
    case Kind::Icons: {
        const int cols = b.W() > 230 ? 2 : 1, rows = ((int)k.left.size() + cols - 1) / cols;
        const double cw = b.W() / cols, step = std::min(56.0, b.H() / std::max(1, rows)), s = std::min(38.0, step - 8);
        for (int i = 0; i < (int)k.left.size(); ++i) {
            const double x = b.l + (i % cols) * cw, y = b.t + (i / cols) * step;
            const Rect ic{ x + 2, y + 4, x + 2 + s, y + 4 + s };
            if (std::wstring(k.left[i]) == L"Empty") { g.FillRect(ic, Color::Rgb(0x0A0C0E, p.a)); g.DrawRect(ic, p.line, 1.f); continue; }
            p.Icon(ic, i);
            p.Text(k.left[i], { ic.r + 7, ic.t, x + cw - 4, ic.Center().y + 1 }, p.white);
            p.Text(k.right[(size_t)i % k.right.size()], { ic.r + 7, ic.Center().y + 1, x + cw - 4, ic.b }, p.gold, Align::Left, 11);
        }
        break;
    }
    case Kind::Tree: {
        const Rect r = p.Tabs(b, k.left);
        const double cw = r.W() / 4, rh = r.H() / 7, s = std::min({ cw, rh, 40.0 }) * 0.78;
        static const char* kTree[] = { ".xx.", "xx.x", ".xx.", "x.xx", ".x..", "xx.x", ".x.." };
        auto at = [&](int c, int y) { return Vec2{ r.l + cw * (c + 0.5), r.t + rh * (y + 0.5) }; };
        for (int y = 0; y < 6; ++y) for (int c = 0; c < 4; ++c) if (kTree[y][c] == 'x' && kTree[y + 1][c] == 'x') g.Line(at(c, y), at(c, y + 1), y < 4 ? p.gold : p.line, 2.f);
        for (int y = 0, i = 0; y < 7; ++y) for (int c = 0; c < 4; ++c, ++i) if (kTree[y][c] == 'x') {
            const Vec2 m = at(c, y);
            const Rect ic{ m.x - s / 2, m.y - s / 2, m.x + s / 2, m.y + s / 2 };
            p.Icon(ic, i);
            if (y > 4) g.FillRect(ic, Color::Rgb(0x000000, 0.55f * p.a)); else g.DrawRect(ic, p.gold, 1.5f);
        }
        break;
    }
    case Kind::Split: {
        const double e = b.l + std::clamp(b.W() * 0.36, 90.0, 230.0);
        int picked = 0;
        while (picked + 1 < (int)k.left.size() && k.left[(size_t)picked + 1][0] == L' ' && k.left[(size_t)picked][0] != L' ') ++picked;
        p.Entries({ b.l, b.t, e, b.b }, k.left, 27, picked);
        const Rect r{ e + 10, b.t, b.r, b.b };
        g.FillRect(r, Color::Rgb(0x161A20, p.a));
        double y = r.t + 8;
        for (size_t i = 0; i < k.right.size() && y + 20 < r.b; ++i) { p.Text(k.right[i], { r.l + 12, y, r.r - 10, y + (i ? 20 : 24) }, i ? p.soft : p.white, Align::Left, i ? 12 : 15); y += i ? 24 : 32; }
        if (r.b - y > 60) p.Slots({ r.l + 10, y + 8, r.r - 10, y + 8 + std::min(88.0, r.b - y - 16) }, 42, (int)((r.W() - 20) / 42));
        break;
    }
    case Kind::List: {
        const Rect r = p.Bottom(b, k.right);
        p.Entries({ r.l, r.t, r.r - 12, r.b }, k.left, 30, 0);
        p.Scroll(r);
        break;
    }
    case Kind::Grid: {
        const Rect r = p.Bottom(p.Tabs(b, k.left), k.right);
        p.Slots(r, std::max(40.0, r.W() / 14));
        break;
    }
    case Kind::Page: {
        const Rect r = p.Bottom(b, k.right);
        double y = r.t + 6;
        for (size_t i = 0; i < k.left.size() && y + 18 < r.b; ++i) { p.Text(k.left[i], { r.l + 10, y, r.r - 10, y + (i ? 19 : 22) }, i ? p.soft : p.gold, Align::Left, i ? 12 : 14); y += i ? 21 : 26; }
        if (r.b - y > 48) p.Slots({ r.l + 10, y + 6, r.r - 10, y + 48 }, 42, 3);
        break;
    }
    case Kind::Map: {
        g.FillRect(b, Color::Rgb(0x2E4A5C, p.a));
        const std::vector<Vec2> at = { { 0.2, 0.22 }, { 0.38, 0.4 }, { 0.3, 0.68 }, { 0.56, 0.3 }, { 0.62, 0.62 }, { 0.8, 0.46 } };
        auto q = [&](const Vec2& v) { return Vec2{ b.l + b.W() * v.x, b.t + b.H() * v.y }; };
        g.PushClip(b);
        g.FillCircle(q({ 0.32, 0.46 }), (float)(b.H() * 0.4), Color::Rgb(0x486E4C, p.a));
        g.FillCircle(q({ 0.7, 0.5 }), (float)(b.H() * 0.36), Color::Rgb(0x5C6A3E, p.a));
        g.PopClip();
        for (auto [i, j] : { std::pair<int, int>{ 0, 1 }, { 1, 2 }, { 1, 3 }, { 3, 4 }, { 3, 5 }, { 4, 5 } }) g.Line(q(at[(size_t)i]), q(at[(size_t)j]), p.gold.WithAlpha(0.7f * p.a), 1.5f);
        for (size_t i = 0; i < at.size(); ++i) { g.FillCircle(q(at[i]), 7, Color::Rgb(0x101010, p.a)); g.FillCircle(q(at[i]), 5, i == 1 ? Color::Rgb(0x4DFF82, p.a) : p.gold); }
        break;
    }
    case Kind::Month: {
        p.Text(L"December", { b.l, b.t, b.r, b.t + 24 }, p.white, Align::Center, 15);
        static const wchar_t* kDay[] = { L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun" };
        const double cw = b.W() / 7, top = b.t + 48, rh = (b.b - top) / 5;
        for (int i = 0; i < 7; ++i) p.Text(kDay[i], { b.l + i * cw, b.t + 26, b.l + (i + 1) * cw, top - 2 }, p.soft, Align::Center, 11);
        for (int i = 0; i < 35; ++i) {
            const Rect r{ b.l + (i % 7) * cw + 2, top + (i / 7) * rh + 2, b.l + (i % 7 + 1) * cw - 2, top + (i / 7 + 1) * rh - 2 };
            const bool in = i >= 1 && i <= 31;
            g.FillRect(r, in ? p.raised : p.raised.WithAlpha(0.35f * p.a));
            if (in) p.Text(std::to_wstring(i), { r.l + 5, r.t + 2, r.r, r.t + 18 }, p.soft, Align::Left, 11);
            if (in && i % 7 == 6 && r.H() > 40) { g.FillRect({ r.l + 3, r.b - 18, r.r - 3, r.b - 3 }, p.accent.WithAlpha(0.6f * p.a)); p.Text(L"Raid 19:30", { r.l + 6, r.b - 18, r.r - 3, r.b - 3 }, p.white, Align::Left, 10); }
            if (i == 23) g.DrawRect(r, p.gold, 1.5f);
        }
        break;
    }
    case Kind::Options: {
        double l = b.l;
        if (!k.left.empty()) { l = b.l + std::clamp(b.W() * 0.28, 90.0, 200.0); p.Entries({ b.l, b.t, l, b.b }, k.left, 27, 0); l += 14; }
        const double mid = l + (b.r - l) * 0.45, step = std::min(34.0, b.H() / (double)std::max<size_t>(1, k.right.size()));
        double y = b.t;
        for (size_t i = 0; i < k.right.size(); ++i, y += step) {
            const double cy = y + step / 2;
            p.Text(k.right[i], { l + 2, cy - 10, mid - 4, cy + 10 }, p.soft);
            if (i % 3 == 0 && k.right[0] != std::wstring(L"Red")) { g.FillRect({ mid, cy - 8, mid + 16, cy + 8 }, p.raised); g.FillRect({ mid + 4, cy - 4, mid + 12, cy + 4 }, p.accent); }
            else if (i % 3 == 1 && k.right[0] != std::wstring(L"Red")) { g.FillRect({ mid, cy - 10, b.r - 4, cy + 10 }, p.raised); p.Text(L"On", { mid + 8, cy - 10, b.r - 24, cy + 10 }, p.white); p.Text(L"\u25BE", { b.r - 24, cy - 10, b.r - 6, cy + 10 }, p.white, Align::Center); }
            else { const double x1 = b.r - 10, x = mid + (x1 - mid) * 0.62; g.FillRect({ mid, cy - 2, x1, cy + 2 }, p.raised); g.FillRect({ mid, cy - 2, x, cy + 2 }, p.accent); g.FillCircle({ x, cy }, 6, p.white); }
        }
        break;
    }
    case Kind::Ask: {
        const Rect r = p.Bottom(b, k.right);
        const double step = std::min(26.0, r.H() / (double)k.left.size());
        double y = r.t + (r.H() - step * (double)k.left.size()) / 2;
        for (size_t i = 0; i < k.left.size(); ++i, y += step) p.Text(k.left[i], { r.l + 4, y, r.r - 4, y + step }, i ? p.soft : p.white, Align::Center, i ? 12 : 14);
        break;
    }
    }
}

} // namespace

bool Known(const std::string& type) { return Looks().count(type) > 0; }

void Draw(Gfx& g, const std::string& type, const Rect& box, float alpha) {
    FZ_TRACE();
    const auto it = Looks().find(type);
    if (it == Looks().end()) return;
    const double m = std::clamp(std::min(box.W(), box.H()) * 0.04, 4.0, 14.0);
    const Rect b{ box.l + m, box.t + m, box.r - m, box.b - m };
    if (b.W() < 20 || b.H() < 14) return;
    Painter p(g, alpha);
    Body(p, it->second, b);
}

} // namespace fz::windowpreview
