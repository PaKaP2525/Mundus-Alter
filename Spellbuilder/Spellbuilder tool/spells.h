#pragma once
// Finding a spell from its decoded components (and the class symbol).
#include "features.h"
#include <string>
#include <vector>

// ---- Class symbol ----
// Spells that share all six components are told apart by a small symbol in the
// middle of the circle: a few "pips", each standing for a class that can cast
// the spell. Four pips are enough to separate every spell of the dictionary.
constexpr int NUM_CLASSES = 8;
extern const char* const CLASS_NAMES[NUM_CLASSES];   // Bard ... Wizard

constexpr int NUM_MARK_PIPS = 4;
// Which classes get a pip (indices into CLASS_NAMES): Bard, Cleric, Druid, Paladin.
constexpr int MARK_CLASS[NUM_MARK_PIPS] = {0, 1, 2, 3};

std::string pipLabel(int pip);          // two letters, e.g. "Ba"
std::string markLabel(unsigned mark);   // e.g. "Ba Cl", or "none"

// One line of the spell dictionary, as written in the data (see spell_data.cpp).
struct RawSpell {
    const char* name;
    const char* level;
    const char* school;
    const char* damage;
    const char* area;
    const char* range;
    const char* duration;
    const char* classes;   // "Bard/Cleric/..."
};
extern const RawSpell RAW_SPELLS[];
extern const int NUM_RAW_SPELLS;

// A spell with its components resolved to feature numbers (-1 if a name could
// not be resolved, which the tests check never happens).
struct KnownSpell {
    std::string name;
    int level = -1, school = -1, damageType = -1, area = -1, range = -1, duration = -1;
    unsigned classes = 0;   // bit c set = castable by CLASS_NAMES[c]
    unsigned mark = 0;      // the class symbol of this spell: bit p set = pip p on
};

const std::vector<KnownSpell>& spellDatabase();

// Spells whose six components all equal the decoded ones (the class symbol is
// ignored). Several spells can share the same components.
// Results are in dictionary (alphabetical) order.
std::vector<const KnownSpell*> candidateSpells(const Spell& decoded);

// Candidates, narrowed with the class symbol when several share the components:
// a unique candidate is returned as is; otherwise only the candidates whose
// class symbol equals decoded.classMark are kept (possibly none).
std::vector<const KnownSpell*> findSpells(const Spell& decoded);

struct SpellMatch {
    const KnownSpell* spell;
    int score;   // how many of the 6 components are equal (0..6)
};

// Spells that match at least minScore components, best first, at most
// maxResults. Useful when nothing matches exactly.
std::vector<SpellMatch> closestSpells(const Spell& decoded, int minScore, int maxResults);

// The links that draw this spell: one pattern per attribute (level ... duration),
// starting at dot 0. The class symbol is not part of the links, see KnownSpell::mark.
std::vector<Link> spellLinks(const KnownSpell& spell);

// Spells whose name contains every word of the query, ignoring case. Names that
// start with the query come first, then names where a word starts with it, then
// the others (each group in dictionary order). Returns at most maxResults.
std::vector<const KnownSpell*> searchSpells(const std::string& query, int maxResults);
