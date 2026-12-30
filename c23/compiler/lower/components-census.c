// contract/lower/src/components_census.rs
#include "lower.h"

static struct component_census *framing_census_entry_mut(struct framing_census *self, struct slice name);
static struct slice_size_map components_census_count_remaining_inline_uses(
    const struct expanded *full_ex, const struct components_admit_prepared *selective);

// The emitted defs of one base component, and whether any of them is framed.
struct census_emitted {
    struct slice_list defs;
    bool framed;
};
MAP(census_emitted_map, struct slice, struct census_emitted, slice_order);

static void census_count_instances(struct slice_size_map *counts, struct instance_list instances) {
    for (uint32_t i = 1; i < instances.count; i++) {
        size_t *count = slice_size_map_entry(counts, instances.at[i].component, nullptr);
        *count += 1;
    }
}

// Each use that a kept body still writes is no longer inline.
static void census_release_use(struct slice_size_map *counts, const struct ast_node *node) {
    if (node->kind != AST_NODE_USE)
        return;
    size_t *total = slice_size_map_get(*counts, node->use.name);
    if (total)
        *total = *total > 0 ? *total - 1 : 0;
}

// components_census.rs:27-33
struct slice framing_stage_as_str(enum framing_stage self) {
    switch (self) {
    case FRAMING_STAGE_DISPLAY:
        return TEXT("display");
    case FRAMING_STAGE_FRAME:
        return TEXT("frame");
    case FRAMING_STAGE_FALLBACK:
        return TEXT("fallback");
    }
    UNREACHABLE("framing_stage_as_str: no such stage");
}

// components_census.rs:74-93
struct framing_census framing_census_new(const struct ast_file *file) {
    struct framing_census census = {};
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        PUSH(&census.components,
             ((struct component_census){.name = c->name, .span = c->span, .stage = FRAMING_STAGE_FALLBACK}));
    }
    return census;
}

