#include "spells.h"
#include <algorithm>
#include <cctype>
#include <cstring>

const char* const CLASS_NAMES[NUM_CLASSES] = {
    "Bard", "Cleric", "Druid", "Paladin", "Ranger", "Sorcerer", "Warlock", "Wizard"
};

std::string pipLabel(int pip) {
    return std::string(CLASS_NAMES[MARK_CLASS[pip]]).substr(0, 2);
}

std::string markLabel(unsigned mark) {
    std::string s;
    for (int p = 0; p < NUM_MARK_PIPS; ++p) {
        if (mark & (1u << p)) s += (s.empty() ? "" : " ") + pipLabel(p);
    }
    return s.empty() ? "none" : s;
}

static unsigned parseClasses(const char* text) {
    unsigned mask = 0;
    std::string s = text;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('/', start);
        if (end == std::string::npos) end = s.size();
        std::string name = s.substr(start, end - start);
        for (int c = 0; c < NUM_CLASSES; ++c) {
            if (name == CLASS_NAMES[c]) mask |= 1u << c;
        }
        start = end + 1;
    }
    return mask;
}

static unsigned markOf(unsigned classes) {
    unsigned mark = 0;
    for (int p = 0; p < NUM_MARK_PIPS; ++p) {
        if (classes & (1u << MARK_CLASS[p])) mark |= 1u << p;
    }
    return mark;
}

const std::vector<KnownSpell>& spellDatabase() {
    static const std::vector<KnownSpell> db = [] {
        std::vector<KnownSpell> v;
        v.reserve(NUM_RAW_SPELLS);
        for (int i = 0; i < NUM_RAW_SPELLS; ++i) {
            const RawSpell& r = RAW_SPELLS[i];
            KnownSpell k;
            k.name       = r.name;
            k.level      = featureByName(1, r.level);
            k.school     = featureByName(2, r.school);
            k.damageType = featureByName(3, r.damage);
            k.area       = featureByName(4, r.area);
            k.range      = featureByName(5, r.range);
            k.duration   = featureByName(6, r.duration);
            k.classes    = parseClasses(r.classes);
            k.mark       = markOf(k.classes);
            v.push_back(k);
        }
        return v;
    }();
    return db;
}

// Number of components (out of 6) that are equal and known.
static int matchScore(const KnownSpell& k, const Spell& s) {
    int score = 0;
    if (s.level      >= 0 && k.level      == s.level)      ++score;
    if (s.school     >= 0 && k.school     == s.school)     ++score;
    if (s.damageType >= 0 && k.damageType == s.damageType) ++score;
    if (s.area       >= 0 && k.area       == s.area)       ++score;
    if (s.range      >= 0 && k.range      == s.range)      ++score;
    if (s.duration   >= 0 && k.duration   == s.duration)   ++score;
    return score;
}

std::vector<const KnownSpell*> candidateSpells(const Spell& decoded) {
    std::vector<const KnownSpell*> out;
    for (const KnownSpell& k : spellDatabase()) {
        if (matchScore(k, decoded) == 6) out.push_back(&k);
    }
    return out;
}

std::vector<const KnownSpell*> findSpells(const Spell& decoded) {
    std::vector<const KnownSpell*> cands = candidateSpells(decoded);
    if (cands.size() <= 1) return cands;
    std::vector<const KnownSpell*> out;
    for (const KnownSpell* k : cands) {
        if (k->mark == decoded.classMark) out.push_back(k);
    }
    return out;
}

std::vector<SpellMatch> closestSpells(const Spell& decoded, int minScore, int maxResults) {
    std::vector<SpellMatch> out;
    for (const KnownSpell& k : spellDatabase()) {
        int score = matchScore(k, decoded);
        if (score >= minScore) out.push_back({&k, score});
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const SpellMatch& a, const SpellMatch& b) { return a.score > b.score; });
    if ((int)out.size() > maxResults) out.resize(maxResults);
    return out;
}

std::vector<Link> spellLinks(const KnownSpell& spell) {
    const int features[MAX_LEN + 1] = {0, spell.level, spell.school, spell.damageType,
                                       spell.area, spell.range, spell.duration};
    std::vector<Link> links;
    for (int len = 1; len <= MAX_LEN; ++len) {
        const char* pattern = featurePattern(len, features[len]);
        for (int i = 0; i < NUM_DOTS && pattern[i]; ++i) {
            if (pattern[i] == '1') links.push_back({i, (i + len) % NUM_DOTS});
        }
    }
    return links;
}

static std::string lowerCase(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

std::vector<const KnownSpell*> searchSpells(const std::string& query, int maxResults) {
    // split the query into words
    std::vector<std::string> words;
    std::string current;
    for (char ch : lowerCase(query)) {
        if (ch == ' ') {
            if (!current.empty()) words.push_back(current);
            current.clear();
        } else {
            current += ch;
        }
    }
    if (!current.empty()) words.push_back(current);
    if (words.empty()) return {};

    std::string whole;
    for (size_t i = 0; i < words.size(); ++i) whole += (i ? " " : "") + words[i];

    std::vector<const KnownSpell*> groups[3];   // starts with the query / a word starts with it / contains
    for (const KnownSpell& k : spellDatabase()) {
        std::string name = lowerCase(k.name);
        bool all = true;
        for (const std::string& w : words) {
            if (name.find(w) == std::string::npos) { all = false; break; }
        }
        if (!all) continue;
        if (name.compare(0, whole.size(), whole) == 0) groups[0].push_back(&k);
        else if (name.find(" " + words[0]) != std::string::npos) groups[1].push_back(&k);
        else groups[2].push_back(&k);
    }

    std::vector<const KnownSpell*> out;
    for (auto& g : groups)
        for (const KnownSpell* k : g)
            if ((int)out.size() < maxResults) out.push_back(k);
    return out;
}
