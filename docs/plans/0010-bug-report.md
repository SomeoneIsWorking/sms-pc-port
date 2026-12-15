---
id: 0010
title: In-game bug reports through Lucent
status: planned
created: 2026-12-15
---

# In-game bug reports through Lucent

Requested by the user on 2026-12-15 (Fedora desktop), added after their list of nine.

## Request

Add the Lucent bug report to the port: a key in the game opens a report of what the player sees.

## Design

- Lucent's `lucent::bug_report::Draft` owns the report folder (`report.json`, `README.md`, the
  attachments). The port owns the hotkey, freezing the game, the captures (the frame as shown, the
  area and episode, Mario's position, a save state for reproduction, the log) and the reports' root
  (`bug-reports/` beside the memory card folder).
- The form: the shared `SomeoneIsWorking/bug-report` form is an RmlUi document. The port has no
  RmlUi; it draws its menus with the game's own GX code. Either RmlUi is added with a render
  interface over the port's renderer, or the port gets its own form. To be decided when the work
  starts.
- Reports are picked up by `feedback_inbox.py` (project-state).

## Progress

- none yet
