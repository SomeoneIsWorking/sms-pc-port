// Button prompts for other controllers: the system font's eight button glyphs
// (A B X Y Z L R and the C-stick) drawn as the buttons of the controller being
// used. SMS_BUTTON_PROMPTS picks the style: xbox (the default), gamecube (the
// game's own glyphs), playstation, steamdeck, nintendo, keyboard, or auto,
// which follows the last device used (keyboard and mouse, or the controller
// type SDL reports). A style without pictures shows Xbox's. With auto, SMS_BUTTON_PROMPT_PAD (gamecube, xbox,
// playstation, steamdeck or nintendo) picks how every controller's prompts
// look, whatever the controller; unset or match follows the controller.
//
// Controller buttons go by the letters printed on them: SDL reads Switch
// controllers that way (SDL_GAMECONTROLLER_USE_BUTTON_LABELS), so their A is
// the right-hand button. SMS_NINTENDO_LAYOUT=1 says every controller is
// printed like Nintendo's (A right, B bottom, X top, Y left), as some
// controllers that SDL reads as an Xbox pad are: their A and B, and X and Y,
// are swapped as they are read (gx_platform.cpp), and match shows Nintendo
// prompts for them too. The images are port-assets' SVGs (gx_prompt_art.cpp), and
// so are the keyboard's, of the keys bound (gx_key_art.cpp); SMS_BUTTON_ART says who drew
// them: kenney (the default), zacksly or outlined.
// SMS_BUTTON_PROMPT_DIR/<style>.png, when it holds one, replaces a style's:
// eight 64x64 cells in a row, in the
// order A B X Y Z L R C, then (from newer launchers) the one or two keys or
// buttons of SAVE_STATE, which the pause menu's save state hint draws in the
// style of the device in use, whatever the prompt setting. SMS Launcher draws
// them from the player's bindings, so remapped keys and buttons show as bound.
//
// JUTResFont::drawChar_scale (decomp patch zzz-prompts-01) asks
// port_button_glyph for each character of the system font and draws the
// returned GX RGBA8 image in place of the glyph cell when there is one. The
// HUD's own button pictures (the FLUDD gauge's X) are swapped by the texture
// cache, which asks gx::promptImage (gx_texture.cpp).
#include "gx_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include "third_party/stb_image.h"

// The GX images go in a GXTexObj, which holds 32-bit addresses on 64-bit hosts
// (PTR32), so they need memory below 4 GiB: the port runtime's
// port_low_alloc. The standalone GX tests link without the runtime, and their
// GXTexObj holds whole pointers, so this weak one stands in there.
extern "C" __attribute__((weak)) void* port_low_alloc(unsigned long size) { return malloc(size); }
extern "C" __attribute__((weak)) int port_pad_savestate_labels(int style, char labels[2][16]);  // platform/pad
extern "C" __attribute__((weak)) const char* port_pad_prompt_key(int glyph);  // platform/pad

