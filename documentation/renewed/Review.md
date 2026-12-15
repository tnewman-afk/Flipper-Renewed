# Flipper Renewed engineering review

**15 December 2026 · Local development branch `dev` · Ready for code review and controlled bench testing**

The inherited firmware builds. The highest-impact findings were a restore path that could erase an ESP before validating the whole image, a sleep setting that could never persist, and references to theme data that could outlive the theme. The follow-up commits address those paths. Physical boot, endurance, radio behaviour, pairing and ESP recovery remain unverified.

## What was reviewed

The six inherited commits span **1,346 changed files, 105,130 insertions and 20,713 deletions** relative to local base `9991e327d`. The review covered the history, merge decisions, deleted files, API changes, submodule pins and package contents. Direct code review concentrated on the shared loader, allocator, graphics, power service, ESP worker and their failure paths. This is a targeted review. It leaves individual merged apps, all protocol changes and a complete security assessment open.

| Inherited commit | Finding and decision |
| --- | --- |
| `c2604f8e2` · merge | Keep Momentum's interface, Unleashed's on-demand loading work and the vendored protocol definitions. The [merge record](MergeNotes.md) identifies areas where only one implementation survived. Hardware behaviour and exact parity still need checking. |
| `2f41bc49a` · power | The ninth public RTC flag could not fit in the stored byte. It now maps to a reserved bit outside the flag byte. Power accounting separates USB input, 5 V output and gauge failure. The power service no longer relies on a queued pointer to an expired local value. |
| `4831ff697` · AES | Keep the ROM-table configuration. The linked F7 ELF places the four AES lookup tables in read-only flash. These symbols total 2,560 bytes. Avoid inferring a measured runtime heap gain from that figure. |
| `88dd6e035` · ESP | The ROM comparison expected 32 hexadecimal characters. Passing the 16 raw digest bytes could fail the check or overread the buffer. The worker now formats the digest, stages and rereads backups, and validates the full restore file before erase. |
| `1a1f732ab` · documentation | Replaced blanket performance and compatibility claims with [sources](FirmwareComparison.md), a [measurement method](Battery.md) and an explicit [hardware checklist](TestPlan.md). |
| `7bef80250` · branding | Retain the Renewed label, R icon and legacy Momentum routing. The original build split the origin at the space and only recorded Flipper. The build now passes the full name as one argument and defines both `FW_ORIGIN_FlipperRenewed` and `FW_ORIGIN_Momentum` for source compatibility. The updater is named `renewed-dev-<hash>`. Older internal paths and symbols remain for compatibility. Verify the visible screens and old shortcuts on a device. |

## Follow-up code to review first

| Priority | Location | Change and remaining risk |
| --- | --- | --- |
| 1 | [ESP worker](../../applications/system/esp_backup/esp_backup_worker.c) | A malformed, unreadable, wrong-size or mismatched RN1 image fails preflight. Legacy images lack the saved checksum and family check. A failure after erase still requires board recovery. No real UART test has been performed. |
| 2 | [Asset packs](../../lib/momentum/asset_packs.c) and [GUI animation](../../applications/services/gui/icon_animation.c) | Replacement lists publish after loading. The GUI detaches the pack before freeing it and resets its cached font. Persistent animations keep the original icon and scalar timing data. Exercise concurrent remounts, theme changes and large packs on a device. |
| 3 | [Heap](../../furi/core/memmgr_heap.c) and [loader](../../applications/services/loader/loader.c) | Optional assets and ELF sections have nonfatal allocation paths. App startup checks stack alignment, total RAM and contiguous space. It shows extraction progress. The preflight is a snapshot. Other tasks can allocate after it, and normal system allocation still fails fast on exhaustion. |
| 4 | [Desktop](../../applications/services/desktop/animations/animation_manager.c) and [Battery Doctor](../../applications/settings/power_settings_app/scenes/power_settings_scene_battery_doctor.c) | Idle frame and rotation timers pause after the display timeout. The existing desktop tick drives this decision. The user can re-enable dark playback. Fix All asks before cutting 5 V. Measure actual idle current and resume latency. |
| 5 | [Decoder](../../lib/toolbox/compress.c) and [menu drawing](../../applications/services/gui/elements.c) | Direct in-memory decoding removes two 256-byte temporary buffers per call. Fitting labels draw directly. Image sizes and partial loads have additional checks. Malformed third-party content, particularly complete font validity, still needs broader testing. |

