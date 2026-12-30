// kernel/schema/src/confirmation.rs
#include "schema.h"

// confirmation.rs:9-11
bool confirmation_is_alert(size_t texts, size_t actions, size_t cancels) {
    return texts > 0 && cancels == 1 && actions + cancels <= 3;
}
