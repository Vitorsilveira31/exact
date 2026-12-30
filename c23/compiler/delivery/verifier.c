// The mobile trust policy delegates Ed25519 verification to libsodium.
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "delivery.h"
#include <sodium.h>

static_assert(crypto_sign_ed25519_PUBLICKEYBYTES == 32 && crypto_sign_ed25519_BYTES == 64);

static bool verify(void *context, const uint8_t key[32], struct slice payload, const uint8_t sig[64]) {
    (void)context;
    if (sodium_init() < 0)
        return false;
    return crypto_sign_ed25519_verify_detached(sig, (const unsigned char *)payload.at, payload.length, key)
           == 0;
}

struct trust_verifier trust_default_verifier(void) {
    return (struct trust_verifier){.verify = verify};
}
#endif
