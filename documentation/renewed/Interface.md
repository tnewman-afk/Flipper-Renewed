# Using Flipper Renewed

![Renewed installer, tour, menu, Bluetooth devices and security prompts rendered with sample data](images/interface.png)

These screens use the firmware drawing code, fonts and icons with sample data on a computer. The [device checklist](TestPlan.md) covers physical controls, USB, Bluetooth and infrared.

## App Search

Press **OK** on the desktop and choose **App Search** next to **Apps**.
Type part of a display name and select Enter. Try **subghz** for Sub-GHz
or **sgh** to match letters in order. Back cancels a scan or returns to
your query. Press OK on a result to launch it. Hold OK to see its full name
and location, then press Back to return to the same result.

Each search reads the current app folders under `/ext/apps`, including
settings. Registered tools use their menu labels. Other apps use the name
inside the FAP, so renaming the file keeps it searchable. Missing SD files
are omitted. On F7 App Search itself and most main-menu tools require the SD card.
If the scan fails, check the card and the apps folder.

The list keeps the best 20 matches. Exact names come first, then prefixes,
substrings and letters in order. Matching ignores ASCII case, spaces,
hyphens, underscores and periods. Ribbon usage breaks ties, followed by
alphabetical order. Refine the query to narrow a long list.

## Ribbon

From the desktop, press **OK**. The strip along the top shows the menu's apps in order, up to seven at once. The selected app stays in the middle in the black tab, with its name in small print underneath. Move **Left** or **Right** to slide the strip to another app. A dotted line marks where the last app wraps around to the first. **OK** opens the app. **Down** moves from **Open** to recent files for that app. Under Settings the rows are settings pages. Press **OK** on a row to open it directly.

Ribbon becomes the default once on upgrade. Change it under **Renewed → Interface → Mainmenu → Menu Style**. The old MNTM layout is called **Dashboard**. To revisit the seven-screen tour, choose **Show Renewed Intro** in Renewed. **OK** or **Right** advances, **Left** goes back and **Back** skips.

![Update confirmation followed by the seven tour screens](images/tour.png)

Up to 40 files appear per app, most used first. Each open counts fully at first, half after four weeks and a quarter after twelve, so files used often stay near the top and the newest of equally used files comes first. The Flipper remembers the 200 files opened most recently. The list includes IR remotes and sequences, NFC, RFID, iButton, Sub-GHz, scripts and apps. The ten most used apps show their own names and icons. Further apps show their file names, because reading each app's name means opening it.

Deleting a file in Archive removes it from the list. A file deleted or moved some other way stays listed until it is chosen. The Flipper then lights red and buzzes, forgets the file and returns to **Open**.

Each line of `/ext/.recents` is plain text: the number of opens, the Unix time of the last open, then the path. Lists from earlier builds hold bare paths. They count as one old open each and convert when the next file is opened. Remove the file with the card offline to clear this history.

## BadBT devices

