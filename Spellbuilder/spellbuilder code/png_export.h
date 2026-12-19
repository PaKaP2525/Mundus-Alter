#pragma once
#include "pdf_export.h"
#include <string>
#include <vector>

// Exports the graph as a 1120x1120 PNG with a transparent background.
bool exportGraphPng(const std::string& path, const std::vector<Link>& links, unsigned classMark,
                    const std::vector<PdfIcon>& classIcons, bool blackAndWhite = false);
