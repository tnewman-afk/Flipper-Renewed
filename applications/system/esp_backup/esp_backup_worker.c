// Talks to an ESP chip's ROM download mode over the ESP UART with Espressif's esp-serial-flasher.
// The serial glue follows the ESP Flasher app by 0xchocolate (GPL-3.0); this tool adds full-flash
// backup with an on-chip MD5 check, and restore.

#include "esp_backup_i.h"

#include <esp_loader.h>
#include <esp_loader_io.h>
#include "lib/esp-serial-flasher/private_include/md5_hash.h"
#include <momentum/momentum.h>

#define TAG "EspBackup"

#define ESP_BACKUP_BAUD         (115200)
#define ESP_BACKUP_FAST_BAUD    (921600)
#define ESP_BACKUP_RX_BUF       (2048)
#define ESP_BACKUP_WRITE_BLOCK  (1024) // the ROM loader's flash write block
#define ESP_BACKUP_READ_RETRIES (3)
#define ESP_BACKUP_TRIALS       (20)

typedef struct {
    target_chip_t chip;
    uint8_t mac[6];
    bool mac_valid;
    uint32_t flash_size;
} EspBackupChip;

// esp-serial-flasher calls the loader_port_* functions with no context, so the link to the chip
// lives here. Only the worker thread touches it, one job at a time
static FuriHalSerialHandle* esp_backup_serial = NULL;
static FuriStreamBuffer* esp_backup_rx = NULL;
static uint32_t esp_backup_timer_end = 0;

static void
    esp_backup_uart_rx(FuriHalSerialHandle* handle, FuriHalSerialRxEvent event, void* context) {
    UNUSED(context);
    if(event & FuriHalSerialRxEventData) {
        const uint8_t data = furi_hal_serial_async_rx(handle);
        furi_stream_buffer_send(esp_backup_rx, &data, 1, 0);
    }
}

static bool esp_backup_uart_open(void) {
    esp_backup_serial = furi_hal_serial_control_acquire(momentum_settings.uart_esp_channel);
    if(!esp_backup_serial) return false;
    esp_backup_rx = furi_stream_buffer_alloc(ESP_BACKUP_RX_BUF, 1);
    furi_hal_serial_init(esp_backup_serial, ESP_BACKUP_BAUD);
    furi_hal_serial_async_rx_start(esp_backup_serial, esp_backup_uart_rx, NULL, false);
    return true;
}

static void esp_backup_uart_close(void) {
    if(!esp_backup_serial) return;
    furi_hal_serial_async_rx_stop(esp_backup_serial);
    furi_hal_serial_deinit(esp_backup_serial);
    furi_hal_serial_control_release(esp_backup_serial);
    esp_backup_serial = NULL;
    furi_stream_buffer_free(esp_backup_rx);
    esp_backup_rx = NULL;
}

esp_loader_error_t loader_port_read(uint8_t* data, uint16_t size, uint32_t timeout) {
    const uint32_t start = furi_get_tick();
    size_t received = 0;
    while(received < size) {
        const uint32_t elapsed = furi_get_tick() - start;
        if(elapsed >= timeout) return ESP_LOADER_ERROR_TIMEOUT;
        received += furi_stream_buffer_receive(
            esp_backup_rx, data + received, size - received, timeout - elapsed);
    }
    return ESP_LOADER_SUCCESS;
}

esp_loader_error_t loader_port_write(const uint8_t* data, uint16_t size, uint32_t timeout) {
    UNUSED(timeout);
    furi_hal_serial_tx(esp_backup_serial, data, size);
    return ESP_LOADER_SUCCESS;
}

void loader_port_delay_ms(uint32_t ms) {
    furi_delay_ms(ms);
}

void loader_port_start_timer(uint32_t ms) {
    esp_backup_timer_end = furi_get_tick() + ms;
}

uint32_t loader_port_remaining_time(void) {
    const int32_t remaining = (int32_t)(esp_backup_timer_end - furi_get_tick());
    return remaining > 0 ? (uint32_t)remaining : 0;
}

// Boards differ in whether the Flipper can drive BOOT and RESET at all, and the pins other tools
// use for that are shared with modules like the CC1101. The user puts the board in download mode
// instead, so these do nothing
void loader_port_enter_bootloader(void) {
}

void loader_port_reset_target(void) {
}

void loader_port_spi_set_cs(uint32_t level) {
    UNUSED(level);
}

