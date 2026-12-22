#include "gx_bug_report_form.h"
#include "gx_internal.h"
#include "gx_window_art.h"
#include "sms_gx/gx_pc.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

// In 720ths of the window's height (less in a narrow window).
const float kWidth = 700, kPad = 26, kTitleH = 58, kLineH = 21, kFieldPad = 9, kButtonH = 40, kFooterH = 34;
const float kTitleCap = 22, kCap = 11.5f, kButtonCap = 17, kHintCap = 9, kButtonW = 180;
const int kTextLines = 8;
const size_t kTextMax = 2000;
const double kBlinkSeconds = 0.5;

const char* const kTitle = "FEEDBACK";
const char* const kTextLabel = "What went wrong, or what would you change?";
const char* const kNote = "The picture, where you are and a save state go with it.";
const char* const kHint = "Tab: next     Enter: send     Shift+Enter: new line     Esc: cancel";
const char* const kDoneHint = "Enter: close";
const char* const kButtons[2] = {"SEND", "CANCEL"};

const uint8_t kField[4] = {4, 8, 44, 255};
const uint8_t kFieldEdge[4] = {110, 126, 190, 255};

enum Focus { TEXT, SEND, CANCEL, FOCUS_COUNT };
enum Phase { CLOSED, EDITING, DONE };

struct Form {
    Phase phase = CLOSED;
    bool sent = false;  // Send pressed, not yet taken by GXPC_BugReportFormStep
    Focus focus = TEXT;
    std::string where, text;
    bool doneOk = false;
    std::string doneMessage;
    Uint32 openedTicks = 0;
    bool textInputWasActive = false;
    int version = 0;  // bumped on every change the picture shows
};
Form s_form;
bool s_heldKey[SDL_NUM_SCANCODES];
bool s_heldButton[SDL_CONTROLLER_BUTTON_MAX];

// GL thread: the bitmap last uploaded and what it shows
struct Shown {
    int winW, winH, version;
    bool caret;
    bool operator!=(const Shown& o) const { return winW != o.winW || winH != o.winH || version != o.version || caret != o.caret; }
};
std::vector<uint8_t> s_pixels;
Shown s_shown;
bool s_shownValid = false;

