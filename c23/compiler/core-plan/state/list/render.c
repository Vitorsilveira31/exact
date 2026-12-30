// engine/core-plan/src/state/list/render.rs
#include "../../core-plan.h"

static bool list_list_with_row_inputs_bool(struct list_list *self, const struct plan *p,
                                           struct core_eval_scope *scope,
                                           bool (*f)(void *context, struct core_eval_scope *), void *context);
static bool list_list_with_row_inputs_rendered_trap_result(
    struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
    bool (*f)(void *context, struct core_eval_scope *, struct rendered *out, struct trap *error),
    void *context, struct rendered *out, struct trap *error);

// A check can start reading the enclosing item even if its result stays equal. Record that
// dependency on the staged list for as long as measurements survive.
struct list_inputs {
    struct list_list *self;
    const struct plan *p;
};

static void list_record_read(void *context, struct window_read read) {
    struct list_inputs *inputs = context;
    struct sole_site *site = inputs->self->site;
    if (read.kind == WINDOW_READ_PROP
        && (instances_context_plan_value_component_prop(&site->context, read.prop) != nullptr
            || sole_site_literal_argument(site, inputs->p, read.prop)))
        return;
    inputs->self->row_enclosing = true;
}

struct list_check {
    const struct row_style *style;
    const struct plan *p;
    struct core_eval_scratch *scratch;
    struct list_list *list;
    size_t index;
};

static bool list_check_unchanged(void *context, struct core_eval_scope *scope) {
    struct list_check *check = context;
    const struct template_keyed *row = list_list_row(check->list, check->index);
    return row_style_unchanged(check->style, check->p, scope, check->scratch, check->list->site, &row->item,
                               check->index);
}

struct list_occurrence {
    const struct rows_program *program;
    const struct template_occurrence *row;
    struct instances_instances_plan_value *live;
    struct sole *hook;
};

static bool list_run_occurrence(void *context, struct core_eval_scope *scope, struct rendered *out,
                                struct trap *error) {
    struct list_occurrence *call = context;
    return call->program->links.occurrence(call->program->program, call->row, scope, call->live, call->hook,
                                           out, error);
}

// render.rs:14-18
bool window_reads_keeps(const struct window_reads *self, const struct plan *p, uint32_t region,
                        bool needs_parent) {
    return !needs_parent && self->section.some && list_list_section_rows(p, self->region, region).some;
}

// render.rs:20-22
bool window_reads_tracks_owned(const struct window_reads *self) {
    (void)self;
    return true;
}

// render.rs:24-26
struct row_style_option *window_reads_row_style(struct window_reads *self, uint32_t region) {
    return self->region == region ? &self->style : nullptr;
}

// render.rs:28-31
void window_reads_entered_fill(const struct window_reads *self) {
    // A fill can read a captured item directly from its caller's context.
    *self->row_enclosing = true;
}

// render.rs:33-35
bool window_reads_collects_panel_facts(const struct window_reads *self) {
    (void)self;
    return true;
}

// render.rs:37-39
void window_reads_panel_facts(struct window_reads *self, struct any facts) {
    self->facts = BOX(*(struct tabs_facts *)facts.at);
}

// render.rs:41-43
bool window_reads_keeps_window(const struct window_reads *self, uint32_t arg1) {
    (void)self;
    (void)arg1;
    return false;
}

// render.rs:44-46
bool window_reads_selects_panels(const struct window_reads *self) {
    (void)self;
    return false;
}

// render.rs:48-48
void window_reads_begin(struct window_reads *self) {
    (void)self;
}

// render.rs:49-55
bool window_reads_charge_outer(struct window_reads *self, const struct plan *arg1, size_t bytes,
                               struct trap *error) {
    (void)arg1;
    if (bytes > self->left) {
        *error = trap_at((struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}},
                         (struct read_site){.kind = READ_SITE_REGION, .region = self->region});
        return false;
    }
    self->left -= bytes;
    return true;
}

// render.rs:56-58
void window_reads_release_outer(struct window_reads *self, size_t bytes) {
    self->left = bytes > SIZE_MAX - self->left ? SIZE_MAX : self->left + bytes;
}

