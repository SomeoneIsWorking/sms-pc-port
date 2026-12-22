#ifndef PORT_QUIT_HOLD_H
#define PORT_QUIT_HOLD_H

#ifdef __cplusplus
extern "C" {
#endif

// Between two frames of the game: while the quit prompt is open the game holds here, still and silent under
// it. An online game runs on, as its world is shared.
void port_quit_hold(void);

#ifdef __cplusplus
}
#endif

#endif
