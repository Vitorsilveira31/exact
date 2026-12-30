// engine/core-plan/src/authored.rs
#include "core-plan.h"

#if !EXACT_CORE_PRODUCT
const struct support_lower VISIBILITY = {.kind = SUPPORT_LOWER_COLUMN,
                                         .column = {.first = VISIBILITY_COLUMN, .second = COLUMNS_KIND_STR}};
#endif
static const struct slice LIST_BOXES_1[] = {
    TEXT("list.collapsing-margin"),    TEXT("list.content-alignment"),
    TEXT("list.eager-cross-size"),     TEXT("list.percentage-box"),
    TEXT("list.root-direction"),       TEXT("list.root-inset"),
    TEXT("list.row-flex-basis"),       TEXT("list.row-image"),
    TEXT("list.row-margin"),           TEXT("list.row-percentage-height"),
    TEXT("list.row-percentage-inset"), TEXT("list.row-position"),
    TEXT("list.scroll-overflow"),      TEXT("list.window-flex-percentage-height"),
};
#if !EXACT_CORE_PRODUCT
static const struct slice_list LIST_BOXES = {(void *)LIST_BOXES_1, 14, 0};
#endif

// The columns that mark each style of a node whose present value the core cannot read.
static const uint16_t UNREAD = 0x4000;

#if !EXACT_CORE_PRODUCT
// authored.rs:41-68
bool authored_inert(struct slice key) {
    static const struct slice FAMILIES[] = {
        TEXT("style."),
        TEXT("value.style."),
        TEXT("value.prop."),
        TEXT("style-binding."),
        TEXT("command."),
        TEXT("handlers."),
        TEXT("node."),
        TEXT("prop."),
        TEXT("layout."),
        TEXT("animation."),
        TEXT("background-image."),
    };
    if (slice_ends(key, TEXT("-unlinked")))
        return false;
    if (slice_in(key, "stdlib.rangeFrame", "stdlib.scrollMetrics", "resources.transient", "nodes.boot-budget",
                 "table.sounds", "regions.style-binding.computed", "navigation.tab-panel-role"))
        return true;
    if (slice_list_has(LIST_BOXES, key))
        return true;
    for (size_t i = 0; i < sizeof FAMILIES / sizeof *FAMILIES; i++)
        if (slice_starts(key, FAMILIES[i]))
            return true;
    return false;
}

// authored.rs:94-119
bool authored_settle(const struct column_link *columns, struct core_turn *turn,
                     struct slot_id_properties_field_u16_triple arg2, struct unit_core_fault_result written,
                     bool (*clear)(void *context, struct core_turn *, struct core_fault *error),
                     void *context, struct core_fault *error) {
    struct slot_id site = arg2.first;
    struct properties_field field = arg2.second;
    uint16_t column = UNREAD | arg2.third;
    bool unread = false;
    if (!written.ok) {
        if (written.error.kind == CORE_FAULT_MALFORMED_STYLE)
            unread = true;
        else if (written.error.kind == CORE_FAULT_INVALID_PLAN)
            unread = field.kind == PROPERTIES_FIELD_HOST_STYLE || field.kind == PROPERTIES_FIELD_BORDER;
    }
    if (unread) {
        if (!clear(context, turn, error))
            return false;
    } else {
        if (!written.ok) {
            *error = written.error;
            return false;
        }
        struct text_node_option row = core_turn_read(turn, site);
        struct set *set = row.some ? properties_properties_carried(&row.value.properties) : nullptr;
        if (!set || !set->get(set->self, column))
            return true;
    }
    const struct plan_value *mark =
        unread ? &(struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true} : nullptr;
    bool out = false;
    return columns->publish(columns->store, turn, site, column, COLUMNS_KIND_BOOL, mark, &out, error);
}
#endif

// The clear of a row's field: the write again with `clear` set, and the host style choice cleared when that
// write fails for a host style.
struct write_row_clear {
    bool (*write)(void *context, struct core_turn *, bool, struct core_fault *error);
    void *context;
    struct slot_id node;
    struct properties_field field;
};

