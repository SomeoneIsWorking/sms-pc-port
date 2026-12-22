---
id: 0017
title: The bug report is a feedback window with one text area
status: in-progress
created: 2026-12-22
---

# The bug report is a feedback window with one text area

Asked for 2026-12-22: what the port calls reporting a bug is to be called feedback, and its window is to have
a single text area instead of a summary line and a details box.

## Design

- Every name a player reads says feedback: the window's title, the key's name in the controls, the messages
  after sending, the README.
- One text area with several lines. Enter starts a line; the first line becomes the report's title in the
  folder, so the tools that list reports keep working.
- What is attached (frame, place, settings, log, save state) and the folder do not change.
