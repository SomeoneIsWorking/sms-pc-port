---
id: 0035
title: Button pictures from packs drawn by people
status: done
created: 2026-12-31
---

# Button pictures from packs drawn by people

Asked for by the user for every port (2026-12-31): the default is a freely licensed pack drawn by a person, with the pictures
made for the ports kept as a choice, which the user's own copies are set to. The rule is `game-port-structure`, Button pictures.

## Design

- OPTIONS, Controls, "Button Art": Kenney (the default), Zacksly, Outlined; `SMS_BUTTON_ART`, `button_art` in `settings.txt`.
  It acts at once and goes with every style of Button Prompts except GameCube's own.
- Kenney: `kenney-xbox`, `-playstation`, `-nintendo`, `-steamdeck`, `-keyboard` of `port-assets`. Zacksly: `zacksly-xbox`,
  `-playstation`, `-nintendo`, with Kenney's keys and Steam Deck. Outlined: what 1.4.0 shows.
- Both packs' marks are holes. The pictures lie on a dark ground with a thin rim, or a letter is lost over bright scenes.
- The file select's controller stays the drawing of `controllers`: neither pack has a controller seen from the front.
- Credit: the option's help, the README and the packages' licences.
- Every key `bindings.txt` can name has a picture in Kenney's pack (the number pad's digits show as plain digits).

## Progress

- 2026-12-31: built. Every picture and every key was drawn through the port's own code and looked at. In the game (Delfino Plaza,
  hidden), the water gauge's X and OPTIONS' buttons were seen changing between the three sets at once, and the choice was kept in
  `settings.txt`. Not looked at in the game: dialogue, and the other controllers' and the keyboard's pictures.
- 2026-12-31: released in 1.5.0. The user's copies on this PC and the Ally have the same commit and `button_art = outlined`.