namespace {

enum Style { S_GAMECUBE, S_XBOX, S_PLAYSTATION, S_STEAMDECK, S_NINTENDO, S_KEYBOARD, S_COUNT };
const char* const kArtNames[gx::kButtonArts] = {"kenney", "zacksly", "outlined"};
const char* const kStyleNames[S_COUNT] = {"gamecube", "xbox", "playstation", "steamdeck", "nintendo", "keyboard"};
// The button glyphs, and the cells after them: SAVE_STATE's binding.
const int kCell = 128, kGlyphs = 8, kCells = 10;
const int kFileCell = 64;  // a cell of SMS_BUTTON_PROMPT_DIR's pictures
const int kMips = 3;       // the GX images' levels
const int kPadSize = 480;  // the picture of the controller

struct Atlas {
    bool tried = false, ok = false;
    std::string stickKey;  // the key shown for the C-stick
    bool ownKeys = false;               // the port's keyboard pictures
    int cells = 0;                      // kGlyphs, or kCells with the save state cells
    uint8_t* tex[kCells] = {};          // GX RGBA8, kCell square with kMips levels, below 4 GiB
    std::vector<uint8_t> rgba[kCells];  // the same, row-major RGBA
};

bool s_inited, s_auto;
int s_fixed = S_XBOX;
// auto's style for every controller, or -1 to match the controller's kind
int s_pad = -1;
std::string s_dir;
gx::ButtonArt s_art = gx::ButtonArt::Kenney;
Atlas s_atlas[gx::kButtonArts][S_COUNT];
// the last device used, for auto: keyboard/mouse, or a controller's style
int s_device = S_KEYBOARD;

void init() {
    if (s_inited) return;
    s_inited = true;
    const char* e = getenv("SMS_BUTTON_PROMPTS");
    if (const char* d = getenv("SMS_BUTTON_PROMPT_DIR")) s_dir = d;
    if (const char* art = getenv("SMS_BUTTON_ART"))
        for (int i = 0; i < gx::kButtonArts; i++)
            if (!strcmp(art, kArtNames[i])) s_art = gx::ButtonArt(i);
    if (!e || !*e) return;
    if (!strcmp(e, "auto")) s_auto = true;
    for (int i = 0; i < S_COUNT; i++)
        if (!strcmp(e, kStyleNames[i])) s_fixed = i;
    if (const char* p = getenv("SMS_BUTTON_PROMPT_PAD"))
        for (int i = S_GAMECUBE; i <= S_NINTENDO; i++)
            if (!strcmp(p, kStyleNames[i])) s_pad = i;
    if (s_auto) gx::logmsg("button prompts: automatic, controllers as %s", s_pad < 0 ? "matched" : kStyleNames[s_pad]);
    else gx::logmsg("button prompts: %s", kStyleNames[s_fixed]);
}

// A style as it is drawn now, for what is kept of its pictures.
int drawnStyle(int style) { return int(s_art) * S_COUNT + style; }

// The bytes of a glyph's GX image, every level.
size_t gxImageBytes() {
    size_t n = 0;
    for (int l = 0; l < kMips; l++) n += size_t(kCell >> l) * (kCell >> l) * 4;
    return n;
}

// RGBA pixels (row-major) to one level in the GX RGBA8 tiled layout: 4x4 blocks,
// each an AR half (16 A,R pairs) then a GB half. The end of what it wrote.
uint8_t* toGxLevel(const uint8_t* rgba, int size, uint8_t* out) {
    size_t o = 0;
    const int stride = size * 4;
    for (int by = 0; by < size; by += 4)
        for (int bx = 0; bx < size; bx += 4) {
            for (int half = 0; half < 2; half++)
                for (int y = 0; y < 4; y++)
                    for (int x = 0; x < 4; x++) {
                        const uint8_t* p = rgba + (by + y) * stride + (bx + x) * 4;
                        out[o++] = half ? p[1] : p[3];
                        out[o++] = half ? p[2] : p[0];
                    }
        }
    return out + o;
}

// A kCell square image with its levels, as the game loads it.
void toGxImage(std::vector<uint8_t> rgba, uint8_t* out) {
    for (int l = 0, size = kCell; l < kMips; l++, size /= 2) {
        out = toGxLevel(rgba.data(), size, out);
        if (l + 1 < kMips) rgba = gx::halved(rgba, size);
    }
}

// A picture file's cell, twice the size (bilinear).
std::vector<uint8_t> enlarged(const uint8_t* px, int stride) {
    std::vector<uint8_t> out(size_t(kCell) * kCell * 4);
    const float step = float(kFileCell) / kCell;
    for (int y = 0; y < kCell; y++)
        for (int x = 0; x < kCell; x++) {
            const float fx = std::max(0.0f, (x + 0.5f) * step - 0.5f), fy = std::max(0.0f, (y + 0.5f) * step - 0.5f);
            const int x0 = int(fx), y0 = int(fy);
            const int x1 = std::min(x0 + 1, kFileCell - 1), y1 = std::min(y0 + 1, kFileCell - 1);
            const float ax = fx - x0, ay = fy - y0;
            for (int c = 0; c < 4; c++) {
                const float top = px[y0 * stride + x0 * 4 + c] * (1 - ax) + px[y0 * stride + x1 * 4 + c] * ax;
                const float low = px[y1 * stride + x0 * 4 + c] * (1 - ax) + px[y1 * stride + x1 * 4 + c] * ax;
                out[(size_t(y) * kCell + x) * 4 + c] = uint8_t(top * (1 - ay) + low * ay + 0.5f);
            }
        }
    return out;
}

// Keeps n cells (kCell square, row-major RGBA) as the style's atlas, in both layouts.
bool keepCells(Atlas& a, std::vector<std::vector<uint8_t>> cells, const char* what) {
    const size_t bytes = gxImageBytes();
    uint8_t* low = (uint8_t*)port_low_alloc(bytes * cells.size());
    if (!low) {
        gx::logmsg("button prompts: no memory below 4 GiB for %s", what);
        return false;
    }
    a.cells = int(cells.size());
    for (int i = 0; i < a.cells; i++) {
        a.tex[i] = low + i * bytes;
        toGxImage(cells[i], a.tex[i]);
        a.rgba[i] = std::move(cells[i]);
    }
    a.ok = true;
    return true;
}

// Whether the port has pictures of its own for a style (port-assets' SVGs, gx_prompt_art.cpp).
bool ownArt(int style, gx::PromptArt& art) {
    if (style < S_XBOX || style > S_NINTENDO) {
        return false;
    }
    art = gx::PromptArt(style - S_XBOX);  // the same order
    return true;
}

// The keyboard's C-stick picture follows mouse look, which can be turned on and off while the game runs.
void followMouseLook(Atlas& a) {
    const std::string key = port_pad_prompt_key(kGlyphs - 1);
    if (key == a.stickKey) {
        return;
    }
    if (!a.stickKey.empty() && gx::drawKeyPrompt(s_art, key.c_str(), kCell, a.rgba[kGlyphs - 1].data()))
        toGxImage(a.rgba[kGlyphs - 1], a.tex[kGlyphs - 1]);
    a.stickKey = key;
}

// The style's pictures from SMS_BUTTON_PROMPT_DIR, or else the port's own; null when there are none.
const Atlas* atlas(int style) {
    Atlas& a = s_atlas[int(s_art)][style];
    if (a.tried) {
        if (a.ok && a.ownKeys) followMouseLook(a);
        return a.ok ? &a : nullptr;
    }
    a.tried = true;
    const std::string path = s_dir.empty() ? std::string() : s_dir + "/" + kStyleNames[style] + ".png";
    int w = 0, h = 0, n = 0;
    uint8_t* px = path.empty() ? nullptr : stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!path.empty() && !px) gx::logmsg("button prompts: cannot read %s", path.c_str());
    if (px && (w < kFileCell * kGlyphs || h < kFileCell)) {
        gx::logmsg("button prompts: %s is %dx%d, expected %dx%d", path.c_str(), w, h, kFileCell * kGlyphs,
                   kFileCell);
        stbi_image_free(px);
        px = nullptr;
    }
    if (px) {
        std::vector<std::vector<uint8_t>> cells;
        for (int i = 0; i < (w >= kFileCell * kCells ? kCells : kGlyphs); i++)
            cells.push_back(enlarged(px + i * kFileCell * 4, w * 4));
        stbi_image_free(px);
        keepCells(a, std::move(cells), path.c_str());
        if (a.ok) gx::logmsg("button prompts: loaded %s", path.c_str());
        return a.ok ? &a : nullptr;
    }
    gx::PromptArt art = gx::PromptArt::Xbox;
    if (style == S_KEYBOARD ? !port_pad_prompt_key : !ownArt(style, art)) return nullptr;
    std::vector<std::vector<uint8_t>> cells(kGlyphs, std::vector<uint8_t>(size_t(kCell) * kCell * 4));
    for (int g = 0; g < kGlyphs; g++)
        if (style == S_KEYBOARD ? !gx::drawKeyPrompt(s_art, port_pad_prompt_key(g), kCell, cells[g].data())
                                : !gx::drawPrompt(s_art, art, g, kCell, cells[g].data()))
            return nullptr;
    keepCells(a, std::move(cells), kStyleNames[style]);
    a.ownKeys = a.ok && style == S_KEYBOARD;
    if (a.ownKeys) followMouseLook(a);
    if (a.ok) gx::logmsg("button prompts: %s pictures, %s", kStyleNames[style], kArtNames[int(s_art)]);
    return a.ok ? &a : nullptr;
}

