---
id: 0017
title: The bug report is a feedback window with one text area
status: done
created: 2026-12-22
---

# The bug report is a feedback window with one text area

Asked for 2026-12-22: what the port calls reporting a bug is to be called feedback, and its window is to have
a single text area instead of a summary line and a details box.

## Design

- Every name a player reads says feedback: the window's title, the key's name in the controls, the messages
  after sending, the README.
- One text area of eight lines. Enter sends and Shift+Enter starts a line, as before. The first line, cut at a
  word when long, titles the report's folder, so the tools that list reports keep working.
- The control stays `BUG_REPORT` in `bindings.txt`, which players' files already have.
- What is attached (frame, place, settings, log, save state) and the folder do not change.

## Progress

- 2026-12-22: done. `tools/regress/bug_report.py` types into the window, sends it and replays the report.
