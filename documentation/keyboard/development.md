# Development record

## Baseline and scope

* Firmware: Next-Flip/Momentum-Firmware `dev`, commit `d3f89dfe2ef6b01839201598e9be1590cba80322`.
* Extra apps: Next-Flip/Momentum-Apps `55a446b1b01bf2a2f98161d704e62cc47075ad30`.
* All other upstream submodule pins are retained. No bundled third-party app was modified.
* GPL-3.0 licensing and upstream attribution/history are preserved.

## Source inspection findings

BadKB's implementation is under `applications/main/bad_usb`, with app id `bad_kb`. The upstream interpreter streams lines through `ducky_script.c`, dispatches commands through `ducky_script_commands.c`, and uses a worker state machine for connection, execution, delays, button waits and pause/stop.

Upstream already supported several commands beyond basic DuckyScript 1.0, including STRINGLN, HOLD/RELEASE, media keys and mouse commands. It did not implement structured variables, IF/WHILE or functions.

The upstream BLE implementation used one `.bt_hid.keys` path and one saved name/MAC/pairing configuration. The Bluetooth service reads its pairing file into shared STM32 NVM SRAM before restarting the BLE controller. A failed load returned without clearing that SRAM or replacing the previous root keys, allowing a new/missing bond file to inherit previous in-memory identity data.

The upstream command fallback also accepted arbitrary text as its first character's keycode. New-mode unknown commands must therefore be rejected explicitly rather than silently passed to that fallback.

## Bluetooth profiles

BadBT lists up to 32 named profiles and shows the selected profile separately from the current connection. See [Bluetooth profiles](bluetooth-profiles.md) for the interface and [device checks](hardware-checks.md) for validation.

## Script changes

`ducky3.c/.h` are a portable, independently authored C interpreter. They do not use Hak5 compiler source or implement Hak5 bytecode. The syntax references were Hak5's public quick reference and extension documentation.

The engine validates block structure and indexes jump targets. It implements bounded symbol/constant/function tables, 16-bit expression evaluation, short-circuit logical operations, conditions, loops, text/comment blocks, reusable extension wrappers, global variables and zero-argument functions. Expression evaluation can suspend for a function containing HID commands or delays and resume with its return value; calls use a bounded heap-resident continuation stack rather than recursive execution on the C stack.

`ducky3_adapter.c/.h` index physical file offsets, read one source line per VM step, expose supported host-feedback variables, and dispatch emitted commands through the original BadKB handlers. It adds Flipper LED mappings, stoppable USB lock-state waits, lock-state save/restore and modifier/reset controls. Random values come from the hardware RNG. Jitter uses the existing delayed-character worker.

An exact `REM DUCKY3` comment opts a file into this engine. Unmarked files retain the original streaming parser, literal-string semantics, REPEAT handling and commands. New-mode source limits do not constrain legacy files. Old first-line ID/BLE_ID/BT_ID configuration remains in the upstream preloader.

The worker allocates a 4 KiB stack for bounded expression parsing, resets VM state when starting again and guards HID teardown when preflight fails before HID initialisation. Runtime errors release keys using the existing error/stop paths.

## Build and release

The [workflow](../../.github/workflows/flipper-renewed.yml) runs host tests and checks the full F7 updater. Public packages are available from [Releases](https://github.com/tnewman-afk/Flipper-Renewed/releases). The [upstream workflow copies](upstream-workflows) are retained for reference.

## Verification

* **68 production-interpreter tests pass**, including nested conditions/loops, globals, function calls before declaration, nested return-valued function calls, suspended function output/delays, short-circuit side effects, unsigned wrapping, bitwise/exponent operators, random bounds, text/comment blocks, extension wrappers, reset, physical error lines and resource/error cases.
* The same tests pass under **AddressSanitizer and UndefinedBehaviourSanitizer**. LeakSanitizer cannot inspect process tasks in this development container; the local sanitiser runs use `ASAN_OPTIONS=detect_leaks=0`. Address/undefined checks remain enabled.
* **14 adapter boundary tests pass**, including every bundled upstream demo remaining in legacy mode, exact opt-in-marker detection and indexed reads of blank, final, LF/CRLF, maximum-size and overlong lines. These compile the production scanner/reader functions with an in-memory file HAL and also pass address/undefined sanitiser checks.
* Production `bt_keys_storage.c` is compiled against deterministic host HAL/storage shims. Checks cover independent root keys and bonds, restoration, clearing a shorter-file tail, unpairing one identity without changing another, missing/corrupt/wrong-magic/truncated/oversized stores, legacy v0→v1 upgrade and bounds on SRAM updates. Normal and address/undefined-sanitised runs pass.
* The BadKB FAP and full firmware/updater package build with the pinned Flipper toolchain. The full package includes the extra apps. Upstream external-app warnings remain; two upstream manifests use invalid leading-dot app IDs and are skipped by the existing builder.
* **The 76 bundled prank scripts** in `badusb/Pranks` pass `test_bundled_scripts.py`: each runs through the production interpreter, and every emitted command, key, media key and mouse value is checked against BadKB's tables. The Android and Windows ones were also replayed on real hosts with `badkb_replay.py`; the iPhone ones were run from a Flipper over Bluetooth with `flipper_cli.py`. See [Prank library](badkb-prank-library.md).
* **BadBT profiles** (`helpers/bad_bt_profile_list.c`) pass `tests/renewed/test_badbt_profiles.py`: stable ids and key-file names, the lowest free id, the 32-profile limit, MAC clashes, export file names, and what each change tells the user about paired devices. Screens render with `tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes/badbt_devices.c` (and `badbt_confirm.c`, in a separate run). See [Bluetooth profiles](bluetooth-profiles.md).
* Physical-device reconnection, GUI navigation, host LED feedback, end-to-end legacy-script typing and low-memory handling remain **unverified**. See the hardware acceptance checklist. No device was flashed.

Useful commands:

```sh
python3 tests/keyboard/test_ducky3.py
python3 tests/keyboard/test_adapter_boundary.py
python3 tests/keyboard/test_bt_keys.py
python3 tests/keyboard/test_bundled_scripts.py
SANITIZE=1 python3 tests/renewed/test_badbt_profiles.py
ASAN_OPTIONS=detect_leaks=0 SANITIZE=1 python3 tests/keyboard/test_ducky3.py
ASAN_OPTIONS=detect_leaks=0 SANITIZE=1 python3 tests/keyboard/test_adapter_boundary.py
ASAN_OPTIONS=detect_leaks=0 SANITIZE=1 python3 tests/keyboard/test_bt_keys.py
./fbt fap_bad_kb
./fbt updater_package
```

The ASAN_OPTIONS override is only needed in containers where LeakSanitizer cannot inspect `/proc`. In a normal host or Actions runner, use `SANITIZE=1` without suppressing leak checks.

## Reproducing this environment

The toolchain was downloaded through the upstream FBT bootstrap (version 39, GCC ARM 12.3). All submodules were restored to the recorded gitlink SHAs. This execution workspace does not preserve detached submodule HEADs reliably, so local vendor checkouts use a `momentum-pinned` branch at the exact pinned commit and builds use `FBT_NO_SYNC=1` after manual initialisation. This is an environment workaround only: repository gitlinks and standard recursive-clone instructions are unchanged.
