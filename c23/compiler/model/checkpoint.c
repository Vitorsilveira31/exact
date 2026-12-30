// model/src/checkpoint.rs
#include "model.h"

// checkpoint.rs:6-6
static const struct u8_x16 CHECKPOINT_HEX_VALUE = {{
    '0',
    '1',
    '2',
    '3',
    '4',
    '5',
    '6',
    '7',
    '8',
    '9',
    'a',
    'b',
    'c',
    'd',
    'e',
    'f',
}};
const struct u8_x16 *const CHECKPOINT_HEX = &CHECKPOINT_HEX_VALUE;
