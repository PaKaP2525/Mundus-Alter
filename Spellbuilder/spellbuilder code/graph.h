#pragma once
// Pure graph logic: links, layers (subgraphs by length) and the encoding of a
// layer as a number. No raylib and no spell rules in here.
#include <string>
#include <vector>

constexpr int NUM_DOTS      = 13;
constexpr int MAX_LEN       = NUM_DOTS / 2;   // 6 possible link lengths
constexpr int NUM_NECKLACES = 632;            // unique patterns for n = 13 (guide, eq. 3)

struct Link {
    int a, b;
};

// Cyclic distance between two dot indices (always 1..MAX_LEN).
int linkLength(int a, int b);

bool linkExists(const std::vector<Link>& links, int a, int b);

// All links of one length: one subgraph of the decomposition.
std::vector<Link> layer(const std::vector<Link>& links, int len);

// A layer as a 13-bit number: bit i is set if the link between dot i and
// dot (i + len) % NUM_DOTS exists.
using LayerBits = unsigned;
LayerBits layerBits(const std::vector<Link>& links, int len);

// Reads the layer as the guide's binary string [b0 b1 ... b12] (b0 = dot 0)
// and returns the smallest value over all 13 rotations, so rotated copies of
// the same shape give the same result.
unsigned canonicalValue(LayerBits bits);

// The same thing as text, e.g. "0000000001001", matching the guide's dictionary.
std::string canonicalString(LayerBits bits);

// Position (0..631) of the layer's shape in the guide's sorted binary
// dictionary for n = 13. 0 is the empty layer, 631 is the full layer.
int necklaceIndex(LayerBits bits);
