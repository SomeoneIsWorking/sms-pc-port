# Project goals

This fork (SomeoneIsWorking/sms-pc-port) carries the user's own polish of the native PC port of
Super Mario Sunshine (GMSE01), on top of upstream chasem-dev/sms-pc-port. Upstream's README and
docs describe the port itself; these records cover the fork's work.

## G001: A polished PC game, not a console port

The game plays like a modern PC release: no console-era friction around saving, menus that are
reachable as menu items, prompts and text that match the player's controller and screen.

Success conditions:

- No memory card prompt or wait appears anywhere in normal play; saving happens by itself.
- Settings are an item of the pause menu.
- Button prompts show Xbox buttons in their Xbox shapes.
- Text is crisp at high resolution (the texture pack's font).
- Resolution can follow the window by itself.
- Cutscenes can be skipped as the in-game ones can.
- Every feature works from the port alone, without SMS Launcher (plan 0012).

Constraints and non-goals:

- Game data never enters git; the player's own disc is read at run time.
- Behaviour of the original game is changed only where a goal asks for it, through the port's
  patch and extension layers (docs/DEVELOPMENT.md, "Where a fix goes").

## G002: The user's install plays the fork's main

The install at the user's games folder is a checkout of this fork, rebuilt after each landed
change, and plays the user's RVZ disc image in place.
