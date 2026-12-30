// Port: OPTIONS in the pause menu, drawn by the game (see port_settings.h for
// what it changes). First the pages (Graphics, Display, Sound, ...) and the save
// state list, then on a page its options. Up and down choose, left and right (or A) change an option
// or open a page, B goes back a level and, from the pages, to the pause menu. The Multiplayer
// page has rows of its own above its options (port_lan.h): games to host, join and leave.
// The changes show at once, behind the menu; X holds the menu aside.
//
// Its words are in the lettering of the pause menu's own (port_menu_letters.h),
// the chosen one green and bouncing on the HUD's brushstroke with the pointing
// hand beside it, under a heading in PAUSE's colours. It plays the pause menu's
// sounds, and the HUD steps aside while it is open (SettingsMenuHidesHud).
//
// Built into the game library (CMakeLists.txt), so its statics are game
// globals: an exact load of a save state puts them back too, as the menu was
// when the state was saved, closed.
#include <JSystem/JDrama/JDRGraphics.hpp>
#include <JSystem/JDrama/JDRRect.hpp>
#include <JSystem/J2D/J2DOrthoGraph.hpp>
#include <MSound/MSound.hpp>
#include <MSound/MSoundSE.hpp>
#include <System/MarioGamePad.hpp>
#include <dolphin/gx.h>
#include <math.h>
#include <stdio.h>

#include "port_lan.h"
#include "port_menu_draw.h"
#include "port_savestate_menu.h"
#include "port_settings.h"
#include "port_settings_menu.h"

// The GX layer's: the settings menu has the mouse (mouse look lets go of it) while it is open.
extern "C" void GXPC_SettingsMenuOpen(int open);

void PauseMenuCloseForStateLoad(); // the pause menu, as Continue closes it (zzzz-savestate-02)

