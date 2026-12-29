#ifndef PORT_GYRO_FLUDD_H
#define PORT_GYRO_FLUDD_H

// What the controller's turn aims in the game (src/gyro_fludd.cpp): the hooks of
// decomp-patches/zzzzzzzzzzzz-gyro-aim.patch.

#include <dolphin/types.h>

class TMario;

// Once a movement tick, before Mario moves: takes the pad's turn and gives it to what is aimed.
void port_gyro_aim_tick(TMario* mario);
// Added to the direction the control stick gives, while he sprays on the move.
s16 port_gyro_stick_yaw(const TMario* mario);
// FLUDD's tilt in the spray-in-place stance.
s16 port_gyro_tilt(const TMario* mario, s16 angle, s16 min, s16 max);
// This tick's turn of the close-up camera and of the camera behind Mario.
s16 port_gyro_view_yaw();
s16 port_gyro_follow_yaw();
// The tilt of the camera behind Mario, up negative.
s16 port_gyro_follow_pitch();
// The aim view's height ratio moved so that its pitch, `low` at 0 to `high` at 1, turns with the pad.
f32 port_gyro_view_ratio(f32 ratio, s16 low, s16 high);
// The pad has aimed since Mario took the spray-in-place stance.
bool port_gyro_stance();

#endif
