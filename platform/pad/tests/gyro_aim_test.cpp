// Gyro aim from SDL's sensor events to the angle the game takes: a made-up controller is turned in
// the hand, its events go through PADRead's event path (platform/pad/pad.cpp), and what the game
// would turn FLUDD by is compared with what the hand did.
#include "port_gyro_aim.h"
#include "port_settings.h"
#include "port_bug_report.h"
#include "port_coop.h"
#include "port_hud_settings.h"
#include "port_paths.h"
#include "gc_adapter.h"
#include <dolphin/pad.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

union SDL_Event {
	struct {
		u32 type, timestamp;
		s32 which, sensor;
		float data[3];
		unsigned long long timestamp_us;
	} sensor;
	struct {
		u32 type, timestamp;
		s32 which;
		u8 button, state, p1, p2;
	} button;
	u8 raw[56];
};

namespace {

const double kPi = 3.14159265358979;
const float kUnitsPerDegree = 65536.0f / 360.0f;

void (*g_callback)(const SDL_Event*);
std::vector<SDL_Event> g_queue;
bool g_sensorsOn;
int g_failures;

struct V {
	double x, y, z;
};

// How the controller is held: the direction up, in its own axes (SDL's: x right, y out of its face,
// z towards the player).
V held(double tiltDegrees)
{
	const double a = tiltDegrees * kPi / 180.0;
	return V{ 0.0, std::cos(a), -std::sin(a) };
}

struct Hand {
	int id;
	double sensorHz;
	V up;
	V turn; // degrees a second about its own axes, right-handed
	V error; // what its gyro reads at rest, rad/s
	double noise;
	double time, next;
	bool clock; // its events carry the sensor's own time
	std::mt19937 random;

	Hand(int id, double hz, double tilt)
	    : id(id), sensorHz(hz), up(held(tilt)), turn{ 0, 0, 0 }, error{ 0, 0, 0 }, noise(0.0), time(1.0), next(1.0), clock(true)
	    , random(7)
	{
	}
	// Turns about the real vertical, to the right positive.
	void turnRight(double degreesPerSecond) { turn = V{ -up.x * degreesPerSecond, -up.y * degreesPerSecond, -up.z * degreesPerSecond }; }
	void send(int sensor, const V& v, double jitter)
	{
		std::normal_distribution<double> n(0.0, jitter > 0.0 ? jitter : 1e-12);
		SDL_Event e;
		memset(&e, 0, sizeof e);
		e.sensor.type         = 0x659;
		e.sensor.timestamp    = (u32)(next * 1000.0);
		e.sensor.which        = id;
		e.sensor.sensor       = sensor;
		e.sensor.data[0]      = (float)(v.x + n(random));
		e.sensor.data[1]      = (float)(v.y + n(random));
		e.sensor.data[2]      = (float)(v.z + n(random));
		e.sensor.timestamp_us = clock ? (unsigned long long)(next * 1e6) : 0;
		g_queue.push_back(e);
	}
	// The samples of the next `seconds`; the pose follows a tilt.
	void run(double seconds)
	{
		time += seconds;
		const double k = kPi / 180.0;
		while (next <= time) {
			const V w = { turn.x * k, turn.y * k, turn.z * k };
			const double dt = 1.0 / sensorHz;
			const V d = { up.y * w.z - up.z * w.y, up.z * w.x - up.x * w.z, up.x * w.y - up.y * w.x };
			up = V{ up.x + d.x * dt, up.y + d.y * dt, up.z + d.z * dt };
			const double l = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
			up = V{ up.x / l, up.y / l, up.z / l };
			send(1, V{ up.x * 9.81, up.y * 9.81, up.z * 9.81 }, noise * 5.0);
			send(2, V{ w.x + error.x, w.y + error.y, w.z + error.z }, noise);
			next += dt;
		}
	}
	void press()
	{
		SDL_Event e;
		memset(&e, 0, sizeof e);
		e.button.type  = 0x651;
		e.button.which = id;
		g_queue.push_back(e);
		e.button.type = 0x652;
		g_queue.push_back(e);
	}
};

struct Turned {
	double right, up; // degrees
};

// The game plays for `seconds` at `fps`, reading the pad once a frame and aiming on `ticks` movement ticks.
Turned play(std::vector<Hand*> hands, double seconds, double fps, bool aims = true)
{
	Turned t = { 0.0, 0.0 };
	const int frames = (int)std::lround(seconds * fps);
	for (int i = 0; i < frames; i++) {
		for (size_t h = 0; h < hands.size(); h++)
			hands[h]->run(1.0 / fps);
		PADStatus status[4];
		PADRead(status);
		for (int tick = 0; aims && tick < (int)(120.0 / fps); tick++) {
			int right, up;
			port_gyro_take(&right, &up);
			t.right += right / kUnitsPerDegree;
			t.up += up / kUnitsPerDegree;
		}
	}
	return t;
}

void near(const char* what, double got, double want, double within)
{
	if (std::fabs(got - want) <= within)
		return;
	g_failures++;
	fprintf(stderr, "FAIL %s: %.2f degrees, wanted %.2f\n", what, got, want);
}

void setOption(const char* id, const char* value)
{
	int count;
	const PortSetting* s = port_pad_settings(&count);
	for (int i = 0; i < count; i++)
		if (!strcmp(s[i].id, id))
			for (int v = 0; v < s[i].count(); v++)
				if (!strcmp(s[i].valueName(v), value)) {
					s[i].set(v);
					return;
				}
	g_failures++;
	fprintf(stderr, "FAIL no option %s with %s\n", id, value);
}

int g_nextId = 1;
void unplug(int id)
{
	SDL_Event e;
	memset(&e, 0, sizeof e);
	e.button.type  = 0x654;
	e.button.which = id;
	g_queue.push_back(e);
	PADStatus status[4];
	PADRead(status);
	int right, up;
	port_gyro_take(&right, &up);
}

} // namespace

