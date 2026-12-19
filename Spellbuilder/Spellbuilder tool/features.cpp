#include "features.h"
#include <array>
#include <cctype>

// ---------------------------------------------------------------------------
// Feature tables for the 13-dot system (links of length 1..6).
// Each feature has a name and the bit pattern drawn for it: character i is the
// link from dot i to dot (i + k) % 13, where k is the attribute's link length.
// Patterns are matched by shape, so any rotation of the drawing decodes the same.
//
// The keys follow the same rule as the updated 11-dot keys: feature j of an
// attribute is entry j of the sorted dictionary of cyclically unique 13-bit
// numbers (entry j + 1 for levels, which have no blank). Names and order are
// unchanged from the 11-dot keys; duration is the new 6th attribute, with
// "Instantaneous" as the empty layer.
// ---------------------------------------------------------------------------

struct Feature {
    const char* name;
    const char* pattern;
};

// k = 1 (no blank: a level always has at least one link)
static const std::vector<Feature> LEVELS = {
    {"0", "0000000000001"},
    {"1", "0000000000011"},
    {"2", "0000000000101"},
    {"3", "0000000000111"},
    {"4", "0000000001001"},
    {"5", "0000000001011"},
    {"6", "0000000001101"},
    {"7", "0000000001111"},
    {"8", "0000000010001"},
    {"9", "0000000010011"},
};

// k = 2
static const std::vector<Feature> SCHOOLS = {
    {"Blank", "0000000000000"},
    {"Abjuration", "0000000000001"},
    {"Conjuration", "0000000000011"},
    {"Divination", "0000000000101"},
    {"Enchantment", "0000000000111"},
    {"Evocation", "0000000001001"},
    {"Illusion", "0000000001011"},
    {"Necromancy", "0000000001101"},
    {"Transmutation", "0000000001111"},
};

// k = 3
static const std::vector<Feature> DAMAGE_TYPES = {
    {"None", "0000000000000"},
    {"Acid", "0000000000001"},
    {"Bludgeoning", "0000000000011"},
    {"Cold", "0000000000101"},
    {"Fire", "0000000000111"},
    {"Force", "0000000001001"},
    {"Lightning", "0000000001011"},
    {"Necrotic", "0000000001101"},
    {"Piercing", "0000000001111"},
    {"Poison", "0000000010001"},
    {"Psychic", "0000000010011"},
    {"Radiant", "0000000010101"},
    {"Slashing", "0000000010111"},
    {"Thunder", "0000000011001"},
};

// k = 4
static const std::vector<Feature> AREAS = {
    {"None", "0000000000000"},
    {"Cone (15)", "0000000000001"},
    {"Cone (30)", "0000000000011"},
    {"Cone (40)", "0000000000101"},
    {"Cone (60)", "0000000000111"},
    {"Cube (10)", "0000000001001"},
    {"Cube (100)", "0000000001011"},
    {"Cube (15)", "0000000001101"},
    {"Cube (150)", "0000000001111"},
    {"Cube (20)", "0000000010001"},
    {"Cube (200)", "0000000010011"},
    {"Cube (2500)", "0000000010101"},
    {"Cube (30)", "0000000010111"},
    {"Cube (40)", "0000000011001"},
    {"Cube (40000)", "0000000011011"},
    {"Cube (5)", "0000000011101"},
    {"Cube (5280)", "0000000011111"},
    {"Cylinder (10)", "0000000100001"},
    {"Cylinder (20)", "0000000100011"},
    {"Cylinder (40)", "0000000100101"},
    {"Cylinder (5)", "0000000100111"},
    {"Cylinder (50)", "0000000101001"},
    {"Cylinder (60)", "0000000101011"},
    {"Line (100)", "0000000101101"},
    {"Line (50)", "0000000101111"},
    {"Line (60)", "0000000110001"},
    {"Line (90)", "0000000110011"},
    {"Sphere (10)", "0000000110101"},
    {"Sphere (100)", "0000000110111"},
    {"Sphere (15)", "0000000111001"},
    {"Sphere (20)", "0000000111011"},
    {"Sphere (30)", "0000000111101"},
    {"Sphere (360)", "0000000111111"},
    {"Sphere (40)", "0000001000001"},
    {"Sphere (5)", "0000001000011"},
    {"Sphere (60)", "0000001000101"},
};

