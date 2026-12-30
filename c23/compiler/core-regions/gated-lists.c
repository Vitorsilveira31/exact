// engine/core-regions/src/gated_lists.rs
#include "../core-plan/core-plan.h"

// exact_core_eval::pixels::MOST_BYTES, `2 * 25 + "px px".len()`. No header declares it yet.
static const size_t PIXELS_BYTES = 2 * 25 + 5;

static struct plan_value number_value(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value offset_record(struct f64_x2 offset) {
    return (struct plan_value){
        .kind = PLAN_VALUE_RECORD,
        .record = LIST_OF(struct plan_value_list, number_value(offset.at[0]), number_value(offset.at[1]))};
}

static size_t sat_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

static bool is_host_style(struct properties_field field, enum generated_style_id style) {
    return field.kind == PROPERTIES_FIELD_HOST_STYLE && field.host_style == style;
}

// gated_lists.rs:25-68
bool lists_bound(struct forest *forest, const struct plan *p, uint32_t region,
                 struct lists_bound_list_option *out, struct trap *error) {
    uint32_t arm = p->regions.at[region].arms.start;
    struct u32_option id =
        template_single_node(forest, (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = arm});
    if (!id.some) {
        *out = (struct lists_bound_list_option){};
        return true;
    }
    struct field_run entry = {};
    TRY(forest_ensure_node(forest, p, id.value, &entry, error));
    struct field_entry_u32_list rows = tree_declarations_u32_fields(&forest->nodes, entry);
    struct lists_bound_list fields = {};
    struct plan_code_option last = {};
    size_t at = 0;
    EACH (row, rows) {
        if (properties_field_unsets_on_refusal(row->field)) {
            if (row->body == LITERAL_BODY)
                continue;
            *out = (struct lists_bound_list_option){};
            return true;
        }
        struct plan_code expr = plan_binding(p, row->binding).expr;
        bool again = last.some && plan_code_equal(last.value, expr);
        last = (struct plan_code_option){true, expr};
        if (row->body != LITERAL_BODY) {
            if (!properties_field_styles(row->field) && row->field.kind != PROPERTIES_FIELD_HOST_STYLE) {
                *out = (struct lists_bound_list_option){};
                return true;
            }
            const struct exec_body *body = step_arena_entry(&forest->bodies, row->body);
            if (!body) {
                *out = (struct lists_bound_list_option){};
                return true;
            }
            PUSH(&fields, {at, row->field, row->binding, exec_body_clone(body), again, {}});
        }
        at++;
    }
    // Adjacent fields that read the same expression share one chunk: a chunk starts at a field
    // that does not repeat the one before it.
    for (uint32_t start = 0; start < fields.count;) {
        uint32_t end = start + 1;
        while (end < fields.count && fields.at[end].again)
            end++;
        bool moves = true;
        for (uint32_t i = start; i < end; i++)
            moves = moves && lists_translate(fields.at[i].field).some;
        if (moves && fields.at[start].body.kind == EXEC_BODY_STEPS) {
            struct u8_list code = plan_code_at(p, plan_binding(p, fields.at[start].binding).expr);
            fields.at[start].pixels = pixels_new(p, code, fields.at[start].body.steps);
        }
        start = end;
    }
    *out = fields.count ? (struct lists_bound_list_option){true, fields} : (struct lists_bound_list_option){};
    return true;
}

// gated_lists.rs:71-75
struct bool_option lists_translate(struct properties_field field) {
    bool part = is_host_style(field, GENERATED_STYLE_ID_TRANSLATE_PERCENT)
                || is_host_style(field, GENERATED_STYLE_ID_TRANSLATE_Z);
    if (!part && !is_host_style(field, GENERATED_STYLE_ID_TRANSLATE))
        return (struct bool_option){};
    return (struct bool_option){true, !part};
}

// gated_lists.rs:79-84
static void walk_enter(struct gated_list_option *list, struct core_eval_scope *scope, size_t position) {
    struct siblings_plan_value_mut_size_set_mut_pair_option siblings = scope->siblings(scope->self);
    struct siblings_leaves_plan_value *prior =
        siblings.some ? siblings_plan_value_leaves(siblings.value.first, position) : nullptr;
    *list = (struct gated_list_option){true, {prior}};
}

void gated_walk_tabs_waiting_enter(struct gated_walk_tabs_waiting *self, struct core_eval_scope *scope,
                                   size_t position) {
    walk_enter(&self->list, scope, position);
}

void gated_walk_ungated_enter(struct gated_walk_ungated *self, struct core_eval_scope *scope,
                              size_t position) {
    walk_enter(&self->list, scope, position);
}

// gated_lists.rs:93-99. REFRESHES is true.
static bool walk_leaves(bool reuse, const struct gated_list_option *list, struct size_option least,
                        struct forest *forest, const struct plan *p, uint32_t region,
                        const struct core_regions_run *run) {
    return list->some && (!run->hook || least.some) && reuse
           && forest_plain_leaves(forest, &p->regions.at[region]);
}

// gated_lists.rs:88-90
bool gated_walk_tabs_waiting_refreshes(struct gated_walk_tabs_waiting *self, uint32_t region,
                                       const struct core_regions_run *run) {
    struct lists_bound_list_option fields = {};
    struct trap ignored = {};
    return gated_walk_tabs_waiting_leaves(self, region, run)
           && lists_bound(self->forest, self->p, region, &fields, &ignored) && fields.some;
}

// gated_lists.rs:88-90
bool gated_walk_ungated_refreshes(struct gated_walk_ungated *self, uint32_t region,
                                  const struct core_regions_run *run) {
    struct lists_bound_list_option fields = {};
    struct trap ignored = {};
    return gated_walk_ungated_leaves(self, region, run)
           && lists_bound(self->forest, self->p, region, &fields, &ignored) && fields.some;
}

// gated_lists.rs:93-99
bool gated_walk_tabs_waiting_leaves(struct gated_walk_tabs_waiting *self, uint32_t region,
                                    const struct core_regions_run *run) {
    // The tabs gate keeps the trait's default `reuse_fields`, which is false.
    return walk_leaves(false, &self->list, self->least, self->forest, self->p, region, run);
}

// gated_lists.rs:93-99
bool gated_walk_ungated_leaves(struct gated_walk_ungated *self, uint32_t region,
                               const struct core_regions_run *run) {
    return walk_leaves(ungated_reuse_fields(self->gate), &self->list, self->least, self->forest, self->p,
                       region, run);
}

// gated_lists.rs:207-211. The count of bytes a row charges for the fields that code computes.
static size_t charged_bytes(const struct core_tree_node_plan_value *row, struct lists_bound_list fields) {
    size_t total = 0;
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct lists_bound *f = &fields.at[i];
        if (f->again || f->at >= row->fields.count || !row->fields.at[f->at].second.some)
            continue;
        total += plan_value_text_len(&row->fields.at[f->at].second.value);
    }
    return total;
}

