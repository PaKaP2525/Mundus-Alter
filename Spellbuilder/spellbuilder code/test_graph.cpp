// Window-free checks of the encoding, the keys and the spell lookup.
// Build through the VS Code test task (raylib required).
#include "spells.h"
#include "pdf_export.h"
#include "png_export.h"
#include "layout.h"
#include "raylib.h"
#include <fstream>
#include <iterator>
#include <algorithm>
#include <cstdio>
#include <cmath>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAILED: %s (line %d)\n", #cond, __LINE__); ++failures; } } while (0)

static bool imageContainsColor(const Image& image, Color color) {
    const Color* pixels = (const Color*)image.data;
    for (size_t i = 0; i < (size_t)image.width * image.height; ++i) {
        if (pixels[i].r == color.r && pixels[i].g == color.g && pixels[i].b == color.b) return true;
    }
    return false;
}

static bool imageIsGrayscale(const Image& image) {
    const Color* pixels = (const Color*)image.data;
    for (size_t i = 0; i < (size_t)image.width * image.height; ++i) {
        if (pixels[i].r != pixels[i].g || pixels[i].g != pixels[i].b) return false;
    }
    return true;
}

static LayerBits fromString(const char* s) {
    LayerBits b = 0;
    for (int i = 0; i < NUM_DOTS; ++i) if (s[i] == '1') b |= 1u << i;
    return b;
}

// Links drawn for the bit pattern of one feature (link i -> i + len), rotated by r dots.
static void addPattern(std::vector<Link>& links, const char* pattern, int len, int r = 0) {
    for (int i = 0; i < NUM_DOTS; ++i)
        if (pattern[i] == '1') links.push_back({(i + r) % NUM_DOTS, (i + len + r) % NUM_DOTS});
}

// The drawing of a whole spell: one pattern per attribute.
static std::vector<Link> drawSpell(const KnownSpell& k, int r = 0) {
    std::vector<Link> links;
    addPattern(links, featurePattern(1, k.level),      1, r);
    addPattern(links, featurePattern(2, k.school),     2, r);
    addPattern(links, featurePattern(3, k.damageType), 3, r);
    addPattern(links, featurePattern(4, k.area),       4, r);
    addPattern(links, featurePattern(5, k.range),      5, r);
    addPattern(links, featurePattern(6, k.duration),   6, r);
    return links;
}

static int featureOf(const Spell& s, int len) {
    switch (len) {
        case 1: return s.level;
        case 2: return s.school;
        case 3: return s.damageType;
        case 4: return s.area;
        case 5: return s.range;
        default: return s.duration;
    }
}

