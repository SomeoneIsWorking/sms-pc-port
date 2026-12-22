#include "gx_window_art.h"
#include "gx_internal.h"

#include "port_include/port_menu_letters.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <mutex>

#include "third_party/stb_easy_font.h"

extern "C" {
__attribute__((weak)) void* port_disc_archive_file(const char* archive, const char* name, unsigned* size);
__attribute__((weak)) const PortMenuLetter* port_menu_letter(int chr);
__attribute__((weak)) int port_menu_letters_can(const char* text);
}

namespace {

const float kLine = 12.0f / 7;  // a line, in capital heights
const float kNarrow = 0.84f;    // the lettering, as src/menu_draw.cpp has it

unsigned be16(const uint8_t* p) { return unsigned(p[0]) << 8 | p[1]; }
unsigned be32(const uint8_t* p) { return be16(p) << 16 | be16(p + 2); }

// A BFN font of one glyph sheet with its characters in order: how white each pixel is, and the widths.
struct Font {
    std::vector<float> ink;
    int sheetW = 0, sheetH = 0, cellW = 0, cellH = 0, columns = 0, first = 0, last = -1;
    float capTop = 0, cap = 1;  // of an H, in the sheet's pixels
    struct Width {
        int left, advance;
    } widths[256] = {};

    bool ok() const { return !ink.empty(); }
    bool has(int chr) const { return ok() && chr >= first && chr <= last; }
    float at(int cx, int cy, int x, int y) const {
        return x >= 0 && y >= 0 && x < cellW && y < cellH ? ink[size_t(cy + y) * sheetW + cx + x] : 0.0f;
    }
    void cell(int chr, int* cx, int* cy) const {
        *cx = (chr - first) % columns * cellW;
        *cy = (chr - first) / columns * cellH;
    }