// gated_lists.rs:127-134
static bool key_stands(const struct plan_value *old, const struct plan_value *fresh,
                       struct u16_option field) {
    if (!field.some)
        return core_eval_equivalent(old, fresh);
    struct plan_value a = {}, b = {};
    struct trap ignored = {};
    bool has_a = expressions_record_field(old, field.value, 3, &a, &ignored);
    bool has_b = expressions_record_field(fresh, field.value, 3, &b, &ignored);
    return has_a && has_b && core_eval_equivalent(&a, &b);
}

// gated_lists.rs:106-190
static bool walk_refresh(struct forest *forest, const struct plan *p, struct gated_list_option *list,
                         uint32_t region, const struct core_regions_region *exec, struct slice path,
                         const struct plan_value *items_value, struct core_eval_scope *scope,
                         const struct instances_context_plan_value *context, struct core_regions_run *run,
                         bool *out, struct trap *error) {
    if (!list->some) {
        *out = false;
        return true;
    }
    struct gated_list *state = &list->value;
    struct siblings_leaves_plan_value *prior = state->prior;
    state->prior = nullptr;
    if (!prior || !slice_equal(prior->path, path)) {
        *out = false;
        return true;
    }
    if (prior->items.kind != PLAN_VALUE_LIST || items_value->kind != PLAN_VALUE_LIST) {
        *out = false;
        return true;
    }
    struct plan_value_list old = prior->items.list;
    struct plan_value_list items = items_value->list;
    if (!exec->key.some) {
        *out = false;
        return true;
    }
    struct u16_option_option direct = exec_body_direct_item0(&exec->key.value);
    if (!direct.some) {
        *out = false;
        return true;
    }
    struct u16_option field = direct.value;
    if (old.count != items.count) {
        *out = false;
        return true;
    }
    for (uint32_t i = 0; i < old.count; i++) {
        if (!key_stands(&old.at[i], &items.at[i], field)) {
            *out = false;
            return true;
        }
    }
    struct lists_bound_list_option bound_fields = {};
    TRY(lists_bound(forest, p, region, &bound_fields, error));
    if (!bound_fields.some) {
        *out = false;
        return true;
    }
    struct lists_bound_list fields = bound_fields.value;
    size_t remaining = MAX_STRING - run->budget.value;
    size_t bytes = prior->fixed;
    struct plan_value_list values = {};
    struct plan_value unit = {.kind = PLAN_VALUE_UNIT};
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, region}, &unit, 0);
    frame.context = instances_context_plan_value_clone(context);
    struct core_eval_scope frame_scope = core_regions_item_as_core_eval_scope(&frame);
    for (uint32_t index = 0; index < items.count; index++) {
        frame.index = (struct size_option){true, index};
        frame.value = &items.at[index];
        struct plan_value_option moved = {};
        for (uint32_t i = 0; i < fields.count; i++) {
            const struct lists_bound *f = &fields.at[i];
            if (!f->again) {
                moved = (struct plan_value_option){};
                if (f->pixels.some) {
                    struct f64_x2_option offset =
                        pixels_run(&f->pixels.value, &run->scratch, p, &frame_scope);
                    if (offset.some)
                        moved = (struct plan_value_option){true, offset_record(offset.value)};
                }
                bytes += moved.some ? PIXELS_BYTES : 0;
            }
            if (moved.some) {
                struct bool_option own = lists_translate(f->field);
                struct plan_value kept =
                    own.some && own.value ? plan_value_clone(&moved.value) : number_value(0);
                PUSH(&values, kept);
                continue;
            }
            if (f->again) {
                struct plan_value *last = LAST(values);
                if (last) {
                    struct plan_value copy = plan_value_clone(last);
                    PUSH(&values, copy);
                }
                continue;
            }
            struct plan_value value = {};
            struct trap refusal = {};
            if (!exec_body_run_with(&f->body, &run->scratch, p, &frame_scope, &value, &refusal)) {
                *error = trap_at(refusal, (struct read_site){READ_SITE_BINDING, .binding = f->binding});
                return false;
            }
            value = core_eval_one_nan(value);
            bytes = sat_add(bytes, plan_value_text_len(&value));
            PUSH(&values, value);
        }
        if (bytes > remaining) {
            *out = false;
            return true;
        }
    }
    run->budget.value += bytes;
    struct siblings_leaves_plan_value leaves = {
        .path = path,
        .items = plan_value_clone(items_value),
        .fixed = prior->fixed,
    };
    struct size_properties_field_pair_list refreshed_fields = {};
    for (uint32_t i = 0; i < fields.count; i++)
        PUSH(&refreshed_fields, {fields.at[i].at, fields.at[i].field});
    state->next = (struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option){
        true, {leaves, {true, refreshed_plan_value_new(refreshed_fields, values)}}};
    *out = true;
    return true;
}

