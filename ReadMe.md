<p align="center">
  <img src="documentation/readme/banner.svg" alt="FLIPPER-RENEWED: custom firmware for Flipper Zero" width="100%">
</p>

<p align="center">
  <img alt="Licence GPL-3.0" src="https://img.shields.io/badge/licence-GPL--3.0-ff8200?style=for-the-badge&labelColor=101012">
  <img alt="Target f7" src="https://img.shields.io/badge/target-f7-ff8200?style=for-the-badge&labelColor=101012">
  <img alt="API 88.40" src="https://img.shields.io/badge/API-88.40-ff8200?style=for-the-badge&labelColor=101012">
  <img alt="Status: development build" src="https://img.shields.io/badge/status-dev_build-ffb347?style=for-the-badge&labelColor=101012">
</p>

<p align="center">
  <img src="documentation/readme/hero.png" alt="Pixel-art dolphin leaping out of the waves at sunrise, under radio waves" width="100%">
</p>

<p align="center">
  <b>Flipper Renewed</b> is a custom firmware for Flipper Zero, built on the Momentum Pro fork. It brings together the best of <b>Momentum</b>, <b>Unleashed</b> and the <b>official firmware</b>, with a new Ribbon menu, Bluetooth keyboard profiles you can name, move and share, and DuckyScript 3.
</p>

<p align="center">
  <a href="#-whats-inside">What's inside</a> ·
  <a href="#-install">Install</a> ·
  <a href="#-first-steps">First steps</a> ·
  <a href="#-build-it-yourself">Build</a> ·
  <a href="#-documentation">Docs</a> ·
  <a href="#-credits-and-licence">Credits</a>
</p>

---

## 🐬 What's inside

<table>
  <tr>
    <td width="260" align="center"><img src="documentation/readme/hacking.gif" alt="The dolphin typing at a computer" width="240"></td>
    <td>
      <h3>BadBT: Bluetooth keyboard profiles</h3>
      Make as many keyboard identities as you need (up to 32), each with its own name, Bluetooth name, MAC address and pairings. <b>Rename</b> one and every device stays paired. <b>Export</b> one to a single file and import it on another Flipper, keys and all. Before any setting changes, a confirm screen says exactly what happens to the devices paired with it.<br><br>
      <a href="documentation/momentum-pro/bluetooth-profiles.md">Bluetooth profiles →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/coding.gif" alt="The dolphin coding in a shell" width="240"></td>
    <td>
      <h3>DuckyScript 3</h3>
      Variables, <code>IF</code>/<code>WHILE</code>, functions, random numbers and human-like typing jitter, opt-in with <code>REM DUCKY3</code>. Your existing BadUSB scripts keep working unchanged.<br><br>
      <a href="documentation/momentum-pro/ducky-script-3.md">Tutorial and command reference →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/dj.gif" alt="The dolphin as a DJ" width="240"></td>
    <td>
      <h3>76 harmless pranks, ready to run</h3>
      Rickrolls, volume rollercoasters, fake "iOS 99" updates, a self-destruct countdown note and the Ghost Texter. Every one has a script for <b>Android</b>, <b>Windows</b> or <b>iPhone</b>, says how to undo it, and is checked in CI against the real interpreter. The iPhone set was run from a Flipper over Bluetooth.<br><br>
      <a href="documentation/momentum-pro/badkb-prank-library.md">Prank library →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/radio.gif" alt="The dolphin hijacking a radio" width="240"></td>
    <td>
      <h3>Sub-GHz and Infrared, sharpened</h3>
      <b>Find frequency → OK</b> starts a read on what it heard. Infrared <b>Sequences</b> record a remote routine, and <b>Smart Learn</b> finds matching buttons. Includes the Sub-GHz Bruteforcer and the iButton/RFID fuzzers.<br><br>
      <a href="documentation/renewed/Interface.md#sub-ghz">Sub-GHz</a> · <a href="documentation/renewed/Interface.md#infrared">Infrared →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/soldering.gif" alt="The dolphin soldering" width="240"></td>
    <td>
      <h3>ESP Backup &amp; Restore</h3>
      Back up and restore an ESP board you own using the SD card, with checks before anything is written.<br><br>
      <a href="documentation/renewed/EspTools.md">Checks, limits and recovery →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/waves.gif" alt="The dolphin relaxing on a beach" width="240"></td>
    <td>
      <h3>Battery Doctor and a calmer idle</h3>
      See average drain and check five power settings. Desktop animations can pause when the backlight is off, to cut idle wakeups, and the loader checks memory before it starts an app.<br><br>
      <a href="documentation/renewed/Battery.md">How the estimate works →</a>
    </td>
  </tr>
</table>

### The Ribbon menu, and the rest of the interface

Press **OK** for the Ribbon. **Left** and **Right** pick an app and **Down** shows its recent files, up to 40 per app with the most used first. A short tour runs on first boot, and older shortcuts still resolve.

<p align="center">
  <img src="documentation/renewed/images/interface.png" alt="Install screen, first-boot tour, Ribbon menu, BadBT devices and Security Key prompts" width="88%">
</p>

