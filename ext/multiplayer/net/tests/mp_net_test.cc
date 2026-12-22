// Host test for the multiplayer session layer (mp_net.h): a host and several
// clients as separate processes on this machine, as four games would be.
//   make run
//
// Checks: a host not yet taking players refuses them; three clients get the
// three free slots and hear of each other; a fifth player and a different
// build are refused; player states reach every
// other player through the host; reliable messages arrive complete and in
// order with a third of all packets dropped; a client that leaves is gone at
// once, one that dies after the timeout; a probe gets the host's answer.
// Messages as big as allowed get through beside full-size states and world
// snapshots; a CONNECT that does not echo the host's cookie gets no slot; a
// player who never acknowledges is dropped, and numbers no game sends are not read.
#include "mp_net.h"
#include "../mp_browse.h"
#include "../mp_socket.h"
#include "../mp_wire.h"

#include <chrono>
#include <functional>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

static int g_port;
static const char* kBuild = "test-build";

#define CHECK(c)                                                                     \
	do {                                                                             \
		if (!(c)) {                                                                  \
			fprintf(stderr, "[%d] FAILED %s:%d: %s\n", (int)getpid(), __FILE__, __LINE__, #c); \
			_exit(1);                                                                \
		}                                                                            \
	} while (0)

static void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

static double now()
{
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}

static MpConfig config(MpRole role, const char* name, const char* build = kBuild, float drop = 0.0f)
{
	MpConfig c;
	memset(&c, 0, sizeof c);
	c.role = role;
	c.port = (uint16_t)g_port;
	snprintf(c.address, sizeof c.address, "127.0.0.1:%d", g_port);
	snprintf(c.name, sizeof c.name, "%s", name);
	snprintf(c.build, sizeof c.build, "%s", build);
	c.dropRate = drop;
	c.timeout  = 2.0f;
	return c;
}

// Sees every event first, whichever pump() is running (counts messages).
static void (*g_onEvent)(const MpEvent*);

// Polls events until `pred` says done or `seconds` pass.
template <class F> static bool pump(double seconds, F pred)
{
	double end = now() + seconds;
	MpEvent ev;
	while (now() < end) {
		while (mp_poll_event(&ev)) {
			if (g_onEvent)
				g_onEvent(&ev);
			if (pred(&ev))
				return true;
		}
		if (pred(nullptr))
			return true;
		sleepMs(2);
	}
	return false;
}

struct State {
	uint32_t slot, counter;
	uint8_t padding[MP_MAX_STATE - 8]; // as big as a state can be
};

const int kMessages = 300;
static int g_next;            // client: the host's messages so far
static int g_big;             // client: the host's biggest messages so far
const int kBigMessages = 5;
static int g_got[MP_MAX_PLAYERS]; // host: each client's messages so far
const int kPlayers = 4; // the host takes four (MpConfig::maxPlayers): the fifth is refused
static int g_loose;           // client: the host's unreliable messages so far
static int64_t g_looseLast = -1; // client: the newest one's number

static void clientEvent(const MpEvent* ev)
{
	if (ev->type == MP_EV_MESSAGE && ev->kind == 8) {
		uint32_t v;
		memcpy(&v, ev->data, 4);
		CHECK(ev->slot == 0);
		CHECK(v == (uint32_t)g_next);
		g_next++;
	}
	if (ev->type == MP_EV_MESSAGE && ev->kind == 11) {
		// unreliable: some lost (this client drops a third), none twice, in order
		uint32_t v;
		CHECK(ev->size == 300);
		memcpy(&v, ev->data, 4);
		CHECK((int64_t)v > g_looseLast);
		g_looseLast = v;
		g_loose++;
	}
	if (ev->type == MP_EV_MESSAGE && ev->kind == 10) {
		CHECK(ev->size == MP_MAX_MESSAGE);
		for (int i = 0; i < MP_MAX_MESSAGE; i++)
			CHECK(ev->data[i] == (uint8_t)(i * 7 + g_big));
		g_big++;
	}
}

static void hostEvent(const MpEvent* ev)
{
	if (ev->type == MP_EV_MESSAGE && ev->kind == 7) {
		uint32_t m[2];
		memcpy(m, ev->data, sizeof m);
		CHECK(m[0] == (uint32_t)ev->slot);
		CHECK(m[1] == (uint32_t)g_got[ev->slot]);
		g_got[ev->slot]++;
	}
}

// A client: joins, checks slots, states and messages, then leaves (or hangs
// around to be killed).
static int client(int index, bool lingerToBeKilled)
{
	char name[16];
	snprintf(name, sizeof name, "client%d", index);
	g_onEvent  = clientEvent;
	MpConfig c = config(MP_ROLE_CLIENT, name, kBuild, 0.33f);
	CHECK(mp_start(&c) == 0);
	CHECK(pump(5, [](MpEvent*) { return mp_link() == MP_LINK_CONNECTED; }));
	const int slot = mp_local_slot();
	CHECK(slot >= 1 && slot <= 3);
	CHECK(mp_max_players() == kPlayers); // the host's, from its ACCEPT

	// everyone (host + 3 clients) shows up
	CHECK(pump(10, [](MpEvent*) { return mp_players() == 0xF; }));
	char host[MP_NAME_LEN];
	mp_player_name(0, host, sizeof host);
	CHECK(!strcmp(host, "host"));

	// our state goes out; everyone else's comes in
	State mine = {(uint32_t)slot, 0, {}};
	bool seen[MP_MAX_PLAYERS] = {};
	CHECK(pump(10, [&](MpEvent*) {
		mine.counter++;
		mp_set_local_state(&mine, sizeof mine);
		int all = 1;
		for (int i = 0; i < kPlayers; i++) {
			if (i == slot)
				continue;
			State st;
			float age;
			if (mp_remote_state(i, &st, sizeof st, &age) == sizeof st && st.slot == (uint32_t)i && age < 1.0f)
				seen[i] = true;
			all &= seen[i];
		}
		return all != 0;
	}));

	// the host's world snapshot arrives too (unreliable, the newest kept)
	CHECK(pump(10, [&](MpEvent*) {
		char world[MP_MAX_WORLD];
		float age;
		size_t n = mp_world(world, sizeof world, &age);
		return n == MP_MAX_WORLD && world[0] == 'W' && world[MP_MAX_WORLD - 1] == 'w' && age < 1.0f;
	}));

	// reliable messages, numbered, both ways
	for (int i = 0; i < kMessages; i++) {
		uint32_t m[2] = {(uint32_t)slot, (uint32_t)i};
		CHECK(mp_send(0, 7, m, sizeof m) == 0);
	}
	CHECK(pump(30, [&](MpEvent*) { return g_next == kMessages; }));
	fprintf(stderr, "[client %d] slot %d: states and %d messages each way ok, ping %d ms\n", index, slot, kMessages,
	        mp_ping(0));
	if (lingerToBeKilled) {
		for (;;)
			sleepMs(100);
	}
	// stay until the host says it got everything (message kind 9)
	CHECK(pump(30, [](MpEvent* ev) { return ev && ev->type == MP_EV_MESSAGE && ev->kind == 9; }));
	// the big ones were sent before it, so they are all in
	CHECK(g_big == kBigMessages);
	fprintf(stderr, "[client %d] %d unreliable messages of the host's (%lld sent)\n", index, g_loose,
	        (long long)g_looseLast + 1);
	CHECK(g_loose >= 5);
	mp_stop();
	return 0;
}

static int refused(const char* build, const char* expect)
{
	MpConfig c = config(MP_ROLE_CLIENT, "late", build);
	CHECK(mp_start(&c) == 0);
	CHECK(pump(5, [](MpEvent*) { return mp_link() == MP_LINK_FAILED; }));
	char msg[256];
	mp_link_message(msg, sizeof msg);
	fprintf(stderr, "[refused] %s\n", msg);
	CHECK(strstr(msg, expect) != nullptr);
	mp_stop();
	return 0;
}

static void probe()
{
	mp::Address to;
	std::string err;
	char addr[64];
	snprintf(addr, sizeof addr, "127.0.0.1:%d", g_port);
	CHECK(mp::Socket::resolve(addr, 1, to, err));
	mp::Socket s;
	CHECK(s.openFor(to, err));
	uint8_t buf[512];
	mp::Writer w(buf, sizeof buf);
	w.u32(0x504D4D53);
	w.u16(2);
	w.u8(1);
	w.u32(1234);
	// a short probe gets no answer (no use for flooding someone else)...
	CHECK(s.send(buf, w.len, to));
	CHECK(!s.wait(300));
	// ...so it is padded to more than the answer
	while (w.len < 200)
		w.u8(0);
	// the host drops a third of what it hears: ask until it answers
	mp::Address from;
	int n = -1;
	for (int tries = 0; tries < 20 && n <= 0; tries++) {
		CHECK(s.send(buf, w.len, to));
		if (s.wait(200))
			n = s.recv(buf, sizeof buf, from);
	}
	CHECK(n > 0);
	mp::Reader r(buf, (size_t)n);
	CHECK(r.u32() == 0x504D4D53);
	r.u16();
	CHECK(r.u8() == 2);
	CHECK(r.u32() == 1234);
	int players = r.u8(), max = r.u8(), open = r.u8();
	char build[64], name[32], status[64];
	r.str(build, sizeof build);
	r.str(name, sizeof name);
	r.str(status, sizeof status);
	CHECK(r.ok);
	CHECK(max == kPlayers); // the host's own most, not the session's room
	fprintf(stderr, "[probe] %d/%d players, open %d, build %s, host %s, status \"%s\"\n", players, max, open, build,
	        name, status);
	CHECK(max == 4 && !strcmp(build, kBuild) && !strcmp(name, "host") && !strcmp(status, "Delfino Plaza"));

	// a CONNECT without the host's cookie gets a CHALLENGE, not a slot
	// (anyone could send one from someone else's address)
	const unsigned before = mp_players();
	mp::Writer c(buf, sizeof buf);
	c.u32(0x504D4D53);
	c.u16(2);
	c.u8(3);
	c.u32(77);
	c.str(kBuild, 63);
	c.str("spoof", 23);
	c.u64(0);
	n = -1;
	for (int tries = 0; tries < 20 && n <= 0; tries++) {
		CHECK(s.send(buf, c.len, to));
		if (s.wait(200))
			n = s.recv(buf, sizeof buf, from);
	}
	CHECK(n > 0);
	mp::Reader cr(buf, (size_t)n);
	CHECK(cr.u32() == 0x504D4D53);
	cr.u16();
	CHECK(cr.u8() == 8); // CHALLENGE
	CHECK(cr.u32() == 77);
	const uint64_t cookie = cr.u64();
	CHECK(cr.ok && cookie != 0);
	CHECK(mp_players() == before);
	// a wrong cookie gets another challenge, still no slot
	mp::Writer c2(buf, sizeof buf);
	c2.u32(0x504D4D53);
	c2.u16(2);
	c2.u8(3);
	c2.u32(77);
	c2.str(kBuild, 63);
	c2.str("spoof", 23);
	c2.u64(cookie ^ 0x10);
	n = -1;
	for (int tries = 0; tries < 20 && n <= 0; tries++) {
		CHECK(s.send(buf, c2.len, to));
		if (s.wait(200))
			n = s.recv(buf, sizeof buf, from);
	}
	CHECK(n > 0 && buf[6] == 8);
	CHECK(mp_players() == before);
	fprintf(stderr, "[probe] a short probe and a CONNECT without the cookie get nothing more\n");
}

// An INFO is never longer than the PROBE it answers, whatever the host is called: the status gives way.
static void infoNoLongerThanAsked()
{
	g_port++;
	MpConfig h = config(MP_ROLE_HOST, "a name as long as it can", "012345678901234567890123456789012345678901234567890123456789012");
	h.port     = (uint16_t)g_port;
	snprintf(h.version, sizeof h.version, "%s", "2026.12.22.1.2026.12.22.1.2026.");
	snprintf(h.minVersion, sizeof h.minVersion, "%s", h.version);
	snprintf(h.minLauncher, sizeof h.minLauncher, "%s", h.version);
	CHECK(mp_start(&h) == 0);
	const std::string status(63, 's');
	mp_set_host_status(status.c_str());
	mp::Address to, from;
	std::string err;
	CHECK(mp::Socket::resolve(("127.0.0.1:" + std::to_string(g_port)).c_str(), 1, to, err));
	mp::Socket s;
	CHECK(s.openFor(to, err));
	for (size_t asked : {200, 320}) {
		uint8_t buf[512] = {};
		mp::Writer w(buf, sizeof buf);
		w.u32(0x504D4D53);
		w.u16(2);
		w.u8(1);
		w.u32(1);
		CHECK(s.send(buf, asked, to) && s.wait(1000));
		const int n = s.recv(buf, sizeof buf, from);
		CHECK(n > 0 && (size_t)n <= asked);
		mp::Reader r(buf, (size_t)n);
		r.skip(14);
		char text[64];
		r.str(text, sizeof text); // build
		r.str(text, sizeof text); // name
		r.str(text, sizeof text);
		CHECK(r.ok && (asked == 320 ? status == text : strlen(text) < status.size()));
		r.u16();
		r.str(text, sizeof text); // mode
		r.u8();
		r.str(text, sizeof text);
		CHECK(r.ok && !strcmp(text, h.version));
	}
	mp_stop();
	fprintf(stderr, "[probe] an answer is never longer than the question\n");
}

static double pollFor(mp::Browser& b, double seconds, const std::function<bool()>& done)
{
	const double start = now();
	while (now() - start < seconds && !done()) {
		b.poll(mp_clock_ms());
		sleepMs(10);
	}
	return done() ? now() - start : -1.0;
}

// A game on the network is found by itself, once however many addresses it answers at, joined at the
// address it was found at, and gone from the list after it closes.
static void browseTests()
{
	g_port++;
	mp::Browser b;
	std::string err;
	CHECK(b.open((uint16_t)g_port, mp_clock_ms(), err));
	CHECK(pollFor(b, 0.3, [&] { return !b.games().empty(); }) < 0);
	MpConfig h = config(MP_ROLE_HOST, "Pianta");
	h.port     = (uint16_t)g_port;
	CHECK(mp_start(&h) == 0);
	mp_set_host_status("Bianco\nHills");
	const double took = pollFor(b, 3, [&] { return !b.games().empty(); });
	CHECK(took >= 0);
	pollFor(b, 1.5, [] { return false; });
	CHECK(b.games().size() == 1);
	const mp::FoundGame g = b.games()[0];
	CHECK(g.name == "Pianta" && g.status == "Bianco Hills" && g.build == kBuild && g.open && g.hostId);
	CHECK(g.players == 1 && g.maxPlayers == MP_MAX_PLAYERS && g.protocol == 2);
	mp_stop();
	const double gone = pollFor(b, 6, [&] { return b.games().empty(); });
	CHECK(gone > 0);
	fprintf(stderr, "[browse] found at %s after %.1f s, gone %.1f s after it closed\n", g.address.text().c_str(), took, gone);

	// answers nobody asked for, and broken ones, list nothing
	mp::Socket liar;
	CHECK(liar.open(0, err, true));
	mp::Address to;
	b.close();
	CHECK(b.open(liar.localPort(), mp_clock_ms(), err));
	uint8_t asked[512];
	CHECK(liar.wait(1000) && liar.recv(asked, sizeof asked, to) >= 200);
	uint8_t answer[512];
	const auto reply = [&](uint32_t nonceOff, int players, size_t cut) {
		mp::Reader r(asked, sizeof asked);
		r.skip(7);
		mp::Writer w(answer, sizeof answer);
		w.u32(0x504D4D53);
		w.u16(2);
		w.u8(2);
		w.u32(r.u32() + nonceOff);
		w.u8((uint8_t)players);
		w.u8(4);
		w.u8(1);
		w.str("b", 63);
		w.str("Liar", 23);
		w.str("", 63);
		w.u16(2);
		w.str("", 15);
		w.u8(0);
		CHECK(liar.send(answer, w.len - cut, to));
		pollFor(b, 0.05, [] { return false; });
		return b.games().size();
	};
	CHECK(reply(1, 1, 0) == 0);
	CHECK(reply(0, 9, 0) == 0);
	CHECK(reply(0, 1, 3) == 0);
	CHECK(reply(0, 1, 0) == 1); // an older host's: no more than this
	fprintf(stderr, "[browse] wrong, broken and unasked answers are not listed\n");
}

// Runs this program again as one of the players (`role`, main): a child that
// only forked would have the host's session without its thread.
static pid_t spawn(const char* role, const char* a = "", const char* b = "")
{
	char port[16];
	snprintf(port, sizeof port, "%d", g_port);
	pid_t child = fork();
	if (child == 0) {
		execl("/proc/self/exe", "mp_net_test", role, port, a, b, (char*)nullptr);
		_exit(127);
	}
	return child;
}

static bool exitedOk(pid_t pid)
{
	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// Versions: their order, and whom a host takes under each policy.
void versionTests()
{
	CHECK(mp_version_compare("2026.10.18.1", "2026.10.18.1") == 0);
	CHECK(mp_version_compare("2026.10.18.1", "2026.10.18.2") < 0);
	CHECK(mp_version_compare("2026.10.9.1", "2026.10.18.1") < 0); // numbers, not text
	CHECK(mp_version_compare("2026.10.18", "2026.10.18.0") == 0); // a missing number counts as 0
	CHECK(mp_version_compare("2026.11.1.1", "2026.10.30.9") > 0);
	CHECK(mp_version_compare("1.2.0-beta", "1.2.0") < 0);          // a beta before its release
	CHECK(mp_version_compare("1.2.0-beta", "1.1.9") > 0);
	CHECK(mp_version_compare("", "2026.1.1") < 0);

	MpConfig h;
	memset(&h, 0, sizeof h);
	snprintf(h.build, sizeof h.build, "%s", "aaaaaaaaaaaa");
	char why[200];
	const uint16_t proto = 2; // net/mp_net.cpp's kProtocol
	// exact (the default): the same build only
	CHECK(!mp_join_refusal(&h, 0, proto, "aaaaaaaaaaaa", "", "", 0, why, sizeof why));
	CHECK(mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "", "", 0, why, sizeof why));
	CHECK(mp_join_refusal(&h, 0, proto + 1, "aaaaaaaaaaaa", "", "", 0, why, sizeof why)); // another protocol, never
	// drift: another build of the same protocol, but not with Eclipse on one side only
	h.versions = MP_VERSIONS_DRIFT;
	CHECK(!mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "", "", 0, why, sizeof why));
	CHECK(mp_join_refusal(&h, 0, proto + 1, "bbbbbbbbbbbb", "", "", 0, why, sizeof why));
	CHECK(mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb-eclipse", "", "", 0, why, sizeof why) && strstr(why, "Eclipse"));
	// at least a game version: older, unknown and newer
	snprintf(h.minVersion, sizeof h.minVersion, "%s", "2026.10.18.1");
	CHECK(mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "2026.10.15.1", "", 0, why, sizeof why) && strstr(why, "or newer"));
	CHECK(mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "", "", 0, why, sizeof why));
	CHECK(!mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "2026.10.20.1", "", 0, why, sizeof why));
	// at least a launcher
	snprintf(h.minLauncher, sizeof h.minLauncher, "%s", "0.1.62");
	CHECK(mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "2026.10.20.1", "0.1.61", 0, why, sizeof why) && strstr(why, "launcher"));
	CHECK(!mp_join_refusal(&h, 0, proto, "bbbbbbbbbbbb", "2026.10.20.1", "0.1.62", 0, why, sizeof why));
	// the server mods' mod API
	CHECK(mp_join_refusal(&h, 0x0102, proto, "bbbbbbbbbbbb", "2026.10.20.1", "0.1.62", 0x0101, why, sizeof why) && strstr(why, "1.2"));
	CHECK(!mp_join_refusal(&h, 0x0102, proto, "bbbbbbbbbbbb", "2026.10.20.1", "0.1.62", 0x0103, why, sizeof why));
	fprintf(stderr, "[versions] ok\n");
}