namespace {

using namespace PortMenu;

// layout, in the pause menu's 2D units (the viewport, 640 wide)
struct Rows {
	int shown;
	f32 top;    // the first row's middle
	f32 pitch;
	f32 cap;    // the lettering's height
};
const Rows kPageRows   = { 9, 107.0f, 28.0f, 16.0f };
const Rows kOptionRows = { 8, 114.0f, 31.0f, 12.5f };
const f32 kRowX        = 78.0f;
const f32 kRowRight    = 592.0f;
const f32 kValueX      = 492.0f; // the values' middle
const f32 kArrowSpread = 88.0f;
const f32 kLabelW      = 318.0f;
const f32 kValueW      = 150.0f;

const u32 kWhite       = 0xFFFFFFFF;
const u32 kStroke      = 0x7832B4FF; // the pause menu's stage panel purple
const u32 kValue       = 0xFFE65AFF; // the counters' gold
const u32 kDim         = 0xA8A0C8FF;
const u32 kNoteColour  = 0xFFD25AFF;

bool sOpen;
int sPage;               // the page whose options are listed, or -1 for the list of pages
int sPages[PORT_SETTINGS_PAGE_COUNT]; // the pages that have options, in order
int sPageCount;
int sRowCount;           // rows in the list now: the pages and Save States, or the page's options
int sSelected;           // the selected row of the list being shown
int sSelectedPage;       // the page row to come back to
f32 sFirst;              // the first row shown, chasing its target
u8 sAlpha;               // the pause menu's fade
u32 sTicks;              // movement ticks on this row (120 a second), for its bounce
u32 sPageTicks;          // and on this page, for its rows sliding in
u32 sValueTicks;         // and since a value changed, for its pop
int sFrom;               // the side the rows slide in from: 1 right (a level in), -1 left (back)
char sNote[96];          // what the last change did, when it did not go as asked
bool sPreview;           // X is held: the menu steps aside to show the picture
Art sArt;

bool onPages() { return sPage < 0; }
bool onStates(int row) { return onPages() && row == sPageCount; } // the row after the pages
const Rows& rows() { return onPages() ? kPageRows : kOptionRows; }

void arrive(int from)
{
	sFrom      = from;
	sPageTicks = 0;
	sTicks     = 0;
}

int sGameRows; // the Multiplayer page's own rows, above its options

bool onGames() { return sPage == PORT_SETTINGS_PAGE_MULTIPLAYER; }

const PortSetting* optionAt(int row) { return row < sGameRows ? NULL : port_settings_option(sPage, row - sGameRows); }

// The row the selection is on, so that it stays on it when rows above it come or go.
const PortSetting* sCurrent;
unsigned sCurrentGame;
void remember()
{
	PortLanRow row;
	sCurrent     = onPages() ? NULL : optionAt(sSelected);
	sCurrentGame = sSelected < sGameRows && port_lan_row(sSelected, &row) ? row.id : 0;
}

bool isCurrent(int row)
{
	PortLanRow game;
	if (row >= sGameRows)
		return sCurrent && optionAt(row) == sCurrent;
	return sCurrentGame && port_lan_row(row, &game) && game.id == sCurrentGame;
}

// The rows change with the settings (an option shows only while it applies): count them again,
// keeping the selection on the option it was on when rows above it come or go.
void recount()
{
	sGameRows = onGames() ? port_lan_rows() : 0;
	if (onPages()) {
		sPageCount = 0;
		for (int page = 0; page < PORT_SETTINGS_PAGE_COUNT; page++)
			// Multiplayer has its rows for games even when none of its options apply
			if (page == PORT_SETTINGS_PAGE_MULTIPLAYER || port_settings_page_available(page))
				sPages[sPageCount++] = page;
		sRowCount = sPageCount + 1;
	} else {
		sRowCount = sGameRows + port_settings_count(sPage);
		for (int row = 0; row < sRowCount; row++)
			if (isCurrent(row)) {
				sSelected = row;
				break;
			}
	}
	if (sSelected >= sRowCount)
		sSelected = sRowCount > 0 ? sRowCount - 1 : 0;
	remember();
}

int listTarget()
{
	int first = sSelected - rows().shown / 2;
	if (first > sRowCount - rows().shown)
		first = sRowCount - rows().shown;
	return first < 0 ? 0 : first;
}

void select(int row)
{
	if (sRowCount <= 0)
		return;
	row = (row + sRowCount) % sRowCount;
	if (row == sSelected)
		return;
	sSelected = row;
	sNote[0]  = 0;
	sTicks    = 0;
	remember();
	sound(MSD_SE_SY_CURSOR);
}

void openPage(int row)
{
	if (onStates(row)) {
		SaveStateMenuOpen(); // over this menu, which stays open under it
		return;
	}
	sSelectedPage = row;
	sPage         = sPages[row];
	sSelected     = 0;
	sCurrent      = NULL;
	sCurrentGame  = 0;
	sFirst        = 0.0f;
	sNote[0]      = 0;
	arrive(1);
	port_lan_open(onGames());
	recount();
	sound(MSD_SE_SY_DECIDE);
}

void backToPages()
{
	port_lan_open(0);
	sPage     = -1;
	sSelected = sSelectedPage;
	sNote[0]  = 0;
	arrive(-1);
	recount();
	sFirst = (f32)listTarget();
	sound(MSD_SE_SY_2D_OUT);
}

// A row of the Multiplayer page was chosen: what it starts happens in the game, so the menus close.
void pickGame()
{
	if (port_lan_pick(sSelected, sNote, sizeof sNote)) {
		sound(MSD_SE_SY_DECIDE);
		SettingsMenuClose();
		PauseMenuCloseForStateLoad();
	} else {
		sound(sNote[0] ? MSD_SE_SY_CANCEL_COMMON : MSD_SE_SY_CURSOR);
	}
}

// Steps the selected option's value; with wrap, past the last one is the first.
void change(int delta, bool wrap)
{
	const PortSetting* option = optionAt(sSelected);
	if (!option)
		return;
	const int count = option->count();
	if (count <= 0)
		return;
	const int now   = option->get();
	int next        = now + delta;
	if (wrap)
		next = (next + count) % count;
	else if (next < 0 || next >= count)
		return;
	sNote[0] = 0;
	if (next == now)
		return;
	if (port_settings_set(option, next)) {
		sValueTicks = 0;
		sound(MSD_SE_SY_DECIDE);
	} else {
		snprintf(sNote, sizeof sNote, "%s", option->refusal ? option->refusal() : "This computer cannot do that");
		sound(MSD_SE_SY_CANCEL_COMMON);
	}
	recount(); // another option may now apply, or not
}

// The arrow beside a value, pointing the way the value would change, in the lettering's outline.
void arrow(f32 x, f32 y, bool right, u32 colour, u8 alpha)
{
	triangle(x, y, 17.0f, 23.0f, right, 0x000000FF, alpha);
	triangle(x + (right ? -1.0f : 1.0f), y, 9.0f, 12.0f, right, colour, alpha);
}

// The chosen row's green, brighter as it swells (TPauseMenu2::move's bounce).
u32 chosenColour(f32 swell)
{
	const u32 r = (u32)(70 + 90 * swell), g = (u32)(225 + 30 * swell);
	return r << 24 | g << 16 | 0x28FF;
}

void drawRow(int index, f32 y, u8 alpha)
{
	const Rows& at      = rows();
	const bool selected = index == sSelected;
	const f32 swell     = selected ? 0.5f - 0.5f * cosf(sTicks * 0.09f) : 0.0f;
	const f32 cap       = at.cap * (selected ? 1.06f + 0.07f * swell : 1.0f);
	// each row slides in a little after the one above
	const f32 in = ease(((f32)sPageTicks - (index - sFirst) * 4.0f) / 26.0f);
	const f32 x  = kRowX + (1.0f - in) * 220.0f * sFrom;
	alpha        = (u8)(alpha * in);
	const u32 colour = selected ? chosenColour(swell) : kWhite;
	if (selected) {
		const f32 w = 860.0f; // its thick part reaches the values
		art(sArt.brush, x - 26.0f + w / 2, y + 1.0f, w, at.pitch * 1.25f, 0.0f, kStroke, (u8)(alpha * 0.92f));
		// the glove's finger points up in its texture: turned clockwise it points right
		art(sArt.cursor, x - 27.0f + 3.0f * swell, y, 30.0f * 32 / 46, 30.0f, -90.0f, kWhite, alpha);
	}
	if (onPages()) {
		lettering(onStates(index) ? "Save States" : port_settings_page_name(sPages[index]), x, y, cap, colour, LEFT, alpha);
		return;
	}
	const f32 centre = kValueX + (x - kRowX);
	PortLanRow game;
	if (index < sGameRows) {
		if (port_lan_row(index, &game)) {
			lettering(game.name, x, y, cap, colour, LEFT, alpha, kLabelW);
			lettering(game.value, centre, y, at.cap, kValue, CENTRE, alpha, kValueW);
		}
		return;
	}
	const PortSetting* option = optionAt(index);
	if (!option)
		return;
	lettering(option->name, x, y, cap, option->lit && option->lit() ? kValue : colour, LEFT, alpha, kLabelW);
	const int count  = option->count();
	const int value  = option->get();
	const f32 pop    = selected ? 1.0f + 0.3f * (1.0f - ease(sValueTicks / 24.0f)) : 1.0f;
	lettering(option->valueName(value), centre, y, at.cap * pop, kValue, CENTRE, alpha, kValueW);
	if (selected && value > 0)
		arrow(centre - kArrowSpread - 2.0f * swell, y, false, kWhite, alpha);
	if (selected && value < count - 1)
		arrow(centre + kArrowSpread + 2.0f * swell, y, true, kWhite, alpha);
}

// How far down a long list is, at its right.
void drawRail(u8 alpha)
{
	const Rows& at = rows();
	if (sRowCount <= at.shown)
		return;
	const f32 top = at.top - at.pitch * 0.4f, h = at.pitch * (at.shown - 0.2f);
	const f32 thumb = h * at.shown / sRowCount;
	const f32 y     = top + (h - thumb) * sFirst / (sRowCount - at.shown);
	fill(kRowRight + 26.0f, top + h / 2, 8.0f, h + 4.0f, 0.0f, 0x000000A0, alpha);
	fill(kRowRight + 26.0f, y + thumb / 2, 4.0f, thumb, 0.0f, kWhite, alpha);
}

void drawFooter(f32 width, f32 height, u8 alpha)
{
	// what the choice does, or what went wrong
	const PortSetting* option = onPages() ? nullptr : optionAt(sSelected);
	PortLanRow game;
	const char* hint = sSelected < sGameRows ? (port_lan_row(sSelected, &game) ? game.hint : "") : !onPages() ? (option ? option->hint : "") : onStates(sSelected) ? "Go back to a moment you saved." : port_settings_page_hint(sPages[sSelected]);
	const f32 top    = footer(width, height, sNote[0] ? sNote : hint, sNote[0] ? kNoteColour : kWhite, alpha);
	if (sPage == PORT_SETTINGS_PAGE_GRAPHICS || sPage == PORT_SETTINGS_PAGE_DISPLAY) {
		char described[96];
		port_gfx_describe(described, sizeof described);
		text(described, width / 2, top + 29.0f, 11.5f, kDim, CENTRE, alpha);
	}
	f32 x = kRowX;
	x += legend("@", onPages() ? "OPEN" : sSelected < sGameRows ? "CHOOSE" : "CHANGE", x, height, alpha) + 34.0f;
	if (!onPages())
		x += legend("+", "HOLD TO PREVIEW", x, height, alpha) + 34.0f;
	legend("#", "BACK", x, height, alpha);
}

} // namespace

