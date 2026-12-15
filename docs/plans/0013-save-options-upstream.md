---
id: 0013
title: Save changes as options, sent upstream
status: done
created: 2026-12-15
---

# Save changes as options, sent upstream

Requested by the user on 2026-12-15 (Fedora desktop), after plans 0002 to 0004 landed.

## Request

Send the save changes (plans 0002, 0003, 0004) upstream as a pull request too, as options: one for
instant saves and one for no save prompts. Check the blue coin pickup's save prompt as well, by
reading the code first.

## Design

- Two options in the settings menu's Gameplay page, settings.txt and the environment, owned by the
  card layer: `card_prompts` (`SMS_CARD_PROMPTS`, "Memory Card Prompts": the questions about making
  the file and "File created.") and `instant_saves` (`SMS_INSTANT_SAVES`: Saved as soon as the card
  is written). `zzzzzzzzzzz-card-01` takes each path only with its option.
- Auto save keeps its own option (`auto_save`) and answers every Save? prompt, the pause menu's and
  the ending's included; it gains a Gameplay row too.
- The pull request carries the options with upstream's defaults; this fork keeps all three on by
  default in a commit of its own.

## Progress

- 2026-12-15: blue coin checked statically: `TMarDirector::fireGetBlueCoin` sets the save-pending
  flag with kind 1, and `zzzzz-ext-09` asks `savePrompt(1)` before the prompt opens, which auto save
  takes; without a save file the prompt makes it (card-01) and asks auto save again.
- 2026-12-15: options in (`platform/card/card_options.cpp`, Auto Save's row in ext/autosave).
  Empty card, file select (`scratch/p0013/prompts-*`): `SMS_CARD_PROMPTS=1` opens on "Do you want
  to create a file...", "Creating file..." and "File created."; `=0` on "Select data." with the
  file made. Plaza pause Save with `SMS_AUTO_SAVE=0 SMS_CARD_PROMPTS=0` (`scratch/p0013/instant-*`):
  `SMS_INSTANT_SAVES=0` holds "Saving file..." about 140 frames, `=1` shows "Save complete." within 40.
- 2026-12-15: this fork's defaults are Memory Card Prompts off and Instant Saves on (Auto Save was
  already on); the plaza's settings menu, Gameplay page, shows Auto Save On, Memory Card Prompts
  Off, Instant Saves On (`scratch/p0013/menu`).
- 2026-12-15: sent upstream as chasem-dev/sms-pc-port#433 (branch `pr/save-options`, one commit on
  upstream's main with its defaults: Auto Save off, Memory Card Prompts on, Instant Saves off; built
  there, not run: upstream cannot read the RVZ disc here). Screenshots: the fork's `pr-433-media`
  prerelease.
