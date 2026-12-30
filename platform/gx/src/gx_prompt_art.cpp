// The port's own prompt pictures: port-assets' SVGs,
// embedded at build time (platform/gx/CMakeLists.txt) and rasterised here.
#include "gx_internal.h"

#include <string.h>
#include <algorithm>
#include <string>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
// nanosvg's nsvgParseFromFile compares ftell's size_t with -1l; unused here.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "third_party/nanosvg.h"
#pragma GCC diagnostic pop
#include "third_party/nanosvgrast.h"

namespace {

// Each set: A B X Y, then RB for Z, LT and RT for L and R, the right stick for the C-stick, the controller,
// then what else SAVE_STATE can be bound to (gx_prompts.cpp, kBindings).
const char* const kSvgs[] = {
#include "gx_prompt_svgs.inc"
};
inline constexpr int kSetSize = int(sizeof kSvgs / sizeof kSvgs[0]) / gx::kPromptArts;

}  // namespace

namespace gx {

bool drawSvg(const char* svg, int size, uint8_t* rgba) {
    std::string text = svg;  // nsvgParse writes into its input
    NSVGimage* image = nsvgParse(text.data(), "px", 96.0f);
    NSVGrasterizer* rast = nsvgCreateRasterizer();
    const bool ok = image && rast && image->width > 0.0f;
    if (ok) {
        memset(rgba, 0, size_t(size) * size * 4);
        const float scale = float(size) / std::max(image->width, image->height);
        nsvgRasterize(rast, image, (float(size) - image->width * scale) / 2, (float(size) - image->height * scale) / 2,
                      scale, rgba, size, size, size * 4);
    }
    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);
    return ok;
}

bool drawPrompt(PromptArt art, int glyph, int size, uint8_t* rgba) {
    if (glyph < 0 || glyph >= kSetSize) {
        return false;
    }
    const bool ok = drawSvg(kSvgs[int(art) * kSetSize + glyph], size, rgba);
    if (!ok) {
        logmsg("button prompts: port-assets picture %d does not parse", glyph);
    }
    return ok;
}

}  // namespace gx
