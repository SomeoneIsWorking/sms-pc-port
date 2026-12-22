---
id: 0014
title: Skip every moment Mario cannot be controlled
status: done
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
- 2026-12-15: measured (plaza, 960x720, presenting every frame): about 16 M instructions and 5.8 ms
  of the main thread a field, most of it the game's own work rather than sms_gx, so a fast-forward
  through the presenter alone would be about 3x real time. The director's catch-up loop is used
  instead: `TMarDirector::direct` multiplies the frame's time, so it runs 16 times the simulation
  ticks per drawn frame (`src/fast_forward.cpp`, patch `zzzzzzzzzzzz-demo-skip-01`, which replaces
  plan 0009's shot cut). Starts on A in director states 2, 3, 7, or 4 with a camera shot or Mario
  in a scripted status (not a billboard, not the title stage); stops at the first tick Mario can
  move, on a conversation, prompt, pause, map or stage exit, or after two minutes of play. Sound
  effects are gated off while it runs.
- 2026-12-15: Sirena hotel rise (`tools/regress/demo_skip.py`): with A the hotel shot's 1800 ticks
  ran in 117 game frames and the Shine shot's 720 in 12, and back in play the Shine is landed and
  collectable (state 0x11, collision on); `--negative` runs both at the game's 4 ticks a frame
  and the Shine lands the same. Still to show in the game: Shine Get, a stage entry, a lost life,
  a warp pipe.
- 2026-12-22: shown in the game, in drawn frames at 60 a second. Shine Get to play in the plaza, its entry skipped
  too: 375 with A, 1329 without. A portal's entry: the rest of Mario's jump at once. A lost life: the skip was held
  up by the closing wipe's 2.2 s wait, which `TSMSFader` counts in drawn frames; `hastenFade` now runs it with the
  ticks, and the plaza loads 1.6 s after the press instead of 3.9 s. `demo_skip.py` passes. Still to show: a warp
  pipe.
- 2026-12-22: a warp pipe (the plaza's, to stage 8) has no script of Mario's: touching it plays a camera shot of 120
  drawn frames, then the stage is left. A ends the shot in the next frame, and the arrival skips as any stage's entry.
  Every moment in the list above is shown.
