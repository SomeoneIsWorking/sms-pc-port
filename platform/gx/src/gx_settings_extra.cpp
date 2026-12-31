// The settings menu's options for the screen format, HDR, button prompts and texture packs
// (port_settings.h). Each is a short list of values addressed by index; the options of the picture
// and the window are in gx_settings.cpp. What a change does, and when:
//
//  - Screen Format: the EFB is built again, as wide as the format needs; the game's camera, map screen
//    and title card follow GXPC_GetWidescreen in the same frame (patch live-options-02).
//  - Screen Icons At Edges, HDR (on or off, and its look), the button prompts and HD Textures apply at once.
//  - HD Texture Loading and Shader Warm-up are about what a load does, so they apply from the next
//    area's.
//  - HDR on or off makes or releases the Direct3D swap chain and its OpenGL interop on the spot (hdrEnable and
//    hdrDisable in gx_hdr.cpp). set() runs on the game's thread, the window's, which DXGI needs; the GL thread's
//    share goes through glt::sync. Off, the window swaps by itself again at the V-Sync the menu has now. It is
//    offered where Windows HDR is on for the monitor showing the window, and the options of its look show only
//    while it is on.
//
// Not here, because they cannot be changed while the game runs: the texture packs' folders.
#include "gx_internal.h"
#include "gx_glthread.h"
#include "gx_settings_extra.h"
#include "sms_gx/gx_pc.h"

#include "port_settings.h"

#include <math.h>
#include <stdio.h>
#include <algorithm>
#include <initializer_list>
#include <string>
#include <vector>

using namespace gx;

