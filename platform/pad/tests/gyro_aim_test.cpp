// pad::GyroAim's arithmetic: the angle it gives the game against the angle the readings stand for.
#include "../gyro_aim.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

const float kRadians        = 3.14159265f / 180.0f;
const float kUnitsPerDegree = 65536.0f / 360.0f;
const int kController       = 1;

int g_failures;

void near(const char* what, float got, float want, float within)
{
	if (std::fabs(got - want) <= within)
		return;
	g_failures++;
	fprintf(stderr, "FAIL %s: %.2f degrees, wanted %.2f\n", what, got, want);
}

struct Turned {
	float right, up; // degrees
};

// Readings of a controller lying flat: `rate` degrees a second about its axes (x up, y to the left),
// `hz` readings a second, the angle taken `ticks` times a second.
class Readings {
public:
	explicit Readings(int hz) : m_hz(hz), m_time(1000000) {}

	Turned over(pad::GyroAim& aim, float seconds, const pad::Vec3& rate, int ticks = 120)
	{
		const float gravity[3] = { 0.0f, 9.81f, 0.0f };
		const float turn[3]    = { rate.x * kRadians, rate.y * kRadians, rate.z * kRadians };
		Turned sum             = { 0.0f, 0.0f };
		const int count        = (int)std::lround(seconds * m_hz);
		int taken              = 0;
		for (int i = 1; i <= count; i++) {
			m_time += 1000000 / m_hz;
			aim.accelerometer(kController, gravity);
			aim.gyroscope(kController, turn, m_time);
			for (; taken < i * ticks / m_hz; taken++)
				take(aim, sum);
		}
		take(aim, sum);
		return sum;
	}

private:
	static void take(pad::GyroAim& aim, Turned& sum)
	{
		int right, up;
		aim.take(&right, &up);
		sum.right += right / kUnitsPerDegree;
		sum.up += up / kUnitsPerDegree;
	}

	int m_hz;
	uint64_t m_time;
};

const pad::Vec3 kStill = { 0.0f, 0.0f, 0.0f };

} // namespace

int main()
{
	// As far at any sensor and frame rate.
	for (int hz : { 100, 250, 1000 })
		for (int ticks : { 30, 60, 120 }) {
			pad::GyroAim aim;
			Readings readings(hz);
			readings.over(aim, 0.5f, kStill, ticks);
			near("60 to the right", readings.over(aim, 1.0f, { 0.0f, -60.0f, 0.0f }, ticks).right, 60.0f, 1.5f);
		}

	{
		pad::GyroAim aim;
		Readings readings(250);
		readings.over(aim, 0.5f, kStill);
		const Turned up = readings.over(aim, 0.5f, { 30.0f, 0.0f, 0.0f });
		near("15 up", up.up, 15.0f, 0.5f);
		near("15 up, sideways", up.right, 0.0f, 0.5f);
	}

	// A sensor that reads a slow turn at rest: the aim does not drift.
	{
		pad::GyroAim aim;
		Readings readings(250);
		const pad::Vec3 rest = { 1.0f, -3.0f, 2.0f };
		readings.over(aim, 1.5f, rest);
		const Turned drift = readings.over(aim, 60.0f, rest);
		near("a minute at rest, sideways", drift.right, 0.0f, 0.5f);
		near("a minute at rest, up", drift.up, 0.0f, 0.5f);
	}

	// The options.
	{
		pad::GyroAim aim;
		Readings readings(250);
		readings.over(aim, 0.5f, kStill);
		aim.speed   = 200;
		aim.invertY = true;
		near("inverted, twice as far", readings.over(aim, 0.5f, { 20.0f, 0.0f, 0.0f }).up, -20.0f, 1.0f);
	}

	if (!g_failures)
		puts("gyro aim: ok");
	return g_failures != 0;
}
