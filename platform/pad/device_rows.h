// The devices as OPTIONS, Devices lists them (device_rows.cpp); pad.cpp knows them.
#ifndef PAD_DEVICE_ROWS_H
#define PAD_DEVICE_ROWS_H

struct PadDeviceRow {
	int id;
	char name[32]; // letters the menu can draw (port_settings.h)
	int player;    // 0 player 1, 1 player 2 (or about to join as them), 2 nobody
	bool inUse;    // played with right now
};

const int kPadDeviceRows = 11; // the keyboard, eight controllers, the GameCube adapter's two ports
const int kPadKeyboardRow = -5; // the keyboard and mouse's id

bool pad_devices_shown();
int pad_devices(PadDeviceRow* out);
// False: player 1 would have nothing to play with.
bool pad_device_give(int id, int player);

#endif
