// Tutorial Mode (the button right of the "?"): goes through every tool and its settings, one task at a time.
// What it says is Data-like, in TutorialSteps.cpp; the window, the ring round what it talks about and the
// watching of tasks are in Tutorial.cpp.
#pragma once
#include "Doc/Vec.h"
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

namespace fz { class MainWindow; struct ToolInput; }

namespace fz::tutorial {

// One card. A task (done is set) goes on by itself when it is done and then says `good`; the others wait for Okay.
struct Card {
    std::wstring text;
    std::string at;                 // what the ring goes round: "icon:draw", "row:bar.source", "panel:tree", "area", "" = nothing
    std::function<bool()> done;
    std::wstring good;
    std::function<void()> begin;    // brings about what the card needs (also after a Skip)
    std::function<bool(const ToolInput&)> canvas;   // which clicks the canvas takes meanwhile; none: it is locked
    std::function<void()> skip;     // Skip does the task itself (draws the shape, closes it, sets the path, ...)
};
struct Step { std::wstring title; std::vector<Card> cards; };
std::vector<Step> Steps();          // TutorialSteps.cpp

void Attach(MainWindow* w);
MainWindow* Window();
Rect Area();                        // the marked part of the canvas, in design pixels
void Ask();                         // "Do you want to take the tutorial?"
void Start();
void End();
bool Running();

// for the buttons and the self-test
struct State { int step = 0, card = 0; bool good = false, waiting = false; double left = 0; };
State Now();
void Okay();
void Skip();                        // the next button or task
void SkipStep();
void Wait(int seconds);             // 0 = the choice of how long
bool Locked();                      // the canvas takes no clicks for the tools now
bool Allows(const ToolInput& in);   // this click may go to the tool (always, when no tutorial runs)
void Point();                       // the circle closes in on what the card is about, once more
bool IsTask();                      // the card waits for something to be done
bool TargetShown();                 // what the card points at can be seen (or it points at nothing)
HWND GuideWindow();
HWND CircleWindow();
void Tick();                        // looks whether the task is done, moves the ring

} // namespace fz::tutorial
