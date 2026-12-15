#pragma once
/* CTAP 2.0 authenticator: getInfo, makeCredential, getAssertion and reset.
 *
 * User verification is built in: the person enters the Flipper's PIN on the Flipper itself,
 * so no PIN protocol runs over USB. Credentials created through U2F stay usable: their key
 * handles are accepted in allow lists. The caller supplies the device key, a counter, the
 * passkey list and the person (ask), which keeps this file free of hardware. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "passkeys.h"

#define CTAP2_OK                        0x00
#define CTAP1_ERR_INVALID_COMMAND       0x01
#define CTAP1_ERR_INVALID_LENGTH        0x03
#define CTAP2_ERR_CBOR_UNEXPECTED_TYPE  0x11
#define CTAP2_ERR_INVALID_CBOR          0x12
#define CTAP2_ERR_MISSING_PARAMETER     0x14
#define CTAP2_ERR_CREDENTIAL_EXCLUDED   0x19
#define CTAP2_ERR_UNSUPPORTED_ALGORITHM 0x26
#define CTAP2_ERR_OPERATION_DENIED      0x27
#define CTAP2_ERR_KEY_STORE_FULL        0x28
#define CTAP2_ERR_UNSUPPORTED_OPTION    0x2B
#define CTAP2_ERR_INVALID_OPTION        0x2C
#define CTAP2_ERR_KEEPALIVE_CANCEL      0x2D
#define CTAP2_ERR_NO_CREDENTIALS        0x2E
#define CTAP2_ERR_USER_ACTION_TIMEOUT   0x2F
#define CTAP2_ERR_NOT_ALLOWED           0x30
#define CTAP2_ERR_PIN_AUTH_INVALID      0x33
#define CTAP2_ERR_PIN_NOT_SET           0x35
#define CTAP1_ERR_OTHER                 0x7F

#define CTAP2_CMD_MAKE_CREDENTIAL    0x01
#define CTAP2_CMD_GET_ASSERTION      0x02
#define CTAP2_CMD_GET_INFO           0x04
#define CTAP2_CMD_CLIENT_PIN         0x06
#define CTAP2_CMD_RESET              0x07
#define CTAP2_CMD_GET_NEXT_ASSERTION 0x08

#define CTAP2_MAX_MSG_SIZE    1200
#define CTAP2_ACCOUNTS_MAX    PASSKEYS_MAX
#define CTAP2_CREDENTIAL_SIZE 49

typedef enum {
    CtapAskRegister, /**< A site wants to create a key or passkey */
    CtapAskSignIn, /**< A site wants a signature to sign in */
    CtapAskTouch, /**< The computer asks which key to use */
    CtapAskReset, /**< Forget every key and passkey */
} CtapAskKind;

typedef struct {
    CtapAskKind kind;
    const char* rp_id; /**< site, NUL-terminated */
    const char* user_name; /**< account, or NULL when the key does not know it */
    bool passkey; /**< Register: the site wants a passkey stored on the Flipper */
    bool need_uv; /**< the person must enter the Flipper PIN */
    const char* accounts[CTAP2_ACCOUNTS_MAX]; /**< several passkeys for the site: pick one */
    size_t account_count;
} CtapAsk;

typedef enum {
    CtapAnswerYes,
    CtapAnswerNo,
    CtapAnswerTimeout,
    CtapAnswerCancelled,
} CtapAnswerKind;

typedef struct {
    CtapAnswerKind kind;
    bool verified; /**< the PIN was entered correctly */
    size_t chosen; /**< account picked from CtapAsk.accounts */
} CtapAnswer;

typedef struct {
    void* context;
    /** Show the request and wait for the person; may take up to a timeout */
    CtapAnswer (*ask)(void* context, const CtapAsk* ask);
    void (*random)(void* context, uint8_t* out, size_t len);
    /** Increment, persist and return the signature counter */
    bool (*counter_next)(void* context, uint32_t* value);
    /** Persist the passkey list after a change */
    bool (*passkeys_changed)(void* context);
    /** Forget everything: a new device key, no passkeys */
    bool (*reset)(void* context);
    const uint8_t* device_key; /**< 32 bytes, also used by U2F */
    PasskeyList* passkeys;
    bool uv_configured; /**< a Flipper PIN is set */
    uint32_t now; /**< UNIX time, for passkey creation dates */
} CtapPlatform;

/** Handle a CTAPHID_CBOR request (command byte + CBOR). Writes the status byte and any CBOR
 *  response to resp and returns its length, at least 1. */
size_t ctap2_handle(
    const CtapPlatform* platform,
    const uint8_t* req,
    size_t req_len,
    uint8_t* resp,
    size_t resp_cap);

/** AAGUID reported by getInfo and in new credentials */
extern const uint8_t ctap2_aaguid[16];
