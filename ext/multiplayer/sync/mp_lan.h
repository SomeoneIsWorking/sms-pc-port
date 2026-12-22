#ifndef SMS_MP_LAN_H
#define SMS_MP_LAN_H

// The Multiplayer page of OPTIONS: its rows (port_lan.h) and what its options
// (mp_settings.cpp) are set to.

#include "../net/mp_browse.h"
#include "../net/mp_net.h"
#include "port_lan.h"

#include <string>
#include <vector>

namespace mp {

class LanMenu {
public:
	LanMenu();
	void open(bool open);
	int update(); // the rows made again; how many
	const PortLanRow* row(int index) const;
	bool pick(int index, std::string& note); // true: the menu closes

	std::vector<std::string> names() const;
	const std::string& name() const { return name_; }
	void setName(const std::string& name) { name_ = name; }
	int maxPlayers() const { return maxPlayers_; }
	void setMaxPlayers(int most) { maxPlayers_ = most; }

private:
	// a game's id has the high bit, so it is none of these
	enum : unsigned { kHost = 1, kStop, kLeave, kLooking, kGame = 0x80000000u };
	struct Row {
		PortLanRow shown{};
		std::string address, refused; // a game's
	};
	void alone();
	void together(int role);
	void addGame(const FoundGame& g, const MpConfig& own);
	void add(unsigned id, const std::string& name, const std::string& value, const std::string& hint);

	Browser browser_;
	std::vector<Row> rows_;
	bool open_ = false;
	std::string name_, ownName_;
	int maxPlayers_ = MP_MAX_PLAYERS;
};

LanMenu& lanMenu();

} // namespace mp

#endif
