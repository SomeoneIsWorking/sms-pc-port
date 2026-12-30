// OPTIONS, Devices: a row for each device, with the player it plays for.
#include "device_rows.h"
#include "port_settings.h"

namespace {

PadDeviceRow s_rows[kPadDeviceRows];
int s_count;

const char* player_name(int value) { return value == 0 ? "Player 1" : value == 1 ? "Player 2" : "Nobody"; }
const char* refusal() { return "Player 1 needs a device"; }

// The menu asks the first row first, each time it counts the rows.
template <int Row>
int available()
{
	if (Row == 0)
		s_count = pad_devices_shown() ? pad_devices(s_rows) : 0;
	return Row < s_count;
}
template <int Row>
int count() { return s_rows[Row].id == kPadKeyboardRow ? 1 : 3; }
template <int Row>
int get() { return s_rows[Row].player; }
template <int Row>
int set(int value) { return pad_device_give(s_rows[Row].id, value); }
template <int Row>
int in_use() { return s_rows[Row].inUse; }

#define ROW(n, hint)                                                                                                    \
	{                                                                                                                   \
		"device" #n, PORT_SETTINGS_PAGE_DEVICES, n, s_rows[n].name, hint, available<n>, count<n>, player_name, get<n>, \
		    set<n>, in_use<n>, refusal                                                                                  \
	}
#define CONTROLLER(n) ROW(n, "Turns gold when used. Player 2 joins once play resumes.")

const PortSetting kRows[kPadDeviceRows] = {
	ROW(0, "The keyboard and mouse play for Player 1."),
	CONTROLLER(1), CONTROLLER(2), CONTROLLER(3), CONTROLLER(4), CONTROLLER(5),
	CONTROLLER(6), CONTROLLER(7), CONTROLLER(8), CONTROLLER(9), CONTROLLER(10),
};

} // namespace

const PortSetting* port_device_settings(int* count)
{
	*count = kPadDeviceRows;
	return kRows;
}
