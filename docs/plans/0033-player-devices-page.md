---
id: 0033
title: A page that lists each device and the player it plays for
status: planned
created: 2026-12-30
---

The user wants every port with local multiplayer to have a page in its menu that lists each device with the player it plays
for (2026-12-30, passed on by the coordinating session). Whether more than one plays is no option.

- Joining and leaving stay as they are: the user named this game's way as the good example.
- The page lists the keyboard and mouse, each controller and the GameCube adapter's ports, each with its player or with none.
- Who plays with what is decided by Lucent's `player_devices`, not by a second rule. `platform/pad/pad.cpp` decides it today;
  it moves over with its behaviour unchanged.
- Borderlands 2 (its plan 0051) and X-Men (0266) have such a page to follow.
