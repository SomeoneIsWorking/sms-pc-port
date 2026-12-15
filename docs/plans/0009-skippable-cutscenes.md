---
id: 0009
title: More skippable cutscenes
status: done
created: 2026-12-15
---

# More skippable cutscenes

Requested by the user on 2026-12-15 (Fedora desktop), item 9 of their list for the port.

## Request

Make more cutscenes skippable, like the in-game ones are.

## Design

Movies already end on A (zz-movie-skip), and retail ends a stage's opening flyover on A, B or
Start (`TMarDirector::changeState`, STATE_UNK1; not in Delfino Plaza episodes 1 and 9). The
cutscenes played during play are camera shots the director queues (`fireStartDemoCamera`) and
plays in game mode 3, or 4 for a conversation's camera; retail lets none of them be skipped.

- In mode 3, A, B or Start end the current shot as its natural end does (same callbacks, same
  camera release); the next queued shot then plays, so each press skips one shot
  (`decomp-patches/zzzzzzzzzzzz-demo-skip-01-camera-shots.patch`).
- The pad gives a demo only Start's meaning (`PAD_FLAG_0x10`), so the buttons' triggers are read.
- The press is spent with `resetButtons`: a frame's last tick runs its `changeState` after the next
  frame's pad read, so two ticks see one press.
- Mode 4 (a conversation, whose text A turns) and the two Plaza intros retail keeps are unchanged.

## Progress

- Done: `tools/regress/demo_skip.py` passes (Sirena Beach hotel rise: the hotel shot ends with
  1419 of 1800 frames left, the Shine shot with 640 of 720, then play), and `--negative` passes
  with both shots run out; captures at fields 3660-3750 show the cut and the return to play.