namespace {

// A list of numbers and the name of each.
struct Values {
    std::vector<float> value;
    std::vector<std::string> name;
};

std::vector<float> steps(float from, float to, float by) {
    std::vector<float> out;
    for (float v = from; v <= to + by * 0.01f; v += by) out.push_back(v);
    return out;
}

// The sorted values of `fixed`, and `now` (what the game started with, which a launcher setting
// need not have made one of them) added in its place; name(v, out, size) writes a value's name.
template <class Name>
Values numbers(const std::vector<float>& fixed, float now, float same, Name name) {
    std::vector<float> v = fixed;
    if (std::none_of(v.begin(), v.end(), [&](float x) { return fabsf(x - now) < same; })) v.push_back(now);
    std::sort(v.begin(), v.end());
    Values out;
    for (float x : v) {
        char text[32];
        name(x, text, sizeof text);
        out.value.push_back(x);
        out.name.push_back(text);
    }
    return out;
}

int nearest(const Values& list, float now) {
    int best = 0;
    for (size_t i = 0; i < list.value.size(); i++)
        if (fabsf(list.value[i] - now) < fabsf(list.value[size_t(best)] - now)) best = int(i);
    return best;
}

int countOf(const Values& list) { return std::max(1, int(list.value.size())); }

const char* nameOf(const Values& list, int i) { return i >= 0 && i < int(list.name.size()) ? list.name[size_t(i)].c_str() : ""; }

void whole(float v, char* out, size_t n) { snprintf(out, n, "%d", int(v + 0.5f)); }

int offOnCount() { return 2; }
const char* offOnName(int i) { return i == 1 ? "On" : i == 0 ? "Off" : ""; }

// ------------------------------------------------------------------ screen format
const float kSameWide = 0.002f;

const Values& wideValues() {
    static Values list;
    static bool built;
    if (!built) {
        built = true;
        // the widths of 16:10, 16:9 and 21:9 over 4:3
        list = numbers({1.0f, 1.2f, 4.0f / 3.0f, 1.75f}, GXPC_GetWidescreen(), kSameWide, [](float v, char* out, size_t n) {
            const auto is = [&](float w) { return fabsf(v - w) < kSameWide; };
            if (v < 1.0f + kSameWide) snprintf(out, n, "Original (4 by 3)");
            else if (is(1.2f)) snprintf(out, n, "16 by 10");
            else if (is(4.0f / 3.0f)) snprintf(out, n, "16 by 9");
            else if (is(1.75f)) snprintf(out, n, "21 by 9");
            else snprintf(out, n, "Wide %.2f", double(v * 4.0f / 3.0f));
        });
    }
    return list;
}

int wideAvailable() { return rendererReady(); }
int wideCount() { return countOf(wideValues()); }
const char* wideName(int i) { return nameOf(wideValues(), i); }
int wideGet() { return nearest(wideValues(), GXPC_GetWidescreen()); }

int wideSet(int i) {
    const Values& list = wideValues();
    if (i < 0 || i >= int(list.value.size())) return 0;
    const float v = list.value[size_t(i)];
    if (fabsf(v - GXPC_GetWidescreen()) < kSameWide) return 1;
    bool ok = true;
    glt::sync([&] { ok = rendererSetWide(v); });
    return ok ? 1 : 0;
}

// ------------------------------------------------------------------ screen icons at the edges
int hudAvailable() { return rendererReady() && GXPC_GetWidescreen() > 1.0f + kSameWide; }
int hudGet() { return rendererHudEdges() ? 1 : 0; }

int hudSet(int i) {
    if (i < 0 || i > 1) return 0;
    rendererSetHudEdges(i == 1);
    return 1;
}

// ------------------------------------------------------------------ HDR
// HDR itself. Offered where Windows HDR is on for the monitor showing the window, and whenever it is on (to turn
// it off). Turning it on can still fail (no Direct3D 11 device, no swap chain for the window): the picture then
// stays as it was and the menu says so.
int hdrToggleAvailable() { return hdrCanEnable(); }
int hdrToggleGet() { return hdrActive() ? 1 : 0; }

int hdrToggleSet(int i) {
    if (i < 0 || i > 1) return 0;
    if ((i == 1) == hdrActive()) return 1;
    if (i == 1) return hdrEnable() ? 1 : 0;
    hdrDisable();
    // the window is OpenGL's to swap again, at the V-Sync the menu has now (changed while HDR presented, it was
    // only kept)
    glt::sync([] { platformSetVsync(platformVsync()); });
    return 1;
}

// The lists are made when HDR is found on, with the values the game started with among them.
struct HdrLists {
    Values paper, peak;
    bool built = false;
};

const HdrLists& hdrLists() {
    static HdrLists lists;
    if (!lists.built && hdrActive()) {
        lists.built = true;
        const HdrLook now = hdrLook();
        lists.paper = numbers(steps(80, 500, 20), now.paperWhite, 0.5f, whole);
        lists.peak = numbers({400, 500, 600, 800, 1000, 1200, 1500, 2000, 2500, 3000, 4000}, now.peak, 0.5f, whole);
    }
    return lists;
}

int hdrAvailable() { return hdrActive(); }
// With calibration on, Windows gives both, and the two below it would change nothing.
int hdrManualAvailable() { return hdrActive() && !hdrLook().calibration; }

// Sets one field of the look, on the GL thread (the frame being presented reads it there).
template <class Apply>
int hdrChange(const Values& list, int i, Apply apply) {
    if (!hdrActive() || i < 0 || i >= int(list.value.size())) return 0;
    const float v = list.value[size_t(i)];
    glt::sync([&] {
        HdrLook look = hdrLook();
        apply(look, v);
        hdrSetLook(look);
    });
    return 1;
}

int calibrationGet() { return hdrLook().calibration ? 1 : 0; }

int calibrationSet(int i) {
    if (!hdrActive() || i < 0 || i > 1) return 0;
    glt::sync([&] {
        HdrLook look = hdrLook();
        look.calibration = i == 1;
        hdrSetLook(look);
    });
    return 1;
}

int paperCount() { return countOf(hdrLists().paper); }
const char* paperName(int i) { return nameOf(hdrLists().paper, i); }
int paperGet() { return nearest(hdrLists().paper, hdrLook().paperWhite); }
int paperSet(int i) {
    return hdrChange(hdrLists().paper, i, [](HdrLook& look, float v) { look.paperWhite = v; });
}

int peakCount() { return countOf(hdrLists().peak); }
const char* peakName(int i) { return nameOf(hdrLists().peak, i); }
int peakGet() { return nearest(hdrLists().peak, hdrLook().peak); }
int peakSet(int i) {
    return hdrChange(hdrLists().peak, i, [](HdrLook& look, float v) { look.peak = v; });
}

// ------------------------------------------------------------------ button prompts
// The styles with pictures, as the list shows them; `fallback` stands for one without.
struct PromptChoices {
    const char* const* names;
    int all;
    bool (*has)(int);
    int fallback;

