---
id: 0031
title: Some options need a restart or the next area
status: investigating
symptom: 120 fps cannot be chosen, or HD Textures is missing from OPTIONS, unless the game started with it
state_items: [S021]
tags: [menu, frame-rate, textures, widescreen]
created: 2026-12-29
updated: 2026-12-29
---

The user wants every option to take effect while the game runs, with no note about a restart (2026-12-29, Fedora desktop).
For the release after 1.1.0.

- Needs a restart: Frame Rate at 120 (only when the game started at 120); HD Textures (not shown when the game started
  with them off, as the pack is looked for at the start only).
- Waits for the next area: Frame Rate, Screen Format, Character (F4 switches that one at once).

Causes, read in the code:

- 120: `port_vi_multiplier` is set once, in `port_init` (`platform/port_runtime.cpp`), and `frame_rate_count` hides 120
  without it.
- Frame Rate: the game reads `port_frame_rate` only as a director starts (`framerate-01-gameplay-60fps.patch`).
- HD Textures: `hiresEnabled` scans for the pack once (`platform/gx/src/gx_hires.cpp`); `texturesAvailable` hides the
  option when that scan was skipped.
- Screen Format: `wideSet` keeps the new width until an area loads (`platform/gx/src/gx_settings_extra.cpp`), as the
  camera takes it when it is set up.
- Character: `option_set` only selects (`platform/misc/port_character.cpp`); `CHARACTER_NEXT` already switches live.