static bool write_row_clear_publish(void *context, struct core_turn *turn, struct core_fault *error) {
    struct write_row_clear *c = context;
    struct core_fault failure = {};
    if (c->write(c->context, turn, true, &failure))
        return true;
    if (c->field.kind == PROPERTIES_FIELD_HOST_STYLE)
        return core_turn_clear_style_choice(turn, c->node, c->field.host_style, error);
    *error = failure;
    return false;
}

#if !EXACT_CORE_PRODUCT
// authored.rs:122-154
bool authored_write_row(const struct plan *plan, const struct column_link *columns, struct core_turn *turn,
                        struct slot_id_properties_field_pair arg3,
                        bool (*write)(void *context, struct core_turn *, bool, struct core_fault *error),
                        void *context, struct core_fault *error) {
    struct slot_id node = arg3.first;
    struct properties_field field = arg3.second;
    struct unit_core_fault_result written = {};
    written.ok = write(context, turn, false, &written.error);
    bool has_style = false;
    uint16_t style = 0;
    if (field.kind == PROPERTIES_FIELD_HOST_STYLE) {
        has_style = true;
        style = field.host_style;
    } else if (field.kind == PROPERTIES_FIELD_BORDER) {
        has_style = true;
        style = field.border.ordinal;
    } else if (field.kind == PROPERTIES_FIELD_STYLE) {
        // The view of a list has no declaration in the plan.
        struct u32_option declaration = core_turn_declaration(turn, node);
        if (declaration.some && declaration.value < plan->nodes.count) {
            struct bindings_range bindings = plan->nodes.at[declaration.value].bindings;
            struct u32_bindings_row_pair_option binding =
                baked_style_binding(plan, bindings, field.style.id, field.style.value);
            if (binding.some) {
                has_style = true;
                style = binding.value.second.id;
            }
        }
    }
    if (!has_style) {
        if (!written.ok)
            *error = written.error;
        return written.ok;
    }
    struct write_row_clear clear = {write, context, node, field};
    return authored_settle(columns, turn, (struct slot_id_properties_field_u16_triple){node, field, style},
                           written, write_row_clear_publish, &clear, error);
}
#endif

// The style write of a lenient bound style, with the turn it writes to.
static bool lenient_publish_at(const struct lenient *self, const struct plan_value *value,
                               struct style_write write, struct core_turn *turn, struct core_fault *error) {
    if (!self->bound) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    write.turn = turn;
    return self->bound->publish(self->bound->self, value, write, error);
}

struct lenient_clear {
    const struct lenient *self;
    struct style_write write;
};

static bool lenient_clear_publish(void *context, struct core_turn *turn, struct core_fault *error) {
    struct lenient_clear *c = context;
    struct core_fault failure = {};
    if (lenient_publish_at(c->self, &PLAN_VALUE_NONE, c->write, turn, &failure))
        return true;
    if (c->write.field.kind == PROPERTIES_FIELD_HOST_STYLE)
        return core_turn_clear_style_choice(turn, c->write.site, c->write.field.host_style, error);
    if (!c->self->bound)
        return true;
    *error = failure;
    return false;
}

#if !EXACT_CORE_PRODUCT
// authored.rs:164-202
bool lenient_publish(const struct lenient *self, const struct plan_value *value, struct style_write write,
                     struct core_fault *error) {
    struct unit_core_fault_result written = {};
    written.ok = lenient_publish_at(self, value, write, write.turn, &written.error);
    struct lenient_clear clear = {self, write};
    return authored_settle(self->columns, write.turn,
                           (struct slot_id_properties_field_u16_triple){write.site, write.field, self->style},
                           written, lenient_clear_publish, &clear, error);
}

// authored.rs:207-209
bool core_plan_links_authored(const struct core_plan_links *self) {
    return self->columns && self->columns->authored;
}

// authored.rs:211-215
void core_plan_links_drop_inert(const struct core_plan_links *self, struct vm_admission *admission) {
    if (core_plan_links_authored(self))
        RETAIN(entry, &admission->missing, !authored_inert(entry->key));
}
#endif
