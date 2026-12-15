---
id: 0001
title: Install an HD texture pack
status: done
created: 2026-12-15
---

# Install an HD texture pack

Requested by the user on 2026-12-15 (Fedora desktop), item 1 of their list for the port.

## Request

Try downloading a texture pack first, before the other changes.

## Design

The port already downloads and checks the packs (`tools/mods/get.py textures`): the Super Mario
Sunshine UHD Texture Pack v2.1.1 into `mods/textures/GMS` and the HD texture extras v1.1.1 into
`mods/textures/sms-hd-texture-extras`. The user's `settings.txt` already has `texture_packs = on`.

## Progress

- 2026-12-15: installed in the user's install (2179 + 208 textures, MD5 checked by `get.py`).
  Shown in the running game: the install's 64-bit build warped to Delfino Plaza
  (`SMS_WARP=1,0 SMS_WARP_DIRECT=1`, `SMS_TEXTURE_PACK_SYNC=1`, `SMS_GX_SCALE=2`, field 1200), logs
  both packs loaded, and the plaza's signs, awnings and walls draw the pack's textures where the run
  with `SMS_TEXTURE_PACKS=0` draws the disc's.
