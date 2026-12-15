#pragma once
/* Every BadBT profile with the devices it has paired with, newest first under each. */

#include <gui/view.h>
#include "../helpers/bad_bt_devices.h"

#define BAD_BT_PROFILE_COUNT     5
#define BAD_BT_PROFILE_LABEL_LEN 24

typedef struct BadBtDevicesView BadBtDevicesView;

typedef enum {
    BadBtDevicesActionChoose, /**< OK: use this profile (a device chooses the profile it paired with) */
    BadBtDevicesActionOptions, /**< Right: rename or forget */
} BadBtDevicesAction;

/** row_profile is the profile of the row; row_device is a device index or -1 for the profile */
typedef void (*BadBtDevicesCallback)(
    BadBtDevicesAction action,
    uint8_t row_profile,
    int row_device,
    void* context);

BadBtDevicesView* bad_bt_devices_view_alloc(void);
void bad_bt_devices_view_free(BadBtDevicesView* view);
View* bad_bt_devices_view_get_view(BadBtDevicesView* view);
void bad_bt_devices_view_set_callback(
    BadBtDevicesView* view,
    BadBtDevicesCallback callback,
    void* context);

/** Rebuild the rows. profile_labels are the profiles' Bluetooth names; connected is the
 *  device index on the current connection or -1. Keeps the selection on the same row kind. */
void bad_bt_devices_view_update(
    BadBtDevicesView* view,
    const BadBtDevices* devices,
    const char profile_labels[BAD_BT_PROFILE_COUNT][BAD_BT_PROFILE_LABEL_LEN],
    uint8_t active_profile,
    int connected,
    uint32_t now);

/** Put the selection on a device (or a profile with device -1) */
void bad_bt_devices_view_select(BadBtDevicesView* view, uint8_t profile, int device);