Open **BadBT** and choose **Scripts**, **BT Dashboard**, **BT Remote** or **Profiles & Devices**. The [dashboard](../keyboard/bluetooth-profiles.md#bt-dashboard) shows the current connection, history and a shortcut per profile. The [remote](../keyboard/bluetooth-profiles.md#bt-remote) uses the active Bluetooth profile. Press **Up** on an idle BLE script to use that connection directly. Opening a script from Archive still goes straight to its script screen.

With Bluetooth selected and the script idle, press **Down** or open **Config → Profiles & Devices**. Each profile lists its recently connected devices. **IN USE** marks the active profile and **LINKED** marks the current connection.

- Pick a device or profile and press **OK** to use that profile. When multiple hosts share the profile, the hosts and Bluetooth stack determine which one reconnects.
- Press **Right** on a device for **Rename device** or **Remove from list**. Removing a label keeps the bond.
- Press **Right** on a profile for **Rename profile**, **Export profile**, **Unpair all devices** and **Delete profile**. Renaming keeps every pairing; unpairing and deleting ask first.
- **+ New profile** and **Import profile** are at the end of the list. There can be up to 32 profiles.
- The card remembers up to 16 observations by profile and device in `/ext/badusb/.badbt.devices`. New entries get names like *Device 1*. Older pairings appear as they reconnect. Private address resolution depends on the Bluetooth stack. History may contain device addresses and personal labels.

Every Bluetooth setting of a profile shows what it does to paired devices before it is saved: see [Bluetooth profiles](../keyboard/bluetooth-profiles.md#what-each-change-does-to-paired-devices).

![Profile selection, switching, empty history and a linked device in BadBT](images/badbt_devices.png)

Existing profile data, scripts and the `bad_kb.fap` path remain in use. See [profile compatibility](../../COMPATIBILITY.md).

## Flipkey: passkeys and security key

Flipkey turns the Flipper into a FIDO2 passkey and U2F security key. It is built on [ZeroFIDO](https://github.com/MinorGlitch/zerofido) by Alex Stoyanov and keeps the shortcut, Archive entry and U2F keys of the earlier Security Key app. Keep a second way to sign in to any account you register, as you would with any single key.

1. Connect the Flipper by USB and **hold Up** on the desktop. A short press still opens quick controls. To change the shortcut use **Settings → Desktop → Keybinds Setup**. Shortcuts saved as Security Key or U2F open Flipkey. From a PIN lock, holding Up asks for the unlock PIN first. Exiting returns to the unlocked desktop.
2. Choose a security key or passkey on the site. Check the site and account on the Flipper, then press **OK** to approve or **Back** to decline. When a site has several accounts on the Flipper, pick one from the list.
3. The home screen lists saved passkeys. Use **Up** and **Down** to select one and **OK** to see its site and account or delete it. **Right** opens Settings, **Left** exits.
4. In **Settings → PIN** set a PIN for sites that ask for user verification. The browser asks for it, as with other security keys. After three wrong tries in a row, choose **Resume PIN attempts** under **Settings → PIN** to try again. Eight wrong tries in total block the PIN until Flipkey is reset.
5. **Settings → Transport** switches between USB and NFC. The menu shows **Switching to NFC...** or **Switching to USB...** while it works, ignores extra presses, then shows the new transport with a short buzz and a green light. With NFC, hold the Flipper to an iPhone when a site asks for a security key. Android NFC is not supported yet; use USB where the phone accepts USB keys.

![Flipkey prompts, account selection and PIN entry](images/security_key.png)

The app keeps the `u2f.fap` path. It supports U2F and [CTAP 2.0](https://fidoalliance.org/specs/fido-v2.0-ps-20190130/fido-client-to-authenticator-protocol-v2.0-ps-20190130.html) with ES256, ClientPIN, the `hmac-secret` and `credProtect` extensions and up to 32 saved credentials. Attestation is local to the device and off unless chosen under **Settings → Attestation**. Requests expire after 30 seconds. Flipkey is not FIDO certified and the Flipper has no secure element.

U2F registrations made with earlier firmware keep working: Flipkey uses the same `key.u2f`, `cnt.u2f` and certificate in `/ext/u2f`. Passkeys and the PIN are in `/ext/apps_data/flipkey`, with private keys sealed by this Flipper's enclave key, so a copied card cannot move them to another Flipper. Passkeys saved by the earlier Security Key app (`/ext/u2f/passkeys.u2f`) are left on the card but are not used; register those sites again. Deleting **U2F Token** in Archive erases all U2F registrations, passkeys and the PIN. Restoring an older card image can roll back credentials and counters.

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

### Signal School

Open **Sub-GHz → Signal School** for a receive-only lesson inspired by [Baris Mert's Signal School](https://github.com/barismert98/signal-school). OK alternates two simulated Princeton buttons. Use Left and Right for Reading, Explain, Compare, Pulses and Learn. Up and Down select a pulse and show its duration in microseconds. The diagram scales widths for readability.

In **Read** or **Decode RAW**, open a history item and hold Left. Short Left also works when GPS is off. Back returns to the selected entry. Compare finds the nearest earlier entry with matching protocol, type, length, frequency and preset. Fixed signals show the number of differences in up to 64 visible bits. Other formats show context only. A match does not identify a device. The last four added readings retain up to 24 timings each in RAM. These are the pulse tails seen at decode time, not necessarily a full frame. School never transmits or writes a capture.

Hardware check still needed. Compare two readings from a personal test remote, switch presets, open an older reading after five newer ones, then check GPS and Back navigation with both internal and external receivers.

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
