# Hardware review checklist

**Every box below is open.** Record the exact updater hash, device revision, SD type, settings and any crash logs for each run. Start with backups of internal data and the SD card. Use a spare card, owned test hardware and a recovery image.

## Boot and migration

- [ ] Boot with a fresh card and with a copy of an existing Momentum card. Check the About screen for Flipper Renewed, `rnwd-dev` and API 88.38. Verify the R icon, menu layout, lock shortcuts and old Momentum keybinds.
- [ ] Check recovery to a known-good build. Verify data and settings from the backup. Keep the original card untouched.
- [ ] Check that a card with no assets, a missing frame and an invalid pack each leave a usable desktop. Open a menu after each case.
- [ ] Verify all five existing Bluetooth profiles on owned hosts. Check migration, pairing, reconnect after reboot, isolation between hosts and removal of a single pairing. Verify existing local scripts remain readable.

## Stability and memory

- [ ] Capture free heap, minimum free heap, largest free block and thread stack headroom after boot. Repeat after 50 open and close cycles through Settings, Archive and a large SD app. Investigate a downward trend after warm-up, a failed launch or a reboot.
- [ ] Exercise normal, deferred and menu launches, a missing app, an incompatible app and a first launch with many extracted files. Check the progress bar clears on errors and subsequent launches.
- [ ] Switch packs while returning from apps. Repeat with a custom spinner, a custom font and a custom level-up animation. Check that display and input recover after unloading and reloading packs.
- [ ] Verify the full level-up sequence with the SD resources, then the two-frame fallback. Check a launch during playback and a return to idle. Confirm that level-up never appears in random rotation.
- [ ] Use a test card to try a truncated icon, a partial animation and low free memory. Observe fallback or a clean error. Check for a steady heap after repeating. Test the largest known-good pack as well.
- [ ] Test Archive with empty and large folders, favourites, case-only renames and cancelled file operations. Check that unreadable folders can be exited without losing existing files.
- [ ] Check on-demand NFC and Sub-GHz plugin loading, opening existing test files and returning to the desktop. Confirm ordinary read-only workflows on owned test hardware. Record missing imports and regressions separately.
- [ ] Check a representative official app and an Unleashed app against this SDK. Record version warnings, missing symbols and behavioural differences.

## Power

- [ ] Run the [controlled idle comparison](Battery.md). Record the difference with **Anim in Dark** enabled. Verify wake on input, normal alarms, charging, lock and a forced backlight.
- [ ] Toggle Debug and SWD in Sleep independently. Reboot after each change. Check persistence, sleep entry, debugger attachment and all unrelated settings.
- [ ] Check **On USB**, **Measuring** and a plausible average after enough time and discharge. Confirm that supplying a test load does not reset the measurement.
- [ ] Try individual fixes and **Fix All** with a disposable GPIO load. Cancel the warning and verify all settings and power are unchanged. Then confirm and verify the selected changes. Check Bluetooth and animation preferences remain as configured.

## ESP board recovery

- [ ] Use a spare board with independent recovery and a known-good image. Verify chip identity and size before any write. Check a read-only backup twice and compare its contents independently.
- [ ] Check a cancelled backup, a full SD card and a filename collision. Verify previous files remain intact. Test rejection of wrong-size, damaged and wrong-family RN1 files before erase.
- [ ] Only after the read checks pass, restore the known-good backup to the same spare board with stable power. Verify post-write comparison and a successful boot. Keep the independent recovery method available. Never interrupt a live restore for testing.
- [ ] Verify the legacy-file warning and the SD-only status on unsupported chip verification paths without risking the only copy of a device.
