// Store package metadata (checklist Part 6 "Package metadata"): what info.txt says about a
// shared package. Used by Share, the store index and update checks.
//   Name, Format, Section, Version, Created, Updated (Date = Updated, kept for older readers),
//   Author, AuthorId (the Designer install ID), Description, Parents, Packs,
//   Contains (the permanent IDs of every UI, Window and Widget in it: "ui:ID; window:ID; ...").
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::store {

// The Section dropdown of the store (Part 6, "Generated").
const std::vector<std::string>& Sections();

struct Meta {
    std::string name, format = "Formalize Project File 1", section, author, authorId, description, parents, packs;
    int version = 1;
    std::string created, updated;            // "YYYY-MM-DD HH:MM:SS" UTC
    std::vector<std::string> contains;       // "level:ID"
};

// The section that fits the design best (the dropdown's names).
std::string GuessSection(const Document& doc);
// Every UI, Window and Widget, as "level:ID", in tree order.
std::vector<std::string> PartsOf(const Document& doc);

std::string ToInfo(const Meta& m);
// Reads info.txt text; unknown lines are ignored here (the upload check refuses them).
Meta FromInfo(const std::string& text);
// Sharing again: keeps Created and the ID, raises Version, sets Updated.
void Bump(Meta& m, const Meta& previous);
std::string NowUtc();

} // namespace fz::store
