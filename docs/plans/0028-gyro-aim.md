---
id: 0028
title: Gyro aim
status: in-progress
created: 2026-12-29
---

# Gyro aim

Asked for by the user on 2026-12-29 (Fedora desktop), passed on by the coordinator; to be played on the ROG Ally.

## Request

Turning the pad aims the water, in every mode in which the game lets the player steer it: the first-person look, standing
still with full spray, and running while spraying as far as the game's own aim goes there. It adds to the stick. Camera
and movement stay as they are while the player is not aiming.

- Options: on or off, speed, invert up/down, and when it works (while aiming, or always), among the port's other options.
  The defaults feel right untouched.
- Pads: the ROG Ally's own (through openSU, keeping the Xbox pictures), DualSense, Switch Pro, by SDL's sensor events.
- No drift at rest; the same aim speed at any frame rate, 30 or 60.
- Tested by a program that feeds sensor events through the shipping code, then one look in the game. The user judges the feel.

## Progress

- 2026-12-29: recorded.
- 2026-12-29: written, not built and not on `main` yet: the sensors, the four options on the Camera page, the hooks in the close-up view, the
  coaster, the stance and the run while spraying, and `sms_gyro_aim_test`. Open: building it, running the test, one look
  in the game, the feel on the Ally.
- 2026-12-29 (Fedora desktop): the user expects to play multiplayer over LAN rather than in split screen. By the code,
  each game's own controller aims that game's own player there; not tried in a LAN game yet. The split-screen limit
  (`docs/caveats.md`) can wait.
- 2026-12-29: built; `sms_gyro_aim_test` passes. Looked at in Bianco Hills on a hidden screen with motion events fed to
  SDL: the close-up view, the stance and the run while spraying turn and tilt the way the pad does, and an idle Mario
  and camera stay put. Not looked at: the coaster, Yoshi, "Always", a real pad's sensors, LAN. Open: the feel on the Ally.
- 2026-12-29: released in 1.1.0 and installed on the Ally. The user judges the feel there.
- 2026-12-30: `sms_gyro_aim_test` checks the arithmetic of `pad::GyroAim` alone; nothing feeds pretend sensor events or
  presses any more, by the user's rule that no test simulates input. A real pad is for the user to see.
- 2026-12-31: with the turn set in the game's own data, 9,600 units to the right: "Always" turned the camera by 9,596 and left Mario
  still; the coaster's view turned by 9,600; on Yoshi, Mario turned by 9,600 and the camera followed. Yoshi himself was not
  drawn, as he was mounted without his egg, so only the aim was seen there.

## For the user (2026-12-31)

Only a real pad can answer these, on the Ally:

- Do the speed and the directions feel right without touching the options?
- Does the aim stay still with the Ally lying on a table?
- In a LAN game, does each pad aim only its own player? By the code it does.
