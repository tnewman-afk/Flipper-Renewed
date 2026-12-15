#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_subghz_i.h>
#include <toolbox/run_parallel.h>
#include <subghz/subghz_last_settings.h>
#include <flipper_format/flipper_format_i.h>

#define TAG "SubGhzExtendedFreq"

static int32_t subghz_extended_freq_apply(void* context) {
    UNUSED(context);
    FURI_LOG_D(TAG, "Loading settings");

    bool is_extended_i = false;
    bool is_bypassed = false;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    FlipperFormat* file = flipper_format_file_alloc(storage);

    if(flipper_format_file_open_existing(file, "/ext/subghz/assets/extend_range.txt")) {
        flipper_format_read_bool(file, "use_ext_range_at_own_risk", &is_extended_i, 1);
        flipper_format_read_bool(file, "ignore_default_tx_region", &is_bypassed, 1);
        flipper_format_file_close(file);
    }

    furi_hal_subghz_set_extended_range(is_extended_i);
    furi_hal_subghz_set_bypass_region(is_bypassed);

    // Sub-GHz's "Ext Amp & LEDs" (radio settings, debug mode), applied at boot so every app
    // that drives the external module honours it, not just Sub-GHz. One key read straight
    // from its settings file, rather than linking the whole settings loader into firmware
    bool leds_and_amp = true;
    if(flipper_format_file_open_existing(file, EXT_PATH("subghz/assets/last_subghz.settings"))) {
        flipper_format_read_bool(file, "LedAndPowerAmp", &leds_and_amp, 1);
        flipper_format_file_close(file);
    }
    furi_hal_subghz_set_ext_leds_and_amp(leds_and_amp);

    flipper_format_free(file);
    furi_record_close(RECORD_STORAGE);
    return 0;
}

static void subghz_extended_freq_mount_callback(const void* message, void* context) {
    UNUSED(context);
    const StorageEvent* event = message;

    if(event->type == StorageEventTypeCardMount) {
        run_parallel(subghz_extended_freq_apply, NULL, 1024);
    }
}

void subghz_extended_freq() {
    if(!furi_hal_is_normal_boot()) return;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    furi_pubsub_subscribe(storage_get_pubsub(storage), subghz_extended_freq_mount_callback, NULL);

    if(storage_sd_status(storage) != FSE_OK) {
        FURI_LOG_D(TAG, "SD Card not ready, skipping settings");
    } else {
        subghz_extended_freq_apply(NULL);
    }

    furi_record_close(RECORD_STORAGE);
}