The experimental **USB Security Key** (U2F plus a subset of CTAP 2.0, with on-device PIN) is one long press of Up away. Use it only with a test account that has another way to sign in. [Read the details first](documentation/renewed/Interface.md#security-key-over-usb).

---

## 📦 Install

> [!WARNING]
> **This is a development build.** The F7 build and host tests pass, but physical boot, battery endurance, pairing, ESP recovery and feature parity still need [device testing](documentation/renewed/TestPlan.md). Keep a known-good official recovery package.

1. **Back up first.** Copy the SD card, especially `/badusb` and `/apps_data/bad_kb`, which hold your BadBT profiles and pairing keys.
2. Build the updater (see [below](#-build-it-yourself)) or download the `flipper-renewed-f7-…` artifact from a CI run.
3. In [qFlipper](https://flipperzero.one/update), choose **Install from file** and pick the `.tgz`.

Coming from Momentum Pro? Your scripts, settings and five BadBT profile slots carry over as they are, with the same names, MACs and pairing key files. No pairing is lost. [Compatibility notes](MOMENTUM_PRO.md).

## 🚀 First steps

| I want to… | On the Flipper | More |
| --- | --- | --- |
| Open an app, or one of its recent files | **OK** → Left / Right → **Down** for files | [Ribbon](documentation/renewed/Interface.md#ribbon) |
| Pair a keyboard identity, or make a new one | BadBT → **Left** (Config) → **Profiles & Devices** | [Profiles](documentation/momentum-pro/bluetooth-profiles.md) |
| Rename, export or delete a profile | In that list, **Right** on the profile | [What each change does](documentation/momentum-pro/bluetooth-profiles.md#what-each-change-does-to-paired-devices) |
| Run a prank | BadBT → `Pranks` → the target's folder → **OK** | [Prank library](documentation/momentum-pro/badkb-prank-library.md) |
| Start a read from a frequency | Sub-GHz → Find frequency → **OK** | [Sub-GHz](documentation/renewed/Interface.md#sub-ghz) |
| Record a remote routine, or find matching buttons | Infrared → Sequences / Smart Learn | [Infrared](documentation/renewed/Interface.md#infrared) |
| Check battery drain | Settings → Power → Battery Doctor | [Battery](documentation/renewed/Battery.md) |
| Keep animations playing with the backlight off | Renewed → Interface → Graphics → Anim in Dark | Off by default |
| Keep a debugger attached during sleep | Settings → System → SWD in Sleep | Separate from the debug menu |

## 🔧 Build it yourself

Every app and library is in the tree as plain files, so a plain clone builds; there are no submodules to fetch. The first build downloads the official Flipper toolchain.

**Linux / macOS**

```sh
./fbt updater_package
python3 tests/renewed/check_package.py dist/f7-C/flipper-z-f7-update-*.tgz
```

**Windows (PowerShell)**

```powershell
.\fbt.cmd updater_package
$package = Get-ChildItem dist/f7-C -Filter 'flipper-z-f7-update-*.tgz' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
python tests/renewed/check_package.py $package.FullName
```

`.\fbt.cmd flash_usb_full` builds and installs over USB in one step. Close qFlipper first, because it holds the serial port.

The checker reads the packaged firmware and SD resources, checks the pinned radio binary and validates every bundled app manifest. Add `--baseline <earlier-package.tgz>` to check that previously packaged apps and plugins are still present. With the current light BLE stack the main image must fit below `0x080D7000` (880,640 bytes).

<details>
<summary><b>Host tests</b> (parsers, profiles, pranks, UI renders)</summary>

The production C runs on the host with only the RTOS and hardware stubbed. On Windows, run these inside WSL.

```sh
SANITIZE=1 python3 tests/renewed/test_badbt_profiles.py
SANITIZE=1 python3 tests/renewed/test_badbt_devices.py
SANITIZE=1 python3 tests/momentum_pro/test_ducky3.py
python3 tests/momentum_pro/test_bundled_scripts.py
python3 tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes/badbt_devices.c
```

CI runs the full set on every push; see [`.github/workflows/flipper-renewed.yml`](.github/workflows/flipper-renewed.yml).

</details>

## 📚 Documentation

| | |
| --- | --- |
| [Using Flipper Renewed](documentation/renewed/Interface.md) | Ribbon, BadBT devices, Security Key, Infrared, Sub-GHz |
| [Bluetooth profiles](documentation/momentum-pro/bluetooth-profiles.md) | Create, rename, export and import, and what each setting does to pairings |
| [DuckyScript 3](documentation/momentum-pro/ducky-script-3.md) | Tutorial, command reference and compatibility |
| [Prank library](documentation/momentum-pro/badkb-prank-library.md) | All 76 scripts, and how each was tested |
| [Battery](documentation/renewed/Battery.md) · [ESP tools](documentation/renewed/EspTools.md) | Battery Doctor; ESP backup and restore |
| [Firmware comparison](documentation/renewed/FirmwareComparison.md) · [Merge notes](documentation/renewed/MergeNotes.md) | What came from Momentum, Unleashed and the official firmware |
| [Engineering review](documentation/renewed/Review.md) · [Test plan](documentation/renewed/TestPlan.md) | What is verified, and what still needs a device |
| [Momentum Pro notes](MOMENTUM_PRO.md) · [Changelog](CHANGELOG.md) | Compatibility, and changes in this build |

## 💛 Credits and licence

Flipper Renewed is **GPL-3.0**. Credit for inherited code belongs to the [Momentum team](https://github.com/Next-Flip/Momentum-Firmware), the [Unleashed team](https://github.com/DarkFlippers/unleashed-firmware), [Flipper Devices](https://github.com/flipperdevices/flipperzero-firmware) and the authors of the bundled apps and libraries. Their histories and licence notices remain in the source tree. The animated dolphins and the banner's dolphin are the firmware's own animations ([`assets/dolphin`](assets/dolphin)), drawn by `documentation/readme/make_art.py`. The hero illustration was generated with Codex from those frames.

Flipper Zero is a trademark of Flipper Devices Inc. Flipper Renewed is an independent project without affiliation or endorsement from Flipper Devices.

<p align="center">
  <img src="documentation/readme/hacking.gif" alt="" width="128"><br>
  <sub>made with too much free time and a dolphin</sub>
</p>
