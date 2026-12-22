#ifndef SMS_MP_SANE_H
#define SMS_MP_SANE_H

// Numbers from the network, before the game computes with them.

namespace mp {

// No stage, speed, angle or frame is near this; infinity and NaN are not within it either.
const float kSaneMost = 1.0e6f;

inline bool sane(float v) { return v > -kSaneMost && v < kSaneMost; }

// The turn from one angle to another in degrees, the short way round.
inline float shortTurn(float from, float to)
{
	float d = to - from;
	while (d > 180.0f)
		d -= 360.0f;
	while (d < -180.0f)
		d += 360.0f;
	return d;
}

} // namespace mp

#endif
