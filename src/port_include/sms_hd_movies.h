#ifndef SMS_HD_MOVIES_H
#define SMS_HD_MOVIES_H
#include <dolphin/types.h>
#ifdef __cplusplus
extern "C" {
#endif
BOOL port_draw_hd_thp(u8* y, u8* u, u8* v, s16 x, s16 pos_y,
                     s16 width, s16 height, s16 draw_width, s16 draw_height);
// The complete pack movies play from now; NULL when there is none or it is off.
const char* port_hd_cutscene_directory(void);
// Turns the installed pack on or off, whatever settings.txt said.
void port_hd_movies_play(int on);
// Whether settings.txt turned them on, and whether it named a pack's folder instead.
int port_hd_movies_wanted(void);
int port_hd_movies_folder_named(void);
// Where the game installs a pack of its own; it plays from there once complete.
const char* port_hd_movies_install_folder(void);
// Goes on with an install that was not finished. After port_dvd_init.
void port_hd_movies_resume(void);
// The movies a pack has, by the disc's file name without .thp; NULL after the last.
const char* port_hd_movie_name(int index);
#ifdef __cplusplus
}
#endif
#endif
