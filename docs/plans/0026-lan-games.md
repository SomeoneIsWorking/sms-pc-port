---
id: 0026
title: Games on the local network are found by themselves
status: done
created: 2026-12-22
---

# Games on the local network are found by themselves

Asked for by the user on 2026-12-22 (Fedora desktop), after learning that LAN play needs the host's address typed
into a settings file: a player should see the games on their network and pick one.

## Design

- A Multiplayer page in OPTIONS: host a game, or pick one from the games found on the network. Nothing is typed
  and no launcher is needed.
- The host answers a question sent to the whole local network, with its name, players and place for more.
- The list fills and empties by itself while it is open.
- Joining by address stays as it is.

## Progress

- 2026-12-22: recorded.
- 2026-12-23: the page in OPTIONS (`port_lan.h`, `mp_lan.cpp`), the finder (`mp_browse.h`) and sessions begun and left
  while the game runs. Two copies on one computer: hosted from the menu, found and joined from the other, each
  drawn in the other's plaza. Leaving goes back to the title with the save files unchanged. Left: a try between two computers.
- 2026-12-30: tried between two computers, the installed copies of one commit: the Ally hosted, the PC found its game and
  joined, and each drew the other in the plaza. Copies of different commits refuse each other. Nobody played it by hand.
