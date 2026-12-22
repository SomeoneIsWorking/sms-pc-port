---
id: 0024
title: The fork released as its own version
status: in-progress
created: 2026-12-22
---

# The fork released as its own version

Decided by the user on 2026-12-22 (Fedora desktop), passed on by the coordinator: the fork gets releases of its
own and a place on RecompLauncher, and fixes keep going to upstream as pull requests.

## Design

- Working name "Super Mario Sunshine Revamped", which the user may still change: one place holds it.
- Upstream's MIT notice stays; the README credits chasem-dev's port and the decompilation, and lists what this
  version adds.
- Releases on the fork's GitHub, with a build for each system that can really be checked.
- RecompLauncher: its setup file, `RECOMPLAUNCHER_DATA`, and no self-update under it. The coordinator submits it
  on the website once a release exists.
- Upstream: #432, #433 and #434 are kept mergeable, with no comments there. At most two new pull requests for
  now, bugs before menus, one fix each, with captures.

## Progress

- 2026-12-22: recorded.
