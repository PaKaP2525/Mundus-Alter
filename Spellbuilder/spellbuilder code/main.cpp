// Spell graph editor (raylib)
// Build with run_spellbuilder.bat.
//
// Controls:
//   Search box (top left)          -> type a spell name, click a result (or Enter) to draw it
//   Drag from one dot to another   -> create a link
//   Right-click a link             -> delete it
//   Click a class icon (centre)    -> switch it on/off (class symbol, tie-breaker)
//   Save button                    -> save the graph in the selected format
//   Format selector                -> choose PDF or transparent PNG output
//   Color selector                 -> choose color or black-and-white output
//   Clear button                   -> clear the graph
//   Sun/moon button                -> toggle dark mode

#include "raylib.h"
#include "spells.h"
#include "icons.h"
#include "layout.h"
#include "pdf_export.h"
#include "png_export.h"
#include "wish_app_icon_data.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static const float DOT_RADIUS  = 14.0f;
static const float PIP_RADIUS  = 21.0f;
static const float PIP_SPACING = 52.0f;
static const float ROW_H       = 24.0f;   // height of a search result
static const int   MAX_RESULTS = 8;

// ---------- Font ----------

static Font gFont;

struct UiPalette {
    Color background;
    Color text;
    Color secondaryText;
    Color mutedText;
    Color surface;
    Color surfaceHover;
    Color selection;
    Color border;
    Color inputBackground;
    Color inputText;
    Color accent;
    Color activePip;
    Color activePipIcon;
    Color graphNeutral;
    Color deleteHighlight;
    Color success;
    Color error;
};

static const UiPalette LIGHT_PALETTE{
    RAYWHITE, BLACK, {64, 64, 64, 255}, {88, 88, 88, 255},
    {226, 231, 239, 255}, {205, 218, 238, 255}, {214, 228, 248, 255}, {100, 100, 100, 255},
    WHITE, BLACK, DARKBLUE, DARKBLUE, RAYWHITE, {92, 92, 92, 255}, BLACK, DARKGREEN, RED
};

static const UiPalette DARK_PALETTE{
    {18, 19, 24, 255}, {238, 240, 245, 255}, {190, 196, 207, 255}, {145, 154, 169, 255},
    {34, 36, 44, 255}, {49, 56, 70, 255}, {44, 61, 91, 255}, {82, 90, 106, 255},
    {27, 29, 35, 255}, {238, 240, 245, 255}, {137, 183, 255, 255}, {34, 79, 135, 255},
    {246, 248, 252, 255}, {130, 139, 154, 255}, {246, 248, 252, 255}, {111, 211, 147, 255},
    {255, 132, 132, 255}
};

const UiPalette& paletteFor(bool darkMode) {
    return darkMode ? DARK_PALETTE : LIGHT_PALETTE;
}

// Tries a few common system fonts, falls back to raylib's built-in one.
// To use your own font, put its path first in this list.
Font loadUiFont() {
    const char* candidates[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/consola.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
    };
    for (const char* path : candidates) {
        if (FileExists(path)) {
            Font f = LoadFontEx(path, 48, nullptr, 0);   // 48 px source, scales down smoothly
            SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
            return f;
        }
    }
    return GetFontDefault();
}

// Drop-in replacement for DrawText that uses the loaded font.
void Text(const char* text, int x, int y, int size, Color color) {
    DrawTextEx(gFont, text, {(float)x, (float)y}, (float)size, 1.0f, color);
}

// Text centred horizontally on cx.
void TextCentered(const std::string& text, int cx, int y, int size, Color color) {
    Vector2 w = MeasureTextEx(gFont, text.c_str(), (float)size, 1.0f);
    Text(text.c_str(), cx - (int)(w.x / 2), y, size, color);
}

// ---------- Class icons ----------

static std::array<Texture2D, NUM_MARK_PIPS> gPipIcon;
static std::array<bool, NUM_MARK_PIPS> gHasPipIcon{};
static std::vector<PdfIcon> gPdfIcons(NUM_MARK_PIPS);   // the same icons, as masks for the PDF

// Loads the embedded icon of every class that has a pip (needs the window to exist).
void loadPipIcons() {
    for (int p = 0; p < NUM_MARK_PIPS; ++p) {
        const IconData* icon = iconForClass(CLASS_NAMES[MARK_CLASS[p]]);
        gHasPipIcon[p] = (icon != nullptr);
        if (!icon) continue;
        Image img = LoadImageFromMemory(".png", icon->data, icon->size);
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

        // keep the transparency of the icon for the PDF export
        const unsigned char* px = (const unsigned char*)img.data;
        gPdfIcons[p].width = img.width;
        gPdfIcons[p].height = img.height;
        gPdfIcons[p].alpha.resize((size_t)img.width * img.height);
        for (size_t i = 0; i < gPdfIcons[p].alpha.size(); ++i) gPdfIcons[p].alpha[i] = px[4 * i + 3];

        gPipIcon[p] = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(gPipIcon[p], TEXTURE_FILTER_BILINEAR);
    }
}

