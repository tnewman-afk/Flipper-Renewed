/* Single-threaded stand-ins for the RTOS, HAL and settings that the GUI code reads. */
#include <furi.h>
#include <furi_hal.h>
#include <gui/icon_i.h>
#include <momentum/asset_packs_i.h>
#include <momentum/settings.h>

void* host_malloc_zeroed(size_t size) {
    return calloc(1, size);
}

HostState host_state = {
    .now = {.hour = 9, .minute = 41, .second = 0, .day = 15, .month = 12, .year = 2026, .weekday = 2},
    .battery_pct = 82,
    .charging = false,
    .otg = false,
    .rtc_flags = 0,
    .tick = 0,
};

MomentumSettings momentum_settings = {
    .asset_pack = "",
    .anim_speed = 100,
    .menu_style = MenuStyleDsi,
    .battery_icon = BatteryIconBarPercent,
    .status_icons = true,
    .bar_borders = true,
    .popup_overlay = true,
    .midnight_format_00 = true,
    .lockscreen_time = true,
    .lockscreen_date = true,
    .lockscreen_statusbar = true,
    .lockscreen_prompt = true,
};

AssetPacks* asset_packs = NULL;

const Icon* asset_packs_swap_icon(const Icon* requested) {
    return requested;
}

AssetIconInfo asset_packs_icon_info(const Icon* original) {
    return (AssetIconInfo){
        .width = original->width,
        .height = original->height,
        .frame_count = original->frame_count,
        .frame_rate = original->frame_rate,
        .replaced = false,
    };
}

/* u8g2 references these from PBM/XBM capture and UTF-8 kerning paths the GUI never takes. */
#include <u8g2.h>
uint8_t u8g2_GetKerning(u8g2_t* u8g2, u8g2_kerning_t* kerning, uint16_t e1, uint16_t e2) {
    (void)u8g2, (void)kerning, (void)e1, (void)e2;
    return 0;
}
uint8_t u8g2_GetKerningByTable(u8g2_t* u8g2, const uint16_t* kt, uint16_t e1, uint16_t e2) {
    (void)u8g2, (void)kt, (void)e1, (void)e2;
    return 0;
}
uint8_t u8x8_capture_get_pixel_1(uint16_t x, uint16_t y, uint8_t* dest_ptr, uint8_t tile_width) {
    (void)x, (void)y, (void)dest_ptr, (void)tile_width;
    return 0;
}
uint8_t u8x8_capture_get_pixel_2(uint16_t x, uint16_t y, uint8_t* dest_ptr, uint8_t tile_width) {
    (void)x, (void)y, (void)dest_ptr, (void)tile_width;
    return 0;
}
void u8x8_capture_write_pbm_pre(uint8_t tile_width, uint8_t tile_height, void (*out)(const char* s)) {
    (void)tile_width, (void)tile_height, (void)out;
}
void u8x8_capture_write_pbm_buffer(
    uint8_t* buffer,
    uint8_t tile_width,
    uint8_t tile_height,
    uint8_t (*get_pixel)(uint16_t x, uint16_t y, uint8_t* dest_ptr, uint8_t tile_width),
    void (*out)(const char* s)) {
    (void)buffer, (void)tile_width, (void)tile_height, (void)get_pixel, (void)out;
}
void u8x8_capture_write_xbm_pre(uint8_t tile_width, uint8_t tile_height, void (*out)(const char* s)) {
    (void)tile_width, (void)tile_height, (void)out;
}
void u8x8_capture_write_xbm_buffer(
    uint8_t* buffer,
    uint8_t tile_width,
    uint8_t tile_height,
    uint8_t (*get_pixel)(uint16_t x, uint16_t y, uint8_t* dest_ptr, uint8_t tile_width),
    void (*out)(const char* s)) {
    (void)buffer, (void)tile_width, (void)tile_height, (void)get_pixel, (void)out;
}

