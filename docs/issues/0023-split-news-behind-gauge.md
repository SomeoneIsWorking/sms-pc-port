---
id: 0023
title: In split screen the news line runs behind player 1's water gauge
status: resolved
symptom: With two players side by side, part of the scrolling news at the bottom is hidden by the left view's water gauge
state_items: [S013]
tags: [ui, coop, hud]
created: 2026-12-22
updated: 2026-12-30
---

Seen while a second player joined on a controller (plaza, `SMS_WARP=1,8`, widescreen, HUD at the edges).

The news is shared, so it is drawn once across the middle of the picture; each view has its own gauge at its
right, and the left view's sits on the same place.

Cause: `ext/coop/game/coop.cpp`, `drawHuds`, drew the shared part of the HUD first and both players' meters over it.

Fix: the shared part is drawn last. Seen in the plaza with two players (2026-12-30): the news runs over the gauge and can
be read all along.
