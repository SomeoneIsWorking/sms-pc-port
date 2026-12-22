#include "gx_quit_prompt.h"
#include "gx_internal.h"
#include "gx_window_art.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {

// In 720ths of the window's height (less in a narrow window).
const float kWidth = 520, kHeight = 218;
const float kTitleY = 42, kTitleCap = 25, kBodyY = 78, kBodyCap = 11.5f;
const float kChoiceY = 130, kChoiceCap = 24, kChoiceApart = 170;
const float kLegendY = 188, kLegendCap = 11, kLegendButton = 27;

const char* const kTitle = "QUIT GAME";
const char* const kBody = "Progress since your last save will be lost.";
const char* const kChoices[2] = {"YES", "NO"};

enum { QUIT, CANCEL };  // YES and NO

bool s_visible = false;
bool s_confirmed = false;
int s_selected = CANCEL;  // so the game's Start (Enter) pressed right after a stray Escape does not quit
bool s_heldKey[SDL_NUM_SCANCODES];
bool s_heldButton[SDL_CONTROLLER_BUTTON_MAX];
int s_stick = 0;  // the side the left stick is pushed to

// GL thread: the bitmap last uploaded and what it shows
typedef std::array<int, 3> Shown;
std::vector<uint8_t> s_pixels;
Shown s_shown;
bool s_shownValid = false;

