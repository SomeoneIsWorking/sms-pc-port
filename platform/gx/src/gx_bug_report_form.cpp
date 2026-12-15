#include "gx_bug_report_form.h"
#include "gx_internal.h"
#include "sms_gx/gx_pc.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

// Layout units, except kCapH: stb_easy_font's capitals are 7 font pixels high.
const int kCapH = 7;
const int kWidth = 330;
const int kPad = 8, kTitleH = 17, kLineH = 13, kFieldH = 15, kButtonH = 17, kFooterH = 18;
const int kDetailLines = 5;
const int kButtonW = 60, kButtonGap = 12;
const float kSizeScale = 1.20f;  // as the quit prompt's
const size_t kSummaryMax = 120, kDetailsMax = 2000;
const double kBlinkSeconds = 0.5;
const double kStepSeconds = 1.0 / 60;

const char* const kTitle = "Report a bug";
const char* const kSummaryLabel = "What went wrong?";
const char* const kDetailsLabel = "Details (optional)";
const char* const kNote = "The picture, where you are and a save state go with it.";
const char* const kHint = "Tab next   Enter send   Shift+Enter new line   Esc cancel";
const char* const kDoneHint = "Enter or Esc close";
const char* const kButtons[2] = {"Send", "Cancel"};

const uint8_t kPanelBg[4] = {15, 15, 15, 240};
const uint8_t kLine[4] = {80, 80, 92, 240};
const uint8_t kTitleBg[4] = {41, 74, 122, 255};
const uint8_t kText[4] = {255, 255, 255, 255};
const uint8_t kTextDim[4] = {128, 128, 128, 255};
const uint8_t kField[4] = {32, 32, 38, 255};
const uint8_t kButton[4] = {29, 47, 73, 240};
const uint8_t kButtonSelected[4] = {52, 96, 150, 255};
const uint8_t kAccent[4] = {66, 150, 250, 255};
const uint8_t kError[4] = {240, 110, 100, 255};

enum Focus { SUMMARY, DETAILS, SEND, CANCEL, FOCUS_COUNT };
enum Phase { CLOSED, EDITING, DONE };

struct Form {
    Phase phase = CLOSED;
    bool sent = false;  // Send pressed, not yet taken by GXPC_BugReportFormStep
    Focus focus = SUMMARY;
    std::string where, summary, details;
    bool doneOk = false;
    std::string doneMessage;
    Uint32 openedTicks = 0;
    bool textInputWasActive = false;
    int version = 0;  // bumped on every change the picture shows
};
Form s_form;
double s_lastStep = 0;
int s_heldPresent = -1;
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

// Rows, top down, in layout units.
int whereTop() { return kTitleH + 4; }
int summaryLabelTop() { return whereTop() + kLineH; }
int summaryTop() { return summaryLabelTop() + kLineH; }
int detailsLabelTop() { return summaryTop() + kFieldH + 4; }
int detailsTop() { return detailsLabelTop() + kLineH; }
int detailsBottom() { return detailsTop() + kDetailLines * kLineH + 4; }
int noteTop() { return detailsBottom() + 4; }
int buttonsTop() { return noteTop() + kLineH + 4; }
int footerTop() { return buttonsTop() + kButtonH + kPad; }
int doneButtonsTop() { return whereTop() + 4 * kLineH + 8; }
int panelHeight() { return (s_form.phase == DONE ? doneButtonsTop() + kButtonH + kPad : footerTop()) + kFooterH; }

// The panel's rectangles, in window pixels from its top-left.
struct Layout {
    int glyph;    // window pixels per font pixel
    float unit;   // window pixels per layout unit
    int width, height;
    int x, y;  // the panel's top-left in the window

    int at(float units) const { return int(std::lround(units * unit)); }
    int textY(const Rect& band) const { return band.y0 + (band.y1 - band.y0 - kCapH * glyph) / 2; }
    Rect band(int top, int h) const { return {at(kPad), at(top), width - at(kPad), at(top + h)}; }
    Rect summary() const { return band(summaryTop(), kFieldH); }
    Rect details() const { return band(detailsTop(), kDetailLines * kLineH + 4); }
    Rect button(int i, int top, int count) const {
        const float x0 = (kWidth - count * kButtonW - (count - 1) * kButtonGap) / 2.0f + i * (kButtonW + kButtonGap);
        return {at(x0), at(top), at(x0 + kButtonW), at(top + kButtonH)};
    }
};

Layout placedAt(int glyph, int winW, int winH) {
    Layout l;
    l.glyph = glyph;
    l.unit = glyph * kSizeScale;
    l.width = l.at(kWidth);
    l.height = l.at(panelHeight());
    l.x = (winW - l.width) / 2;
    l.y = std::max(0, (winH - l.height) / 2);
    return l;
}