// the glyph index for a system-font character code, -1 for other characters
int glyphIndex(int chr) {
    switch (chr & 0xFF) {
    case '@': return 0;   // A
    case '#': return 1;   // B
    case '+': return 2;   // X
    case 0xA5: return 3;  // Y
    case '$': return 4;   // Z
    case '<': return 5;   // L
    case '>': return 6;   // R
    case '%': return 7;   // C-stick
    default: return -1;
    }
}

// Whether a style can be shown: the game's own, or one with pictures.
bool drawable(int style) { return style == S_GAMECUBE || atlas(style); }

// the style shown now: the fixed one, or auto's for the last device used; Xbox when that has no pictures
int currentStyle() {
    init();
    const int style = !s_auto ? s_fixed : s_device != S_KEYBOARD && s_pad >= 0 ? s_pad : s_device;
    return drawable(style) ? style : S_XBOX;
}

const int kStartPicture = 11;  // drawPrompt's Menu or Options button

// Pictures by the names port_pad_savestate_labels gives each controller's buttons, in PromptArt's order.
const struct {
    const char* label[gx::kPromptArts];
    int picture;  // of drawPrompt
} kBindings[] = {{{"A", "Cross", "A", "A"}, 0},
                 {{"B", "Circle", "B", "B"}, 1},
                 {{"X", "Square", "X", "X"}, 2},
                 {{"Y", "Triangle", "Y", "Y"}, 3},
                 {{"RB", "R1", "R1", "R"}, 4},
                 {{"LT", "L2", "L2", "ZL"}, 5},
                 {{"RT", "R2", "R2", "ZR"}, 6},
                 {{"LB", "L1", "L1", "L"}, 9},
                 {{"View", "Create", "View", "-"}, 10},
                 {{"Menu", "Options", "Menu", "+"}, kStartPicture},
                 {{"Up", "Up", "Up", "Up"}, 12},
                 {{"Down", "Down", "Down", "Down"}, 13},
                 {{"Left", "Left", "Left", "Left"}, 14},
                 {{"Right", "Right", "Right", "Right"}, 15}};

