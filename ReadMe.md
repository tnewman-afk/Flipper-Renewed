# Flipper Renewed

Custom firmware for the Flipper Zero that combines the three main firmwares: [Momentum](https://github.com/Next-Flip/Momentum-Firmware), [Unleashed](https://github.com/DarkFlippers/unleashed-firmware) and the [official firmware](https://github.com/flipperdevices/flipperzero-firmware). Every feature they have is kept. On top of that, Renewed fixes the battery drain, crashes and out-of-memory problems Momentum users report.

> Status: development builds. Everything here compiles and the host tests pass, but nothing has
> been tested on a physical Flipper Zero yet. See [the test plan](documentation/renewed/TestPlan.md).

## What you get

**From Momentum:** the full customisation system (asset packs, menu styles, lock screen, keybinds, the settings app, which Renewed renames to *Renewed*), Bad KB, FindMy, file management on the device, GPS-tagged Sub-GHz captures and the bundled app collection.

**From Unleashed:** every Sub-GHz protocol and rolling-code remote it supports, its memory work (heap-aware Sub-GHz history, NFC protocol scenes loaded on demand, Sub-GHz features as plugins), the T5577 and SIM800 tools, and a long list of crash fixes.

**From the official firmware:** everything up to its current `dev` branch, through Unleashed.

**From Momentum Pro:** five persistent Bad KB Bluetooth profiles and a DuckyScript 3 interpreter ([details](MOMENTUM_PRO.md)).

**New in Renewed:**

- **Battery Doctor** (Settings > Power): the average drain measured since you unplugged, the estimated time left, and every setting that costs battery while asleep, each fixed with one press.
- **Debug without the drain:** *Debug* no longer keeps the debugger powered through sleep, which cost about four times the idle current. That's now a separate *SWD in Sleep* option.
- Bugs fixed while merging the three firmwares: out-of-bounds reads in the Archive, a file browser crash, Sub-GHz repeater and duplicate-removal faults, and more. See [MergeNotes.md](documentation/renewed/MergeNotes.md).

## Documentation

- [Why people pick each firmware, and what Renewed takes from each](documentation/renewed/FirmwareComparison.md)
- [Battery life: where it goes and what Renewed changes](documentation/renewed/Battery.md)
- [Merge decisions and fixes](documentation/renewed/MergeNotes.md)
- [Bad KB profiles and DuckyScript 3](MOMENTUM_PRO.md)

## Install

Build the update package (below), then either:

- open [qFlipper](https://flipperzero.one/update), choose **Install from file** and select `dist/f7-C/flipper-z-f7-update-*.tgz`, or
- copy the extracted `f7-update-*` folder to `SD/update` on the Flipper, open it in the file browser and run `update`.

Settings, asset packs, main menu layouts and keybinds from Momentum carry over.

## Build it yourself

```text
git clone --recursive <this repository>
cd flipper-renewed
./fbt updater_package        # fbt.cmd on Windows
./fbt flash_usb_full         # build and flash over USB, qFlipper closed
```

The image has to stay under 880,640 bytes (the start of the radio stack). New features therefore ship as SD-card apps where possible.

## Credits and licence

Flipper Renewed is GPL-3.0, like the firmwares it's built from. All credit for the code it inherits goes to the Momentum team (Next-Flip), the Unleashed team (DarkFlippers), Flipper Devices and the authors of the bundled apps; their histories are preserved in this repository.

Flipper Zero is a trademark of Flipper Devices Inc. Flipper Renewed is an independent project, not affiliated with or endorsed by Flipper Devices.
