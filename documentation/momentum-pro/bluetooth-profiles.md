# BadBT Bluetooth profiles

## What a profile is

A profile is one Bluetooth keyboard identity. It has:

* **A name on the Flipper** (its label), shown in BadBT's lists.
* **A Bluetooth name**, which phones and computers see.
* **A MAC address**, which is how phones and computers recognise it.
* **Persist Pairing** and **Pairing Mode** settings.
* **Its own pairing keys**: the root security keys and every device it has paired with.

Only one profile is in use at a time. A profile can remember hosts up to the STM32 radio stack's bonding capacity. You can have up to 32 profiles.

## Managing profiles

Open BadBT, choose a script, press **Left** for Config, set Connection to BLE and pick **Profiles & Devices** (or press **Down** on the script screen). The list shows every profile (P1, P2, … with the one in use filled in) and the devices each has connected to.

* **OK** on a profile or device: use that profile.
* **Right** on a profile: Use, **Rename profile**, **Export profile**, **Unpair all devices**, **Delete profile**.
* **Right** on a device: Use its profile, Rename device, Remove from list.
* **+ New profile** at the bottom: name it, and it gets a fresh MAC address and no pairings.
* **Import profile**: add a profile exported from this or another Flipper.

In Config, **Profile** switches between profiles, and the Bluetooth settings below it edit the profile in use.

## What each change does to paired devices

Nothing is saved until you confirm. Every change first shows a screen saying what happens to the devices paired with that profile:

| Change | Paired devices |
| --- | --- |
| Rename profile | Stay paired. Only the name on the Flipper changes. |
| Bluetooth Name | Stay paired. Some phones keep showing the old name until they reconnect. |
| Persist Pairing ON/OFF | Stay paired. While it is OFF, new devices that pair are not remembered. |
| Pairing Mode | Stay paired. Switching from YesNo (no PIN) to a PIN mode asks for a stronger link, so devices that paired without a PIN may ask to pair again. |
| MAC Address, Randomize MAC Address | **Unpaired.** A new MAC is a new device to every host: each must forget the Flipper and pair again. The button says **Unpair**. |
| Restore BLE Defaults | Unpaired if the MAC changes (it returns to the derived default); otherwise as for the name. |
| Unpair all devices / Remove BLE Pairing | **Unpaired**, on purpose. Name, MAC and settings stay. |
| Delete profile | Its pairing keys are erased; its devices must forget the Flipper. The last profile cannot be deleted. |
| Switching profiles, creating or deleting other profiles | No effect on any profile's pairings. |

Why: a host stores its bond under the Flipper's MAC address, and the Flipper keeps each profile's keys in a file named by the profile's fixed id. Names and labels are not part of a bond. The pairing-mode row follows from the Bluetooth security request the Flipper sends; how each host reacts to it has not been checked on hardware (see [hardware checks](hardware-checks.md)).

## Moving a profile to another Flipper

**Export profile** writes one file to `apps_data/bad_kb/profiles/<label>.badbt`. It holds everything the profile needs: the label, Bluetooth name, MAC, Persist Pairing, Pairing Mode, the whole pairing-key file and the names of its devices.

1. Copy the file (qFlipper, the mobile app or the SD card) into `apps_data/bad_kb/profiles/` on the other Flipper.
2. There, open **Profiles & Devices → Import profile** and pick it.

The imported profile connects to the same phones and computers without pairing again. Both Flippers then have the same identity: keep only one of them on at a time, or a host may connect to either.

**Keep export files private.** Anyone with one can connect to the profile's paired hosts as a keyboard.

Import refuses a file whose MAC is already used by a profile on this Flipper; delete that profile first to replace it. Export files are text (Flipper Format): `Filetype: Flipper Renewed BadBT Profile`, `Version: 1`, then `Label`, `Name`, `MAC`, `Bonding`, `Pairing`, `Keys size`, the key file as `Keys` hex lines of 32 bytes, and `Devices` followed by each device's `Address`, `Device` (name), `First seen`, `Last seen` and `Connections`.

## Storage and upgrading

| Data | SD location |
| --- | --- |
| Profile list, profile in use | `/badusb/.badbt.profiles` |
| Pairing keys of the profile with Id 0 | `/apps_data/bad_kb/.bt_hid.keys` |
| Pairing keys of the profile with Id N | `/apps_data/bad_kb/.bt_hid.<N+1>.keys` |
| Devices each profile has connected to | `/badusb/.badbt.devices` |
| Exports | `/apps_data/bad_kb/profiles/*.badbt` |
| Global settings (layout, USB) and a copy of the Id 0 profile's BLE settings | `/badusb/.badkb.settings` |

A profile's Id never changes, so renaming, reordering, creating or deleting profiles never moves anyone's keys. A new profile takes the lowest free Id and starts with its key file removed.

**Upgrading from five fixed slots.** The first time this firmware opens BadBT, it reads `/badusb/.badkb.profiles` (the five-slot file) and the BadUSB settings exactly as earlier firmware did, and makes profiles with Ids 0–4. They keep their names, MACs, settings and key files (`.bt_hid.keys`, `.bt_hid.2.keys` … `.bt_hid.5.keys`), so nothing has to pair again. Each profile's derived default name and MAC are written out explicitly. The five-slot file is left untouched, as a fallback for older firmware.

This migration was checked on a real Flipper with five profiles: names, MACs and settings came across unchanged, every key file stayed byte-for-byte identical, and the iPhone paired with the profile in use reconnected and ran a script without pairing again.

The profile list is written to a complete `.tmp` file and then renamed over the old one. If the list cannot be read, it is copied to `.badbt.profiles.damaged` before anything is saved over it. SD replacement is not a power-loss transaction: keep backups of `/badusb` and `/apps_data/bad_kb`.

## Unpair everything

**Settings → Bluetooth → Unpair All Devices** removes the normal Flipper pairing, the other apps' stores, and every BadBT profile's key file, however many profiles there are. Profile names, MACs and settings stay.

## Scripts with their own identity

A script's first-line `BLE_ID`/`BT_ID` sets a temporary name and MAC for that script only; it never changes a saved profile. Choosing a profile replaces the temporary identity. A host may need fresh pairing if a script uses a different MAC.

## Troubleshooting

* **It reconnects to an unexpected host:** check which profile is in use. More than one remembered host may compete to reconnect; dedicate a profile to each host.
* **Name appears unchanged on the host:** hosts cache the name for a MAC. Refresh the host's Bluetooth list, or forget and pair again.
* **Pairing stopped after a MAC change:** expected. Forget the old entry on the host, then pair again.
* **Imported profile does not connect:** make sure the exporting Flipper is off, and that the import file came from firmware with the same radio stack.
* **Missing or corrupt key file:** the profile starts with fresh root keys and no pairings. Pair again.
* **Only a FAP was installed:** install the full firmware package; the bond-store fixes and Unpair All are in the firmware.