Layout layoutFor(int winW, int winH) {
    int glyph = std::max(2, (winH + 360) / 720);  // a font pixel is about a 720th of the height
    Layout l = placedAt(glyph, winW, winH);
    while (glyph > 1 && (l.x < 0 || l.height > winH)) l = placedAt(--glyph, winW, winH);
    return l;
}

// `text` broken into lines no wider than `maxW` font pixels, at spaces where it can and at its
// own line breaks.
std::vector<std::string> wrap(const std::string& text, int maxW) {
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (c == '\n') {
            lines.emplace_back();
            continue;
        }
        std::string& line = lines.back();
        line += c;
        if (gx::overlayTextWidth(line.c_str()) <= maxW) continue;
        const size_t space = line.rfind(' ');
        std::string rest = space != std::string::npos && space > 0 ? line.substr(space + 1) : std::string(1, c);
        line.erase(line.size() - (space != std::string::npos && space > 0 ? rest.size() + 1 : 1));
        lines.push_back(rest);
    }
    return lines;
}

// The end of `text` that fits in `maxW` font pixels.
std::string tailThatFits(const std::string& text, int maxW) {
    size_t start = 0;
    while (start < text.size() && gx::overlayTextWidth(text.c_str() + start) > maxW) start++;
    return text.substr(start);
}

