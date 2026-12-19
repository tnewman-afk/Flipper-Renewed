#pragma once

#include <gui/view.h>
#include "../helpers/bad_bt_devices.h"
#include "../helpers/bad_bt_profile_list.h"

View* bad_bt_dashboard_alloc(void);

void bad_bt_dashboard_update(
    View* view,
    const BadBtProfile* profile,
    uint8_t number,
    const BadBtDevices* devices,
    bool linked,
    int connected,
    uint8_t position,
    uint32_t now,
    const char* shortcut);