    bool load(const char* archive, const char* name) {
        unsigned size = 0;
        uint8_t* file = port_disc_archive_file ? static_cast<uint8_t*>(port_disc_archive_file(archive, name, &size)) : nullptr;
        bool map = false;
        for (unsigned at = 0x20, n; file && at + 32 <= size && (n = be32(file + at + 4)) >= 8 && n <= size - at; at += n) {
            const uint8_t* b = file + at;
            if (!memcmp(b, "MAP1", 4) && be16(b + 8) == 0) {
                first = int(be16(b + 10));
                last = std::min(126, int(be16(b + 12)));
                map = true;
            } else if (!memcmp(b, "WID1", 4) && be16(b + 8) == 0) {
                for (unsigned i = 0; i < 256 && i <= be16(b + 10) && 14 + i * 2 <= n; i++) widths[i] = {b[12 + i * 2], b[13 + i * 2]};
            } else if (!memcmp(b, "GLY1", 4) && !ok()) {
                sheet(b, n);
            }
        }
        free(file);
        if (!map || columns <= 0 || last < 'H' || (last - first) / columns * cellH + cellH > sheetH) ink.clear();
        if (ok()) measure();
        return ok();
    }

private:
    void sheet(const uint8_t* b, unsigned n) {
        const int fmt = int(be16(b + 0x14));  // I4 or IA4
        cellW = int(be16(b + 0x0C)), cellH = int(be16(b + 0x0E)), columns = int(be16(b + 0x16));
        sheetW = int(be16(b + 0x1A)), sheetH = int(be16(b + 0x1C));
        const size_t bytes = size_t(sheetW) * sheetH / (fmt == 0 ? 2 : 1);
        if ((fmt != 0 && fmt != 2) || !bytes || sheetW % 8 || sheetH % 8 || 32 + bytes > n || columns * cellW > sheetW) return;
        ink.assign(size_t(sheetW) * sheetH, 0.0f);
        const uint8_t* p = b + 32;
        const int rows = fmt == 0 ? 8 : 4;
        for (int by = 0; by < sheetH; by += rows)
            for (int bx = 0; bx < sheetW; bx += 8)
                for (int y = 0; y < rows; y++)
                    for (int x = 0; x < 8; x++) {
                        const int v = fmt == 2 ? *p++ & 15 : x % 2 ? *p++ & 15 : *p >> 4;
                        ink[size_t(by + y) * sheetW + bx + x] = v / 15.0f;
                    }
    }
    void measure() {
        int cx, cy, top = cellH, bottom = 0;
        cell('H', &cx, &cy);
        for (int y = 0; y < cellH; y++)
            for (int x = 0; x < cellW; x++)
                if (at(cx, cy, x, y) >= 0.5f) top = std::min(top, y), bottom = std::max(bottom, y + 1);
        if (bottom <= top) {
            ink.clear();
            return;
        }
        capTop = float(top);
        cap = float(bottom - top);
    }
};

Font s_letters, s_signs;
std::once_flag s_loaded;

// The font a character is drawn from: the system font, or the subtitles' where the system font has a button.
const Font* fontOf(int chr) {
    std::call_once(s_loaded, [] {
        s_letters.load("/data/nintendo.szs", "standard_fontex.bfn");
        s_signs.load("/data/subtitle.szs", "demo_font.bfn");
    });
    const Font& f = strchr("#$%+<>@[]{}", chr) ? s_signs : s_letters;
    return f.has(chr) ? &f : s_letters.has('?') ? &s_letters : nullptr;
}

int known(const Font& f, unsigned char chr) { return f.has(chr) ? chr : '?'; }

bool gameFont() { return fontOf('H') != nullptr; }

void easyText(gx::WindowArt& art, float x, float y, const char* s, const uint8_t c[4], float scale) {
    static char buf[64 * 1024];  // 64 bytes a quad
    const int quads = stb_easy_font_print(0, 0, const_cast<char*>(s), nullptr, buf, sizeof buf);
    for (int q = 0; q < quads; q++) {
        const float *a = reinterpret_cast<const float*>(buf + q * 64), *b = reinterpret_cast<const float*>(buf + q * 64 + 32);
        for (int py = int(y + a[1] * scale + 0.5f); py < int(y + b[1] * scale + 0.5f); py++)
            for (int px = int(x + a[0] * scale + 0.5f); px < int(x + b[0] * scale + 0.5f); px++) art.blend(px, py, c, 1.0f);
    }
}

// One character with the font's capitals `cap` high, their tops at y.
void drawChar(gx::WindowArt& art, const Font& f, int chr, float x, float y, float cap, const uint8_t c[4]) {
    int cx, cy;
    f.cell(chr, &cx, &cy);
    const float scale = cap / f.cap, crisp = std::max(1.0f, scale * 0.8f);
    x -= f.widths[chr - f.first].left * scale;
    y -= f.capTop * scale;
    for (int py = int(floorf(y)); py < int(ceilf(y + f.cellH * scale)); py++)
        for (int px = int(floorf(x)); px < int(ceilf(x + f.cellW * scale)); px++) {
            const float sx = (px + 0.5f - x) / scale - 0.5f, sy = (py + 0.5f - y) / scale - 0.5f;
            const int x0 = int(floorf(sx)), y0 = int(floorf(sy));
            const float ax = sx - x0, ay = sy - y0;
            const float v = (f.at(cx, cy, x0, y0) * (1 - ax) + f.at(cx, cy, x0 + 1, y0) * ax) * (1 - ay) +
                            (f.at(cx, cy, x0, y0 + 1) * (1 - ax) + f.at(cx, cy, x0 + 1, y0 + 1) * ax) * ay;
            art.blend(px, py, c, (v - 0.5f) * crisp + 0.5f);
        }
}

float lineWidth(const char* s, size_t n, float cap) {
    float w = 0;
    for (size_t i = 0; i < n; i++)
        if (const Font* f = fontOf(static_cast<unsigned char>(s[i])))
            w += f->widths[known(*f, s[i]) - f->first].advance * cap / f->cap;
    return w;
}

bool lettersCan(const char* s) { return port_menu_letters_can && port_menu_letter && port_menu_letters_can(s); }

float letterAdvance(char c, float cap) {
    const PortMenuLetter* l = c == ' ' ? nullptr : port_menu_letter(static_cast<unsigned char>(c));
    return (l ? l->ink * kNarrow + PORT_MENU_LETTER_GAP : PORT_MENU_LETTER_SPACE) * cap;
}

// The letter's first mipmap that is not needlessly large, as white (0) and alpha (1), bilinear.
struct LetterImage {
    const uint8_t* tex;
    int w, h;
    float at(int x, int y, int alpha) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0;
        const uint8_t* p = tex + (size_t(y / 4 * (w / 4) + x / 4) * 16 + y % 4 * 4 + x % 4) * 2;
        return (alpha ? p[0] : p[1]) / 255.0f;
    }
    float sample(float x, float y, int alpha) const {
        const int x0 = int(floorf(x)), y0 = int(floorf(y));
        const float ax = x - x0, ay = y - y0;
        return (at(x0, y0, alpha) * (1 - ax) + at(x0 + 1, y0, alpha) * ax) * (1 - ay) +
               (at(x0, y0 + 1, alpha) * (1 - ax) + at(x0 + 1, y0 + 1, alpha) * ax) * ay;
    }
};

}  // namespace

