#pragma once
// Geometry and colours shared by the window and the PDF export. No raylib in here.
#include "graph.h"
#include <cmath>

constexpr int START_OFFSET = (NUM_DOTS + 3) / 2;   // makes dot 0 the second-highest dot on the right
constexpr int HOLLOW_DOT   = 0;
constexpr float PI_F       = 3.14159265358979323846f;

struct Rgb {
    unsigned char r, g, b;
};

// Colour of the links of each length (attribute): level, school, damage, area, range, duration.
inline Rgb lengthRgb(int len) {
    static const Rgb colors[] = {{0, 0, 0},      {230, 41, 55}, {255, 161, 0}, {0, 117, 44},
                                 {0, 121, 241}, {200, 122, 255}, {127, 106, 79}};
    return colors[len];
}

constexpr Rgb DOT_RGB{190, 33, 55};   // dots
constexpr Rgb PIP_RGB{0, 82, 172};    // class symbol

// Position of dot i on a circle of the given centre and radius (y grows downwards).
// Dots are numbered clockwise on screen.
inline void dotPoint(int i, float cx, float cy, float radius, float& x, float& y) {
    float angle = (2.0f * PI_F * (i + START_OFFSET)) / NUM_DOTS + PI_F / 2.0f;
    x = cx + radius * std::cos(angle);
    y = cy + radius * std::sin(angle);
}
