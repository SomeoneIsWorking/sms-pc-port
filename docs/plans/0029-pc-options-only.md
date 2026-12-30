---
id: 0029
title: Auto resolution by default, and only options a PC game has
status: in-progress
created: 2026-12-29
---

# Auto resolution by default, and only options a PC game has

Asked for by the user on 2026-12-29 (Fedora desktop), for the next release.

## Request

- Resolution starts on Auto: the window's real pixels, followed live as the window changes (plan 0008 made the option).
- OPTIONS holds only what a player would expect in a PC game's options; what is there for developers or for the port's
  own workings leaves the menu.

## Progress

- 2026-12-29: recorded.
- 2026-12-29: written, not built and not on `main` yet. Auto is the start value, and a graphics preset no longer sets the resolution. Out of the
  menu, still in `settings.txt`: aspect ratio, colour correction, TV and display gamma, HDR contrast, saturation and
  highlights, HD texture loading, shader warm-up, precise frame timing, prompt controller, soft trigger depth, memory
  card prompts, instant saves. The performance overlay shows only with `developer_tools`, as before. The list is the
  agent's; the user has not seen it.
- 2026-12-29: built; `sms_port_settings_test` passes, and a game with no resolution set starts on Auto (1280x800 on
  screen, scale 1.67).
- 2026-12-29: released in 1.1.0. OPTIONS looked at in the Linux package: Resolution shows Auto and the pages hold the
  shorter lists. Open: the user's word on what was taken out.
- 2026-12-31: with two players in split screen, Frame Rate (30, 60, 120), Screen Format (4 by 3, 16 by 9, 21 by 9) and
  Anti-Aliasing took effect at once and both views stayed right. Character is not offered on the user's computers: it shows
  only with a character pack in `mods/characters`, and no change of character was looked at.

## For the user (2026-12-31)

Is anything missed in OPTIONS? Taken out, still in `settings.txt`: aspect ratio, colour correction, TV and display gamma, HDR
contrast, saturation and highlights, HD texture loading, shader warm-up, precise frame timing, prompt controller, soft
trigger depth, memory card prompts, instant saves.
