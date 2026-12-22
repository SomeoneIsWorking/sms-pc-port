#ifndef PORT_LETTER_ART_H
#define PORT_LETTER_ART_H

// The game's word pictures (CONTINUE, OPTIONS, the stage names) read as letters: what the pause menu's
// items (src/pause_item_art.cpp) and the menu lettering (platform/misc/menu_letters.cpp) are made from.
// platform/misc/letter_art.cpp.

namespace PortLetterArt {

// How white each pixel of a picture is, 0 to 1: its letters' insides, the
// outline and any drop shadow (black) left out; and its alpha.
struct Ink {
	int w, h;
	float *v, *a;
	float at(int x, int y) const { return x >= 0 && x < w && y >= 0 && y < h ? v[y * w + x] : 0.0f; }
	float& operator()(int x, int y) { return v[y * w + x]; }
};

bool inkNew(Ink& ink, int w, int h);
void inkFree(Ink& ink);

struct Source {
	const unsigned char* img; // GX tiles
	int w, h;
};

unsigned ia4Bytes(int w, int h);
unsigned ia8Bytes(int w, int h);

// An IA4 picture.
bool decodeIA4(const Source& s, Ink& ink);
// A counter digit: RGB5A3, coloured in a black outline.
bool decodeRGB5A3(const Source& s, Ink& ink);
// A texture pack's picture of one (RGBA8, `scale` times its size): white x alpha, or for a digit
// (`fmt` RGB5A3) its colour x alpha.
bool decodePack(const Source& s, unsigned fmt, int scale, Ink& ink);

// A .bti file from the disc, big-endian, of format `fmt`; img null when it is not one.
Source discPicture(const unsigned char* file, unsigned size, unsigned fmt);

// Each pixel's distance to the nearest inside a letter (malloc'd); null if out of memory.
float* distances(const Ink& word);

} // namespace PortLetterArt

#endif