void host_crash(const char* expr, const char* file, int line) {
    fprintf(stderr, "furi_check failed: %s at %s:%d\n", expr, file, line);
    exit(2);
}

struct FuriMutex {
    int locked;
};

FuriMutex* furi_mutex_alloc(FuriMutexType type) {
    (void)type;
    return calloc(1, sizeof(FuriMutex));
}

void furi_mutex_free(FuriMutex* mutex) {
    free(mutex);
}

FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout) {
    (void)timeout;
    mutex->locked++;
    return FuriStatusOk;
}

FuriStatus furi_mutex_release(FuriMutex* mutex) {
    mutex->locked--;
    return FuriStatusOk;
}

struct FuriTimer {
    FuriTimerCallback callback;
    void* context;
    bool running;
};

FuriTimer* furi_timer_alloc(FuriTimerCallback func, FuriTimerType type, void* context) {
    (void)type;
    FuriTimer* timer = calloc(1, sizeof(FuriTimer));
    timer->callback = func;
    timer->context = context;
    return timer;
}

void furi_timer_free(FuriTimer* instance) {
    free(instance);
}

FuriStatus furi_timer_start(FuriTimer* instance, uint32_t ticks) {
    (void)ticks;
    instance->running = true;
    return FuriStatusOk;
}

FuriStatus furi_timer_stop(FuriTimer* instance) {
    instance->running = false;
    return FuriStatusOk;
}

uint32_t furi_timer_is_running(FuriTimer* instance) {
    return instance->running;
}

uint32_t furi_get_tick(void) {
    return host_state.tick;
}

uint32_t furi_kernel_get_tick_frequency(void) {
    return 1000;
}

void furi_delay_ms(uint32_t ms) {
    host_state.tick += ms;
}

void furi_delay_us(uint32_t us) {
    (void)us;
}

size_t memmgr_get_free_heap(void) {
    return 142336;
}

void* furi_record_open(const char* name) {
    (void)name;
    return NULL;
}

void furi_record_close(const char* name) {
    (void)name;
}

const char* furi_hal_version_get_name_ptr(void) {
    return "Rnwd";
}

FuriHalVersionDisplay furi_hal_version_get_hw_display(void) {
    return FuriHalVersionDisplayErc;
}

void furi_hal_rtc_get_datetime(DateTime* datetime) {
    *datetime = host_state.now;
}

bool furi_hal_rtc_is_flag_set(FuriHalRtcFlag flag) {
    return host_state.rtc_flags & flag;
}

uint8_t furi_hal_power_get_pct(void) {
    return host_state.battery_pct;
}

bool furi_hal_power_is_charging(void) {
    return host_state.charging;
}

bool furi_hal_power_is_charging_done(void) {
    return false;
}

bool furi_hal_power_is_otg_enabled(void) {
    return host_state.otg;
}

void furi_hal_random_fill_buf(uint8_t* buf, uint32_t len) {
    for(uint32_t i = 0; i < len; i++)
        buf[i] = (uint8_t)(i * 37 + 11);
}

uint32_t furi_hal_random_get(void) {
    return 0x2545F491;
}

const GpioPin gpio_display_rst_n;
const GpioPin gpio_display_di;
FuriHalSpiBusHandle furi_hal_spi_bus_handle_display;

void furi_hal_gpio_write(const GpioPin* pin, int value) {
    (void)pin;
    (void)value;
}

void furi_hal_spi_acquire(FuriHalSpiBusHandle* handle) {
    (void)handle;
}

void furi_hal_spi_release(FuriHalSpiBusHandle* handle) {
    (void)handle;
}

int furi_hal_spi_bus_tx(
    FuriHalSpiBusHandle* handle,
    const uint8_t* buffer,
    size_t size,
    uint32_t timeout) {
    (void)handle;
    (void)buffer;
    (void)size;
    (void)timeout;
    return 1;
}
