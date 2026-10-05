# BadKB Bluetooth profiles

## What a profile remembers

There are five slots, selected with **Config → Connection → BLE → BLE Profile**. Each slot has its own advertised device name, Bluetooth MAC address, Persist Pairing option, pairing security method, Bluetooth root security keys and host bond database. The last selected slot survives closing BadKB and restarting the device.

A profile is an identity and bond collection, not an additional radio. Only one is active at a time. A slot can remember hosts up to the existing STM32 radio-stack bonding capacity; this change does not raise that capacity or add simultaneous connections.

## First setup

1. Choose a script in Bad KB. Open Config with the left button while the script is idle.
2. Set Connection to BLE and select Profile 1.
3. Set Device Name to a meaningful name, for example `Thomas Desktop`.
4. Leave its default MAC or enter your specified address. Keep addresses distinct across profiles so the host can distinguish the identities.
5. Keep Persist Pairing ON to reconnect without pairing again. Select a pairing method supported by your host.
6. Return to the work screen. Pair this keyboard in the host's Bluetooth settings and complete any requested confirmation or PIN entry.
7. Repeat for Profile 2, for example with `Thomas Laptop` and a different host.

Config changes are saved when leaving Config and when closing BadKB. Use Back to leave settings before powering off. Storage requires an SD card.

## Switching

While idle, open Config, select the other BLE Profile and return to the work screen. BadKB closes the previous HID worker before showing Config; returning starts a new BLE identity with that profile's bond file. The old connection ends, and the selected profile reconnects or advertises. Profiles retain their own settings and pairings when you switch away.

Profile selection replaces a script's temporary BLE identity override with the selected saved identity. Opening a different script can apply its own first-line `BLE_ID`/`BT_ID` override again. Such script directives do not automatically modify the stored profile. A host may require fresh pairing if a script uses a different MAC.

## Migration and storage

Existing upstream settings and pairings become Profile 1. Its original bond-file path is reused, so no key-file copying is required. Profiles 2–5 initially get distinct derived MACs and names (`BadKB P2 …` etc.). Resetting BLE defaults also derives defaults for the selected slot.

| Data | SD location |
| --- | --- |
| Profile settings and selected slot | `/badusb/.badkb.profiles` |
| Existing/global settings | `/badusb/.badkb.settings` |
| Profile 1 bonds, original upstream path | `/apps_data/bad_kb/.bt_hid.keys` |
| Profile 2 bonds | `/apps_data/bad_kb/.bt_hid.2.keys` |
| Profile 3 bonds | `/apps_data/bad_kb/.bt_hid.3.keys` |
| Profile 4 bonds | `/apps_data/bad_kb/.bt_hid.4.keys` |
| Profile 5 bonds | `/apps_data/bad_kb/.bt_hid.5.keys` |

The legacy settings file keeps Profile 1's BLE settings for rollback compatibility. USB settings and keyboard layout remain global. Normal Flipper mobile-app pairing uses its existing separate serial-profile key file.

The profile settings are written to a complete `.tmp` file before replacing the previous file. SD replacement is not a power-loss transaction. Keep backups of both folders before installing or experimenting with firmware.

## Removing pairings

Select the slot, choose **Remove BLE Pairing**, and confirm **Unpair This Profile?**. It clears all hosts bonded to that slot and regenerates its root keys. It preserves the slot's name and MAC, other slots' pairings, and normal Flipper mobile-app bonds. To reconnect the affected host, forget the keyboard on the host and pair again.

Turning Persist Pairing OFF prevents new persistent bonding; it does not erase already stored bonds. Use Remove BLE Pairing to clear them.

The system-wide **Settings → Bluetooth → Unpair All Devices** removes bonds from all five BadKB profiles as well as the normal serial identity and the existing app stores. Profile names, MACs and settings remain saved.

Changing a paired identity's MAC is not a way to retain a host's old connection: the host sees a new identity and may need pairing again. Randomise MAC only when you intend that change.

## Troubleshooting

* **It reconnects to an unexpected host:** inspect the selected slot, its MAC and stored bonds. More than one remembered host may compete to reconnect. Forget unwanted host bonds or dedicate a slot to each host.
* **Name appears unchanged on the host:** the host may cache the advertised name for a MAC. Refresh its Bluetooth list; if necessary forget and pair the relevant profile again.
* **Settings disappear after reboot:** check the SD card is mounted and writable, leave Config before powering off, and inspect `.badkb.profiles`.
* **Pairing stopped after a MAC change:** forget the old identity on the host, then pair using the current slot.
* **New/missing/corrupt bond file:** the firmware clears previous SRAM bonds and creates fresh root keys. It will not reuse another profile's in-memory bonds. Re-pair this slot.
* **Only a FAP was installed:** install the full Momentum Pro firmware package; the bond-store and queue fixes are in the Bluetooth service.

Physical pairing/reconnect behaviour is pending the acceptance checks in `hardware-checks.md`. Host bond-store tests and firmware compilation do not substitute for radio testing.
