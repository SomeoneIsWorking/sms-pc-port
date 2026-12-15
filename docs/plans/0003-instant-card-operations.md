---
id: 0003
title: Instant memory card operations
status: done
created: 2026-12-15
---

# Instant memory card operations

Requested by the user on 2026-12-15 (Fedora desktop), item 3 of their list for the port.

## Request

Memory card operations (reading, saving, creating files) should finish at once, with no waits.

## Design

The card's commands already finish within the call (`platform/card/card.cpp`); the waits were the
game's own. `TCardSave`'s "Saving…" box held for a fixed 300 frames (`PROGRESS_UNK16`'s counter)
whatever the card did. `zzzzzzzzzzz-card-01` shows Saved as soon as the write is done and closes the
box right after. File creation lost its message boxes with plan 0002.

## Progress

- 2026-12-15: done. With `SMS_AUTO_SAVE=0`, the pause menu's Save then YES: "Save complete. Continue
  playing?" follows within about 40 frames (the box's own close and open), where retail held the
  box for 300.
