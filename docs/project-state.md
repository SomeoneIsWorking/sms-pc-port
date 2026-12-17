# Project state

## Comparison baseline

Upstream chasem-dev/sms-pc-port at the fork point (a95d5a4) with its default settings: the
GameCube's memory card screens and save prompts, settings opened with Y from the pause menu,
GameCube button prompts, the disc's bitmap font, a fixed internal resolution, only some
cutscenes skippable.

## Current focus

Plan 0014: A skips every stretch where Mario cannot be moved (fast-forward).

## Capability inventory

| ID | Capability or outcome | State | Factual dependency | Goals |
|---|---|---|---|---|
| S001 | Plays the user's RVZ disc in place | verified | e88c317 | G002 |
| S002 | User's install has an HD texture pack | verified | plan 0001 | G001, G002 |
| S003 | No memory card prompts | verified | plan 0002 | G001 |
| S004 | Memory card operations are instant | verified | plan 0003 | G001 |
| S005 | Save prompts replaced by auto save without pausing, with a saving icon | verified | plan 0004 | G001 |
| S006 | Options is an item of the pause menu | verified | plan 0005 | G001 |
| S007 | Xbox button prompts with Xbox shapes | verified: the default, port-assets art, no launcher (`SMS_WARP=0,0`, talk prompt) | plan 0006 | G001 |
| S008 | Crisp text at high resolution | verified: the texture pack's 8x font sheets (outline font dropped) | plan 0001, plan 0007 | G001 |
| S009 | Auto resolution option | verified: follows the window (`SMS_GX_SCALE=auto`, menu Auto) | plan 0008 | G001 |
| S010 | More cutscenes skippable | partial: A fast-forwards where Mario cannot move; shown on Sirena's hotel rise with its Shine landed (`tools/regress/demo_skip.py`); Shine Get, entries, lost lives and warps not yet shown | plan 0009, plan 0014 | G001 |
| S011 | In-game bug report (Lucent) | verified: B, the form, the report folder and its replay (`tools/regress/bug_report.py`) | plan 0010 | G001 |
| S012 | Works fully without SMS Launcher | partial: Xbox prompts and Linux player installs (`tools/install_player.py`); settings saving, HD movies, other prompts still need it | plan 0012 | G001 |