bool SettingsMenuIsOpen() { return sOpen; }
bool SettingsMenuHidesHud() { return SaveStateMenuIsOpen() || (sOpen && !sPreview); }

void SettingsMenuOpen()
{
	if (sOpen)
		return;
	if (!loadArt(sArt))
		return;
	sPage = -1;
	recount();
	if (!sRowCount)
		return;
	sSelected     = 0;
	sSelectedPage = 0;
	sFirst        = 0.0f;
	sNote[0]      = 0;
	arrive(1);
	sPreview      = false;
	sOpen         = true;
	GXPC_SettingsMenuOpen(1);
	sound(MSD_SE_SY_2D_IN);
}

void SettingsMenuClose()
{
	if (sOpen) {
		GXPC_SettingsMenuOpen(0);
		port_lan_open(0);
	}
	sOpen = false;
}

void SettingsMenuMove(TMarioGamePad* pad)
{
	if (!sOpen)
		return;
	++sTicks;
	++sPageTicks;
	++sValueTicks;
	if (!onPages())
		recount(); // a row can come or go meanwhile (HDR as the window moves, a monitor plugged in, a game found)
	sPreview = (pad->getButton() & JUTGamePad::X) != 0;
	if (sPreview)
		return;
	if (pad->checkFrameMeaning(0x2)) {
		select(sSelected - 1);
	} else if (pad->checkFrameMeaning(0x4)) {
		select(sSelected + 1);
	} else if (pad->checkFrameMeaning(0x8)) {
		if (!onPages())
			change(-1, false);
	} else if (pad->checkFrameMeaning(0x10)) {
		if (onPages())
			openPage(sSelected);
		else
			change(1, false);
	} else if (pad->checkFrameMeaning(0x20)) {
		if (onPages())
			openPage(sSelected);
		else if (sSelected < sGameRows)
			pickGame();
		else
			change(1, true);
	}
	if (!sOpen)
		return;
	if (pad->checkFrameMeaning(0x40)) {
		if (onPages()) {
			sound(MSD_SE_SY_2D_OUT);
			SettingsMenuClose();
		} else {
			backToPages();
		}
		return;
	}
	// Move steps on every 1/120 s movement tick (TPauseMenu2::move) at any
	// frame rate, so the chase is per tick: 0.3 a 60 fps frame.
	sFirst += (listTarget() - sFirst) * (1.0f - sqrtf(0.7f));
}

