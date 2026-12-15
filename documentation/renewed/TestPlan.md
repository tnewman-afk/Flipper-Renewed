# Hardware test plan

Everything below has been compiled, and the host tests pass (DuckyScript 3, the adapter boundary and the Bluetooth bond store, run under MSVC without sanitisers). **None of it has run on a Flipper yet.** Work through this list on a device before calling a build stable.

## Merge
- [ ] Boots; the About screen shows `rnwd-dev`, API 88.38 and "Flipper Renewed".
- [ ] Sub-GHz: Read with history full and with Delete Old on; Remove Duplicates; Repeater (Normal/Long/Short); GPS tags; Autosave; Receiver Info then Send/Save; Add Manually, Frequency Analyzer and the settings plugins.
- [ ] Archive: empty folders, folders with more than 220 files, delete/rename (including case-only renames), favourites, T5577 and Phone tabs.
- [ ] NFC: read and emulate MIFARE Classic, Ultralight, DESFire and an ISO15693 tag; MIFARE Plus / Ultralight AES (the AES tables now live in flash).
- [ ] Bad KB: all five Bluetooth profiles pair and reconnect; DuckyScript 3 examples; `DUCKY_LANG` layouts.
- [ ] Apps built for official 1.5.x and for Unleashed load without API warnings.

## Battery
- [ ] Idle current with Debug ON and SWD in Sleep OFF matches Debug OFF (measure on USB-C with a meter, or read Battery Doctor after a night).
- [ ] SWD in Sleep ON keeps a debugger attached through sleep; `sysctl debug 1` turns both on.
- [ ] Battery Doctor: "On USB" while plugged in, "Measuring" for the first 2 h, then a plausible mA figure; every Fix works.

## ESP Backup & Restore (Wi-Fi Devboard, then an ESP32 WROOM board)
- [ ] Detect shows the chip, flash size and MAC.
- [ ] Backup completes and verifies; a cancelled backup leaves no file.
- [ ] Flash Marauder with ESP Flasher, then restore the backup: the original firmware runs again.

## Rebrand
- [ ] Main menu shows *Renewed* with the new R icon; a `.mainmenu_apps.txt` saved by Momentum still lists it.
- [ ] Lock menu shortcut and a keybind set to "Momentum" open the Renewed app.
