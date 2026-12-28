#include "rendering/bitmap_font.h"

// private glyph helper

// const unsigned char *BitmapFont::getGlyphRows(char character)
// └── returns the 7 row bitmasks for a character using standard c++17 switch lookup
const unsigned char *BitmapFont::getGlyphRows(char character) {
    unsigned char code = static_cast<unsigned char>(character);
    if (code >= 'a' && code <= 'z') {
        code = static_cast<unsigned char>(code - ('a' - 'A'));
    }

    static const unsigned char space[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    switch (code) {
        case '!': { static const unsigned char g[7] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}; return g; }
        case '%': { static const unsigned char g[7] = {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}; return g; }
        case '(': { static const unsigned char g[7] = {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}; return g; }
        case ')': { static const unsigned char g[7] = {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}; return g; }
        case '+': { static const unsigned char g[7] = {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}; return g; }
        case ',': { static const unsigned char g[7] = {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08}; return g; }
        case '-': { static const unsigned char g[7] = {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}; return g; }
        case '.': { static const unsigned char g[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}; return g; }
        case '/': { static const unsigned char g[7] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}; return g; }
        case '0': { static const unsigned char g[7] = {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}; return g; }
        case '1': { static const unsigned char g[7] = {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}; return g; }
        case '2': { static const unsigned char g[7] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}; return g; }
        case '3': { static const unsigned char g[7] = {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}; return g; }
        case '4': { static const unsigned char g[7] = {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}; return g; }
        case '5': { static const unsigned char g[7] = {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}; return g; }
        case '6': { static const unsigned char g[7] = {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}; return g; }
        case '7': { static const unsigned char g[7] = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}; return g; }
        case '8': { static const unsigned char g[7] = {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}; return g; }
        case '9': { static const unsigned char g[7] = {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}; return g; }
        case ':': { static const unsigned char g[7] = {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}; return g; }
        case '=': { static const unsigned char g[7] = {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}; return g; }
        case '[': { static const unsigned char g[7] = {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}; return g; }
        case ']': { static const unsigned char g[7] = {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}; return g; }
        case 'A': { static const unsigned char g[7] = {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}; return g; }
        case 'B': { static const unsigned char g[7] = {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}; return g; }
        case 'C': { static const unsigned char g[7] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}; return g; }
        case 'D': { static const unsigned char g[7] = {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}; return g; }
        case 'E': { static const unsigned char g[7] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}; return g; }
        case 'F': { static const unsigned char g[7] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}; return g; }
        case 'G': { static const unsigned char g[7] = {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}; return g; }
        case 'H': { static const unsigned char g[7] = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}; return g; }
        case 'I': { static const unsigned char g[7] = {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}; return g; }
        case 'J': { static const unsigned char g[7] = {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}; return g; }
        case 'K': { static const unsigned char g[7] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}; return g; }
        case 'L': { static const unsigned char g[7] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}; return g; }
        case 'M': { static const unsigned char g[7] = {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}; return g; }
        case 'N': { static const unsigned char g[7] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}; return g; }
        case 'O': { static const unsigned char g[7] = {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}; return g; }
        case 'P': { static const unsigned char g[7] = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}; return g; }
        case 'Q': { static const unsigned char g[7] = {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}; return g; }
        case 'R': { static const unsigned char g[7] = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}; return g; }
        case 'S': { static const unsigned char g[7] = {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}; return g; }
        case 'T': { static const unsigned char g[7] = {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}; return g; }
        case 'U': { static const unsigned char g[7] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}; return g; }
        case 'V': { static const unsigned char g[7] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}; return g; }
        case 'W': { static const unsigned char g[7] = {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}; return g; }
        case 'X': { static const unsigned char g[7] = {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}; return g; }
        case 'Y': { static const unsigned char g[7] = {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}; return g; }
        case 'Z': { static const unsigned char g[7] = {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}; return g; }
        default: return space;
    }
}

// text rendering and measurement methods

// void BitmapFont::drawText(float pos_x, float pos_y, float scale, const char *text)
// └── renders text as crisp axis-aligned quads using bottom-left screen coordinates
void BitmapFont::drawText(float pos_x, float pos_y, float scale, const char *text) {
    float cursor_x = pos_x;
    glBegin(GL_QUADS);
    for (const char *character = text; *character != '\0'; character++) {
        const unsigned char *rows = getGlyphRows(*character);
        for (int row = 0; row < 7; row++) {
            unsigned char mask = rows[row];
            float pixel_y = pos_y + static_cast<float>(6 - row) * scale;
            for (int column = 0; column < 5; column++) {
                if ((mask & (1 << (4 - column))) == 0) {
                    continue;
                }
                float pixel_x = cursor_x + static_cast<float>(column) * scale;
                glVertex2f(pixel_x, pixel_y);
                glVertex2f(pixel_x + scale, pixel_y);
                glVertex2f(pixel_x + scale, pixel_y + scale);
                glVertex2f(pixel_x, pixel_y + scale);
            }
        }
        // 5 pixel glyph width plus 1 pixel spacing
        cursor_x += 6.0f * scale;
    }
    glEnd();
}

// float BitmapFont::measureWidth(float scale, const char *text)
// └── returns the pixel width of a rendered string at the given scale
float BitmapFont::measureWidth(float scale, const char *text) {
    size_t length = std::strlen(text);
    if (length == 0) {
        return 0.0f;
    }
    return static_cast<float>(length) * 6.0f * scale - scale;
}
