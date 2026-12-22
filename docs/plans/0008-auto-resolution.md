---
id: 0008
title: Auto resolution option
status: done
created: 2026-12-15
---

# Auto resolution option

Requested by the user on 2026-12-15 (Fedora desktop), item 8 of their list for the port.

## Request

Add an "Auto" resolution option.

## Design

The internal resolution (the EFB scale, platform/gx) gains an Auto value: the scale that makes the
picture as wide in pixels as it is on screen (gx_resolution_fit.cpp, the same fit FSR 1's Native
mode uses, without the upscaler).

- `resolution = auto` in settings.txt (`SMS_GX_SCALE=auto`) starts with it, from the window's or
  the fullscreen display's size.
- The settings menu's Resolution lists Auto first; picking it applies the window's fit at once.
- While on, the scale follows the window: once a new drawable size (or picture shape) has held for
  ten presents, the renderer is resized to it. A scale that does not fit in video memory is not
  retried at that size.
- FSR 1 and NIS keep setting the scale from their mode; Auto resumes when they are turned off.

## Progress

- Done: a 960x720 window starts at 1.5x; resized to 1920x1080 it goes to 2.25x, to 800x600 to
  1.25x (`SDL_VIDEODRIVER=x11`, `xdotool windowsize`); the Graphics page shows Auto and "Drawing at
  960 x 792", and picking Auto from 2x resizes to that.
- 2026-12-15: sent upstream with plan 0005 as chasem-dev/sms-pc-port#432 (branch `pr/auto-resolution-options`,
  the commits cherry-picked onto upstream's main without our records; built there, not run: upstream
  cannot read the RVZ disc here). Screenshots: the fork's `pr-432-media` prerelease.
- 2026-12-15 (Fedora desktop, KDE at 250%): the user asked that a scaled desktop not hand the game a
  lower resolution. A 960x720 window drew at 960x720 (scale 1.5) because sdl2-compat 2.32.74 sets
  `SDL_VIDEO_WAYLAND_SCALE_TO_DISPLAY=1` at `SDL_Init`; gx_platform.cpp `openWindow` now sets it to 0 at
  override priority (the window was small, not stretched: 0024), and the same window draws at 2400x1800 (scale 3.75). Fullscreen: 3840x2160, 4.50.
