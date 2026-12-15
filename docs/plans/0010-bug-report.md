---
id: 0010
title: In-game bug reports through Lucent
status: done
created: 2026-12-15
---

# In-game bug reports through Lucent

Requested by the user on 2026-12-15 (Fedora desktop), added after their list of nine.

## Request

Add the Lucent bug report to the port: a key in the game opens a report of what the player sees.

## Design

- Keyboard B (the `BUG_REPORT` control in `bindings.txt`, so a controller button can be bound to
  it) asks for a report. The game takes the request at the top of its frame loop, as it takes a save
  state (patch `bug-report-01`), and holds there until the form closes: the game is frozen, the
  last frame stays on screen under the form, the sound runs dry.
- Lucent (`lucent/`, a submodule of SomeoneIsWorking/lucent) owns the report folder through
  `lucent::bug_report::Draft`: `report.json`, `README.md`, the attachments. The port's report module
  (`platform/bugreport`, C++20, the only code that includes Lucent) opens the draft, writes the
  captures and commits it with the player's words, or discards it on Cancel.
- The captures: the frame as shown (`screen.png`, full size), the facts that place the moment (the
  build, the game, area and episode, stage and episode names, Mario's position, the window and
  internal resolution), the port's settings (every `SMS_*` variable in effect, `settings.txt`), the
  log's last lines (`log.txt`) and, in a level, a save state (`state.smsstate`) with
  `Reproduction.command` that boots the same build on the same disc into the area and loads the
  state (`SMS_LOAD_STATE`).
- The form is the port's own, drawn like the quit prompt over the frame: a one-line summary
  (required), a few lines of details, Send and Cancel; Tab moves between them, Enter sends, Escape
  cancels, the mouse clicks. After Send it says where the report went.
- Reports live in `bug-reports/` beside the memory card and save state folders
  (`~/.local/share/sms-port/bug-reports` by default); `feedback_inbox.py` picks them up.
- Test input: `SMS_AUTOTYPE` types text and keys into the form as SDL events while the game is held.

## Progress

- 2026-12-15: done. `tools/regress/bug_report.py` in Delfino Plaza (hidden window): B freezes the game
  under the form, the typed summary and details go into `report.json` with `screen.png`,
  `state.smsstate`, `settings.txt` and `log.txt`, and the report's `Reproduction.command`, run in its
  folder, loads the state exactly. Pictures: the form (`window-held00035.ppm`), the saved message
  (`window-held00070.ppm`), play going on after it, and the replay at the report's moment.
- Text typed in a test goes through the GX layer's event dispatch (`GXPC_InjectTextInput`): SDL over
  sdl2-compat cannot push text events. `SMS_LOAD_STATE` waits for an exact load, since right after a
  warp the stage's loader threads are still at work.
- The overlay font has printable ASCII only, so the form takes those characters.