void rasterize(const Layout& l, bool caret) {
    const int w = l.width, h = l.height, g = l.glyph;
    s_pixels.assign(size_t(w) * h * 4, 0);
    auto fill = [&](const Rect& r, const uint8_t c[4]) { gx::overlayFillRect(s_pixels, w, h, r.x0, r.y0, r.x1, r.y1, c); };
    auto text = [&](int x, int y, const std::string& str, const uint8_t c[4]) { gx::overlayText(s_pixels, w, h, x, y, str.c_str(), c, g); };
    auto textWidth = [&](const std::string& str) { return gx::overlayTextWidth(str.c_str()) * g; };
    // Hairlines stay one or two window pixels thick at any scale.
    const int t = std::max(1, g / 2);
    auto frame = [&](const Rect& r, const uint8_t c[4]) {
        fill(Rect{r.x0, r.y0, r.x1, r.y0 + t}, c);
        fill(Rect{r.x0, r.y1 - t, r.x1, r.y1}, c);
        fill(Rect{r.x0, r.y0, r.x0 + t, r.y1}, c);
        fill(Rect{r.x1 - t, r.y0, r.x1, r.y1}, c);
    };
    auto button = [&](const Rect& b, const char* label, bool selected, bool enabled) {
        fill(b, selected ? kButtonSelected : kButton);
        if (selected) frame(b, kAccent);
        text(b.x0 + (b.x1 - b.x0 - textWidth(label)) / 2, l.textY(b), label, enabled && selected ? kText : kTextDim);
    };

    fill(Rect{0, 0, w, h}, kPanelBg);
    const Rect title{0, 0, w, l.at(kTitleH)};
    fill(title, kTitleBg);
    text(l.at(kPad), l.textY(title), s_form.phase == DONE ? (s_form.doneOk ? "Report saved" : "Report not saved") : kTitle, kText);
    const int innerW = w - 2 * l.at(kPad) - 2 * l.at(3);
    const int innerFontW = innerW / g;
    text(l.at(kPad), l.textY(l.band(whereTop(), kLineH)), s_form.where, kTextDim);

    if (s_form.phase == DONE) {
        const std::vector<std::string> lines = wrap(s_form.doneMessage, (w - 2 * l.at(kPad)) / g);
        for (size_t i = 0; i < lines.size() && i < 3; i++)
            text(l.at(kPad), l.textY(l.band(whereTop() + kLineH * int(i + 1) + 4, kLineH)), lines[i], s_form.doneOk ? kText : kError);
        button(l.button(0, doneButtonsTop(), 1), "OK", true, true);
        const int footerY = l.at(doneButtonsTop() + kButtonH + kPad);
        fill(Rect{0, footerY, w, footerY + t}, kLine);
        text(l.at(kPad), footerY + l.at(4), kDoneHint, kTextDim);
    } else {
        text(l.at(kPad), l.textY(l.band(summaryLabelTop(), kLineH)), kSummaryLabel, kText);
        const Rect sum = l.summary();
        fill(sum, kField);
        frame(sum, s_form.focus == SUMMARY ? kAccent : kLine);
        const std::string shown = tailThatFits(s_form.summary + (s_form.focus == SUMMARY && caret ? "_" : ""), innerFontW);
        text(sum.x0 + l.at(3), l.textY(sum), shown, kText);

        text(l.at(kPad), l.textY(l.band(detailsLabelTop(), kLineH)), kDetailsLabel, kText);
        const Rect det = l.details();
        fill(det, kField);
        frame(det, s_form.focus == DETAILS ? kAccent : kLine);
        std::vector<std::string> lines = wrap(s_form.details, innerFontW - 6);
        if (s_form.focus == DETAILS && caret) lines.back() += "_";
        const size_t first = lines.size() > size_t(kDetailLines) ? lines.size() - kDetailLines : 0;
        for (size_t i = first; i < lines.size(); i++)
            text(det.x0 + l.at(3), det.y0 + l.at(2) + l.at(float(kLineH) * float(i - first)) + (l.at(kLineH) - kCapH * g) / 2, lines[i], kText);

        text(l.at(kPad), l.textY(l.band(noteTop(), kLineH)), kNote, kTextDim);
        const bool canSend = !s_form.summary.empty();
        button(l.button(0, buttonsTop(), 2), kButtons[0], s_form.focus == SEND, canSend);
        button(l.button(1, buttonsTop(), 2), kButtons[1], s_form.focus == CANCEL, true);
        const int footerY = l.at(footerTop());
        fill(Rect{0, footerY, w, footerY + t}, kLine);
        text(l.at(kPad), footerY + l.at(4), kHint, kTextDim);
    }
    frame(Rect{0, 0, w, h}, kLine);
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
    if (s_form.summary.empty()) {
        focusOn(SUMMARY);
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

std::string& focusedText() { return s_form.focus == DETAILS ? s_form.details : s_form.summary; }
bool editing() { return s_form.phase == EDITING && (s_form.focus == SUMMARY || s_form.focus == DETAILS); }

// Printable ASCII only: the overlay's font has no other glyphs.
void type(const char* utf8) {
    if (!editing()) return;
    std::string& to = focusedText();
    const size_t max = s_form.focus == DETAILS ? kDetailsMax : kSummaryMax;
    for (const char* p = utf8; *p; p++)
        if (*p >= 32 && *p < 127 && to.size() < max) to += *p;
    changed();
}

void paste() {
    if (!editing()) return;
    char* clip = SDL_GetClipboardText();
    if (!clip) return;
    std::string text = clip;
    SDL_free(clip);
    if (s_form.focus == SUMMARY) std::replace(text.begin(), text.end(), '\n', ' ');
    for (const char c : text) {
        const char one[2] = {c, 0};
        if (c == '\n' && s_form.details.size() < kDetailsMax) s_form.details += '\n';
        else type(one);
    }
    changed();
}

void menuKey(const SDL_Keysym& key) {
    const bool shift = (key.mod & KMOD_SHIFT) != 0;
    switch (key.scancode) {
    case SDL_SCANCODE_ESCAPE: close(); return;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        if (s_form.phase == EDITING && s_form.focus == DETAILS && shift) {
            if (s_form.details.size() < kDetailsMax) s_form.details += '\n';
            changed();
        } else {
            activate();
        }
        return;
    case SDL_SCANCODE_TAB:
        if (s_form.phase == EDITING) focusOn(Focus((s_form.focus + (shift ? FOCUS_COUNT - 1 : 1)) % FOCUS_COUNT));
        return;
    case SDL_SCANCODE_BACKSPACE:
        if (editing() && !focusedText().empty()) {
            focusedText().pop_back();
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
    if (l.summary().contains(x, y)) focusOn(SUMMARY);
    else if (l.details().contains(x, y)) focusOn(DETAILS);
    else if (l.button(0, buttonsTop(), 2).contains(x, y)) {
        focusOn(SEND);
        send();
    } else if (l.button(1, buttonsTop(), 2).contains(x, y)) close();
    return true;
}

}  // namespace

namespace gx {

bool bugReportFormVisible() { return s_form.phase != CLOSED; }
int bugReportFormHeldPresent() { return s_heldPresent; }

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
    s_lastStep = 0;
    s_heldPresent = -1;
    gx::menusChanged();
    return 1;
}

int GXPC_BugReportFormStep(void) {
    // the presents set the pace where vsync does not
    const double now = gx::monoSeconds();
    if (s_lastStep > 0 && now - s_lastStep < kStepSeconds) SDL_Delay(Uint32((kStepSeconds - (now - s_lastStep)) * 1000));
    s_lastStep = gx::monoSeconds();
    s_heldPresent++;
    GXPC_Present(nullptr);
    if (s_form.phase == CLOSED) {
        s_heldPresent = -1;
        return GXPC_BUG_FORM_CLOSED;
    }
    if (s_form.sent) {
        s_form.sent = false;
        return GXPC_BUG_FORM_SEND;
    }
    return GXPC_BUG_FORM_EDITING;
}

void GXPC_BugReportFormText(char* summary, int summaryCap, char* details, int detailsCap) {
    snprintf(summary, size_t(summaryCap), "%s", s_form.summary.c_str());
    snprintf(details, size_t(detailsCap), "%s", s_form.details.c_str());
}

void GXPC_BugReportFormDone(int ok, const char* message) {
    s_form.phase = DONE;
    s_form.doneOk = ok != 0;
    s_form.doneMessage = message ? message : "";
    changed();
}

}  // extern "C"