void loader_port_debug_print(const char* str) {
    FURI_LOG_D(TAG, "%s", str);
}

static const char* esp_backup_chip_name(target_chip_t chip) {
    switch(chip) {
    case ESP8266_CHIP:
        return "ESP8266";
    case ESP32_CHIP:
        return "ESP32";
    case ESP32S2_CHIP:
        return "ESP32-S2";
    case ESP32C3_CHIP:
        return "ESP32-C3";
    case ESP32S3_CHIP:
        return "ESP32-S3";
    case ESP32C2_CHIP:
        return "ESP32-C2";
    case ESP32C5_CHIP:
        return "ESP32-C5";
    case ESP32H2_CHIP:
        return "ESP32-H2";
    case ESP32C6_CHIP:
        return "ESP32-C6";
    case ESP32P4_CHIP:
        return "ESP32-P4";
    default:
        return "ESP";
    }
}

static void esp_backup_status(EspBackupApp* app, const char* line1, const char* line2) {
    esp_backup_view_set_status(app->progress, line1, line2);
}

static bool esp_backup_connect(EspBackupApp* app, EspBackupChip* chip) {
    esp_backup_status(app, "Connecting...", "Board in download mode?");

    esp_loader_connect_args_t args = ESP_LOADER_CONNECT_DEFAULT();
    args.trials = ESP_BACKUP_TRIALS;
    const esp_loader_error_t err = esp_loader_connect(&args);
    if(err != ESP_LOADER_SUCCESS) {
        FURI_LOG_W(TAG, "Connect failed: %d", err);
        esp_backup_status(app, "No answer from the ESP", "Hold BOOT, tap RESET, retry");
        return false;
    }

    chip->chip = esp_loader_get_target();
    chip->mac_valid = esp_loader_read_mac(chip->mac) == ESP_LOADER_SUCCESS;
    if(esp_loader_flash_detect_size(&chip->flash_size) != ESP_LOADER_SUCCESS) {
        chip->flash_size = 0;
    }

    // Every ROM but the ESP8266's can switch baud rate: 8x faster for a whole-flash job
    if(app->job != EspBackupJobDetect && chip->chip != ESP8266_CHIP &&
       esp_loader_change_transmission_rate(ESP_BACKUP_FAST_BAUD) == ESP_LOADER_SUCCESS) {
        furi_hal_serial_tx_wait_complete(esp_backup_serial);
        furi_hal_serial_set_br(esp_backup_serial, ESP_BACKUP_FAST_BAUD);
        furi_delay_ms(20);
        furi_stream_buffer_reset(esp_backup_rx);
    }
    return true;
}

static void esp_backup_format_size(char* out, size_t out_size, uint32_t bytes) {
    if(bytes >= 1024 * 1024) {
        snprintf(
            out,
            out_size,
            "%lu.%lu MB",
            bytes / (1024 * 1024),
            (bytes % (1024 * 1024)) * 10 / (1024 * 1024));
    } else {
        snprintf(out, out_size, "%lu KB", bytes / 1024);
    }
}

static bool esp_backup_job_detect(EspBackupApp* app) {
    EspBackupChip chip;
    if(!esp_backup_connect(app, &chip)) return false;

    char size[16];
    char line1[40];
    char line2[40];
    if(chip.flash_size) {
        esp_backup_format_size(size, sizeof(size), chip.flash_size);
    } else {
        strlcpy(size, "? MB", sizeof(size));
    }
    snprintf(line1, sizeof(line1), "%s, %s flash", esp_backup_chip_name(chip.chip), size);
    if(chip.mac_valid) {
        snprintf(
            line2,
            sizeof(line2),
            "MAC %02X:%02X:%02X:%02X:%02X:%02X",
            chip.mac[0],
            chip.mac[1],
            chip.mac[2],
            chip.mac[3],
            chip.mac[4],
            chip.mac[5]);
    } else {
        strlcpy(line2, "MAC unknown", sizeof(line2));
    }
    esp_backup_status(app, line1, line2);
    return true;
}

// The ROM command compares 32 lower-case ASCII characters and logs the string on error.
static void esp_backup_md5_finish(struct MD5Context* md5, char hex[33]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t raw[16];
    MD5Final(raw, md5);
    for(size_t i = 0; i < sizeof(raw); ++i) {
        hex[2 * i] = digits[raw[i] >> 4];
        hex[2 * i + 1] = digits[raw[i] & 15];
    }
    hex[32] = 0;
}

