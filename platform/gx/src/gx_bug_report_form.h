// The feedback form (platform/bugreport), drawn as a window
// (gx_window_art.h) over the frame the game is held on: one text area, Send
// and Cancel, then where the report went.
#ifndef SMS_GX_BUG_REPORT_FORM_H
#define SMS_GX_BUG_REPORT_FORM_H

union SDL_Event;

namespace gx {

#ifdef SMS_GX_HAVE_SDL2
bool bugReportFormVisible();
// True when the event was the form's and must not reach the game.
bool bugReportFormHandleEvent(const SDL_Event& ev);
// On the GL thread, between presenting the frame and the swap.
void bugReportFormRender(int winW, int winH);
#else
inline bool bugReportFormVisible() { return false; }
inline bool bugReportFormHandleEvent(const SDL_Event&) { return false; }
inline void bugReportFormRender(int, int) {}
#endif

}  // namespace gx

#endif
