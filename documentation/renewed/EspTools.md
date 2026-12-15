# ESP boards without a computer

The usual way to change what's on an ESP32 module (the Wi-Fi Devboard, Marauder boards and so on) is to plug it into a PC. Flipper Renewed covers the whole job from the Flipper:

| Step | App | Where |
| --- | --- | --- |
| Save what's on the board now | **[ESP] Backup & Restore** (new in Renewed) | Apps > GPIO/ESP |
| Flash Marauder, Blackmagic, FlipperHTTP or Wardriver | **[ESP] ESP Flasher > Quick Flash** (Momentum) | Apps > GPIO/ESP |
| Put the original firmware back | **[ESP] Backup & Restore** | Apps > GPIO/ESP |

The ESP Flasher ships with the firmware images it needs, so none of this downloads anything.

## Connecting

- The ESP's TX/RX go to Flipper pins 13/14 (USART), or to 15/16 if the ESP UART is set to LPUART in the Renewed settings app under Protocols > GPIO. The Wi-Fi Devboard plugs straight in.
- If the board is powered from the 5 V pin, turn on 5V in the GPIO app.
- **Download mode:** hold BOOT, tap RESET, let go of BOOT. The app doesn't try to do this through GPIO pins: boards wire it differently, and those pins are shared with modules such as the CC1101.

## ESP Backup & Restore

- **Detect Board:** shows the chip (ESP8266, ESP32, ESP32-S2/S3/C2/C3/C5/C6/H2/P4), flash size and MAC address.
- **Back Up Firmware:** reads the whole flash into `SD/apps_data/esp_backup/<chip>_<MAC>_<date>.bin`. The chip then computes an MD5 of its flash, which must match the copy, otherwise the file is deleted. A backup that exists has therefore been checked. ESP8266 ROMs have no MD5 command, so their backups are saved as "not verified".
- **Restore Backup:** pick a `.bin` and confirm. It erases and rewrites the flash from address 0, checks the MD5 on the chip, then starts the firmware.

The app talks to the chip's ROM loader at 921600 baud (115200 on the ESP8266), so it doesn't upload a stub. Reading through the ROM goes 64 bytes at a time: a 4 MB board takes a few minutes to back up, and about a minute to restore.

Back cancels at any point. A cancelled backup is deleted. A cancelled restore leaves the board without working firmware until you restore again or flash it.

## Implementation notes

- `applications/system/esp_backup`. It vendors Espressif's [esp-serial-flasher](https://github.com/espressif/esp-serial-flasher) 1.8.0 (Apache-2.0) under `lib/`, as Momentum's ESP Flasher does, with two fixes: reading or checksumming a region that ends at the last byte of flash was rejected by an off-by-one (`>=` where `>` was meant). The generated stub images are left out (ROM loader only), which keeps the app at about 14 KB of code.
- The serial glue follows the ESP Flasher app by 0xchocolate (GPL-3.0). Receive goes through a stream buffer fed from the UART interrupt, and reads wait until all the bytes arrive or the deadline passes.
- The expansion-module service is paused while the app runs, because it listens on the same UART.

## Status

Compiled and checked against the firmware API. **Not yet tested with a real ESP board.** See the [test plan](TestPlan.md).