bool gated_walk_tabs_waiting_refresh(struct gated_walk_tabs_waiting *self, uint32_t region,
                                     const struct core_regions_region *exec, struct slice path,
                                     const struct plan_value *list, struct core_eval_scope *scope,
                                     const struct instances_context_plan_value *context,
                                     struct core_regions_run *run, bool *out, struct trap *error) {
    return walk_refresh(self->forest, self->p, &self->list, region, exec, path, list, scope, context, run,
                        out, error);
}

bool gated_walk_ungated_refresh(struct gated_walk_ungated *self, uint32_t region,
                                const struct core_regions_region *exec, struct slice path,
                                const struct plan_value *list, struct core_eval_scope *scope,
                                const struct instances_context_plan_value *context,
                                struct core_regions_run *run, bool *out, struct trap *error) {
    return walk_refresh(self->forest, self->p, &self->list, region, exec, path, list, scope, context, run,
                        out, error);
}

// gated_lists.rs:193-219
static void walk_hold(struct forest *forest, const struct plan *p, struct gated_list_option *list,
                      uint32_t region, struct slice path, struct plan_value value, size_t spent,
                      struct core_tree_node_plan_value_list rows) {
    if (value.kind != PLAN_VALUE_LIST)
        return;
    struct lists_bound_list_option bound_fields = {};
    struct trap ignored = {};
    if (!lists_bound(forest, p, region, &bound_fields, &ignored) || !bound_fields.some)
        return;
    if (!list->some || value.list.count != rows.count)
        return;
    size_t charged = 0;
    for (uint32_t r = 0; r < rows.count; r++)
        charged += charged_bytes(&rows.at[r], bound_fields.value);
    struct siblings_leaves_plan_value leaves = {.path = path, .fixed = spent - charged, .items = value};
    list->value.next =
        (struct siblings_leaves_plan_value_refreshed_plan_value_option_pair_option){true, {leaves, {}}};
}

void gated_walk_tabs_waiting_hold(struct gated_walk_tabs_waiting *self, uint32_t region, struct slice path,
                                  struct plan_value list, size_t spent,
                                  struct core_tree_node_plan_value_list rows) {
    walk_hold(self->forest, self->p, &self->list, region, path, list, spent, rows);
}

void gated_walk_ungated_hold(struct gated_walk_ungated *self, uint32_t region, struct slice path,
                             struct plan_value list, size_t spent,
                             struct core_tree_node_plan_value_list rows) {
    walk_hold(self->forest, self->p, &self->list, region, path, list, spent, rows);
}
