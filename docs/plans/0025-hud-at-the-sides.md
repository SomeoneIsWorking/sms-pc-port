---
id: 0025
title: The HUD sits at the screen's sides
status: in-progress
created: 2026-12-22
---

# The HUD sits at the screen's sides

Asked for by the user on 2026-12-22 (device not said): on a wide picture the HUD's pieces belong at the sides,
not where the 4:3 picture had them.

## Design

- `widescreen_hud = edges` becomes the default everywhere: the game itself, the packages and RecompLauncher's
  settings. `centre` stays as the choice for the original places.
- Every gameplay piece goes to its side: counters, life meter, water gauge, timers, red coins, the radar. Pieces
  that belong to the middle (messages, GO!, menus) stay there. Pieces found in the middle by mistake are fixed.

## Progress

- 2026-12-22: recorded.
