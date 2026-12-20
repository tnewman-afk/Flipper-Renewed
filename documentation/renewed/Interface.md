# Using Flipper Renewed

![Renewed installer, tour, menu, Bluetooth devices and security prompts rendered with sample data](images/interface.png)

These screens use the firmware drawing code, fonts and icons with sample data on a computer. The [device checklist](TestPlan.md) covers physical controls, USB, Bluetooth and infrared.

## Ribbon

From the desktop, press **OK**. The strip along the top shows the menu's apps in order, up to seven at once. The selected app stays in the middle in the black tab, with its name in small print underneath. Move **Left** or **Right** to slide the strip to another app. A dotted line marks where the last app wraps around to the first. **OK** opens the app. **Down** moves from **Open** to recent files for that app. Under Settings the rows are settings pages. Press **OK** on a row to open it directly.

Ribbon becomes the default once on upgrade. Change it under **Renewed → Interface → Mainmenu → Menu Style**. The old MNTM layout is called **Dashboard**. To revisit the seven-screen tour, choose **Show Renewed Intro** in Renewed. **OK** or **Right** advances, **Left** goes back and **Back** skips.

![Update confirmation followed by the seven tour screens](images/tour.png)

Up to 40 files appear per app, most used first. Each open counts fully at first, half after four weeks and a quarter after twelve, so files used often stay near the top and the newest of equally used files comes first. The Flipper remembers the 200 files opened most recently. The list includes IR remotes and sequences, NFC, RFID, iButton, Sub-GHz, scripts and apps. The ten most used apps show their own names and icons. Further apps show their file names, because reading each app's name means opening it.

Deleting a file in Archive removes it from the list. A file deleted or moved some other way stays listed until it is chosen. The Flipper then lights red and buzzes, forgets the file and returns to **Open**.

Each line of `/ext/.recents` is plain text: the number of opens, the Unix time of the last open, then the path. Lists from earlier builds hold bare paths. They count as one old open each and convert when the next file is opened. Remove the file with the card offline to clear this history.

## BadBT devices

With Bluetooth selected and the script idle, press **Down** or open **Config → Profiles & Devices**. Each profile lists its recently connected devices. **IN USE** marks the active profile and **LINKED** marks the current connection. While disconnected in BLE mode, press **Up** (or enable **Config → Swift Pair (Win)**) to broadcast a Microsoft Swift Pair pairing notification to nearby Windows 10/11 PCs.

- Pick a device or profile and press **OK** to use that profile. When multiple hosts share the profile, the hosts and Bluetooth stack determine which one reconnects.
- Press **Right** on a device for **Rename device** or **Remove from list**. Removing a label keeps the bond.
- Press **Right** on a profile for **Rename profile**, **Export profile**, **Unpair all devices** and **Delete profile**. Renaming keeps every pairing; unpairing and deleting ask first.
- **+ New profile** and **Import profile** are at the end of the list. There can be up to 32 profiles.
- The card remembers up to 16 observations by profile and device in `/ext/badusb/.badbt.devices`. New entries get names like *Device 1*. Older pairings appear as they reconnect. Private address resolution depends on the Bluetooth stack. History may contain device addresses and personal labels.

