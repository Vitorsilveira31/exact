// engine/core-regions/src/template.rs
#include "core-regions.h"

enum : uint64_t { ARM_FLAGS_SCOPED = 1 };
enum : uint64_t { ARM_FLAGS_FORWARDS = 4 };
enum : uint64_t { ARM_FLAGS_LEAVES = 8 };
static const size_t ARM_FLAGS_PER_WORD = (64 / ARM_FLAGS_BITS);

static struct arm_flags template_arm_flags(const struct plan *p, const struct topology *tree,
                                           struct component_scope_list scopes,
                                           struct u32_u32_pair_list initializers);
static bool template_forwards_children(const struct topology *tree, const struct plan *p, uint32_t arm);

// The kind and field readers of `Template::declared`, kept by the resolver.
struct template_resolver {
    struct layout_kind_option (*kind)(void *context, const struct plan *, const struct nodes_row *);
    void *kind_context;
    bool (*field)(void *context, const struct plan *, struct bindings_row,
                  struct properties_field_option *out, struct slice *error);
    void *field_context;
};

// The kind of the root of the topology, with the plan it is read from.
struct template_root_context {
    const struct plan *p;
    struct layout_kind_option (*kind)(void *context, const struct plan *, const struct nodes_row *);
    void *kind_context;
};

static struct schedule_group arm_group(uint32_t arm) {
    return (struct schedule_group){.kind = SCHEDULE_GROUP_ARM, .arm = arm};
}

static struct schedule_group node_group(uint32_t node) {
    return (struct schedule_group){.kind = SCHEDULE_GROUP_NODE, .node = node};
}

static struct layout_kind_option template_root_kind(void *context, const struct nodes_row *root) {
    const struct template_root_context *c = context;
    return c->kind(c->kind_context, c->p, root);
}

// The node's kind, and the field of each of its bindings in order. The plan tables are plain
// lists, so every binding is read directly: the cache of an indexed table never applies.
static bool template_resolve(void *context, const struct plan *p, uint32_t id,
                             struct properties_field_u32_pair_list *fields, enum layout_kind *out,
                             struct slice *error) {
    const struct template_resolver *r = context;
    struct nodes_row n = plan_node(p, id);
    struct layout_kind_option k = r->kind(r->kind_context, p, &n);
    if (!k.some) {
        *error = TEXT("regions.arm-shape");
        return false;
    }
    for (uint32_t b = n.bindings.start; b < n.bindings.start + n.bindings.len; b++) {
        struct bindings_row row = plan_binding(p, b);
        struct properties_field_option resolved = {};
        if (!r->field(r->field_context, p, row, &resolved, error))
            return false;
        if (resolved.some)
            properties_field_push_binding_properties_field_u32_pair(
                resolved.value, fields, (struct properties_field_u32_pair){resolved.value, b});
    }
    *out = k.value;
    return true;
}

static int template_arm_slot_order(const void *a, const void *b) {
    return u32_u32_pair_compare(*(const struct u32_u32_pair *)a, *(const struct u32_u32_pair *)b);
}

// Marks the arm and each enclosing arm, stopping at the first one already marked.
static void template_mark_scoped(struct arm_flags *arms, const struct plan *p, uint32_t arm) {
    for (;;) {
        if (!arm_flags_mark(arms, arm, ARM_FLAGS_SCOPED))
            return;
        struct u32_option up = plan_region(p, plan_arm(p, arm)->region)->arm;
        if (!up.some)
            return;
        arm = up.value;
    }
}

// Whether the arm's only child is the branch `region`.
static bool template_fills(const struct topology *tree, uint32_t arm, uint32_t region) {
    struct schedule_site_option site = template_only_site(tree, arm_group(arm));
    return site.some && site.value.kind == SCHEDULE_SITE_BRANCH && site.value.branch == region;
}

// template.rs:642-675
bool template_template_declared(const struct plan *p, struct component_scope_list scopes,
                                bool (*unread)(struct bindings_row),
                                struct layout_kind_option (*kind)(void *context, const struct plan *,
                                                                  const struct nodes_row *),
                                void *kind_context,
                                bool (*field)(void *context, const struct plan *, struct bindings_row,
                                              struct properties_field_option *out, struct slice *error),
                                void *field_context, struct template_template *out, struct slice *error) {
    struct template_root_context root = {p, kind, kind_context};
    struct topology tree = {};
    if (!template_build_topology(p, scopes, template_root_kind, &root, &tree, error))
        return false;
    struct template_resolver *resolver =
        BOX(((struct template_resolver){kind, kind_context, field, field_context}));
    *out = (struct template_template){.tree = tree,
                                      .scopes = scopes,
                                      .unread = unread,
                                      .resolver = template_resolve,
                                      .resolver_context = resolver};
    return true;
}

