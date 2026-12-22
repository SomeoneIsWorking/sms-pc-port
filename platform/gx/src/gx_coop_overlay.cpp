// Split-screen co-op's card (ext/coop, gx_coop_overlay.h): a panel near the
// top of the game's picture, or of a player's view while the screen is split,
// that tells players how to join, leave and take over: a badge in the
// player's colour, a title, up to two lines whose [WORD]s are the
// controller's Start (its picture, or the word in gold where the prompts shown have none), and a bar for a held button or a countdown. Set from
// the game's thread each frame with GXPC_CoopCard; it slides in when its text
// changes and fades out when hidden. Drawn as the port's windows are
// (gx_window_art.h).
#include "gx_coop_overlay.h"
#include "gx_internal.h"
#include "gx_window_art.h"

#include "sms_gx/gx_pc.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace {

const uint8_t kTrack[4] = {255, 255, 255, 60};
const double kFadeIn = 0.2, kFadeOut = 0.3;

std::mutex s_lock;
GXPCCoopCard s_card;  // as last set
bool s_shown;         // a card is set
double s_since;       // when its text last changed (the slide in)
double s_hiddenAt;    // when it was hidden (the fade out)
GXPCCoopCard s_last;  // the last card shown, kept for its fade out

std::vector<uint8_t> s_pixels;

double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool sameText(const GXPCCoopCard& a, const GXPCCoopCard& b) {
    return !strcmp(a.title, b.title) && !strcmp(a.lines[0], b.lines[0]) && !strcmp(a.lines[1], b.lines[1]) &&
           !strcmp(a.badge, b.badge) && a.view == b.view && a.accent == b.accent;
}

// A line's parts: text, and [WORD]s, the name of the controller's Start.
struct Part {
    std::string s;
    bool key;
};
std::vector<Part> parts(const char* line) {
    std::vector<Part> out;
    std::string cur;
    for (const char* p = line; *p; p++) {
        const char* end = *p == '[' ? strchr(p, ']') : nullptr;
        if (end && end > p + 1) {
            if (!cur.empty()) out.push_back({cur, false}), cur.clear();
            out.push_back({std::string(p + 1, end), true});
            p = end;
        } else {
            cur += *p;
        }
    }
    if (!cur.empty()) out.push_back({cur, false});
    return out;
}

// The card's measures, in pixels, for a picture `picH` high.
struct Metrics {
    float unit, title, body, key;  // capital heights
    float button;                  // a button's picture
    float padX, padY, badge, gap, lineGap, titleGap, lineH, keyGap, barH, barGap;
    explicit Metrics(int picH) {
        const float s = picH / 720.0f;
        unit = s;
        title = 16 * s, body = 11 * s, key = 10 * s, button = 24 * s;
        padX = 18 * s, padY = 15 * s, badge = 32 * s, gap = 13 * s;
        titleGap = 10 * s, lineGap = 4 * s;
        lineH = 19 * s, keyGap = 2 * s;  // (beside the text's own spaces)
        barH = 4 * s, barGap = 11 * s;
    }
};

float keyWidth(const Metrics& m, const Part& p) {
    return 2 * m.keyGap + (gx::startHasPicture() ? m.button : gx::menuWordWidth(p.s.c_str(), m.key));
}

float lineWidth(const Metrics& m, const char* line) {
    float w = 0;
    for (const Part& p : parts(line))
        w += p.key ? keyWidth(m, p) : gx::gameTextWidth(p.s.c_str(), m.body);
    return w;
}

void drawLine(gx::WindowArt& art, const Metrics& m, float x, float top, const char* line) {
    const float mid = top + m.lineH / 2;
    for (const Part& p : parts(line)) {
        if (p.key) {
            if (!art.startButton(x + m.keyGap, mid, m.button)) art.word(x + m.keyGap, mid, p.s.c_str(), gx::kWindowGold, m.key);
            x += keyWidth(m, p);
        } else {
            art.text(x, mid - m.body / 2, p.s.c_str(), gx::kWindowText, m.body);
            x += gx::gameTextWidth(p.s.c_str(), m.body);
        }
    }
}

}  // namespace

extern "C" void GXPC_CoopCard(const GXPCCoopCard* card) {
    std::lock_guard<std::mutex> lock(s_lock);
    if (!card) {
        if (s_shown) s_hiddenAt = now();
        s_shown = false;
        return;
    }
    if (!s_shown || !sameText(*card, s_card)) s_since = now();
    s_card = *card;
    s_card.title[sizeof s_card.title - 1] = 0;
    s_card.lines[0][sizeof s_card.lines[0] - 1] = s_card.lines[1][sizeof s_card.lines[1] - 1] = 0;
    s_card.badge[sizeof s_card.badge - 1] = 0;
    s_shown = true;
}

