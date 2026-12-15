# Merge notes: Momentum + Unleashed (+ official)

Flipper Renewed is the user's Momentum Pro fork (Momentum `d3f89dfe2` plus DuckyScript 3 and BadKB
profiles) with Unleashed `dev` merged in at `ce5e7e0e3` (14 Dec 2026). Unleashed `dev` already
contained every official `dev` commit, so official firmware arrives through it.

The two firmwares share history up to Unleashed `78cbcab3` (31 May 2026); everything below is
about what each changed after that.

## The constraint behind most decisions: flash

The firmware image must end below the radio stack at `0x080D7000` (880,640 bytes). Measured:

| Build (COMPACT=1 DEBUG=0) | firmware.bin |
| --- | --- |
| Momentum Pro baseline | 838,716 B |
| Unleashed `dev` | 877,604 B (3 KB headroom) |

Unleashed keeps Sub-GHz in flash and is nearly full; Momentum runs Sub-GHz from the SD card.
Renewed carries both feature sets, so Sub-GHz stays an SD app.

## Per-area decisions

| Area | Base | Taken from the other side |
| --- | --- | --- |
| Sub-GHz app structure | Momentum: SD app (`MENUEXTERNAL`), GPS and CLI plugins | Unleashed's on-demand `.fal` feature plugins (Add Manually, Frequency Analyzer, signal and radio settings) replace Momentum's second Add Manually app, so less code sits in RAM |
| Sub-GHz history / receiver | Unleashed: heap-aware history, receive lock between threads, delete-old ring, Receiver Info view with up/down | Momentum: GPS tags, repeater, remove duplicates, autosave, 32-bit dedupe hash, repeat counts, hold OK to send, one-line protocol summaries |
| Sub-GHz protocols | Unleashed `.flag`/`get_type`/common helpers | Momentum category `.filter` field and 32-bit `get_hash_data_long` |
| Sub-GHz settings | Unleashed's runtime-indexed config (debug-only manual frequency) | Momentum's Repeater, Remove Duplicates, Autosave, saved Sound, region-aware TX checks; Unleashed's "Ext Amp & LEDs" restored in the HAL |
| Archive | Momentum (search, disk images, context menus) | OFW #4509 stability fixes, Unleashed case-only rename fix, T5577 dumps in the LF RFID tab, Phone tab for the SIM800 app, loading cover |
| File browser | Momentum (display names, folders-first option, right-select, filter APIs) | Unleashed #1212 unreadable-folder handling, OFW icon-copy crash fix |
| Desktop, lock menu | Momentum (keybinds, lock menu, locked screen) | Unleashed's Quick Settings panel not taken: Momentum's lock menu covers the same controls |
| Main menu styles | Momentum's built-in styles | Unleashed's plugin styles not taken (same styles; option to move Momentum's out of flash later) |
| Loader | Momentum (asset-pack unloading, settings-only menu) | Unleashed's loading-animation and assets-progress UX not yet ported |
| CLI commands | Momentum's plugin set | Unleashed's split-out `vibro`/`led`/`i2c`/`gpio` plugins, 4 KB command stacks |
| NFC | Unleashed (protocol scenes in plugins: -54% resident RAM) | Momentum's parsers and features through the auto-merge |
| BadUSB / BadKB | Momentum Pro (DuckyScript 3, profiles) | Unleashed `DUCKY_LANG` layouts, ja-JP layout, MOUSE command fix |
| LF RFID / iButton | Merged both | Unleashed T5577 rewrite and dumps, TM01x writes; Momentum InstaFob, favourites timeout |
| JS | Momentum | Unleashed `usbdisk` safeguards; image is formatted (Momentum behaviour) |
| RPC protobuf | Vendored merge of both forks | Momentum: screen colours, ASCII events. Unleashed: GPS, network proxy, ranged reads |
| File names | Momentum's sortable ISO timestamps | - |
| API version | 88.38 | Above official 1.5.1 (88.2) and Unleashed (88.37) |

## Bugs fixed while merging

- Archive: reads past the end of the file list (`archive_get_file_at`, `archive_get_current_file`),
  NULL dereferences on an empty or loading list, settings-shortcut arguments read past a string's
  end, favourites wiped when a rewrite could not be written, icon buffer leak, recursive delete
  chosen from an uninitialised `FileInfo`.
- File browser: `memcpy` into a NULL icon pointer when copying an item.
- Sub-GHz: repeater "Normal"/"Long"/"Short" timings were mixed up (enum values tested as bit
  flags); GPS fix timeout misfired across minute boundaries; "remove duplicates" compared against
  the wrong record after its first delete; repeater timer shared with the favourites timeout (could
  `furi_check` or call the wrong callback); GPS started for send-only launches; history read
  without the receive lock from the GPS screen and the repeater path.
- Unleashed fixes that arrive with the merge and match open Momentum reports: RAW `.sub` files
  truncated after sending (#564), EMV `.nfc` loader overflow (#553), endless RAW TX from the mobile
  app (#593).

## Things to revisit

- Level-up animations from SD (Unleashed #1263, -12.6 KB flash) if flash gets tight; Momentum asset
  packs override this animation, so it needs a loader that honours packs.
- Momentum's menu styles as SD plugins (as Unleashed did) for more flash.
- Unleashed's loader UX (loading animation while a `.fap` is read, assets unpack progress).
- Momentum #598 (MIFARE Classic write bus fault) and #592 (emulating a moved file from the mobile
  app) need a device or the reporter's files to reproduce.