// components_census.rs:95-97
static struct component_census *framing_census_entry_mut(struct framing_census *self, struct slice name) {
    EACH (c, self->components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

// components_census.rs:100-107
void framing_census_reject_all_unset(struct framing_census *self, struct slice reason) {
    EACH (c, self->components) {
        if (!c->rejection_reason.some) {
            c->stage = FRAMING_STAGE_FALLBACK;
            c->rejection_reason = (struct slice_option){true, reason};
        }
    }
}

// components_census.rs:110-117
void framing_census_reject(struct framing_census *self, struct slice name, struct slice reason) {
    struct component_census *c = framing_census_entry_mut(self, name);
    if (!c)
        return;
    c->stage = FRAMING_STAGE_FALLBACK;
    if (!c->rejection_reason.some)
        c->rejection_reason = (struct slice_option){true, reason};
}

// components_census.rs:120-125
void framing_census_drop_candidate(struct framing_census *self, struct slice name, struct slice reason) {
    struct component_census *c = framing_census_entry_mut(self, name);
    if (!c)
        return;
    c->stage = FRAMING_STAGE_FALLBACK;
    c->rejection_reason = (struct slice_option){true, reason};
}

// components_census.rs:128-148
void framing_census_set_contexts(struct framing_census *self, struct slice name,
                                 struct syntax_span_context_key_option_slice_option_triple_list entries) {
    struct component_census *c = framing_census_entry_mut(self, name);
    if (!c)
        return;
    c->context_counts = (struct slice_size_map){};
    EACH (e, entries) {
        struct slice label = TEXT("tainted");
        if (e->second.some) {
            struct slice suffix = context_key_suffix(e->second.value);
            label = suffix.length ? suffix : TEXT("default");
        } else if (e->third.some) {
            label = e->third.value;
        }
        size_t *count = slice_size_map_entry(&c->context_counts, label, nullptr);
        *count += 1;
    }
}

// components_census.rs:151-159
void framing_census_mark_entry_fallback(struct framing_census *self) {
    self->used_entry_fallback = true;
    EACH (c, self->components) {
        c->stage = FRAMING_STAGE_FALLBACK;
        if (!c->rejection_reason.some)
            c->rejection_reason = (struct slice_option){true, TEXT("entry-fallback-reexpanded")};
    }
}

// components_census.rs:162-219
void framing_census_finalize(struct framing_census *self, const struct plan *plan,
                             const struct expanded *full_ex,
                             const struct components_admit_prepared *selective, bool used_entry_fallback) {
    self->used_entry_fallback |= used_entry_fallback;
    self->plan_nodes = plan->nodes.count;
    self->total_compiled_uses = plan->component_uses.count;
    self->final_defs = (struct slice_list){};
    for (uint32_t i = 0; i < plan->component_defs.count; i++)
        PUSH(&self->final_defs, plan_str(plan, plan->component_defs.at[i].name));

    struct u32_set framed = {};
    EACH (f, plan->component_def_frames)
        u32_set_add(&framed, f->def);

    // Map each base component name to its emitted def names and whether any def is framed.
    struct census_emitted_map by_base = {};
    for (uint32_t i = 0; i < plan->component_defs.count; i++) {
        struct slice name = plan_str(plan, plan->component_defs.at[i].name);
        struct slice base = name;
        slice_split_once(name, TEXT("$"), &base, nullptr);
        struct census_emitted *entry = census_emitted_map_entry(&by_base, base, nullptr);
        PUSH(&entry->defs, name);
        entry->framed |= u32_set_has(framed, i);
    }

    // Count remaining inline uses directly from instances minus retained `Node::Use` sites.
    struct slice_size_map inline_counts = components_census_count_remaining_inline_uses(full_ex, selective);
    size_t total_inline = 0;
    EACH (c, self->components) {
        struct census_emitted found = {};
        if (census_emitted_map_remove(&by_base, c->name, &found)) {
            c->final_defs = found.defs;
            c->stage = found.framed ? FRAMING_STAGE_FRAME : FRAMING_STAGE_DISPLAY;
            c->rejection_reason = (struct slice_option){};
        } else {
            c->final_defs = (struct slice_list){};
            c->stage = FRAMING_STAGE_FALLBACK;
            if (!c->rejection_reason.some)
                c->rejection_reason = (struct slice_option){
                    true, used_entry_fallback ? TEXT("entry-fallback-reexpanded") : TEXT("fallback")};
        }
        size_t *remaining = slice_size_map_get(inline_counts, c->name);
        c->remaining_inline_uses = remaining ? *remaining : 0;
        total_inline += c->remaining_inline_uses;
    }
    self->remaining_inline_uses = total_inline;
}

// components_census.rs:222-247
struct slice framing_census_to_json_string(const struct framing_census *self) {
    struct json_list components = {};
    EACH (c, self->components) {
        struct json counts = json_object();
        EACH (e, c->context_counts)
            json_set(&counts, e->key, json_u64(e->value));
        struct json reason = c->rejection_reason.some ? json_text(c->rejection_reason.value) : json_null();
        PUSH(&components, OBJECT({TEXT("name"), json_text(c->name)},
                                 {TEXT("span"), OBJECT({TEXT("line"), json_u64(c->span.line)},
                                                       {TEXT("col"), json_u64(c->span.col)},
                                                       {TEXT("end_col"), json_u64(c->span.end_col)},
                                                       {TEXT("source_id"), json_u64(c->span.source_id)})},
                                 {TEXT("stage"), json_text(framing_stage_as_str(c->stage))},
                                 {TEXT("rejection_reason"), reason}, {TEXT("context_counts"), counts},
                                 {TEXT("final_defs"), json_texts(c->final_defs)},
                                 {TEXT("remaining_inline_uses"), json_u64(c->remaining_inline_uses)}));
    }
    return json_print(OBJECT({TEXT("components"), json_array(components)},
                             {TEXT("final_defs"), json_texts(self->final_defs)},
                             {TEXT("total_compiled_uses"), json_u64(self->total_compiled_uses)},
                             {TEXT("remaining_inline_uses"), json_u64(self->remaining_inline_uses)},
                             {TEXT("plan_nodes"), json_u64(self->plan_nodes)},
                             {TEXT("used_entry_fallback"), json_bool(self->used_entry_fallback)}));
}

// components_census.rs:250-294
static struct slice_size_map components_census_count_remaining_inline_uses(
    const struct expanded *full_ex, const struct components_admit_prepared *selective) {
    struct slice_size_map counts = {};
    if (!selective) {
        census_count_instances(&counts, full_ex->instances);
        return counts;
    }
    census_count_instances(&counts, selective->expanded.instances);
    EACH (body, selective->expanded.body_instances)
        census_count_instances(&counts, body->value);

    EACH (node, ast_node_walk(selective->expanded.root.view))
        census_release_use(&counts, *node);
    struct slice_set kept = {};
    EACH (d, selective->defs)
        slice_set_add(&kept, d->first);
    for (uint32_t i = 1; i < selective->called.count; i++) {
        const struct ast_component *c = &selective->called.at[i];
        if (!slice_set_has(kept, c->name)
            || !slice_instance_list_map_has(selective->expanded.body_instances, c->name))
            continue;
        EACH (node, ast_node_walk(c->view))
            census_release_use(&counts, *node);
    }
    return counts;
}

// components_census.rs:297-299
bool components_census_env_enabled(void) {
    struct slice_option value = environment(TEXT("EXACT_FRAMING_CENSUS"));
    return value.some && value.value.length > 0 && !slice_is(value.value, "0");
}

// components_census.rs:302-304
void components_census_emit_env_report(const struct framing_census *census) {
    print_error(format("EXACT_FRAMING_CENSUS {}\n", framing_census_to_json_string(census)));
}

// components_census.rs:307-330
struct slice components_census_site_drop_reason(
    struct syntax_span_context_key_option_slice_option_triple_list all, bool had_valid_ctx, bool had_groups) {
    if (!all.count)
        return TEXT("no-reachable-uses");
    if (!had_valid_ctx) {
        bool only_unproved = true;
        EACH (e, all) {
            if (!(e->third.some && slice_is(e->third.value, "unproved_tint"))) {
                only_unproved = false;
                break;
            }
        }
        return only_unproved ? TEXT("unproved-svg-tint") : TEXT("tainted-or-missing-a11y-template");
    }
    return had_groups ? TEXT("ambiguous-use-span") : TEXT("insufficient-context-uses");
}

// components_census.rs:333-345
void components_census_record_pruned(struct framing_census *census, struct slice_set before,
                                     struct slice_set after, struct slice reason) {
    if (!census)
        return;
    EACH (name, before) {
        if (!slice_set_has(after, *name))
            framing_census_drop_candidate(census, *name, reason);
    }
}
