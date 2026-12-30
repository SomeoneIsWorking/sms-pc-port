// The keyboard's prompt pictures: port-assets' key caps, arrow keys and mouse, embedded at build time
// (platform/gx/CMakeLists.txt), the caps lettered in the set's own typeface.
#include "gx_internal.h"

#include <ctype.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "third_party/stb_truetype.h"
#pragma GCC diagnostic pop

namespace {

const char* const kSvgs[] = {
#include "gx_key_svgs.inc"
};
const unsigned char kFont[] = {
#include "gx_key_font.inc"
};

// Keys drawn whole, by kSvgs' order after the blank cap.
const char* const kDrawn[] = {"UP", "DOWN", "LEFT", "RIGHT", "MOUSE_LEFT", "MOUSE_MIDDLE", "MOUSE_RIGHT", "MOUSE"};

// What is printed on a key whose name in bindings.txt is not that.
const struct {
    const char *key, *print;
} kPrints[] = {
    {"ESCAPE", "Esc"},      {"BACKSPACE", "Back"}, {"RETURN", "Enter"},  {"MINUS", "-"},      {"EQUALS", "="},
    {"LBRACKET", "["},      {"RBRACKET", "]"},     {"SEMICOLON", ";"},   {"APOSTROPHE", "'"}, {"COMMA", ","},
    {"PERIOD", "."},        {"SLASH", "/"},        {"KP_DIVIDE", "/"},   {"KP_MULTIPLY", "*"}, {"KP_MINUS", "-"},
    {"KP_PLUS", "+"},       {"KP_ENTER", "Enter"}, {"LCTRL", "Ctrl"},    {"RCTRL", "Ctrl"},   {"LSHIFT", "Shift"},
    {"RSHIFT", "Shift"},    {"LALT", "Alt"},       {"RALT", "Alt"},      {"MOUSE_BACK", "M4"}, {"MOUSE_FORWARD", "M5"},
};

std::string printOf(const char* key) {
    for (const auto& p : kPrints)
        if (!strcmp(p.key, key)) return p.print;
    std::string s = strncmp(key, "KP_", 3) ? key : key + 3;
    for (size_t i = 1; i < s.size(); i++) s[i] = char(tolower((unsigned char)s[i]));
    return s;
}

// The cap's box and its label, in port-assets' units (tools/draw_keyboard.py).
inline constexpr float kCapUnits = 72, kLabelSize = 38, kLabelMiddle = 36, kLabelWidth = 50;
inline constexpr uint8_t kInk[3] = {0x10, 0x10, 0x14};

bool letter(const std::string& text, int size, uint8_t* rgba) {
    stbtt_fontinfo font;
    if (!stbtt_InitFont(&font, kFont, 0)) return false;
    const float unit = float(size) / kCapUnits, em = stbtt_ScaleForMappingEmToPixels(&font, kLabelSize * unit);
    int width = 0;
    for (char c : text) {
        int advance = 0, bearing = 0;
        stbtt_GetCodepointHMetrics(&font, c, &advance, &bearing);
        width += advance;
    }
    if (width <= 0) return false;
    const float scale = std::min(em, kLabelWidth * unit / float(width));
    // the middle of its capitals on the middle of the face
    int x0, y0, x1, y1;
    stbtt_GetCodepointBox(&font, 'H', &x0, &y0, &x1, &y1);
    const float baseline = kLabelMiddle * unit + float(y1) * scale / 2;
    float x = (float(size) - float(width) * scale) / 2;
    std::vector<uint8_t> cover(size_t(size) * size);
    for (char c : text) {
        int advance = 0, bearing = 0;
        stbtt_GetCodepointHMetrics(&font, c, &advance, &bearing);
        const float shiftX = x - floorf(x), shiftY = baseline - floorf(baseline);
        stbtt_GetCodepointBitmapBoxSubpixel(&font, c, scale, scale, shiftX, shiftY, &x0, &y0, &x1, &y1);
        const int left = int(floorf(x)) + x0, top = int(floorf(baseline)) + y0, w = x1 - x0, h = y1 - y0;
        x += float(advance) * scale;
        if (left < 0 || top < 0 || w <= 0 || h <= 0 || left + w > size || top + h > size) continue;
        std::fill(cover.begin(), cover.end(), uint8_t(0));
        stbtt_MakeCodepointBitmapSubpixel(&font, &cover[size_t(top) * size + left], w, h, size, scale, scale, shiftX,
                                          shiftY, c);
        for (size_t i = 0; i < cover.size(); i++)
            for (int k = 0; cover[i] && k < 3; k++)
                rgba[i * 4 + k] = uint8_t((rgba[i * 4 + k] * (255 - cover[i]) + kInk[k] * cover[i]) / 255);
    }
    return true;
}

}  // namespace

namespace gx {

bool drawKeyPrompt(const char* key, int size, uint8_t* rgba) {
    int drawn = 0;
    for (size_t i = 0; i < sizeof kDrawn / sizeof kDrawn[0]; i++)
        if (!strcmp(key, kDrawn[i])) drawn = int(i) + 1;
    return key[0] && drawSvg(kSvgs[drawn], size, rgba) && (drawn || letter(printOf(key), size, rgba));
}

}  // namespace gx
