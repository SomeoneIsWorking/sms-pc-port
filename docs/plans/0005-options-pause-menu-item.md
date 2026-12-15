---
id: 0005
title: Options as a pause menu item
status: done
created: 2026-12-15
---

# Options as a pause menu item

Requested by the user on 2026-12-15 (Fedora desktop), item 5 of their list for the port.

## Request

Options (the settings menu) becomes an item of the Start menu, instead of being opened by pressing Y.

## Design

The settings menu (`src/settings_menu.cpp`) was opened with Y from the pause menu, hinted at its
top right. Now the pause menu has an **OPTIONS** item, above QUIT GAME, after the game's own items:
both are extra items of the pause menu (`decomp-patches/zzzzz-pause-items-01-pause-menu.patch`,
which replaced `zzzzz-quit-01`), their pictures made by `src/pause_item_art.cpp`. OPTIONS is the
file select's OPTIONS word (`option.szs`'s `select_options.bti`, the texture pack's when it has
one), restyled in the menu's lettering as QUIT is for a language pack. Picking it opens the settings
menu over the pause menu. The Y binding and its SETTINGS hint are gone (`zzzz-ui-settings-01` and
`-02`). Five rows (a stage with EXIT AREA) are 28 apart and 8 higher, clear of the stage name.

## Progress

- 2026-12-15: done. Hidden-window captures (`SMS_HIDDEN_WINDOW=1`, `SMS_WARP_DIRECT=1`): Delfino
  Plaza with the UHD pack shows CONTINUE, SAVE, OPTIONS, QUIT GAME and no SETTINGS hint; A on
  OPTIONS opens the SETTINGS menu. Bianco Hills (`SMS_WARP=2,1`) shows the five rows clear of
  "BIANCO HILLS / Down with Petey Piranha!".
- 2026-12-15: sent upstream with plan 0008 as chasem-dev/sms-pc-port#432 (branch `pr/auto-resolution-options`,
  the commits cherry-picked onto upstream's main without our records; built there, not run: upstream
  cannot read the RVZ disc here). Screenshots: the fork's `pr-432-media` prerelease.
