// contract/lower/src/identity.rs
#include "lower.h"

// identity.rs:3-10
uint64_t identity_compiler_identity(void) {
    struct slice text = TEXT("contract-lower 0.1.0");
    uint64_t h = 0xcbf29ce484222325;
    for (uint32_t i = 0; i < text.length; i++) {
        h ^= (uint8_t)text.at[i];
        h *= 0x100000001b3;
    }
    return h;
}
