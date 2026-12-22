// The menus' lettering, letter by letter (port_menu_letters.h).
#include "port_menu_letters.h"
#include "port_letter_art.h"
#include "port_savestate.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <vector>

extern "C" void* port_low_alloc(unsigned long size);
extern "C" void port_log(const char* fmt, ...);
extern "C" __attribute__((weak)) unsigned char* GXPC_TexturePackImage(const void* data, unsigned fmt, unsigned w,
                                                                      unsigned h, int* outW, int* outH);

namespace {

using namespace PortLetterArt;

const unsigned kIA4 = 2, kRGB5A3 = 5;  // GX_TF_*
const int kCap = 64;                   // a capital's height in the pictures made here
const int kOutline = 11;               // the menu words' outline at that size
const int kMargin = 16;                // around the letter, the outline in it
const int kMaxPackScale = 8;

// Word pictures and the letters in them, left to right. The first picture to have a letter gives it.
struct Word {
    const char* archive;
    const char* file;
    const char* letters;
};
const char kOption[] = "/data/option.szs", kGame[] = "/data/game_6.szs";
const Word kWords[] = {
    {kOption, "select_options.bti", "OPTIONS"},        {kOption, "select_rumble.bti", "RUMBLE"},
    {kOption, "select_new.bti", "NEW"},                {kOption, "select_copy.bti", "COPY"},
    {kOption, "select_quit.bti", "QUIT"},              {kOption, "select_off.bti", "OFF"},
    {kOption, "select_erase.bti", "ERASE"},            {kOption, "select_surround.bti", "SURROUND"},
    {kOption, "stage_bianco.bti", "BIANCOHILLS"},      {kOption, "stage_mamma.bti", "GELATOBEACH"},
    {kOption, "stage_mare.bti", "NOKIBAY"},            {kOption, "stage_monte.bti", "PIANTAVILLAGE"},
    {kOption, "stage_dolpictown.bti", "DELFINOPLAZA"}, {kGame, "pause_tx_3.bti", "EXITAREA"},
};

struct Box {
    int x0, y0, x1, y1, count;
    std::vector<int> pixels;
};

std::map<int, PortMenuLetter> s_letters;
bool s_built;

// The separate white shapes of a picture, left to right; specks left out.
std::vector<Box> shapes(const Ink& ink, int scale) {
    std::vector<Box> out;
    std::vector<char> seen(size_t(ink.w) * ink.h, 0);
    for (int start = 0; start < ink.w * ink.h; start++) {
        if (seen[start] || ink.v[start] < 0.5f) continue;
        Box b = {ink.w, ink.h, 0, 0, 0, {}};
        std::vector<int> open(1, start);
        seen[start] = 1;
        while (!open.empty()) {
            const int at = open.back(), x = at % ink.w, y = at / ink.w;
            open.pop_back();
            b.pixels.push_back(at);
            b.x0 = std::min(b.x0, x);
            b.x1 = std::max(b.x1, x + 1);
            b.y0 = std::min(b.y0, y);
            b.y1 = std::max(b.y1, y + 1);
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = x + dx, ny = y + dy, n = ny * ink.w + nx;
                    if (nx < 0 || ny < 0 || nx >= ink.w || ny >= ink.h || seen[n] || ink.v[n] < 0.5f) continue;
                    seen[n] = 1;
                    open.push_back(n);
                }
        }
        b.count = int(b.pixels.size());
        if (b.count > 8 * scale * scale) out.push_back(std::move(b));
    }
    std::sort(out.begin(), out.end(), [](const Box& a, const Box& b) { return a.x0 < b.x0; });
    return out;
}

// One shape of a picture on its own, a pixel of the picture's edge kept round it.
bool alone(const Ink& from, const Box& b, Ink& to) {
    if (!inkNew(to, b.x1 - b.x0 + 2, b.y1 - b.y0 + 2)) return false;
    for (int at : b.pixels)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                const int x = at % from.w + dx, y = at / from.w + dy;
                const float v = from.at(x, y);
                if (v < 0.5f) to(x - b.x0 + 1, y - b.y0 + 1) = v; // a neighbour's own pixels stay out
            }
    for (int at : b.pixels) to(at % from.w - b.x0 + 1, at / from.w - b.y0 + 1) = from.v[at];
    return true;
}

