// plan/src/entry.rs
#include "plan.h"

// entry.rs:4-12
bool entry_identifier(struct slice value) {
    if (!value.length || !is_ascii_letter((unsigned char)value.at[0]))
        return false;
    for (uint32_t i = 0; i < value.length; i++) {
        uint32_t b = (unsigned char)value.at[i];
        if (!is_ascii_alphanumeric(b) && b != '_' && b != '-')
            return false;
    }
    return true;
}
