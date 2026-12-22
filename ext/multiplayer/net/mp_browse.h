#ifndef SMS_MP_BROWSE_H
#define SMS_MP_BROWSE_H

// The games being hosted on the local network. While open, it asks the whole
// network about once a second (a PROBE to every interface's broadcast address)
// and lists the hosts that answer (INFO); one that stops answering leaves the
// list. Nothing here waits: poll() is for a game's frame.

#include "mp_socket.h"

#include <string>
#include <vector>

namespace mp {

struct FoundGame {
	uint32_t hostId = 0; // the host's own number; 0: an older game's, known by its address
	Address address;
	std::string name, status, mode, build, version, minVersion, minLauncher;
	int players = 0, maxPlayers = 0;
	bool open      = false; // takes another player now
	bool server    = false;
	int versions   = 0; // MP_VERSIONS_*
	uint16_t minApi = 0, protocol = 0;
	uint32_t heard = 0; // when it last answered at `address`
};

class Browser {
public:
	// Looks for hosts on `port`; false with `error` set when there is no network to ask.
	bool open(uint16_t port, uint32_t now, std::string& error);
	void close();
	bool isOpen() const { return socket_.isOpen(); }
	// Asks when it is time to, takes the answers in and drops the games gone
	// quiet. `now` in ms, on any steady clock.
	void poll(uint32_t now);
	const std::vector<FoundGame>& games() const { return games_; } // in the order found
	// Whether the network has been asked long enough for a host to have answered.
	bool settled(uint32_t now) const { return now - opened_ >= 1500; }

private:
	void ask();
	void take(const uint8_t* data, size_t size, const Address& from, uint32_t now);

	Socket socket_;
	std::vector<FoundGame> games_;
	uint16_t port_   = 0;
	uint32_t nonce_  = 0;
	uint32_t opened_ = 0, asked_ = 0;
};

} // namespace mp

#endif