// render.rs:59-74
bool window_reads_render(struct window_reads *self, struct forest *arg1, struct sole_site site,
                         const struct plan *p, struct core_eval_scope *scope,
                         struct slice_u32_plan_value_map_map writes,
                         struct instances_instances_plan_value *live,
                         struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    (void)arg1;
    // A loop inside one of the section's rows is not the section's own.
    struct section_slice_option taken = TAKE(&self->section);
    if (!taken.some)
        UNREACHABLE("section rows");
    struct section_slice section = taken.value;
    struct u32_option card = list_list_section_rows(p, self->region, site.region);
    if (!card.some)
        UNREACHABLE("section card");
    struct sole hook = window_reads_as_sole(self);
    bool rows = section_slice_render(&section, &hook, &site, card.value, p, scope, writes, live, out, error);
    self->section = (struct section_slice_option){true, section};
    return rows;
}

// render.rs:79-84
struct size_set row_facts_reads(const struct row_facts *self) {
    // A style that owns every read already keeps the full subscription set.
    if (self->style.some && !self->reads.count)
        return self->style.value.second->reads;
    return self->reads;
}

// render.rs:86-106
bool row_facts_changed(const struct row_facts *self, struct list_list *list, size_t index,
                       const struct plan *p, struct core_eval_scope *scope, struct core_eval_scratch *scratch,
                       struct size_set changed) {
    if (!self->style.some) {
        EACH (x, self->reads)
            if (size_set_has(changed, *x))
                return true;
        return false;
    }
    size_t only = self->style.value.first;
    const struct row_style *style = self->style.value.second;
    struct size_set reads = row_facts_reads(self);
    bool found = false, second = false;
    size_t cell = 0;
    EACH (x, reads) {
        if (!size_set_has(changed, *x))
            continue;
        if (found) {
            second = true;
            break;
        }
        found = true;
        cell = *x;
    }
    if (!found)
        return false;
    if (self->reads.count && (only != cell || second))
        return true;
    struct list_check check = {style, p, scratch, list, index};
    return !list_list_with_row_inputs_bool(list, p, scope, list_check_unchanged, &check);
}

// render.rs:112-136
static bool list_list_with_row_inputs_bool(struct list_list *self, const struct plan *p,
                                           struct core_eval_scope *scope,
                                           bool (*f)(void *context, struct core_eval_scope *),
                                           void *context) {
    if (!self->site->frames.count || self->row_enclosing)
        return f(context, scope);
    struct list_inputs inputs = {self, p};
    return template_window_inputs_bool(&self->site->context, scope, list_record_read, &inputs, f, context);
}

// render.rs:112-136
static bool list_list_with_row_inputs_rendered_trap_result(
    struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
    bool (*f)(void *context, struct core_eval_scope *, struct rendered *out, struct trap *error),
    void *context, struct rendered *out, struct trap *error) {
    if (!self->site->frames.count || self->row_enclosing)
        return f(context, scope, out, error);
    struct list_inputs inputs = {self, p};
    return template_window_inputs_rendered_trap_result(&self->site->context, scope, list_record_read, &inputs,
                                                       f, context, out, error);
}

// render.rs:140-144
bool list_list_changed_edge(struct list_list *self, struct size_size_pair arg1, struct size_size_pair arg2) {
    if (!self->section_space.some)
        return false;
    struct section_space space = self->section_space.value;
    size_t a = arg1.first, old = arg1.second, b = arg2.first, fresh = arg2.second;
    return (a == 0) != (b == 0) || (section_space_follows_end(space) && (a + 1 == old) != (b + 1 == fresh));
}

