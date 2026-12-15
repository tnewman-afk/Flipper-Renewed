#include "ctap2.h"
#include "cbor.h"
#include "fido_keys.h"

#include <string.h>

// 5ed3a0f0-2c6b-4d8e-9a71-52454e455744: Flipper Renewed security key ("RENEWD")
const uint8_t ctap2_aaguid[16] =
    {0x5e, 0xd3, 0xa0, 0xf0, 0x2c, 0x6b, 0x4d, 0x8e, 0x9a, 0x71, 0x52, 0x45, 0x4e, 0x45, 0x57, 0x44};

#define CRED_VERSION     0x52 // first byte of every credential id this key makes
#define RESIDENT_VERSION 0x53
#define LABEL_RESIDENT   'P'
#define LABEL_KEY        'R' // private key = HMAC(device key, 'R' | rp hash | nonce)
#define LABEL_TAG        'T' // id tag = HMAC(device key, 'T' | rp hash | nonce), first 16 bytes
#define TAG_LEN          16

#define FLAG_UP 0x01
#define FLAG_UV 0x04
#define FLAG_AT 0x40

#define U2F_HANDLE_LEN 64

#define AUTH_DATA_MAX (37 + 16 + 2 + CTAP2_CREDENTIAL_SIZE + 77)

typedef struct {
    uint8_t priv[FIDO_KEY_SIZE];
    uint8_t id[U2F_HANDLE_LEN];
    size_t id_len;
    int passkey; // index into the passkey list, -1 when the key keeps nothing about it
} Credential;

static bool ct_equal(const uint8_t* a, const uint8_t* b, size_t len) {
    uint8_t diff = 0;
    for(size_t i = 0; i < len; i++)
        diff |= a[i] ^ b[i];
    return diff == 0;
}

static bool derive(
    const CtapPlatform* p,
    uint8_t label,
    const uint8_t rp[PASSKEY_HASH_LEN],
    const uint8_t nonce[PASSKEY_NONCE_LEN],
    uint8_t out[FIDO_HASH_SIZE]) {
    const uint8_t* parts[] = {&label, rp, nonce};
    const size_t lens[] = {1, PASSKEY_HASH_LEN, PASSKEY_NONCE_LEN};
    return fido_hmac(p->device_key, 3, parts, lens, out);
}

static bool credential_id(
    const CtapPlatform* p,
    const uint8_t rp[PASSKEY_HASH_LEN],
    const uint8_t nonce[PASSKEY_NONCE_LEN],
    bool resident,
    uint8_t id[CTAP2_CREDENTIAL_SIZE]) {
    uint8_t mac[FIDO_HASH_SIZE];
    id[0] = resident ? RESIDENT_VERSION : CRED_VERSION;
    memcpy(id + 1, nonce, PASSKEY_NONCE_LEN);
    if(!derive(p, resident ? LABEL_RESIDENT : LABEL_TAG, rp, nonce, mac)) return false;
    memcpy(id + 1 + PASSKEY_NONCE_LEN, mac, TAG_LEN);
    return true;
}

// Is this credential id one of ours for this site? Fills the private key if so.
static bool credential_match(
    const CtapPlatform* p,
    const uint8_t rp[PASSKEY_HASH_LEN],
    const uint8_t* id,
    size_t len,
    Credential* out) {
    if(len == CTAP2_CREDENTIAL_SIZE && (id[0] == CRED_VERSION || id[0] == RESIDENT_VERSION)) {
        uint8_t mac[FIDO_HASH_SIZE];
        if(!derive(p, id[0] == RESIDENT_VERSION ? LABEL_RESIDENT : LABEL_TAG, rp, id + 1, mac))
            return false;
        if(!ct_equal(mac, id + 1 + PASSKEY_NONCE_LEN, TAG_LEN)) return false;
        if(!derive(p, LABEL_KEY, rp, id + 1, out->priv)) return false;
        out->passkey = passkeys_find(p->passkeys, rp, id + 1);
        if(id[0] == RESIDENT_VERSION && out->passkey < 0) return false;
    } else if(len == U2F_HANDLE_LEN) {
        // A U2F key handle (u2f.c): private = HMAC(key, app id | nonce), handle hash
        // = HMAC(key, private | app id), and WebAuthn's app id is the rp id hash
        const uint8_t* nonce = id + 32;
        const uint8_t* key_parts[] = {rp, nonce};
        const size_t key_lens[] = {32, 32};
        if(!fido_hmac(p->device_key, 2, key_parts, key_lens, out->priv)) return false;
        uint8_t check[FIDO_HASH_SIZE];
        const uint8_t* check_parts[] = {out->priv, rp};
        if(!fido_hmac(p->device_key, 2, check_parts, key_lens, check)) return false;
        if(!ct_equal(check, id, 32)) return false;
        out->passkey = -1;
    } else {
        return false;
    }
    memcpy(out->id, id, len);
    out->id_len = len;
    return true;
}