struct Rect {
    int x0, y0, x1, y1;
    bool contains(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

// Rows, top down.
float whereTop() { return kTitleH; }
float labelTop() { return whereTop() + kLineH + 6; }
float textTop() { return labelTop() + kLineH + 2; }
float textBottom() { return textTop() + kTextLines * kLineH + 2 * kFieldPad; }
float noteTop() { return textBottom() + 6; }
float buttonsTop() { return noteTop() + kLineH + 4; }
float footerTop() { return buttonsTop() + kButtonH; }
float doneButtonsTop() { return whereTop() + 5 * kLineH + 14; }
float panelHeight() { return (s_form.phase == DONE ? doneButtonsTop() + kButtonH : footerTop()) + kFooterH; }

// The window's place, in window pixels, and its units.
struct Layout {
    float unit;
    int width, height, x, y;

    int at(float v) const { return int(std::lround(v * unit)); }
    Rect band(float top, float h) const { return {at(kPad), at(top), width - at(kPad), at(top + h)}; }
    Rect text() const { return band(textTop(), textBottom() - textTop()); }
    Rect button(int i, float top, int count) const {
        const float x0 = (kWidth - count * kButtonW) / 2 + i * kButtonW;
        return {at(x0), at(top), at(x0 + kButtonW), at(top + kButtonH)};
    }
};

Layout layoutFor(int winW, int winH) {
    Layout l;
    l.unit = std::min({winH / 720.0f, winW * 0.96f / kWidth, winH * 0.96f / panelHeight()});
    l.width = l.at(kWidth);
    l.height = l.at(panelHeight());
    l.x = (winW - l.width) / 2;
    l.y = (winH - l.height) / 2;
    return l;
}

// `text` broken into lines no wider than `maxW` pixels with capitals `cap` high, at spaces where it can and at its
// own line breaks.
std::vector<std::string> wrap(const std::string& text, float maxW, float cap) {
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (c == '\n') {
            lines.emplace_back();
            continue;
        }
        std::string& line = lines.back();
        line += c;
        if (gx::gameTextWidth(line.c_str(), cap) <= maxW) continue;
        const size_t space = line.rfind(' ');
        std::string rest = space != std::string::npos && space > 0 ? line.substr(space + 1) : std::string(1, c);
        line.erase(line.size() - (space != std::string::npos && space > 0 ? rest.size() + 1 : 1));
        lines.push_back(rest);
    }
    return lines;
}

// The end of `text` that fits in `maxW` pixels.
std::string tailThatFits(const std::string& text, float maxW, float cap) {
    size_t start = 0;
    while (start < text.size() && gx::gameTextWidth(text.c_str() + start, cap) > maxW) start++;
    return text.substr(start);
}

bool hasText() { return s_form.text.find_first_not_of(" \n") != std::string::npos; }

void rasterize(const Layout& l, bool caret) {
    using namespace gx;
    s_pixels.assign(size_t(l.width) * l.height * 4, 0);
    WindowArt art{s_pixels, l.width, l.height};
    const float u = l.unit, cap = kCap * u, middle = l.width / 2.0f, left = kPad * u;
    // a row's text, in the middle of its height
    auto row = [&](float x, float top, const std::string& s, const uint8_t c[4]) { art.text(x, (top + kLineH / 2) * u - cap / 2, s.c_str(), c, cap); };
    auto field = [&](const Rect& r, bool focused) {
        const float x0 = float(r.x0), y0 = float(r.y0), x1 = float(r.x1), y1 = float(r.y1);
        art.box(x0, y0, x1, y1, 7 * u, kField);
        art.box(x0, y0, x1, y1, 7 * u, focused ? kWindowGold : kFieldEdge, (focused ? 2.5f : 1.5f) * u);
    };
    auto button = [&](const Rect& r, const char* label, bool chosen, bool enabled) {
        const float size = kButtonCap * u * (chosen ? 1.12f : 1.0f);
        art.word((r.x0 + r.x1 - menuWordWidth(label, size)) / 2, (r.y0 + r.y1) / 2.0f, label, !enabled ? kWindowDim : chosen ? kWindowChosen : kWindowText, size);
    };
    auto hint = [&](const char* s, float top) {
        art.text(middle - gameTextWidth(s, kHintCap * u) / 2, (top + kFooterH / 2 - kHintCap / 2) * u, s, kWindowDim, kHintCap * u);
    };

    art.window(0, 0, float(l.width), float(l.height), u);
    const char* title = s_form.phase != DONE ? kTitle : s_form.doneOk ? "FEEDBACK SAVED" : "FEEDBACK NOT SAVED";
    art.word(middle - menuWordWidth(title, kTitleCap * u) / 2, kTitleH / 2 * u, title, kWindowText, kTitleCap * u);
    row(left, whereTop(), tailThatFits(s_form.where, l.width - 2 * left, cap), kWindowDim);

    if (s_form.phase == DONE) {
        const std::vector<std::string> lines = wrap(s_form.doneMessage, l.width - 2 * left, cap);
        for (size_t i = 0; i < lines.size() && i < 4; i++) row(left, whereTop() + kLineH * float(i + 1) + 6, lines[i], s_form.doneOk ? kWindowText : kWindowError);
        button(l.button(0, doneButtonsTop(), 1), "OK", true, true);
        hint(kDoneHint, doneButtonsTop() + kButtonH);
        return;
    }
    const float inner = kFieldPad * u;
    row(left, labelTop(), kTextLabel, kWindowText);
    const Rect area = l.text();
    field(area, s_form.focus == TEXT);
    std::vector<std::string> lines = wrap(s_form.text, area.x1 - area.x0 - 2 * inner - cap, cap);
    if (s_form.focus == TEXT && caret) lines.back() += "_";
    const size_t first = lines.size() > size_t(kTextLines) ? lines.size() - kTextLines : 0;
    for (size_t i = first; i < lines.size(); i++) row(area.x0 + inner, textTop() + kFieldPad + kLineH * float(i - first), lines[i], kWindowText);

    row(left, noteTop(), kNote, kWindowDim);
    button(l.button(0, buttonsTop(), 2), kButtons[0], s_form.focus == SEND, hasText());
    button(l.button(1, buttonsTop(), 2), kButtons[1], s_form.focus == CANCEL, true);
    hint(kHint, footerTop());
}

void changed() { s_form.version++; }

void close() {
    s_form.phase = CLOSED;
    if (!s_form.textInputWasActive) SDL_StopTextInput();
    changed();
}

void focusOn(Focus f) {
    s_form.focus = f;
    changed();
}

void send() {
    if (!hasText()) {
        focusOn(TEXT);
        return;
    }
    s_form.sent = true;
}

void activate() {
    if (s_form.phase == DONE) {
        close();
        return;
    }
    if (s_form.focus == CANCEL) close();
    else send();
}

bool editing() { return s_form.phase == EDITING && s_form.focus == TEXT; }

// Printable ASCII and line breaks only: what gx_window_art.h's text has.
void type(const char* utf8) {
    if (!editing()) return;
    for (const char* p = utf8; *p; p++)
        if (((*p >= 32 && *p < 127) || *p == '\n') && s_form.text.size() < kTextMax) s_form.text += *p;
    changed();
}

void paste() {
    if (!editing()) return;
    char* clip = SDL_GetClipboardText();
    if (!clip) return;
    type(clip);
    SDL_free(clip);
}

void menuKey(const SDL_Keysym& key) {
    const bool shift = (key.mod & KMOD_SHIFT) != 0;
    switch (key.scancode) {
    case SDL_SCANCODE_ESCAPE: close(); return;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        if (editing() && shift) type("\n");
        else activate();
        return;
    case SDL_SCANCODE_TAB:
        if (s_form.phase == EDITING) focusOn(Focus((s_form.focus + (shift ? FOCUS_COUNT - 1 : 1)) % FOCUS_COUNT));
        return;
    case SDL_SCANCODE_BACKSPACE:
        if (editing() && !s_form.text.empty()) {
            s_form.text.pop_back();
            changed();
        }
        return;
    case SDL_SCANCODE_LEFT:
    case SDL_SCANCODE_RIGHT:
        if (s_form.phase == EDITING && (s_form.focus == SEND || s_form.focus == CANCEL)) focusOn(s_form.focus == SEND ? CANCEL : SEND);
        return;
    case SDL_SCANCODE_SPACE:
        if (s_form.phase == EDITING && (s_form.focus == SEND || s_form.focus == CANCEL)) activate();
        return;
    case SDL_SCANCODE_V:
        if (key.mod & KMOD_CTRL) paste();
        return;
    default: return;
    }
}

// Every key pressed while the form is open is the form's, and so are its
// repeats and its release; a key held from before it opened (the report key
// itself) is released to the game.
bool onKey(const SDL_KeyboardEvent& ev) {
    const SDL_Scancode key = ev.keysym.scancode;
    if (unsigned(key) >= SDL_NUM_SCANCODES) return false;
    if (ev.type == SDL_KEYUP) {
        const bool held = s_heldKey[key];
        s_heldKey[key] = false;
        return held;
    }
    if (s_form.phase == CLOSED) return false;
    s_heldKey[key] = true;
    menuKey(ev.keysym);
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
    if (s_form.phase == CLOSED) return false;
    s_heldButton[b] = true;
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
        if (s_form.phase == EDITING) focusOn(Focus((s_form.focus + FOCUS_COUNT - 1) % FOCUS_COUNT));
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        if (s_form.phase == EDITING) focusOn(Focus((s_form.focus + 1) % FOCUS_COUNT));
        break;
    case SDL_CONTROLLER_BUTTON_A: activate(); break;
    case SDL_CONTROLLER_BUTTON_B:
    case SDL_CONTROLLER_BUTTON_START: close(); break;
    default: break;
    }
    return true;
}

