/* BadBT Devices view, real view and list code, driven by key presses. */
#include "host_scene.h"
#include "host_view.h"
#include "applications/main/bad_usb/helpers/bad_bt_devices.c"
#include "applications/main/bad_usb/views/bad_bt_devices_view.c"

#define DAY 86400U

static const char labels[BAD_BT_PROFILE_COUNT][BAD_BT_PROFILE_LABEL_LEN] = {
    "BadBT Rnwd",
    "BadBT P2 Rnwd",
    "Keyboard K380",
    "BadBT P4 Rnwd",
    "BadBT P5 Rnwd",
};

static BadBtDevicesView* fixture(BadBtDevices* devices, uint32_t now) {
    static BadBtDevicesView* view = NULL;
    memset(devices, 0, sizeof(*devices));
    const uint8_t laptop[6] = {1, 2, 3, 4, 5, 0xC6};
    const uint8_t phone[6] = {9, 8, 7, 6, 5, 0xD4};
    const uint8_t mac[6] = {7, 7, 7, 7, 7, 0x00};
    const uint8_t tv[6] = {3, 3, 3, 3, 3, 0x40};
    bad_bt_devices_seen(devices, 0, laptop, now - 2 * DAY);
    bad_bt_devices_seen(devices, 0, phone, now - 3 * 3600);
    bad_bt_devices_seen(devices, 2, mac, now - 40 * DAY);
    bad_bt_devices_seen(devices, 2, tv, now - 70);
    strcpy(devices->devices[0].name, "Work laptop");
    strcpy(devices->devices[1].name, "Thomas iPhone 15 Pro Max");
    strcpy(devices->devices[2].name, "Mac mini");
    if(!view) view = bad_bt_devices_view_alloc();
    return view;
}

static char last[48];
static void on_action(BadBtDevicesAction action, uint8_t profile, int device, void* context) {
    (void)context;
    snprintf(last, sizeof(last), "%s P%u device %d", action ? "options" : "choose", profile + 1, device);
}

HOST_SCENE(badbt_devices, 6) {
    BadBtDevices devices;
    const uint32_t now = 1765800000;
    BadBtDevicesView* view = fixture(&devices, now);
    View* v = bad_bt_devices_view_get_view(view);
    bad_bt_devices_view_set_callback(view, on_action, NULL);
    last[0] = '\0';
    switch(state) {
    case 0: /* P1 in use, its phone connected */
        bad_bt_devices_view_update(view, &devices, labels, 0, 1, now);
        bad_bt_devices_view_select(view, 0, -1);
        break;
    case 1: /* Down to the long-named phone */
        bad_bt_devices_view_update(view, &devices, labels, 0, 1, now);
        bad_bt_devices_view_select(view, 0, -1);
        host_view_press(v, InputKeyDown);
        host_view_press(v, InputKeyDown);
        break;
    case 2: /* Scrolled to P3's devices, OK picks the Mac */
        bad_bt_devices_view_update(view, &devices, labels, 0, -1, now);
        bad_bt_devices_view_select(view, 0, -1);
        for(int i = 0; i < 5; i++)
            host_view_press(v, InputKeyDown);
        host_view_press(v, InputKeyOk);
        break;
    case 3: /* Up from the top wraps to the last profile; Right asks for options */
        bad_bt_devices_view_update(view, &devices, labels, 2, 3, now);
        bad_bt_devices_view_select(view, 0, -1);
        host_view_press(v, InputKeyUp);
        host_view_press(v, InputKeyRight);
        break;
    case 4: /* Nothing paired yet */
        memset(&devices, 0, sizeof(devices));
        bad_bt_devices_view_update(view, &devices, labels, 0, -1, now);
        bad_bt_devices_view_select(view, 0, -1);
        break;
    default: /* P3 in use and its TV linked */
        bad_bt_devices_view_update(view, &devices, labels, 2, 3, now);
        bad_bt_devices_view_select(view, 2, 3);
        break;
    }
    host_view_draw(v, canvas);
    if(last[0]) fprintf(stderr, "state %d: %s\n", state, last);
}