static uint8_t ask(const CtapPlatform* p, const CtapAsk* request, CtapAnswer* answer) {
    *answer = p->ask(p->context, request);
    switch(answer->kind) {
    case CtapAnswerYes:
        return request->need_uv && !answer->verified ? CTAP2_ERR_OPERATION_DENIED : CTAP2_OK;
    case CtapAnswerNo:
        return CTAP2_ERR_OPERATION_DENIED;
    case CtapAnswerTimeout:
        return CTAP2_ERR_USER_ACTION_TIMEOUT;
    default:
        return CTAP2_ERR_KEEPALIVE_CANCEL;
    }
}

// A zero-length pinAuth asks the person to touch the key they mean to use (CTAP 2.0 5.1)
static uint8_t touch_to_select(const CtapPlatform* p) {
    CtapAsk request = {.kind = CtapAskTouch, .rp_id = ""};
    CtapAnswer answer;
    const uint8_t status = ask(p, &request, &answer);
    return status == CTAP2_OK ? CTAP2_ERR_PIN_NOT_SET : status;
}

static void put_cose_key(CborWriter* w, const uint8_t x[32], const uint8_t y[32]) {
    cbor_put_map(w, 5);
    cbor_put_int(w, 1); // kty
    cbor_put_int(w, 2); // EC2
    cbor_put_int(w, 3); // alg
    cbor_put_int(w, -7); // ES256
    cbor_put_int(w, -1); // crv
    cbor_put_int(w, 1); // P-256
    cbor_put_int(w, -2);
    cbor_put_bytes(w, x, 32);
    cbor_put_int(w, -3);
    cbor_put_bytes(w, y, 32);
}

static size_t auth_data_head(
    uint8_t* out,
    const uint8_t rp[PASSKEY_HASH_LEN],
    uint8_t flags,
    uint32_t counter) {
    memcpy(out, rp, PASSKEY_HASH_LEN);
    out[32] = flags;
    out[33] = counter >> 24;
    out[34] = counter >> 16;
    out[35] = counter >> 8;
    out[36] = counter;
    return 37;
}

// Signature over authData followed by clientDataHash; auth must have 32 bytes spare
static size_t sign_auth(
    const CtapPlatform* p,
    const uint8_t priv[FIDO_KEY_SIZE],
    uint8_t* auth,
    size_t auth_len,
    const uint8_t client_data_hash[32],
    uint8_t sig[FIDO_SIG_DER_MAX]) {
    uint8_t hash[FIDO_HASH_SIZE];
    memcpy(auth + auth_len, client_data_hash, 32);
    fido_sha256(auth, auth_len + 32, hash);
    return fido_sign(priv, hash, sig, p->random, p->context);
}

// Reads a text-keyed map entry key, or reports a malformed one
static bool get_key(CborReader* r, const char** key, size_t* len) {
    return cbor_get_text(r, key, len);
}

/********************************** getInfo **********************************/

