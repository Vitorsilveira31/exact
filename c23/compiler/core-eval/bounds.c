// engine/core-eval/src/bounds.rs
#include "core-eval.h"

// The sizes of the values that a walk has measured already, by the address of their items.
MAP(bounds_seen, size_t, struct bounds_size, size_order);

// An option holding a value, a list or a record: the values whose size is measured in parts.
static bool bounds_nests(const struct plan_value *v) {
    return (v->kind == PLAN_VALUE_OPTION && v->option) || v->kind == PLAN_VALUE_LIST
           || v->kind == PLAN_VALUE_RECORD;
}

static bool bounds_measure(const struct plan_value *v, size_t level, bool through_option,
                           struct bounds_seen *seen, size_t pc, struct bounds_size *out, struct trap *error);

// bounds.rs:12-18
struct bounds_size bounds_size_container(void) {
    return (struct bounds_size){.nodes = 1, .bytes = 0, .depth = 0};
}

// bounds.rs:19-21
struct u64_size_pair bounds_size_remaining(struct bounds_size self) {
    return (struct u64_size_pair){BYTECODE_MAX_VALUE_NODES - self.nodes, MAX_STRING - self.bytes};
}

// bounds.rs:22-24
bool bounds_size_add_value(struct bounds_size *self, const struct plan_value *child, size_t pc,
                           struct trap *error) {
    struct bounds_size size;
    TRY(bounds_size(child, pc, &size, error));
    return bounds_size_add(self, size, pc, error);
}

// bounds.rs:25-36
bool bounds_size_add(struct bounds_size *self, struct bounds_size child, size_t pc, struct trap *error) {
    self->nodes += child.nodes;
    size_t bytes = self->bytes + child.bytes;
    self->bytes = bytes < self->bytes ? SIZE_MAX : bytes;
    self->depth = self->depth > child.depth + 1 ? self->depth : child.depth + 1;
    if (self->depth > BYTECODE_MAX_VALUE_DEPTH) {
        *error = (struct trap){.kind = TRAP_VALUE_TOO_DEEP, .value_too_deep = {pc}};
        return false;
    }
    if (self->nodes > BYTECODE_MAX_VALUE_NODES || self->bytes > MAX_STRING) {
        *error = (struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {pc}};
        return false;
    }
    return true;
}

// bounds.rs:38-44
struct bounds_size bounds_scalar(const struct plan_value *v) {
    return (struct bounds_size){.nodes = 1, .bytes = plan_value_text_len(v), .depth = 0};
}

// bounds.rs:45-98
bool bounds_size(const struct plan_value *value, size_t pc, struct bounds_size *out, struct trap *error) {
    if (!bounds_nests(value)) {
        *out = bounds_scalar(value);
        return true;
    }
    struct bounds_seen seen = {};
    return bounds_measure(value, 0, false, &seen, pc, out, error);
}

// The size of a value that holds other values. A repeated parent reuses its own size, and an
// option can share its contents without increasing the child's reference count.
static bool bounds_measure(const struct plan_value *v, size_t level, bool through_option,
                           struct bounds_seen *seen, size_t pc, struct bounds_size *out, struct trap *error) {
    if (level > BYTECODE_MAX_VALUE_DEPTH) {
        *error = (struct trap){.kind = TRAP_VALUE_TOO_DEEP, .value_too_deep = {pc}};
        return false;
    }
    *out = bounds_size_container();
    if (v->kind == PLAN_VALUE_OPTION && v->option) {
        out->nodes = 0;
        struct bounds_size inner;
        TRY(bounds_measure(v->option, level + 1, true, seen, pc, &inner, error));
        TRY(bounds_size_add(out, inner, pc, error));
        return true;
    }
    if (v->kind == PLAN_VALUE_LIST || v->kind == PLAN_VALUE_RECORD) {
        const struct plan_value_list *xs = v->kind == PLAN_VALUE_LIST ? &v->list : &v->record;
        size_t key = (size_t)xs->at;
        const struct bounds_size *known = bounds_seen_get(*seen, key);
        if (known) {
            *out = *known;
            return true;
        }
        if (xs->count && level == BYTECODE_MAX_VALUE_DEPTH) {
            *error = (struct trap){.kind = TRAP_VALUE_TOO_DEEP, .value_too_deep = {pc}};
            return false;
        }
        EACH (item, *xs) {
            struct bounds_size child;
            if (bounds_nests(item))
                TRY(bounds_measure(item, level + 1, false, seen, pc, &child, error));
            else
                child = bounds_scalar(item);
            TRY(bounds_size_add(out, child, pc, error));
        }
        if (level != 0 && out->nodes >= 64 && (through_option || is_shared(xs->at)))
            bounds_seen_put(seen, key, *out);
        return true;
    }
    out->bytes = plan_value_text_len(v);
    return true;
}

// bounds.rs:99-101
bool bounds_check(const struct plan_value *value, size_t pc, struct trap *error) {
    struct bounds_size size;
    return bounds_size(value, pc, &size, error);
}