// The picture of one part of SAVE_STATE's binding on a style's controller; null for a button without one.
const uint8_t* bindingImage(int style, int part) {
    static std::map<std::pair<int, int>, uint8_t*> made;
    gx::PromptArt art;
    char labels[2][16];
    if (style == S_KEYBOARD) {
        if (!port_pad_savestate_labels || port_pad_savestate_labels(0, labels) <= part) return nullptr;
        uint8_t*& image = made[{drawnStyle(style), part}];
        std::vector<uint8_t> rgba(size_t(kCell) * kCell * 4);
        if (!image && gx::drawKeyPrompt(s_art, labels[part], kCell, rgba.data()) && (image = (uint8_t*)port_low_alloc(gxImageBytes())))
            toGxImage(std::move(rgba), image);
        return image;
    }
    if (!ownArt(style, art) || !port_pad_savestate_labels || port_pad_savestate_labels(int(art) + 1, labels) <= part)
        return nullptr;
    for (const auto& b : kBindings) {
        if (strcmp(b.label[int(art)], labels[part])) continue;
        uint8_t*& image = made[{drawnStyle(style), b.picture}];
        std::vector<uint8_t> rgba(size_t(kCell) * kCell * 4);
        if (!image && gx::drawPrompt(s_art, art, b.picture, kCell, rgba.data()) && (image = (uint8_t*)port_low_alloc(gxImageBytes())))
            toGxImage(std::move(rgba), image);
        return image;
    }
    return nullptr;
}

