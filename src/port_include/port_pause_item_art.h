#ifndef PORT_PAUSE_ITEM_ART_H
#define PORT_PAUSE_ITEM_ART_H

// The picture of the pause menu's QUIT GAME item (src/pause_item_art.cpp),
// which the pause menu lays out and drives (patch zzzzz-quit-01).

struct ResTIMG;

// QUIT GAME in the menu's lettering, made from the game's own letters (a
// texture pack's, at its resolution, when it has them); with a language
// pack, that language's QUIT from the file select, restyled the same way.
// *layoutWidth is its width in the disc's pixels, which the menu's pictures
// are laid out in. Each kind is made once and kept for the session; null
// when the disc has neither (and the menu then has no such item).
const ResTIMG* PauseQuitArt(int* layoutWidth);

#endif