static uint8_t get_info(const CtapPlatform* p, CborWriter* w) {
    cbor_put_map(w, 4);
    cbor_put_int(w, 1);
    cbor_put_array(w, 2);
    cbor_put_cstr(w, "U2F_V2");
    cbor_put_cstr(w, "FIDO_2_0");
    cbor_put_int(w, 3);
    cbor_put_bytes(w, ctap2_aaguid, sizeof(ctap2_aaguid));
    cbor_put_int(w, 4);
    // Built-in user verification is the Flipper PIN, advertised once one is set
    cbor_put_map(w, p->uv_configured ? 4 : 3);
    cbor_put_cstr(w, "rk");
    cbor_put_bool(w, true);
    cbor_put_cstr(w, "up");
    cbor_put_bool(w, true);
    if(p->uv_configured) {
        cbor_put_cstr(w, "uv");
        cbor_put_bool(w, true);
    }
    cbor_put_cstr(w, "plat");
    cbor_put_bool(w, false);
    cbor_put_int(w, 5);
    cbor_put_uint(w, CTAP2_MAX_MSG_SIZE);
    return CTAP2_OK;
}

/****************************** makeCredential ********************************/

typedef struct {
    const uint8_t* client_data_hash;
    const char* rp_id;
    size_t rp_id_len;
    const uint8_t* user_id;
    size_t user_id_len;
    const char* user_name;
    size_t user_name_len;
    const char* display_name;
    size_t display_name_len;
    bool have_params;
    bool es256;
    bool have_exclude;
    CborReader exclude;
    size_t exclude_count;
    bool rk;
    bool uv;
    bool up_false;
    bool have_pin_auth;
    size_t pin_auth_len;
} MakeCredential;

