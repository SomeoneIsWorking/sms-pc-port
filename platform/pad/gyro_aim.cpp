#include "gyro_aim.h"

#include <algorithm>
#include <cmath>

namespace pad {
namespace {

const float kGravity   = 9.80665f;
const float kUnits     = 65536.0f / 6.28318531f; // the game's angle units in a radian
const float kLongestStep = 0.1f;    // s: a longer gap between samples is a pause, not a turn
const float kNoise     = 0.02f;     // rad/s: turns slower than this fade out
const float kWatch     = 0.5f;      // s of quiet samples that count as rest
const float kRestGyro  = 0.03f;     // rad/s and m/s^2 the readings may vary by at rest
const float kRestAccel = 0.3f;
const float kFirstBias = 0.2f;      // rad/s a resting gyro may read before its first rest, and off the last one after
const float kLaterBias = 0.04f;
const float kUpRate    = 2.0f;      // how fast up follows the accelerometer, per second
// GamepadMotionHelpers' player space (Jibb Smart, MIT): a pad held at an angle still turns easily
const float kYawRelax  = 1.41f;

Vec3 vec(const float v[3]) { return Vec3{ v[0], v[1], v[2] }; }
Vec3 operator+(const Vec3& a, const Vec3& b) { return Vec3{ a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3 operator-(const Vec3& a, const Vec3& b) { return Vec3{ a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3 operator*(const Vec3& a, float s) { return Vec3{ a.x * s, a.y * s, a.z * s }; }
float length(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
Vec3 cross(const Vec3& a, const Vec3& b)
{
	return Vec3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
Vec3 least(const Vec3& a, const Vec3& b) { return Vec3{ std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z) }; }
Vec3 most(const Vec3& a, const Vec3& b) { return Vec3{ std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z) }; }
bool finite(const Vec3& a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

} // namespace

MotionSensor::MotionSensor()
    : m_bias(), m_up{ 0.0f, 1.0f, 0.0f }, m_accel(), m_haveAccel(false), m_haveUp(false), m_haveBias(false), m_time(0)
    , m_gyroMin(), m_gyroMax(), m_gyroSum(), m_accelMin(), m_accelMax(), m_watched(0.0f), m_samples(0)
{
}

void MotionSensor::accelerometer(const float a[3])
{
	const Vec3 v = vec(a);
	if (!finite(v))
		return;
	m_accel     = v;
	m_haveAccel = true;
}

// A controller that lies still reads its own error: the mean of a quiet stretch is taken off from then on.
void MotionSensor::learnRest(const Vec3& gyro, float dt)
{
	if (m_samples == 0) {
		m_gyroMin = m_gyroMax = gyro;
		m_accelMin = m_accelMax = m_accel;
		m_gyroSum = Vec3();
		m_watched = 0.0f;
	}
	m_gyroMin  = least(m_gyroMin, gyro);
	m_gyroMax  = most(m_gyroMax, gyro);
	m_accelMin = least(m_accelMin, m_accel);
	m_accelMax = most(m_accelMax, m_accel);
	m_gyroSum  = m_gyroSum + gyro;
	m_watched += dt;
	m_samples++;
	if (length(m_gyroMax - m_gyroMin) > kRestGyro || length(m_accelMax - m_accelMin) > kRestAccel) {
		m_samples = 0;
		return;
	}
	if (m_watched < kWatch)
		return;
	const Vec3 mean = m_gyroSum * (1.0f / m_samples);
	m_samples       = 0;
	if (length(mean - m_bias) < (m_haveBias ? kLaterBias : kFirstBias)) {
		m_bias     = mean;
		m_haveBias = true;
	}
}

void MotionSensor::followGravity(const Vec3& turn, float dt)
{
	const float force = length(m_accel);
	if (!m_haveAccel || force <= 0.0f)
		return;
	const Vec3 measured = m_accel * (1.0f / force);
	if (!m_haveUp) {
		m_up     = measured;
		m_haveUp = true;
	}
	m_up = m_up + cross(m_up, turn) * dt; // up stays where it is while the controller turns
	if (std::fabs(force - kGravity) < 0.2f * kGravity) // not while it is shaken
		m_up = m_up + (measured - m_up) * std::min(1.0f, kUpRate * dt);
	const float len = length(m_up);
	m_up            = len > 0.001f ? m_up * (1.0f / len) : measured;
}

void MotionSensor::gyroscope(const float w[3], uint64_t microseconds, float* right, float* up)
{
	*right = *up = 0.0f;
	const Vec3 gyro = vec(w);
	if (!finite(gyro) || (m_time && microseconds == m_time))
		return;
	const float dt = m_time && microseconds > m_time ? (microseconds - m_time) * 1e-6f : 0.0f;
	m_time         = microseconds;
	if (dt <= 0.0f || dt > kLongestStep) {
		m_samples = 0;
		return;
	}
	learnRest(gyro, dt);
	Vec3 turn        = gyro - m_bias;
	const float rate = length(turn);
	followGravity(turn, dt);
	if (rate < kNoise)
		turn = turn * (rate / kNoise);
	// the turn about the real vertical, however the controller is held; rolling it does nothing
	const float level = turn.y * m_up.y + turn.z * m_up.z;
	const float most  = std::sqrt(turn.y * turn.y + turn.z * turn.z);
	*right            = -std::copysign(std::min(std::fabs(level) * kYawRelax, most), level) * dt;
	*up               = turn.x * dt;
}

GyroAim::GyroAim() : enabled(true), always(false), invertY(false), speed(100), m_source(-1), m_right(0.0f), m_up(0.0f) {}

MotionSensor& GyroAim::sensorOf(int controller)
{
	for (size_t i = 0; i < m_controllers.size(); i++)
		if (m_controllers[i].id == controller)
			return m_controllers[i].sensor;
	const Controller c = { controller, MotionSensor() };
	m_controllers.push_back(c);
	return m_controllers.back().sensor;
}

void GyroAim::accelerometer(int controller, const float a[3]) { sensorOf(controller).accelerometer(a); }

void GyroAim::gyroscope(int controller, const float w[3], uint64_t microseconds)
{
	float right, up;
	sensorOf(controller).gyroscope(w, microseconds, &right, &up);
	if (m_source < 0)
		m_source = controller;
	if (controller != m_source || !enabled)
		return;
	const float k = kUnits * speed / 100.0f;
	m_right += right * k;
	m_up += invertY ? -up * k : up * k;
}

void GyroAim::used(int controller)
{
	for (size_t i = 0; i < m_controllers.size(); i++)
		if (m_controllers[i].id == controller)
			m_source = controller;
}

void GyroAim::removed(int controller)
{
	for (size_t i = 0; i < m_controllers.size(); i++)
		if (m_controllers[i].id == controller) {
			m_controllers.erase(m_controllers.begin() + i);
			break;
		}
	if (m_source == controller)
		m_source = -1;
}

void GyroAim::drop() { m_right = m_up = 0.0f; }

void GyroAim::take(int* right, int* up)
{
	*right = (int)m_right;
	*up    = (int)m_up;
	m_right -= *right;
	m_up -= *up;
}

} // namespace pad
