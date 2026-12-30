// engine/core-plan/src/state/geometry/visible.rs
#include "../../core-plan.h"

static const struct slice VISIBLE_KEYS_FIELD = TEXT("visibleKeys");

// visible.rs:16-21
struct watch_option watch_new(const struct plan *plan, const struct resources_row *row) {
    struct f64_option threshold = visible_threshold(plan, row);
    if (!threshold.some)
        return (struct watch_option){};
    return (struct watch_option){true, {threshold.value, {}}};
}

// visible.rs:24-26
bool visible_reads(const struct plan *plan, const struct resources_row *row) {
    return geometry_wants(plan, row, TEXT("scroll"), VISIBLE_KEYS_FIELD);
}

// visible.rs:30-48
struct f64_option visible_threshold(const struct plan *plan, const struct resources_row *row) {
    if (!visible_reads(plan, row))
        return (struct f64_option){};
    switch (row->args.len) {
    case 1:
        return (struct f64_option){true, 0.};
    case 2: {
        struct u8_list code = plan_code_at(plan, plan_arg(plan, row->args.start + 1)->expr);
        // The code is an opcode, the number's eight little-endian bytes, then the return.
        if (code.count < 2)
            return (struct f64_option){};
        uint8_t op = code.at[0];
        uint8_t end = code.at[code.count - 1];
        if (code.count - 2 != 8)
            return (struct f64_option){};
        uint64_t bits = 0;
        for (uint32_t i = 0; i < 8; i++)
            bits |= (uint64_t)code.at[1 + i] << (8 * i);
        double share = bits_double(bits);
        if (op == OPCODE_NUMBER && end == OPCODE_RETURN && share >= 0. && share <= 1.)
            return (struct f64_option){true, share};
        return (struct f64_option){};
    }
    default:
        return (struct f64_option){};
    }
}

// visible.rs:55-68
struct plan_value_option visible_keys(const struct plan *plan, uint32_t ty,
                                      struct plan_value_list_option keys) {
    const struct types_row *list = plan_type(plan, ty);
    if (list->kind != TYPE_KIND_LIST || !list->elem.some)
        return (struct plan_value_option){};
    enum type_kind kind = plan_type(plan, list->elem.value)->kind;
    if (kind != TYPE_KIND_STRING && kind != TYPE_KIND_NUMBER)
        return (struct plan_value_option){};
    struct plan_value_list out = {};
    if (keys.some) {
        EACH (key, keys.value) {
            bool wanted =
                kind == TYPE_KIND_STRING ? key->kind == PLAN_VALUE_STR : key->kind == PLAN_VALUE_NUMBER;
            if (wanted)
                PUSH(&out, plan_value_clone(key));
        }
    }
    return (struct plan_value_option){true, plan_value_list(out)};
}

// visible.rs:71-77
struct slot_id_watch_ref_pair_list state_session_watches(struct state_session *self) {
    struct slot_id_watch_ref_pair_list out = {};
    const struct geometry_samples *samples = state_session_geometry_samples(self);
    if (!samples)
        return out;
    EACH (pair, samples->entries) {
        const struct geometry_entry *entry = &pair->second;
        if (entry->target.some && entry->rows.some) {
            PUSH(&out,
                 ((struct slot_id_watch_ref_pair){entry->target.value, (struct watch *)&entry->rows.value}));
        }
    }
    return out;
}

// visible.rs:80-82
bool state_session_reads_visible_rows(struct state_session *self) {
    return state_session_watches(self).count != 0;
}

// visible.rs:85-87
bool state_session_moves_visible_rows(struct state_session *self, struct slot_id id) {
    EACH (watch, state_session_watches(self)) {
        if (state_session_holds(self, id, watch->first))
            return true;
    }
    return false;
}

// visible.rs:91-95
void state_session_forget_quiet_rows(struct state_session *self, struct slot_id id) {
    EACH (watch, state_session_watches(self)) {
        if (slot_id_equal(watch->first, id))
            watch->second->quiet = (struct f64_f64_pair_option){};
    }
}

// visible.rs:98-109
struct f64_f64_pair_option state_session_visible_quiet(struct state_session *self, struct slot_id id,
                                                       struct f64_f64_pair interval) {
    struct f64_f64_pair bounds = interval;
    EACH (watch, state_session_watches(self)) {
        if (!slot_id_equal(watch->first, id))
            continue;
        if (!watch->second->quiet.some)
            return (struct f64_f64_pair_option){};
        double lo = fmax(bounds.first, watch->second->quiet.value.first);
        double hi = fmin(bounds.second, watch->second->quiet.value.second);
        if (!(lo < hi))
            return (struct f64_f64_pair_option){};
        bounds = (struct f64_f64_pair){lo, hi};
    }
    return (struct f64_f64_pair_option){true, bounds};
}
