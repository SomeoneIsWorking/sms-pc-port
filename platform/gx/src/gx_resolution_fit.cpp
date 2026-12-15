// The internal resolution that fits the picture as it is on screen, for FSR 1 and NIS's modes
// (gx_platform.cpp) and the Auto resolution.
#include "gx_internal.h"
#include "sms_gx/gx_pc.h"

#include <algorithm>

namespace gx {

bool upscalingFilter(int filter) {
    return filter == 3 || filter == 4;
}

float fitScale(float ratio, float outW, float outH, bool stretch, float* picWidth) {
    const float wide = GXPC_GetWidescreen();
    const float aspect = 4.0f / 3.0f * wide;
    const float picW = stretch ? outW : std::min(outW, outH * aspect);
    if (picWidth) {
        *picWidth = picW;
    }
    return std::max(1.0f, std::min(8.0f, picW / (640.0f * wide * ratio)));
}

}  // namespace gx
