#ifndef PORT_MENU_LETTERS_H
#define PORT_MENU_LETTERS_H

// The lettering of the game's menu words (CONTINUE, SAVE, OPTIONS) letter by letter, for menu text of
// the port's own (platform/misc/menu_letters.cpp). The letters are cut from the disc's word pictures, or
// a texture pack's when it has them: every capital (J made from U), the digits,
// and a few marks.
// It is host memory, outside a save state.

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PortMenuLetter {
	const void* tex;       // GX IA8 with PORT_MENU_LETTER_MIPS levels: white, in a black outline
	int texW, texH;
	float w, h;            // the picture's size, its outline and margins included
	float ink;             // the letter's own width; the letter is centred in the picture
} PortMenuLetter;          // sizes in capital heights

#define PORT_MENU_LETTER_MIPS 3
#define PORT_MENU_LETTER_GAP 0.2f   // between two letters: an outline's width
#define PORT_MENU_LETTER_SPACE 0.42f

// The letter for a character (small letters are capitals); 0 when there is none.
const PortMenuLetter* port_menu_letter(int chr);
// Whether every character of the text has one, spaces aside.
int port_menu_letters_can(const char* text);

#ifdef __cplusplus
}
#endif

#endif