static bool esp_backup_check_file(
    EspBackupApp* app,
    File* file,
    uint8_t* buffer,
    uint32_t size,
    char hex[33]) {
    struct MD5Context md5;
    MD5Init(&md5);
    if(storage_file_size(file) != size || !storage_file_seek(file, 0, true)) return false;
    for(uint32_t left = size; left > 0;) {
        const uint32_t count = MIN(left, (uint32_t)ESP_BACKUP_WRITE_BLOCK);
        if(app->cancel || storage_file_read(file, buffer, count) != count) return false;
        MD5Update(&md5, buffer, count);
        left -= count;
    }
    esp_backup_md5_finish(&md5, hex);
    return storage_file_seek(file, 0, true);
}

// Preserve raw .bin compatibility. The RN1 filename carries the target family and content
// checksum so an interrupted copy or wrong-board selection can be refused before erase.
static bool esp_backup_matches(const char* name, const char* chip, const char hex[33]) {
    if(strncasecmp(name, "RN1_", 4)) return true; // legacy, explicitly warned by the picker
    const char* start = name + 4;
    const char* sep = strchr(start, '_');
    const char* suffix = strrchr(start, '_');
    return sep && sep != suffix && (size_t)(sep - start) == strlen(chip) &&
           !strncasecmp(start, chip, strlen(chip)) && !strncasecmp(suffix + 1, hex, 32) &&
           !strcasecmp(suffix + 33, ESP_BACKUP_EXTENSION);
}

static void
    esp_backup_progress(EspBackupApp* app, const char* stage, uint32_t bytes, uint32_t size) {
    // At most one pair of redraws per percent, even on a large chip.
    const uint32_t step = size / 100U;
    if(step && bytes < size && bytes % step >= ESP_BACKUP_WRITE_BLOCK) return;
    char done[16];
    char total[16];
    char line[40];
    esp_backup_format_size(done, sizeof(done), bytes);
    esp_backup_format_size(total, sizeof(total), size);
    snprintf(line, sizeof(line), "%s of %s", done, total);
    esp_backup_status(app, stage, line);
    esp_backup_view_set_progress(app->progress, (float)bytes / size);
}

