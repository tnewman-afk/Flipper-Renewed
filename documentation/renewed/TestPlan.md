# Hardware review checklist

**Every box below is open.** Record the exact updater hash, device revision, SD type, settings and any crash logs for each run. Start with backups of internal data and the SD card. Use a spare card, owned test hardware and a recovery image.

## Boot and migration

- [ ] Boot with a fresh card and with a copy of an existing Momentum card. Check the About screen for Flipper Renewed, `rnwd-dev` and API 88.41. Verify the R icon, menu layout, lock shortcuts and old Momentum keybinds.
- [ ] Check recovery to a known-good build. Verify data and settings from the backup. Keep the original card untouched.
- [ ] Check that a card with no assets, a missing frame and an invalid pack each leave a usable desktop. Open a menu after each case.
- [ ] Verify existing Bluetooth profiles on owned hosts. Check migration, pairing, reconnect after reboot, isolation between hosts and confirmed unpairing of a disposable profile. Verify existing local scripts remain readable.

## Interface and compatibility

- [ ] Check the wordmark while installing, the completion splash and all seven intro screens. Advance with OK and Right, return with Left and skip with Back. Check the old Momentum pack choice maps to Renewed without changing other packs.
- [ ] Start with a saved menu containing Momentum, Bad KB and U2F. Open it in the editor, save it and reboot. Verify Renewed, BadBT and Flipkey keep their positions. Test old shortcuts, a custom Hold Up and a deliberately disabled Hold Up after migration.
- [ ] Try Ribbon with no history, an upgraded `/ext/.recents` of bare paths, 45 files for one app (40 listed, most opened first), a file opened repeatedly rising to the top, a file deleted in Archive (gone) and one deleted from a computer (red light, buzz and removed when chosen), more than ten recent apps, a set clock and an unset one, long filenames, a custom menu and Settings. Open a recent file. Switch menu style, save and reboot. Check that the chosen style persists. In the top strip, hold Left and Right through the wrap line with a two-app menu and a menu of more than seven apps. Check a pinned FAP icon, the animated selected icon and a long name in the caption.
- [ ] In BadBT connect two test hosts on different profiles and reconnect a previously bonded host. Check IN USE, LINKED and recent order. Rename, reboot, select a device and verify the correct profile. Remove a history entry and check that it still reconnects. Cancel profile unpairing before trying it on a disposable profile. Check rotating private addresses for duplicates.

## App Search

- [ ] Try a cold search with 300 or more apps. Record scan time, responsiveness to Back, free heap and stack headroom. Cancel midway, change the query and retry. Verify the top 20 and a recent app winning a tie.
- [ ] Search for a setting and a main-menu tool. Launch a nested FAP and confirm returning to the menu. Repeat with a renamed file, two equal display names (hold OK for paths), a missing file after a scan, an unreadable app and the SD card removed during a scan. Open App Search from the menu without an SD card and check for a clear error.

## Flipkey

Use an independent recovery method, disposable accounts and a test identity. Keep an existing registered card and its matching Flipper data safe. Record host OS, browser version, request type, transport, result and any timeouts. Omit keys, PINs and personal account details from logs.

- [ ] Change Settings → Transport both ways, pressing OK several times during each switch. Check that the switching text appears at once, the setting changes only once, and the buzz and label match the active transport. Sign in over each transport afterwards.
- [ ] Check tap Up, hold Up and the PIN-locked shortcut, with Hold Up saved as Flipkey, Security Key and U2F. Cancel unlock, then unlock successfully. Confirm the app launches only after unlock, and that exiting restores normal USB and returns to an unlocked desktop.
- [ ] On a card used with the earlier Security Key or stock U2F, sign in with an existing U2F registration before and after updating. Confirm `key.u2f` gains a `Mac` line, the factory certificate in `/ext/u2f/assets` is unchanged and the counter keeps rising.
- [ ] Register a non-discoverable credential and two passkeys for one site. Restart the app, reboot and choose each account. Compare at least two browsers. Set, change and remove the ClientPIN, and check three wrong tries, Resume PIN attempts and the blocked state.
- [ ] Switch to NFC and sign in from an iPhone. Switch back to USB. Verify Back, host cancellation, disconnect and the 30-second timeout, and that a late button press cannot approve another request.
- [ ] Delete one passkey and check other accounts still work. Check that Archive warns before deleting U2F Token, cancel, then delete on a spare identity and confirm U2F keys, passkeys and the PIN are gone.
- [ ] Measure stack and heap headroom during signing over USB and NFC with 32 saved credentials.

## Infrared and Sub-GHz

- [ ] On owned appliances, record a sequence using two saved remotes. Check one transmission per selection, pause, resume, undo, cancellation, name collisions and a full card. Reboot, rename a source remote and preview steps from Saved sequences, Archive, Favourites and Ribbon. Confirm no transmission before Run. Measure timing and press Back between steps.
- [ ] Test raw and decoded steps, the size and duration limits, a truncated file and a removed card. Smart Learn should offer plausible buttons for a known decoded signal. Cancel during scanning. Try an unknown signal and a raw one. Test a proposed button explicitly and save a new remote.
- [ ] Read the Sub-GHz quick guide. Use an owned bench signal to check short OK from Find frequency opens Read at the selected frequency with hopping off. Hold OK to stay on the analyser. Return to the menu and check both manual mode pages, saved signals, missing plugins and repeated Back navigation.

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
