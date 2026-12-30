---
id: 0033
title: A page that lists each device and the player it plays for
status: done
created: 2026-12-30
---

The user wants every port with local multiplayer to have a page in its menu that lists each device with the player it plays
for (2026-12-30, passed on by the coordinating session). Whether more than one plays is no option.

- Joining and leaving stay as they are: the user named this game's way as the good example.
- The page lists the keyboard and mouse, each controller and the GameCube adapter's ports, each with its player or with none.
- Who plays with what is decided by Lucent's `player_devices`, not by a second rule. `platform/pad/pad.cpp` decides it today;
  it moves over with its behaviour unchanged.
- Borderlands 2 (its plan 0051) and X-Men (0266) have such a page to follow.

Built (2026-12-30): OPTIONS, Devices (`platform/pad/device_rows.cpp`). Each device's row says Player 1, Player 2 or Nobody and
changes it; a device being used has its name in gold. Seen in a hidden run with two pretend controllers inside the program:
giving, swapping, taking back, the refusal when Player 1 would have nothing to play with, and unplugging. The keyboard and
mouse are always Player 1's. Not looked at: real controllers, the GameCube adapter, the page on Windows.
