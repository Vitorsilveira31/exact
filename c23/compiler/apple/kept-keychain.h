// apple/keychain/src/lib.rs
#ifndef COMPILER_APPLE_KEPT_KEYCHAIN_H
#define COMPILER_APPLE_KEPT_KEYCHAIN_H
#include "../base/common.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_SECRETS
enum kept_status : int32_t {
    KEPT_SUCCESS = 0,
    KEPT_NOT_FOUND = -25300,
    KEPT_DUPLICATE = -25299,
    KEPT_LOCKED = -25308,
    KEPT_MISSING_ENTITLEMENT = -34018,
};

struct kept_item {
    struct slice service, account;
};

// A test can supply its own operations without opening a Keychain.
struct kept_ops {
    void *context;
    int32_t (*copy)(void *context, struct kept_item item, struct slice *out);
    int32_t (*add)(void *context, struct kept_item item, struct slice value);
    int32_t (*update)(void *context, struct kept_item item, struct slice value);
    int32_t (*remove)(void *context, struct kept_item item);
};

struct kept_ops kept_security(void);
struct slice_option kept_secrets_bundle_identifier(void);
#endif
#endif
