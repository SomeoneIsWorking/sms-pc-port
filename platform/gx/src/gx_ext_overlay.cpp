// Extensions' text in the window (gx_ext_overlay.h), drawn as the port's
// windows are (gx_window_art.h): the notice ("Connecting to 1.2.3.4...") centred near the
// top, the status panel (who is playing) at the right, and the banner (big
// text: a server mod's, a race's countdown and winner) in the middle. Each is
// one or more lines, wrapped to the window; an empty text hides it. And labels
// on the game's picture: the names over other players. The font has ASCII only.
#include "gx_ext_overlay.h"
#include "gx_internal.h"
#include "gx_window_art.h"

#include "sms_gx/gx_pc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <array>
#include <mutex>
#include <string>
#include <vector>

namespace {

const float kLineH = 1.75f;  // a row, in capital heights

struct Panel {
    std::string text;      // set by any thread
    std::string shown;     // what the bitmap holds (GL thread)
    std::vector<uint8_t> pixels;
    int w = 0, h = 0, winH = 0;
};

std::mutex s_lock;
Panel s_panels[GXPC_EXT_OVERLAY_PANELS];

// The names over players: the list as last set (any thread), and each slot's
// bitmap as drawn (GL thread), made again when its text, size or fade changes.
GXPCLabel s_labels[GXPC_MAX_LABELS];
int s_labelCount = 0;
struct LabelBitmap {
    std::string text;
    int picH = 0, fade = -1, w = 0, h = 0;
    std::vector<uint8_t> pixels;
};
LabelBitmap s_labelBitmaps[GXPC_MAX_LABELS];
const int kLabelFades = 16;  // fade steps (a bitmap each)

// A server mod's markers and the colour over the window, as last set (any
// thread), and the markers' bitmaps (GL thread).
GXPCMarker s_markers[GXPC_MAX_MARKERS];
int s_markerCount = 0;
struct MarkerBitmap {
    std::string text;
    int picH = 0, fade = -1, w = 0, h = 0;
    uint32_t rgba = 0;
    std::vector<uint8_t> pixels;
};
MarkerBitmap s_markerBitmaps[GXPC_MAX_MARKERS];
uint32_t s_screen = 0, s_screenShown = 0;

// "#rrggbb " at the start of `line`: its colour into `colour`, and the line without it.
bool lineColour(std::string& line, uint8_t colour[4]) {
    unsigned rgb = 0;
    if (line.size() < 8 || line[0] != '#' || line[7] != ' ' || sscanf(line.c_str() + 1, "%6x", &rgb) != 1) return false;
    colour[0] = uint8_t(rgb >> 16), colour[1] = uint8_t(rgb >> 8), colour[2] = uint8_t(rgb);
    line = line.substr(8);
    return true;
}

// The text's lines, each wrapped at spaces to at most `maxWidth` pixels, capitals `cap` high.
std::vector<std::string> lines(const std::string& text, float maxWidth, float cap) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t nl = text.find('\n', start);
        std::string line = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        while (gx::gameTextWidth(line.c_str(), cap) > maxWidth) {
            size_t cut = line.size();
            // the last space that leaves a line short enough
            while (cut > 0) {
                cut = line.rfind(' ', cut - 1);
                if (cut == std::string::npos || cut == 0) break;
                if (gx::gameTextWidth(line.substr(0, cut).c_str(), cap) <= maxWidth) break;
            }
            if (cut == std::string::npos || cut == 0) break;  // one long word: leave it
            out.push_back(line.substr(0, cut));
            line = line.substr(cut + 1);
        }
        out.push_back(line);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return out;
}

