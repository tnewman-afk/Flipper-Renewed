# Momentum Pro

Flipper Renewed calls this app **BadBT**. The historical names in these notes describe the same profiles and file formats. See [BadBT devices](documentation/renewed/Interface.md#badbt-devices) for the current interface.

Private development fork of [Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware), based on **dev commit `d3f89dfe2ef6b01839201598e9be1590cba80322`**. The extra apps remain pinned to Momentum-Apps commit `55a446b1b01bf2a2f98161d704e62cc47075ad30` and are included in full updater builds.

Momentum Pro adds five persistent BadKB Bluetooth identities and an independent text interpreter for the DuckyScript 3.0 language core. It is not an official Hak5 implementation and does not support every Rubber Ducky device command. Existing scripts use the original interpreter unless they opt in.

* [Bluetooth profiles: setup, switching, migration and troubleshooting](documentation/momentum-pro/bluetooth-profiles.md)
* [DuckyScript 3: tutorial, command reference and compatibility](documentation/momentum-pro/ducky-script-3.md)
* [Prank library: 76 harmless Android, Windows, iPhone and Ghost Texter scripts in `badusb/Pranks`](documentation/momentum-pro/badkb-prank-library.md)
* [Bluetooth profiles: create, rename, delete, export and import, and what each setting does to pairings](documentation/momentum-pro/bluetooth-profiles.md)
* [Source inspection, implementation and verification](documentation/momentum-pro/development.md)
* [Physical-device acceptance checks](documentation/momentum-pro/hardware-checks.md)

## Quick start

1. Install the full Flipper Renewed updater package. BadBT depends on the changed Bluetooth service, so installing just the FAP on stock Momentum is insufficient for profile isolation.
2. Open **BadBT**, select a script, press **Left / Config**, set **Connection → BLE**, then choose a **Profile** (make more under **Profiles & Devices → New profile**). Configure that profile's Bluetooth name, MAC and pairing settings; each change says what it does to paired devices before it is saved. Return to the script and pair from your computer or phone.
3. Press **Down** while idle in Bluetooth mode to view devices by profile. **OK** chooses the profile used by a device.
4. To use structured scripts, save a plaintext `.txt` file in `SD/badusb`, with `REM DUCKY3` near the start. Select the file in BadBT and press **OK** to run. Open an empty text editor first for the included harmless examples.

```text
REM DUCKY3
DELAY 1000
VAR $count = 3
WHILE ($count > 0)
    STRINGLN Momentum Pro test $count
    $count = ($count - 1)
END_WHILE
```

## Build and test

```sh
git submodule update --init --recursive --jobs 8
python3 tests/momentum_pro/test_ducky3.py
python3 tests/momentum_pro/test_adapter_boundary.py
python3 tests/momentum_pro/test_bt_keys.py
python3 tests/momentum_pro/test_bundled_scripts.py
SANITIZE=1 python3 tests/renewed/test_badbt_profiles.py
./fbt updater_package
```

The firmware source, build tools and GPL-3.0 attribution are retained. Upstream's original introduction follows in `ReadMe.md`; this document describes the private fork's changes.
