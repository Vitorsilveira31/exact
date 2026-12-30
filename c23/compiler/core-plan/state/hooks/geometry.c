// engine/core-plan/src/state/hooks/geometry.rs
#include "../../core-plan.h"

// A number value.
static struct plan_value geometry_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

// A boolean value.
static struct plan_value geometry_bool(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// `n as u32`: negative numbers and NaN give 0, numbers past `u32::MAX` give `u32::MAX`.
static uint32_t geometry_saturating_u32(double n) {
    if (!(n > 0))
        return 0;
    if (n >= (double)UINT32_MAX)
        return UINT32_MAX;
    return (uint32_t)n;
}
#endif

// geometry.rs:31-72
bool geometry_geometry_read(const struct geometry_geometry *self, enum stdlib op, struct plan_value_list args,
                            size_t pc, struct plan_value *out, struct trap *error) {
    struct trap mismatch = {.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_CALL}};
    if (op == STDLIB_LANG_OF && args.count == 2) {
        struct slice_option id = plan_value_as_str(&args.at[0]);
        if (!id.some) {
            *error = mismatch;
            return false;
        }
        const struct slice_slice_option_pair *lang = nullptr;
        EACH_BACK (pair, self->langs) {
            if (slice_equal(pair->first, id.value)) {
                lang = pair;
                break;
            }
        }
        if (lang && lang->second.some)
            *out = plan_value_str(lang->second.value);
        else
            *out = plan_value_clone(&args.at[1]);
        return true;
    }
    struct f64_x4_option rect = {};
    if ((op == STDLIB_FRAME || op == STDLIB_MEASURE) && args.count == 1) {
        struct slice_option id = plan_value_as_str(&args.at[0]);
        if (!id.some) {
            *error = mismatch;
            return false;
        }
        const struct f64_x4 *visible = nullptr;
        if (op == STDLIB_FRAME)
            visible = slice_f64_x4_map_get(self->transformed, id.value);
        const struct f64_x4 *frame = visible ? visible : slice_f64_x4_map_get(self->frames, id.value);
        if (frame)
            rect = (struct f64_x4_option){true, *frame};
    }
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    else if (op == STDLIB_SCROLL_METRICS && args.count == 1) {
        struct slice_option id = plan_value_as_str(&args.at[0]);
        if (!id.some) {
            *error = mismatch;
            return false;
        }
        const struct f64_x6 *numbers = slice_f64_x6_map_get(self->scrollers, id.value);
        struct plan_value *boxed = nullptr;
        if (numbers) {
            struct plan_value_list fields = {};
            for (size_t i = 0; i < 6; i++)
                PUSH(&fields, geometry_number(numbers->at[i]));
            boxed = BOX(plan_value_record(fields));
        }
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = boxed};
        return true;
    }
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    else if (op == STDLIB_RANGE_FRAME && args.count == 3 && args.at[1].kind == PLAN_VALUE_NUMBER
             && args.at[2].kind == PLAN_VALUE_NUMBER) {
        struct slice_option id = plan_value_as_str(&args.at[0]);
        if (!id.some) {
            *error = mismatch;
            return false;
        }
        const struct u32_x2 *field = slice_u32_x2_map_get(self->fields, id.value);
        double start = args.at[1].number;
        double end = args.at[2].number;
        // A fraction counts as the character that it falls in, as in a browser.
        struct u32_x2 range = {.at = {geometry_saturating_u32(start), geometry_saturating_u32(end)}};
        if (field && self->ranges && start >= 0. && end >= start && end < (double)UINT32_MAX)
            rect = self->ranges(self->ranges_context, *field, range);
    }
#endif
    else {
        *error = mismatch;
        return false;
    }
    *out = geometry_record(rect);
    return true;
}

// geometry.rs:75-79
struct plan_value geometry_record(struct f64_x4_option rect) {
    struct f64_x4 r = rect.some ? rect.value : (struct f64_x4){};
    return plan_value_record(LIST_OF(
        struct plan_value_list, geometry_number(r.at[0]), geometry_number(r.at[1]), geometry_number(r.at[2]),
        geometry_number(r.at[3]), geometry_bool(false), geometry_bool(!rect.some)));
}
