# ESP boards from the Flipper

**Hardware verification is pending.** Use a spare board you own with a known-good recovery image and an independent backup. A restore erases the entire target flash, including settings and user data. Treat image files as private.

Both tools live in **Apps → GPIO → ESP** on the SD card. **ESP Flasher** is the existing app for installing a compatible board image. **Backup & Restore** saves and restores a whole flash image directly from the Flipper. The latter expects an exact-size image, so a standalone application binary is unsuitable. Neither tool can make an incompatible image boot.

## Connection

Use the board maker's power instructions and the [Flipper GPIO guide](https://docs.flipper.net/zero/gpio-and-modules). For a discrete UART connection, use a common ground and [3.3 V logic](https://docs.flipper.net/zero/development/hardware/tech-specs). Never feed 5 V into a serial signal pin. Select the matching ESP UART under **Renewed → Protocols → GPIO**.

| Port | Flipper TX to board RX | Flipper RX from board TX |
| --- | --- | --- |
| USART | 13 | 14 |
| LPUART | 15 | 16 |

Use the board's documented ROM download mode before each job. On boards with BOOT and RESET, this commonly means holding BOOT, tapping RESET and then releasing BOOT. See [Espressif's boot mode guide](https://docs.espressif.com/projects/esptool/en/latest/esp32s2/advanced-topics/boot-mode-selection.html). The app does not drive those control lines.

## What gets checked

1. **Detect Board** asks the ROM for chip information. A recognised chip name is insufficient to establish support for all read, erase and write operations. The target must report a usable flash size.
2. **Back Up Firmware** streams data into a new `.part` file in `SD/apps_data/esp_backup`. It syncs and closes the file, reopens it and checks the contents. Where supported it also compares the ROM's flash digest. The ESP8266 path reports an SD check only. A successful job publishes a `.bin` file. A cancelled job attempts to remove only its own temporary file. Power loss can leave a partial file behind.
3. Keep the `RN1_<chip>_<MAC suffix>_<timestamp>_<MD5>.bin` name intact. **Restore Backup** checks the size against detected flash and reads the whole file before erase. For an RN1 image it compares the recorded chip family and checksum. The MAC suffix is a label. It does not bind the file to an individual board.
4. Legacy full-size files remain selectable with a warning. They lack a saved digest and family check. Renaming a new file to remove the RN1 prefix gives up those checks. A checksum catches many accidental errors. It cannot establish who created an image.
5. After writing, supported targets compare the ROM digest against the preflight image. ESP8266 lacks that final chip check. Keep the board powered throughout. **A cancellation or failure after erase can leave the board unbootable.** Use its documented recovery process with a known-good image before relying on it again.

The app uses the ROM path in the vendored [Espressif serial flasher](https://github.com/espressif/esp-serial-flasher). Flash protection, encryption and ROM capabilities vary. Follow [Espressif's board-specific guidance](https://docs.espressif.com/projects/esptool/en/latest/esp32s2/esptool/basic-commands.html). Do not rely on a readback as the only recovery copy for a protected device.

The host tests substitute storage and the chip interface. They check software decisions around failures. They cannot verify UART timing, power stability or a successful boot after writing.
