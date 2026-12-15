---
id: 0002
title: Free the game of memory card prompts
status: done
created: 2026-12-15
---

# Free the game of memory card prompts

Requested by the user on 2026-12-15 (Fedora desktop), item 2 of their list for the port.

## Request

The game should show no memory card prompts.

## Design

The card is a folder on the host (`platform/card/card.cpp`), so the game's questions about it have
no answer the player needs to give. `decomp-patches/zzzzzzzzzzz-card-01-no-prompts.patch`:
`TCardLoad` (file select) and `TCardSave` (in-game saves) make the file without asking when the
card has none and go on without "File created."; real failures (a damaged file, a full card) still
show the game's message.

## Progress

- 2026-12-15: done. Boot on an empty card (`scratch` run with the regress plaza input): before, the
  file select opened on "Do you want to create a file…? YES/NO", "Creating file…" and "File
  created."; after, it opens on "Select data." from its first frame and the card holds the new
  file. The pause menu's Save with no file on the card (`SMS_WARP=1,0 SMS_WARP_DIRECT=1`) asked
  "Create game file on Memory Card in Slot A?"; after, it saves without it.
