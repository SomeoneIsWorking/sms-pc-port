---
id: 0015
title: Super Mario Sunshine in-game menus and Xbox buttons made properly
status: done
created: 2026-12-22
---

# Super Mario Sunshine: in-game menus and Xbox buttons made properly

Asked for 2026-12-22 (Fedora): the port feels careless. What bothers the user is its overlay menus, the
lack of proper Xbox buttons, and little care taken overall. The same complaint covers Wind Waker HD, Tears
of the Kingdom, Luigi's Mansion 3 and Super Mario Sunshine.

## Design

- The port's options are part of the game: opened from its own menus, in its fonts, colours, frames, sounds
  and motion, settings grouped into submenus with their own pages. No debug-style overlay is left in what
  players see.
- Every place the game shows a button shows the Xbox one: HUD, dialog, menus, tutorials and pictures with a
  button painted in. The style changes while the game runs. Art comes from `port-assets`.
- The rest of the careless feel is found by playing the first hour as a player would and listing what looks
  or behaves unlike a finished game, each as its own issue.
- Already there: an OPTIONS item in the pause menu (0005) and Xbox pictures (0006). 0006 records only one
  prompt as shown, so the other places are unproven.

## Audit (2026-12-22, disc files, code and earlier captures)

Buttons. The text's glyphs (`@ # + $ < >` and 0xA5), the talk cursor's B and the tank gauge's X follow the
style. These do not:

| Where | What the player sees | Why |
|---|---|---|
| Messages: signs, FLUDD's lessons, the scrolling news, the memory card | "Press the Z Button", "Use the R Button to shoot water", "press the L Button above a box": GameCube names, and wrong ones for Z, L and R | the button is named in words, which nothing replaces |
| The same messages | "Control Stick" | same |
| File select, OPTIONS, Rumble | a purple GameCube controller | the picture `option_control` is not swapped |
| Quit window | "Y Quit N/Esc/B Cancel" | keyboard letters in fixed text |
| Every talk balloon and the pause and save screens | the GameCube's white glyphs | each text box has its own font object, and the pictures were drawn only for one of them |
| File select, OPTIONS, the banner | "Control Stick", "(A) Button" | fixed text in `option.blo` |
| Movie subtitles (FLUDD's lesson) | the names in words | their font has plain signs at the button codes |
| Settings menu, Button Prompts | styles without pictures refused, and Auto fell back to the GameCube's | only Xbox has built-in pictures |

No other 2D picture and no model texture on the disc has a button painted in, apart from `PUSH START` and
`PRESS START!`, which an Xbox 360 pad's START matches.

Menus the port adds:

| Menu | How it looks now |
|---|---|
| OPTIONS from the pause menu | the dialogue font on brush strokes, over a HUD that shows through and runs into the text |
| Pause menu | "F5 LOAD SAVE STATE" as a caption in the corner |
| Quit window (Escape, closing the window), bug report (B), cheats (F9), warp (F8), notices | grey and blue debug boxes in a bitmap font |
| Performance panel (backtick) | the same, and any player can open it by accident |

## Design of each part

1. Buttons in words: when a message file is first read, "the X Button" becomes the X glyph and "Control
   Stick" becomes "Left Stick" (`src/button_words.cpp`), so every reader of messages gets it. The rumble
   picture becomes an Xbox controller drawn for `port-assets`.
2. OPTIONS: the pause menu and HUD step aside. The heading is in the PAUSE letters, the entries in the
   outlined lettering of CONTINUE and SAVE, made from the disc's own letters. The chosen entry turns green
   and bounces as there. Pages slide in. Sound and Camera get pages of their own, taken out of Gameplay.
3. Cheats become a page of OPTIONS, and save states an entry there; F9 and the pause caption go.
4. Quit is asked with the game's own YES and NO. The bug report and notices use the game's font and
   message window.
5. The performance panel and warp list are developer tools, off unless `settings.txt` turns them on.

## Progress

- 2026-12-22, part 1 done: buttons in words, talk balloons, subtitles, the file select's banner and
  Rumble picture, and the style changed from the menu while the game runs, each seen in the running game
  (Toadsworth on the airstrip, `SMS_WARP=0,0`; the lesson, `SMS_WARP_MOVIE=18` with subtitles on).
  Only English text is reworded (`docs/caveats.md`).
- 2026-12-22, part 2 built and seen in the running game (`SMS_WARP=1,0`, widescreen, HD pack); waits for
  the user's judgement.
- 2026-12-22, part 3 done: Cheats and Save States in OPTIONS, the save state list in the same look, F9 and
  the pause caption gone, each seen in the running game (an 8x jump set from the page, a state listed).
  L1 + R1 in the pause menu still opens the list. The lettering has a J, cut from its U.
- 2026-12-22, part 4 done: the quit window (YES and NO, with the menus' buttons), the bug report, save state
  and auto save notices, extensions' notices, names and banner, and co-op's card are drawn with the game's
  font and lettering in one window look, each seen in the running game except the names over players.
  `tools/regress/bug_report.py` passes.
- 2026-12-22, part 5 done: the performance panel, its row in OPTIONS and the warp list need
  `developer_tools = on` (or `overlay = on`).
- The first hour's list is done (0018 to 0021).

## Done when

Frames from the running game show the new menus and the Xbox buttons in every kind of place listed, and the
user accepts them.
- 2026-12-22, first hour: 0018 (game ran behind the quit window) and 0019 (co-op card said START) fixed;
  0020 (blue box in a state's picture) is the game's own hint balloon. 0021 (the pause menu's
  words touched) fixed. Seen and in order: logos, title, file select, a new game, the airstrip, the plaza, its map,
  Bianco's entry, a Shine and its save, a lost life.
- 2026-12-22, the last screens, seen in the running game: game over and its menu; an online game between two copies,
  with the names over the players, the join notice and the player list; a second player joining, playing and leaving
  on a controller (0023 found there). The coordinator closes the plan with the look taken as accepted; a later word
  from the user reopens it.
