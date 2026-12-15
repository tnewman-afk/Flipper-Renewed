#pragma once
/* The display glue writes these pins; on the host they go nowhere. */
#include <stddef.h>
#include <stdint.h>

typedef enum {
    InputKeyUp,
    InputKeyDown,
    InputKeyRight,
    InputKeyLeft,
    InputKeyOk,
    InputKeyBack,
    InputKeyMAX,
} InputKey;

typedef struct {
    int unused;
} GpioPin;
typedef struct {
    int unused;
} FuriHalSpiBusHandle;
extern const GpioPin gpio_display_rst_n;
extern const GpioPin gpio_display_di;
extern FuriHalSpiBusHandle furi_hal_spi_bus_handle_display;
void furi_hal_gpio_write(const GpioPin* pin, int value);
void furi_hal_spi_acquire(FuriHalSpiBusHandle* handle);
void furi_hal_spi_release(FuriHalSpiBusHandle* handle);
int furi_hal_spi_bus_tx(
    FuriHalSpiBusHandle* handle,
    const uint8_t* buffer,
    size_t size,
    uint32_t timeout);