## Source and compatibility boundaries

- [Official](https://github.com/flipperdevices/flipperzero-firmware) `c13277cad` is an ancestor of the merged [Unleashed](https://github.com/DarkFlippers/unleashed-firmware) `ce5e7e0e3`. The fetched Unleashed tip `23fa8e721` is three commits ahead. The later protocol changes and first-launch default were left out of this reliability pass.
- The existing [Momentum](https://github.com/Next-Flip/Momentum-Firmware) revision `d3f89dfe2` and `applications/external` revision `55a446b1b` remain pinned. The two dot-prefixed app IDs `.cli_gui` and `.f0_mtp` fail manifest validation in both builds. They are absent from both package inventories.
- Official changes `7432d21a7` and `11c1012ea` moved the CCID debug app and removed the previous firmware HAL interface. Older apps importing those removed functions may require an update. Unleashed `6aa1e55dc` removed the old in-firmware JavaScript test suite after its engine moved to an SD app. That leaves a test coverage gap.
- The original merge selected Momentum's lock and menu implementations. Unleashed's separate Quick Settings view and plugin menu implementation were omitted. The full 11-frame level-up sequence now lives on SD. The public flash icon contains its last two frames. All 11 source PNG files matched the earlier revision byte for byte.
- A screen-by-screen comparison, module stress run and Bluetooth migration test on an actual Flipper are still required. Matching package paths cannot establish these behaviours.

## Evidence and reproduction

The local comparison starts at `7bef80250`, the last inherited commit. Its main image is 878,540 bytes, leaving 2,100 bytes before the pinned light BLE radio. The updater check reads the DFU payload, checks the full firmware origin and all three CRCs, compares the radio to the pinned binary, verifies the resources and checks the ELF metadata of the packaged apps and plugins. Use the exact hashes and byte counts in the build report alongside the review package.

The Windows host runs used Clang targeting the Microsoft runtime and AddressSanitizer. The test launcher supplied the POSIX line reader missing on Windows and allowed five existing Clang integer-narrowing warnings in the legacy parser. Production parser code was unchanged. Linux GCC with AddressSanitizer and UndefinedBehaviorSanitizer is configured in the [workflow](../../.github/workflows/flipper-renewed.yml). A hosted CI run is still outstanding.

| Host suite | What passed locally |
| --- | --- |
| Power | 512 RTC combinations, gauge and USB transitions, tick wrap, thresholds, rounding, time estimates, GPIO cancellation and pause/resume policy |
| ESP | Simulated collisions, sync and rename failures, short reads and writes, checksum and family mismatch, cancellation, and failure after erase |
| Heap | 50,000 operations with alignment, overflow, reserve, integrity and coalescing checks in a 32 KiB arena |
| Codec | 1,024 round trips, exact-fit and short buffers, malformed headers and icon decoding |
| Loader and GUI | Fragmentation, malformed stack sizes, bounded app names, progress throttling, theme replacement, 1,000 fitting labels and 192 clipping cases |
| Existing regression suites | 68 interpreter cases, 14 adapter cases and the Bluetooth key-store tests, including migration and isolation |

The [host fixtures](../../tests/renewed) compile selected production functions with hardware or OS boundaries substituted. They cannot simulate actual scheduler timing, radio state or battery performance. On a Linux checkout with submodules and GCC, run the following commands.

```sh
for test in tests/renewed/test_*.py tests/momentum_pro/test_*.py
do
    SANITIZE=1 python3 "$test" || exit 1
done
./fbt updater_package
python3 tests/renewed/check_package.py dist/f7-C/flipper-z-f7-update-*.tgz --baseline /path/to/previous.tgz
```

Keep the earlier updater outside the build output directory before rebuilding. The final comparison should retain all 274 app and 123 plugin paths from the inherited build. Complete the [bench checklist](TestPlan.md) before considering a release.
