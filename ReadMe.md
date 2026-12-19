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
  <b>Flipper Renewed</b> is custom firmware for Flipper Zero. It combines the customisation of Momentum with features from Unleashed and the official firmware. The Ribbon puts your most-used files under each app, and Battery Doctor helps you find settings that drain power.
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
      Keep up to 32 keyboard identities, each with its own name, MAC address and paired devices. Switch between them in a couple of clicks. <b>Rename</b> one and everything stays paired. <b>Export</b> one and import it on another Flipper with its pairings intact. If a change would unpair your devices, BadBT warns you first.<br><br>
      <a href="documentation/keyboard/bluetooth-profiles.md">Bluetooth profiles →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/coding.gif" alt="The dolphin coding in a shell" width="240"></td>
    <td>
      <h3>DuckyScript 3</h3>
      Write smarter BadUSB scripts with variables, loops, <code>IF</code> statements, functions and random, human-like typing. Start a script with <code>REM DUCKY3</code> to use it. Your old scripts still work as they are.<br><br>
      <a href="documentation/keyboard/ducky-script-3.md">Tutorial and command reference →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/dj.gif" alt="The dolphin as a DJ" width="240"></td>
    <td>
      <h3>76 harmless pranks, ready to run</h3>
      A tried and tested set for <b>iPhone</b>, <b>Android</b> and <b>Windows</b>. Rickroll a friend, crank their volume to max, fake a never-ending iOS update, leave a self-destruct countdown in their notes, or text their friends as a ghost. Every prank tells you how to undo it.<br><br>
      <a href="documentation/keyboard/badkb-prank-library.md">Prank library →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/radio.gif" alt="The dolphin hijacking a radio" width="240"></td>
    <td>
      <h3>Sub-GHz and Infrared, sharpened</h3>
      Find a frequency and start reading it with one press. Record a whole routine of remote presses and play it back, or let <b>Smart Learn</b> find the right buttons for you. The Sub-GHz Bruteforcer and the iButton and RFID fuzzers are built in.<br><br>
      <a href="documentation/renewed/Interface.md#sub-ghz">Sub-GHz</a> · <a href="documentation/renewed/Interface.md#infrared">Infrared →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/tv.gif" alt="The dolphin on the sofa with popcorn, watching TV" width="240"></td>
    <td>
      <h3>2,000+ IR remotes, out of the box</h3>
      TVs, air conditioners, projectors, soundbars, fans, LED lights and much more: over 2,000 ready-made remotes for 48 kinds of device, sorted by type and brand. Install the update with the IR library and they're on your Flipper from the first boot, no downloading or copying needed. Prefer a lighter install? There's an update without it too.<br><br>
      <a href="documentation/renewed/Interface.md#infrared">Infrared →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/soldering.gif" alt="The dolphin soldering" width="240"></td>
    <td>
      <h3>ESP Backup &amp; Restore</h3>
      Back up an ESP board to the SD card and restore it later, straight from the Flipper. It checks the board and the file before it writes anything.<br><br>
      <a href="documentation/renewed/EspTools.md">Checks, limits and recovery →</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="documentation/readme/waves.gif" alt="The dolphin relaxing on a beach" width="240"></td>
    <td>
      <h3>Battery Doctor</h3>
      See what's draining your battery and fix the usual culprits from one screen. Desktop animations can pause while the screen is off, so your Flipper lasts longer on standby.<br><br>
      <a href="documentation/renewed/Battery.md">How the estimate works →</a>
    </td>
  </tr>
</table>

### The Ribbon menu, and the rest of the interface

Press **OK** and pick an app with **Left** and **Right**. Press **Down** to jump straight back into its recent files, with the ones you use most at the top. A quick tour shows you around on first boot.

<p align="center">
  <img src="documentation/renewed/images/interface.png" alt="Install screen, first-boot tour, Ribbon menu, BadBT devices and Flipkey prompts" width="88%">
</p>

Hold **Up** on the desktop and your Flipper becomes a **USB security key** for signing in to websites, with passkeys and a PIN you enter on the Flipper. It's experimental, so try it on a test account first. [How it works](documentation/renewed/Interface.md#security-key-over-usb).

---

## 📦 Install