// render.rs:147-181
bool list_list_read_rows(struct list_list *self, size_t i, const struct rows_program *program,
                         const struct plan *p, struct core_eval_scope *scope, struct section_option *out,
                         struct trap *error) {
    struct instances_instances_plan_value previous = {};
    struct section_slice_option slice = list_list_slice(self, i, program, &previous);
    if (!slice.some) {
        *out = (struct section_option){};
        return true;
    }
    slice.value.keys_only = true;
    struct window_reads window = {
        .row_enclosing = &self->row_enclosing,
        .left = MAX_STRING,
        .region = self->site->region,
        .section = slice,
    };
    struct template_occurrence row = {
        .plan = p,
        .at = {self->site->region, self->site->path, &self->site->context},
        .depth = self->site->depth,
        .previous = &previous,
        .writes = {},
        .keyed = list_list_row(self, i),
        .index = i,
    };
    struct instances_instances_plan_value live = {};
    struct sole hook = window_reads_as_sole(&window);
    struct rendered discarded = {};
    if (!program->links.occurrence(program->program, &row, scope, &live, &hook, &discarded, error))
        return false;
    *out = window.section.some ? window.section.value.built : (struct section_option){};
    return true;
}

// render.rs:183-260
bool list_list_render(struct list_list *self, struct core_plan_list_child child,
                      const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope,
                      const struct instances_instances_plan_value *previous,
                      struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live,
                      size_t left,
#if CORE_PLAN_LIST_SELECTION
                      struct size_set_option *initial,
#endif
                      struct rendered_child *out, struct trap *error) {
    struct window_reads window = {
        .row_enclosing = &self->row_enclosing,
        .left = left,
        .region = self->site->region,
        .section = child.kind == CORE_PLAN_LIST_CHILD_ROW
                       ? list_list_slice(self, child.row, program, previous)
                       : (struct section_slice_option){},
    };
    struct core_tree_node_plan_value_list children = {};
    struct size_set reads = {};
    size_t bytes = 0;
    if (child.kind == CORE_PLAN_LIST_CHILD_ROW) {
        size_t i = child.row;
        struct template_occurrence row = {
            .plan = p,
            .at = {self->site->region, self->site->path, &self->site->context},
            .depth = self->site->depth,
            .previous = previous,
            .writes = writes,
            .keyed = list_list_row(self, i),
            .index = i,
        };
        struct sole hook = window_reads_as_sole(&window);
        struct list_occurrence call = {program, &row, live, &hook};
        struct rendered result = {};
        bool ok = list_list_with_row_inputs_rendered_trap_result(self, p, scope, list_run_occurrence, &call,
                                                                 &result, error);
        if (window.style.some) {
            struct size_set *scope_reads = scope->reads(scope->self);
            if (!scope_reads)
                UNREACHABLE("scope reads");
            EACH (x, window.style.value.reads)
                size_set_add(scope_reads, *x);
        }
        if (!ok)
            return false;
        if (self->section_space.some && section_space_places(self->section_space.value, i)) {
            if (!result.nodes.count) {
                *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
                return false;
            }
            struct core_tree_node_plan_value *section = &result.nodes.at[0];
            struct bool_bool_pair ends = {i == 0, i + 1 == list_list_len(self)};
            struct properties_field_plan_value_option_pair_mut_list fields = {};
            EACH (field, section->fields)
                PUSH(&fields, field);
            section_space_place(self->section_space.value, p, section->declaration, ends, fields);
        }
#if CORE_PLAN_LIST_SELECTION
        TRY(list_list_project_selection(self, p, scope, i, initial, &result.nodes, &result.reads, error));
#endif
        children = result.nodes;
        reads = result.reads;
        bytes = result.bytes;
    }
    // Only inputs read exclusively by captured checks can bypass the subtree.
    struct size_row_style_shared_pair_option style = {};
    if (window.style.some) {
        bool found = false;
        size_t cell = 0;
        EACH (x, window.style.value.reads) {
            if (!size_set_has(reads, *x)) {
                found = true;
                cell = *x;
                break;
            }
        }
        if (reads.count)
            EACH (x, window.style.value.reads)
                size_set_add(&reads, *x);
        if (found)
            style = (struct size_row_style_shared_pair_option){true, {cell, BOX(window.style.value)}};
    }
    out->node = nodes_view(self, child, children);
    out->section = window.section.some ? window.section.value.built : (struct section_option){};
    out->facts = (struct row_facts){.reads = reads, .style = style, .bytes = bytes, .panels = window.facts};
    return true;
}
