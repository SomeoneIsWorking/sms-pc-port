#ifndef PORT_GYRO_AIM_H
#define PORT_GYRO_AIM_H

// Gyro aim, from the pad layer (platform/pad) to the game (src/gyro_fludd.cpp).

#ifdef __cplusplus
extern "C" {
#endif

// How far player 1's controller turned since the last call, in the game's angle units (65536 a
// full circle), to the right and up, with the player's speed and inversion. 0, 0 with gyro aim off.
void port_gyro_take(int* right, int* up);
// 1 when the pad turns the camera too while nothing is aimed.
int port_gyro_always(void);

#ifdef __cplusplus
}
#endif

#endif