static bool esp_backup_job_backup(EspBackupApp* app) {
    EspBackupChip chip;
    if(!esp_backup_connect(app, &chip)) return false;
    if(!chip.flash_size) {
        esp_backup_status(app, "Flash size unknown", "This chip can't be backed up");
        return false;
    }

    storage_simply_mkdir(app->storage, EXT_PATH("apps_data"));
    storage_simply_mkdir(app->storage, ESP_BACKUP_FOLDER);
    DateTime now;
    furi_hal_rtc_get_datetime(&now);
    FuriString* path = furi_string_alloc_printf(
        ESP_BACKUP_FOLDER "/RN1_%s_%02X%02X%02X_%04u%02u%02u-%02u%02u%02u",
        esp_backup_chip_name(chip.chip),
        chip.mac_valid ? chip.mac[3] : 0,
        chip.mac_valid ? chip.mac[4] : 0,
        chip.mac_valid ? chip.mac[5] : 0,
        now.year,
        now.month,
        now.day,
        now.hour,
        now.minute,
        now.second);

    FuriString* temp = furi_string_alloc_printf("%s.part", furi_string_get_cstr(path));
    File* file = storage_file_alloc(app->storage);
    uint8_t* buffer = malloc(ESP_BACKUP_WRITE_BLOCK);
    struct MD5Context md5;
    MD5Init(&md5);
    const bool created =
        storage_file_open(file, furi_string_get_cstr(temp), FSAM_WRITE, FSOM_CREATE_NEW);
    bool ok = created;
    if(!ok) {
        esp_backup_status(app, "Can't create backup", "Check SD card and clock");
    } else {
        esp_backup_status(app, "Reading flash...", "");
    }

    for(uint32_t address = 0; ok && address < chip.flash_size; address += ESP_BACKUP_WRITE_BLOCK) {
        if(app->cancel) {
            esp_backup_status(app, "Cancelled", "");
            ok = false;
            break;
        }
        const uint32_t length = MIN((uint32_t)ESP_BACKUP_WRITE_BLOCK, chip.flash_size - address);
        esp_loader_error_t err = ESP_LOADER_ERROR_FAIL;
        for(size_t attempt = 0; attempt < ESP_BACKUP_READ_RETRIES; attempt++) {
            err = esp_loader_flash_read(buffer, address, length);
            if(err == ESP_LOADER_SUCCESS) break;
            // Drop whatever is left of the failed reply before asking again
            furi_stream_buffer_reset(esp_backup_rx);
        }
        if(err != ESP_LOADER_SUCCESS) {
            char where[40];
            snprintf(where, sizeof(where), "at 0x%06lX (error %d)", (unsigned long)address, err);
            esp_backup_status(app, "Read failed", where);
            ok = false;
            break;
        }
        if(storage_file_write(file, buffer, length) != length) {
            esp_backup_status(app, "SD card write failed", "Is it full?");
            ok = false;
            break;
        }
        MD5Update(&md5, buffer, length);

        esp_backup_progress(app, "Reading flash...", address + length, chip.flash_size);
    }

    if(ok && !storage_file_sync(file)) {
        esp_backup_status(app, "SD card sync failed", "");
        ok = false;
    }
    if(!storage_file_close(file) && ok) {
        esp_backup_status(app, "SD card close failed", "");
        ok = false;
    }
    char digest[33];
    if(ok && !app->cancel) {
        esp_backup_md5_finish(&md5, digest);
        esp_backup_status(app, "Checking SD copy...", "");
        char disk_digest[33];
        ok = storage_file_open(file, furi_string_get_cstr(temp), FSAM_READ, FSOM_OPEN_EXISTING) &&
             esp_backup_check_file(app, file, buffer, chip.flash_size, disk_digest) &&
             !strcmp(digest, disk_digest);
        if(!storage_file_close(file)) ok = false;
        if(!ok) esp_backup_status(app, "SD copy failed check", "Check the SD card");
    }
    storage_file_free(file);
    free(buffer);

    if(ok && !app->cancel && chip.chip != ESP8266_CHIP) {
        esp_backup_status(app, "Verifying on chip...", "");
        ok = esp_loader_flash_verify_known_md5(0, chip.flash_size, (const uint8_t*)digest) ==
             ESP_LOADER_SUCCESS;
        if(!ok) esp_backup_status(app, "Chip check failed", "No backup published");
    }
    if(app->cancel) {
        esp_backup_status(app, "Cancelled", "");
        ok = false;
    }
    if(ok) {
        furi_string_cat_printf(path, "_%s" ESP_BACKUP_EXTENSION, digest);
        ok = storage_common_rename_safe(
                 app->storage, furi_string_get_cstr(temp), furi_string_get_cstr(path)) == FSE_OK;
        if(ok) {
            esp_backup_status(
                app,
                chip.chip == ESP8266_CHIP ? "SD checked only" : "Saved and verified",
                "apps_data/esp_backup");
        } else {
            esp_backup_status(app, "Can't save backup", "Check SD card and clock");
        }
    }
    // Only remove a staging file created by this job, never an existing backup.
    if(created && !ok) storage_simply_remove(app->storage, furi_string_get_cstr(temp));
    furi_string_free(temp);
    furi_string_free(path);
    return ok;
}

