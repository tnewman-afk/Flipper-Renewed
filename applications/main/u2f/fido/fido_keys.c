#include "fido_keys.h"

#include <string.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>

typedef struct {
    FidoRandom random;
    void* context;
} FidoRng;

static int fido_rng(void* context, unsigned char* out, size_t len) {
    FidoRng* rng = context;
    rng->random(rng->context, out, len);
    return 0;
}

void fido_sha256(const uint8_t* data, size_t len, uint8_t out[FIDO_HASH_SIZE]) {
    mbedtls_sha256(data, len, out, 0);
}

bool fido_hmac(
    const uint8_t key[FIDO_KEY_SIZE],
    size_t parts,
    const uint8_t* const data[],
    const size_t lens[],
    uint8_t out[FIDO_HASH_SIZE]) {
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    bool ok = mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
              mbedtls_md_hmac_starts(&ctx, key, FIDO_KEY_SIZE) == 0;
    for(size_t i = 0; ok && i < parts; i++)
        ok = mbedtls_md_hmac_update(&ctx, data[i], lens[i]) == 0;
    ok = ok && mbedtls_md_hmac_finish(&ctx, out) == 0;
    mbedtls_md_free(&ctx);
    return ok;
}

static bool fido_load(mbedtls_ecp_group* grp, mbedtls_mpi* d, const uint8_t key[FIDO_KEY_SIZE]) {
    mbedtls_ecp_group_init(grp);
    mbedtls_mpi_init(d);
    return mbedtls_ecp_group_load(grp, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
           mbedtls_mpi_read_binary(d, key, FIDO_KEY_SIZE) == 0 &&
           mbedtls_ecp_check_privkey(grp, d) == 0;
}

bool fido_private_key_valid(const uint8_t key[FIDO_KEY_SIZE]) {
    mbedtls_ecp_group grp;
    mbedtls_mpi d;
    const bool ok = fido_load(&grp, &d, key);
    mbedtls_mpi_free(&d);
    mbedtls_ecp_group_free(&grp);
    return ok;
}

bool fido_public_key(
    const uint8_t key[FIDO_KEY_SIZE],
    uint8_t x[FIDO_PUBKEY_COORD],
    uint8_t y[FIDO_PUBKEY_COORD],
    FidoRandom random,
    void* random_context) {
    mbedtls_ecp_group grp;
    mbedtls_mpi d;
    mbedtls_ecp_point q;
    mbedtls_ecp_point_init(&q);
    FidoRng rng = {random, random_context};
    uint8_t point[1 + 2 * FIDO_PUBKEY_COORD];
    size_t len = 0;
    bool ok = fido_load(&grp, &d, key) &&
              mbedtls_ecp_mul(&grp, &q, &d, &grp.G, fido_rng, &rng) == 0 &&
              mbedtls_ecp_point_write_binary(
                  &grp, &q, MBEDTLS_ECP_PF_UNCOMPRESSED, &len, point, sizeof(point)) == 0 &&
              len == sizeof(point);
    if(ok) {
        memcpy(x, point + 1, FIDO_PUBKEY_COORD);
        memcpy(y, point + 1 + FIDO_PUBKEY_COORD, FIDO_PUBKEY_COORD);
    }
    mbedtls_ecp_point_free(&q);
    mbedtls_mpi_free(&d);
    mbedtls_ecp_group_free(&grp);
    return ok;
}

// DER INTEGER from a 32-byte big-endian value: no leading zeros, a zero before a high bit
static size_t fido_der_int(uint8_t* out, const uint8_t* value) {
    size_t skip = 0;
    while(skip < 31 && value[skip] == 0)
        skip++;
    const size_t len = 32 - skip;
    const bool pad = value[skip] & 0x80;
    out[0] = 0x02;
    out[1] = (uint8_t)(len + pad);
    out[2] = 0;
    memcpy(out + 2 + pad, value + skip, len);
    return 2 + pad + len;
}

size_t fido_sign(
    const uint8_t key[FIDO_KEY_SIZE],
    const uint8_t hash[FIDO_HASH_SIZE],
    uint8_t der[FIDO_SIG_DER_MAX],
    FidoRandom random,
    void* random_context) {
    mbedtls_ecp_group grp;
    mbedtls_mpi d, r, s;
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);
    FidoRng rng = {random, random_context};
    uint8_t raw[64];
    size_t len = 0;
    if(fido_load(&grp, &d, key) &&
       mbedtls_ecdsa_sign(&grp, &r, &s, &d, hash, FIDO_HASH_SIZE, fido_rng, &rng) == 0 &&
       mbedtls_mpi_write_binary(&r, raw, 32) == 0 &&
       mbedtls_mpi_write_binary(&s, raw + 32, 32) == 0) {
        len = 2;
        len += fido_der_int(der + len, raw);
        len += fido_der_int(der + len, raw + 32);
        der[0] = 0x30;
        der[1] = (uint8_t)(len - 2);
    }
    memset(raw, 0, sizeof(raw));
    mbedtls_mpi_free(&r);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&d);
    mbedtls_ecp_group_free(&grp);
    return len;
}
