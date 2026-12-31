// The port's own prompt pictures: port-assets' SVGs,
// embedded at build time (platform/gx/CMakeLists.txt) and rasterised here.
#include "gx_internal.h"

#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
// nanosvg's nsvgParseFromFile compares ftell's size_t with -1l; unused here.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "third_party/nanosvg.h"
#pragma GCC diagnostic pop
#include "third_party/nanosvgrast.h"

namespace {

// Each set, in the order of ButtonArt and in it of PromptArt: A B X Y, then RB for Z, LT and RT for L and R, the right stick for the C-stick, the controller,
// then what else SAVE_STATE can be bound to (gx_prompts.cpp, kBindings).
const char* const kSvgs[] = {
#include "gx_prompt_svgs.inc"
};
inline constexpr int kSetSize = int(sizeof kSvgs / sizeof kSvgs[0]) / (gx::kButtonArts * gx::kPromptArts);

// The packs' pictures leave a border: this much larger, the widest used still fits.
inline constexpr float kPackZoom = 64.0f / 60.0f;
inline constexpr int kGround[3] = {0x18, 0x1A, 0x20};
inline constexpr float kRim = 0.0275f;  // of the picture's side

bool rasterize(const char* svg, int size, float zoom, uint8_t* rgba) {
    std::string text = svg;  // nsvgParse writes into its input
    NSVGimage* image = nsvgParse(text.data(), "px", 96.0f);
    NSVGrasterizer* rast = nsvgCreateRasterizer();
    const bool ok = image && rast && image->width > 0.0f;
    if (ok) {
        memset(rgba, 0, size_t(size) * size * 4);
        const float scale = zoom * float(size) / std::max(image->width, image->height);
        nsvgRasterize(rast, image, (float(size) - image->width * scale) / 2, (float(size) - image->height * scale) / 2,
                      scale, rgba, size, size, size * 4);
    }
    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);
    return ok;
}

// The pixels around the drawing, found from the edges inwards; its marks are not among them.
std::vector<bool> outsideOf(const std::vector<uint8_t>& rgba, int size) {
    std::vector<bool> outside(size_t(size) * size);
    std::vector<int> open;
    const auto visit = [&](int x, int y) {
        const int at = y * size + x;
        if (x < 0 || y < 0 || x >= size || y >= size || outside[at] || rgba[size_t(at) * 4 + 3] > 127) {
            return;
        }
        outside[at] = true;
        open.push_back(at);
    };
    for (int i = 0; i < size; i++) {
        visit(i, 0), visit(i, size - 1), visit(0, i), visit(size - 1, i);
    }
    while (!open.empty()) {
        const int x = open.back() % size, y = open.back() / size;
        open.pop_back();
        visit(x - 1, y), visit(x + 1, y), visit(x, y - 1), visit(x, y + 1);
    }
    return outside;
}

}  // namespace

namespace gx {

bool drawSvg(const char* svg, int size, uint8_t* rgba) { return rasterize(svg, size, 1.0f, rgba); }

bool drawOnGround(const char* svg, int size, uint8_t* rgba) {
    const int fine = size * 2, rim = int(float(fine) * kRim + 0.5f);
    std::vector<uint8_t> drawn(size_t(fine) * fine * 4);
    if (!rasterize(svg, fine, kPackZoom, drawn.data())) {
        return false;
    }
    const std::vector<bool> outside = outsideOf(drawn, fine);
    std::vector<bool> ground(outside.size());
    const auto isOutside = [&](int x, int y) { return x >= 0 && y >= 0 && x < fine && y < fine && outside[size_t(y) * fine + x]; };
    for (int y = 0; y < fine; y++) {
        for (int x = 0; x < fine; x++) {
            if (outside[size_t(y) * fine + x]) {
                continue;
            }
            const bool edge = isOutside(x - 1, y) || isOutside(x + 1, y) || isOutside(x, y - 1) || isOutside(x, y + 1);
            const int reach = edge ? rim : 0;
            for (int gy = std::max(0, y - reach); gy <= std::min(fine - 1, y + reach); gy++) {
                for (int gx = std::max(0, x - reach); gx <= std::min(fine - 1, x + reach); gx++) {
                    if ((gx - x) * (gx - x) + (gy - y) * (gy - y) <= reach * reach) {
                        ground[size_t(gy) * fine + gx] = true;
                    }
                }
            }
        }
    }
    for (size_t i = 0; i < ground.size(); i++) {
        if (!ground[i]) {
            continue;
        }
        uint8_t* p = &drawn[i * 4];
        for (int c = 0; c < 3; c++) {
            p[c] = uint8_t((p[c] * p[3] + kGround[c] * (255 - p[3])) / 255);
        }
        p[3] = 255;
    }
    const std::vector<uint8_t> out = halved(drawn, fine);
    std::copy(out.begin(), out.end(), rgba);
    return true;
}

std::vector<uint8_t> halved(const std::vector<uint8_t>& in, int size) {
    const int half = size / 2;
    std::vector<uint8_t> out(size_t(half) * half * 4);
    for (int y = 0; y < half; y++)
        for (int x = 0; x < half; x++) {
            int sum[4] = {};
            for (int k = 0; k < 4; k++) {
                const uint8_t* p = &in[((y * 2 + k / 2) * size + x * 2 + k % 2) * 4];
                for (int c = 0; c < 3; c++) sum[c] += p[c] * p[3];
                sum[3] += p[3];
            }
            uint8_t* q = &out[(y * half + x) * 4];
            for (int c = 0; c < 3 && sum[3]; c++) q[c] = uint8_t(sum[c] / sum[3]);
            q[3] = uint8_t(sum[3] / 4);
        }
    return out;
}

bool drawPrompt(ButtonArt by, PromptArt art, int glyph, int size, uint8_t* rgba) {
    if (glyph < 0 || glyph >= kSetSize) {
        return false;
    }
    const char* svg = kSvgs[(int(by) * kPromptArts + int(art)) * kSetSize + glyph];
    const bool ok = by == ButtonArt::Outlined || glyph == kPromptPad ? drawSvg(svg, size, rgba) : drawOnGround(svg, size, rgba);
    if (!ok) {
        logmsg("button prompts: port-assets picture %d does not parse", glyph);
    }
    return ok;
}

}  // namespace gx