// What a packet may hold that no game sends.
static void readerTests()
{
	uint8_t buf[64];
	const float bad[] = {INFINITY, -INFINITY, NAN, 1e30f, -1e7f};
	for (float v : bad) {
		mp::Writer w(buf, sizeof buf);
		w.f32(v);
		mp::Reader r(buf, w.len);
		CHECK(r.f32() == 0.0f && !r.ok);
		mp::Reader held(buf, w.len);
		const float h = held.f32Held();
		CHECK(mp::sane(h) || h == mp::kSaneMost || h == -mp::kSaneMost);
		CHECK(held.ok == (v == v));
	}
	mp::Writer w(buf, sizeof buf);
	w.str("a\nb\x1b[2Jc", 40);
	char line[24];
	mp::Reader r(buf, w.len);
	r.line(line, sizeof line);
	CHECK(r.ok && !strcmp(line, "a b [2Jc"));
	fprintf(stderr, "[reader] ok\n");
}

// A player who joins by hand, keeps talking and never says a message arrived:
// dropped, not kept in memory for as long as it likes.
static void neverAcknowledges()
{
	mp::Address to, from;
	std::string err;
	char addr[64];
	snprintf(addr, sizeof addr, "127.0.0.1:%d", g_port);
	CHECK(mp::Socket::resolve(addr, 1, to, err));
	mp::Socket s;
	CHECK(s.openFor(to, err));
	uint8_t buf[1500];
	uint64_t cookie = 0;
	uint32_t token  = 0;
	for (int step = 0; step < 2; step++) {
		mp::Writer w(buf, sizeof buf);
		w.u32(0x504D4D53);
		w.u16(2);
		w.u8(3); // CONNECT
		w.u32(99);
		w.str(kBuild, 63);
		w.str("mute", 23);
		w.u64(cookie);
		w.u8(0);
		w.u32(0);
		CHECK(s.send(buf, w.len, to));
		CHECK(s.wait(1000));
		const int n = s.recv(buf, sizeof buf, from);
		mp::Reader r(buf, (size_t)n);
		r.u32();
		r.u16();
		const int type = r.u8();
		CHECK(r.u32() == 99);
		if (type == 8) {
			cookie = r.u64();
		} else {
			CHECK(type == 4); // ACCEPT
			r.u8();
			token = r.u32();
		}
	}
	CHECK(token != 0);
	for (int i = 0; i < 9000; i++)
		CHECK(mp_send(-1, 8, &i, sizeof i) == 0);
	bool left = false;
	for (int i = 0; i < 100 && !left; i++) {
		mp::Writer w(buf, sizeof buf);
		w.u32(0x504D4D53);
		w.u16(2);
		w.u8(6); // DATA
		w.u32(token);
		w.u32(1); // nothing has arrived
		w.u32(i);
		w.u32(0);
		w.u8(0);
		w.u32(0);
		w.u16(0);
		w.u8(0);
		CHECK(s.send(buf, w.len, to));
		left = pump(0.02, [](MpEvent* ev) { return ev && ev->type == MP_EV_PLAYER_LEFT; });
	}
	CHECK(left && mp_players() == 1);
	fprintf(stderr, "[host] a player who never acknowledged was dropped\n");
}