// template.rs:677-704
bool template_template_lower_forest(struct template_template self, const struct plan *p,
                                    bool (*lower)(struct u8_list, struct core_eval_step_list *out,
                                                  struct slice *error),
                                    struct forest *out, struct slice *error) {
    struct u32_option root_rows_region = template_sole(&self.tree, p, self.tree.root);
    struct u32_u32_pair_list initializers = {};
    for (uint32_t i = 0; i < p->slots.count; i++)
        if (p->slots.at[i].owner.some)
            PUSH(&initializers, ((struct u32_u32_pair){p->slots.at[i].owner.value, i}));
    // Slots of different owners can be interleaved. Each arm reads in slot order.
    SORT(&initializers, template_arm_slot_order);
    struct arm_flags arms = template_arm_flags(p, &self.tree, self.scopes, initializers);
    struct u32_list scopes = {};
    EACH (scope, self.scopes)
        PUSH(&scopes, component_scope_pack(*scope));
    struct forest forest = {
        .tree = self.tree,
        .root_rows_region = root_rows_region,
        .resolver = self.resolver,
        .resolver_context = self.resolver_context,
        .bodies = step_arena_new(lower),
        .nodes = tree_declarations_u32_default(),
        .regions = tree_sparse_core_regions_region_u32_default(),
        .scopes = scopes,
        .calls = tree_sparse_components_call_shared_default(),
        .initializers = initializers,
        .arms = arms,
        .unread = self.unread,
    };
    if (!forest_validate_bodies(&forest, p, forest.tree.root, error))
        return false;
    *out = forest;
    return true;
}

// template.rs:709-711
bool template_reads_later(const struct nodes_row *node) {
    return node->handlers.len > 0 || node->surface.some;
}

// template.rs:715-772
static struct arm_flags template_arm_flags(const struct plan *p, const struct topology *tree,
                                           struct component_scope_list scopes,
                                           struct u32_u32_pair_list initializers) {
    size_t words = (p->arms.count ? p->arms.count - 1 : 0) / ARM_FLAGS_PER_WORD;
    struct arm_flags arms = {};
    arms.rest.at = allocate(words * sizeof *arms.rest.at);
    arms.rest.count = arms.rest.room = (uint32_t)words;

    EACH (node, p->nodes)
        if (template_reads_later(node) && node->arm.some)
            template_mark_scoped(&arms, p, node->arm.value);
    uint32_t uses = p->component_uses.count < scopes.count ? p->component_uses.count : scopes.count;
    for (uint32_t i = 0; i < uses; i++)
        if (scopes.at[i].slot_arm.some && p->component_uses.at[i].arm.some)
            template_mark_scoped(&arms, p, p->component_uses.at[i].arm.value);
    EACH (frame, p->component_use_frames)
        if (frame->action_args.len > 0) {
            const struct component_uses_row *use = plan_component_use(p, frame->use_id);
            if (use->arm.some)
                template_mark_scoped(&arms, p, use->arm.value);
        }
    // A read-only screen also needs its visit entry when requests read its state.
    EACH (input, p->visit_inputs) {
        const struct slots_row *slot = plan_slot(p, input->slot);
        if (slot->owner.some)
            template_mark_scoped(&arms, p, slot->owner.value);
    }
    // Mark local owners last so an owner cannot stop a handler's ancestor walk.
    EACH (init, initializers)
        arm_flags_mark(&arms, init->first, ARM_FLAGS_SCOPED);
    // A whole render asks this at each loop and condition, so settle it from the plan once.
    for (uint32_t arm = 0; arm < p->arms.count; arm++)
        if (template_forwards_children(tree, p, arm))
            arm_flags_mark(&arms, arm, ARM_FLAGS_FORWARDS);
    for (uint32_t id = 0; id < p->regions.count; id++)
        if (REFRESHES && template_plain_leaves(tree, p, id))
            arm_flags_mark(&arms, p->regions.at[id].arms.start, ARM_FLAGS_LEAVES);
    return arms;
}

