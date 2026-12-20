"""Check Microsoft Swift Pair advertising and scan-response payload fitting in targets/f7/ble_glue/gap.c."""
from host import section, exercise

GAP = "targets/f7/ble_glue/gap.c"

exercise(r"""
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define AD_TYPE_SHORTENED_LOCAL_NAME 0x08U
#define AD_TYPE_COMPLETE_LOCAL_NAME  0x09U
""" + section(GAP, "#define GAP_ADV_MAX_DATA_LEN 31U", "static void gap_advertise_start(")
    + r"""
int main(void) {
    uint8_t out[GAP_ADV_MAX_DATA_LEN];
    const size_t hid_uuid_len = 3; // AD_TYPE_16_BIT_SERV_UUID + 0x1812
    const uint16_t kbd_appearance = 0x03C1;

    // Short name fits completely in ADV_IND alongside Flags(3) + UUID(4) + Appearance(4) + SwiftPair(7)
    size_t len = gap_swift_pair_name_ad("BadBT", hid_uuid_len, kbd_appearance, out);
    assert(len == 7);
    assert(out[0] == 6 && out[1] == AD_TYPE_COMPLETE_LOCAL_NAME);
    assert(memcmp(out + 2, "BadBT", 5) == 0);
    assert(3 + (1 + hid_uuid_len) + 4 + 7 + len == 25);

    // Exact 11-character name fits completely at 31 bytes
    len = gap_swift_pair_name_ad("BadBT 12345", hid_uuid_len, kbd_appearance, out);
    assert(len == 13);
    assert(out[0] == 12 && out[1] == AD_TYPE_COMPLETE_LOCAL_NAME);
    assert(memcmp(out + 2, "BadBT 12345", 11) == 0);
    assert(3 + (1 + hid_uuid_len) + 4 + 7 + len == 31);

    // Longer name uses Shortened Local Name (11 chars) in ADV_IND and full Complete Name in SCAN_RSP
    len = gap_swift_pair_name_ad("BadBT Flipper", hid_uuid_len, kbd_appearance, out);
    assert(len == 13);
    assert(out[0] == 12 && out[1] == AD_TYPE_SHORTENED_LOCAL_NAME);
    assert(memcmp(out + 2, "BadBT Flipp", 11) == 0);
    assert(3 + (1 + hid_uuid_len) + 4 + 7 + len == 31);

    len = gap_complete_name_ad("BadBT Flipper", out);
    assert(len == 15);
    assert(out[0] == 14 && out[1] == AD_TYPE_COMPLETE_LOCAL_NAME);
    assert(memcmp(out + 2, "BadBT Flipper", 13) == 0);

    // Empty name emits no AD record
    assert(gap_swift_pair_name_ad("", hid_uuid_len, kbd_appearance, out) == 0);
    assert(gap_complete_name_ad("", out) == 0);

    // 128-bit UUID (17 bytes) leaves only 3 bytes without appearance (1 char), 0 bytes with appearance
    len = gap_swift_pair_name_ad("Flipper", 17, 0, out);
    assert(len == 3 && out[0] == 2 && out[1] == AD_TYPE_SHORTENED_LOCAL_NAME && out[2] == 'F');
    assert(3 + 18 + 7 + len == 31);
    assert(gap_swift_pair_name_ad("Flipper", 17, kbd_appearance, out) == 0);

    // Overlong name in SCAN_RSP is clamped cleanly to 29 characters (31 bytes total)
    len = gap_complete_name_ad("0123456789012345678901234567890123456789", out);
    assert(len == 31 && out[0] == 30 && out[1] == AD_TYPE_COMPLETE_LOCAL_NAME);

    puts("Swift Pair advertising and scan-response packing passed");
}
""")
