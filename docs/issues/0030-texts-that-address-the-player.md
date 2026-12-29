---
id: 0030
title: Some texts address the player
status: open
symptom: Some labels, help lines and messages say you or your where the thing's name would do
state_items: [S021]
tags: [text, menu]
created: 2026-12-29
updated: 2026-12-29
---

The user finds "you" and "your" in labels, help lines and messages excessive (2026-12-29, Fedora desktop): the text names
the thing. Questions games usually ask, such as the quit prompt's, stay.

- Done: the gyro options.
- Left, each with the next change to that text: help lines in `platform/pad/pad.cpp`, `platform/misc/port_settings.cpp`,
  `port_character.cpp` and `gx_settings_extra.cpp`; the Multiplayer page and its notices (`ext/multiplayer`); the disc
  window (`setup/`) and `recomplauncher.json`.
