// The Multiplayer page's options (port_settings.h), below its rows (mp_lan.cpp):
// the name others see, the most players a hosted game takes, and Player
// Collision, the host's word on whether players collide (mpg_collision; a
// server mod may override it).
#include "port_settings.h"

#include "../mp_game_api.h"
#include "mp_lan.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

using mp::lanMenu;

int notPlaying() { return mpg_role() == MPG_ROLE_OFF; }
int notJoined() { return mpg_role() != MPG_ROLE_CLIENT; }

int nameCount() { return static_cast<int>(lanMenu().names().size()); }
const char* nameOf(int i)
{
	static std::string text; // valid until the next call (port_settings.h)
	text = lanMenu().names()[static_cast<size_t>(i)];
	return text.c_str();
}
int nameGet()
{
	const std::vector<std::string> all = lanMenu().names();
	return static_cast<int>(std::find(all.begin(), all.end(), lanMenu().name()) - all.begin()) % nameCount();
}
int nameSet(int i)
{
	lanMenu().setName(nameOf(i));
	return 1;
}

int mostCount() { return MP_MAX_PLAYERS - 1; }
const char* mostName(int i)
{
	static const char* const kMost[] = {"2", "3", "4", "5", "6", "7", "8"};
	static_assert(sizeof kMost / sizeof kMost[0] == MP_MAX_PLAYERS - 1, "from two players to all there is room for");
	return kMost[i];
}
int mostGet() { return lanMenu().maxPlayers() - 2; }
int mostSet(int i)
{
	lanMenu().setMaxPlayers(i + 2);
	return 1;
}

int offOnCount() { return 2; }
const char* offOnName(int i) { return i ? "On" : "Off"; }
int collisionGet() { return mpg_collision_setting() ? 1 : 0; }
int collisionSet(int v) { return mpg_set_collision_setting(v != 0); }

const PortSetting kSettings[] = {
	{"mpName", PORT_SETTINGS_PAGE_MULTIPLAYER, 10, "Your Name", "What the other players know you by.", 0, notPlaying,
	 nameCount, nameOf, nameGet, nameSet},
	{"mpMaxPlayers", PORT_SETTINGS_PAGE_MULTIPLAYER, 20, "Most Players", "Hosting: how many can play, you included.", 0,
	 notPlaying, mostCount, mostName, mostGet, mostSet},
	{"mpCollision", PORT_SETTINGS_PAGE_MULTIPLAYER, 30, "Player Collision",
	 "Hosting: players bump into each other and bounce off heads, in every game.", 0, notJoined, offOnCount, offOnName,
	 collisionGet, collisionSet},
};

} // namespace

extern "C" const PortSetting* mp_port_settings(int* count)
{
	*count = static_cast<int>(sizeof kSettings / sizeof kSettings[0]);
	return kSettings;
}
