#ifndef COMPILER_DRIVER_FIXED_ANSWERS_H
#define COMPILER_DRIVER_FIXED_ANSWERS_H
#include "driver.h"

struct shape_key {
    struct u8_x32 digest;
    struct json array;
};

bool web_shape_key(const struct plan *plan, struct shape_key *keys, uint32_t id, bool numeric_kind,
                   struct slice *error);
bool select_fixed_answers(struct slice target, struct plan *plan, const struct source_map *map, struct slice *error);
struct rust_answer_refusal {
    struct slice id, source, detail;
};

bool fixed_rust_answers(struct plan *plan, const struct manifest *manifest, struct slice directory,
                        struct slice package, struct slice *digest, struct rust_answer_refusal *error);
#endif
