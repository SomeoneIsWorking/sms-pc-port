---
id: 0011
title: Polluted Piranha Plant's spit judders
status: resolved
symptom: the goop the Polluted Piranha Plant spits from its mouth moves with judder
state_items: []
tags: [framerate, interpolation, enemy]
created: 2026-12-15
updated: 2026-12-30
---

# Polluted Piranha Plant's spit judders

Reported by the user on 2026-12-15 (Fedora desktop), playing the install (`frame_rate = 60`, UHD
texture pack): what comes out of the Polluted Piranha Plant's mouth moves with judder.

Cause: `TBiancoGateKeeper::emitParticles` hangs three strands of goop from the mouth (particles 0x141, 0x142), each a chain of
drops with one born every second 1/60 s step. A 30 fps frame is two steps, so every frame shows the same chain; at 60 it
flipped between two, one drop shorter and longer, 30 times a second.

Fix: at 60 and 120 fps a drop is born at every step (`framerate-58-GateKeeper-drool-strands.patch`). Measured in Bianco
Hills at 60: the drops' ages are the same in every frame, and consecutive pictures show strands of one length.

Ruled out: the balls of goop the plant throws move evenly in every frame.