// What pad.cpp needs from the rest of the port.
extern "C" {
void sms_gx_set_event_callback(void (*cb)(const SDL_Event*)) { g_callback = cb; }
void sms_gx_pump_events(void)
{
	std::vector<SDL_Event> events;
	events.swap(g_queue);
	for (size_t i = 0; i < events.size(); i++)
		g_callback(&events[i]);
}
void GXPC_SetMotionSensors(int on) { g_sensorsOn = on != 0; }
void port_log(const char*, ...) {}
void port_savestate_hotkey(int) {}
void port_bug_report_request(void) {}
int port_character_switching(void) { return 0; }
int port_character_presses;
void port_hud_settings_toggle(void) {}
}
namespace port_paths {
std::string playerFile(const char*) { return "no-bindings-here"; }
}
void gc_adapter_start() {}
bool gc_adapter_read(GcAdapterInput*) { return false; }
bool gc_adapter_read_second(GcAdapterInput*) { return false; }
void gc_adapter_rumble(bool) {}
void gc_adapter_flush_rumble() {}

int main()
{
	unsetenv("SMS_GYRO_AIM");
	PADStatus status[4];
	PADRead(status);
	if (!g_sensorsOn) {
		g_failures++;
		fprintf(stderr, "FAIL the sensors are off without any setting\n");
	}

	// Flat in the hands, a pad held at an angle, a handheld's screen facing the player.
	const double tilts[] = { 0.0, 40.0, 80.0 };
	for (double tilt : tilts) {
		Hand pad(g_nextId++, 250.0, tilt);
		play({ &pad }, 0.5, 60.0);
		pad.turnRight(60.0);
		Turned t = play({ &pad }, 1.0, 60.0);
		near("turned right 60: right", t.right, 60.0, 1.0);
		near("turned right 60: up", t.up, 0.0, 0.5);
		pad.turn = V{ 30.0, 0.0, 0.0 };
		t        = play({ &pad }, 0.5, 60.0);
		near("tilted up 15: up", t.up, 15.0, 0.5);
		near("tilted up 15: right", t.right, 0.0, 0.5);
		unplug(pad.id);
	}

	// The aim turns as far at any sensor and frame rate.
	for (double hz : { 66.0, 200.0, 250.0, 1000.0 })
		for (double fps : { 30.0, 60.0, 120.0 })
			for (bool clock : { true, false }) {
				Hand pad(g_nextId++, hz, 60.0);
				pad.clock = clock;
				play({ &pad }, 0.5, fps);
				pad.turnRight(-45.0);
				near("45 to the left at another rate", play({ &pad }, 1.0, fps).right, -45.0, 1.5);
				unplug(pad.id);
			}

	// A gyro that reads 3 degrees a second at rest: still after a moment, and right afterwards.
	{
		Hand pad(g_nextId++, 250.0, 30.0);
		pad.error = V{ 0.02, -0.05, 0.03 };
		pad.noise = 0.002;
		play({ &pad }, 1.5, 60.0);
		Turned t = play({ &pad }, 60.0, 60.0);
		near("a minute at rest: right", t.right, 0.0, 0.5);
		near("a minute at rest: up", t.up, 0.0, 0.5);
		pad.turnRight(3.0);
		pad.noise = 0.01; // a hand is not a table
		near("a slow aim of 6", play({ &pad }, 2.0, 60.0).right, 6.0, 0.6);
		unplug(pad.id);
	}

	// What the player set.
	{
		Hand pad(g_nextId++, 200.0, 80.0);
		play({ &pad }, 0.5, 60.0);
		pad.turn = V{ 20.0, 0.0, 0.0 };
		setOption("gyroAimSensitivity", "200");
		setOption("gyroAimInvertY", "On");
		near("inverted, twice as fast", play({ &pad }, 1.0, 60.0).up, -40.0, 1.0);
		setOption("gyroAimSensitivity", "100");
		setOption("gyroAimInvertY", "Off");
		setOption("gyroAim", "Off");
		near("off", play({ &pad }, 1.0, 60.0).up, 0.0, 0.0);
		if (g_sensorsOn) {
			g_failures++;
			fprintf(stderr, "FAIL the sensors run with gyro aim off\n");
		}
		setOption("gyroAim", "On");

		// Turned while the game is paused: no jump when it goes on.
		pad.turn = V{ 0.0, 0.0, 0.0 };
		pad.turnRight(90.0);
		play({ &pad }, 2.0, 60.0, false);
		pad.turnRight(0.0);
		near("after a pause", play({ &pad }, 0.5, 60.0).right, 0.0, 4.0);
		unplug(pad.id);
	}

	// One controller seen twice (a remapper's beside it) does not aim twice; the one picked up aims.
	{
		Hand first(g_nextId++, 250.0, 40.0), second(g_nextId++, 250.0, 40.0);
		play({ &first, &second }, 0.5, 60.0);
		first.turnRight(30.0);
		second.turnRight(30.0);
		near("one controller seen twice", play({ &first, &second }, 1.0, 60.0).right, 30.0, 1.0);
		first.turnRight(0.0);
		second.press();
		near("the controller picked up", play({ &first, &second }, 1.0, 60.0).right, 30.0, 1.0);
	}

	if (!g_failures)
		puts("gyro aim: ok");
	return g_failures != 0;
}
