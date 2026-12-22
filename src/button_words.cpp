// Port: buttons named in words in the game's messages (port_button_words.h).
#include "port_button_words.h"

#include <stdint.h>
#include <string.h>

// The prompt style shown now (platform/gx/src/gx_prompts.cpp): 0 the game's own.
extern "C" __attribute__((weak)) int GXPC_ButtonPromptStyle(void);
extern "C" __attribute__((weak)) int GXPC_ButtonPromptsAreKeys(void);

namespace {

// The BMG header's padding byte that says the file was rewritten.
const int kDoneByte = 0x1F;
const char kEscape  = 0x1A; // a control code; the byte after it is the code's whole length

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
uint32_t be16(const uint8_t* p) { return (uint32_t)p[0] << 8 | p[1]; }

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isGap(char c) { return c == ' ' || c == '\n'; }

char glyphOf(char button)
{
	switch (button) {
	case 'A': return '@';
	case 'B': return '#';
	case 'X': return '+';
	case 'Y': return (char)0xA5;
	case 'Z': return '$';
	case 'L': return '<';
	case 'R': return '>';
	default: return 0;
	}
}

// "[the ]X Button" at s: its length (0: something else), the glyph, and which gaps end a line.
int matchButton(const char* s, char* glyph, bool* lineBefore, bool* lineAfter)
{
	const char* p = s;
	*lineBefore   = false;
	if ((p[0] == 't' || p[0] == 'T') && p[1] == 'h' && p[2] == 'e' && isGap(p[3])) {
		*lineBefore = p[3] == '\n';
		p += 4;
	}
	*glyph = glyphOf(p[0]);
	if (!*glyph || !isGap(p[1]) || strncmp(p + 2, "Button", 6) || isLetter(p[8]))
		return 0;
	*lineAfter = p[1] == '\n';
	return (int)(p + 8 - s);
}

// The font's own code at s (ESC, two letters, [value]): its length, or 0.
int fontCode(const char* s)
{
	if (s[0] != 0x1B || !isLetter(s[1]) || !isLetter(s[2]) || s[3] != '[')
		return 0;
	const char* end = strchr(s, ']');
	return end ? (int)(end + 1 - s) : 0;
}

// The word "Button" after a glyph, font codes between them, at s: how far off it is, or -1.
int buttonAfter(const char* s)
{
	int at = 0;
	while (const int n = fontCode(s + at))
		at += n;
	if (s[at] == ' ')
		at++;
	return !strncmp(s + at, "Button", 6) && !isLetter(s[at + 6]) ? at : -1;
}

} // namespace

extern "C" void port_button_words_text(char* message, int stick)
{
	static const char kStick[] = "Control", kLeft[] = "Left";
	const char* in  = message;
	char* out       = message;
	bool lineDue    = false; // a line end inside the words, moved after the glyph's own word
	bool wordStart  = true;
	while (*in) {
		if (*in == kEscape) {
			int n = (uint8_t)in[1];
			if (n < 2)
				n = 1;
			for (; n; n--)
				*out++ = *in++;
			wordStart = true;
			continue;
		}
		if (const int n = fontCode(in)) {
			memmove(out, in, n);
			out += n;
			in += n;
			wordStart = true;
			continue;
		}
		if (strchr("@#+\xA5$<>", *in) && buttonAfter(in + 1) >= 0) {
			*out++      = *in++;
			const int n = buttonAfter(in);
			memmove(out, in, n);
			out += n;
			in += n + 6;
			wordStart = false;
			continue;
		}
		if (wordStart) {
			char glyph;
			bool before, after;
			const int n = matchButton(in, &glyph, &before, &after);
			if (n) {
				if (before)
					*out++ = '\n';
				*out++ = glyph;
				in += n;
				lineDue   = after;
				wordStart = false;
				continue;
			}
			if (stick && !strncmp(in, kStick, 7) && isGap(in[7]) && !strncmp(in + 8, "Stick", 5)) {
				memcpy(out, kLeft, 4);
				out += 4;
				in += 7;
				wordStart = false;
				continue;
			}
		}
		char c = *in++;
		if (lineDue && isGap(c)) {
			c       = '\n';
			lineDue = false;
		}
		wordStart = !isLetter(c);
		*out++    = c;
	}
	memset(out, 0, (size_t)(in - out));
}

extern "C" void port_button_words_label(char* text)
{
	if (text && GXPC_ButtonPromptStyle && GXPC_ButtonPromptStyle())
		port_button_words_text(text, !GXPC_ButtonPromptsAreKeys());
}

extern "C" void port_button_words(void* bmg)
{
	uint8_t* file = (uint8_t*)bmg;
	if (!file || !GXPC_ButtonPromptStyle || !GXPC_ButtonPromptStyle() || file[kDoneByte] == 1)
		return;
	if (memcmp(file, "MESGbmg1", 8))
		return;
	file[kDoneByte]     = 1;
	const int stick     = !GXPC_ButtonPromptsAreKeys();
	const uint32_t size = be32(file + 8) * 0x20;
	const uint8_t* info = nullptr;
	uint8_t* text       = nullptr;
	uint32_t textSize   = 0;
	uint32_t at         = 0x20;
	for (uint32_t block = 0; block < be32(file + 12) && at + 8 <= size; block++) {
		const uint32_t length = be32(file + at + 4);
		if (length < 8 || length > size - at)
			break;
		if (!memcmp(file + at, "INF1", 4)) {
			info = file + at;
		} else if (!memcmp(file + at, "DAT1", 4)) {
			text     = file + at + 8;
			textSize = length - 8;
		}
		at += length;
	}
	if (!info || !text)
		return;
	const uint32_t count = be16(info + 8), entry = be16(info + 10);
	for (uint32_t i = 0; i < count; i++) {
		const uint32_t offset = be32(info + 0x10 + i * entry);
		if (offset && offset < textSize)
			port_button_words_text((char*)text + offset, stick);
	}
}
