---
id: 0004
title: Auto save in place of Save? prompts, without pausing
status: done
created: 2026-12-15
---

# Auto save in place of Save? prompts, without pausing

Requested by the user on 2026-12-15 (Fedora desktop), item 4 of their list for the port.

## Request

Every "Save?" prompt is replaced with auto save, and saving does not pause the game.

Addition (2026-12-15, Fedora desktop): while it auto saves, show a saving icon somewhere on screen, as many games do.

## Design

The port's auto save (`ext/autosave`) already saved after Shines, blue coins, nozzle boxes and Yoshi
with a turning-Shine indicator at the bottom left ("Saving…", then "Saved"), but was off by default
and left the pause menu's Save and the ending's to the prompt. Now it is on by default, and
`TCardSave` asks extensions before every Save? prompt (`savePrompt` with
`PORT_SAVE_PROMPT_CARD_SAVE`, `zzzzzzzzzzz-card-01`), so those save at once and the game goes on.
The game over's Continue/Quit question is not a save prompt and stays.

## Progress

- 2026-12-15: done. Delfino Plaza (`SMS_WARP=1,0 SMS_WARP_DIRECT=1`, `SMS_HIDDEN_WINDOW=1`
  window captures): pause, Save: the menu closes, the game goes on, the bottom left shows the
  turning Shine with "Saving…" then "Saved", and the log says `[autosave] saved to file A`.