    int count() const {
        int n = 0;
        for (int i = 0; i < all; i++) n += has(i);
        return n;
    }
    // The style at a place in the list, or -1.
    int at(int place) const {
        for (int i = 0; i < all; i++)
            if (has(i) && place-- == 0) return i;
        return -1;
    }
    int placeOf(int style) const {
        int place = 0;
        for (int i = 0, wanted = has(style) ? style : fallback; i < wanted; i++) place += has(i);
        return place;
    }
    const char* name(int place) const {
        const int i = at(place);
        return i < 0 ? "" : names[i];
    }
};

const char* const kStyleNames[] = {"GameCube", "Auto", "Xbox", "PlayStation", "Steam Deck", "Nintendo", "Keyboard"};
const PromptChoices kStyles = {kStyleNames, 7, promptsHasStyle, 2};

int promptStyleCount() { return kStyles.count(); }
const char* promptStyleName(int i) { return kStyles.name(i); }
int promptStyleGet() { return kStyles.placeOf(promptsStyle()); }
int promptStyleSet(int i) { return promptsSetStyle(kStyles.at(i)) ? 1 : 0; }

const char* const kArtNames[] = {"Kenney", "Zacksly", "Outlined"};
int artAvailable() { return promptsArtAvailable() ? 1 : 0; }
int artCount() { return int(sizeof kArtNames / sizeof kArtNames[0]); }
const char* artName(int i) { return i >= 0 && i < artCount() ? kArtNames[i] : ""; }
int artSet(int i) { return promptsSetArt(i) ? 1 : 0; }

// ------------------------------------------------------------------ texture packs
// Shown where a pack is installed (Mario's look, which the texture index also holds, is not one).
int texturesAvailable() { return rendererReady() && hiresHasPack(); }
int texturesGet() { return hiresActive() ? 1 : 0; }

int texturesSet(int i) {
    if (i < 0 || i > 1) return 0;
    glt::sync([&] { hiresSetActive(i == 1); });
    return 1;
}

const PortSetting kSettings[] = {
    {"widescreen", PORT_SETTINGS_PAGE_DISPLAY, 50, "Screen Format",
     "A wider view, with the menus kept in the middle.", wideAvailable, wideCount,
     wideName, wideGet, wideSet},
    {"hudEdges", PORT_SETTINGS_PAGE_DISPLAY, 55, "Screen Icons At Edges",
     "With a wide view, moves the HUD's counters to the edges of the screen.", hudAvailable, offOnCount, offOnName,
     hudGet, hudSet},
    {"hdr", PORT_SETTINGS_PAGE_DISPLAY, 110, "HDR",
     "Shows the picture in HDR. Needs Windows HDR turned on for this display.", hdrToggleAvailable, offOnCount,
     offOnName, hdrToggleGet, hdrToggleSet},
    {"hdrCalibration", PORT_SETTINGS_PAGE_DISPLAY, 120, "Use Windows HDR Calibration",
     "Paper white and peak brightness from Windows. Off shows both as options.", hdrAvailable, offOnCount,
     offOnName, calibrationGet, calibrationSet},
    {"hdrPaperWhite", PORT_SETTINGS_PAGE_DISPLAY, 130, "Paper White",
     "How bright ordinary whites, menus and text are, in nits.", hdrManualAvailable, paperCount, paperName,
     paperGet, paperSet},
    {"hdrPeak", PORT_SETTINGS_PAGE_DISPLAY, 140, "Peak Brightness",
     "The brightest a highlight can reach, in nits. Best within the display's range.", hdrManualAvailable, peakCount,
     peakName, peakGet, peakSet},
    {"buttonPrompts", PORT_SETTINGS_PAGE_CONTROLS, 30, "Button Prompts",
     "Which buttons the game's text shows. Auto follows the controller last used.", nullptr,
     promptStyleCount, promptStyleName, promptStyleGet, promptStyleSet},
    {"buttonArt", PORT_SETTINGS_PAGE_CONTROLS, 31, "Button Art",
     "Drawn by Kenney (kenney.nl), by Zacksly (CC BY 3.0), or with outlines.", artAvailable,
     artCount, artName, promptsArt, artSet},
    {"textures", PORT_SETTINGS_PAGE_GRAPHICS, 100, "HD Textures",
     "Replaces the game's textures with the HD pack. Needs a lot of video memory.", texturesAvailable,
     offOnCount, offOnName, texturesGet, texturesSet},
};

}  // namespace

extern "C" {

const PortSetting* gx_port_settings_extra(int* count) {
    *count = int(sizeof kSettings / sizeof kSettings[0]);
    return kSettings;
}

}  // extern "C"
