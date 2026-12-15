/* Copyright 2020-2025 Espressif Systems (Shanghai) CO LTD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// Flipper Renewed: ESP Backup talks to the chip's ROM loader only, so the generated flasher
// stub images (half a megabyte of source) are left out. esp_loader_connect_with_stub() must not
// be called with this file.

#include "esp_stubs.h"

static bool stub_running = false;

bool esp_stub_get_running(void)
{
    return stub_running;
}

void esp_stub_set_running(bool stub_status)
{
    stub_running = stub_status;
}

const esp_stub_t esp_stub[ESP_MAX_CHIP] = {0};