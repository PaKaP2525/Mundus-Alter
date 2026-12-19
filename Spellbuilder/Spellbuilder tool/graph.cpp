#include "graph.h"
#include <algorithm>
#include <array>
#include <cstdlib>

int linkLength(int a, int b) {
    int d = std::abs(a - b);
    return std::min(d, NUM_DOTS - d);
}

bool linkExists(const std::vector<Link>& links, int a, int b) {
    for (const Link& l : links) {
        if ((l.a == a && l.b == b) || (l.a == b && l.b == a)) return true;
    }
    return false;
}

std::vector<Link> layer(const std::vector<Link>& links, int len) {
    std::vector<Link> out;
    for (const Link& l : links) {
        if (linkLength(l.a, l.b) == len) out.push_back(l);
    }
    return out;
}

LayerBits layerBits(const std::vector<Link>& links, int len) {
    LayerBits bits = 0;
    for (const Link& l : links) {
        if (linkLength(l.a, l.b) != len) continue;
        int start = ((l.a + len) % NUM_DOTS == l.b) ? l.a : l.b;
        bits |= 1u << start;
    }
    return bits;
}

// ---------- Encoding ----------

static const unsigned MASK = (1u << NUM_DOTS) - 1;

// Reading value: the string [b0 b1 ... b10] as a number with b0 as the most
// significant bit, so values sort like the guide's dictionary.
static unsigned toReading(LayerBits bits) {
    unsigned v = 0;
    for (int i = 0; i < NUM_DOTS; ++i) {
        v |= ((bits >> i) & 1u) << (NUM_DOTS - 1 - i);
    }
    return v;
}

static unsigned rotateLeft(unsigned v) {
    return ((v << 1) & MASK) | (v >> (NUM_DOTS - 1));
}

static unsigned minRotation(unsigned v) {
    unsigned best = v;
    for (int i = 1; i < NUM_DOTS; ++i) {
        v = rotateLeft(v);
        best = std::min(best, v);
    }
    return best;
}

unsigned canonicalValue(LayerBits bits) {
    return minRotation(toReading(bits));
}

std::string canonicalString(LayerBits bits) {
    unsigned v = canonicalValue(bits);
    std::string s;
    for (int i = NUM_DOTS - 1; i >= 0; --i) s += ((v >> i) & 1u) ? '1' : '0';
    return s;
}

// rank[v] = position of v in the sorted list of canonical values, or -1 if v
// is not canonical. Built once on first use.
static const std::array<int, 1u << NUM_DOTS>& rankTable() {
    static const std::array<int, 1u << NUM_DOTS> table = [] {
        std::array<int, 1u << NUM_DOTS> t;
        t.fill(-1);
        int next = 0;
        for (unsigned v = 0; v <= MASK; ++v) {
            if (minRotation(v) == v) t[v] = next++;
        }
        return t;
    }();
    return table;
}

int necklaceIndex(LayerBits bits) {
    return rankTable()[canonicalValue(bits)];
}
