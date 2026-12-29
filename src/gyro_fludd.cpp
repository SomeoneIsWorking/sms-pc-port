// Gyro aim: which part of the game the controller's turn aims, by what Mario does.
#include <Camera/Camera.hpp>
#include <Player/MarioAccess.hpp>
#include <Player/Mario.hpp>
#include <Player/WaterGun.hpp>
#include <System/MarioGamePad.hpp>

#include "port_gyro_aim.h"
#include "port_gyro_fludd.h"

extern "C" int port_coop_in_p2;

namespace {

// Left and up are the positive yaw and the negative pitch of the game's angles.
class GyroFludd {
public:
	void tick(TMario& mario);

	// `turn`, once: a camera that runs while Mario does not must not turn on
	static s16 once(s16& turn)
	{
		const s16 value = port_coop_in_p2 ? 0 : turn;
		if (!port_coop_in_p2)
			turn = 0;
		return value;
	}

	s16 mStickYaw; // the turn the camera, which the stick is read against, has yet to follow
	s16 mViewYaw, mViewPitch;
	s16 mFollowYaw, mFollowPitch;
	s16 mTilt;
	bool mStance;

private:
	enum Aim { AIM_NONE, AIM_VIEW, AIM_COASTER, AIM_STANCE, AIM_SPRAY };
	static Aim aimOf(TMario& mario);
	static bool spraysOnFoot(TMario& mario);

	s16 mCameraYaw;
};

GyroFludd sGyro;

bool GyroFludd::spraysOnFoot(TMario& mario)
{
	switch (mario.getStatus()) {
	case MARIO_STATUS_WAIT:
	case MARIO_STATUS_RUN:
	case MARIO_STATUS_WALK_END:
	case MARIO_STATUS_BRAKE:
	case MARIO_STATUS_BRAKE_END:
		break;
	default:
		return false;
	}
	TWaterGun* fludd = mario.getFludd();
	if (fludd == nullptr || !(mario.checkFlag(MARIO_FLAG_HAS_FLUDD) || mario.onYoshi()))
		return false;
	// the other nozzles do not throw water where he looks
	const int nozzle = fludd->getCurrentNozzleIndex();
	return (nozzle == TWaterGun::Spray || nozzle == TWaterGun::Yoshi) && fludd->isEmitting();
}

GyroFludd::Aim GyroFludd::aimOf(TMario& mario)
{
	if (gpCamera->isLButtonCamera())
		return AIM_VIEW;
	if (mario.getStatus() == MARIO_STATUS_TOROCCO)
		return AIM_COASTER;
	if (mario.getStatus() == MARIO_STATUS_SQUAT)
		return AIM_STANCE;
	return spraysOnFoot(mario) ? AIM_SPRAY : AIM_NONE;
}

void GyroFludd::tick(TMario& mario)
{
	int right, up;
	port_gyro_take(&right, &up);
	const Aim aim = aimOf(mario);

	const s16 cameraYaw = gpCamera->getUnk258();
	const s16 followed  = cameraYaw - mCameraYaw;
	mCameraYaw          = cameraYaw;
	if (aim != AIM_SPRAY)
		mStickYaw = 0;
	else if (mStickYaw > 0 && followed > 0)
		mStickYaw = followed < mStickYaw ? mStickYaw - followed : 0;
	else if (mStickYaw < 0 && followed < 0)
		mStickYaw = followed > mStickYaw ? mStickYaw - followed : 0;

	mViewYaw = mViewPitch = mFollowYaw = mFollowPitch = mTilt = 0;
	mStance = aim == AIM_STANCE && (mStance || right != 0 || up != 0);

	switch (aim) {
	case AIM_VIEW:
		mViewYaw   = -right;
		mViewPitch = -up;
		break;
	case AIM_COASTER:
		mario.mToroccoAngle += right; // as the stick's right adds to it
		mViewPitch = -up;
		break;
	case AIM_STANCE:
		mario.mFaceAngle.y -= right;
		mTilt = -up;
		if (right != 0 && !mario.getGamePad()->checkMeaning(TMarioGamePad::MEANING_0x2000))
			mario.setAnimation(TMario::ANIM_SQWAT, 1.0f);
		break;
	case AIM_SPRAY:
		mario.mFaceAngle.y -= right;
		mStickYaw -= right;
		mFollowYaw = -right;
		break;
	case AIM_NONE:
		if (port_gyro_always()) {
			mFollowYaw   = -right;
			mFollowPitch = -up;
		}
		break;
	}
}

} // namespace

void port_gyro_aim_tick(TMario* mario)
{
	if (mario == gpMarioOriginal && !port_coop_in_p2)
		sGyro.tick(*mario);
}

s16 port_gyro_stick_yaw(const TMario* mario)
{
	return mario == gpMarioOriginal && !port_coop_in_p2 ? sGyro.mStickYaw : 0;
}

s16 port_gyro_tilt(const TMario* mario, s16 angle, s16 min, s16 max)
{
	if (mario != gpMarioOriginal)
		return angle;
	const s16 tilt = GyroFludd::once(sGyro.mTilt);
	if (tilt == 0)
		return angle;
	const int tilted = angle + tilt;
	return tilted < min ? min : tilted > max ? max : tilted;
}

s16 port_gyro_view_yaw() { return GyroFludd::once(sGyro.mViewYaw); }
s16 port_gyro_follow_yaw() { return GyroFludd::once(sGyro.mFollowYaw); }
s16 port_gyro_follow_pitch() { return GyroFludd::once(sGyro.mFollowPitch); }

f32 port_gyro_view_ratio(f32 ratio, s16 low, s16 high)
{
	return low == high ? ratio : ratio + (f32)GyroFludd::once(sGyro.mViewPitch) / (f32)(high - low);
}

bool port_gyro_stance() { return sGyro.mStance && !port_coop_in_p2; }