void renderPanel(int index, gx::OverlaySlot slot, int winW, int winH) {
    Panel& p = s_panels[index];
    std::string text;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        text = p.text;
    }
    if (text.empty()) {
        p.shown.clear();
        return;
    }
    const bool banner = index == GXPC_EXT_OVERLAY_BANNER;
    const float u = winH / 720.0f, cap = (banner ? 40 : 13) * u;
    const bool changed = text != p.shown || winH != p.winH;
    if (changed) {
        p.shown = text;
        p.winH = winH;
        // "#rrggbb ": the text's colour, and a line's own
        uint8_t colour[4] = {255, 255, 255, 255};
        std::string body = text;
        lineColour(body, colour);
        std::vector<std::string> rows;
        std::vector<std::array<uint8_t, 4>> rowColours;
        for (size_t start = 0;;) {
            const size_t nl = body.find('\n', start);
            std::string line = body.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
            uint8_t own[4] = {colour[0], colour[1], colour[2], colour[3]};
            lineColour(line, own);
            for (const std::string& r : lines(line, winW * (banner ? 0.8f : 0.7f), cap)) {
                rows.push_back(r);
                rowColours.push_back({{own[0], own[1], own[2], own[3]}});
            }
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
        const float pad = 14 * u;
        float width = 0;
        for (const std::string& r : rows) width = std::max(width, banner ? gx::menuWordWidth(r.c_str(), cap) : gx::gameTextWidth(r.c_str(), cap));
        p.w = int(width + 2 * pad + 4 * u);
        p.h = int(cap * (1 + kLineH * float(rows.size() - 1)) + 2 * pad);
        p.pixels.assign(size_t(p.w) * p.h * 4, 0);
        gx::WindowArt art{p.pixels, p.w, p.h};
        // the banner is the menus' lettering on the picture; the others are windows
        if (!banner) art.window(0, 0, float(p.w), float(p.h), u);
        for (size_t i = 0; i < rows.size(); i++) {
            const float y = pad + float(i) * kLineH * cap;
            if (banner) art.word((p.w - gx::menuWordWidth(rows[i].c_str(), cap)) / 2, y + cap / 2, rows[i].c_str(), rowColours[i].data(), cap);
            else art.text(pad + 2 * u, y, rows[i].c_str(), rowColours[i].data(), cap);
        }
    }
    // the notice centred just below the HUD's top row (the lives), the status
    // panel at the right below the counters, the board at the left across
    // from it (rows count from the top)
    const int margin = winH / 30;
    const int x = index == GXPC_EXT_OVERLAY_STATUS ? winW - p.w - margin
                  : index == GXPC_EXT_OVERLAY_BOARD ? margin
                                                    : (winW - p.w) / 2;
    const int y = banner ? winH * 36 / 100 : index == GXPC_EXT_OVERLAY_NOTICE ? winH * 17 / 100 : winH * 27 / 100;
    gx::drawOverlayPanel(slot, changed ? p.pixels.data() : nullptr, p.w, p.h, x, y, 1, winW, winH);
}

// Text on a dark blue pill.
void tag(std::vector<uint8_t>& px, int& w, int& h, const std::string& text, const uint8_t c[4], float u) {
    const uint8_t kFill[4] = {10, 20, 90, 170};
    const float cap = 11 * u, padX = 9 * u, padY = 6 * u;
    w = int(gx::gameTextWidth(text.c_str(), cap) + 2 * padX);
    h = int(cap + 2 * padY);
    px.assign(size_t(w) * h * 4, 0);
    gx::WindowArt art{px, w, h};
    art.box(0, 0, float(w), float(h), h / 2.0f, kFill);
    art.text(padX, padY, text.c_str(), c, cap);
}

// A name: white on a pill, its bottom centre at the label's
// place, fading out by the label's alpha.
void renderLabels(int winW, int winH) {
    GXPCLabel labels[GXPC_MAX_LABELS];
    int count;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        count = s_labelCount;
        memcpy(labels, s_labels, sizeof labels);
    }
    const gx::PresentRect r = gx::lastPresentRect();
    if (r.w <= 0 || r.h <= 0) return;
    const float u = r.h / 720.0f;
    for (int i = 0; i < count; i++) {
        const GXPCLabel& l = labels[i];
        const int fade = std::max(0, std::min(kLabelFades, int(l.alpha * kLabelFades + 0.5f)));
        if (!fade || !l.text[0]) continue;
        LabelBitmap& b = s_labelBitmaps[i];
        std::string text(l.text, strnlen(l.text, sizeof l.text));
        const bool changed = text != b.text || r.h != b.picH || fade != b.fade;
        if (changed) {
            b.text = text;
            b.picH = r.h;
            b.fade = fade;
            const uint8_t fg[4] = {255, 255, 255, 255};
            tag(b.pixels, b.w, b.h, text, fg, u);
            gx::WindowArt{b.pixels, b.w, b.h}.fade(float(fade) / kLabelFades);
        }
        const int x = r.x + int(l.x * float(r.w)) - b.w / 2;
        const int y = r.y + int(l.y * float(r.h)) - b.h;
        if (x + b.w < 0 || y + b.h < 0 || x > winW || y > winH) continue;
        gx::drawOverlayPanel(gx::OverlaySlot(gx::OVERLAY_EXT_LABEL + i), changed ? b.pixels.data() : nullptr, b.w, b.h, x, y,
                             1, winW, winH);
    }
}

