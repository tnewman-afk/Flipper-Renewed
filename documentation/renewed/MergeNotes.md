# Merge decisions

The local Momentum Pro base `9991e327d` includes Momentum `d3f89dfe2`. Merge `c2604f8e2` added Unleashed `ce5e7e0e3`, which already contained official `c13277cad`. These are specific revisions. See the [review](Review.md) for later upstream changes and compatibility gaps.

## Flash budget

The main image shares internal flash with the wireless stack. The pinned STM32WB light BLE 1.20.0 image starts at `0x080D7000`. This leaves 880,640 bytes from `0x08000000`. The main image in the inherited Renewed updater `7bef80250` was 878,540 bytes. The linker’s free-flash line also counts space reserved for the radio.

The table records the integration choices at the merge. Its descriptions are historical and still need hardware regression testing.

## Per-area decisions

| Area | Base | Taken from the other side |
| --- | --- | --- |
| Sub-GHz app structure | Momentum: SD app (`MENUEXTERNAL`), GPS and CLI plugins | Unleashed's on-demand `.fal` feature plugins (Add Manually, Frequency Analyzer, signal and radio settings) replace Momentum's second Add Manually app, so less code sits in RAM |
| Sub-GHz history / receiver | Unleashed: heap-aware history, receive lock between threads, delete-old ring, Receiver Info view with up/down | Momentum: GPS tags, repeater, remove duplicates, autosave, 32-bit dedupe hash, repeat counts, hold OK to send, one-line protocol summaries |
| Sub-GHz protocols | Unleashed `.flag`/`get_type`/common helpers | Momentum category `.filter` field and 32-bit `get_hash_data_long` |
| Sub-GHz settings | Unleashed's runtime-indexed config (debug-only manual frequency) | Momentum's Repeater, Remove Duplicates, Autosave, saved Sound, region-aware TX checks; Unleashed's "Ext Amp & LEDs" restored in the HAL |
| Archive | Momentum (search, disk images, context menus) | OFW #4509 stability fixes, Unleashed case-only rename fix, T5577 dumps in the LF RFID tab, Phone tab for the SIM800 app, loading cover |
| File browser | Momentum (display names, folders-first option, right-select, filter APIs) | Unleashed #1212 unreadable-folder handling, OFW icon-copy crash fix |
| Desktop, lock menu | Momentum (keybinds, lock menu, locked screen) | The separate Unleashed Quick Settings panel was omitted. Check individual actions for parity. |
| Main menu styles | Momentum's built-in styles | Unleashed's alternate plugin implementation was omitted. |
| Loader | Momentum (asset-pack unloading, settings-only menu) | Renewed now uses the merged asset progress callback and shared loading view. |
| CLI commands | Momentum's plugin set | Unleashed's split-out `vibro`/`led`/`i2c`/`gpio` plugins, 4 KB command stacks |
| NFC | Unleashed loads protocol scenes from plugins. RAM use still needs measuring on Renewed. | Momentum's parsers and features through the auto-merge |
| BadUSB / BadKB | Momentum Pro (DuckyScript 3, profiles) | Unleashed `DUCKY_LANG` layouts, ja-JP layout, MOUSE command fix |
| LF RFID / iButton | Merged both | Unleashed T5577 rewrite and dumps, TM01x writes; Momentum InstaFob, favourites timeout |
| JS | Momentum | Unleashed `usbdisk` safeguards; image is formatted (Momentum behaviour) |
| RPC protobuf | Vendored merge of both forks | Momentum: screen colours, ASCII events. Unleashed: GPS, network proxy, ranged reads |
| File names | Momentum's sortable ISO timestamps | - |
| API version | 88.38 | Check individual imports and structure layouts. The Unleashed settings structures differ. |

## Fixes recorded by the original merge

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

## Follow-up

- The full level-up sequence now ships on SD. A valid asset-pack override takes priority. Two embedded frames provide the fallback.
- The app loader now shows extraction progress and checks stack space. Further movement of menu styles to SD would need measurements of first-open latency and memory.
- The original merge flagged Momentum issues [598](https://github.com/Next-Flip/Momentum-Firmware/issues/598) and [592](https://github.com/Next-Flip/Momentum-Firmware/issues/592) for reproduction with a device or the original reporter's files. They remain unverified.