// template.rs:776-804
bool template_plain_leaves(const struct topology *tree, const struct plan *p, uint32_t id) {
    const struct regions_row *region = &p->regions.at[id];
    if (region->kind != REGION_KIND_EACH || p->theme.count)
        return false;
    struct schedule_site_option only = template_only_site(tree, arm_group(region->arms.start));
    if (!only.some || only.value.kind != SCHEDULE_SITE_NODE)
        return false;
    uint32_t node = only.value.node;
    struct nodes_row row = plan_node(p, node);
    if (topology_children(tree, node_group(node)).count || row.handlers.len || row.surface.some)
        return false;
    uint32_t at = id;
    for (;;) {
        region = &p->regions.at[at];
        if (!(region->arm.some && template_fills(tree, region->arm.value, at)))
            return region->parent.some;
        at = plan_arm(p, region->arm.value)->region;
        if (p->regions.at[at].kind != REGION_KIND_WHEN)
            return false;
    }
}

// template.rs:808-829
// An arm with a single root can pass its span through a condition or component to the container
// that owns the next collection.
static bool template_forwards_children(const struct topology *tree, const struct plan *p, uint32_t arm) {
    enum region_kind kind = plan_region(p, plan_arm(p, arm)->region)->kind;
    if (kind == REGION_KIND_MATCH)
        return false;
    struct schedule_site_option site = template_only_site(tree, arm_group(arm));
    if (!site.some)
        return false;
    switch (site.value.kind) {
    case SCHEDULE_SITE_BRANCH:
        return p->regions.at[site.value.branch].kind == REGION_KIND_WHEN;
    case SCHEDULE_SITE_USE:
        return true;
    case SCHEDULE_SITE_NODE:
        // A keyed row of plain leaves needs only the row's own subscriptions.
        if (kind != REGION_KIND_EACH)
            return true;
        EACH (child, topology_children(tree, node_group(site.value.node))) {
            struct schedule_site child_site = packed_site_unpack(*child);
            if (child_site.kind != SCHEDULE_SITE_NODE
                || topology_children(tree, node_group(child_site.node)).count)
                return true;
        }
        return false;
    default:
        return false;
    }
}

// template.rs:831-836
struct schedule_site_option template_only_site(const struct topology *tree, struct schedule_group group) {
    struct packed_site_list sites = topology_children(tree, group);
    if (sites.count != 1)
        return (struct schedule_site_option){};
    return (struct schedule_site_option){true, packed_site_unpack(sites.at[0])};
}

// template.rs:838-843
struct u32_option template_single_node(struct forest *forest, struct schedule_group group) {
    struct schedule_site_option site = template_only_site(&forest->tree, group);
    if (!site.some || site.value.kind != SCHEDULE_SITE_NODE)
        return (struct u32_option){};
    return (struct u32_option){true, site.value.node};
}

// template.rs:846-851
struct u32_option template_sole(const struct topology *tree, const struct plan *p,
                                struct schedule_group group) {
    struct schedule_site_option site = template_only_site(tree, group);
    if (site.some && site.value.kind == SCHEDULE_SITE_BRANCH
        && p->regions.at[site.value.branch].kind == REGION_KIND_EACH)
        return (struct u32_option){true, site.value.branch};
    return (struct u32_option){};
}

// template.rs:855-859
void forest_scope_timed_arms(struct forest *self, const struct plan *p) {
    EACH (arm, plan_timed_arms(p))
        arm_flags_mark(&self->arms, *arm, ARM_FLAGS_SCOPED);
}

// template.rs:861-863
bool forest_scoped(struct forest *self, size_t arm) {
    return arm_flags_has(&self->arms, arm, ARM_FLAGS_SCOPED);
}

// template.rs:865-867
bool forest_forwards(struct forest *self, uint32_t arm) {
    return arm_flags_has(&self->arms, arm, ARM_FLAGS_FORWARDS);
}

// template.rs:869-872
bool forest_plain_leaves(struct forest *self, const struct regions_row *region) {
    size_t arm = region->arms.start;
    return arm_flags_has(&self->arms, arm, ARM_FLAGS_LEAVES) && !forest_scoped(self, arm);
}

// template.rs:874-876
bool forest_checked(struct forest *self, uint32_t id) {
    return arm_flags_has(&self->arms, id, ARM_FLAGS_CHECKED);
}

