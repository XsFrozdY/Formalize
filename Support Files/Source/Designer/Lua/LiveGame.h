// The live preview (checklist 1.15): the real addon, with an export of the open design, running in the
// Designer. An export goes into a folder of its own (Support Files\Live), the built-in Lua loads it into a
// stand-in for the game (Data\live_game.lua) that plays a short fight, and what the addon shows is drawn here.
// Everything but the drawing happens on threads of its own, so the Designer never waits for it.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

class Gfx;
class Document;

namespace live {

// One thing on the screen, in the design's pixels.
struct Item {
    enum Kind { Picture, Box, Text } kind = Box;
    float l = 0, t = 0, w = 0, h = 0, a = 1, r = 1, g = 1, b = 1, turn = 0;   // turn: radians, anticlockwise
    float cl = 0, ct = 0, cr = 0, cb = 0;                                    // only this part of the screen shows it
    std::string what;       // the picture's file, or the text
    std::string mask;
    float size = 12;        // of the text
    char h_ = 'C', v_ = 'M', outline = 'O';
    bool add = false;
    double id = 0;          // the same thing has the same number in every picture
};
struct Screen { std::vector<Item> items; double seconds = 0; bool combat = false, casting = false; double health = 1; int errors = 0; double ms = 0; };   // ms: how long the addon and its list took

enum class State { Off, Exporting, Loading, Running, Failed };

void Start(const Document& doc);        // (again: exports the design as it is now and starts over)
void Stop();
State Now();
bool On();                              // anything but Off
std::wstring Say();                     // a line for the player: what it is doing, or what went wrong
std::string Errors();                   // the Lua errors of the addon, a line each
std::shared_ptr<const Screen> Latest(); // null until the first picture
// Measuring: the fight goes on by one step of 40 ms only when Step says so (the same fight every time).
void SetManual(bool on);
void Step();
unsigned Count();                       // goes up with every new picture
// The latest picture, with the canvas' transform in place. New pictures are made a few at a time, so the first
// moments stay quick; `all` waits for every one of them. False while some are still missing.
bool Draw(Gfx& g, double pxPerUnit, bool all = false);

} // namespace live
} // namespace fz
