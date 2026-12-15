#include "../power_settings_app.h"

#include <furi_hal_rtc.h>
#include <dialogs/dialogs.h>

// Battery Doctor: the average drain measured since the Flipper left USB power, and the settings
// that cost battery while it sleeps. Pressing OK on a flagged setting fixes it.

enum BatteryDoctorIndex {
    BatteryDoctorIndexDrain,
    BatteryDoctorIndexTimeLeft,
    BatteryDoctorIndexSwdInSleep,
    BatteryDoctorIndexSleepMethod,
    BatteryDoctorIndexHeapTrace,
    BatteryDoctorIndexLogLevel,
    BatteryDoctorIndexOtg,
    BatteryDoctorIndexFixAll,
    BatteryDoctorIndexCount,
};

#define BATTERY_DOCTOR_FIRST_CHECK BatteryDoctorIndexSwdInSleep
#define BATTERY_DOCTOR_LAST_CHECK  BatteryDoctorIndexOtg

// The gauge counts capacity in 1 mAh steps: below this a measurement is mostly rounding
#define BATTERY_DOCTOR_MIN_SECONDS (2U * 60U * 60U)
#define BATTERY_DOCTOR_MIN_MAH     (3U)

static const char* const battery_doctor_labels[BatteryDoctorIndexCount] = {
    [BatteryDoctorIndexDrain] = "Avg Drain",
    [BatteryDoctorIndexTimeLeft] = "Time Left",
    [BatteryDoctorIndexSwdInSleep] = "SWD in Sleep",
    [BatteryDoctorIndexSleepMethod] = "Sleep Method",
    [BatteryDoctorIndexHeapTrace] = "Heap Trace",
    [BatteryDoctorIndexLogLevel] = "Log Level",
    [BatteryDoctorIndexOtg] = "5V on GPIO",
    [BatteryDoctorIndexFixAll] = "Fix All",
};

// Returns true when the setting costs battery, with its current state in text
static bool battery_doctor_check(PowerSettingsApp* app, uint32_t index, const char** text) {
    bool costly = false;
    switch(index) {
    case BatteryDoctorIndexSwdInSleep:
        costly = furi_hal_rtc_is_flag_set(FuriHalRtcFlagDebugSwd);
        *text = costly ? "ON!" : "OFF";
        break;
    case BatteryDoctorIndexSleepMethod:
        costly = furi_hal_rtc_is_flag_set(FuriHalRtcFlagLegacySleep);
        *text = costly ? "Legacy!" : "Default";
        break;
    case BatteryDoctorIndexHeapTrace:
        costly = furi_hal_rtc_get_heap_track_mode() != FuriHalRtcHeapTrackModeNone;
        *text = costly ? "ON!" : "None";
        break;
    case BatteryDoctorIndexLogLevel: {
        const uint8_t level = furi_hal_rtc_get_log_level();
        costly = (level == FuriLogLevelDebug) || (level == FuriLogLevelTrace);
        *text = costly ? (level == FuriLogLevelDebug ? "Debug!" : "Trace!") : "OK";
        break;
    }
    case BatteryDoctorIndexOtg:
        // Powers whatever is plugged into the GPIO header, often tens of mA
        costly = power_is_otg_enabled(app->power);
        *text = costly ? "ON!" : "OFF";
        break;
    default:
        *text = "";
        break;
    }
    return costly;
}

static void battery_doctor_fix(PowerSettingsApp* app, uint32_t index) {
    switch(index) {
    case BatteryDoctorIndexSwdInSleep:
        furi_hal_rtc_reset_flag(FuriHalRtcFlagDebugSwd);
        break;
    case BatteryDoctorIndexSleepMethod:
        furi_hal_rtc_reset_flag(FuriHalRtcFlagLegacySleep);
        break;
    case BatteryDoctorIndexHeapTrace:
        furi_hal_rtc_set_heap_track_mode(FuriHalRtcHeapTrackModeNone);
        break;
    case BatteryDoctorIndexLogLevel:
        furi_hal_rtc_set_log_level(FuriLogLevelDefault);
        break;
    case BatteryDoctorIndexOtg:
        power_enable_otg(app->power, false);
        break;
    default:
        break;
    }
}

static bool battery_doctor_confirm_power_off(void) {
    DialogsApp* dialogs = furi_record_open(RECORD_DIALOGS);
    DialogMessage* message = dialog_message_alloc();
    dialog_message_set_header(message, "Turn off GPIO 5V?", 64, 4, AlignCenter, AlignTop);
    dialog_message_set_text(
        message, "This cuts power to\nconnected modules.", 64, 32, AlignCenter, AlignCenter);
    dialog_message_set_buttons(message, "Cancel", NULL, "Turn off");
    const bool confirmed = dialog_message_show(dialogs, message) == DialogMessageButtonRight;
    dialog_message_free(message);
    furi_record_close(RECORD_DIALOGS);
    return confirmed;
}

