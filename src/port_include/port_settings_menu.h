#ifndef PORT_SETTINGS_MENU_H
#define PORT_SETTINGS_MENU_H

// The settings menu the game draws in its pause menu
// (src/settings_menu.cpp). The pause menu's OPTIONS opens it, gives it the pad
// while it is open and does not draw itself meanwhile (patches
// zzzz-ui-settings-01, zzzzz-pause-items-01). What it changes is port_settings.h's.

class TMarioGamePad;
namespace JDrama {
struct TRect;
}

bool SettingsMenuIsOpen();
// Whether the HUD is left out of the frame: this menu is open and not held aside, or the save state list is.
bool SettingsMenuHidesHud();
void SettingsMenuOpen();
void SettingsMenuClose();
// Once a frame while it is open: the pad's presses and the animations.
void SettingsMenuMove(TMarioGamePad* pad);
// The pause menu's fade, as it draws itself; the menu fades with it.
void SettingsMenuSetAlpha(u8 alpha);
// Last in the frame (TApplication::gameLoop, after the HUD and the fader), so
// nothing of the paused game draws over it; screen is the 2D area.
void SettingsMenuDraw(const JDrama::TRect& screen);

#endif