> [!WARNING]
> **Development build.** Back up your Flipper and microSD card before installation. Keep a copy of the official firmware for recovery. [Installation guide](https://flipper-renewed.vercel.app/docs/install).

1. **Back up first.** Copy the SD card, especially `/badusb` and `/apps_data/bad_kb`, which hold your BadBT profiles and pairing keys.
2. [Download the F7 updater](https://github.com/tnewman-afk/Flipper-Renewed/releases) from **Assets**. Choose the file ending in **.tgz** and leave it compressed. No GitHub account is required. There are two: the one ending in **-ir.tgz** includes the IR remote library, the other leaves it out for a smaller install.
3. In [qFlipper](https://flipperzero.one/update), choose **Install from file** and pick the `.tgz`.

Switching firmware? Keep your backup until you have checked your files, apps and Bluetooth connections. [Compatibility notes](COMPATIBILITY.md).

## 🚀 First steps

| I want to… | On the Flipper | More |
| --- | --- | --- |
| Open an app, or one of its recent files | **OK** → Left / Right → **Down** for files | [Ribbon](documentation/renewed/Interface.md#ribbon) |
| Pair a keyboard identity, or make a new one | BadBT → **Profiles & Devices** | [Profiles](documentation/keyboard/bluetooth-profiles.md) |
| Use Bluetooth Remote | BadBT → **BT Remote**, or press **Up** on an idle BLE script | [Remote controls](documentation/keyboard/bluetooth-profiles.md#bt-remote) |
| Check the link or choose a shortcut | BadBT → **BT Dashboard** → **Right** to cycle shortcuts, **OK** to open | [Dashboard](documentation/keyboard/bluetooth-profiles.md#bt-dashboard) |
| Rename, export or delete a profile | In that list, **Right** on the profile | [What each change does](documentation/keyboard/bluetooth-profiles.md#what-each-change-does-to-paired-devices) |
| Run a prank | BadBT → **Scripts** → `Pranks` → the target's folder → **OK** | [Prank library](documentation/keyboard/badkb-prank-library.md) |
| Start a read from a frequency | Sub-GHz → Find frequency → **OK** | [Sub-GHz](documentation/renewed/Interface.md#sub-ghz) |
| Control a TV, AC or projector without its remote | Infrared → Saved Remotes → `repo` → type → brand | Needs the update with the IR library |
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

Add `IR_LIBRARY=1` to build the update with the IR remote library. It goes on the SD card as `infrared/repo`, and the package name ends in `-ir`. Without it you get the lighter build.

`.\fbt.cmd flash_usb_full` builds and installs over USB in one step. Close qFlipper first, because it holds the serial port.

The checker reads the packaged firmware and SD resources, checks the pinned radio binary and validates every bundled app manifest. Add `--baseline <earlier-package.tgz>` to check that previously packaged apps and plugins are still present. With the current light BLE stack the main image must fit below `0x080D7000` (880,640 bytes).

<details>
<summary><b>Host tests</b> (parsers, profiles, pranks, UI renders)</summary>

The production C runs on the host with only the RTOS and hardware stubbed. On Windows, run these inside WSL.

```sh
SANITIZE=1 python3 tests/renewed/test_badbt_profiles.py
SANITIZE=1 python3 tests/renewed/test_badbt_devices.py
SANITIZE=1 python3 tests/keyboard/test_ducky3.py
python3 tests/keyboard/test_bundled_scripts.py
python3 tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes/badbt_devices.c
```

CI runs the full set on every push; see [`.github/workflows/flipper-renewed.yml`](.github/workflows/flipper-renewed.yml).

</details>

## 📚 Documentation

| | |
| --- | --- |
| [Using Flipper Renewed](documentation/renewed/Interface.md) | Ribbon, BadBT devices, Flipkey, Infrared, Sub-GHz |
| [Bluetooth profiles](documentation/keyboard/bluetooth-profiles.md) | Create, rename, export and import, and what each setting does to pairings |
| [DuckyScript 3](documentation/keyboard/ducky-script-3.md) | Tutorial, command reference and compatibility |
| [Prank library](documentation/keyboard/badkb-prank-library.md) | All 76 scripts, and how each was tested |
| [Battery](documentation/renewed/Battery.md) · [ESP tools](documentation/renewed/EspTools.md) | Battery Doctor; ESP backup and restore |
| [Firmware comparison](documentation/renewed/FirmwareComparison.md) · [Merge notes](documentation/renewed/MergeNotes.md) | What came from Momentum, Unleashed and the official firmware |
| [Engineering review](documentation/renewed/Review.md) · [Test plan](documentation/renewed/TestPlan.md) | Build checks, compatibility and device checklists |
| [Compatibility notes](COMPATIBILITY.md) · [Changelog](CHANGELOG.md) | Compatibility, and changes in this build |

## 💛 Credits and licence

Flipper Renewed is **GPL-3.0**. Credit for inherited code belongs to the [Momentum team](https://github.com/Next-Flip/Momentum-Firmware), the [Unleashed team](https://github.com/DarkFlippers/unleashed-firmware), [Flipper Devices](https://github.com/flipperdevices/flipperzero-firmware) and the authors of the bundled apps and libraries. Their histories and licence notices remain in the source tree. The animated dolphins and the banner's dolphin are the firmware's own animations ([`assets/dolphin`](assets/dolphin)), drawn by `documentation/readme/make_art.py`. The hero illustration was generated with Codex from those frames.

Flipper Zero is a trademark of Flipper Devices Inc. Flipper Renewed is an independent project without affiliation or endorsement from Flipper Devices.

<p align="center">
  <img src="documentation/readme/hacking.gif" alt="" width="128"><br>
  <sub>made with too much free time and a dolphin</sub>
</p>
