#pragma once
// Spell rules: what each layer's dictionary index means.
#include "graph.h"
#include <array>
#include <string>
#include <vector>

// Layer length -> attribute:
//   1 = level, 2 = school, 3 = damage type, 4 = area, 5 = range, 6 = duration

// Number of features of the attribute for link length len.
int featureCount(int len);

// Human-readable name of a feature, e.g. featureName(2, 4) == "Evocation",
// featureName(5, 14) == "Point (120 feet)". Returns "-" for no feature.
std::string featureName(int len, int feature);

// Feature number whose name equals `name` (case-insensitive), or -1.
// e.g. featureByName(4, "cube (20)") finds "Cube (20)".
int featureByName(int len, const std::string& name);

// The 13-character bit pattern of a feature (see features.cpp), "" if invalid.
const char* featurePattern(int len, int feature);

struct Spell {
    std::array<LayerBits, MAX_LEN + 1> raw{};   // raw bits per layer (index = length)
    std::array<int, MAX_LEN + 1> index{};       // dictionary index per layer (0..631)
    // Feature numbers (0-based, as ordered in features.cpp), or -1 if the layer
    // matches nothing (an empty layer is the "Blank"/"None" feature, except for levels).
    int level      = -1;   // length 1
    int school     = -1;   // length 2
    int damageType = -1;   // length 3
    int area       = -1;   // length 4
    int range      = -1;   // length 5
    int duration   = -1;   // length 6
    // Class symbol drawn in the middle of the circle (not part of the links):
    // bit p is set when pip p is on. Only used to tell apart spells that share
    // all six components, see spells.h. Set by the caller, not by decodeSpell.
    unsigned classMark = 0;
};

Spell decodeSpell(const std::vector<Link>& links);