void unloadPipIcons() {
    for (int p = 0; p < NUM_MARK_PIPS; ++p) {
        if (gHasPipIcon[p]) UnloadTexture(gPipIcon[p]);
    }
}

// Class icon of pip p, centred on pos and tinted (two letters if the class has no icon).
void drawPipIcon(int p, Vector2 pos, float size, Color tint) {
    if (!gHasPipIcon[p]) {
        TextCentered(pipLabel(p), (int)pos.x, (int)(pos.y - size / 3), (int)(size * 0.5f), tint);
        return;
    }
    const Texture2D& t = gPipIcon[p];
    DrawTexturePro(t, {0, 0, (float)t.width, (float)t.height},
                   {pos.x - size / 2, pos.y - size / 2, size, size}, {0, 0}, 0.0f, tint);
}

const int MARK_GAP = 3;

// Width taken by drawMark() for this class symbol.
int markWidth(unsigned mark, int size) {
    int n = 0;
    for (int p = 0; p < NUM_MARK_PIPS; ++p) if ((mark >> p) & 1u) ++n;
    if (n == 0) return (int)MeasureTextEx(gFont, "no symbol", size * 0.8f, 1.0f).x;
    return n * (size + MARK_GAP) - MARK_GAP;
}

// Icons of the pips that are on in `mark`, left to right from (x, y); "no symbol" if none.
void drawMark(unsigned mark, int x, int y, int size, Color tint) {
    int offset = 0;
    for (int p = 0; p < NUM_MARK_PIPS; ++p) {
        if (!((mark >> p) & 1u)) continue;
        drawPipIcon(p, {x + offset + size / 2.0f, y + size / 2.0f}, (float)size, tint);
        offset += size + MARK_GAP;
    }
    if (offset == 0) Text("no symbol", x, y + 2, (int)(size * 0.8f), tint);
}

// A line of text followed by the class symbol, centred together on cx.
void TextAndMarkCentered(const std::string& text, unsigned mark, int cx, int y, int size, Color color,
                         Color markTint) {
    int textW = (int)MeasureTextEx(gFont, text.c_str(), (float)size, 1.0f).x;
    const int gap = 10;
    int total = textW + gap + markWidth(mark, size + 2);
    int x0 = cx - total / 2;
    Text(text.c_str(), x0, y, size, color);
    drawMark(mark, x0 + textW + gap, y - 1, size + 2, markTint);
}

// ---------- Layout / drawing helpers ----------

// Same layout for the main circle and the mini graphs (shared with the PDF export).
Vector2 dotPosition(int i, Vector2 center, float radius) {
    float x, y;
    dotPoint(i, center.x, center.y, radius, x, y);
    return {x, y};
}

// What each link length (layer) stands for.
const char* attributeName(int len) {
    static const char* names[] = {"", "Level", "School", "Damage", "Area", "Range", "Duration"};
    return names[len];
}

Color lengthColor(int len, bool darkMode = false) {
    Rgb c = lengthRgb(len);
    Color color{c.r, c.g, c.b, 255};
    if (darkMode) {
        constexpr float lift = 0.32f;
        color.r = (unsigned char)(color.r + (255 - color.r) * lift);
        color.g = (unsigned char)(color.g + (255 - color.g) * lift);
        color.b = (unsigned char)(color.b + (255 - color.b) * lift);
    }
    return color;
}

void setSpellbuilderIcon() {
    Image icon = LoadImageFromMemory(".png", WISH_APP_ICON_PNG, (int)sizeof(WISH_APP_ICON_PNG));
    if (!IsImageValid(icon)) {
        TraceLog(LOG_ERROR, "Failed to load embedded Wish_app_icon");
        return;
    }
    ImageResize(&icon, 64, 64);
    SetWindowIcon(icon);
    UnloadImage(icon);
}

// Position of class pip p (a row of pips in the middle of the circle).
Vector2 pipPosition(int p, Vector2 center) {
    return {center.x + (p - (NUM_MARK_PIPS - 1) / 2.0f) * PIP_SPACING, center.y};
}

// ---------- Mouse picking ----------

// Index of the dot under point p, or -1.
int dotAt(const std::vector<Vector2>& dots, Vector2 p) {
    for (int i = 0; i < (int)dots.size(); ++i) {
        if (CheckCollisionPointCircle(p, dots[i], DOT_RADIUS + 4)) return i;
    }
    return -1;
}

// Index of the class pip under point p, or -1.
int pipAt(Vector2 center, Vector2 p) {
    for (int i = 0; i < NUM_MARK_PIPS; ++i) {
        if (CheckCollisionPointCircle(p, pipPosition(i, center), PIP_RADIUS)) return i;
    }
    return -1;
}

