// What the port's windows over the game are drawn with (quit, bug report, notices, names, co-op's card): a
// panel, the game's font, its menu lettering and the button pictures. Bitmaps are RGBA8, row 0 at the top.
// Text needs the disc; without it (the GX tests) stb_easy_font stands in.
#pragma once

#include <stdint.h>

#include <vector>

namespace gx {

struct WindowArt {
    std::vector<uint8_t>& px;
    int w, h;

    // `c` over what is there, `cover` (0 to 1) of it.
    void blend(int x, int y, const uint8_t c[4], float cover);
    // A box with round corners; `ring` above 0 draws only its edge, that thick.
    void box(float x0, float y0, float x1, float y1, float radius, const uint8_t c[4], float ring = 0);
    // A window: dark blue in a white edge, as OPTIONS' footer; `unit` is 1/720 of the picture's height.
    void window(float x0, float y0, float x1, float y1, float unit);
    // The game's font, capitals `cap` high with their tops at y, over its drop shadow. '\n' starts a line.
    void text(float x, float y, const char* s, const uint8_t c[4], float cap);
    // The menu words' lettering, centred on y; the font where a character has no letter. Its width.
    float word(float x, float y, const char* s, const uint8_t c[4], float cap);
    // The whole bitmap `alpha` as strong.
    void fade(float alpha);
    // The picture for a button's character in the system font ('@' is A, ...), centred on y. Its width, 0
    // when the style shown has none.
    float button(float x, float y, int chr, float size);
    float startButton(float x, float y, float size);  // the same for the controller's Start

private:
    void picture(float x, float y, const uint8_t* image, int from, float size);
};

float gameTextWidth(const char* s, float cap);  // its widest line
float menuWordWidth(const char* s, float cap);
bool buttonHasPicture(int chr);
bool startHasPicture();

// The windows' colours.
extern const uint8_t kWindowText[4], kWindowDim[4], kWindowGold[4], kWindowChosen[4], kWindowError[4];

}  // namespace gx