struct Rect {
    int x0, y0, x1, y1;
    bool contains(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

// The window's place, in window pixels, and its units.
struct Layout {
    float unit;
    int width, height, x, y;

    // Around a choice's word, from the window's top left.
    Rect choice(int i) const {
        const float cx = kWidth / 2 + (i ? 0.5f : -0.5f) * kChoiceApart;
        const auto at = [&](float v) { return int(std::lround(v * unit)); };
        return {at(cx - kChoiceApart / 2), at(kChoiceY - kChoiceCap), at(cx + kChoiceApart / 2), at(kChoiceY + kChoiceCap)};
    }
};

Layout layoutFor(int winW, int winH) {
    Layout l;
    l.unit = std::min(winH / 720.0f, winW * 0.94f / kWidth);
    l.width = int(kWidth * l.unit);
    l.height = int(kHeight * l.unit);
    l.x = (winW - l.width) / 2;
    l.y = (winH - l.height) / 2;
    return l;
}

void rasterize(const Layout& l) {
    using namespace gx;
    s_pixels.assign(size_t(l.width) * l.height * 4, 0);
    WindowArt art{s_pixels, l.width, l.height};
    const float u = l.unit, middle = l.width / 2.0f;
    art.window(0, 0, float(l.width), float(l.height), u);
    art.word(middle - menuWordWidth(kTitle, kTitleCap * u) / 2, kTitleY * u, kTitle, kWindowText, kTitleCap * u);
    art.text(middle - gameTextWidth(kBody, kBodyCap * u) / 2, kBodyY * u, kBody, kWindowText, kBodyCap * u);
    for (int i = 0; i < 2; i++) {
        const bool chosen = i == s_selected;
        const float cap = kChoiceCap * u * (chosen ? 1.12f : 1.0f);
        const Rect r = l.choice(i);
        art.word((r.x0 + r.x1 - menuWordWidth(kChoices[i], cap)) / 2, kChoiceY * u, kChoices[i], chosen ? kWindowChosen : kWindowText, cap);
    }
    // the buttons, as in the menus
    const struct {
        int button;
        const char* what;
    } kLegend[2] = {{'@', "SELECT"}, {'#', "BACK"}};
    const float size = kLegendButton * u, gap = 6 * u, apart = 34 * u, cap = kLegendCap * u;
    float wide = apart;
    for (const auto& b : kLegend) wide += (buttonHasPicture(b.button) ? size : 0) + gap + menuWordWidth(b.what, cap);
    float x = middle - wide / 2;
    for (const auto& b : kLegend) {
        x += art.button(x, kLegendY * u, b.button, size) + gap;
        x += art.word(x, kLegendY * u, b.what, kWindowText, cap) + apart;
    }
}

void close() { s_visible = false; }

void pick(int button) {
    if (button == QUIT) s_confirmed = true;
    close();
}

// False for keys that are not the prompt's.
bool menuKey(SDL_Scancode key) {
    switch (key) {
    case SDL_SCANCODE_LEFT:
    case SDL_SCANCODE_RIGHT:
    case SDL_SCANCODE_A:
    case SDL_SCANCODE_D:
    case SDL_SCANCODE_TAB: s_selected ^= 1; return true;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
    case SDL_SCANCODE_SPACE: pick(s_selected); return true;
    case SDL_SCANCODE_Y: pick(QUIT); return true;
    case SDL_SCANCODE_N:
    case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_BACKSPACE: pick(CANCEL); return true;
    default: return false;
    }
}

// Every key pressed while the prompt is open is the prompt's, and so are its
// repeats and its release: Escape held after cancelling must not open the
// prompt again, nor Enter held after it press Start.
bool onKey(const SDL_KeyboardEvent& ev) {
    const SDL_Scancode key = ev.keysym.scancode;
    if (unsigned(key) >= SDL_NUM_SCANCODES) return false;
    if (ev.type == SDL_KEYUP) {
        const bool held = s_heldKey[key];
        s_heldKey[key] = false;
        return held;
    }
    if (ev.repeat) return s_heldKey[key] || s_visible;
    if (!s_visible) return false;
    menuKey(key);
    s_heldKey[key] = true;
    return true;
}

bool onButton(const SDL_ControllerButtonEvent& ev) {
    const int b = ev.button;
    if (b < 0 || b >= SDL_CONTROLLER_BUTTON_MAX) return false;
    if (ev.type == SDL_CONTROLLERBUTTONUP) {
        const bool held = s_heldButton[b];
        s_heldButton[b] = false;
        return held;
    }
    if (!s_visible) return false;
    s_heldButton[b] = true;
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: s_selected ^= 1; break;
    case SDL_CONTROLLER_BUTTON_A: pick(s_selected); break;
    case SDL_CONTROLLER_BUTTON_B:
    case SDL_CONTROLLER_BUTTON_START: pick(CANCEL); break;
    default: break;
    }
    return true;
}

// The left stick; the pad layer sees its movement too, but gives the game none of it meanwhile.
void onAxis(const SDL_ControllerAxisEvent& ev) {
    if (ev.axis != SDL_CONTROLLER_AXIS_LEFTX) return;
    const int side = ev.value > 16000 ? 1 : ev.value < -16000 ? -1 : 0;
    if (s_visible && side && side != s_stick) s_selected = side < 0 ? QUIT : CANCEL;
    s_stick = side;
}

bool onMouse(const SDL_Event& ev) {
    if (!s_visible) return false;
    const bool motion = ev.type == SDL_MOUSEMOTION;
    if (!motion && ev.type != SDL_MOUSEBUTTONDOWN) return true;
    int winW = 0, winH = 0, drawW = 0, drawH = 0;
    if (SDL_Window* window = SDL_GetWindowFromID(motion ? ev.motion.windowID : ev.button.windowID)) {
        SDL_GetWindowSize(window, &winW, &winH);
        SDL_GL_GetDrawableSize(window, &drawW, &drawH);
    }
    if (winW <= 0 || winH <= 0) return true;
    // Events are in window coordinates, the panel in drawable pixels: they differ at high DPI.
    const Layout l = layoutFor(drawW, drawH);
    const int x = (motion ? ev.motion.x : ev.button.x) * drawW / winW - l.x;
    const int y = (motion ? ev.motion.y : ev.button.y) * drawH / winH - l.y;
    for (int i = 0; i < 2; i++) {
        if (!l.choice(i).contains(x, y)) continue;
        s_selected = i;
        if (!motion && ev.button.button == SDL_BUTTON_LEFT) pick(i);
    }
    return true;
}

}  // namespace

namespace gx {

bool quitPromptVisible() { return s_visible; }

void quitPromptOpen() {
    s_visible = true;
    s_selected = CANCEL;
}

bool quitPromptHandleEvent(const SDL_Event& ev) {
    switch (ev.type) {
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        return onKey(ev.key);
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP:
        return onButton(ev.cbutton);
    case SDL_CONTROLLERAXISMOTION:
        onAxis(ev.caxis);
        return false;
    case SDL_MOUSEMOTION:
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    case SDL_MOUSEWHEEL:
        return onMouse(ev);
    default:
        return false;
    }
}

bool quitPromptConfirmed() { return s_confirmed; }

void quitPromptRender(int winW, int winH) {
    if (!s_visible || winW <= 0 || winH <= 0) {
        s_shownValid = false;
        return;
    }
    const Layout l = layoutFor(winW, winH);
    const Shown state{winW, winH, s_selected};
    const bool changed = !s_shownValid || state != s_shown;
    if (changed) {
        rasterize(l);
        s_shown = state;
        s_shownValid = true;
    }
    drawOverlayPanel(OVERLAY_QUIT_PROMPT, changed ? s_pixels.data() : nullptr, l.width, l.height, l.x, l.y, 1, winW, winH);
}

}  // namespace gx
