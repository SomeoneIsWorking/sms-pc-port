---
id: 0022
title: The Shines in Delfino Plaza sound too loud from where they cannot be reached
status: resolved
symptom: In the plaza the Shines' sound is too loud, and it comes from Shines the player has no way to get to yet
state_items: [S015]
tags: [audio, plaza, shine]
created: 2026-12-22
updated: 2026-12-22
---

Reported by the user on 2026-12-22 (this Fedora desktop, the installed copy). Two complaints in one: the
volume, and being called to Shines out of reach. The user added the same day that this is the original
game's sound: a wish for a quieter plaza, not a port defect.

Expected: a Shine's hum in the plaza is quiet, and heard only near it.

Cause: the game's own mix, not the port's. `MSHandle::calcVolume` gives a Shine's hum (`MSD_SE_SHINE_EXIST`)
full volume within 1200 units of the camera and fades it out at 3600, and nothing in between muffles it. The
plaza is compact, so two Shines were heard over half of it: one on a roof at (-6500, 2300, -2000) and one at
(-5654, 490, 5105). With the music off the sound beside them was about -24 dB, as loud as the music, against
-36 dB elsewhere. It was the same at 30 and at 60 fps.

Fix: `MSHandle::setSeDistanceVolume` (patch `port-15-plaza-shine-hum`) starts the hum at 0.4 in the plaza and
fades it out at 1800 units. Measured at the same places: about -33 dB. Other stages keep the game's level,
where the hum leads to the Shine. Whether a Shine can be reached is not worked out; those out of reach are
quiet because they are far or high.
