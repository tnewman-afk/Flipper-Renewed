#pragma once
/* Every BadBT profile with the devices it has paired with, newest first under each, then rows
 * to make a new profile or import one. */

#include <gui/view.h>
#include "../helpers/bad_bt_devices.h"
#include "../helpers/bad_bt_profile_list.h"

/* row_device values that are not devices */
#define BAD_BT_ROW_PROFILE     (-1)
#define BAD_BT_ROW_NEW_PROFILE (-2)
#define BAD_BT_ROW_IMPORT      (-3)

typedef struct BadBtDevicesView BadBtDevicesView;

typedef enum {
    BadBtDevicesActionChoose, /**< OK: use this profile (a device chooses the profile it paired with) */
    BadBtDevicesActionOptions, /**< Right: rename or forget */
} BadBtDevicesAction;

/** row_profile is the profile id of the row; row_device is a device index or a BAD_BT_ROW_ value */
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

/** Rebuild the rows. active_profile is an id; connected is the device index on the current
 *  connection or -1. Keeps the selection on the same row. */
void bad_bt_devices_view_update(
    BadBtDevicesView* view,
    const BadBtDevices* devices,
    const BadBtProfileList* profiles,
    uint8_t active_profile,
    int connected,
    uint32_t now);

/** Put the selection on a device, or a profile with BAD_BT_ROW_PROFILE */
void bad_bt_devices_view_select(BadBtDevicesView* view, uint8_t profile, int device);
