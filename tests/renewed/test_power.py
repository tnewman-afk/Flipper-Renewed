"""Check register compatibility, drain tracking, and the desktop timer policy."""
from host import section, exercise

RTC = "targets/f7/furi_hal/furi_hal_rtc"
POWER = "applications/services/power/power_service/power.c"
ANIMATION = "applications/services/desktop/animations/animation_manager.c"

exercise(r"""
#include <stdint.h>
#include <assert.h>
#include <stdbool.h>
#define FURI_CRITICAL_ENTER()
#define FURI_CRITICAL_EXIT()
#define FuriHalRtcRegisterSystem 0
static uint32_t reg_value, tick;
#define furi_hal_rtc_get_register(n) reg_value
#define furi_hal_rtc_set_register(n, v) reg_value = (v)
static bool swd, sleep_debug;
#define furi_hal_debug_enable() swd = sleep_debug = true
#define furi_hal_debug_set_low_power(on) sleep_debug = (on)
#define furi_hal_debug_disable() swd = sleep_debug = false
""" + section(RTC + ".h", "typedef enum {", "} FuriHalRtcFlag;") + """
} FuriHalRtcFlag;
bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag);
""" + section(RTC + ".c", "static void furi_hal_rtc_apply_debug(", "void furi_hal_rtc_init_early(")
    + section(RTC + ".c", "static uint32_t furi_hal_rtc_flag_mask(", "void furi_hal_rtc_set_boot_mode(")
    + """
#define POWER_VBUS_LOW_THRESHOLD 4.0f
#define furi_get_tick() tick
#define furi_kernel_get_tick_frequency() 1000U
typedef struct {
    struct {
        bool is_charging, is_otg_enabled, gauge_is_ok;
        float voltage_vbus;
        uint32_t capacity_remaining;
    } info;
    bool drain_active;
    uint32_t drain_start_tick, drain_start_mah;
} Power;
""" + section(POWER, "#define POWER_DRAIN_MAX_DAYS", "static void power_tick_callback(")
    + """
typedef struct { uint16_t duration; } Animation;
typedef struct {
    bool idle_paused;
    int state;
    Animation* current_animation;
    int32_t freezed_animation_time_left;
    uint32_t* idle_animation_timer;
    bool* animation_view;
} AnimationManager;
enum { AnimationManagerStateIdle, AnimationManagerStateBlocked };
static struct { int32_t cycle_anims; } momentum_settings;
#define animation_storage_get_bubble_animation(a) (a)
#define furi_timer_start(t, d) do { assert((d) > 0); *(t) = tick + (d); } while(0)
#define furi_timer_stop(t) *(t) = 0
#define furi_timer_get_expire_time(t) (*(t))
#define bubble_animation_view_set_paused(v, p) *(v) = (p)
""" + section(ANIMATION, "static void animation_manager_start_rotation(", "static void animation_manager_start_new_idle(")
    + """
int main(void) {
    // Exhaust every combination of old and new flags with nonzero neighbouring fields.
    for(unsigned i = 0; i < 512; i++) {
        const uint32_t before = 0xbedc00e7;
        reg_value = before;
        furi_hal_rtc_set_flag((FuriHalRtcFlag)i);
        assert(reg_value == (before | ((i & 255) << 8) | ((i & 256) >> 4)));
        for(unsigned j = 1; j < 512; j <<= 1)
            assert(furi_hal_rtc_is_flag_set((FuriHalRtcFlag)j) == !!(i & j));
        furi_hal_rtc_apply_debug();
        assert(sleep_debug == !!(i & 256) && swd == !!(i & 257));
        furi_hal_rtc_reset_flag(FuriHalRtcFlagDebugSwd);
        assert(!sleep_debug && swd == !!(i & 1));
        furi_hal_rtc_reset_flag((FuriHalRtcFlag)i);
        assert(reg_value == before);
    }
    Power p = {.info = {.gauge_is_ok = true, .capacity_remaining = 2000}};
    power_update_drain(&p);
    assert(p.drain_active && p.drain_start_tick == 0);
    p.info.voltage_vbus = 5;
    p.info.is_otg_enabled = true;
    p.info.capacity_remaining = 1980;
    tick = 7200000;
    power_update_drain(&p);
    assert(p.drain_active && p.drain_start_mah == 2000);
    p.info.is_otg_enabled = false;
    power_update_drain(&p);
    assert(!p.drain_active);
    tick = UINT32_MAX - 999;
    p.info.voltage_vbus = 0;
    power_update_drain(&p);
    tick += 2000;
    power_update_drain(&p);
    assert(tick - p.drain_start_tick == 2000 && p.drain_start_mah == 1980);
    tick += 45U * 86400000U;
    power_update_drain(&p);
    assert(p.drain_start_tick == tick);
    p.info.gauge_is_ok = false;
    power_update_drain(&p);
    assert(!p.drain_active);

    uint32_t expiry = 0;
    bool paused = false;
    Animation animation = {.duration = 5};
    AnimationManager m = {.current_animation = &animation, .animation_view = &paused,
                          .idle_animation_timer = &expiry};
    tick = UINT32_MAX - 1500;
    animation_manager_start_rotation(&m, 0);
    tick += 1000;
    animation_manager_set_idle_paused(&m, true);
    assert(paused && expiry == 0 && m.freezed_animation_time_left == 4000);
    tick += 3600000;
    animation_manager_set_idle_paused(&m, true);
    animation_manager_set_idle_paused(&m, false);
    assert(!paused && expiry == tick + 4000);
    momentum_settings.cycle_anims = -1;
    animation_manager_start_rotation(&m, 3000);
    assert(expiry == 0);
    m.state = AnimationManagerStateBlocked;
    animation_manager_set_idle_paused(&m, true);
    assert(!paused);
    return 0;
}
""")
print("RTC (512 combinations), drain sessions and idle timers passed")

