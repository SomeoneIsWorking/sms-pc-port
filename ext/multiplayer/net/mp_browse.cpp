// The games on the local network (mp_browse.h).
#include "mp_browse.h"
#include "mp_packet.h"

#include <algorithm>
#include <random>

namespace mp {
namespace {

constexpr uint32_t kAskMs     = 1000;
constexpr uint32_t kGoneMs    = 3500; // three questions unanswered
constexpr size_t kMostGames   = 16;
constexpr int kAnswersPerPoll = 64;
constexpr size_t kAskSize     = 400; // longer than any INFO, so none is cut
constexpr size_t kReadSize    = 600;
static_assert(kAskSize >= kProbeSize, "a host answers no shorter question");

std::string line(Reader& r, size_t most)
{
	char text[64];
	r.line(text, std::min(most + 1, sizeof text));
	return text;
}

} // namespace

bool Browser::open(uint16_t port, uint32_t now, std::string& error)
{
	close();
	if (!socket_.openBroadcast(error)) {
		return false;
	}
	port_   = port;
	nonce_  = std::random_device{}();
	opened_ = now;
	ask();
	asked_ = now;
	return true;
}

void Browser::close()
{
	socket_.close();
	games_.clear();
}

void Browser::poll(uint32_t now)
{
	if (!isOpen()) {
		return;
	}
	uint8_t data[kReadSize];
	Address from;
	for (int i = 0; i < kAnswersPerPoll; i++) {
		const int size = socket_.recv(data, sizeof data, from);
		if (size < 0) {
			break;
		}
		take(data, static_cast<size_t>(size), from, now);
	}
	games_.erase(std::remove_if(games_.begin(), games_.end(), [now](const FoundGame& g) { return now - g.heard > kGoneMs; }),
	             games_.end());
	if (now - asked_ >= kAskMs) {
		ask();
		asked_ = now;
	}
}

void Browser::ask()
{
	uint8_t data[kAskSize] = {};
	Writer w(data, sizeof data);
	header(w, PK_PROBE);
	w.u32(nonce_);
	for (const Address& to : Socket::localNetwork(port_)) {
		socket_.send(data, sizeof data, to);
	}
}

// An answer, which anyone on the network can send: only to this question, and nothing in it trusted.
void Browser::take(const uint8_t* data, size_t size, const Address& from, uint32_t now)
{
	Reader r(data, size);
	const uint32_t magic = r.u32();
	r.u16(); // the header's version: the answer's own is below
	const uint8_t type   = r.u8();
	const uint32_t nonce = r.u32();
	if (!r.ok || magic != kMagic || type != PK_INFO || nonce != nonce_) {
		return;
	}
	FoundGame g;
	g.players    = r.u8();
	g.maxPlayers = r.u8();
	g.open       = r.u8() != 0;
	g.build      = line(r, 63);
	g.name       = line(r, 23);
	g.status     = line(r, 63);
	g.protocol   = r.u16();
	g.mode       = line(r, 15);
	g.server     = r.u8() != 0;
	if (!r.ok || g.players > g.maxPlayers) {
		return;
	}
	// what older hosts leave out
	g.version     = line(r, 31);
	g.versions    = r.u8();
	g.minVersion  = line(r, 31);
	g.minLauncher = line(r, 31);
	g.minApi      = r.u16();
	g.hostId      = r.u32();
	g.address     = from;
	g.heard       = now;
	const auto same = std::find_if(games_.begin(), games_.end(), [&g](const FoundGame& known) {
		return g.hostId ? known.hostId == g.hostId : known.address == g.address;
	});
	if (same == games_.end()) {
		if (games_.size() < kMostGames) {
			games_.push_back(std::move(g));
		}
		return;
	}
	// one host at two addresses (this computer's own, two networks): it keeps the first while that answers
	if (same->address != g.address && now - same->heard < 2 * kAskMs) {
		return;
	}
	*same = std::move(g);
}

} // namespace mp
