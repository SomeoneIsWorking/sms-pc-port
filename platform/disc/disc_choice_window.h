// The window that asks for the player's disc image (setup/): a program beside the game's.
#ifndef PORT_DISC_CHOICE_WINDOW_H
#define PORT_DISC_CHOICE_WINDOW_H

#include <string>

// Shows it, with `reason` in place of its first line when not empty, and keeps the choice in settings.txt.
// Empty when the player closed it or there is none (a build without setup/, a run with no window).
std::string port_choose_disc(const std::string& reason);

#endif
