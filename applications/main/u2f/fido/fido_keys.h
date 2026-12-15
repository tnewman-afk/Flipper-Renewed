#pragma once
/* P-256 keys, signatures and hashes for the security key, on mbedtls. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FIDO_KEY_SIZE     32
#define FIDO_HASH_SIZE    32
#define FIDO_SIG_DER_MAX  72
#define FIDO_PUBKEY_COORD 32

typedef void (*FidoRandom)(void* context, uint8_t* out, size_t len);

void fido_sha256(const uint8_t* data, size_t len, uint8_t out[FIDO_HASH_SIZE]);

/** HMAC-SHA-256 of the concatenated parts */
bool fido_hmac(
    const uint8_t key[FIDO_KEY_SIZE],
    size_t parts,
    const uint8_t* const data[],
    const size_t lens[],
    uint8_t out[FIDO_HASH_SIZE]);

/** A P-256 private key must be non-zero and below the group order */
bool fido_private_key_valid(const uint8_t key[FIDO_KEY_SIZE]);

/** Public key as the x and y coordinates, big endian */
bool fido_public_key(
    const uint8_t key[FIDO_KEY_SIZE],
    uint8_t x[FIDO_PUBKEY_COORD],
    uint8_t y[FIDO_PUBKEY_COORD],
    FidoRandom random,
    void* random_context);

/** ECDSA over a SHA-256 hash, DER encoded; returns the length, 0 on failure */
size_t fido_sign(
    const uint8_t key[FIDO_KEY_SIZE],
    const uint8_t hash[FIDO_HASH_SIZE],
    uint8_t der[FIDO_SIG_DER_MAX],
    FidoRandom random,
    void* random_context);
