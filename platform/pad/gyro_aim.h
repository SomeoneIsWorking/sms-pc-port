// Gyro aim: how far the player turned the controller, from its motion sensors, as an angle the
// game's cameras and FLUDD can add (src/gyro_fludd.cpp). platform/pad/pad.cpp feeds it SDL's
// sensor events and owns its options.
#ifndef PORT_PAD_GYRO_AIM_H
#define PORT_PAD_GYRO_AIM_H

#include <cstdint>
#include <vector>

namespace pad {

struct Vec3 {
	float x, y, z;
};

// One controller's sensors, in SDL's axes: x right, y up out of its face, z towards the player;
// radians and metres per second squared.
class MotionSensor {
public:
	MotionSensor();
	void accelerometer(const float a[3]);
	// The turn since the last sample, in radians to the right and up.
	void gyroscope(const float w[3], uint64_t microseconds, float* right, float* up);

private:
	void learnRest(const Vec3& gyro, float dt);
	void followGravity(const Vec3& turn, float dt);

	Vec3 m_bias, m_up, m_accel; // the gyro's reading at rest; up, a unit vector; the last acceleration
	bool m_haveAccel, m_haveUp, m_haveBias;
	uint64_t m_time; // of the last sample, 0 before it
	// the stretch of samples watched for rest
	Vec3 m_gyroMin, m_gyroMax, m_gyroSum, m_accelMin, m_accelMax;
	float m_watched;
	int m_samples;
};

class GyroAim {
public:
	GyroAim();

	bool enabled;
	bool always;    // the camera follows the pad when nothing is aimed too
	bool invertY;
	int speed;      // percent: at 100 the aim turns as far as the controller does

	void accelerometer(int controller, const float a[3]);
	void gyroscope(int controller, const float w[3], uint64_t microseconds);
	void used(int controller);    // a button of it was pressed: it aims from now on, if it has a gyro
	void removed(int controller);
	void drop();                  // forgets the turn not taken yet
	// The turn since the last take, in the game's angle units (65536 a full circle), to the right and up.
	void take(int* right, int* up);

private:
	struct Controller {
		int id;
		MotionSensor sensor;
	};
	MotionSensor& sensorOf(int controller);

	std::vector<Controller> m_controllers;
	int m_source; // the controller that aims, -1 none yet
	float m_right, m_up;
};

} // namespace pad

#endif
