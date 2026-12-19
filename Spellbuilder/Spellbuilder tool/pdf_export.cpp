#include "pdf_export.h"
#include "layout.h"
#include <cstdio>
#include <fstream>

namespace {

std::string num(float v, const char* format = "%.2f") {
    char buf[32];
    std::snprintf(buf, sizeof buf, format, v);
    for (char* p = buf; *p; ++p) if (*p == ',') *p = '.';   // always a decimal point
    return buf;
}

std::string colorOps(Rgb c, bool stroke) {
    return num(c.r / 255.0f, "%.3f") + " " + num(c.g / 255.0f, "%.3f") + " " + num(c.b / 255.0f, "%.3f") +
           (stroke ? " RG\n" : " rg\n");
}

// A single PDF page. Coordinates are in points with the origin at the top left, like the screen.
class PdfPage {
public:
    PdfPage(float width, float height) : w_(width), h_(height) {
        content_ = "1 J 1 j\n";   // round line ends
    }

    void line(float x1, float y1, float x2, float y2, float width, Rgb c) {
        content_ += colorOps(c, true) + num(width) + " w\n" + num(x1) + " " + num(h_ - y1) + " m " +
                    num(x2) + " " + num(h_ - y2) + " l S\n";
    }

    void disc(float cx, float cy, float r, Rgb c) {
        content_ += colorOps(c, false) + circlePath(cx, cy, r) + "f\n";
    }

    // Ring whose outer radius is r.
    void ring(float cx, float cy, float r, float thickness, Rgb c) {
        content_ += colorOps(c, true) + num(thickness) + " w\n" + circlePath(cx, cy, r - thickness / 2) + "S\n";
    }

    // The icon's mask painted in colour c, centred on (cx, cy) in a size x size square.
    void icon(const PdfIcon& icon, Rgb c, float cx, float cy, float size) {
        images_.push_back({&icon, c});
        content_ += "q " + num(size) + " 0 0 " + num(size) + " " + num(cx - size / 2) + " " +
                    num(h_ - cy - size / 2) + " cm /Im" + std::to_string(images_.size() - 1) + " Do Q\n";
    }