namespace gx {

const uint8_t kWindowText[4] = {255, 255, 255, 255}, kWindowDim[4] = {176, 186, 220, 255}, kWindowGold[4] = {255, 230, 90, 255},
              kWindowChosen[4] = {110, 240, 40, 255}, kWindowError[4] = {255, 140, 110, 255};

void WindowArt::blend(int x, int y, const uint8_t c[4], float cover) {
    if (x < 0 || y < 0 || x >= w || y >= h || cover <= 0) return;
    uint8_t* o = &px[(size_t(y) * w + x) * 4];
    const float a = c[3] / 255.0f * std::min(1.0f, cover), under = o[3] / 255.0f * (1 - a), sum = a + under;
    if (sum <= 0) return;
    for (int k = 0; k < 3; k++) o[k] = uint8_t((c[k] * a + o[k] * under) / sum + 0.5f);
    o[3] = uint8_t(sum * 255 + 0.5f);
}

void WindowArt::box(float x0, float y0, float x1, float y1, float r, const uint8_t c[4], float ring) {
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hw = (x1 - x0) / 2, hh = (y1 - y0) / 2;
    r = std::min(r, std::min(hw, hh));
    for (int y = std::max(0, int(y0) - 1); y < std::min(h, int(y1) + 2); y++)
        for (int x = std::max(0, int(x0) - 1); x < std::min(w, int(x1) + 2); x++) {
            const float qx = fabsf(x + 0.5f - cx) - (hw - r), qy = fabsf(y + 0.5f - cy) - (hh - r);
            const float d = hypotf(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
            blend(x, y, c, ring > 0 ? std::min(0.5f - d, d + ring + 0.5f) : 0.5f - d);
        }
}

void WindowArt::window(float x0, float y0, float x1, float y1, float unit) {
    static const uint8_t kFill[4] = {10, 20, 90, 226}, kEdge[4] = {255, 255, 255, 210};
    const float radius = std::min(12 * unit, (y1 - y0) / 2);
    box(x0, y0, x1, y1, radius, kFill);
    box(x0, y0, x1, y1, radius, kEdge, 2 * unit);
}

void WindowArt::text(float x, float y, const char* s, const uint8_t c[4], float cap) {
    if (!gameFont()) {
        easyText(*this, x, y, s, c, cap / 7);
        return;
    }
    const uint8_t shadow[4] = {0, 0, 0, uint8_t(c[3] / 2)};
    for (const char* line = s;;) {
        const size_t n = strcspn(line, "\n");
        for (int pass = 0; pass < 2; pass++) {
            const float off = pass ? 0 : cap * 0.13f;
            float at = x + off;
            for (size_t i = 0; i < n; i++) {
                const Font* f = fontOf(static_cast<unsigned char>(line[i]));
                if (!f) continue;
                const int chr = known(*f, line[i]);
                if (chr != ' ') drawChar(*this, *f, chr, at, y + off, cap, pass ? c : shadow);
                at += f->widths[chr - f->first].advance * cap / f->cap;
            }
        }
        if (!line[n]) return;
        line += n + 1;
        y += cap * kLine;
    }
}

float WindowArt::word(float x, float y, const char* s, const uint8_t c[4], float cap) {
    if (!lettersCan(s)) {
        text(x, y - cap / 2, s, c, cap);
        return gameTextWidth(s, cap);
    }
    const float start = x;
    for (; *s; s++) {
        const PortMenuLetter* l = *s == ' ' ? nullptr : port_menu_letter(static_cast<unsigned char>(*s));
        if (l) {
            LetterImage image = {static_cast<const uint8_t*>(l->tex), l->texW, l->texH};
            const float lw = l->w * cap * kNarrow, lh = l->h * cap;
            for (int m = 1; m < PORT_MENU_LETTER_MIPS && image.h >= 2 * lh; m++) {
                image.tex += size_t(image.w) * image.h * 2;
                image.w /= 2, image.h /= 2;
            }
            const float left = x + l->ink * kNarrow * cap / 2 - lw / 2, top = y - lh / 2;
            for (int py = int(floorf(top)); py < int(ceilf(top + lh)); py++)
                for (int px = int(floorf(left)); px < int(ceilf(left + lw)); px++) {
                    const float sx = (px + 0.5f - left) / lw * image.w - 0.5f, sy = (py + 0.5f - top) / lh * image.h - 0.5f;
                    const float white = image.sample(sx, sy, 0);
                    const uint8_t ink[4] = {uint8_t(c[0] * white), uint8_t(c[1] * white), uint8_t(c[2] * white), c[3]};
                    blend(px, py, ink, image.sample(sx, sy, 1));
                }
        }
        x += letterAdvance(*s, cap);
    }
    return x - start - PORT_MENU_LETTER_GAP * cap;
}

void WindowArt::fade(float alpha) {
    for (size_t i = 3; alpha < 1 && i < px.size(); i += 4) px[i] = uint8_t(px[i] * alpha + 0.5f);
}

float WindowArt::button(float x, float y, int chr, float size) {
    int style = 0, from = 0;
    const uint8_t* image = promptImage(promptGlyphOf(chr), &style, &from);
    if (!image) return 0;
    picture(x, y, image, from, size);
    return size;
}

float WindowArt::startButton(float x, float y, float size) {
    int from = 0;
    const uint8_t* image = promptStartImage(&from);
    if (!image) return 0;
    picture(x, y, image, from, size);
    return size;
}

// A square picture `from` pixels a side, `size` big, centred on y.
void WindowArt::picture(float x, float y, const uint8_t* image, int from, float size) {
    const float step = from / size;
    for (int py = int(floorf(y - size / 2)); py < int(ceilf(y + size / 2)); py++)
        for (int px = int(floorf(x)); px < int(ceilf(x + size)); px++) {
            // the average of the pixels it covers, weighted by alpha
            const float sx = (px - x) * step, sy = (py - (y - size / 2)) * step;
            float sum[4] = {};
            int n = 0;
            for (int iy = int(sy); iy < std::max(int(sy) + 1, int(sy + step)); iy++)
                for (int ix = int(sx); ix < std::max(int(sx) + 1, int(sx + step)); ix++, n++) {
                    if (ix < 0 || iy < 0 || ix >= from || iy >= from) continue;
                    const uint8_t* p = &image[(size_t(iy) * from + ix) * 4];
                    for (int k = 0; k < 3; k++) sum[k] += p[k] * p[3];
                    sum[3] += p[3];
                }
            if (sum[3] <= 0) continue;
            const uint8_t c[4] = {uint8_t(sum[0] / sum[3]), uint8_t(sum[1] / sum[3]), uint8_t(sum[2] / sum[3]), 255};
            blend(px, py, c, sum[3] / (255.0f * n));
        }
}

float gameTextWidth(const char* s, float cap) {
    if (!gameFont()) return stb_easy_font_width(const_cast<char*>(s)) * cap / 7;
    float w = 0;
    for (;;) {
        const size_t n = strcspn(s, "\n");
        w = std::max(w, lineWidth(s, n, cap));
        if (!s[n]) return w;
        s += n + 1;
    }
}

float menuWordWidth(const char* s, float cap) {
    if (!lettersCan(s)) return gameTextWidth(s, cap);
    float w = 0;
    for (; *s; s++) w += letterAdvance(*s, cap);
    return std::max(0.0f, w - PORT_MENU_LETTER_GAP * cap);
}

bool buttonHasPicture(int chr) {
    int style, size;
    return promptImage(promptGlyphOf(chr), &style, &size) != nullptr;
}

bool startHasPicture() {
    int size;
    return promptStartImage(&size) != nullptr;
}

}  // namespace gx