static uint8_t parse_options(CborReader* r, bool* rk, bool* uv, bool* up, bool* up_given) {
    size_t n;
    if(!cbor_get_map(r, &n)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
    for(size_t i = 0; i < n; i++) {
        const char* key;
        size_t len;
        bool value;
        if(!get_key(r, &key, &len)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
        if(!cbor_get_bool(r, &value)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
        if(cbor_text_is(key, len, "rk")) {
            *rk = value;
        } else if(cbor_text_is(key, len, "uv")) {
            *uv = value;
        } else if(cbor_text_is(key, len, "up")) {
            *up = value;
            *up_given = true;
        }
    }
    return CTAP2_OK;
}

static uint8_t parse_make_credential(CborReader* r, MakeCredential* mc) {
    size_t n;
    memset(mc, 0, sizeof(*mc));
    if(!cbor_get_map(r, &n)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
    for(size_t i = 0; i < n; i++) {
        int64_t key;
        size_t len, m;
        if(!cbor_get_int(r, &key)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
        switch(key) {
        case 1:
            if(!cbor_get_bytes(r, &mc->client_data_hash, &len))
                return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            if(len != 32) return CTAP1_ERR_INVALID_LENGTH;
            break;
        case 2:
            if(!cbor_get_map(r, &m)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            for(size_t j = 0; j < m; j++) {
                const char* k;
                size_t kl;
                if(!get_key(r, &k, &kl)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                if(cbor_text_is(k, kl, "id")) {
                    if(!cbor_get_text(r, &mc->rp_id, &mc->rp_id_len))
                        return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                } else if(!cbor_skip(r)) {
                    return CTAP2_ERR_INVALID_CBOR;
                }
            }
            break;
        case 3:
            if(!cbor_get_map(r, &m)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            for(size_t j = 0; j < m; j++) {
                const char* k;
                size_t kl;
                if(!get_key(r, &k, &kl)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                if(cbor_text_is(k, kl, "id")) {
                    if(!cbor_get_bytes(r, &mc->user_id, &mc->user_id_len))
                        return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                    if(mc->user_id_len > PASSKEY_USER_ID_MAX) return CTAP1_ERR_INVALID_LENGTH;
                } else if(cbor_text_is(k, kl, "name")) {
                    if(!cbor_get_text(r, &mc->user_name, &mc->user_name_len))
                        return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                } else if(cbor_text_is(k, kl, "displayName")) {
                    if(!cbor_get_text(r, &mc->display_name, &mc->display_name_len))
                        return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                } else if(!cbor_skip(r)) {
                    return CTAP2_ERR_INVALID_CBOR;
                }
            }
            break;
        case 4:
            if(!cbor_get_array(r, &m)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            mc->have_params = true;
            for(size_t j = 0; j < m; j++) {
                size_t fields;
                int64_t alg = 0;
                bool public_key = false;
                if(!cbor_get_map(r, &fields)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                for(size_t f = 0; f < fields; f++) {
                    const char* k;
                    size_t kl;
                    if(!get_key(r, &k, &kl)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                    if(cbor_text_is(k, kl, "alg")) {
                        if(!cbor_get_int(r, &alg)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                    } else if(cbor_text_is(k, kl, "type")) {
                        const char* type;
                        size_t tl;
                        if(!cbor_get_text(r, &type, &tl)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
                        public_key = cbor_text_is(type, tl, "public-key");
                    } else if(!cbor_skip(r)) {
                        return CTAP2_ERR_INVALID_CBOR;
                    }
                }
                if(alg == -7 && public_key) mc->es256 = true;
            }
            break;
        case 5:
            if(!cbor_get_array(r, &mc->exclude_count)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            mc->have_exclude = true;
            mc->exclude = *r; // positioned at the first element
            for(size_t j = 0; j < mc->exclude_count; j++) {
                if(!cbor_skip(r)) return CTAP2_ERR_INVALID_CBOR;
            }
            break;
        case 7: {
            bool up = true, up_given = false;
            const uint8_t status = parse_options(r, &mc->rk, &mc->uv, &up, &up_given);
            if(status != CTAP2_OK) return status;
            mc->up_false = up_given && !up;
            break;
        }
        case 8: {
            const uint8_t* pin_auth;
            if(!cbor_get_bytes(r, &pin_auth, &mc->pin_auth_len))
                return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            mc->have_pin_auth = true;
            break;
        }
        default:
            if(!cbor_skip(r)) return CTAP2_ERR_INVALID_CBOR;
            break;
        }
    }
    if(!mc->client_data_hash || !mc->rp_id || !mc->user_id || !mc->have_params) {
        return CTAP2_ERR_MISSING_PARAMETER;
    }
    return CTAP2_OK;
}

// Credential ids in an excludeList/allowList, one {id, type} map at a time
static bool next_descriptor(CborReader* r, const uint8_t** id, size_t* len) {
    size_t fields;
    *id = NULL;
    if(!cbor_get_map(r, &fields)) return false;
    for(size_t f = 0; f < fields; f++) {
        const char* k;
        size_t kl;
        if(!get_key(r, &k, &kl)) return false;
        if(cbor_text_is(k, kl, "id")) {
            if(!cbor_get_bytes(r, id, len)) return false;
        } else if(!cbor_skip(r)) {
            return false;
        }
    }
    return *id != NULL;
}

// Labels use the actual RP ID. Never accept a hidden suffix after a NUL,
// whitespace or a control code in a USB-supplied domain.
static bool valid_site(const char* site, size_t len) {
    if(!len || len > 253) return false;
    for(size_t i = 0; i < len; ++i) {
        const unsigned char c = site[i];
        if(c <= 0x20 || c >= 0x7f) return false;
    }
    return true;
}

static void site_label(char* text, const char* site, size_t len) {
    if(len >= PASSKEY_RP_LEN) {
        memcpy(text, "...", 3);
        site += len - (PASSKEY_RP_LEN - 4);
        text += 3;
        len = PASSKEY_RP_LEN - 4;
    }
    memcpy(text, site, len);
    text[len] = 0;
}

static uint8_t make_credential(const CtapPlatform* p, CborReader* r, CborWriter* w) {
    MakeCredential mc;
    uint8_t status = parse_make_credential(r, &mc);
    if(status != CTAP2_OK) return status;
    if(!valid_site(mc.rp_id, mc.rp_id_len) || !mc.user_id_len) return CTAP2_ERR_INVALID_CBOR;
    if(mc.have_pin_auth) {
        return mc.pin_auth_len == 0 ? touch_to_select(p) : CTAP2_ERR_PIN_AUTH_INVALID;
    }
    if(!cbor_at_end(r)) return CTAP2_ERR_INVALID_CBOR;
    if(!mc.es256) return CTAP2_ERR_UNSUPPORTED_ALGORITHM;
    if(mc.up_false) return CTAP2_ERR_INVALID_OPTION;
    if(mc.uv && !p->uv_configured) return CTAP2_ERR_UNSUPPORTED_OPTION;

    uint8_t rp[PASSKEY_HASH_LEN];
    fido_sha256((const uint8_t*)mc.rp_id, mc.rp_id_len, rp);
    char rp_text[PASSKEY_RP_LEN], user_text[PASSKEY_NAME_LEN];
    site_label(rp_text, mc.rp_id, mc.rp_id_len);
    if(mc.user_name) {
        passkeys_copy_text(user_text, sizeof(user_text), mc.user_name, mc.user_name_len);
    } else if(mc.display_name) {
        passkeys_copy_text(user_text, sizeof(user_text), mc.display_name, mc.display_name_len);
    } else {
        user_text[0] = '\0';
    }

    CtapAsk request = {
        .kind = CtapAskRegister,
        .rp_id = rp_text,
        .user_name = user_text[0] ? user_text : NULL,
        .passkey = mc.rk,
        .need_uv = mc.uv,
    };
    CtapAnswer answer;

    // Already registered with this key: say so after the person confirms they are here
    for(size_t i = 0; mc.have_exclude && i < mc.exclude_count; i++) {
        const uint8_t* id;
        size_t len;
        Credential found;
        if(!next_descriptor(&mc.exclude, &id, &len)) return CTAP2_ERR_INVALID_CBOR;
        if(credential_match(p, rp, id, len, &found)) {
            request.need_uv = false;
            status = ask(p, &request, &answer);
            return status == CTAP2_OK ? CTAP2_ERR_CREDENTIAL_EXCLUDED : status;
        }
    }

    status = ask(p, &request, &answer);
    if(status != CTAP2_OK) return status;

    uint8_t nonce[PASSKEY_NONCE_LEN];
    Credential cred;
    bool valid = false;
    for(int attempt = 0; attempt < 8 && !valid; attempt++) {
        p->random(p->context, nonce, sizeof(nonce));
        if(!derive(p, LABEL_KEY, rp, nonce, cred.priv)) return CTAP1_ERR_OTHER;
        valid = fido_private_key_valid(cred.priv);
    }
    if(!valid) return CTAP1_ERR_OTHER;
    if(!credential_id(p, rp, nonce, mc.rk, cred.id)) return CTAP1_ERR_OTHER;

    uint32_t counter;
    if(!p->counter_next(p->context, &counter)) return CTAP1_ERR_OTHER;
    uint8_t x[32], y[32];
    if(!fido_public_key(cred.priv, x, y, p->random, p->context)) return CTAP1_ERR_OTHER;

    uint8_t auth[AUTH_DATA_MAX + 32];
    const uint8_t flags = FLAG_UP | FLAG_AT | (answer.verified && mc.uv ? FLAG_UV : 0);
    size_t auth_len = auth_data_head(auth, rp, flags, counter);
    memcpy(auth + auth_len, ctap2_aaguid, sizeof(ctap2_aaguid));
    auth_len += sizeof(ctap2_aaguid);
    auth[auth_len++] = 0;
    auth[auth_len++] = CTAP2_CREDENTIAL_SIZE;
    memcpy(auth + auth_len, cred.id, CTAP2_CREDENTIAL_SIZE);
    auth_len += CTAP2_CREDENTIAL_SIZE;
    CborWriter key_writer;
    cbor_writer_init(&key_writer, auth + auth_len, AUTH_DATA_MAX - auth_len);
    put_cose_key(&key_writer, x, y);
    if(key_writer.overflow) return CTAP1_ERR_OTHER;
    auth_len += key_writer.len;

    // Packed self attestation: signed with the new credential's own key
    uint8_t sig[FIDO_SIG_DER_MAX];
    const size_t sig_len = sign_auth(p, cred.priv, auth, auth_len, mc.client_data_hash, sig);
    memset(cred.priv, 0, sizeof(cred.priv));
    if(!sig_len) return CTAP1_ERR_OTHER;

    cbor_put_map(w, 3);
    cbor_put_int(w, 1);
    cbor_put_cstr(w, "packed");
    cbor_put_int(w, 2);
    cbor_put_bytes(w, auth, auth_len);
    cbor_put_int(w, 3);
    cbor_put_map(w, 2);
    cbor_put_cstr(w, "alg");
    cbor_put_int(w, -7);
    cbor_put_cstr(w, "sig");
    cbor_put_bytes(w, sig, sig_len);
    if(w->overflow) return CTAP1_ERR_OTHER;
    if(mc.rk) {
        Passkey key;
        memset(&key, 0, sizeof(key));
        memcpy(key.rp_id_hash, rp, sizeof(rp));
        memcpy(key.nonce, nonce, sizeof(nonce));
        memcpy(key.user_id, mc.user_id, mc.user_id_len);
        key.user_id_len = (uint8_t)mc.user_id_len;
        memcpy(key.rp_id, rp_text, strlen(rp_text) + 1);
        if(mc.user_name)
            passkeys_copy_text(
                key.user_name, sizeof(key.user_name), mc.user_name, mc.user_name_len);
        if(mc.display_name) {
            passkeys_copy_text(
                key.display_name, sizeof(key.display_name), mc.display_name, mc.display_name_len);
        }
        key.created = p->now;
        // Stage the one changed slot. An SD write failure must not lose the old key.
        const size_t old_count = p->passkeys->count;
        const int slot = passkeys_slot(p->passkeys, &key);
        if(slot < 0) return CTAP2_ERR_KEY_STORE_FULL;
        const Passkey old = p->passkeys->keys[slot];
        passkeys_put(p->passkeys, &key);
        if(!p->passkeys_changed(p->context)) {
            p->passkeys->keys[slot] = old;
            p->passkeys->count = old_count;
            return CTAP1_ERR_OTHER;
        }
    }

    return CTAP2_OK;
}

/******************************* getAssertion *********************************/

typedef struct {
    const char* rp_id;
    size_t rp_id_len;
    const uint8_t* client_data_hash;
    bool have_allow;
    CborReader allow;
    size_t allow_count;
    bool up;
    bool uv;
    bool rk_given;
    bool have_pin_auth;
    size_t pin_auth_len;
} GetAssertion;

static uint8_t parse_get_assertion(CborReader* r, GetAssertion* ga) {
    size_t n, len;
    memset(ga, 0, sizeof(*ga));
    ga->up = true;
    if(!cbor_get_map(r, &n)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
    for(size_t i = 0; i < n; i++) {
        int64_t key;
        if(!cbor_get_int(r, &key)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
        switch(key) {
        case 1:
            if(!cbor_get_text(r, &ga->rp_id, &ga->rp_id_len))
                return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            break;
        case 2:
            if(!cbor_get_bytes(r, &ga->client_data_hash, &len))
                return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            if(len != 32) return CTAP1_ERR_INVALID_LENGTH;
            break;
        case 3:
            if(!cbor_get_array(r, &ga->allow_count)) return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            ga->have_allow = ga->allow_count > 0;
            ga->allow = *r;
            for(size_t j = 0; j < ga->allow_count; j++) {
                if(!cbor_skip(r)) return CTAP2_ERR_INVALID_CBOR;
            }
            break;
        case 5: {
            bool up_given = false, rk = false;
            const uint8_t status = parse_options(r, &rk, &ga->uv, &ga->up, &up_given);
            if(status != CTAP2_OK) return status;
            // rk is a makeCredential option; asking for it here is an error (CTAP 2.0 5.2)
            ga->rk_given = rk;
            break;
        }
        case 6: {
            const uint8_t* pin_auth;
            if(!cbor_get_bytes(r, &pin_auth, &ga->pin_auth_len))
                return CTAP2_ERR_CBOR_UNEXPECTED_TYPE;
            ga->have_pin_auth = true;
            break;
        }
        default:
            if(!cbor_skip(r)) return CTAP2_ERR_INVALID_CBOR;
            break;
        }
    }
    if(!ga->rp_id || !ga->client_data_hash) return CTAP2_ERR_MISSING_PARAMETER;
    return CTAP2_OK;
}

static const char* passkey_label(const Passkey* key) {
    if(key->user_name[0]) return key->user_name;
    if(key->display_name[0]) return key->display_name;
    return "Passkey";
}

static uint8_t get_assertion(const CtapPlatform* p, CborReader* r, CborWriter* w) {
    GetAssertion ga;
    uint8_t status = parse_get_assertion(r, &ga);
    if(status != CTAP2_OK) return status;
    if(!valid_site(ga.rp_id, ga.rp_id_len)) return CTAP2_ERR_INVALID_CBOR;
    if(!ga.up && !ga.have_allow) return CTAP2_ERR_INVALID_OPTION;
    if(ga.have_pin_auth) {
        return ga.pin_auth_len == 0 ? touch_to_select(p) : CTAP2_ERR_PIN_AUTH_INVALID;
    }
    if(!cbor_at_end(r)) return CTAP2_ERR_INVALID_CBOR;
    if(ga.rk_given) return CTAP2_ERR_INVALID_OPTION;
    if(ga.uv && !p->uv_configured) return CTAP2_ERR_UNSUPPORTED_OPTION;

    uint8_t rp[PASSKEY_HASH_LEN];
    fido_sha256((const uint8_t*)ga.rp_id, ga.rp_id_len, rp);
    char rp_text[PASSKEY_RP_LEN];
    site_label(rp_text, ga.rp_id, ga.rp_id_len);

    CtapAsk request = {
        .kind = CtapAskSignIn,
        .rp_id = rp_text,
        .need_uv = ga.uv,
    };
    Credential cred;
    bool found = false;
    size_t resident[CTAP2_ACCOUNTS_MAX];
    size_t resident_count = 0;

    if(ga.have_allow) {
        for(size_t i = 0; i < ga.allow_count && !found; i++) {
            const uint8_t* id;
            size_t len;
            if(!next_descriptor(&ga.allow, &id, &len)) return CTAP2_ERR_INVALID_CBOR;
            found = credential_match(p, rp, id, len, &cred);
        }
        if(found && cred.passkey >= 0) {
            request.user_name = passkey_label(&p->passkeys->keys[cred.passkey]);
        }
    } else {
        // No allow list: the site asks for a passkey. Several? The person picks one here.
        resident_count = passkeys_for_rp(p->passkeys, rp, resident, CTAP2_ACCOUNTS_MAX);
        found = resident_count > 0;
        if(resident_count == 1) {
            request.user_name = passkey_label(&p->passkeys->keys[resident[0]]);
        } else {
            for(size_t i = 0; i < resident_count; i++) {
                request.accounts[i] = passkey_label(&p->passkeys->keys[resident[i]]);
            }
            request.account_count = resident_count;
        }
    }
    if(!found) return CTAP2_ERR_NO_CREDENTIALS;

    CtapAnswer answer = {.kind = CtapAnswerYes, .verified = false, .chosen = 0};
    if(ga.up || ga.uv) {
        status = ask(p, &request, &answer);
        if(status != CTAP2_OK) return status;
    }
    if(!ga.have_allow) {
        if(answer.chosen >= resident_count) return CTAP2_ERR_OPERATION_DENIED;
        const size_t pick = answer.chosen;
        const Passkey* key = &p->passkeys->keys[resident[pick]];
        if(!derive(p, LABEL_KEY, rp, key->nonce, cred.priv)) return CTAP1_ERR_OTHER;
        if(!credential_id(p, rp, key->nonce, true, cred.id)) return CTAP1_ERR_OTHER;
        cred.id_len = CTAP2_CREDENTIAL_SIZE;
        cred.passkey = (int)resident[pick];
    }

    uint32_t counter;
    if(!p->counter_next(p->context, &counter)) return CTAP1_ERR_OTHER;
    const bool verified = ga.uv && answer.verified;
    uint8_t auth[37 + 32];
    const size_t auth_len =
        auth_data_head(auth, rp, (ga.up ? FLAG_UP : 0) | (verified ? FLAG_UV : 0), counter);
    uint8_t sig[FIDO_SIG_DER_MAX];
    const size_t sig_len = sign_auth(p, cred.priv, auth, auth_len, ga.client_data_hash, sig);
    memset(cred.priv, 0, sizeof(cred.priv));
    if(!sig_len) return CTAP1_ERR_OTHER;

    const Passkey* key = ga.up && cred.passkey >= 0 ? &p->passkeys->keys[cred.passkey] : NULL;
    cbor_put_map(w, key ? 4 : 3);
    cbor_put_int(w, 1);
    cbor_put_map(w, 2);
    cbor_put_cstr(w, "id");
    cbor_put_bytes(w, cred.id, cred.id_len);
    cbor_put_cstr(w, "type");
    cbor_put_cstr(w, "public-key");
    cbor_put_int(w, 2);
    cbor_put_bytes(w, auth, auth_len);
    cbor_put_int(w, 3);
    cbor_put_bytes(w, sig, sig_len);
    if(key) {
        // Names only after the PIN: they identify the person (CTAP 2.0 5.2)
        const bool names = verified && (key->user_name[0] || key->display_name[0]);
        cbor_put_int(w, 4);
        cbor_put_map(w, 1 + (names && key->user_name[0]) + (names && key->display_name[0]));
        cbor_put_cstr(w, "id");
        cbor_put_bytes(w, key->user_id, key->user_id_len);
        if(names && key->user_name[0]) {
            cbor_put_cstr(w, "name");
            cbor_put_cstr(w, key->user_name);
        }
        if(names && key->display_name[0]) {
            cbor_put_cstr(w, "displayName");
            cbor_put_cstr(w, key->display_name);
        }
    }
    return CTAP2_OK;
}

/*********************************** reset ************************************/

static uint8_t reset(const CtapPlatform* p) {
    if(!p->reset) return CTAP2_ERR_NOT_ALLOWED;
    CtapAsk request = {.kind = CtapAskReset, .rp_id = ""};
    CtapAnswer answer;
    const uint8_t status = ask(p, &request, &answer);
    if(status != CTAP2_OK) return status;
    return p->reset(p->context) ? CTAP2_OK : CTAP1_ERR_OTHER;
}

size_t ctap2_handle(
    const CtapPlatform* platform,
    const uint8_t* req,
    size_t req_len,
    uint8_t* resp,
    size_t resp_cap) {
    if(resp_cap < 1) return 0;
    if(req_len < 1 || req_len > CTAP2_MAX_MSG_SIZE) {
        resp[0] = CTAP1_ERR_INVALID_LENGTH;
        return 1;
    }
    CborReader r;
    CborWriter w;
    cbor_reader_init(&r, req + 1, req_len - 1);
    cbor_writer_init(&w, resp + 1, resp_cap - 1);

    uint8_t status;
    switch(req[0]) {
    case CTAP2_CMD_GET_INFO:
        status = get_info(platform, &w);
        break;
    case CTAP2_CMD_MAKE_CREDENTIAL:
        status = make_credential(platform, &r, &w);
        break;
    case CTAP2_CMD_GET_ASSERTION:
        status = get_assertion(platform, &r, &w);
        break;
    case CTAP2_CMD_RESET:
        status = reset(platform);
        break;
    case CTAP2_CMD_GET_NEXT_ASSERTION:
        // Several passkeys are chosen between on the Flipper, so there is never a next one
        status = CTAP2_ERR_NOT_ALLOWED;
        break;
    default:
        status = CTAP1_ERR_INVALID_COMMAND;
        break;
    }
    if(status == CTAP2_OK && w.overflow) status = CTAP1_ERR_OTHER;
    resp[0] = status;
    return status == CTAP2_OK ? 1 + w.len : 1;
}