// template.rs:878-887
bool forest_render(struct forest *self, const struct plan *p, struct core_eval_scope *scope,
                   const struct instances_instances_plan_value *previous,
                   struct slice_u32_plan_value_map_map writes, struct sole *hook,
                   struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                   struct trap *error) {
    struct ungated gate = {};
    return gated_render_ungated(self, p, scope, previous, writes, &gate, hook, out, error);
}

// template.rs:890-901
bool forest_initialize_arm(struct forest *self, uint32_t arm, const struct plan *p,
                           struct core_regions_item *frame, struct u32_plan_value_map *out,
                           struct trap *error) {
    // Each slot can read the values initialized before it in this arm.
    EACH (pair, forest_arm_slots(self, arm)) {
        struct core_eval_scope scope = core_regions_item_as_core_eval_scope(frame);
        struct plan_value value = {};
        if (!forest_initial_slot(self, pair->second, p, &scope, &value, error))
            return false;
        u32_plan_value_map_put(&frame->initializing, pair->second, value);
    }
    *out = TAKE(&frame->initializing);
    return true;
}

// template.rs:905-907
struct u32_option forest_rows_region(struct forest *self) {
    return self->root_rows_region;
}

// template.rs:913-923
bool forest_occurrences(struct forest *self, uint32_t region, const struct plan *p,
                        struct core_eval_scope *scope, struct template_kept *kept, struct occurrences *out,
                        struct trap *error) {
    struct core_regions_region exec = {};
    if (!forest_region_exec(self, p, region, &exec, error)
        || !core_regions_region_occurrences_with_runs(&exec, p, scope, region, kept, out, error)) {
        *error = trap_at(*error, (struct read_site){.kind = READ_SITE_REGION, .region = region});
        return false;
    }
    return true;
}

// template.rs:927-946
struct plan_value_option forest_short(struct forest *self, uint32_t region, size_t least,
                                      const struct plan *p, struct core_eval_scope *scope) {
    struct size_set_option earlier = {};
    struct size_set *reads = scope->reads(scope->self);
    if (reads)
        earlier = (struct size_set_option){true, size_set_clone(*reads)};
    struct core_regions_region exec = {};
    struct core_eval_scratch scratch = {};
    struct plan_value items = {};
    struct trap failure = {};
    if (forest_region_exec(self, p, region, &exec, &failure)
        && core_regions_region_subject(&exec, p, scope, &scratch, &items, &failure)
        && items.kind == PLAN_VALUE_LIST && items.list.count < least)
        return (struct plan_value_option){true, items};
    reads = scope->reads(scope->self);
    if (reads && earlier.some)
        *reads = earlier.value;
    return (struct plan_value_option){};
}

// template.rs:951-981
bool forest_appended(struct forest *self, uint32_t region, const struct plan *p,
                     struct core_eval_scope *scope, struct template_kept *kept, size_t len, size_t bytes,
                     struct plan_value_list suffix, struct occurrences_option *out, struct trap *error) {
    struct read_site site = {.kind = READ_SITE_REGION, .region = region};
    struct core_regions_region program = {};
    if (!forest_region_exec(self, p, region, &program, error)) {
        *error = trap_at(*error, site);
        return false;
    }
    *out = (struct occurrences_option){};
    if (!program.key.some)
        return true;
    if (!delivered_own(plan_code_at(p, p->regions.at[region].key)))
        return true;
    struct core_regions_budget budget = {bytes};
    struct size_template_keyed_pair_list_option keyed = {};
    if (!core_regions_region_end_keys(&program, suffix, &program.key.value, p, scope, region, kept, len,
                                      &budget, &keyed, error)) {
        *error = trap_at(*error, site);
        return false;
    }
    if (!keyed.some)
        return true;
    struct occurrences value = {.len = len + suffix.count, .keyed = keyed.value};
    if (suffix.count) {
        struct size_size_size_triple_list runs = {};
        PUSH(&runs, ((struct size_size_size_triple){0, 0, len}));
        value.runs = (struct size_size_size_triple_list_option){true, runs};
    }
    *out = (struct occurrences_option){true, value};
    return true;
}

// template.rs:985-993
bool forest_occurrence(struct forest *self, const struct template_occurrence *row,
                       struct core_eval_scope *scope, struct instances_instances_plan_value *live,
                       struct sole *hook, struct rendered *out, struct trap *error) {
    struct ungated gate = {};
    return gated_occurrence_ungated(self, row, scope, live, &gate, hook, out, error);
}