int main() {
    // ---- Geometry: 13 dots, links of length 1..6 ----
    CHECK(NUM_DOTS == 13 && MAX_LEN == 6 && NUM_NECKLACES == 632);
    CHECK(linkLength(12, 0) == 1);
    CHECK(linkLength(0, 2) == 2);
    CHECK(linkLength(0, 6) == 6);
    CHECK(linkLength(0, 7) == 6);

    // Dictionary size and first entries (guide, n = 13)
    CHECK(necklaceIndex(0) == 0);
    CHECK(necklaceIndex((1u << NUM_DOTS) - 1) == NUM_NECKLACES - 1);
    CHECK(necklaceIndex(fromString("0000000000001")) == 1);
    CHECK(necklaceIndex(fromString("0000000000011")) == 2);
    CHECK(necklaceIndex(fromString("0000000001001")) == 5);

    // Rotation invariance
    LayerBits base = fromString("0000000001011");
    for (int r = 0; r < NUM_DOTS; ++r) {
        LayerBits rot = 0;
        for (int i = 0; i < NUM_DOTS; ++i)
            if ((base >> i) & 1u) rot |= 1u << ((i + r) % NUM_DOTS);
        CHECK(necklaceIndex(rot) == necklaceIndex(base));
    }

    // ---- Keys ----
    CHECK(featureCount(1) == 10);   // levels 0-9
    CHECK(featureCount(2) == 9);    // blank + 8 schools
    CHECK(featureCount(3) == 14);   // none + 13 damage types
    CHECK(featureCount(4) == 36);   // none + 35 areas
    CHECK(featureCount(5) == 18);   // blank + 17 ranges
    CHECK(featureCount(6) == 19);   // instantaneous + 18 durations

    // Every feature of every attribute, drawn at every rotation, decodes back to itself
    for (int len = 1; len <= MAX_LEN; ++len) {
        for (int f = 0; f < featureCount(len); ++f) {
            for (int r = 0; r < NUM_DOTS; ++r) {
                std::vector<Link> links;
                addPattern(links, featurePattern(len, f), len, r);
                int got = featureOf(decodeSpell(links), len);
                if (got != f) {
                    printf("round trip failed: length %d feature %d (%s) rotation %d -> %d\n",
                           len, f, featureName(len, f).c_str(), r, got);
                    ++failures;
                }
            }
        }
    }

    // An empty drawing: blank/none everywhere, instantaneous, but a level is required
    Spell empty = decodeSpell({});
    CHECK(empty.level == -1);
    CHECK(featureName(2, empty.school) == "Blank");
    CHECK(featureName(3, empty.damageType) == "None");
    CHECK(featureName(4, empty.area) == "None");
    CHECK(featureName(5, empty.range) == "Blank");
    CHECK(featureName(6, empty.duration) == "Instantaneous");

    // ---- Spell database ----
    CHECK(NUM_RAW_SPELLS == 319);
    CHECK((int)spellDatabase().size() == 319);

    for (const KnownSpell& k : spellDatabase()) {
        if (k.level < 0 || k.school < 0 || k.damageType < 0 || k.area < 0 || k.range < 0 ||
            k.duration < 0 || k.classes == 0) {
            printf("unresolved component in spell: %s\n", k.name.c_str());
            ++failures;
        }
    }

    // Draw every spell with its class symbol (two rotations), decode, and find it:
    // the result must be exactly that spell.
    int uniqueByComponents = 0, needSymbol = 0;
    for (const KnownSpell& k : spellDatabase()) {
        for (int r : {0, 5}) {
            Spell s = decodeSpell(drawSpell(k, r));
            s.classMark = k.mark;
            std::vector<const KnownSpell*> found = findSpells(s);
            if (found.size() != 1 || found[0] != &k) {
                printf("not identified uniquely: %s (rotation %d, %zu results)\n",
                       k.name.c_str(), r, found.size());
                ++failures;
            }
            if (r == 0) { if (candidateSpells(s).size() == 1) ++uniqueByComponents; else ++needSymbol; }
        }
    }
    printf("%d spells are unique by their six components, %d need the class symbol\n",
           uniqueByComponents, needSymbol);
    CHECK(uniqueByComponents == 297 && needSymbol == 22);

    // A wrong class symbol identifies nothing, but the candidates are still listed
    {
        int tested = 0;
        for (const KnownSpell& k : spellDatabase()) {
            Spell s = decodeSpell(drawSpell(k));
            std::vector<const KnownSpell*> cands = candidateSpells(s);
            if (cands.size() < 2) continue;
            unsigned wrong = 0;
            for (; wrong < (1u << NUM_MARK_PIPS); ++wrong) {
                bool used = false;
                for (auto* c : cands) if (c->mark == wrong) used = true;
                if (!used) break;
            }
            if (wrong == (1u << NUM_MARK_PIPS)) continue;   // every symbol is used by a candidate
            s.classMark = wrong;
            CHECK(findSpells(s).empty());
            ++tested;
        }
        CHECK(tested > 0);
    }

    // Fireball is unique by components; Bane, Bless and Hideous Laughter share them
    {
        std::vector<Link> links;
        addPattern(links, featurePattern(1, featureByName(1, "3")), 1);
        addPattern(links, featurePattern(2, featureByName(2, "Evocation")), 2);
        addPattern(links, featurePattern(3, featureByName(3, "Fire")), 3);
        addPattern(links, featurePattern(4, featureByName(4, "Sphere (20)")), 4);
        addPattern(links, featurePattern(5, featureByName(5, "150 Feet")), 5);
        // duration: instantaneous = nothing drawn
        std::vector<const KnownSpell*> found = findSpells(decodeSpell(links));
        CHECK(found.size() == 1 && found[0]->name == "Fireball");
    }
    {
        auto lookup = [](const char* name) -> const KnownSpell* {
            for (const KnownSpell& k : spellDatabase()) if (k.name == name) return &k;
            return nullptr;
        };
        const KnownSpell* bane = lookup("Bane");
        const KnownSpell* bless = lookup("Bless");
        CHECK(bane && bless);
        std::vector<const KnownSpell*> cands = candidateSpells(decodeSpell(drawSpell(*bane)));
        CHECK(cands.size() >= 2);
        CHECK(std::find(cands.begin(), cands.end(), bless) != cands.end());
        CHECK(bane->mark != bless->mark);
    }

    // Nothing drawn: no candidate. Close spells: needs at least minScore equal components.
    CHECK(candidateSpells(decodeSpell({})).empty());
    {
        const KnownSpell* acid = nullptr;
        for (const KnownSpell& k : spellDatabase()) if (k.name == "Acid Arrow") acid = &k;
        CHECK(acid != nullptr);
        KnownSpell wrongRange = *acid;
        wrongRange.range = featureByName(5, "Touch") == acid->range ? featureByName(5, "Self")
                                                                    : featureByName(5, "Touch");
        Spell s = decodeSpell(drawSpell(wrongRange));
        CHECK(candidateSpells(s).empty());
        std::vector<SpellMatch> close = closestSpells(s, 5, 3);
        CHECK(!close.empty() && close[0].score == 5);
    }

    // ---- Drawing a spell by itself (what clicking a search result does) ----
    for (const KnownSpell& k : spellDatabase()) {
        Spell s = decodeSpell(spellLinks(k));
        std::vector<const KnownSpell*> cands = candidateSpells(s);
        CHECK(std::find(cands.begin(), cands.end(), &k) != cands.end());
        s.classMark = k.mark;
        std::vector<const KnownSpell*> found = findSpells(s);
        if (found.size() != 1 || found[0] != &k) {
            printf("spellLinks does not give back %s\n", k.name.c_str());
            ++failures;
        }
    }

    // ---- Search by name ----
    {
        auto names = [](const std::vector<const KnownSpell*>& v) {
            std::vector<std::string> out;
            for (auto* k : v) out.push_back(k->name);
            return out;
        };
        std::vector<std::string> r = names(searchSpells("fireball", 8));
        CHECK(!r.empty() && r[0] == "Fireball");
        r = names(searchSpells("  ACID arrow ", 8));
        CHECK(r.size() == 1 && r[0] == "Acid Arrow");           // case and spaces do not matter
        r = names(searchSpells("arrow", 8));
        CHECK(std::find(r.begin(), r.end(), "Acid Arrow") != r.end());   // finds words inside a name
        r = names(searchSpells("fire", 50));
        CHECK(r.size() >= 3);
        CHECK(r[0].compare(0, 4, "Fire") == 0);                  // names starting with it come first
        CHECK(searchSpells("fire", 2).size() == 2);              // limited to maxResults
        CHECK(searchSpells("zzzz", 8).empty());
        CHECK(searchSpells("", 8).empty());
        CHECK(searchSpells("   ", 8).empty());
        r = names(searchSpells("of fi", 20));                    // every word must be in the name
        for (auto& n : r) CHECK(n.find("Of") != std::string::npos);
    }

    // ---- PDF export ----
    {
        std::vector<PdfIcon> icons(NUM_MARK_PIPS);
        for (auto& ic : icons) {
            ic.width = ic.height = 16;
            ic.alpha.assign(16 * 16, 255);
        }
        const KnownSpell* any = &spellDatabase()[0];
        const char* path = "test_export_tmp.pdf";
        CHECK(exportGraphPdf(path, spellLinks(*any), 0b0101, icons));
        std::ifstream f(path, std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        CHECK(data.compare(0, 5, "%PDF-") == 0);
        CHECK(data.size() > 500 && data.find("%%EOF") != std::string::npos);
        CHECK(data.find("/Subtype /Image") != std::string::npos);    // the class symbol is in it
        // an empty path cannot be written
        CHECK(!exportGraphPdf("/nonexistent_folder_xyz/x.pdf", spellLinks(*any), 0, icons));
        std::remove(path);

        // Black and white: every colour used in the file is a grey (r == g == b)...
        auto onlyGreys = [](const std::string& pdf) {
            size_t pos = 0;
            while (pos < pdf.size()) {
                size_t end = pdf.find('\n', pos);
                if (end == std::string::npos) end = pdf.size();
                std::string line = pdf.substr(pos, end - pos);
                pos = end + 1;
                bool stroke = line.size() > 3 && line.compare(line.size() - 3, 3, " RG") == 0;
                bool fill = line.size() > 3 && line.compare(line.size() - 3, 3, " rg") == 0;
                if (!stroke && !fill) continue;
                float r, g, b;
                if (std::sscanf(line.c_str(), "%f %f %f", &r, &g, &b) != 3) return false;
                if (r != g || g != b) return false;
            }
            return true;
        };
        auto readFile = [](const char* p) {
            std::ifstream in(p, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        };
        const char* bwPath = "test_export_bw_tmp.pdf";
        CHECK(exportGraphPdf(bwPath, spellLinks(*any), 0b0101, icons, true));
        std::string bw = readFile(bwPath);
        CHECK(bw.compare(0, 5, "%PDF-") == 0 && bw.find("%%EOF") != std::string::npos);
        CHECK(onlyGreys(bw));
        CHECK(bw.find("/Subtype /Image") != std::string::npos);      // the class symbol is still there
        std::remove(bwPath);
        // ... while the normal export does use colours (so the check above means something)
        CHECK(exportGraphPdf(path, spellLinks(*any), 0b0101, icons, false));
        CHECK(!onlyGreys(readFile(path)));
        std::remove(path);
    }

    // ---- PNG export ----
    {
        const std::vector<Link> links{{0, 1}};
        const std::vector<PdfIcon> noIcons;
        const char* colorPath = "test_export_tmp.png";
        CHECK(exportGraphPng(colorPath, links, 0, noIcons));
        Image colorImage = LoadImage(colorPath);
        CHECK(IsImageValid(colorImage));
        if (IsImageValid(colorImage)) {
            ImageFormat(&colorImage, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            CHECK(colorImage.width == 1120 && colorImage.height == 1120);
            CHECK(imageContainsColor(colorImage, {230, 41, 55, 255}));
            const Color* pixels = (const Color*)colorImage.data;
            CHECK(pixels[0].a == 0);
            float hollowX, hollowY;
            dotPoint(HOLLOW_DOT, 280.0f, 280.0f, 225.0f, hollowX, hollowY);
            size_t hollowPixel = (size_t)std::lround(hollowY * 2) * colorImage.width +
                                 (size_t)std::lround(hollowX * 2);
            CHECK(pixels[hollowPixel].a == 0);
            UnloadImage(colorImage);
        }
        std::remove(colorPath);

        std::vector<PdfIcon> iconMasks(NUM_MARK_PIPS);
        for (auto& icon : iconMasks) {
            icon.width = icon.height = 16;
            icon.alpha.assign(16 * 16, 255);
        }
        const char* classPath = "test_export_class_tmp.png";
        CHECK(exportGraphPng(classPath, links, 1u << (NUM_MARK_PIPS - 1), iconMasks));
        Image classImage = LoadImage(classPath);
        CHECK(IsImageValid(classImage));
        if (IsImageValid(classImage)) {
            ImageFormat(&classImage, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            const Color* pixels = (const Color*)classImage.data;
            const Color pipEdge = pixels[(size_t)560 * classImage.width + 516];
            CHECK(pipEdge.r == PIP_RGB.r && pipEdge.g == PIP_RGB.g && pipEdge.b == PIP_RGB.b);
            UnloadImage(classImage);
        }
        std::remove(classPath);

        const char* bwPath = "test_export_bw_tmp.png";
        CHECK(exportGraphPng(bwPath, links, 0, noIcons, true));
        Image bwImage = LoadImage(bwPath);
        CHECK(IsImageValid(bwImage));
        if (IsImageValid(bwImage)) {
            ImageFormat(&bwImage, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            CHECK(imageIsGrayscale(bwImage));
            UnloadImage(bwImage);
        }
        std::remove(bwPath);
    }

    printf(failures ? "%d check(s) failed\n" : "All checks passed\n", failures);
    return failures ? 1 : 0;
}