static int leaver()
{
	MpConfig c = config(MP_ROLE_CLIENT, "leaver");
	CHECK(mp_start(&c) == 0);
	CHECK(pump(5, [](MpEvent*) { return mp_link() == MP_LINK_CONNECTED; }));
	mp_leave("Left on purpose.");
	CHECK(mp_link() == MP_LINK_FAILED);
	CHECK(pump(1, [](MpEvent* ev) { return ev && ev->type == MP_EV_FAILED; }));
	char why[256];
	mp_link_message(why, sizeof why);
	CHECK(!strcmp(why, "Left on purpose."));
	sleepMs(500);
	mp_stop(); // no second goodbye after the first
	return 0;
}

static int stayer()
{
	MpConfig c = config(MP_ROLE_CLIENT, "stayer");
	CHECK(mp_start(&c) == 0);
	CHECK(pump(5, [](MpEvent*) { return mp_link() == MP_LINK_CONNECTED; }));
	CHECK(mp_send(0, 7, "", 0) == 0); // ready
	double start = now();
	CHECK(pump(5, [](MpEvent* ev) { return ev && ev->type == MP_EV_FAILED; }));
	char why[256];
	mp_link_message(why, sizeof why);
	fprintf(stderr, "[stayer] after %.2f s: %s\n", now() - start, why);
	CHECK(strstr(why, "closed") && now() - start < 1.5); // the timeout is 2 s
	return 0;
}

