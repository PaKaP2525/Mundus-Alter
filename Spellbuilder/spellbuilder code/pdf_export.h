#pragma once
// Saving the graph as a PDF (vector drawing, no text). No raylib and no library needed:
// the file is written by hand.
#include "graph.h"
#include <string>
#include <vector>

// An icon as a mask: 8-bit transparency, painted in one colour.
struct PdfIcon {
    int width = 0, height = 0;
    std::vector<unsigned char> alpha;   // width * height values, row by row from the top
};

// Writes the graph as a one-page PDF: the links (coloured by length), the dots and,
// if any class pip is on in classMark, the class symbol in the middle. No text.
// classIcons[p] is the icon of class pip p (it may be empty).
// With blackAndWhite, everything is drawn in black (no colour at all): links, dots and the
// class symbol (white icons on black discs), so it prints well on any printer.
// Returns false if the file could not be written.
bool exportGraphPdf(const std::string& path, const std::vector<Link>& links, unsigned classMark,
                    const std::vector<PdfIcon>& classIcons, bool blackAndWhite = false);
