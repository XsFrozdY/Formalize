// Animation data (checklist 1.13): every level has a timeline with transform
// channels; times are milliseconds (shown as H:M:S;ms). Stored on the node as
// props "anim.<channel>" = "ms:value:mode;ms:value:mode", so the project file
// keeps it without a format change.
#pragma once
#include "Doc/Node.h"
#include <string>
#include <vector>

namespace fz::anim {

enum class Interp { Linear = 0, EaseIn, EaseOut, EaseInOut, Hold, Bezier, AutoBezier, Continuous, Count };
const wchar_t* InterpName(Interp i);
Interp NextInterp(Interp i);

struct Key { double ms = 0; double value = 0; Interp mode = Interp::Linear; };

// def: the value without keyframes (for Position, Scale and Rotation: no change to how it is drawn).
struct Channel { std::string id; std::wstring label; double def = 0; double lo = 0, hi = 0, step = 1; std::wstring unit; };
// What an item can animate: its transform, or an Effect's own settings (Data/EffectParams).
std::vector<Channel> Channels(const Node* n);
// Every point of a Component's shape, on its own: "pt.<point id>.x" / ".y", in px from where it is drawn.
std::string PointChannel(int pointId, bool y);
Channel ChannelNamed(const Node* n, const std::string& id);
// The channel a setting's keyframes are kept under ("effect.speed" -> "speed"; the rest as they are).
std::string ChannelOf(const std::string& settingKey);
// True for the props that hold keyframes (not anim.mode, anim.trigger, ...).
bool IsKeyProp(const std::string& propKey);
bool HasOwnKeys(const Node* n);
bool HasPointKeys(const Node* n);
// Drops the keyframes of points that are no longer in the shape.
void ForgetPoints(Node* n);

std::vector<Key> Read(const Node* n, const std::string& channel);
void Write(Node* n, const std::string& channel, std::vector<Key> keys);
// A keyframe with this value at the item's own time for `ms` (the one there changes, else a new one).
void SetKey(Node* n, const std::string& channel, double ms, double value);
bool KeyAt(const Node* n, const std::string& channel, double ms);
void RemoveKey(Node* n, const std::string& channel, double ms);
double Evaluate(const std::vector<Key>& keys, double ms, double def);
double Speed(const std::vector<Key>& keys, double ms, double def);   // value per second (speed graph)

enum class Mode { Once, Loop, Continuous, Endless };
Mode ItemMode(const Node* n);
double Length(const Node* n);                // last keyframe of the item and everything inside it
// When a particle Effect makes particles: from..to (ms), again and again when loop. No to (< 0): forever.
struct Making { double from = 0, to = -1; bool loop = false; };
Making MakingOf(const Node* fx);
double LocalTime(const Node* n, double ms);  // applies Loop / Endless with start and end points

std::wstring FormatTime(double ms);          // "0:00:01;250"
bool ParseTime(const std::wstring& s, double& ms);

} // namespace fz::anim