// Index of the link under point p, or -1 (newest first, since it is drawn on top).
int linkAt(const std::vector<Vector2>& dots, const std::vector<Link>& links, Vector2 p) {
    for (int i = (int)links.size() - 1; i >= 0; --i) {
        if (CheckCollisionPointLine(p, dots[links[i].a], dots[links[i].b], 6)) return i;
    }
    return -1;
}

// ---------- Export file names ----------

// "Fire Bolt" -> "Fire_Bolt" (letters and digits only, spaces become underscores)
std::string safeFileName(const std::string& name) {
    std::string out;
    for (char ch : name) {
        if (std::isalnum((unsigned char)ch)) out += ch;
        else if (ch == ' ') out += '_';
    }
    return out.empty() ? "Unknown Spell" : out;
}

bool fileAlreadyExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

// Adds a numbered suffix when this export already exists.
std::string freeFileName(const std::string& folder, const std::string& base, const std::string& extension) {
    std::filesystem::path path = std::filesystem::path(folder) / (base + extension);
    for (int n = 2; fileAlreadyExists(path.string()); ++n)
        path = std::filesystem::path(folder) / (base + " (" + std::to_string(n) + ")" + extension);
    return path.string();
}

// ---------- Main ----------

int main() {
    const int W = 1200, H = 700;
    InitWindow(W, H, "Spellbuilder");
    setSpellbuilderIcon();
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);   // close the app with the window button
    gFont = loadUiFont();
    loadPipIcons();
    const std::filesystem::path savedGraphsFolder =
        std::filesystem::path(GetApplicationDirectory()) / "Saved graphs";

    Vector2 center{485, 350};
    float ringRadius = 250.0f;

    std::vector<Vector2> dots;
    for (int i = 0; i < NUM_DOTS; ++i) {
        dots.push_back(dotPosition(i, center, ringRadius));
    }

    // --- State ---
    std::vector<Link> links;
    unsigned classMark = 0;   // class symbol: bit p = pip p is on
    int dragFrom = -1;

    std::string query;        // search box
    bool searchFocus = false;
    int resultSel = 0;
    float backspaceHeld = 0.0f;
    const Rectangle searchBox{10, 8, 260, 30};
    const Rectangle saveButton{10, 654, 120, 36};
    const Rectangle colorSelector{138, 654, 120, 36};
    const Rectangle formatSelector{266, 654, 120, 36};
    const Rectangle colorOptionColor{138, 606, 120, 24};
    const Rectangle colorOptionBw{138, 630, 120, 24};
    const Rectangle pdfFormatOption{266, 606, 120, 24};
    const Rectangle pngFormatOption{266, 630, 120, 24};
    const Rectangle clearButton{1058, 654, 86, 36};
    const Rectangle themeButton{1154, 654, 36, 36};
    bool blackAndWhite = false;
    bool saveAsPng = false;
    bool colorMenuOpen = false;
    bool formatMenuOpen = false;
    bool darkMode = true;
    bool saveNameDialogOpen = false;
    bool saveNameError = false;
    std::string saveName;
    float saveNameBackspaceHeld = 0.0f;
    const Rectangle saveNameDialog{390, 260, 420, 180};
    const Rectangle saveNameInput{410, 320, 380, 34};
    const Rectangle saveNameCancel{580, 370, 100, 34};
    const Rectangle saveNameConfirm{690, 370, 100, 34};

    std::string statusText;   // message under the left panel
    double statusUntil = 0.0;
    bool statusIsError = false;

    auto setStatus = [&](const std::string& text, bool isError) {
        statusText = text;
        statusIsError = isError;
        statusUntil = GetTime() + 4.0;
    };

    auto saveNamedGraph = [&]() {
        size_t first = saveName.find_first_not_of(" \t\r\n");
        size_t last = saveName.find_last_not_of(" \t\r\n");
        if (first == std::string::npos) {
            saveNameError = true;
            return;
        }

        saveNameError = false;
        std::string base = safeFileName(saveName.substr(first, last - first + 1));
        if (blackAndWhite) base += "_bw";
        const std::string extension = saveAsPng ? ".png" : ".pdf";
        std::error_code error;
        std::filesystem::create_directories(savedGraphsFolder, error);
        if (error) {
            setStatus("Could not create " + savedGraphsFolder.string() + ": " + error.message(),
                      true);
            saveNameDialogOpen = false;
            return;
        }
        std::string path = freeFileName(savedGraphsFolder.string(), base, extension);
        bool saved = saveAsPng ? exportGraphPng(path, links, classMark, gPdfIcons, blackAndWhite)
                               : exportGraphPdf(path, links, classMark, gPdfIcons, blackAndWhite);
        if (saved) setStatus("Saved " + path, false);
        else setStatus("Could not write " + path, true);
        saveNameDialogOpen = false;
    };

    // Draw a known spell by itself (what clicking a search result does)
    auto selectSpell = [&](const KnownSpell& k) {
        links = spellLinks(k);
        Spell s = decodeSpell(links);
        // the class symbol is only needed when other spells share the six components
        classMark = candidateSpells(s).size() > 1 ? k.mark : 0;
        query.clear();
        searchFocus = false;
        dragFrom = -1;
    };

    auto saveGraph = [&]() {
        if (links.empty()) {
            setStatus("Nothing to save: draw a graph first", true);
            return;
        }
        Spell s = decodeSpell(links);
        s.classMark = classMark;
        std::vector<const KnownSpell*> found = findSpells(s);
        saveName = found.size() == 1 ? found[0]->name : "Unknown Spell";
        saveNameError = false;
        saveNameDialogOpen = true;
        searchFocus = false;
        colorMenuOpen = false;
        formatMenuOpen = false;
    };

    while (!WindowShouldClose()) {
        Vector2 mouse = GetMousePosition();

        // --- Save-name dialog: typing ---
        if (saveNameDialogOpen) {
            int ch;
            while ((ch = GetCharPressed()) > 0) {
                if (ch >= 32 && ch <= 126 && saveName.size() < 80) {
                    saveName += (char)ch;
                    saveNameError = false;
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                if (!saveName.empty()) {
                    saveName.pop_back();
                    saveNameError = false;
                }
                saveNameBackspaceHeld = 0.0f;
            } else if (IsKeyDown(KEY_BACKSPACE)) {
                saveNameBackspaceHeld += GetFrameTime();
                if (saveNameBackspaceHeld > 0.45f && !saveName.empty()) {
                    saveName.pop_back();
                    saveNameBackspaceHeld -= 0.05f;
                }
            } else {
                saveNameBackspaceHeld = 0.0f;
            }
            if (IsKeyPressed(KEY_ENTER)) saveNamedGraph();
            else if (IsKeyPressed(KEY_ESCAPE)) saveNameDialogOpen = false;
        } else if (searchFocus) {
            // --- Search box: typing ---
            int ch;
            while ((ch = GetCharPressed()) > 0) {
                bool leadingSpace = (ch == ' ' && query.empty());
                if (ch >= 32 && ch <= 126 && !leadingSpace && query.size() < 40) {
                    query += (char)ch;
                    resultSel = 0;
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE)) {
                if (!query.empty()) query.pop_back();
                backspaceHeld = 0.0f;
                resultSel = 0;
            } else if (IsKeyDown(KEY_BACKSPACE)) {   // hold to keep deleting
                backspaceHeld += GetFrameTime();
                if (backspaceHeld > 0.45f && !query.empty()) {
                    query.pop_back();
                    backspaceHeld -= 0.05f;
                    resultSel = 0;
                }
            } else {
                backspaceHeld = 0.0f;
            }
        }

        // --- Search results ---
        std::vector<const KnownSpell*> results;
        bool moreResults = false;
        if (!query.empty()) {
            results = searchSpells(query, MAX_RESULTS + 1);
            if ((int)results.size() > MAX_RESULTS) {
                results.resize(MAX_RESULTS);
                moreResults = true;
            }
        }
        resultSel = results.empty() ? 0 : std::clamp(resultSel, 0, (int)results.size() - 1);

        bool dropdownOpen = searchFocus && !query.empty();
        int dropdownRows = dropdownOpen ? (int)std::max<size_t>(results.size(), 1) + (moreResults ? 1 : 0) : 0;
        Rectangle dropdown{searchBox.x, searchBox.y + searchBox.height + 2, searchBox.width, ROW_H * dropdownRows};

        bool overDropdown = dropdownOpen && CheckCollisionPointRec(mouse, dropdown);
        bool overSearchBox = CheckCollisionPointRec(mouse, searchBox);
        bool overSaveButton = CheckCollisionPointRec(mouse, saveButton);
        bool overColorSelector = CheckCollisionPointRec(mouse, colorSelector);
        bool overColorOptionColor = colorMenuOpen && CheckCollisionPointRec(mouse, colorOptionColor);
        bool overColorOptionBw = colorMenuOpen && CheckCollisionPointRec(mouse, colorOptionBw);
        bool overFormatSelector = CheckCollisionPointRec(mouse, formatSelector);
        bool overPdfFormatOption = formatMenuOpen && CheckCollisionPointRec(mouse, pdfFormatOption);
        bool overPngFormatOption = formatMenuOpen && CheckCollisionPointRec(mouse, pngFormatOption);
        bool overThemeButton = CheckCollisionPointRec(mouse, themeButton);
        bool overClearButton = CheckCollisionPointRec(mouse, clearButton);
        bool overSaveNameCancel = saveNameDialogOpen && CheckCollisionPointRec(mouse, saveNameCancel);
        bool overSaveNameConfirm = saveNameDialogOpen && CheckCollisionPointRec(mouse, saveNameConfirm);
        bool overUi = saveNameDialogOpen || overDropdown || overSearchBox || overSaveButton ||
                      overColorSelector || overColorOptionColor || overColorOptionBw ||
                      overFormatSelector || overPdfFormatOption || overPngFormatOption ||
                      overThemeButton || overClearButton;

        int hoverRow = overDropdown ? (int)((mouse.y - dropdown.y) / ROW_H) : -1;
        if (hoverRow >= 0 && hoverRow < (int)results.size()) resultSel = hoverRow;

        int hover = overUi ? -1 : dotAt(dots, mouse);
        int hoverPip = overUi ? -1 : pipAt(center, mouse);
        int hoverLink = (hover == -1 && hoverPip == -1 && !overUi) ? linkAt(dots, links, mouse) : -1;

        // --- Mouse ---
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (saveNameDialogOpen) {
                if (overSaveNameCancel) saveNameDialogOpen = false;
                else if (overSaveNameConfirm) saveNamedGraph();
            } else {
                if (formatMenuOpen && !overFormatSelector && !overPdfFormatOption && !overPngFormatOption)
                    formatMenuOpen = false;
                if (colorMenuOpen && !overColorSelector && !overColorOptionColor && !overColorOptionBw)
                    colorMenuOpen = false;
                if (dropdownOpen && hoverRow >= 0 && hoverRow < (int)results.size()) {
                    selectSpell(*results[hoverRow]);
                } else if (overSearchBox) {
                    searchFocus = true;
                } else if (overSaveButton) {
                    saveGraph();
                } else if (overClearButton) {
                    links.clear();
                    classMark = 0;
                    dragFrom = -1;
                } else if (overThemeButton) {
                    darkMode = !darkMode;
                } else if (overColorOptionColor) {
                    blackAndWhite = false;
                    colorMenuOpen = false;
                } else if (overColorOptionBw) {
                    blackAndWhite = true;
                    colorMenuOpen = false;
                } else if (overColorSelector) {
                    colorMenuOpen = !colorMenuOpen;
                    formatMenuOpen = false;
                } else if (overPdfFormatOption) {
                    saveAsPng = false;
                    formatMenuOpen = false;
                } else if (overPngFormatOption) {
                    saveAsPng = true;
                    formatMenuOpen = false;
                } else if (overFormatSelector) {
                    formatMenuOpen = !formatMenuOpen;
                    colorMenuOpen = false;
                } else {
                    searchFocus = false;
                    if (hoverPip != -1) classMark ^= 1u << hoverPip;
                    else dragFrom = hover;
                }
            }
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (dragFrom != -1 && hover != -1 && hover != dragFrom &&
                !linkExists(links, dragFrom, hover)) {
                links.push_back({dragFrom, hover});
            }
            dragFrom = -1;
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && hoverLink != -1) {
            links.erase(links.begin() + hoverLink);
        }

        Spell spell = decodeSpell(links);
        spell.classMark = classMark;
        std::vector<const KnownSpell*> candidates = candidateSpells(spell);
        std::vector<const KnownSpell*> found = findSpells(spell);
        const UiPalette& palette = paletteFor(darkMode);

        // --- Drawing ---
        BeginDrawing();
        ClearBackground(palette.background);

        // Links, colored by length
        for (int i = 0; i < (int)links.size(); ++i) {
            Color c = lengthColor(linkLength(links[i].a, links[i].b), darkMode);
            if (i == hoverLink) c = palette.deleteHighlight;   // deletion highlight
            DrawLineEx(dots[links[i].a], dots[links[i].b], 3.0f, c);
        }

        // Preview line while dragging
        if (dragFrom != -1) {
            DrawLineEx(dots[dragFrom], mouse, 2.0f, Fade(palette.accent, 0.6f));
        }

        // Class symbol: one icon per class in the middle (on top of the links)
        for (int p = 0; p < NUM_MARK_PIPS; ++p) {
            Vector2 pos = pipPosition(p, center);
            bool on = (classMark >> p) & 1u;
            DrawCircleV(pos, PIP_RADIUS + 3, palette.background);   // hides links behind the pip
            if (on) DrawCircleV(pos, PIP_RADIUS, palette.activePip);
            else DrawRing(pos, PIP_RADIUS - 2, PIP_RADIUS, 0, 360, 36,
                          p == hoverPip ? ORANGE : palette.mutedText);
            drawPipIcon(p, pos, PIP_RADIUS * 1.7f,
                        on ? palette.activePipIcon : (p == hoverPip ? ORANGE : palette.mutedText));
        }
        if (hoverPip != -1)
            TextCentered(CLASS_NAMES[MARK_CLASS[hoverPip]], (int)center.x, (int)center.y + 34, 14,
                         palette.secondaryText);

        // Dots
        for (int i = 0; i < NUM_DOTS; ++i) {
            Color c = (i == dragFrom) ? palette.accent : (i == hover ? ORANGE : MAROON);
            if (i == HOLLOW_DOT) {
                DrawCircleV(dots[i], DOT_RADIUS, palette.background);   // hides links through the middle
                DrawRing(dots[i], DOT_RADIUS - 4, DOT_RADIUS, 0, 360, 36, c);
            } else {
                DrawCircleV(dots[i], DOT_RADIUS, c);
            }
        }

        // Spell name(s), top centre
        const int cx = (int)center.x;
        if (!links.empty()) {
            if (candidates.empty()) {
                TextCentered("Unknown spell", cx, 2, 24, palette.mutedText);
                std::vector<SpellMatch> close = closestSpells(spell, 5, 3);
                for (int i = 0; i < (int)close.size(); ++i)
                    TextCentered("~ " + close[i].spell->name + " (" + std::to_string(close[i].score) + "/6)",
                                 cx, 32 + 19 * i, 17, palette.mutedText);
            } else if (found.size() == 1) {
                TextCentered(found[0]->name, cx, 2, 24, palette.success);
                if (candidates.size() > 1)
                    TextAndMarkCentered("told apart by the class symbol", found[0]->mark, cx, 32, 17,
                                        palette.mutedText, palette.accent);
            } else {
                // Several spells share these components: show them with the symbol each one needs
                TextCentered("One of " + std::to_string(candidates.size()) + " spells - set the class symbol",
                             cx, 2, 22, palette.text);
                int shown = (int)std::min<size_t>(candidates.size(), 3);
                for (int i = 0; i < shown; ++i)
                    TextAndMarkCentered(candidates[i]->name, candidates[i]->mark, cx, 30 + 19 * i, 17,
                                        palette.secondaryText, palette.accent);
                if (candidates.size() > 3)
                    TextCentered("+" + std::to_string(candidates.size() - 3) + " more", cx, 30 + 19 * 3, 17,
                                 palette.mutedText);
            }
        }

        // Decoded spell (left)
        Text(TextFormat("Links: %d", (int)links.size()), 10, 48, 20, palette.secondaryText);
        Text(TextFormat("Level:  %s", featureName(1, spell.level).c_str()),      10, 78,  18, lengthColor(1, darkMode));
        Text(TextFormat("School: %s", featureName(2, spell.school).c_str()),     10, 102, 18, lengthColor(2, darkMode));
        Text(TextFormat("Damage: %s", featureName(3, spell.damageType).c_str()), 10, 126, 18, lengthColor(3, darkMode));
        Text(TextFormat("Area:   %s", featureName(4, spell.area).c_str()),       10, 150, 18, lengthColor(4, darkMode));
        Text(TextFormat("Range:  %s", featureName(5, spell.range).c_str()),      10, 174, 18, lengthColor(5, darkMode));
        Text(TextFormat("Duration: %s", featureName(6, spell.duration).c_str()), 10, 198, 18, lengthColor(6, darkMode));
        const char* classSymbolLabel = "Class symbol(s):";
        Text(classSymbolLabel, 10, 232, 16, palette.accent);
        int classSymbolLabelWidth = (int)MeasureTextEx(gFont, classSymbolLabel, 16.0f, 1.0f).x;
        drawMark(classMark, 10 + classSymbolLabelWidth + 6, 230, 20, palette.accent);

        // Save button
        DrawRectangleRec(saveButton, overSaveButton ? palette.surfaceHover : palette.surface);
        DrawRectangleLinesEx(saveButton, 1.0f, palette.border);
        Text("Save", (int)saveButton.x + 10, (int)saveButton.y + 8, 17, palette.accent);

        // Color mode selector
        DrawRectangleRec(colorSelector, overColorSelector ? palette.surfaceHover : palette.surface);
        DrawRectangleLinesEx(colorSelector, 1.0f, palette.border);
        Text(blackAndWhite ? "Black & white" : "Color",
             (int)colorSelector.x + 6, (int)colorSelector.y + 10, 16, palette.accent);
        float colorArrowX = colorSelector.x + colorSelector.width - 8;
        DrawTriangle({colorArrowX - 3, colorSelector.y + 15}, {colorArrowX + 3, colorSelector.y + 15},
                     {colorArrowX, colorSelector.y + 20}, palette.secondaryText);
        if (colorMenuOpen) {
            DrawRectangleRec(colorOptionColor, blackAndWhite ? palette.inputBackground : palette.selection);
            DrawRectangleRec(colorOptionBw, blackAndWhite ? palette.selection : palette.inputBackground);
            if (overColorOptionColor) DrawRectangleRec(colorOptionColor, palette.surfaceHover);
            if (overColorOptionBw) DrawRectangleRec(colorOptionBw, palette.surfaceHover);
            DrawRectangleLinesEx({colorSelector.x, colorOptionColor.y, colorSelector.width,
                                  colorOptionColor.height + colorOptionBw.height}, 1.0f, palette.border);
            Text("Color", (int)colorOptionColor.x + 7, (int)colorOptionColor.y + 4, 15, palette.secondaryText);
            Text("Black & white", (int)colorOptionBw.x + 7, (int)colorOptionBw.y + 4, 14,
                 palette.secondaryText);
        }

        // Format selector
        DrawRectangleRec(formatSelector, overFormatSelector ? palette.surfaceHover : palette.surface);
        DrawRectangleLinesEx(formatSelector, 1.0f, palette.border);
        Text(saveAsPng ? "Format: PNG" : "Format: PDF",
             (int)formatSelector.x + 6, (int)formatSelector.y + 10, 16, palette.accent);
        float arrowX = formatSelector.x + formatSelector.width - 8;
        DrawTriangle({arrowX - 3, formatSelector.y + 15}, {arrowX + 3, formatSelector.y + 15},
                     {arrowX, formatSelector.y + 20}, palette.secondaryText);

        if (formatMenuOpen) {
            DrawRectangleRec(pdfFormatOption, saveAsPng ? palette.inputBackground : palette.selection);
            DrawRectangleRec(pngFormatOption, saveAsPng ? palette.selection : palette.inputBackground);
            if (overPdfFormatOption) DrawRectangleRec(pdfFormatOption, palette.surfaceHover);
            if (overPngFormatOption) DrawRectangleRec(pngFormatOption, palette.surfaceHover);
            DrawRectangleLinesEx({formatSelector.x, pdfFormatOption.y, formatSelector.width,
                                  pdfFormatOption.height + pngFormatOption.height}, 1.0f, palette.border);
            Text("PDF", (int)pdfFormatOption.x + 7, (int)pdfFormatOption.y + 4, 15, palette.secondaryText);
            Text("PNG", (int)pngFormatOption.x + 7, (int)pngFormatOption.y + 4, 15, palette.secondaryText);
        }

        Color themeButtonFill = overThemeButton ? palette.surfaceHover : palette.surface;
        DrawRectangleRec(themeButton, themeButtonFill);
        DrawRectangleLinesEx(themeButton, 1.0f, palette.border);
        Vector2 themeIconCenter{themeButton.x + themeButton.width / 2, themeButton.y + themeButton.height / 2};
        if (darkMode) {
            DrawCircleV(themeIconCenter, 10.0f, palette.accent);
            DrawCircleV({themeIconCenter.x + 4.0f, themeIconCenter.y - 4.0f}, 9.0f, themeButtonFill);
        } else {
            const Color sun{255, 202, 105, 255};
            DrawCircleV(themeIconCenter, 5.5f, sun);
            for (int ray = 0; ray < 8; ++ray) {
                float angle = ray * PI_F / 4.0f;
                Vector2 from{themeIconCenter.x + std::cos(angle) * 9.0f,
                             themeIconCenter.y + std::sin(angle) * 9.0f};
                Vector2 to{themeIconCenter.x + std::cos(angle) * 12.0f,
                           themeIconCenter.y + std::sin(angle) * 12.0f};
                DrawLineEx(from, to, 2.0f, sun);
            }
        }

        DrawRectangleRec(clearButton, overClearButton ? palette.surfaceHover : palette.surface);
        DrawRectangleLinesEx(clearButton, 1.0f, palette.border);
        TextCentered("Clear", (int)(clearButton.x + clearButton.width / 2),
                     (int)clearButton.y + 8, 16, palette.accent);
        // Decomposition panel (right): one mini graph per attribute, two columns
        for (int len = 1; len <= MAX_LEN; ++len) {
            int col = (len - 1) / 3, row = (len - 1) % 3;
            Vector2 c{855.0f + 230.0f * col, 120.0f + 190.0f * row};
            std::vector<Link> sub = layer(links, len);

            TextCentered(TextFormat("%s (%d/%d)", attributeName(len), (int)sub.size(), NUM_DOTS),
                         (int)c.x, (int)c.y - 78, 16, lengthColor(len, darkMode));
            TextCentered(TextFormat("#%d", spell.index[len]), (int)c.x, (int)c.y + 52, 14, palette.mutedText);
            TextCentered(canonicalString(spell.raw[len]), (int)c.x, (int)c.y + 69, 13, palette.mutedText);

            for (const Link& l : sub) {
                DrawLineEx(dotPosition(l.a, c, 45), dotPosition(l.b, c, 45), 2.0f,
                           lengthColor(len, darkMode));
            }
            for (int i = 0; i < NUM_DOTS; ++i) {
                Vector2 p = dotPosition(i, c, 45);
                if (i == HOLLOW_DOT) DrawRing(p, 2, 4, 0, 360, 16, palette.graphNeutral);
                else DrawCircleV(p, 4, palette.graphNeutral);
            }
        }

        // Status message for the most recent export.
        if (GetTime() < statusUntil && !colorMenuOpen && !formatMenuOpen)
            Text(statusText.c_str(), 10, H - 64, 16, statusIsError ? palette.error : palette.success);

        // Search box and its results, on top of everything
        DrawRectangleRec(searchBox, palette.inputBackground);
        DrawRectangleLinesEx(searchBox, searchFocus ? 2.0f : 1.0f,
                             searchFocus ? palette.accent : palette.border);
        if (query.empty() && !searchFocus) {
            Text("Search a spell...", (int)searchBox.x + 8, (int)searchBox.y + 6, 18, palette.mutedText);
        } else {
            Text(query.c_str(), (int)searchBox.x + 8, (int)searchBox.y + 6, 18, palette.inputText);
            if (searchFocus && std::fmod(GetTime(), 1.0) < 0.5) {
                int w = (int)MeasureTextEx(gFont, query.c_str(), 18.0f, 1.0f).x;
                DrawRectangle((int)searchBox.x + 9 + w, (int)searchBox.y + 6, 2, 20, palette.accent);
            }
        }
        if (dropdownOpen) {
            DrawRectangleRec(dropdown, palette.inputBackground);
            DrawRectangleLinesEx(dropdown, 1.0f, palette.border);
            for (int i = 0; i < (int)results.size(); ++i) {
                Rectangle row{dropdown.x + 1, dropdown.y + i * ROW_H, dropdown.width - 2, ROW_H};
                if (i == resultSel) DrawRectangleRec(row, palette.selection);
                Text(results[i]->name.c_str(), (int)row.x + 8, (int)row.y + 4, 17, palette.inputText);
            }
            if (results.empty())
                Text("No spell found", (int)dropdown.x + 8, (int)dropdown.y + 4, 17, palette.mutedText);
            if (moreResults)
                Text("... keep typing to narrow down", (int)dropdown.x + 8,
                     (int)(dropdown.y + results.size() * ROW_H) + 4, 15, palette.mutedText);
        }

        if (saveNameDialogOpen) {
            DrawRectangle(0, 0, W, H, Fade(BLACK, 0.55f));
            DrawRectangleRec(saveNameDialog, palette.surface);
            DrawRectangleLinesEx(saveNameDialog, 1.0f, palette.border);
            Text("Name this spell", (int)saveNameDialog.x + 20, (int)saveNameDialog.y + 16,
                 20, palette.text);

            DrawRectangleRec(saveNameInput, palette.inputBackground);
            DrawRectangleLinesEx(saveNameInput, 1.0f, palette.accent);
            if (saveNameError)
                Text("Please enter a name for the spell", (int)saveNameDialog.x + 20,
                     (int)saveNameDialog.y + 43, 14, palette.error);
            size_t visibleStart = 0;
            while (visibleStart < saveName.size() &&
                   MeasureTextEx(gFont, saveName.c_str() + visibleStart, 18.0f, 1.0f).x >
                       saveNameInput.width - 22) {
                ++visibleStart;
            }
            std::string visibleName = saveName.substr(visibleStart);
            Text(visibleName.c_str(), (int)saveNameInput.x + 8, (int)saveNameInput.y + 7,
                 18, palette.inputText);
            if (std::fmod(GetTime(), 1.0) < 0.5) {
                int textWidth = (int)MeasureTextEx(gFont, visibleName.c_str(), 18.0f, 1.0f).x;
                DrawRectangle((int)saveNameInput.x + 9 + textWidth,
                              (int)saveNameInput.y + 7, 2, 20, palette.accent);
            }

            DrawRectangleRec(saveNameCancel,
                             overSaveNameCancel ? palette.surfaceHover : palette.inputBackground);
            DrawRectangleLinesEx(saveNameCancel, 1.0f, palette.border);
            TextCentered("Cancel", (int)(saveNameCancel.x + saveNameCancel.width / 2),
                         (int)saveNameCancel.y + 8, 16, palette.text);
            DrawRectangleRec(saveNameConfirm,
                             overSaveNameConfirm ? palette.surfaceHover : palette.selection);
            DrawRectangleLinesEx(saveNameConfirm, 1.0f, palette.border);
            TextCentered("Save", (int)(saveNameConfirm.x + saveNameConfirm.width / 2),
                         (int)saveNameConfirm.y + 8, 16, palette.accent);
        }

        EndDrawing();
    }

    unloadPipIcons();
    UnloadFont(gFont);
    CloseWindow();
    return 0;
}