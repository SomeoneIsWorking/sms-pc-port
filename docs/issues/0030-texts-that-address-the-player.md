---
id: 0030
title: Some texts address the player
status: open
symptom: Some labels, help lines and messages say you or your where the thing's name would do
state_items: [S021]
tags: [text, menu]
created: 2026-12-29
updated: 2026-12-30
---

The user finds "you" and "your" in labels, help lines and messages excessive (2026-12-29, Fedora desktop): the text names
the thing. Questions games usually ask, such as the quit prompt's, stay.

- Done: the gyro options; the OPTIONS pages' lines, the Multiplayer page included (2026-12-30).
- Left, each with the next change to that text: the multiplayer notices (`mp_game.cpp`, `mp_controller.cpp`, `mp_net.cpp`),
  the disc window (`setup/`) and `recomplauncher.json`.
