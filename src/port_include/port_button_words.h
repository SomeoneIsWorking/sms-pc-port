#ifndef PORT_BUTTON_WORDS_H
#define PORT_BUTTON_WORDS_H

// Buttons the game's messages name in words, written as the font's button glyphs, which follow the
// prompt style (SMS_BUTTON_PROMPTS): "Press the Z Button" becomes "Press $". "Control Stick" becomes
// "Left Stick" where the prompts show a controller other than the GameCube's.

#ifdef __cplusplus
extern "C" {
#endif

// Rewrites a loaded message file (BMG) in place, once; nothing while the prompts are the game's own.
void port_button_words(void* bmg);

// Rewrites one message in place; it never grows. stick: Control Stick too.
void port_button_words_text(char* message, int stick);

// The same for text a screen file (BLO) holds, as it is loaded; nothing while the prompts are the
// game's own.
void port_button_words_label(char* text);

#ifdef __cplusplus
}
#endif

#endif