// The save state hint's style: the one chosen, or with Original or Automatic
// prompts the device in use, so the keys show for the keyboard and the
// buttons for a controller.
int hintStyle() {
    init();
    const int style = !s_auto && s_fixed != S_GAMECUBE ? s_fixed : s_device != S_KEYBOARD && s_pad > S_GAMECUBE ? s_pad : s_device;
    return style == S_KEYBOARD || drawable(style) ? style : S_XBOX;
}

}  // namespace

namespace gx {

int promptGlyphOf(int chr) { return glyphIndex(chr); }

const uint8_t* promptImage(int glyph, int* style, int* size) {
    const int s = currentStyle();
    if (s == S_GAMECUBE || glyph < 0 || glyph > kPromptPad) return nullptr;
    if (glyph == kPromptPad) {
        PromptArt art;
        if (!ownArt(s, art)) return nullptr;
        static std::vector<uint8_t> pads[S_COUNT];
        std::vector<uint8_t>& pad = pads[s];
        if (pad.empty()) {
            pad.resize(size_t(kPadSize) * kPadSize * 4);
            drawPrompt(s_art, art, kPromptPad, kPadSize, pad.data());
        }
        *style = drawnStyle(s);
        *size = kPadSize;
        return pad.data();
    }
    const Atlas* a = atlas(s);
    if (!a) return nullptr;
    *style = drawnStyle(s);
    *size = kCell;
    return a->rgba[glyph].data();
}

const uint8_t* promptStartImage(int* size) {
    const int style = currentStyle();
    PromptArt art;
    if (!ownArt(style, art)) return nullptr;
    static std::map<int, std::vector<uint8_t>> made;
    const auto [entry, fresh] = made.try_emplace(drawnStyle(style));
    std::vector<uint8_t>& image = entry->second;
    if (fresh) {
        image.resize(size_t(kCell) * kCell * 4);
        if (!drawPrompt(s_art, art, kStartPicture, kCell, image.data())) image.clear();
    }
    *size = kCell;
    return image.empty() ? nullptr : image.data();
}

// The settings menu's choices (gx_settings_extra.cpp), changed while the game runs. Every bind of a
// button picture and every glyph the font draws asks for the style again, so a change shows at the
// next draw. The style is 0 the game's own (GameCube), 1 automatic, then Xbox, PlayStation, Steam
// Deck, Nintendo and keyboard.
int promptsStyle() {
    init();
    if (s_auto) return 1;
    return s_fixed == S_GAMECUBE ? 0 : s_fixed + 1;
}

bool promptsHasStyle(int style) {
    init();
    return style == 1 || (style >= 0 && style <= S_COUNT && drawable(style == 0 ? S_GAMECUBE : style - 1));
}

// False when the style's pictures cannot be read (the old style stays).
bool promptsSetStyle(int style) {
    if (!promptsHasStyle(style)) return false;
    s_auto = style == 1;
    if (style != 1) s_fixed = style == 0 ? S_GAMECUBE : style - 1;
    if (s_auto) logmsg("button prompts: automatic, controllers as %s", s_pad < 0 ? "matched" : kStyleNames[s_pad]);
    else logmsg("button prompts: %s", kStyleNames[s_fixed]);
    return true;
}

// Who drew the pictures, as gx::ButtonArt. It can be chosen while there are pictures to choose:
// a folder's (SMS_BUTTON_PROMPT_DIR) are the player's own.
bool promptsArtAvailable() {
    init();
    return s_dir.empty();
}

int promptsArt() {
    init();
    return int(s_art);
}

bool promptsSetArt(int art) {
    if (art < 0 || art >= kButtonArts) {
        return false;
    }
    init();
    s_art = ButtonArt(art);
    return true;
}

// SMS_NINTENDO_LAYOUT: every controller is printed like Nintendo's.
bool nintendoLayout() {
    static const bool on = [] {
        const char* e = getenv("SMS_NINTENDO_LAYOUT");
        return e && (!strcmp(e, "1") || !strcmp(e, "on") || !strcmp(e, "true"));
    }();
    return on;
}

// SDL_GameControllerType: 5 Switch Pro Controller, 11 to 13 Joy-Cons. SDL reads their buttons by
// their letters already.
bool nintendoController(int sdlType) { return sdlType == 5 || (sdlType >= 11 && sdlType <= 13); }

}  // namespace gx

