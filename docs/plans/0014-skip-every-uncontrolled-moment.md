---
id: 0014
title: Skip every moment Mario cannot be controlled
status: in-progress
created: 2026-12-15
---

# Skip every moment Mario cannot be controlled

Requested by the user on 2026-12-15 (Fedora desktop), following plan 0009.

## Request

Ideally any stretch where the player cannot move Mario can be skipped, for example a Shine or other
collectable appearing with its animation, not only the director's camera shots. The skip button is
A, as the port has it now, and stays A.

## Survey (static, 2026-12-15)

Where the player cannot move Mario:

- Director camera shots, game mode 3 (`TMarDirector::updateGameMode`): about 36 callers queue them
  through `fireStartDemoCamera` (Shines appearing, bosses, gates, map events, NPC events). Plan 0009
  ends the shot on A, B or Start. Only three shots carry a callback that hears the end
  (`TShine::appearWithTimeCallback`, `hoseiDiveCameraCallback`, `TFerrisWheel::becomeCalmlyCallback`,
  plus NpcEvent's `ReviveSunflowerCallBack`); every other object in a shot runs on its own timer.
- Shine appearing (`TShine::appearWithDemo`, MoveBG/Item.cpp): the flight (`STATE_UNKB`, rise,
  circle, land `STATE_UNKF`, then collectable `STATE_UNK11`) is timed to the shot's length. Skipping
  the shot only ends the camera: the Shine flies on with collision off, so the player still waits.
- Objects timed to other shots (the Sirena hotel rising, Delfino's lighthouse and Pianta shop
  raising, bosses' defeats): ending the camera leaves them moving after control returns.
- Mario's scripted statuses (`MARIO_STATUS_TYPE_DEMO`, Player/MarioStatus.hpp): `WIN_DEMO` (Shine
  Get pose), `WARP_IN`/`WARP_OUT`, `DOOR_OPEN_R/L`, `BOTTLE_IN`, `SINK_LOSER`/`DOWN_LOSER` (lost a
  life), `ELEC_DOWN`/`ELECTRIC_DAMAGE`/`FOOT_DOWN`, `NOMOTION`, `DISAPPEAR`, `READ_BILLBOARD`.
- A stage's opening flyover (`STATE_UNK1`): retail already ends it on A, B or Start.
- Conversations (modes 1, 2, 4) and billboards: A turns the text; they stay as they are.

## Design

Two ways to end these "the way their natural end ends them":

1. Per case: each owner gets a finish step run when its stretch is skipped (the Shine set down at
   its place in `STATE_UNK11` with collision on, the hotel at its top, ...). Instant, but one piece
   of code per object and per status, each a chance to leave a state the natural end would not.
2. Fast-forward: while Mario cannot be controlled, A runs the game's own logic as fast as the
   machine allows, without presenting frames and with sound effects muted, until control returns
   (or the next conversation). Every object ends exactly where its own code puts it; one owner for
   every case. It takes the machine's time to run the remaining ticks (not measured yet), not zero.

Chosen 2026-12-15 (Fedora desktop): fast-forward. The user asked what happens if a dialog opens and
Mario never gets control back: the fast-forward also stops as soon as anything waits for the player
(a conversation or its camera, director modes 1, 2 and 4; a billboard; a save or memory card
prompt; the pause menu; a movie; a stage change), and after a cap on ticks.

## Progress

- 2026-12-15: recorded.