// The markers: a pill as the names have, in the marker's colour, or an arrow
// pointing down at the place; the colour over the window under them.
void renderMarkers(int winW, int winH) {
    GXPCMarker markers[GXPC_MAX_MARKERS];
    int count;
    uint32_t screen;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        count = s_markerCount;
        memcpy(markers, s_markers, sizeof markers);
        screen = s_screen;
    }
    if (screen & 0xFF) {
        static uint8_t px[4];
        const bool changed = screen != s_screenShown;
        px[0] = uint8_t(screen >> 24), px[1] = uint8_t(screen >> 16), px[2] = uint8_t(screen >> 8), px[3] = uint8_t(screen);
        s_screenShown = screen;
        gx::drawOverlayPanel(gx::OVERLAY_EXT_SCREEN, changed ? px : nullptr, 1, 1, 0, 0, std::max(winW, winH), winW, winH);
    }
    const gx::PresentRect r = gx::lastPresentRect();
    if (r.w <= 0 || r.h <= 0) return;
    const float u = r.h / 720.0f;
    for (int i = 0; i < count; i++) {
        const GXPCMarker& m = markers[i];
        const int fade = std::max(0, std::min(kLabelFades, int(m.alpha * kLabelFades + 0.5f)));
        if (!fade) continue;
        MarkerBitmap& b = s_markerBitmaps[i];
        std::string text(m.text, strnlen(m.text, sizeof m.text));
        const bool changed = text != b.text || r.h != b.picH || fade != b.fade || m.rgba != b.rgba;
        if (changed) {
            b.text = text;
            b.picH = r.h;
            b.fade = fade;
            b.rgba = m.rgba;
            const uint8_t fg[4] = {uint8_t(m.rgba >> 24), uint8_t(m.rgba >> 16), uint8_t(m.rgba >> 8), uint8_t((m.rgba & 0xFF) ? (m.rgba & 0xFF) : 255)};
            if (text.empty()) {
                // an arrow pointing down, outlined dark
                const int side = int(20 * u), edgeW = std::max(1, int(2 * u));
                b.w = b.h = side + 2 * edgeW;
                b.pixels.assign(size_t(b.w) * b.h * 4, 0);
                const uint8_t edge[4] = {0, 0, 0, 220};
                for (int y = 0; y < b.h; y++) {
                    const int half = (b.h - y) * b.w / 2 / b.h;
                    gx::overlayFillRect(b.pixels, b.w, b.h, b.w / 2 - half, y, b.w / 2 + half, y + 1, edge);
                    const int inner = half - edgeW;
                    if (inner > 0 && y >= edgeW && y < b.h - edgeW)
                        gx::overlayFillRect(b.pixels, b.w, b.h, b.w / 2 - inner, y, b.w / 2 + inner, y + 1, fg);
                }
            } else {
                tag(b.pixels, b.w, b.h, text, fg, u);
            }
            gx::WindowArt{b.pixels, b.w, b.h}.fade(float(fade) / kLabelFades);
        }
        const int x = r.x + int(m.x * float(r.w)) - b.w / 2;
        const int y = r.y + int(m.y * float(r.h)) - b.h;
        if (x + b.w < 0 || y + b.h < 0 || x > winW || y > winH) continue;
        gx::drawOverlayPanel(gx::OverlaySlot(gx::OVERLAY_EXT_MARKER + i), changed ? b.pixels.data() : nullptr, b.w, b.h, x,
                             y, 1, winW, winH);
    }
}

}  // namespace

extern "C" void GXPC_ExtOverlayMarkers(const GXPCMarker* markers, int count) {
    std::lock_guard<std::mutex> hold(s_lock);
    s_markerCount = markers ? std::max(0, std::min(count, GXPC_MAX_MARKERS)) : 0;
    if (s_markerCount) memcpy(s_markers, markers, sizeof(GXPCMarker) * size_t(s_markerCount));
}

extern "C" void GXPC_ExtOverlayScreen(uint32_t rgba) {
    std::lock_guard<std::mutex> hold(s_lock);
    s_screen = rgba;
}

extern "C" void GXPC_ExtOverlayLabels(const GXPCLabel* labels, int count) {
    std::lock_guard<std::mutex> hold(s_lock);
    s_labelCount = labels ? std::max(0, std::min(count, GXPC_MAX_LABELS)) : 0;
    if (s_labelCount) memcpy(s_labels, labels, sizeof(GXPCLabel) * size_t(s_labelCount));
}

extern "C" void GXPC_ExtOverlaySet(int panel, const char* text) {
    if (panel < 0 || panel >= GXPC_EXT_OVERLAY_PANELS) return;
    std::lock_guard<std::mutex> hold(s_lock);
    s_panels[panel].text = text ? text : "";
}

namespace gx {

void extOverlayClearIf(int panel, const std::string& text) {
    if (panel < 0 || panel >= GXPC_EXT_OVERLAY_PANELS) return;
    std::lock_guard<std::mutex> hold(s_lock);
    if (s_panels[panel].text == text) s_panels[panel].text.clear();
}

void extOverlayRender(int winW, int winH) {
    if (winW <= 0 || winH <= 0) return;
    renderMarkers(winW, winH);  // the colour over the window first: the text stays over it
    renderLabels(winW, winH);
    renderPanel(GXPC_EXT_OVERLAY_NOTICE, OVERLAY_EXT_NOTICE, winW, winH);
    renderPanel(GXPC_EXT_OVERLAY_STATUS, OVERLAY_EXT_STATUS, winW, winH);
    renderPanel(GXPC_EXT_OVERLAY_BANNER, OVERLAY_EXT_BANNER, winW, winH);
    renderPanel(GXPC_EXT_OVERLAY_BOARD, OVERLAY_EXT_BOARD, winW, winH);
}

}  // namespace gx
