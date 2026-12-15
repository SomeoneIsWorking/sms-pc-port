#ifndef PORT_PAD_PAD_H
#define PORT_PAD_PAD_H

#ifdef __cplusplus
extern "C" {
#endif

// Test input for a form that holds the game (the bug report's): SMS_AUTOTYPE's
// typing due at `frame`, the form's presents counted from 0 since it opened.
// The game's own fields, which SMS_AUTOPRESS counts, stand still meanwhile.
void port_pad_held_frame(unsigned frame);

#ifdef __cplusplus
}
#endif

#endif