// k = 5
static const std::vector<Feature> RANGES = {
    {"Blank", "0000000000000"},
    {"1 Mile", "0000000000001"},
    {"10 Feet", "0000000000011"},
    {"100 Feet", "0000000000101"},
    {"120 Feet", "0000000000111"},
    {"150 Feet", "0000000001001"},
    {"30 Feet", "0000000001011"},
    {"300 Feet", "0000000001101"},
    {"5 Feet", "0000000001111"},
    {"500 Feet", "0000000010001"},
    {"500 Miles", "0000000010011"},
    {"60 Feet", "0000000010101"},
    {"90 Feet", "0000000010111"},
    {"Self", "0000000011001"},
    {"Sight", "0000000011011"},
    {"Special", "0000000011101"},
    {"Touch", "0000000011111"},
    {"Unlimited", "0000000100001"},
};

// k = 6 (new attribute)
static const std::vector<Feature> DURATIONS = {
    {"Instantaneous", "0000000000000"},
    {"1 hour", "0000000000001"},
    {"1 minute", "0000000000011"},
    {"1 round", "0000000000101"},
    {"10 days", "0000000000111"},
    {"10 minutes", "0000000001001"},
    {"24 hours", "0000000001011"},
    {"30 days", "0000000001101"},
    {"7 days", "0000000001111"},
    {"8 hours", "0000000010001"},
    {"Special", "0000000010011"},
    {"Until dispelled", "0000000010101"},
    {"Up to 1 hour", "0000000010111"},
    {"Up to 1 minute", "0000000011001"},
    {"Up to 1 round", "0000000011011"},
    {"Up to 10 minutes", "0000000011101"},
    {"Up to 2 hours", "0000000011111"},
    {"Up to 24 hours", "0000000100001"},
    {"Up to 8 hours", "0000000100011"},
};

static const std::vector<Feature>& table(int len) {
    static const std::array<const std::vector<Feature>*, MAX_LEN + 1> tables = {
        nullptr, &LEVELS, &SCHOOLS, &DAMAGE_TYPES, &AREAS, &RANGES, &DURATIONS
    };
    return *tables[len];
}

static LayerBits patternToBits(const char* pattern) {
    LayerBits bits = 0;
    for (int i = 0; i < NUM_DOTS; ++i) {
        if (pattern[i] == '1') bits |= 1u << i;
    }
    return bits;
}

// Dictionary index of every feature's pattern, computed once.
static const std::vector<int>& featureIndices(int len) {
    static const std::array<std::vector<int>, MAX_LEN + 1> cache = [] {
        std::array<std::vector<int>, MAX_LEN + 1> c;
        for (int l = 1; l <= MAX_LEN; ++l) {
            for (const Feature& f : table(l)) {
                c[l].push_back(necklaceIndex(patternToBits(f.pattern)));
            }
        }
        return c;
    }();
    return cache[len];
}

int featureCount(int len) {
    return (int)table(len).size();
}

std::string featureName(int len, int feature) {
    if (feature < 0 || feature >= featureCount(len)) return "-";
    return table(len)[feature].name;
}

static bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
    }
    return true;
}

int featureByName(int len, const std::string& name) {
    const std::vector<Feature>& t = table(len);
    for (int f = 0; f < (int)t.size(); ++f) {
        if (equalsIgnoreCase(t[f].name, name)) return f;
    }
    return -1;
}

const char* featurePattern(int len, int feature) {
    if (feature < 0 || feature >= featureCount(len)) return "";
    return table(len)[feature].pattern;
}

// Which feature of this attribute has the same shape as the layer?
// -1 if the layer matches no feature (e.g. an empty level layer).
static int featureFromLayer(int len, int dictionaryIndex) {
    const std::vector<int>& idx = featureIndices(len);
    for (int f = 0; f < (int)idx.size(); ++f) {
        if (idx[f] == dictionaryIndex) return f;
    }
    return -1;
}

Spell decodeSpell(const std::vector<Link>& links) {
    Spell s;
    for (int len = 1; len <= MAX_LEN; ++len) {
        s.raw[len]   = layerBits(links, len);
        s.index[len] = necklaceIndex(s.raw[len]);
    }
    s.level      = featureFromLayer(1, s.index[1]);
    s.school     = featureFromLayer(2, s.index[2]);
    s.damageType = featureFromLayer(3, s.index[3]);
    s.area       = featureFromLayer(4, s.index[4]);
    s.range      = featureFromLayer(5, s.index[5]);
    s.duration   = featureFromLayer(6, s.index[6]);
    return s;
}
