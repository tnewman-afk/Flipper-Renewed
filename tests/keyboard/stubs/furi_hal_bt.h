#pragma once
#include <stdint.h>
#include <stdbool.h>
void furi_hal_bt_nvm_sram_sem_acquire(void);
void furi_hal_bt_nvm_sram_sem_release(void);
void furi_hal_bt_get_key_storage_buff(uint8_t** buffer, uint16_t* size);
bool furi_hal_bt_is_active(void);
void furi_hal_bt_stop_advertising(void);
void furi_hal_bt_start_advertising(void);
bool furi_hal_bt_clear_white_list(void);
