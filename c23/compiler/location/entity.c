// location/src/entity.rs
#include "location.h"

// entity.rs:24-31
enum window_policy window_policy_from_u32(uint32_t value) {
    switch (value) {
    case 1:
        return WINDOW_POLICY_REUSE;
    case 2:
        return WINDOW_POLICY_SINGLE;
    case 3:
        return WINDOW_POLICY_NEW;
    default:
        return WINDOW_POLICY_CURRENT;
    }
}
