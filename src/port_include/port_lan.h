#ifndef PORT_LAN_H
#define PORT_LAN_H

// The Multiplayer page of OPTIONS (src/settings_menu.cpp): the rows above its
// options, which host a game, list the ones found on the local network, join
// one and leave it. ext/multiplayer/sync/mp_lan.cpp owns what they are and do.

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PortLanRow {
	unsigned id;     // the same for one row as others come and go
	char name[32];   // plain letters, digits, spaces and . , - ( ) ' only (port_settings.h), as are the others
	char value[64];
	char hint[96];
} PortLanRow;

// The page is being shown (1) or not (0): the network is asked for games only then.
void port_lan_open(int open);
// The rows now, brought up to date; then each of them, 0 past the last.
int port_lan_rows(void);
int port_lan_row(int index, PortLanRow* out);
// The row was chosen: 1 when the menu is to close for what it started; else 0,
// `note` saying why not ("" when choosing it does nothing).
int port_lan_pick(int index, char* note, int size);

// This game's part in a multiplayer game now: 0 none, 1 the host, 2 joined.
int port_multiplayer_role(void);

#ifdef __cplusplus
}
#endif

#endif
