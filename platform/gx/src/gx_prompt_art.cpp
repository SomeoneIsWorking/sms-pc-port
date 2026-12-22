// The port's own Xbox prompt pictures: port-assets' gamepad-xbox360 SVGs,
// embedded at build time (platform/gx/CMakeLists.txt) and rasterised here.
#include "gx_internal.h"

#include <string.h>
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

// A B X Y, then RB for Z, LT and RT for L and R, the right stick for the C-stick, the controller,
// then what else SAVE_STATE can be bound to (gx_prompts.cpp, kBindings).
const char* const kXboxSvgs[] = {
#include "gx_prompt_svgs.inc"
};
inline constexpr int kXboxSvgCount = int(sizeof kXboxSvgs / sizeof kXboxSvgs[0]);

}  // namespace

namespace gx {

bool drawXboxPrompt(int glyph, int size, uint8_t* rgba) {
    if (glyph < 0 || glyph >= kXboxSvgCount) {
        return false;
    }
    std::string text = kXboxSvgs[glyph];  // nsvgParse writes into its input
    NSVGimage* image = nsvgParse(text.data(), "px", 96.0f);
    NSVGrasterizer* rast = nsvgCreateRasterizer();
    const bool ok = image && rast && image->width > 0.0f;
    if (ok) {
        memset(rgba, 0, size_t(size) * size * 4);
        nsvgRasterize(rast, image, 0.0f, 0.0f, float(size) / image->width, rgba, size, size, size * 4);
    }
    nsvgDeleteRasterizer(rast);
    nsvgDelete(image);
    if (!ok) {
        logmsg("button prompts: port-assets picture %d does not parse", glyph);
    }
    return ok;
}

}  // namespace gx
