# Why people pick each firmware, and what Flipper Renewed takes from each

Flipper Renewed is built from three upstream firmwares. This page sums up why users choose
each one, as a guide to what Renewed has to keep from all three.

| | Official (OFW) | Unleashed (UL) | Momentum (MNTM) |
| --- | --- | --- | --- |
| Maintainer | Flipper Devices | DarkFlippers | Next-Flip |
| Status (Dec 2026) | Active, 1.5.1 (Oct 2026), API 88.2 | Active, `unlshd-097` (6 Dec 2026), API 88.37 | Frozen: last release `mntm-012` (31 Dec 2025), dev untouched since Aug 2026, API 87.1 |
| Sub-GHz TX | Region locked | Extended ranges, no region lock | Region aware, with "Bypass Region" and "Extend Bands" settings |
| Rolling-code remotes | Read only | Largest "Add Manually" list, many protocols | UL's list as of mid 2026 |
| Customisation | Minimal | Moderate | Very high: asset packs, menu styles, lock screen, keybinds |
| Bundled apps | Few | Optional extra pack | Large set (Momentum-Apps) |
| Battery | Best (deep sleep tuned) | Close to OFW | Most battery complaints of the three |

## Why people choose them

**Official firmware.** It's stable and supported. It works with the official app catalog
and mobile app without warnings, updates regularly, and has the best idle battery life.
People leave it because it's region locked and has far fewer features.

**Unleashed.** It keeps close to official behaviour while unlocking Sub-GHz and adding the
biggest collection of rolling-code remotes for "Add Manually". It's actively developed with
a steady stream of fixes, including recent memory and crash work (heap-aware Sub-GHz
history, plugins loaded on demand, many unplug and NULL fixes). People leave it because it
offers little customisation.

**Momentum.** It's the most customisable and the most feature-rich: asset packs,
animations, menu styles, keybinds, BadKB (Bluetooth BadUSB), GPS-tagged Sub-GHz captures,
FindMy beacons, the Momentum settings app and a big bundled app set. People leave it over
battery drain and crashes, and because development has stopped, so new fixes and protocols
no longer arrive.

## The Renewed approach

1. **Base on Momentum.** Its user-facing features are kept and none are removed.
2. **Merge Unleashed (which already contains all of official dev).** This brings every
   protocol, fix and app it added. Where the two firmwares implement the same thing
   differently, Renewed keeps one implementation and ports the other's fixes into it. The
   per-area decisions are listed in [MergeNotes.md](MergeNotes.md).
3. **Fix what drives people away from Momentum**: battery drain, out-of-memory crashes and
   stale protocols. See [Battery.md](Battery.md) and [MergeNotes.md](MergeNotes.md).
4. **Stay compatible.** API 88.38 (above official 88.2 and Unleashed 88.37), so apps built
   for official or Unleashed load without "app too new" warnings.

Sources: the three repositories' history and the Momentum issue tracker (battery reports
#112, #218, #220, #242; crash reports #555, #564, #567, #592, #593, #598, #608 and others).
