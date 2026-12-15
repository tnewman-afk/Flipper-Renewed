#include "../power_settings_app.h"

#include <furi_hal_rtc.h>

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

static void battery_doctor_set_text(PowerSettingsApp* app, uint32_t index, const char* text) {
    variable_item_set_current_value_text(
        variable_item_list_get(app->variable_item_list, index), text);
}

static void battery_doctor_refresh(PowerSettingsApp* app) {
    char text[32];

    PowerDrainStats drain;
    power_get_drain_stats(app->power, &drain);
    power_get_info(app->power, &app->info);

    float avg_ma = 0.0f;
    if(!app->info.gauge_is_ok) {
        snprintf(text, sizeof(text), "No gauge");
    } else if(!drain.seconds) {
        snprintf(text, sizeof(text), "On USB");
    } else if(drain.seconds < BATTERY_DOCTOR_MIN_SECONDS || drain.used_mah < BATTERY_DOCTOR_MIN_MAH) {
        snprintf(text, sizeof(text), "Measuring");
    } else {
        avg_ma = (float)drain.used_mah * 3600.0f / (float)drain.seconds;
        snprintf(text, sizeof(text), "%.1fmA", (double)avg_ma);
    }
    battery_doctor_set_text(app, BatteryDoctorIndexDrain, text);

    if(avg_ma > 0.0f) {
        const uint32_t hours = (uint32_t)((float)app->info.capacity_remaining / avg_ma);
        if(hours == 0) {
            snprintf(text, sizeof(text), "<1 hour");
        } else if(hours >= 48) {
            snprintf(text, sizeof(text), "%lu days", hours / 24);
        } else {
            snprintf(text, sizeof(text), "%lu hours", hours);
        }
    } else {
        snprintf(text, sizeof(text), "-");
    }
    battery_doctor_set_text(app, BatteryDoctorIndexTimeLeft, text);

    uint32_t found = 0;
    for(uint32_t i = BATTERY_DOCTOR_FIRST_CHECK; i <= BATTERY_DOCTOR_LAST_CHECK; i++) {
        const char* state;
        if(battery_doctor_check(app, i, &state)) found++;
        battery_doctor_set_text(app, i, state);
    }
    if(found) {
        snprintf(text, sizeof(text), "%lu found", found);
    } else {
        snprintf(text, sizeof(text), "All good");
    }
    battery_doctor_set_text(app, BatteryDoctorIndexFixAll, text);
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
        if(event.event == BatteryDoctorIndexFixAll) {
            for(uint32_t i = BATTERY_DOCTOR_FIRST_CHECK; i <= BATTERY_DOCTOR_LAST_CHECK; i++) {
                if(battery_doctor_check(app, i, &state)) battery_doctor_fix(app, i);
            }
        } else if(
            event.event >= BATTERY_DOCTOR_FIRST_CHECK &&
            event.event <= BATTERY_DOCTOR_LAST_CHECK &&
            battery_doctor_check(app, event.event, &state)) {
            battery_doctor_fix(app, event.event);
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
    variable_item_list_reset(app->variable_item_list);
}