bool onMouse(const SDL_Event& ev) {
    if (ev.type != SDL_MOUSEBUTTONDOWN || ev.button.button != SDL_BUTTON_LEFT) return true;
    int winW = 0, winH = 0, drawW = 0, drawH = 0;
    if (SDL_Window* window = SDL_GetWindowFromID(ev.button.windowID)) {
        SDL_GetWindowSize(window, &winW, &winH);
        SDL_GL_GetDrawableSize(window, &drawW, &drawH);
    }
    if (winW <= 0 || winH <= 0) return true;
    // Events are in window coordinates, the panel in drawable pixels: they differ at high DPI.
    const Layout l = layoutFor(drawW, drawH);
    const int x = ev.button.x * drawW / winW - l.x, y = ev.button.y * drawH / winH - l.y;
    if (s_form.phase == DONE) {
        if (l.button(0, doneButtonsTop(), 1).contains(x, y)) close();
        return true;
    }
    if (l.text().contains(x, y)) focusOn(TEXT);
    else if (l.button(0, buttonsTop(), 2).contains(x, y)) {
        focusOn(SEND);
        send();
    } else if (l.button(1, buttonsTop(), 2).contains(x, y)) close();
    return true;
}

}  // namespace

namespace gx {

bool bugReportFormVisible() { return s_form.phase != CLOSED; }

bool bugReportFormHandleEvent(const SDL_Event& ev) {
    switch (ev.type) {
    case SDL_KEYDOWN:
    case SDL_KEYUP: return onKey(ev.key);
    case SDL_TEXTINPUT:
        if (s_form.phase == CLOSED) return false;
        // the report key's own letter, queued before the form opened, is not typed
        if (!SDL_TICKS_PASSED(ev.text.timestamp, s_form.openedTicks)) return true;
        type(ev.text.text);
        return true;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP: return onButton(ev.cbutton);
    case SDL_MOUSEMOTION:
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    case SDL_MOUSEWHEEL: return s_form.phase != CLOSED && onMouse(ev);
    default: return false;
    }
}

void bugReportFormRender(int winW, int winH) {
    if (s_form.phase == CLOSED || winW <= 0 || winH <= 0) {
        s_shownValid = false;
        return;
    }
    const Layout l = layoutFor(winW, winH);
    const bool caret = std::fmod(monoSeconds(), 2 * kBlinkSeconds) < kBlinkSeconds;
    const Shown state{winW, winH, s_form.version, caret};
    const bool redraw = !s_shownValid || state != s_shown;
    if (redraw) {
        rasterize(l, caret);
        s_shown = state;
        s_shownValid = true;
    }
    drawOverlayPanel(OVERLAY_BUG_REPORT, redraw ? s_pixels.data() : nullptr, l.width, l.height, l.x, l.y, 1, winW, winH);
}

}  // namespace gx

extern "C" {

int GXPC_BugReportFormOpen(const char* where) {
    if (!gx::windowOpen()) return 0;
    s_form = Form();
    s_form.phase = EDITING;
    s_form.where = where ? where : "";
    s_form.openedTicks = SDL_GetTicks();
    s_form.textInputWasActive = SDL_IsTextInputActive();
    SDL_StartTextInput();
    gx::menusChanged();
    return 1;
}

int GXPC_BugReportFormStep(void) {
    gx::heldPresent();
    if (s_form.phase == CLOSED) {
        gx::heldPresentEnd();
        return GXPC_BUG_FORM_CLOSED;
    }
    if (s_form.sent) {
        s_form.sent = false;
        return GXPC_BUG_FORM_SEND;
    }
    return GXPC_BUG_FORM_EDITING;
}

void GXPC_BugReportFormText(char* text, int cap) { snprintf(text, size_t(cap), "%s", s_form.text.c_str()); }

void GXPC_BugReportFormDone(int ok, const char* message) {
    s_form.phase = DONE;
    s_form.doneOk = ok != 0;
    s_form.doneMessage = message ? message : "";
    changed();
}

}  // extern "C"