static void battery_doctor_estimate(
    const PowerDrainStats* drain,
    const PowerInfo* info,
    char* average,
    char* remaining) {
    const size_t size = 20;
    snprintf(remaining, size, "-");
    if(!info->gauge_is_ok) {
        snprintf(average, size, "No gauge");
    } else if(!drain->seconds) {
        snprintf(average, size, "On USB");
    } else if(drain->seconds < BATTERY_DOCTOR_MIN_SECONDS || drain->used_mah < BATTERY_DOCTOR_MIN_MAH) {
        snprintf(average, size, "Measuring");
    } else {
        // Round only the displayed current. Derive the time directly from gauge units.
        const uint32_t tenths =
            ((uint64_t)drain->used_mah * 36000U + drain->seconds / 2) / drain->seconds;
        snprintf(
            average, size, "%lu.%lumA", (unsigned long)(tenths / 10), (unsigned long)(tenths % 10));
        const uint32_t hours = (uint64_t)info->capacity_remaining * drain->seconds /
                               ((uint64_t)drain->used_mah * 3600U);
        if(hours == 0) {
            snprintf(remaining, size, "<1 hour");
        } else if(hours >= 48) {
            snprintf(remaining, size, "%lu days", (unsigned long)(hours / 24));
        } else {
            snprintf(remaining, size, "%lu hours", (unsigned long)hours);
        }
    }
}

static void battery_doctor_refresh(PowerSettingsApp* app) {
    PowerDrainStats drain;
    power_get_drain_stats(app->power, &drain);
    power_get_info(app->power, &app->info);

    char average[20], remaining[20], summary[16];
    battery_doctor_estimate(&drain, &app->info, average, remaining);
    const char* values[BatteryDoctorIndexCount] = {
        [BatteryDoctorIndexDrain] = average,
        [BatteryDoctorIndexTimeLeft] = remaining,
        [BatteryDoctorIndexFixAll] = summary,
    };
    uint8_t found = 0;
    for(uint32_t i = BATTERY_DOCTOR_FIRST_CHECK; i <= BATTERY_DOCTOR_LAST_CHECK; i++) {
        if(battery_doctor_check(app, i, &values[i])) found++;
    }
    if(found) {
        snprintf(summary, sizeof(summary), "%lu found", (unsigned long)found);
    } else {
        snprintf(summary, sizeof(summary), "All good");
    }

    // The list getter schedules a redraw. Cache the rows on entry and publish all
    // values under one model lock, after all power service calls have returned.
    View* view = variable_item_list_get_view(app->variable_item_list);
    view_get_model(view);
    for(size_t i = 0; i < BatteryDoctorIndexCount; ++i) {
        variable_item_set_current_value_text(app->doctor_rows[i], values[i]);
    }
    view_commit_model(view, true);
}

static void battery_doctor_enter_callback(void* context, uint32_t index) {
    PowerSettingsApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

void power_settings_scene_battery_doctor_on_enter(void* context) {
    PowerSettingsApp* app = context;

    for(uint32_t i = 0; i < BatteryDoctorIndexCount; i++) {
        variable_item_list_add(app->variable_item_list, battery_doctor_labels[i], 1, NULL, app);
    }
    _Static_assert(COUNT_OF(app->doctor_rows) == BatteryDoctorIndexCount, "Battery Doctor rows");
    // Adding an item can move the array. Only take pointers once the list is complete.
    for(uint32_t i = 0; i < BatteryDoctorIndexCount; ++i) {
        app->doctor_rows[i] = variable_item_list_get(app->variable_item_list, i);
    }
    variable_item_list_set_enter_callback(
        app->variable_item_list, battery_doctor_enter_callback, app);
    variable_item_list_set_selected_item(app->variable_item_list, 0);
    battery_doctor_refresh(app);

    view_dispatcher_switch_to_view(app->view_dispatcher, PowerSettingsAppViewVariableItemList);
}

bool power_settings_scene_battery_doctor_on_event(void* context, SceneManagerEvent event) {
    PowerSettingsApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        const char* state;
        const bool all = event.event == BatteryDoctorIndexFixAll;
        const bool cut_power =
            (all || event.event == BatteryDoctorIndexOtg) && power_is_otg_enabled(app->power);
        if(cut_power && !battery_doctor_confirm_power_off()) return true;

        for(uint32_t i = BATTERY_DOCTOR_FIRST_CHECK; i <= BATTERY_DOCTOR_LAST_CHECK; i++) {
            if(!all && i != event.event) continue;
            if(i == BatteryDoctorIndexOtg && !cut_power) continue;
            if(battery_doctor_check(app, i, &state)) battery_doctor_fix(app, i);
        }
        battery_doctor_refresh(app);
        consumed = true;
    } else if(event.type == SceneManagerEventTypeTick) {
        battery_doctor_refresh(app);
        consumed = true;
    }

    return consumed;
}

void power_settings_scene_battery_doctor_on_exit(void* context) {
    PowerSettingsApp* app = context;
    memset(app->doctor_rows, 0, sizeof(app->doctor_rows));
    variable_item_list_reset(app->variable_item_list);
}