Every Bluetooth setting of a profile shows what it does to paired devices before it is saved: see [Bluetooth profiles](../keyboard/bluetooth-profiles.md#what-each-change-does-to-paired-devices).

![Profile selection, switching, empty history and a linked device in BadBT](images/badbt_devices.png)

Existing profile data, scripts and the `bad_kb.fap` path remain in use. See [profile compatibility](../../COMPATIBILITY.md).

## Security Key over USB

**Experimental. Use a disposable test account with an independent way to sign in.** Physical USB, browser interoperability and recovery still need testing. This implementation has no independent security audit or FIDO certification.

1. Set a desktop PIN first for sites that request user verification. Connect the Flipper by USB and **hold Up** on the desktop. A short press still opens quick controls. To change the shortcut use **Settings → Desktop → Keybinds Setup**. Existing custom assignments take precedence.
2. From a PIN lock, holding Up asks for the normal unlock PIN before launching the assigned Security Key. Exiting returns to the unlocked desktop. A keypad-only lock keeps its usual unlock sequence.
3. Choose a USB security key on the test site. Read the site and account on the Flipper. **OK** approves or opens account selection. **Back** declines. When asked, use the arrows to enter the Flipper PIN on the device. After three failed attempts, lock with PIN and unlock normally before retrying. These attempts have a separate count from the desktop wipe setting.
4. While idle, press **Down** to inspect saved passkeys. Select one and confirm deletion with **Right**. Keep a recovery method before deleting any key. Deleting **U2F Token** from Archive removes the shared identity for **all** U2F registrations and passkeys.

![Security Key prompts, account selection and PIN entry](images/security_key.png)

The app keeps its `u2f.fap` path and accepts old U2F shortcuts. It supports U2F and a subset of [CTAP 2.0](https://fidoalliance.org/specs/fido-v2.0-ps-20190130/fido-client-to-authenticator-protocol-v2.0-ps-20190130.html) with ES256, self-attestation and up to 24 discoverable passkeys. Requests expire after 30 seconds. Account selection and verification happen locally. USB client PIN and host-initiated reset are disabled. Services that require those features or a different algorithm may fail.

Keep the Flipper and its SD card together. Device-bound encryption and an integrity check protect the passkey records in `/ext/u2f/passkeys.u2f`. The app shares `key.u2f` and `cnt.u2f` with legacy U2F. A copied card alone cannot move these keys to another Flipper. Treat firmware, installed apps, the card and backups as trusted. Restoring an older card image can roll back credentials and counters.

## Infrared

### Remote library

The update ending in `-ir` comes with over 2,000 ready-made remotes in `/ext/infrared/repo`, sorted into 48 device types (TVs, ACs, projectors, soundbars, fans, LED lighting and more) and then by brand. Open **Infrared → Saved Remotes → repo**, pick the type and brand, and try the buttons. A brand often has several files for different models: if one does nothing, try the next.

These files belong to the firmware. Each update replaces them, and installing the update without the library removes them. Save a remote you have changed or learned somewhere else in `/ext/infrared`, not inside `repo`.

### Record a sequence

1. Choose **Infrared → Sequences → Create sequence**, then choose a saved `.ir` remote.
2. Aim at your appliance. Each button you select with **OK** sends once and adds a step. The recorder remembers the time between presses.
3. Press **Back** or choose **Stop / Options** to pause. You can undo the last step, change remotes or continue recording. Choose **Stop and save**, name the sequence and save it.
4. Open **Saved sequences** or choose a `.irs` file from Archive, Favourites or Ribbon. **Right** shows the steps. **OK** runs the sequence. **Back** stops playback between steps. Opening a file only shows a preview.

Files in `/ext/infrared` include the actual signals so renaming a remote later leaves the sequence usable. The first step starts immediately. Later delays range from 0.1 to 10 seconds. Playback checks time every 100 ms. Each file holds up to 32 steps and 2,048 raw timing values combined. A raw step can last up to two seconds.

### Smart Learn

Choose **Infrared → Smart Learn** and press one button on an existing remote. The Flipper looks for the same decoded protocol, address and command in saved remotes and its bundled infrared library. It checks the top level of `/ext/infrared` and `/ext/infrared/assets`. **Back** cancels the search.

The largest matching group supplies up to 24 suggested buttons. A match is a suggestion since appliances can share codes. Select a button to test it on your appliance, then choose **Save remote** to create a new `.ir` file. For raw signals or missing matches, use **Learn New Remote**.

## Sub-GHz

Start with **Read signals**, **Saved signals** or **Find frequency**. On a selected frequency, **OK** saves the frequency and opens Read with hopping off. **Hold OK** saves it and stays on the analyser. **Add manually** groups Standard and Advanced. **Quick guide** explains the choices on the device.

## How the menu was chosen

![Two rows of five early menu studies at 128 by 64 pixels](images/concepts.png)

The top row shows Shelf, Ribbon, Columns, Home and Deck. The bottom row shows Dial, Tabs, Index, Spotlight and Tiles. Each design was judged against three tasks on a 128 × 64 display with a directional pad. Could a new user identify the selected app, predict the next move and reopen a file with a readable name?

| Decision | Why |
| --- | --- |
| Eliminate Home, Dial and Tiles | Tight labels and ambiguous movement made the next selection hard to predict. |
| Eliminate Deck, Tabs, Index and Shelf | Each still required opening the app and navigating to a file. |
| Eliminate Spotlight and Columns | Spotlight showed a count without a file action. Columns left about 60 pixels for the file name. |
| Refine Ribbon | A strip, a named selection and a title bar were compared. The named selection kept neighbouring icons visible and left four full-width action rows. |
| Teach the controls | Empty rows explain the two directions before any history exists. The first-run tour demonstrates the same controls. |
| Show more of the order | Showing two neighbours made it difficult to see the order of apps. The strip now shows seven apps around the selected one. A small caption replaces the bold name, and rows of 10 pixels keep four of them on screen. |

![Three Ribbon versions with the same infrared file selected](images/ribbon_variants.png)

Here the same **Soundbar** file is selected in all three versions. The left version spends a second line on the app title. The right version hides the neighbouring apps. The middle version fits the extra file and keeps both neighbours visible. The main menu used it first. It now combines the strip on the left with the four rows of the middle version.

These decisions came from rendered layouts and simulated button presses. Physical usability testing remains open. To reproduce the screen sheets after a firmware build, run the following commands from the repository root.

```sh
python tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes --out build/gui_host --columns 3 --scale 3
python tests/renewed/gui/render.py --scenes tests/renewed/gui/scenes/security_key.c --out build/gui_key --columns 2 --scale 3
```