// The letter white in its outline, as a GX IA8 texture with mipmaps. `wide` pixels of ink across.
void add(int chr, const Ink& letter, int wide) {
    if (s_letters.count(chr)) return;
    float* dist = distances(letter);
    if (!dist) return;
    const int w = letter.w, h = letter.h;
    std::vector<float> ia(size_t(w) * h * 2);
    for (int i = 0; i < w * h; i++) {
        ia[i * 2] = letter.v[i];
        ia[i * 2 + 1] = fmaxf(letter.v[i], fminf(1.0f, fmaxf(0.0f, kOutline + 0.5f - dist[i])));
    }
    free(dist);
    size_t bytes = 0;
    for (int l = 0; l < PORT_MENU_LETTER_MIPS; l++) bytes += ia8Bytes(w >> l, h >> l);
    unsigned char* tex = static_cast<unsigned char*>(port_low_alloc(bytes));
    if (!tex) return;
    unsigned char* p = tex;
    int lw = w, lh = h;
    for (int l = 0; l < PORT_MENU_LETTER_MIPS; l++) {
        if (l > 0) {
            // half the size, the white weighted by alpha
            for (int y = 0; y < lh / 2; y++)
                for (int x = 0; x < lw / 2; x++) {
                    float white = 0.0f, alpha = 0.0f;
                    for (int k = 0; k < 4; k++) {
                        const float* q = &ia[size_t((y * 2 + k / 2) * lw + x * 2 + k % 2) * 2];
                        white += q[0] * q[1];
                        alpha += q[1];
                    }
                    ia[size_t(y * (lw / 2) + x) * 2] = alpha > 0.0f ? white / alpha : 0.0f;
                    ia[size_t(y * (lw / 2) + x) * 2 + 1] = alpha / 4.0f;
                }
            lw /= 2;
            lh /= 2;
        }
        for (int by = 0; by < lh; by += 4)
            for (int bx = 0; bx < lw; bx += 4)
                for (int k = 0; k < 16; k++) {
                    const float* q = &ia[size_t((by + k / 4) * lw + bx + k % 4) * 2];
                    *p++ = static_cast<unsigned char>(q[1] * 255.0f + 0.5f);
                    *p++ = static_cast<unsigned char>(q[0] * 255.0f + 0.5f);
                }
    }
    PortMenuLetter out;
    out.tex = tex;
    out.texW = w;
    out.texH = h;
    out.w = float(w) / kCap;
    out.h = float(h) / kCap;
    out.ink = float(wide) / kCap;
    s_letters[chr] = out;
}

// An empty picture with room for `wide` x kCap of ink, a multiple of the smallest mipmap's tiles.
bool canvas(Ink& ink, int wide) {
    const int step = 4 << (PORT_MENU_LETTER_MIPS - 1);
    return inkNew(ink, (wide + 2 * kMargin + step - 1) / step * step, kCap + 2 * kMargin);
}

// A letter from a word's picture at kCap high: bilinear, its edge made crisp again when enlarged.
void addShape(int chr, const Ink& picture, const Box& b) {
    Ink cut = {0, 0, nullptr, nullptr}, big = {0, 0, nullptr, nullptr};
    const float scale = float(kCap) / (b.y1 - b.y0);
    const int wide = std::max(1, int((b.x1 - b.x0) * scale + 0.5f));
    if (alone(picture, b, cut) && canvas(big, wide)) {
        const float left = (big.w - wide) * 0.5f, crisp = std::max(1.0f, scale * 0.7f);
        for (int y = 0; y < big.h; y++)
            for (int x = 0; x < big.w; x++) {
                const float fx = (x + 0.5f - left) / scale + 0.5f, fy = (y + 0.5f - kMargin) / scale + 0.5f;
                const int x0 = int(floorf(fx)), y0 = int(floorf(fy));
                const float ax = fx - x0, ay = fy - y0;
                const float v = (cut.at(x0, y0) * (1 - ax) + cut.at(x0 + 1, y0) * ax) * (1 - ay) +
                                (cut.at(x0, y0 + 1) * (1 - ax) + cut.at(x0 + 1, y0 + 1) * ax) * ay;
                big(x, y) = fminf(1.0f, fmaxf(0.0f, (v - 0.5f) * crisp + 0.5f));
            }
        add(chr, big, wide);
        if (chr == 'U' && !s_letters.count('J')) {
            // no word has a J: the U without most of its left arm
            for (int y = 0; y < kMargin + kCap * 56 / 100; y++)
                for (int x = 0; x < big.w / 2; x++) big(x, y) = 0.0f;
            add('J', big, wide);
        }
    }
    inkFree(cut);
    inkFree(big);
}

