# Physical-device acceptance checklist

The development environment has no connected Flipper Zero. These checks are **not yet performed**. Complete them before treating this development build as a daily-use firmware.

## Installation

* Back up `/badusb` and `/apps_data/bad_kb` from the SD card.
* Install the full Flipper Renewed updater package with qFlipper, or copy the extracted update folder to `SD/update` and run Update on the Flipper.
* Confirm Bad KB opens, Config renders, extra apps remain available, and ordinary Flipper mobile-app Bluetooth still works.

## Bluetooth profiles

1. With existing upstream settings and host bonds, select Profile 1. Check name/MAC and automatic reconnection without re-pairing.
2. Pair a different computer or phone with Profile 2. Set its own name and MAC; verify the first host cannot reconnect using Profile 1's bonds while Profile 2 is active.
3. Switch 1 → 2 → 1 several times while idle. Confirm only the selected identity advertises, both sets of saved settings remain, and the intended host reconnects.
4. Close BadKB, reboot, reopen. Confirm the selected profile, name, MAC and pairings persist.
5. Repeat with Profiles 3–5 and check that all default MACs differ.
6. With two hosts remembered by one slot, test reconnection in isolation and observe host auto-connect competition. Bond capacity remains the radio stack's limit.
7. Remove pairing from Profile 2. Confirm Profile 1 still reconnects and normal Flipper mobile-app bonds remain. Forget/re-pair Profile 2 on its host.
8. Turn Persist Pairing OFF and pair a fresh host. Confirm the resulting connection is not remembered after restart.
9. Restore BLE defaults in Profile 3. Verify it receives that slot's distinct derived identity.
10. On backed-up test data, remove or corrupt only Profile 4's bond file. Confirm it starts without another profile's bonds and can pair again.
11. Exit BadKB and confirm serial/mobile-app Bluetooth is restored. Repeat with Bluetooth globally disabled/enabled as appropriate.
12. On backed-up test data, use Settings → Bluetooth → Unpair All Devices. Verify all saved profiles require fresh pairing, names/MACs remain saved, and normal Bluetooth can pair and persist new bonds afterwards.

## Profile management

Done on 16 December 2026, on a Flipper and iPhone:


Not yet performed:

1. Rename a paired profile. Confirm its host reconnects without pairing.
2. Change a paired profile's Bluetooth name. Confirm the host reconnects without pairing, and note whether it shows the new name.
3. Switch Pairing Mode from YesNo to PIN Y/N on a profile paired without a PIN; record whether the host asks to pair again.
4. Change a paired profile's MAC (confirm screen says Unpair). Confirm the host no longer reconnects until it forgets the Flipper and pairs again.
5. Check the sixth test profile. Reboot; confirm it keeps its pairing.
6. Delete a non-active profile; confirm its key file is gone and every other profile still reconnects.
7. Export a paired profile, import it on a second Flipper (first one off), and confirm the host connects to the second Flipper without pairing. Import the same file again and confirm it is refused as a duplicate MAC.
8. Settings → Bluetooth → Unpair All Devices with six test profiles: every `.bt_hid*.keys` file is removed and the profile list stays.

## Scripts

* Run representative existing unmarked scripts: literal `$` and `#` strings, keyboard layout changes, `REPEAT`, held keys, USB/BLE IDs, media/mouse commands and delayed strings.
* Run `Pro_Ducky3/variables-loops.txt` and `Pro_Ducky3/functions.txt` into a blank text editor on USB, then BLE. Check exact text.
* Pause/resume a loop and a function containing a delay; stop during jittered text and a long delay. Confirm no stuck keys.
* On USB, test lock-key waits and save/restore against a host that sends HID LED reports; stop a wait before changing its lock key.
* On BLE, confirm a lock-key wait reports the documented unsupported-feature error.
* Open invalid scripts: mismatched END_IF, overlong line, unknown internal variable and unsupported ATTACKMODE. Confirm useful errors and safe exit without a crash.
* Start a script a second time and verify variable/delay state resets; test STOP_PAYLOAD and RESTART_PAYLOAD separately.
* Check a maximum-size new-mode script can open with available RAM and that low-memory failure shows a script error.

## Prank library

* From a Flipper over USB, then Bluetooth, run `Pranks/Android/Volume_Max.txt` and `Pranks/Android/Rickroll.txt` on an Android phone, and `Pranks/Windows/Rickroll.txt` and `Pranks/Windows/Ghost_Notepad.txt` on a Windows PC. Check that media keys and typed text arrive. These were only replayed through adb and SendInput, never from the Flipper itself.
* Run `Pranks/Windows/High_Contrast.txt` from the Flipper. Windows ignores injected keys for this shortcut, so it has never been verified; run it again to switch back.
* Run the `Pranks/iOS` scripts on an iPhone and an iPad, starting with `Volume_Max`, `Go_Home` and `Rickroll`. None has run on an Apple device.
* Run `Pranks/iOS/Play_Max_Volume.txt` on a recent iPhone with music paused. Playback keys sent with no hold time were reported to do nothing there, while the Media remote worked. `MEDIA` now holds them for 100 ms; this is **unverified**. Repeat with `DJ_Skip` and `Silence`.

## BadBT remote (unverified on hardware)

1. Check free heap on launch and after repeatedly entering and leaving Remote, including from a large idle DuckyScript 3 file. Check that the standalone remotes still open.
2. With two profiles paired to different hosts, select each via **Right** then **BT Remote**. Confirm the displayed link, test media and keyboard input, then verify both bonds survive a restart. Check the PIN prompt on a fresh pairing.
3. On an idle BLE script press **Up**. Verify the host stays connected while entering and exiting Remote, held keys release, and no script starts. Repeat with a disconnect and reconnect. Check that Up has no effect during execution, pause or pending run.
4. Open Remote from home with scripts set to USB. Exit and confirm USB remains selected for scripts. Check cancellation of the script browser and direct script opening from Archive.
5. Open BT Dashboard from home and from the remote list. Check live link updates during disconnect and reconnect. Browse history without changing the current host. Set different shortcuts for two profiles, exit, reopen and verify each shortcut. Repeat with an older profile list and check that both pairings survive.

6. Edit Study on one profile, leave the other unchanged, restart and compare both. Confirm Cancel and Off. Try all three layouts, including the Pads shortcut. Disconnect while holding a key, then reconnect and check for stuck keys.

Record device model, radio-stack type, host OS, build commit, result and any failure in a separate test log. Do not mark these checks passed from compiler or host-unit-test results alone.
