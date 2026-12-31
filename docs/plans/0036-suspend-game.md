---
id: 0036
title: A suspended game goes on at the exact moment
status: planned
created: 2026-12-31
---

# A suspended game goes on at the exact moment

Asked for by the user for the ports (2026-12-31): after openSU's Suspend game, and later after Android closed the game in the
background, it goes on as if it had only been away. The shared part is `shared/game-suspend` (openSU's session owns it);
Zelda 3D takes it up first, and this port after it. Only planned here for now.

## What is there

`docs/SAVE-STATES.md`: an exact state is MEM1, ARAM and the game's globals, about 24 MB, saved and loaded between two frames
(`ApplicationSaveStateFrame`), and a new run of the same build can load it (`SMS_LOAD_STATE`).

## Design

- `platform/savestate` stays the one owner of what a state is. Its chunks become the named parts of `game_suspend::State`; the
  suspended game is a file of `game_suspend::Store`, never one of the player's states or saves. No second format.
- `game_suspend::Keeper::service` is called where the frame loop takes state requests now. Its `take` answers `NotYet` where a
  save waits today (disc, interrupts, sound) and `NotNow` with a reason where none is possible.
- openSU's SDK gets a small owner in `platform/`: `suspend` and `resume` go to the Keeper, `saves().suspend` follows whether a
  state can be taken. The game closes after `suspendDone`.
- A start that goes on boots straight into the state's area behind black, as `SMS_WARP_DIRECT` does, loads the state exactly
  once the level's threads wait as they did, and fades in. The logos, title and file select do not show.
- Quitting from the game's own menu clears it.

## To settle first, each by a try

1. The pause menu: a player suspends from there most often, and a state is only saved while a level plays. Take it in the pause
   menu itself, so that it goes on paused.
2. What cannot be taken today: the title and file select, a movie, a level being loaded. Keep the state from before the stretch,
   or finish the load first; name to the user what is left.
3. An update between suspending and going on: the exact state needs the identical build. The portable part puts Mario back in his
   place with his progress, which is not the exact moment, so the update waits or the player is told.
4. Outside the state today: split screen's second player, native mods' own memory, the character shown, music streamed by
   Super Mario Eclipse. Online and local network games cannot be suspended, as the others play on.
5. The time between the request and the file on disk, measured on the Ally.

## Android

There is no Android package of this version (S016). When there is one, its leave calls the same Keeper.

## Check

openSU's `tools.port_check --suspend` against the hidden game; then a suspend in a level, in the pause menu and in Delfino Plaza,
each gone on in a new process and compared with a picture from before.
