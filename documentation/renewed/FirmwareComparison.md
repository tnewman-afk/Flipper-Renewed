# Firmware comparison

See which everyday shortcuts come with each firmware and which versions the [feature table](https://flipper-renewed.vercel.app/#compare) covers.

## Finding a file

All four builds can browse files and save favourites. Momentum and Renewed also let you search by filename in Archive. Renewed’s [Ribbon](https://flipper-renewed.vercel.app/docs/ribbon) ranks files automatically under each app. If you often use the same TV remote, press Down under Infrared to find it without typing its name or opening a folder.

## Desktop shortcuts

All four include a USB security key for U2F. Renewed gives it a default shortcut. **Hold Up** on the desktop to open it. A short press opens quick controls. Existing custom keybinds take priority. You can change the assignment under **Settings → Desktop → Keybinds Setup**.

## Appearance and power

Momentum and Renewed can change icons and fonts together using asset packs. All four include deep sleep. Renewed also pauses passive desktop animations when the backlight goes out and shows average drain in [Battery Doctor](https://flipper-renewed.vercel.app/docs/battery).

## Infrared

All four include infrared remote libraries. Renewed adds **Smart Learn**. Point your remote at the Flipper and press one button to search the built-in library and your saved remotes for matching controls. Save a series of presses as an [IR routine](https://flipper-renewed.vercel.app/docs/infrared).

## Memory and stability

Unleashed and Renewed load the frequency analyser as a separate plugin when needed. That row describes how it loads. The analyser itself is available on all four. Renewed also checks whether a large enough block of memory is free before starting an external app.

If there is enough free memory in total but no single block large enough for the app, Renewed stops the launch and shows an error. That protects against crashes caused by a failed stack allocation. [How Renewed manages memory](https://flipper-renewed.vercel.app/docs/performance).

## Which versions are compared?

These source snapshots match the revisions integrated into the F7 development build. Later releases, custom key assignments and extra apps can change the results.

- [Official firmware](https://github.com/flipperdevices/flipperzero-firmware/tree/c13277cade70f1268ff8b479109ab884a80c8a9d) `c13277cad`
- [Unleashed](https://github.com/DarkFlippers/unleashed-firmware/tree/ce5e7e0e36d5113a56d0c9ee10f7033b3b64e350) `ce5e7e0e3`
- [Momentum](https://github.com/Next-Flip/Momentum-Firmware/tree/d3f89dfe2ef6b01839201598e9be1590cba80322) `d3f89dfe2`
- [Flipper Renewed](https://github.com/tnewman-afk/Flipper-Renewed) · F7 development build, API 88.40