// Marks the pictures do not have: boxes in 64ths of a capital, {x, y, w, h}.
void addMark(int chr, int wide, std::initializer_list<std::initializer_list<int>> boxes) {
    Ink ink = {0, 0, nullptr, nullptr};
    if (canvas(ink, wide)) {
        const int left = (ink.w - wide) / 2;
        for (const auto& box : boxes) {
            const int* b = box.begin();
            for (int y = 0; y < b[3]; y++)
                for (int x = 0; x < b[2]; x++) ink(left + b[0] + x, kMargin + b[1] + y) = 1.0f;
        }
        add(chr, ink, wide);
    }
    inkFree(ink);
}

void addWord(const char* archive, const char* file, const char* letters, unsigned fmt) {
    unsigned size = 0;
    unsigned char* data = static_cast<unsigned char*>(port_disc_archive_file(archive, file, &size));
    const Source source = discPicture(data, size, fmt);
    for (int pack = 1; source.img && pack >= 0; pack--) {
        int scale = 1;
        Ink ink = {0, 0, nullptr, nullptr};
        bool ok;
        if (pack) {
            int w = 0, h = 0;
            free(GXPC_TexturePackImage ? GXPC_TexturePackImage(source.img, fmt, source.w, source.h, &w, &h) : nullptr);
            scale = w / source.w;
            ok = scale >= 2 && scale <= kMaxPackScale && decodePack(source, fmt, scale, ink);
        } else {
            ok = fmt == kIA4 ? decodeIA4(source, ink) : decodeRGB5A3(source, ink);
        }
        // another language's picture, or letters that touch, give another number of shapes
        const std::vector<Box> found = ok ? shapes(ink, scale) : std::vector<Box>();
        const bool match = found.size() == strlen(letters);
        for (size_t i = 0; match && i < found.size(); i++) addShape(letters[i], ink, found[i]);
        inkFree(ink);
        if (match) break;
    }
    free(data);
}

void build() {
    if (s_built) return;
    s_built = true;
    for (const Word& word : kWords) addWord(word.archive, word.file, word.letters, kIA4);
    for (int digit = 0; digit < 10; digit++) {
        char file[32];
        const char letter[2] = {char('0' + digit), 0};
        snprintf(file, sizeof file, "coin_number_%d.bti", digit);
        addWord(kGame, file, letter, kRGB5A3);
    }
    addMark('-', 26, {{0, 26, 26, 13}});
    addMark('.', 14, {{0, 50, 14, 14}});
    addMark(':', 14, {{0, 14, 14, 14}, {0, 44, 14, 14}});
    port_log("[menu] lettering: %d characters from the disc's words\n", int(s_letters.size()));
}

}  // namespace

extern "C" const PortMenuLetter* port_menu_letter(int chr) {
    build();
    if (chr >= 'a' && chr <= 'z') chr -= 'a' - 'A';
    const auto it = s_letters.find(chr);
    return it == s_letters.end() ? nullptr : &it->second;
}

extern "C" int port_menu_letters_can(const char* text) {
    for (; *text; text++)
        if (*text != ' ' && !port_menu_letter(static_cast<unsigned char>(*text))) return 0;
    return 1;
}
