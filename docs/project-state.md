# Project state

## Comparison baseline

Upstream chasem-dev/sms-pc-port at the fork point (a95d5a4) with its default settings: the
GameCube's memory card screens and save prompts, settings opened with Y from the pause menu,
GameCube button prompts, the disc's bitmap font, a fixed internal resolution, only some
cutscenes skippable.

## Current focus

none

## Capability inventory

| ID | Capability or outcome | State | Factual dependency | Goals |
|---|---|---|---|---|
| S001 | Plays the user's RVZ disc in place | verified | e88c317 | G002 |
| S002 | User's install has an HD texture pack | verified | plan 0001 | G001, G002 |
| S003 | No memory card prompts | verified | plan 0002 | G001 |
| S004 | Memory card operations are instant | verified | plan 0003 | G001 |
| S005 | Save prompts replaced by auto save without pausing, with a saving icon | verified | plan 0004 | G001 |
| S006 | Options is an item of the pause menu | verified | plan 0005 | G001 |
| S007 | Xbox button prompts with Xbox shapes | verified: dialogue, subtitles, buttons named in words (English), the file select, the talk cursor, the tank gauge, co-op's card and the quit window | plan 0006, plan 0015 | G001 |
| S008 | Crisp text at high resolution | verified: the texture pack's 8x font sheets (outline font dropped) | plan 0001, plan 0007 | G001 |
| S009 | Auto resolution option | verified: follows the window (`SMS_GX_SCALE=auto`, menu Auto) | plan 0008 | G001 |
| S010 | More cutscenes skippable | verified: A fast-forwards where Mario cannot move: Sirena's hotel rise, Shine Get, a stage's entry, a portal, a warp pipe, a lost life | plan 0009, plan 0014 | G001 |
| S011 | In-game feedback (Lucent) | verified: B, the window with one text area, the report folder and its replay | plans 0010, 0017 | G001 |
| S012 | Works fully without SMS Launcher | verified: prompts, settings, hosting and joining, Linux player installs; Discord presence and an HD movie installer were not asked for and are left out | plan 0012 | G001 |
| S013 | The port's menus look and move like the game's own | verified: OPTIONS, the quit window, feedback, notices, names and co-op's card in the game's lettering and font; the look taken as accepted until the user says otherwise | plan 0015 | G001 |
| S014 | The level portals show the level in high definition | verified: Bianco, Ricco and Gelato, drawn live (`ext/portals`) | plan 0016 | G001 |
| S015 | The plaza's Shines hum quietly and only close by | verified: about 9 dB lower beside them | issue 0022 | G001 |
| S016 | Released as its own version, listed on RecompLauncher | partial: 1.4.0 is out for Linux (looked at) and Windows (1.0.1 was checked under Wine, 1.4.0 not run); no macOS or Android package, as neither can be built and checked from the release machine; listed on RecompLauncher since 2026-12-24 | plan 0024 | G001, G002 |
| S017 | The HUD sits at the screen's sides in widescreen | verified: the default (`widescreen_hud = edges`) | plan 0025 | G001 |
| S018 | Online play holds up whatever another player's game sends | verified: `mp_net_test`, `mp_flags_test` | issue 0027 | G001 |
| S019 | Games on the local network are found by themselves | verified: hosted from the menu, found, joined and played by a second copy, on one computer; found and joined between two computers | plan 0026 | G001 |
| S020 | Turning the pad aims the water | partial: every aim seen turning with the turn put in; not with a real pad | plan 0028 | G001 |
| S021 | Resolution is Auto by default, OPTIONS has only a PC game's options, and each takes effect while the game runs | partial: rate, screen format and HD Textures seen changing in a stage; the first two in split screen too; Character not looked at, and the user has not judged the list | plan 0029, issue 0031 | G001 |
| S022 | OPTIONS lists each device and the player it plays for, and changes it | partial: seen with two pretend controllers; real ones, the GameCube adapter and Windows not looked at | plan 0033 | G001 |
| S023 | Button pictures from freely licensed packs, with the outlined ones as a choice | verified: Kenney, Zacksly and Outlined changed in OPTIONS while the game ran | plan 0035 | G001 |
| S024 | A suspended game goes on at the exact moment | missing | plan 0036 | G001 |