extern "C" {

// From the GX layer's event loop: the device the player last used, keyboard
// and mouse (controller 0) or a controller with its SDL type and name.
void GXPC_NoteInputDevice(int controller, int sdlType, const char* name) {
    int style = S_KEYBOARD;
    if (controller) {
        // SDL_GameControllerType: 3 PS3, 4 PS4, 7 PS5; Switch controllers, or any other with
        // SMS_NINTENDO_LAYOUT, use Nintendo prompts; the rest Xbox ones.
        // SDL 2 has no Steam Deck type, so the Deck's own controls go by name.
        if (sdlType == 3 || sdlType == 4 || sdlType == 7) style = S_PLAYSTATION;
        else if (name && strstr(name, "Steam Deck")) style = S_STEAMDECK;
        else if (gx::nintendoController(sdlType) || gx::nintendoLayout()) style = S_NINTENDO;
        else style = S_XBOX;
    }
    if (style != s_device) {
        s_device = style;
        if (s_auto) gx::logmsg("button prompts: now %s", kStyleNames[style]);
    }
}

// The device in use for the save state hint (port_savestate.h): 0 keyboard,
// 1 Xbox, 2 PlayStation, 3 Steam Deck, 4 Nintendo.
int GXPC_InputStyle(void) {
    switch (hintStyle()) {
    case S_XBOX: return 1;
    case S_PLAYSTATION: return 2;
    case S_STEAMDECK: return 3;
    case S_NINTENDO: return 4;
    default: return 0;
    }
}

// The style shown now, for text that names buttons (port_button_words.h): 0 the
// game's own, else another; and whether it shows keys rather than a controller.
int GXPC_ButtonPromptStyle(void) { return currentStyle(); }
int GXPC_ButtonPromptsAreKeys(void) { return currentStyle() == S_KEYBOARD; }

// A GX RGBA8 128x128 image with 3 mipmap levels to draw in place of system-font
// character chr, or null to draw the font's own glyph. The codes past a byte,
// PORT_PROMPT_SAVESTATE and the one after it, are SAVE_STATE's binding.
const void* port_button_glyph(int chr) {
    init();
    if (chr == 0x10002) {
        // PORT_PROMPT_PLUS: a white plus, made once
        static uint8_t* plus;
        if (!plus) {
            std::vector<uint8_t> rgba(kCell * kCell * 4, 0);
            for (int y = 0; y < kCell; y++)
                for (int x = 0; x < kCell; x++) {
                    const bool bar = (x >= 16 && x < 112 && y >= 50 && y < 78) || (y >= 16 && y < 112 && x >= 50 && x < 78);
                    if (bar) memset(&rgba[(y * kCell + x) * 4], 255, 4);
                }
            if ((plus = (uint8_t*)port_low_alloc(gxImageBytes()))) toGxImage(std::move(rgba), plus);
        }
        return plus;
    }
    if (chr == 0x10000 || chr == 0x10001) {
        const int style = hintStyle();
        const Atlas* a = atlas(style);
        if (a && a->cells == kCells) return a->tex[kGlyphs + (chr - 0x10000)];
        return bindingImage(style, chr - 0x10000);
    }
    const int g = glyphIndex(chr);
    if (g < 0) return nullptr;
    const int style = currentStyle();
    if (style == S_GAMECUBE) return nullptr;
    const Atlas* a = atlas(style);
    return a ? a->tex[g] : nullptr;
}

}