namespace gx {

void coopOverlayRender(int winW, int winH) {
    GXPCCoopCard card;
    double since, hiddenAt;
    bool shown;
    {
        std::lock_guard<std::mutex> lock(s_lock);
        shown = s_shown;
        since = s_since;
        hiddenAt = s_hiddenAt;
        if (shown) s_last = s_card;
        card = s_last;
    }
    if (winW <= 0 || winH <= 0 || (!card.title[0] && !card.lines[0][0])) return;
    const double t = now();
    float alpha = 1, slide = 0;
    if (shown) {
        const float in = float(std::min(1.0, (t - since) / kFadeIn));
        alpha = 1 - (1 - in) * (1 - in);
        slide = (1 - in) * (1 - in) * (1 - in);
    } else {
        const double out = t - hiddenAt;
        if (out >= kFadeOut) return;
        alpha = float(1 - out / kFadeOut);
    }

    // the game's picture, and the part of it the card goes in
    const PresentRect pic = lastPresentRect();
    int rx = 0, ry = 0, rw = winW, rh = winH;
    if (pic.w > 0 && pic.h > 0) rx = pic.x, ry = pic.y, rw = pic.w, rh = pic.h;
    const Metrics m(rh);

    // its size: the badge, then the title over the lines
    const int nLines = (card.lines[0][0] ? 1 : 0) + (card.lines[1][0] ? 1 : 0);
    float textW = menuWordWidth(card.title, m.title);
    for (int i = 0; i < 2; i++)
        if (card.lines[i][0]) textW = std::max(textW, lineWidth(m, card.lines[i]));
    const float textH = m.title + (nLines ? m.titleGap : 0) + nLines * m.lineH + (nLines > 1 ? m.lineGap : 0);
    const bool bar = card.progress >= 0;
    const float bodyH = std::max(m.badge, textH);
    const int w = int(m.padX + m.badge + m.gap + textW + m.padX) + 1;
    const int h = int(m.padY + bodyH + (bar ? m.barGap + m.barH : 0) + m.padY) + 1;
    s_pixels.assign(size_t(w) * h * 4, 0);
    WindowArt art{s_pixels, w, h};
    art.window(0, 0, float(w), float(h), m.unit);

    // the badge: a disc in the player's colour with their number
    const uint8_t accent[4] = {uint8_t(card.accent >> 24), uint8_t(card.accent >> 16), uint8_t(card.accent >> 8), 255};
    const float bx = m.padX, by = m.padY + (bodyH - m.badge) / 2;
    art.box(bx, by, bx + m.badge, by + m.badge, m.badge / 2, accent);
    if (card.badge[0]) art.word(bx + (m.badge - menuWordWidth(card.badge, m.key)) / 2, by + m.badge / 2, card.badge, kWindowText, m.key);

    const float tx = bx + m.badge + m.gap;
    float ty = m.padY + (bodyH - textH) / 2;
    art.word(tx, ty + m.title / 2, card.title, kWindowText, m.title);
    ty += m.title + m.titleGap;
    for (int i = 0; i < 2; i++)
        if (card.lines[i][0]) {
            drawLine(art, m, tx, ty, card.lines[i]);
            ty += m.lineH + m.lineGap;
        }

    // the bar: a held button's progress, or the time left
    if (bar) {
        const float x0 = m.padX, x1 = w - m.padX, y0 = m.padY + bodyH + m.barGap;
        art.box(x0, y0, x1, y0 + m.barH, m.barH / 2, kTrack);
        const float p = std::max(0.0f, std::min(1.0f, card.progress));
        if (p > 0) art.box(x0, y0, x0 + std::max(m.barH, (x1 - x0) * p), y0 + m.barH, m.barH / 2, accent);
    }
    art.fade(alpha);

    // near the top of the game's picture, or of player 2's (or 1's) view
    if (card.view == 1 || card.view == 2) {
        const bool second = card.view == 1;
        if (card.stacked) {
            rh /= 2;
            if (second) ry += rh;
        } else {
            rw /= 2;
            if (second) rx += rw;
        }
    }
    // below the lives (the HUD's top middle) on the whole picture; near the top of player 2's
    // view, and in player 1's below the shared counters (drawn where the game has them)
    const int top = card.view == 1 ? rh / 9 : card.view == 2 ? rh * (card.stacked ? 40 : 36) / 100 : rh * 19 / 100;
    const int x = rx + (rw - w) / 2;
    const int y = ry + top - int(slide * m.padY);
    drawOverlayPanel(OVERLAY_COOP, s_pixels.data(), w, h, x, y, 1, winW, winH);
}

}  // namespace gx