void SettingsMenuSetAlpha(u8 alpha) { sAlpha = alpha; }

void SettingsMenuDraw(const JDrama::TRect& screen)
{
	// The menu's state is the game's (see the top): after a save state's load, the window's idea of
	// whether the menu is open (the mouse it frees) follows it here.
	GXPC_SettingsMenuOpen(sOpen ? 1 : 0);
	const u8 alpha = sAlpha;
	if (!sOpen || !alpha || sPreview || SaveStateMenuIsOpen())
		return;
	const f32 width = screen.getWidth(), height = screen.getHeight();
	J2DOrthoGraph graph(screen);
	graph.setPort();
	graph.setup2D();
	wholeScreen(width, height);

	// the paused game behind, darker
	fill(width / 2, height / 2, width, height, 0.0f, 0x00001E96, alpha);

	art(sArt.brush, 214.0f, 58.0f, 470.0f, 66.0f, 0.0f, 0x1E50C8FF, (u8)(alpha * 0.85f));
	heading(onPages() ? "OPTIONS" : port_settings_page_name(sPage), 46.0f, 54.0f, 34.0f, sPageTicks, alpha);

	// the rows near the selection, sliding as it moves
	const Rows& at  = rows();
	const int first = (int)sFirst;
	for (int i = first - 1; i <= first + at.shown; i++) {
		if (i < 0 || i >= sRowCount)
			continue;
		// a row past either end fades as it leaves
		const f32 past = i < sFirst ? sFirst - i : i - (sFirst + at.shown - 1);
		if (past >= 1.0f)
			continue;
		drawRow(i, at.top + (i - sFirst) * at.pitch, past > 0.0f ? (u8)(alpha * (1.0f - past)) : alpha);
	}
	drawRail(alpha);
	drawFooter(width, height, alpha);
}
