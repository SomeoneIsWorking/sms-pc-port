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
- 2026-12-22: Linux and Windows x86-64 packages (`tools/release`), the disc window, one owner for the data folder,
  RecompLauncher's setup file.
- 2026-12-22: checked from the packages themselves. Linux: started as RecompLauncher starts it, 15 stages drawn,
  the disc asked for and remembered, feedback's saved state loaded back. Windows, under Wine 11.23 as a user
  named Łukasz: the disc window, the choice remembered, Delfino Plaza played. Not checked on Windows itself.
- The analyzer run (`tidy_cache.py release`) flags 24 of 51 changed files: third-party headers, the first
  version's own code, and places in this fork's files that their callers guard. None was changed for it.
- 2026-12-22: [1.0.0](https://github.com/SomeoneIsWorking/sms-pc-port/releases/tag/v1.0.0) is out. Left then: the listing, and the two pull requests.
- macOS and Android have no package: neither can be built and checked from the machine releases are made on.
- 2026-12-23: 1.0.1 is out. No new pull request yet: the scaled Wayland window was tried on upstream's main and left
  out, as its window there is sharp and only opens small (a 960x720 probe window in a headless KWin at 250% draws
  960x720 without the hint, 2400x1800 with it). The other fixes here belong to this version's own menus.
- Next pull request to send (the user wants them sent): reading `.rvz` disc images (`e88c317`), alone, with captures.
  It waits until upstream answers the email or one of #432 to #434.
- 2026-12-29: 1.1.0 is out, both packages built whole with `recomplauncher.json` in them. The Linux one was played; the
  Windows one was not run, as nothing only Windows uses changed but its settings file.
- 2026-12-30: 1.4.0 is out (button pictures of every style, the goop strands, the news line). The Linux package was looked at;
  the Windows one was not run, as nothing only Windows uses changed.
- 2026-12-31: listed on RecompLauncher since 2026-12-24, as the coordinator reports.

## For the user (2026-12-31)

Nothing is left to build. #432, #433 and #434 are open with no answer from upstream.

- May the `.rvz` pull request go to upstream now, or does it keep waiting for an answer there?
- 2026-12-31: 1.5.0 is out (Button Art), at 2485f61, without the HD Movies option (plan 0012). The Linux package was looked at; nothing only Windows uses changed, so its package was not run.
- Until then the pull request waits.
