// The logic trigger builder (checklist 1.13): stacks of Statement, Whom, Trigger and Duration that say
// when a timeline or an Effect plays. Kept on the item as "anim.logic", used when it plays "logic":
//   statement~whom~trigger~text~duration~ms~until;statement|...
// The game side is the addon's Logic.lua, with the same words and the same rules (Evaluate below).
#pragma once
#include "Doc/Node.h"
#include <functional>
#include <string>
#include <vector>

namespace fz::logic {

struct Stack {
    std::string statement = "if", whom = "player", trigger = "combat", text, duration = "loop";
    double ms = 1000;               // "stop at" and "until" a time
    std::string until = "combat";   // "until" a trigger (of the same Whom)
};

const char* Statements(bool first);   // "value=Label,..."; the first stack always begins with If
const char* Whoms();
const char* Triggers();
const char* Durations();
bool WantsText(const std::string& trigger);        // a spell, buff or command name
const wchar_t* TextLabel(const std::string& trigger);
bool WantsTime(const std::string& duration);
bool WantsUntil(const std::string& duration);
constexpr int kMany = 5;              // more stacks than this: a warning about speed

std::vector<Stack> Read(const std::string& prop);
std::string Write(const std::vector<Stack>& stacks);
// Only words the addon knows (an unknown one becomes the first of its list) and plain text.
Stack Clean(Stack s, bool first);

// Which stack's duration counts now (-1: nothing plays). is(i): whether stack i's trigger is true.
//   if            begins a branch                         and, or, nand, nor, xor, xnor   join the one before
//   thenif        only while what came before is true     elseif   when no branch before it is
//   else          when no branch before it is
int Evaluate(const std::vector<Stack>& stacks, const std::function<bool(int)>& is);

std::wstring Describe(const std::vector<Stack>& stacks);   // "if you are in combat and ... : loop"

} // namespace fz::logic
