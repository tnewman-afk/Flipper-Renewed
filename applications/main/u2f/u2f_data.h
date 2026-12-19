#pragma once
/* Where Flipkey keeps its data. Shared with Archive and the boot migration.
 * U2F keeps the long-standing /ext/u2f layout so existing registrations keep working. */

#include <storage/storage.h>

#define U2F_DATA_FOLDER   EXT_PATH("u2f")
#define U2F_ASSETS_FOLDER U2F_DATA_FOLDER "/assets"
#define U2F_CERT_FILE     U2F_ASSETS_FOLDER "/cert.der"
#define U2F_CERT_KEY_FILE U2F_ASSETS_FOLDER "/cert_key.u2f"
#define U2F_KEY_FILE      U2F_DATA_FOLDER "/key.u2f"
#define U2F_CNT_FILE      U2F_DATA_FOLDER "/cnt.u2f"
/* Passkeys saved by the earlier Security Key app. Flipkey leaves this file alone. */
#define U2F_PASSKEY_FILE  U2F_DATA_FOLDER "/passkeys.u2f"

/* Passkeys, PIN and settings */
#define FLIPKEY_DATA_FOLDER EXT_PATH("apps_data/flipkey")
