// motion/src/animation.rs
#include "motion.h"

// animation.rs:71-80
struct animation_direction_option animation_direction_from_wire(uint8_t v) {
    if (v > ANIMATION_DIRECTION_ALTERNATE_REVERSE)
        return (struct animation_direction_option){};
    return (struct animation_direction_option){true, (enum animation_direction)v};
}

// animation.rs:89-98
struct fill_mode_option fill_mode_from_wire(uint8_t v) {
    if (v > FILL_MODE_BOTH)
        return (struct fill_mode_option){};
    return (struct fill_mode_option){true, (enum fill_mode)v};
}
