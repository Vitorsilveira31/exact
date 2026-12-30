// apple/src/widget_values.rs
#include "apple.h"
#include "../base/host.h"

struct widget_values_entry {
    double date;
    struct slice line;
};

LIST(widget_values_entry_list, struct widget_values_entry);

// The key whose unsigned order is that of `f64::total_cmp`: the sign bit flips the other bits of a negative
// number, so that -0 sorts before +0 and the NaNs sort at the ends.
static uint64_t widget_values_total_key(double n) {
    uint64_t bits = double_bits(n);
    return bits ^ ((bits >> 63) ? UINT64_MAX >> 1 : 0);
}

static int widget_values_by_date(void *context, const void *a, const void *b) {
    (void)context;
    int64_t left = (int64_t)widget_values_total_key(((const struct widget_values_entry *)a)->date);
    int64_t right = (int64_t)widget_values_total_key(((const struct widget_values_entry *)b)->date);
    return (left > right) - (left < right);
}

// The type and the value of a `derive`, `state` or `resource` of the root component. The first row of
// `derives`, then of `slots`, then of `resources` whose name is `name` gives the type.
static bool widget_values_type_of(const struct plan *plan, struct slice name, uint32_t *ty) {
    EACH (row, plan->derives) {
        if (!row->owner.some && slice_equal(plan_str(plan, row->name), name)) {
            *ty = row->ty;
            return true;
        }
    }
    EACH (row, plan->slots) {
        if (!row->owner.some && slice_equal(plan_str(plan, row->name), name)) {
            *ty = row->ty;
            return true;
        }
    }
    EACH (row, plan->resources) {
        if (slice_equal(plan_str(plan, row->name), name)) {
            *ty = row->ty;
            return true;
        }
    }
    return false;
}

#if EXACT_APPLE && EXACT_WIDGET_VALUES
// widget_values.rs:11-22
struct u32_plan_value_ref_pair_option widget_values_named(struct core_engine_core_engine *engine,
                                                          struct slice name) {
    uint32_t ty = 0;
    if (!widget_values_type_of(core_engine_core_engine_plan(engine), name, &ty))
        return (struct u32_plan_value_ref_pair_option){};
    const struct plan_value *value = core_engine_core_engine_derive_by_name(engine, name);
    if (!value)
        value = core_engine_core_engine_slot_by_name(engine, name);
    if (!value)
        value = core_engine_core_engine_resource_by_name(engine, name);
    if (!value)
        return (struct u32_plan_value_ref_pair_option){};
    return (struct u32_plan_value_ref_pair_option){true, {ty, value}};
}

// widget_values.rs:25-50
struct slice_option widget_values_lines(const struct plan *plan, uint32_t ty,
                                        const struct plan_value *value) {
    struct u32_option elem = plan_type(plan, ty)->elem;
    if (!elem.some)
        return (struct slice_option){};
    const struct types_row *entry = plan_type(plan, elem.value);
    uint32_t props = 0;
    while (props < entry->fields.len
           && !slice_is(plan_str(plan, plan_field(plan, entry->fields.start + props)->name), "props"))
        props++;
    if (props == entry->fields.len)
        return (struct slice_option){};
    uint32_t props_ty = plan_field(plan, entry->fields.start + props)->ty;
    if (value->kind != PLAN_VALUE_LIST)
        return (struct slice_option){};
    struct widget_values_entry_list entries = {};
    EACH (row, value->list) {
        if (row->kind != PLAN_VALUE_RECORD)
            return (struct slice_option){};
        struct plan_value_list values = row->record;
        // The rows hold the date and the props in either order: the date is the other field.
        if (props > 1 || values.count < 2)
            UNREACHABLE("widget values: a record without a date and props");
        const struct plan_value *date = &values.at[1 - props];
        const struct plan_value *props_value = &values.at[props];
        if (date->kind != PLAN_VALUE_NUMBER)
            return (struct slice_option){};
        struct slice_option line = observe_save(plan, props_ty, props_value);
        if (!line.some)
            return (struct slice_option){};
        PUSH(&entries, {date->number, line.value});
    }
    SORT_WITH(&entries, widget_values_by_date, nullptr);
    struct builder text = {};
    EACH (entry, entries) {
        put_format(&text, "{} {}\n", entry->date, entry->line);
    }
    struct slice bytes = built(&text);
    if (entries.count > WIDGET_VALUES_ENTRIES || bytes.length > WIDGET_VALUES_BYTES)
        return (struct slice_option){};
    return (struct slice_option){true, bytes};
}

// widget_values.rs:59-83
int32_t exact_session_widget_values(void *raw, const uint8_t *names, size_t len, const uint8_t **text,
                                    size_t *size) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct slice names_text = {}, error = {};
    bool names_read = apple_read(names, len, &names_text, &error);
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    bool engine_ready = session_state_core_engine_core_engine_engine(session, &loaded, &error);
    if (!names_read || !engine_ready)
        return 0;
    // The value's name, then the resources it reads; `split` always gives at least one piece.
    struct slice_list parts = slice_split(names_text, TEXT("\0"));
    struct slice name = parts.at[0];
    struct core_engine_core_engine *engine = &loaded->engine;
    bool answered = true;
    for (uint32_t i = 1; i < parts.count && answered; i++)
        answered = core_engine_core_engine_resource_is_current(engine, parts.at[i]);
    struct u32_plan_value_ref_pair_option found = {};
    if (answered)
        found = widget_values_named(engine, name);
    if (!found.some)
        return 0;
    struct slice_option lines =
        widget_values_lines(core_engine_core_engine_plan(engine), found.value.first, found.value.second);
    if (!lines.some)
        return -1;
    struct u8_list bytes = session_state_core_engine_core_engine_output(session, lines.value);
    *text = bytes.at;
    *size = bytes.count;
    return 1;
}
#endif
