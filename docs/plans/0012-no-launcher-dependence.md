---
id: 0012
title: Every feature works without SMS Launcher
status: in-progress
created: 2026-12-15
---

# Every feature works without SMS Launcher

Requested by the user on 2026-12-15 (Fedora desktop), said while plan 0006 was found to depend on
the launcher's prompt pictures. The user dislikes ports that need a launcher to be whole.

## Request

The port is complete on its own: nothing the player sees or sets needs SMS Launcher to supply
files, pictures, settings or setup. The launcher may stay an optional convenience.

## Design

Audit each place the port takes something only the launcher provides, and give the port its own
source for it. Known so far (from `git grep -i launcher`):

- Button prompt pictures (`SMS_BUTTON_PROMPT_DIR`): drawn by the launcher.
- Settings saved from the in-game menu: written only to the file `SMS_SETTINGS_SAVE` names.
- HD movie patches: installed by the launcher from the player's disc.
- Discord Rich Presence (`SMS_PRESENCE`): printed for the launcher to forward.
- Multiplayer host/join: the launcher's button, otherwise environment variables only.
- GameCube adapter permissions on Linux: the launcher's setup step.

Each is checked on the install started with `./sms <disc>` and no launcher variables.

## Progress

- Xbox prompts need no launcher (plan 0006).
- Linux player installs need no launcher: `tools/install_player.py` lays out the folder and its
  menu and Desktop entries, locally or on another computer over ssh. Asked for on 2026-12-17
  (Fedora) to put the port on the user's handheld; shown on it starting from the menu entry's
  command to the title screen with the texture pack.
- Settings saved from the in-game menu need no launcher: started without `SMS_SETTINGS_SAVE`, each
  change is written into the `settings.txt` the game read (or would have: `SMS_SETTINGS`, else the
  working directory's), replacing the line for its variable by either name or adding one, as the
  launcher would set it (`platform/misc/port_settings.cpp` `recordForFile`, `rewrite`). Auto
  resolution saves as `resolution = auto`. Player collision and HDR calibration have no
  `settings.txt` line and are not saved. Asked for on 2026-12-17 after the user's menu changes on
  the handheld reset each start; checked by `sms_port_settings_test`.
- 2026-12-30: every prompt style is drawn by the port (`gx_prompt_art.cpp`, `gx_key_art.cpp`): PlayStation, Steam Deck and
  Nintendo from `port-assets`, the keyboard's with the keys bound. Under RecompLauncher the style starts as the controller it
  names. All pictures looked at, drawn through the same code.
- Hosting and joining are in OPTIONS, Multiplayer (plan 0026); the GameCube adapter's permission is in the README.
- 2026-12-30: the user said that neither Discord nor HD movies was ever asked for; both came from the audit above. Discord
  Rich Presence is dropped. HD Movies is on `main` and in the two installed copies, not released; whether it stays is the
  user's word.

### HD movies installed by the game (2026-12-30)

- OPTIONS, Graphics has "HD Movies", Off or On (`platform/thp/install`, `docs/HD-CUTSCENES.md`). On installs the pack when there
  is none: its hint names the 5.7 GB, it refuses when the drive has less than it needs, and the value shows how far it is. Off
  stops it.
- It runs on its own thread while the game goes on. Each movie comes from the disc image in use (`.rvz` too, which the Python tool
  does not read), is checked against `tools/media/cutscene-release.json`, built into the game, patched and checked again. One
  patch is on the disk at a time, the largest 968 MB.
- A movie that is done stays done: a stopped or failed install goes on from there, in the middle of a patch too, also at the next start. The pack plays only once
  all 21 are there, from the next movie opened (`platform/dvd/dvd.cpp` `hd_movie`), with no restart.
- The download is self-update's `self_update::transport` (libcurl from the system, WinHTTP on Windows), so no OpenSSL is linked.
- Shown on 2026-12-30 with the two smallest movies from the real release and stand-ins for the others: turned on, off and on
  again, continued at a start, finished, and one of them played in the game. A whole 5.7 GB install was not run.
- `sms_movie_installer_test` compares it with the Python tools' result, and covers a damaged download, a line that breaks and
  another disc.

## For the user (2026-12-31)

Nothing is left to build. One answer closes this plan: does the HD Movies option stay in OPTIONS, or is it taken out? No
version with it is released before that.
