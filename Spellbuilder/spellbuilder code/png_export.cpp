#include "png_export.h"
#include "layout.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr int OUTPUT_SCALE = 2;
constexpr int PAGE_SIZE = 560;
constexpr int IMAGE_SIZE = PAGE_SIZE * OUTPUT_SCALE;

void drawIconMask(Image& image, const PdfIcon& icon, float cx, float cy, float size, Color tint) {
    if (icon.width <= 0 || icon.height <= 0 ||
        icon.alpha.size() != (size_t)icon.width * (size_t)icon.height) return;

    const int destSize = (int)std::lround(size);
    const int left = (int)std::lround(cx - destSize / 2.0f);
    const int top = (int)std::lround(cy - destSize / 2.0f);
    Color* pixels = (Color*)image.data;

    for (int y = 0; y < destSize; ++y) {
        int destY = top + y;
        if (destY < 0 || destY >= image.height) continue;
        float srcY = (y + 0.5f) * icon.height / destSize - 0.5f;
        srcY = std::clamp(srcY, 0.0f, (float)icon.height - 1.0f);
        int y0 = (int)srcY;
        int y1 = std::min(y0 + 1, icon.height - 1);
        float fy = srcY - y0;

        for (int x = 0; x < destSize; ++x) {
            int destX = left + x;
            if (destX < 0 || destX >= image.width) continue;
            float srcX = (x + 0.5f) * icon.width / destSize - 0.5f;
            srcX = std::clamp(srcX, 0.0f, (float)icon.width - 1.0f);
            int x0 = (int)srcX;
            int x1 = std::min(x0 + 1, icon.width - 1);
            float fx = srcX - x0;

            float a00 = icon.alpha[(size_t)y0 * icon.width + x0];
            float a10 = icon.alpha[(size_t)y0 * icon.width + x1];
            float a01 = icon.alpha[(size_t)y1 * icon.width + x0];
            float a11 = icon.alpha[(size_t)y1 * icon.width + x1];
            float alpha = ((a00 * (1.0f - fx) + a10 * fx) * (1.0f - fy) +
                           (a01 * (1.0f - fx) + a11 * fx) * fy) / 255.0f;

            Color& pixel = pixels[(size_t)destY * image.width + destX];
            float destAlpha = pixel.a / 255.0f;
            float outAlpha = alpha + destAlpha * (1.0f - alpha);
            if (outAlpha > 0.0f) {
                pixel.r = (unsigned char)std::lround(
                    (tint.r * alpha + pixel.r * destAlpha * (1.0f - alpha)) / outAlpha);
                pixel.g = (unsigned char)std::lround(
                    (tint.g * alpha + pixel.g * destAlpha * (1.0f - alpha)) / outAlpha);
                pixel.b = (unsigned char)std::lround(
                    (tint.b * alpha + pixel.b * destAlpha * (1.0f - alpha)) / outAlpha);
            }
            pixel.a = (unsigned char)std::lround(outAlpha * 255.0f);
        }
    }
}

}  // namespace

bool exportGraphPng(const std::string& path, const std::vector<Link>& links, unsigned classMark,
                    const std::vector<PdfIcon>& classIcons, bool blackAndWhite) {
    const Color black{0, 0, 0, 255};
    const Color dotColor = blackAndWhite ? black : Color{DOT_RGB.r, DOT_RGB.g, DOT_RGB.b, 255};
    const Color pipColor = blackAndWhite ? black : Color{PIP_RGB.r, PIP_RGB.g, PIP_RGB.b, 255};
    Image image = GenImageColor(IMAGE_SIZE, IMAGE_SIZE, {0, 0, 0, 0});
    if (!IsImageValid(image)) return false;
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

    const float cx = PAGE_SIZE / 2.0f;
    const float cy = PAGE_SIZE / 2.0f;
    const float ringRadius = 225.0f;
    for (const Link& link : links) {
        float x1, y1, x2, y2;
        dotPoint(link.a, cx, cy, ringRadius, x1, y1);
        dotPoint(link.b, cx, cy, ringRadius, x2, y2);
        Rgb rgb = blackAndWhite ? Rgb{0, 0, 0} : lengthRgb(linkLength(link.a, link.b));
        ImageDrawLineEx(&image, {x1 * OUTPUT_SCALE, y1 * OUTPUT_SCALE},
                        {x2 * OUTPUT_SCALE, y2 * OUTPUT_SCALE}, 3 * OUTPUT_SCALE,
                        {rgb.r, rgb.g, rgb.b, 255});
    }

    const float pipRadius = 24.0f;
    const float pipSpacing = 56.0f;
    std::vector<int> enabledPips;
    for (size_t p = 0; p < classIcons.size(); ++p) {
        if ((classMark >> p) & 1u) enabledPips.push_back((int)p);
    }
    for (size_t k = 0; k < enabledPips.size(); ++k) {
        float pipX = cx + ((float)k - (enabledPips.size() - 1) / 2.0f) * pipSpacing;
        ImageDrawCircle(&image, (int)std::lround(pipX * OUTPUT_SCALE),
                        (int)std::lround(cy * OUTPUT_SCALE), (int)(pipRadius * OUTPUT_SCALE), pipColor);
        drawIconMask(image, classIcons[enabledPips[k]], pipX * OUTPUT_SCALE, cy * OUTPUT_SCALE,
                     pipRadius * 1.7f * OUTPUT_SCALE, WHITE);
    }

    const int dotRadius = 13 * OUTPUT_SCALE;
    for (int i = 0; i < NUM_DOTS; ++i) {
        float x, y;
        dotPoint(i, cx, cy, ringRadius, x, y);
        int px = (int)std::lround(x * OUTPUT_SCALE);
        int py = (int)std::lround(y * OUTPUT_SCALE);
        if (i == HOLLOW_DOT) {
            ImageDrawCircle(&image, px, py, dotRadius, dotColor);
            ImageDrawCircle(&image, px, py, dotRadius - 3 * OUTPUT_SCALE, {0, 0, 0, 0});
        } else {
            ImageDrawCircle(&image, px, py, dotRadius, dotColor);
        }
    }

    bool saved = ExportImage(image, path.c_str());
    UnloadImage(image);
    return saved;
}
