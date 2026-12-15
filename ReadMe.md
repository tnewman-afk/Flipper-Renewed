# Flipper Renewed

Flipper Renewed is a custom Flipper Zero firmware built on the local Momentum Pro fork. The [Ribbon menu](documentation/renewed/Interface.md) puts recent files under their apps. Renewed combines bundled apps and changes from Momentum, Unleashed and the official firmware. Older shortcuts still resolve.

**Development build for review.** The F7 build and host tests cover the paths described in the [engineering review](documentation/renewed/Review.md). Physical boot, battery endurance, pairing, ESP recovery and feature parity still need [device testing](documentation/renewed/TestPlan.md).

## Where to start

| Goal | On the Flipper | Details |
| --- | --- | --- |
| Open an app or one of its recent files | OK → Left or Right → Down for files | [Ribbon and the new tour](documentation/renewed/Interface.md#ribbon) |
| Find a device and switch Bluetooth profiles | BadBT → Config → Paired Devices | [How history works](documentation/renewed/Interface.md#badbt-devices) |
| Try the experimental USB security key | Hold Up on the desktop | [Use a test account and keep a recovery method](documentation/renewed/Interface.md#security-key-over-usb) |
| Record a remote routine or find matching buttons | Infrared → Sequences or Smart Learn | [Record and play](documentation/renewed/Interface.md#infrared) |
| Start a read from a frequency | Sub-GHz → Find frequency → OK | [Sub-GHz controls](documentation/renewed/Interface.md#sub-ghz) |
| See average drain and check five power settings | Settings → Power → Battery Doctor | [How the estimate works](documentation/renewed/Battery.md) |
| Keep desktop animations playing after the backlight times out | Renewed → Interface → Graphics → Anim in Dark | Defaults to off to reduce idle wakeups |
| Keep a debugger attached during sleep | Settings → System → SWD in Sleep | Independent of the awake debug menu |
| Back up or restore an owned ESP board using the SD card | Apps → GPIO → ESP → Backup & Restore | [Checks, limits and recovery risks](documentation/renewed/EspTools.md) |

The loader checks available memory before launching an external app and shows progress when extracting its assets. Optional icons and large animation frames can fall back when space is tight. The full level-up animation ships on the SD card, with two fallback frames in internal flash. A valid custom icon takes priority.

## Source and compatibility

- [Comparison of the three firmware projects](documentation/renewed/FirmwareComparison.md)
- [Merge decisions and version pins](documentation/renewed/MergeNotes.md)
- [Existing Momentum Pro profiles and scripting compatibility](MOMENTUM_PRO.md)
- [Changes in this build](CHANGELOG.md)

## Build and check

From a recursive checkout on Linux or macOS, run the following commands.

```sh
./fbt updater_package
python3 tests/renewed/check_package.py dist/f7-C/flipper-z-f7-update-*.tgz
```

In PowerShell on Windows, use the following commands.

```powershell
.\fbt.cmd updater_package
$package = Get-ChildItem dist/f7-C -Filter 'flipper-z-f7-update-*.tgz' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
python tests/renewed/check_package.py $package.FullName
```

The checker reads the packaged firmware and SD resources, checks the pinned radio binary and validates every bundled application manifest. Add `--baseline <earlier-package.tgz>` to check that previously packaged apps and plugins are present. For the current light BLE stack the main image must fit below `0x080D7000`, a budget of 880,640 bytes.

## Hardware trials

Back up the Flipper and SD card separately and keep a known-good official recovery package. For an authorised bench test, use **Install from file** in [qFlipper](https://flipperzero.one/update) with the `.tgz` updater. The build commands above leave the device untouched. A full update supplies the matching apps, plugins and animation resources. Verify migrated settings before relying on them.

## Credits and licence

Flipper Renewed is GPL-3.0. Credit for inherited code belongs to the [Momentum team](https://github.com/Next-Flip/Momentum-Firmware), [Unleashed team](https://github.com/DarkFlippers/unleashed-firmware), [Flipper Devices](https://github.com/flipperdevices/flipperzero-firmware) and the authors of the bundled apps and libraries. Their histories and applicable licence notices remain in the source tree.

Flipper Zero is a trademark of Flipper Devices Inc. Flipper Renewed is an independent project without affiliation or endorsement from Flipper Devices.