DOCTOR = "applications/settings/power_settings_app/scenes/power_settings_scene_battery_doctor.c"
exercise(r"""
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
typedef struct { uint32_t seconds, used_mah; } PowerDrainStats;
typedef struct { bool gauge_is_ok; uint32_t capacity_remaining; } PowerInfo;
""" + section(DOCTOR, "#define BATTERY_DOCTOR_MIN_SECONDS", "static const char* const battery_doctor_labels")
    + section(DOCTOR, "static void battery_doctor_estimate(", "static void battery_doctor_refresh(")
    + r"""
int main(void) {
    char a[20], b[20];
    PowerInfo info = {.capacity_remaining=2100};
    PowerDrainStats d = {0};
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"No gauge") && !strcmp(b,"-"));
    info.gauge_is_ok = true;
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"On USB"));
    d = (PowerDrainStats){7199, 3};
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"Measuring"));
    d = (PowerDrainStats){7200, 2};
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"Measuring"));
    d = (PowerDrainStats){7200, 3};
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"1.5mA") && !strcmp(b,"58 days"));
    d = (PowerDrainStats){86400, 70};
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"2.9mA") && !strcmp(b,"30 days"));
    d = (PowerDrainStats){44*86400, 1800};
    info.capacity_remaining = 300;
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(a,"1.7mA") && !strcmp(b,"7 days"));
    info.capacity_remaining = 1;
    battery_doctor_estimate(&d, &info, a, b);
    assert(!strcmp(b,"<1 hour"));
    puts("Battery Doctor thresholds, rounding and time estimates passed");
}
""")

exercise(r"""
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdbool.h>
typedef struct { int power; } PowerSettingsApp;
typedef struct { uint32_t type, event; } SceneManagerEvent;
enum {SceneManagerEventTypeCustom, SceneManagerEventTypeTick};
static bool requested, confirmed;
static unsigned prompts, fixes;
#define power_is_otg_enabled(power) requested
#define battery_doctor_confirm_power_off() (++prompts, confirmed)
#define battery_doctor_check(app,i,state) ((void)(state), (void)(app), true)
#define battery_doctor_fix(app,i) (fixes |= (1U << (i)))
#define battery_doctor_refresh(app) ((void)(app))
""" + section(DOCTOR, "enum BatteryDoctorIndex {", "// The gauge counts")
    + section(DOCTOR, "bool power_settings_scene_battery_doctor_on_event(", "void power_settings_scene_battery_doctor_on_exit(")
    + r"""
int main(void) {
    PowerSettingsApp app = {0};
    SceneManagerEvent event = {SceneManagerEventTypeCustom, BatteryDoctorIndexFixAll};
    requested = true;
    power_settings_scene_battery_doctor_on_event(&app, event);
    assert(prompts == 1 && !fixes);
    confirmed = true;
    power_settings_scene_battery_doctor_on_event(&app, event);
    assert(prompts == 2 && fixes == 0x7c);
    requested = false;
    fixes = 0;
    power_settings_scene_battery_doctor_on_event(&app, event);
    assert(prompts == 2 && fixes == 0x3c);
    requested = true;
    confirmed = false;
    fixes = 0;
    event.event = BatteryDoctorIndexOtg;
    power_settings_scene_battery_doctor_on_event(&app, event);
    assert(prompts == 3 && !fixes);
    event.event = BatteryDoctorIndexHeapTrace;
    power_settings_scene_battery_doctor_on_event(&app, event);
    assert(prompts == 3 && fixes == (1U << BatteryDoctorIndexHeapTrace));
    puts("Battery Doctor cancellation and GPIO power confirmation passed");
}
""")
