// Port: what the port's own menus draw with (port_menu_draw.h). Moved from the
// save state menu unchanged, so that the settings menu looks the same.
#include <JSystem/JKernel/JKRFileLoader.hpp>
#include <JSystem/JUtility/JUTResFont.hpp>
#include <MSound/MSound.hpp>
#include <MSound/MSoundSE.hpp>
#include <System/Application.hpp>
#include <dolphin/mtx.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "port_menu_draw.h"
#include "port_menu_letters.h"

namespace PortMenu {

static bool loadTexture(JUTTexture& tex, const char* name)
{
	char path[64];
	snprintf(path, sizeof path, "/game_6/timg/%s.bti", name);
	const ResTIMG* timg = (const ResTIMG*)JKRGetResource(path);
	if (!timg)
		return false;
	tex.storeTIMG(timg);
	return true;
}

void wholeScreen(f32 width, f32 height)
{
	GXSetScissor(0, 0, (u32)width, (u32)height);
	Mtx44 ortho;
	C_MTXOrtho(ortho, 0.0f, height, 0.0f, width, -1.0f, 1.0f);
	GXSetProjection(ortho, GX_ORTHOGRAPHIC);
}

bool loadArt(Art& a)
{
	bool ok = loadTexture(a.brush, "coin_back") && loadTexture(a.shine, "shine_icon")
	          && loadTexture(a.blueCoin, "bluecoin_icon") && loadTexture(a.coin, "coin_icon")
	          && loadTexture(a.life, "mario_icon") && loadTexture(a.cursor, "cursor")
	          && loadTexture(a.cross, "coin_number_x");
	for (int i = 0; i < 10 && ok; i++) {
		char name[24];
		snprintf(name, sizeof name, "coin_number_%d", i);
		ok = loadTexture(a.digit[i], name);
	}
	return ok;
}

void colourOf(u32 c, u8 alpha, GXColor* out)
{
	out->r = c >> 24;
	out->g = c >> 16;
	out->b = c >> 8;
	out->a = (u8)(((c & 0xFF) * alpha) / 255);
}

// The corners of a w x h box centred on (cx, cy), turned `degrees`
// anticlockwise as seen, in drawing order.
static void corners(f32 cx, f32 cy, f32 w, f32 h, f32 degrees, f32 out[4][2])
{
	const f32 r = degrees * 3.14159265f / 180.0f;
	const f32 c = cosf(r), s = sinf(r);
	const f32 dx[4] = { -w / 2, w / 2, w / 2, -w / 2 };
	const f32 dy[4] = { -h / 2, -h / 2, h / 2, h / 2 };
	for (int i = 0; i < 4; i++) {
		out[i][0] = cx + dx[i] * c + dy[i] * s;
		out[i][1] = cy - dx[i] * s + dy[i] * c;
	}
}

void setupTextured()
{
	GXSetNumChans(1);
	GXSetNumTevStages(1);
	GXSetNumTexGens(1);
	GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
	GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
	GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
	GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
	GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
	GXClearVtxDesc();
	GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
	GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
	GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
}

void quad(f32 cx, f32 cy, f32 w, f32 h, f32 degrees, u32 colour, u8 alpha, bool textured)
{
	f32 at[4][2];
	corners(cx, cy, w, h, degrees, at);
	static const f32 kU[4] = { 0, 1, 1, 0 }, kV[4] = { 0, 0, 1, 1 };
	GXColor c;
	colourOf(colour, alpha, &c);
	GXBegin(GX_QUADS, GX_VTXFMT0, 4);
	for (int i = 0; i < 4; i++) {
		GXPosition3f32(at[i][0], at[i][1], 0.0f);
		GXColor4u8(c.r, c.g, c.b, c.a);
		if (textured)
			GXTexCoord2f32(kU[i], kV[i]);
	}
	GXEnd();
}

static void setupFlat()
{
	GXSetNumChans(1);
	GXSetNumTevStages(1);
	GXSetNumTexGens(0);
	GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
	GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
	GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
	GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
	GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
	GXClearVtxDesc();
	GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
	GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
}

void fill(f32 cx, f32 cy, f32 w, f32 h, f32 degrees, u32 colour, u8 alpha)
{
	setupFlat();
	quad(cx, cy, w, h, degrees, colour, alpha, false);
}

void triangle(f32 cx, f32 cy, f32 w, f32 h, bool right, u32 colour, u8 alpha)
{
	setupFlat();
	GXColor c;
	colourOf(colour, alpha, &c);
	// the tip on the side it points to, the base on the other, the box w x h centred on (cx, cy)
	const f32 tip = cx + (right ? w / 2 : -w / 2), base = cx + (right ? -w / 2 : w / 2);
	const f32 at[3][2] = { { base, cy - h / 2 }, { tip, cy }, { base, cy + h / 2 } };
	GXBegin(GX_TRIANGLES, GX_VTXFMT0, 3);
	for (int i = 0; i < 3; i++) {
		GXPosition3f32(at[i][0], at[i][1], 0.0f);
		GXColor4u8(c.r, c.g, c.b, c.a);
	}
	GXEnd();
}

void art(JUTTexture& tex, f32 cx, f32 cy, f32 w, f32 h, f32 degrees, u32 colour, u8 alpha)
{
	tex.load(GX_TEXMAP0);
	setupTextured();
	quad(cx, cy, w, h, degrees, colour, alpha, true);
}

f32 icon(JUTTexture& tex, f32 x, f32 y, f32 h, u8 alpha)
{
	const ResTIMG* t = tex.getTexInfo();
	const f32 w = t ? h * t->width / t->height : h;
	art(tex, x + w / 2, y, w, h, 0.0f, 0xFFFFFFFF, alpha);
	return w;
}

f32 count(Art& a, int value, f32 x, f32 y, f32 h, u8 alpha)
{
	char digits[16];
	snprintf(digits, sizeof digits, "%d", value < 0 ? 0 : value);
	const f32 step = h * 0.86f;
	art(a.cross, x + h / 2, y, h, h, 0.0f, 0xFFFFFFFF, alpha);
	x += step;
	for (const char* p = digits; *p; p++, x += step)
		art(a.digit[*p - '0'], x + h / 2, y, h, h, 0.0f, 0xFFFFFFFF, alpha);
	return step * (1 + strlen(digits));
}

f32 textWidth(const char* s, f32 size)
{
	JUTFont* font = gpSystemFont;
	f32 w = 0.0f;
	for (; *s; s++)
		w += font->getWidth((u8)*s) * (size / font->getWidth());
	return w;
}

f32 text(const char* s, f32 x, f32 y, f32 size, u32 colour, int align, u8 alpha)
{
	JUTFont* font = gpSystemFont;
	const f32 w = textWidth(s, size);
	if (align == CENTRE)
		x -= w / 2;
	else if (align == RIGHT)
		x -= w;
	const f32 baseline = y + size;
	font->setGX();
	font->setCharColor(JUtility::TColor(0, 0, 0, alpha / 2));
	font->drawString_size_scale(x + size * 0.09f, baseline + size * 0.09f, size, size, s, strlen(s), false);
	GXColor c;
	colourOf(colour, alpha, &c);
	font->setCharColor(JUtility::TColor(c.r, c.g, c.b, c.a));
	font->drawString_size_scale(x, baseline, size, size, s, strlen(s), false);
	return w;
}

// The menu's words are narrower than the file select's, which the letters come from.
static const f32 kNarrow = 0.84f;

static f32 advance(char c, f32 cap)
{
	const PortMenuLetter* l = c == ' ' ? nullptr : port_menu_letter((u8)c);
	return (l ? l->ink * kNarrow + PORT_MENU_LETTER_GAP : PORT_MENU_LETTER_SPACE) * cap;
}

f32 letteringWidth(const char* s, f32 cap)
{
	f32 w = 0.0f;
	for (; *s; s++)
		w += advance(*s, cap);
	return w > 0.0f ? w - PORT_MENU_LETTER_GAP * cap : 0.0f;
}

// One letter centred on (cx, cy), its lower half in `low`.
static void letter(char c, f32 cx, f32 cy, f32 cap, f32 degrees, u32 high, u32 low, u8 alpha)
{
	const PortMenuLetter* l = port_menu_letter((u8)c);
	if (!l)
		return;
	GXTexObj obj;
	GXInitTexObj(&obj, (void*)l->tex, l->texW, l->texH, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_TRUE);
	GXInitTexObjLOD(&obj, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, PORT_MENU_LETTER_MIPS - 1.0f, 0.0f, GX_FALSE, GX_FALSE,
	                GX_ANISO_1);
	GXLoadTexObj(&obj, GX_TEXMAP0);
	setupTextured();
	f32 at[4][2];
	corners(cx, cy, l->w * cap * kNarrow, l->h * cap, degrees, at);
	static const f32 kU[4] = { 0, 1, 1, 0 }, kV[4] = { 0, 0, 1, 1 };
	GXColor top, bottom;
	colourOf(high, alpha, &top);
	colourOf(low, alpha, &bottom);
	GXBegin(GX_QUADS, GX_VTXFMT0, 4);
	for (int i = 0; i < 4; i++) {
		const GXColor& colour = i < 2 ? top : bottom;
		GXPosition3f32(at[i][0], at[i][1], 0.0f);
		GXColor4u8(colour.r, colour.g, colour.b, colour.a);
		GXTexCoord2f32(kU[i], kV[i]);
	}
	GXEnd();
}

f32 lettering(const char* s, f32 x, f32 y, f32 cap, u32 colour, int align, u8 alpha, f32 most)
{
	const bool letters = port_menu_letters_can(s);
	const f32 size = cap * 1.25f; // the system font's, for capitals as high
	f32 w          = letters ? letteringWidth(s, cap) : textWidth(s, size);
	const f32 fit  = most > 0.0f && w > most ? most / w : 1.0f;
	w *= fit;
	if (!letters) {
		text(s, x, y - size * fit * 0.6f, size * fit, colour, align, alpha);
		return w;
	}
	cap *= fit;
	if (align == CENTRE)
		x -= w / 2;
	else if (align == RIGHT)
		x -= w;
	for (; *s; s++) {
		const PortMenuLetter* l = *s == ' ' ? nullptr : port_menu_letter((u8)*s);
		if (l)
			letter(*s, x + l->ink * kNarrow * cap / 2, y, cap, 0.0f, colour, colour, alpha);
		x += advance(*s, cap);
	}
	return w;
}

f32 ease(f32 t)
{
	t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
	return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

f32 heading(const char* s, f32 x, f32 y, f32 cap, u32 ticks, u8 alpha)
{
	static const u32 kHigh[5] = { 0xE62814FF, 0xF0A014FF, 0x28B4FFFF, 0xF02878FF, 0x0A7814FF };
	static const u32 kLow[5]  = { 0xFF8228FF, 0xFFE650FF, 0x1446D2FF, 0xFF96BEFF, 0x28BE32FF };
	static const f32 kTilt[5] = { 6.0f, -4.0f, 3.0f, -6.0f, 4.0f };
	if (!port_menu_letters_can(s))
		return lettering(s, x, y, cap, 0xFFFFFFFF, LEFT, alpha);
	const f32 start = x;
	for (int i = 0; *s; s++) {
		const PortMenuLetter* l = *s == ' ' ? nullptr : port_menu_letter((u8)*s);
		if (l) {
			const f32 in = ease(((f32)ticks - i * 4.0f) / 30.0f);
			const int k  = i % 5;
			letter(*s, x + l->ink * kNarrow * cap / 2, y - (1.0f - in) * cap * 2.0f, cap * (1.6f - 0.6f * in),
			       kTilt[k] + (1.0f - in) * 90.0f, kHigh[k], kLow[k], (u8)(alpha * in));
			i++;
		}
		x += advance(*s, cap);
	}
	return x - start;
}

f32 footer(f32 width, f32 height, const char* note, u32 colour, u8 alpha)
{
	const f32 top = height - kFooterH;
	fill(width / 2, top + kFooterH / 2, width, kFooterH, 0.0f, 0x0A145AD0, alpha);
	fill(width / 2, top, width, 3.0f, 0.0f, 0xFFFFFFB0, alpha);
	f32 size       = 15.0f;
	const f32 most = width - 48.0f, wide = textWidth(note, size);
	if (wide > most)
		size *= most / wide;
	text(note, width / 2, top + 9.0f, size, colour, CENTRE, alpha);
	return top;
}

f32 legend(const char* button, const char* what, f32 x, f32 height, u8 alpha)
{
	const f32 size = 27.0f, cap = 11.5f, y = height - 26.0f;
	const f32 w    = text(button, x, y - size * 0.55f, size, 0xFFFFFFFF, LEFT, alpha) + 5.0f;
	return w + lettering(what, x + w, y, cap, 0xFFFFFFFF, LEFT, alpha);
}

void sound(u32 id) { SMSGetMSound()->startSoundSystemSE(id, 0, nullptr, 0); }

} // namespace PortMenu
