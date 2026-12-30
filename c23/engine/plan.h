// A compiled app: the declarative tables that the compiler writes and the
// engine runs. The rows stay in the bytes they came in. Opening a plan checks
// every reference in it once, so the rest of the engine follows them freely.
#ifndef ENGINE_PLAN_H
#define ENGINE_PLAN_H
#include "number.h"
#include "value.h"
#include "plan-tables.h"

// Rows of one table, or bytes of one pool.
struct range {
    uint32_t start, count;
};

struct plan {
    const uint8_t *bytes; // borrowed for the plan's lifetime
    uint32_t size;
    struct slice app_id;
    uint32_t router, locale, format; // slots, or NONE
    uint32_t snapshot_refresh;       // an action, or NONE
    struct slice snapshot_entry, surface;
    struct slice *strings;
    struct value *texts; // the same strings as values, each made at its first use
    uint32_t string_count, code_size, data_size;
    const uint8_t *code, *data;
    const uint8_t *rows[TABLE_COUNT];
    uint32_t count[TABLE_COUNT];
};

// Every target stores numbers in the plan's little-endian order.
static inline uint16_t read_u16(const uint8_t *at) {
    uint16_t n;
    memcpy(&n, at, sizeof n);
    return n;
}
static inline uint32_t read_u32(const uint8_t *at) {
    uint32_t n;
    memcpy(&n, at, sizeof n);
    return n;
}
static inline double read_f64(const uint8_t *at) {
    double n;
    memcpy(&n, at, sizeof n);
    return n;
}
static inline struct range read_range(const uint8_t *at) {
    return (struct range){read_u32(at), read_u32(at + 4)};
}
#define PLAN_ROWS
#include "plan-tables.h"
#undef PLAN_ROWS

// The bytes have to outlive the plan. On failure `reason` says what is wrong.
bool plan_open(struct plan *p, const uint8_t *bytes, size_t size, struct builder *reason);
void plan_close(struct plan *p);

static inline struct slice plan_string(const struct plan *p, uint32_t string) {
    return p->strings[string];
}
struct value plan_text(struct plan *p, uint32_t string);

struct instruction {
    enum opcode op;
    uint32_t pc, end;    // byte offsets in the body
    uint32_t operand[3]; // integers and references, in order
    double number;
};
// Reads the instruction at `*at` of a body and moves past it. False at the end.
bool next_instruction(const struct plan *p, struct range body, uint32_t *at, struct instruction *out);

// Whether a value has the shape of a type. `strict` also requires finite
// numbers, declared list lengths and declared enumeration members.
bool value_has_type(const struct plan *p, const struct value *v, uint32_t type, bool strict);
#endif