static bool esp_backup_job_restore(EspBackupApp* app) {
    File* file = storage_file_alloc(app->storage);
    const char* path = furi_string_get_cstr(app->restore_path);
    if(!storage_file_open(file, path, FSAM_READ, FSOM_OPEN_EXISTING)) {
        storage_file_close(file);
        storage_file_free(file);
        esp_backup_status(app, "Can't open backup", "");
        return false;
    }

    const uint64_t file_size = storage_file_size(file);
    EspBackupChip chip = {0};
    bool ok = file_size && file_size <= UINT32_MAX;
    if(!ok) {
        esp_backup_status(app, "Invalid backup size", "ESP unchanged");
    } else {
        ok = esp_backup_connect(app, &chip);
    }
    if(ok && (!chip.flash_size || file_size != chip.flash_size)) {
        esp_backup_status(app, "Flash size mismatch", "ESP unchanged");
        ok = false;
    }

    // Reserve the whole write buffer and read the complete image before any erase.
    const uint32_t size = chip.flash_size;
    uint8_t* buffer = malloc(ESP_BACKUP_WRITE_BLOCK);
    char digest[33];
    if(ok && !app->cancel) {
        esp_backup_status(app, "Checking backup...", "Before erase");
        const char* name = strrchr(path, '/');
        if(!esp_backup_check_file(app, file, buffer, size, digest)) {
            esp_backup_status(app, "SD card read failed", "ESP unchanged");
            ok = false;
        } else if(!esp_backup_matches(
                      name ? name + 1 : path, esp_backup_chip_name(chip.chip), digest)) {
            esp_backup_status(app, "Wrong chip or bad file", "ESP unchanged");
            ok = false;
        }
    }
    if(app->cancel) {
        esp_backup_status(app, "Cancelled", "ESP unchanged");
        ok = false;
    }

    if(ok) {
        esp_backup_status(app, "Erasing flash...", "This can take a minute");
        const esp_loader_error_t err = esp_loader_flash_start(0, size, ESP_BACKUP_WRITE_BLOCK);
        if(err != ESP_LOADER_SUCCESS) {
            char reason[40];
            snprintf(reason, sizeof(reason), "Error %d", err);
            esp_backup_status(app, "Erase failed", reason);
            ok = false;
        }
    }

    for(uint32_t written = 0; ok && written < size;) {
        if(app->cancel) {
            esp_backup_status(app, "Stopped part-way", "Restore again to fix the ESP");
            ok = false;
            break;
        }
        const size_t length = MIN((uint32_t)ESP_BACKUP_WRITE_BLOCK, size - written);
        if(storage_file_read(file, buffer, length) != length) {
            esp_backup_status(app, "SD card read failed", "");
            ok = false;
            break;
        }
        const esp_loader_error_t err = esp_loader_flash_write(buffer, length);
        if(err != ESP_LOADER_SUCCESS) {
            char where[40];
            snprintf(where, sizeof(where), "at 0x%06lX (error %d)", (unsigned long)written, err);
            esp_backup_status(app, "Write failed", where);
            ok = false;
            break;
        }
        written += length;

        esp_backup_progress(app, "Writing flash...", written, size);
    }
    free(buffer);
    storage_file_close(file);
    storage_file_free(file);

    if(ok && chip.chip != ESP8266_CHIP) {
        esp_backup_status(app, "Verifying on the chip...", "");
        const esp_loader_error_t err =
            esp_loader_flash_verify_known_md5(0, size, (const uint8_t*)digest);
        if(err != ESP_LOADER_SUCCESS) {
            FURI_LOG_W(TAG, "Verify failed: %d", err);
            esp_backup_status(app, "Written, but the check", "failed: restore again");
            ok = false;
        }
    }
    if(ok) {
        // Leave download mode and run the restored firmware. The chip may reset before it
        // answers, so the result doesn't matter
        esp_loader_flash_finish(true);
        esp_backup_status(
            app,
            chip.chip == ESP8266_CHIP ? "Wrote, no chip check" : "Restored and checked",
            "Press RESET if needed");
    }
    return ok;
}

static int32_t esp_backup_worker(void* context) {
    EspBackupApp* app = context;
    bool ok = false;

    notification_message(app->notification, &sequence_blink_start_blue);
    if(memmgr_get_free_heap() < 8192 ||
       memmgr_heap_get_max_free_block() < ESP_BACKUP_RX_BUF + 128) {
        esp_backup_status(app, "Low memory", "ESP unchanged");
    } else if(!esp_backup_uart_open()) {
        esp_backup_status(app, "Serial port is in use", "Close other GPIO apps");
    } else {
        switch(app->job) {
        case EspBackupJobDetect:
            ok = esp_backup_job_detect(app);
            break;
        case EspBackupJobBackup:
            ok = esp_backup_job_backup(app);
            break;
        case EspBackupJobRestore:
            ok = esp_backup_job_restore(app);
            break;
        }
        esp_backup_uart_close();
    }
    notification_message(app->notification, &sequence_blink_stop);
    notification_message(app->notification, ok ? &sequence_success : &sequence_error);

    app->busy = false;
    esp_backup_view_set_done(app->progress);
    return 0;
}

void esp_backup_worker_start(EspBackupApp* app) {
    app->cancel = false;
    if(memmgr_get_free_heap() < 12288 || memmgr_heap_get_max_free_block() < 3200) {
        esp_backup_status(app, "Low memory", "ESP unchanged");
        esp_backup_view_set_done(app->progress);
        return;
    }
    app->busy = true;
    app->worker = furi_thread_alloc_ex("EspBackupWorker", 3 * 1024, esp_backup_worker, app);
    furi_thread_start(app->worker);
}

void esp_backup_worker_stop(EspBackupApp* app) {
    if(!app->worker) return;
    app->cancel = true;
    furi_thread_join(app->worker);
    furi_thread_free(app->worker);
    app->worker = NULL;
}