    bool save(const std::string& path) const {
        std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
        std::vector<size_t> offsets;   // offsets[i] = position of object i + 1
        auto obj = [&](const std::string& body) {
            offsets.push_back(out.size());
            out += std::to_string(offsets.size()) + " 0 obj\n" + body + "\nendobj\n";
        };
        auto stream = [](const std::string& dict, const std::string& data) {
            return "<< " + dict + " /Length " + std::to_string(data.size()) + " >>\nstream\n" + data +
                   "\nendstream";
        };

        std::string xobjects;
        for (size_t i = 0; i < images_.size(); ++i)
            xobjects += "/Im" + std::to_string(i) + " " + std::to_string(5 + 2 * i) + " 0 R ";

        obj("<< /Type /Catalog /Pages 2 0 R >>");
        obj("<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
        obj("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(w_) + " " + num(h_) +
            "] /Contents 4 0 R /Resources << /XObject << " + xobjects + ">> >> >>");
        obj(stream("", content_));

        for (size_t i = 0; i < images_.size(); ++i) {
            const PdfIcon& ic = *images_[i].icon;
            Rgb c = images_[i].color;
            char hex[16];
            std::snprintf(hex, sizeof hex, "%02X%02X%02X", c.r, c.g, c.b);
            std::string size = "/Width " + std::to_string(ic.width) + " /Height " + std::to_string(ic.height);
            // The picture is one flat colour (a one-entry palette); its shape comes from the mask.
            obj(stream("/Type /XObject /Subtype /Image " + size + " /ColorSpace [/Indexed /DeviceRGB 0 <" +
                           hex + ">] /BitsPerComponent 8 /Interpolate true /SMask " +
                           std::to_string(6 + 2 * i) + " 0 R",
                       std::string((size_t)ic.width * ic.height, '\0')));
            obj(stream("/Type /XObject /Subtype /Image " + size +
                           " /ColorSpace /DeviceGray /BitsPerComponent 8 /Interpolate true",
                       std::string(ic.alpha.begin(), ic.alpha.end())));
        }

        size_t xref = out.size();
        out += "xref\n0 " + std::to_string(offsets.size() + 1) + "\n0000000000 65535 f \n";
        for (size_t off : offsets) {
            char line[32];
            std::snprintf(line, sizeof line, "%010lu 00000 n \n", (unsigned long)off);
            out += line;
        }
        out += "trailer\n<< /Size " + std::to_string(offsets.size() + 1) + " /Root 1 0 R >>\nstartxref\n" +
               std::to_string(xref) + "\n%%EOF\n";

        std::ofstream file(path, std::ios::binary);
        if (!file) return false;
        file.write(out.data(), (std::streamsize)out.size());
        return (bool)file;
    }

private:
    struct PlacedIcon {
        const PdfIcon* icon;
        Rgb color;
    };

    // A circle as four Bezier curves, in PDF coordinates after flipping y.
    std::string circlePath(float cx, float cy, float r) const {
        float y = h_ - cy;
        float k = 0.5522847498f * r;
        auto p = [](float v) { return num(v); };
        return p(cx + r) + " " + p(y) + " m " +
               p(cx + r) + " " + p(y + k) + " " + p(cx + k) + " " + p(y + r) + " " + p(cx) + " " + p(y + r) + " c " +
               p(cx - k) + " " + p(y + r) + " " + p(cx - r) + " " + p(y + k) + " " + p(cx - r) + " " + p(y) + " c " +
               p(cx - r) + " " + p(y - k) + " " + p(cx - k) + " " + p(y - r) + " " + p(cx) + " " + p(y - r) + " c " +
               p(cx + k) + " " + p(y - r) + " " + p(cx + r) + " " + p(y - k) + " " + p(cx + r) + " " + p(y) + " c h\n";
    }

    float w_, h_;
    std::string content_;
    std::vector<PlacedIcon> images_;
};

}  // namespace

bool exportGraphPdf(const std::string& path, const std::vector<Link>& links, unsigned classMark,
                    const std::vector<PdfIcon>& classIcons, bool blackAndWhite) {
    const Rgb black{0, 0, 0};
    const Rgb dotColor = blackAndWhite ? black : DOT_RGB;
    const Rgb pipColor = blackAndWhite ? black : PIP_RGB;
    const float W = 560, H = 560;
    const float cx = W / 2, cy = H / 2, ring = 225, dotRadius = 13, linkWidth = 3.0f;
    PdfPage page(W, H);

    auto point = [&](int i, float& x, float& y) { dotPoint(i, cx, cy, ring, x, y); };

    // Links, coloured by length
    for (const Link& l : links) {
        float x1, y1, x2, y2;
        point(l.a, x1, y1);
        point(l.b, x2, y2);
        page.line(x1, y1, x2, y2, linkWidth, blackAndWhite ? black : lengthRgb(linkLength(l.a, l.b)));
    }

    // Class symbol in the middle: the icons of the pips that are on, side by side
    std::vector<int> on;
    for (size_t p = 0; p < classIcons.size(); ++p)
        if ((classMark >> p) & 1u) on.push_back((int)p);
    const float pipRadius = 24, pipSpacing = 56;
    for (size_t k = 0; k < on.size(); ++k) {
        float x = cx + ((float)k - (on.size() - 1) / 2.0f) * pipSpacing;
        page.disc(x, cy, pipRadius, pipColor);
        const PdfIcon& icon = classIcons[on[k]];
        if (icon.width > 0 && !icon.alpha.empty()) page.icon(icon, {255, 255, 255}, x, cy, pipRadius * 1.7f);
    }

    // Dots (the hollow one is a ring, drawn over the links like in the window)
    for (int i = 0; i < NUM_DOTS; ++i) {
        float x, y;
        point(i, x, y);
        if (i == HOLLOW_DOT) {
            page.disc(x, y, dotRadius, {255, 255, 255});
            page.ring(x, y, dotRadius, 3.0f, dotColor);
        } else {
            page.disc(x, y, dotRadius, dotColor);
        }
    }

    return page.save(path);
}
