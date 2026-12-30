// Plan state observation: persisted-value JSON encoding, state-schema SHA-256 digests, and
// bounded positional-record decoding (`std`-only leaf crate).
#ifndef COMPILER_OBSERVE_H
#define COMPILER_OBSERVE_H
#include "../num/num.h"
#include "../plan/plan.h"

struct observe_observed {
    struct slice text;
    size_t remaining;
};

struct observe_observed_option {
    bool some;
    struct observe_observed value;
};

struct observe_reader {
    struct u8_list b;
    size_t at;
    struct observe_observed_option observed;
};

#include "support.h"

// ---- plan/observe/src/lib.rs -------------------------------------------------------------------

// The most a persisted value's text may hold.
enum : size_t { PERSIST_LIMIT = 262144 };
// Write `text` as a JSON string literal into `out`.
void observe_quote_json(struct slice text, struct builder *out);
// Encode a value as canonical JSON text, a record as its fields in order.
void observe_encode(const struct plan_value *v, struct builder *out);
struct slice_option observe_record_shape(const struct plan *plan, uint32_t ty);
// The text a host keeps for a persisted value of type `ty`: `None` when it is too long.
struct slice_option observe_save(const struct plan *plan, uint32_t ty, const struct plan_value *value);
// What a host logs when `save` refuses the value of the state `name`.
struct slice observe_not_saved(struct slice name);
// The value in kept text: `None` when any part of it no longer fits `ty`.
struct plan_value_option observe_restore(const struct plan *plan, uint32_t ty, struct u8_list text);
// The value in the text that a host kept for the state `id`. `log` hears when the state cannot
// take it, and nothing of the text.
struct plan_value_option observe_restore_state(const struct plan *plan, uint32_t id, struct u8_list text, void (*log)(void *context, struct slice), void *context);
// Decode `text` as a value of type `ty`: `None` when it does not fit.
struct plan_value_option observe_decode(const struct plan *plan, uint32_t ty, struct u8_list text);
// Decode `text` as a JSON string, unescaping escapes: `None` when it is not one.
struct slice_option observe_decode_string(struct u8_list text);
void observe_reader_space(struct observe_reader *self);
bool observe_reader_observes(const struct observe_reader *self);
struct slice_option observe_reader_tail(const struct observe_reader *self);
struct plan_value_option observe_reader_value(struct observe_reader *self, const struct plan *plan, uint32_t ty, size_t depth);
struct plan_value_option observe_reader_special(struct observe_reader *self, const struct plan *plan, uint32_t ty, size_t depth);
struct f64_option observe_reader_number(struct observe_reader *self);
struct slice_option observe_reader_string(struct observe_reader *self);
#endif
