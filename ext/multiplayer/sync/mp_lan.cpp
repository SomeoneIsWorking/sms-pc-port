// The Multiplayer page's rows (port_lan.h) and its options.
#include "mp_lan.h"
#include "mp_session.h"

#include "../mp_game_api.h"
#include "../net/mp_browse.h"
#include "port_coop.h"
#include "port_lan.h"
#include "port_settings.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <string>

namespace mp {
namespace {

// Names to be known by when none was chosen: the player never types one, and
// the computer's own user name is nobody else's business.
const char* const kNames[] = {"Bianco", "Blooper", "Cataquack", "Corona", "Gelato", "Il Piantissimo", "Noki",     "Petey",
                              "Pianta", "Pinna",   "Ricco",     "Sirena", "Snooza", "Strollin Stu",   "Toadsworth", "Yoshi"};
constexpr int kNameCount = static_cast<int>(sizeof kNames / sizeof kNames[0]);

// What the menu's lettering has (port_settings.h).
std::string shown(const std::string& text)
{
	std::string out;
	for (const char c : text) {
		if (isalnum(static_cast<unsigned char>(c)) != 0 || (c != 0 && strchr(" .,-()'", c) != nullptr)) {
			out += c;
		}
	}
	return out;
}

template <size_t N> void put(char (&out)[N], const std::string& text) { snprintf(out, N, "%s", text.c_str()); }

} // namespace

LanMenu::LanMenu()
{
	const char* own = getenv("SMS_MULTIPLAYER_NAME");
	ownName_        = own ? own : "";
	name_           = ownName_.empty() ? kNames[std::random_device{}() % kNameCount] : ownName_;
	const char* max = getenv("SMS_MULTIPLAYER_MAX_PLAYERS");
	const int most  = max ? atoi(max) : MP_MAX_PLAYERS;
	maxPlayers_     = most >= 2 && most <= MP_MAX_PLAYERS ? most : MP_MAX_PLAYERS;
}

std::vector<std::string> LanMenu::names() const
{
	std::vector<std::string> all(kNames, kNames + kNameCount);
	if (std::find(all.begin(), all.end(), ownName_) == all.end() && !ownName_.empty()) {
		all.insert(all.begin(), ownName_); // the one settings.txt gave
	}
	return all;
}

void LanMenu::open(bool open)
{
	if (!open) {
		browser_.close();
		rows_.clear();
	}
	open_ = open;
}

void LanMenu::add(unsigned id, const std::string& name, const std::string& value, const std::string& hint)
{
	Row row;
	row.shown.id = id;
	put(row.shown.name, name);
	put(row.shown.value, value);
	put(row.shown.hint, hint);
	rows_.push_back(row);
}

int LanMenu::update()
{
	rows_.clear();
	if (!open_) {
		return 0;
	}
	const int role = mpg_role();
	if (role == MPG_ROLE_OFF) {
		alone();
	} else {
		browser_.close();
		together(role);
	}
	return static_cast<int>(rows_.size());
}

void LanMenu::together(int role)
{
	char host[MP_NAME_LEN] = "";
	mp_player_name(0, host, sizeof host);
	if (role == MPG_ROLE_HOST) {
		const int players = __builtin_popcount(mp_players());
		add(kStop, "Stop Hosting", std::to_string(players) + " of " + std::to_string(mp_max_players()),
		    "Players on the local network find this game here. Stopping sends them to their title.");
	} else if (mp_link() == MP_LINK_CONNECTING) {
		add(kStop, "Stop Connecting", "", "Asking the host to join.");
	} else {
		add(kLeave, "Leave the Game", shown(host), "Back to the title. The save on this machine is unchanged.");
	}
}

void LanMenu::alone()
{
	const uint32_t now = mp_clock_ms();
	add(kHost, "Host a Game", "", "The level starts again, and players on the local network can join it.");
	std::string error;
	MpConfig own;
	if (!sessionConfig(&own, MP_ROLE_CLIENT, "-")) {
		return; // a setting is wrong: hosting says which
	}
	if (!browser_.isOpen() && !browser_.open(own.port, now, error)) {
		add(kLooking, "No Network", "", "This computer is not on a network, so no games can be found.");
		return;
	}
	browser_.poll(now);
	for (const FoundGame& g : browser_.games()) {
		addGame(g, own);
	}
	if (browser_.games().empty()) {
		add(kLooking, browser_.settled(now) ? "No Games Yet" : "Looking for Games", "",
		    "Games hosted on the local network show up here by themselves.");
	}
}

void LanMenu::addGame(const FoundGame& g, const MpConfig& own)
{
	std::string name = shown(g.name);
	if (name.empty()) {
		name = "A Game";
	}
	std::string where = shown(g.status);
	if (!g.mode.empty()) {
		where = shown(g.mode);
	}
	MpConfig host{};
	host.role     = MP_ROLE_HOST;
	host.versions = g.versions;
	put(host.build, g.build);
	put(host.minVersion, g.minVersion);
	put(host.minLauncher, g.minLauncher);
	char why[200];
	const std::string players = std::to_string(g.players) + " of " + std::to_string(g.maxPlayers) + " players";
	std::string refused;
	if (mp_join_refusal(&host, g.minApi, g.protocol, own.build, own.version, own.launcher, own.api, why, sizeof why)) {
		refused = "Another version of the game. Both sides need the same one.";
	} else if (g.players >= g.maxPlayers) {
		refused = "Full, with " + players + ".";
	} else if (!g.open) {
		refused = "The host is not in a level yet.";
	}
	const unsigned id = g.hostId ? g.hostId : static_cast<unsigned>(std::hash<std::string>{}(g.address.text()));
	add(id | kGame, name, where, refused.empty() ? players + ". Play starts in the host's level. The save on this machine is unchanged." : refused);
	rows_.back().address = g.address.text();
	rows_.back().refused = refused;
}

const PortLanRow* LanMenu::row(int index) const
{
	return index >= 0 && index < static_cast<int>(rows_.size()) ? &rows_[static_cast<size_t>(index)].shown : nullptr;
}

bool LanMenu::pick(int index, std::string& note)
{
	note.clear();
	if (!row(index)) {
		return false;
	}
	const Row row = rows_[static_cast<size_t>(index)];
	if (row.shown.id == kLooking) {
		return false;
	}
	MpConfig cfg{};
	if (row.shown.id == kLeave) {
		mpg_leave("Left the game.");
		return true;
	}
	if (row.shown.id == kStop) {
		askSession(cfg, "");
		return true;
	}
	if (port_coop_player2()) {
		note = "Not while a second player plays here.";
		return false;
	}
	if (!row.refused.empty()) {
		note = row.refused;
		return false;
	}
	const bool hosting = row.shown.id == kHost;
	if (!sessionConfig(&cfg, hosting ? MP_ROLE_HOST : MP_ROLE_CLIENT, row.address.c_str())) {
		note = shown(cfg.address);
		return false;
	}
	put(cfg.name, name_);
	cfg.maxPlayers = maxPlayers_;
	cfg.loopback   = 0;
	port_settings_save_line("SMS_MULTIPLAYER_NAME", name_.c_str());
	askSession(cfg, row.shown.name);
	return true;
}

LanMenu& lanMenu()
{
	static LanMenu menu; // made when first asked for: settings.txt is read by then
	return menu;
}

} // namespace mp

using mp::lanMenu;

extern "C" void port_lan_open(int open) { lanMenu().open(open != 0); }
extern "C" int port_lan_rows(void) { return lanMenu().update(); }
extern "C" int port_lan_row(int index, PortLanRow* out)
{
	const PortLanRow* row = lanMenu().row(index);
	if (row) {
		*out = *row;
	}
	return row ? 1 : 0;
}
extern "C" int port_lan_pick(int index, char* note, int size)
{
	std::string why;
	const bool closes = lanMenu().pick(index, why);
	snprintf(note, static_cast<size_t>(size), "%s", why.c_str());
	return closes ? 1 : 0;
}