static int lonely()
{
	MpConfig c = config(MP_ROLE_CLIENT, "lonely");
	CHECK(mp_start(&c) == 0);
	CHECK(pump(15, [](MpEvent*) { return mp_link() == MP_LINK_FAILED; }));
	char msg[256];
	mp_link_message(msg, sizeof msg);
	fprintf(stderr, "[lonely] %s\n", msg);
	CHECK(strstr(msg, "No game answered"));
	return 0;
}

int main(int argc, char** argv)
{
	alarm(180); // a failed check in a child must not leave the host waiting forever
	if (argc == 5) {
		const std::string role = argv[1];
		g_port                 = atoi(argv[2]);
		if (role == "client")
			return client(atoi(argv[3]), !strcmp(argv[4], "linger"));
		if (role == "refused")
			return refused(argv[3], argv[4]);
		return role == "leaver" ? leaver() : role == "stayer" ? stayer() : role == "lonely" ? lonely() : 1;
	}
	versionTests();
	readerTests();
	srand((unsigned)time(nullptr) ^ (unsigned)getpid());
	g_port = 30000 + rand() % 20000;
	g_onEvent = hostEvent;
	MpConfig h = config(MP_ROLE_HOST, "host", kBuild, 0.33f);
	h.maxPlayers = kPlayers;
	CHECK(mp_start(&h) == 0);
	CHECK(mp_max_players() == kPlayers);
	CHECK(mp_link() == MP_LINK_CONNECTED && mp_local_slot() == 0);
	mp_set_host_status("Delfino Plaza");
	// a host still choosing its file takes nobody yet
	mp_set_accepting(0);
	CHECK(exitedOk(spawn("refused", kBuild, "choosing a save file")));
	mp_set_accepting(1);
	probe();

	pid_t kids[3];
	kids[0] = spawn("client", "1");
	kids[1] = spawn("client", "2");
	kids[2] = spawn("client", "3", "linger"); // killed later, to time out

	// a world snapshot as big as allowed, beside three players' full states
	static char world[MP_MAX_WORLD];
	memset(world, '.', sizeof world);
	world[0]                = 'W';
	world[MP_MAX_WORLD - 1] = 'w';
	mp_set_world(world, sizeof world);
	CHECK(pump(10, [](MpEvent*) { return mp_players() == 0xF; }));
	fprintf(stderr, "[host] 3 clients joined\n");
	// the fifth player and a different build are refused
	CHECK(exitedOk(spawn("refused", kBuild, "full")));
	CHECK(exitedOk(spawn("refused", "other-build", "different version")));

	// relay states and take every client's messages in order
	State mine = {0, 0, {}};
	mp_set_world(world, sizeof world);
	bool sentAll = false;
	uint32_t loose = 0;
	{
		uint8_t tooBig[401] = {};
		CHECK(mp_send_unreliable(-1, 11, tooBig, sizeof tooBig) == -1);
	}
	CHECK(pump(40, [&](MpEvent*) {
		mine.counter++;
		mp_set_local_state(&mine, sizeof mine);
		uint8_t l[300] = {};
		memcpy(l, &loose, 4);
		loose++;
		CHECK(mp_send_unreliable(-1, 11, l, sizeof l) == 0);
		if (!sentAll) {
			for (int i = 0; i < kMessages; i++) {
				uint32_t v = (uint32_t)i;
				CHECK(mp_send(-1, 8, &v, sizeof v) == 0);
			}
			// as big as a message can be: they do not fit beside the states
			// and the world, so they must go on their own
			for (int k = 0; k < kBigMessages; k++) {
				uint8_t big[MP_MAX_MESSAGE];
				for (int i = 0; i < MP_MAX_MESSAGE; i++)
					big[i] = (uint8_t)(i * 7 + k);
				CHECK(mp_send(-1, 10, big, sizeof big) == 0);
			}
			sentAll = true;
		}
		return g_got[1] == kMessages && g_got[2] == kMessages && g_got[3] == kMessages;
	}));
	fprintf(stderr, "[host] %d messages from each client, in order\n", kMessages);

	// find which slot the lingering client got, then kill it: it must time out
	sleepMs(1500); // its own checks finish (it reads our 300 messages)
	State st;
	int lingering = -1;
	for (int i = 1; i < MP_MAX_PLAYERS; i++)
		if (mp_remote_state(i, &st, sizeof st, nullptr))
			lingering = lingering < 0 ? i : lingering;
	kill(kids[2], SIGKILL);
	waitpid(kids[2], nullptr, 0);
	double killedAt = now();
	int left        = -1;
	CHECK(pump(6, [&](MpEvent* ev) {
		if (ev && ev->type == MP_EV_PLAYER_LEFT)
			left = ev->slot;
		return left >= 0;
	}));
	double waited = now() - killedAt;
	fprintf(stderr, "[host] killed client left after %.1f s (slot %d)\n", waited, left);
	CHECK(waited > 1.5 && waited < 4.0);
	(void)lingering;

	// the others leave politely: gone at once
	CHECK(mp_send(-1, 9, "", 0) == 0);
	int leftCount = 0;
	double start  = now();
	CHECK(pump(10, [&](MpEvent* ev) {
		if (ev && ev->type == MP_EV_PLAYER_LEFT)
			leftCount++;
		return leftCount == 2;
	}));
	fprintf(stderr, "[host] two clients said goodbye, gone after %.2f s\n", now() - start);
	CHECK(exitedOk(kids[0]));
	CHECK(exitedOk(kids[1]));
	CHECK(mp_players() == 1);
	mp_stop();

	// leaving says goodbye, both ways: the host drops a client that leaves at
	// once, and a client hears at once that the host closed (no timeout)
	g_port++;
	g_onEvent = nullptr;
	h.dropRate = 0;
	h.port     = (uint16_t)g_port;
	CHECK(mp_start(&h) == 0);
	neverAcknowledges();
	pid_t leaver = spawn("leaver");
	double joinedAt = 0;
	CHECK(pump(5, [&](MpEvent* ev) {
		if (ev && ev->type == MP_EV_PLAYER_JOINED)
			joinedAt = now();
		return ev && ev->type == MP_EV_PLAYER_LEFT;
	}));
	fprintf(stderr, "[host] a client that left was gone %.2f s after joining\n", now() - joinedAt);
	CHECK(joinedAt > 0 && now() - joinedAt < 1.0);
	CHECK(exitedOk(leaver));
	pid_t stayer = spawn("stayer");
	CHECK(pump(5, [](MpEvent* ev) { return ev && ev->type == MP_EV_MESSAGE && ev->kind == 7; }));
	mp_stop();
	CHECK(exitedOk(stayer));

	// a client with nobody to join gives up with a message
	pid_t pid = spawn("lonely");
	CHECK(exitedOk(pid));
	// bad settings are reported, not guessed at
	setenv("SMS_MULTIPLAYER", "join", 1);
	unsetenv("SMS_MULTIPLAYER_ADDRESS");
	MpConfig bad;
	CHECK(mp_config_from_env(&bad, kBuild) == -1);
	setenv("SMS_MULTIPLAYER_ADDRESS", "example.invalid:99999", 1);
	CHECK(mp_config_from_env(&bad, kBuild) == 1);
	CHECK(mp_start(&bad) == -1 && mp_link() == MP_LINK_FAILED);
	char msg[256];
	mp_link_message(msg, sizeof msg);
	fprintf(stderr, "[config] %s\n", msg);
	CHECK(strstr(msg, "port"));
	mp_stop();
	infoNoLongerThanAsked();
	browseTests();
	fprintf(stderr, "PASS\n");
	return 0;
}
