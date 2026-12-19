#pragma once
#include <stdbool.h>
#include "../bad_usb_app.h"

void bad_bt_presets_open(BadUsbApp* app, bool direct);
void bad_bt_presets_link(BadUsbApp* app, bool linked);
void bad_bt_presets_close(BadUsbApp* app);
