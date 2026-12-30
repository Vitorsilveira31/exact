// engine/core-plan/src/mounts.rs
#include "core-plan.h"

static struct component_cache *mounts_mounts_selected_cache(uint32_t select,
                                                            const struct mounts_mounts *self);
static bool mounts_mounts_page_region(uint32_t select, const struct mounts_mounts *self, uint32_t arm);

// A boundary that never stops the walk.
static bool mounts_never(void *, uint32_t, uint32_t, bool) {
    return false;
}

// mounts.rs:13-17
struct u32_list mounts_ancestor_nodes(const struct plan *p, struct u32_option start,
                                      struct u32_option start_arm) {
    struct component_cache index = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &index);
    return mounts_mounts_ancestors_until(UINT32_MAX, &mounts, start, start_arm, nullptr, nullptr,
                                         mounts_never, nullptr);
}

// mounts.rs:21-31
bool mounts_leaf_test(const struct plan *p, uint32_t arg1) {
    // The Rust closure indexes a table of the nodes that hold something; here each question scans the plan.
    if (arg1 >= p->nodes.count)
        panic(format("index out of bounds: the len is {} but the index is {}", p->nodes.count, arg1));
    EACH (n, p->nodes) {
        if (n->parent.some && n->parent.value == arg1)
            return false;
    }
    struct u32_list mount_parents = sites_mount_parents(p);
    EACH (id, mount_parents) {
        if (*id == arg1)
            return false;
    }
    return true;
}

// mounts.rs:51-66
struct mounts_calls *mounts_calls_new(const struct plan *p) {
    struct mounts_calls *calls = NEW(struct mounts_calls);
    EACH (slot, p->component_slots) {
        struct component_slots_row_ref_list *outlets =
            u32_component_slots_row_ref_list_map_entry(&calls->outlets, slot->def, nullptr);
        PUSH(outlets, slot);
    }
    struct component_scope_list scopes = components_component_scopes(p);
    uint32_t count = p->component_uses.count < scopes.count ? p->component_uses.count : scopes.count;
    for (uint32_t i = 0; i < count; i++) {
        const struct component_uses_row *u = &p->component_uses.at[i];
        struct component_scope scope = scopes.at[i];
        uint32_t arm = plan_component_def(p, u->def)->arm;
        struct mounts_entries *body = u32_mounts_entries_map_entry(&calls->entries, arm, nullptr);
        PUSH(&body->bodies, {u, component_scope_links_caller(scope, u)});
        if (scope.slot_arm.some) {
            struct mounts_entries *fill =
                u32_mounts_entries_map_entry(&calls->entries, scope.slot_arm.value, nullptr);
            PUSH(&fill->fills, u);
        }
    }
    return calls;
}

// mounts.rs:70-79
bool mounts_calls_carries(struct mounts_calls *self, const struct plan *p, struct u32_option start,
                          uint32_t owner) {
    if (!start.some)
        return false;
    uint32_t body = plan_component_def(p, owner)->arm;
    if (plan_frame_cut(p, start, (struct u32_option){true, body}).some)
        return true;
    struct u32_u32_pair key = {start.value, owner};
    bool *linked = u32_u32_pair_bool_map_get(self->linked, key);
    if (linked)
        return *linked;
    bool reached = mounts_calls_reaches(self, p, start.value, body);
    u32_u32_pair_bool_map_put(&self->linked, key, reached);
    return reached;
}

// mounts.rs:81-101
bool mounts_calls_reaches(struct mounts_calls *self, const struct plan *p, uint32_t start, uint32_t body) {
    struct u32_set seen = {};
    struct u32_list stack = {};
    PUSH(&stack, start);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t arm = *top;
        if (arm == body)
            return true;
        if (!u32_set_add(&seen, arm))
            continue;
        struct u32_option parent = plan_region(p, plan_arm(p, arm)->region)->arm;
        if (parent.some) {
            PUSH(&stack, parent.value);
            continue;
        }
        struct mounts_entries *entries = u32_mounts_entries_map_get(self->entries, arm);
        if (!entries)
            continue;
        EACH (pair, entries->bodies) {
            if (pair->second && pair->first->arm.some)
                PUSH(&stack, pair->first->arm.value);
        }
        EACH (u, entries->fills) {
            if ((*u)->arm.some)
                PUSH(&stack, (*u)->arm.value);
        }
    }
    return false;
}

// mounts.rs:138-140
struct u32_list mounts_mounts_ancestors(const struct mounts_mounts *self, const struct nodes_row *node) {
    return mounts_mounts_ancestors_until(UINT32_MAX, self, node->parent, node->arm, nullptr, nullptr,
                                         mounts_never, nullptr);
}

struct mounts_child_site {
    void (*visit)(void *context, uint32_t, uint32_t, uint32_t);
    void *context;
    uint32_t child;
};

static bool mounts_visit_parent(void *context, uint32_t parent, uint32_t order, bool) {
    struct mounts_child_site *site = context;
    site->visit(site->context, site->child, parent, order);
    return true;
}

// mounts.rs:159-172
void mounts_mounts_visit_child_sites(const struct mounts_mounts *self,
                                     void (*visit)(void *context, uint32_t, uint32_t, uint32_t),
                                     void *context) {
    const struct plan *p = self->plan;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (n->parent.some) {
            visit(context, i, n->parent.value, n->order);
        } else if (n->arm.some) {
            struct mounts_child_site site = {visit, context, i};
            mounts_mounts_ancestors_until(UINT32_MAX, self, (struct u32_option){}, n->arm, nullptr, nullptr,
                                          mounts_visit_parent, &site);
        }
    }
}

// mounts.rs:177-182
struct mounts_mounts mounts_mounts_new(const struct plan *plan, struct component_cache *index) {
    return (struct mounts_mounts){plan, index};
}

// Checking the mask only at construction leaves the parent walk in
// products that hide text without mounting components.
// mounts.rs:186-188
static struct component_cache *mounts_mounts_selected_cache(uint32_t select,
                                                            const struct mounts_mounts *self) {
    return select & COMPONENTS ? self->components : nullptr;
}

static bool mounts_allowed(const struct nodes_row *node, bool nearest) {
    struct generated_node_type_option type = generated_node_type_from_wire(node->node_type);
    if (!type.some)
        return false;
    switch (type.value) {
    case GENERATED_NODE_TYPE_VIEW:
    case GENERATED_NODE_TYPE_SCROLL_VIEW:
        return true;
    case GENERATED_NODE_TYPE_LIST:
    case GENERATED_NODE_TYPE_PRESSABLE:
    case GENERATED_NODE_TYPE_CANVAS:
        return !nearest;
    default:
        return false;
    }
}

struct mounts_independent_check {
    const struct plan *plan;
    bool nearest;
    bool valid;
};

static bool mounts_independent_boundary(void *context, uint32_t id, uint32_t, bool first) {
    struct mounts_independent_check *check = context;
    struct nodes_row node = plan_node(check->plan, id);
    check->valid = check->valid && mounts_allowed(&node, check->nearest && first);
    return !check->valid;
}

// mounts.rs:190-229
bool mounts_mounts_independent(const struct mounts_mounts *self, const struct nodes_row *n) {
    const struct plan *p = self->plan;
    // A native caption owns its whole subtree, even through a wrapper.
    struct nodes_row site = *n;
    bool nearest = true;
    struct u32_option parent;
    while ((parent = sites_enclosing_row(p, &site)).some) {
        site = plan_node(p, parent.value);
        if (!mounts_allowed(&site, nearest))
            return false;
        nearest = false;
    }
    if (!p->component_defs.count || !site.arm.some)
        return true;
    struct component_cache *cache = mounts_mounts_selected_cache(UINT32_MAX, self);
    if (!cache)
        return false;
    uint32_t root = site.arm.value;
    struct u32_option up = plan_region(p, plan_arm(p, root)->region)->arm;
    while (up.some) {
        root = up.value;
        up = plan_region(p, plan_arm(p, root)->region)->arm;
    }
    struct u32_bool_pair key = {root, nearest};
    bool *known = u32_bool_pair_bool_map_get(cache->independent, key);
    if (known)
        return *known;
    struct mounts_independent_check check = {p, nearest, true};
    struct u32_list parents = mounts_mounts_ancestors_until(UINT32_MAX, self, (struct u32_option){},
                                                            (struct u32_option){true, root}, nullptr, nullptr,
                                                            mounts_independent_boundary, &check);
    bool value = check.valid;
    // Leave a missing container in an ordinary region to the region check.
    if (nearest && !parents.count)
        value = mounts_mounts_page_region(UINT32_MAX, self, root);
    u32_bool_pair_bool_map_put(&cache->independent, key, value);
    return value;
}

// mounts.rs:231-239
static bool mounts_mounts_page_region(uint32_t select, const struct mounts_mounts *self, uint32_t arm) {
    const struct plan *p = self->plan;
    uint32_t region = plan_arm(p, arm)->region;
    struct component_cache *cache = mounts_mounts_selected_cache(select, self);
    if (!cache || !cache->calls.some)
        return !plan_is_component_region(p, region);
    struct mounts_calls *calls = cache->calls.value;
    if (!calls->carriers.some)
        calls->carriers = (struct bool_list_option){true, plan_component_regions(p)};
    return !calls->carriers.value.at[region];
}

// mounts.rs:244-254
struct u32_list mounts_mounts_ancestors_until(uint32_t select, const struct mounts_mounts *self,
                                              struct u32_option start, struct u32_option start_arm,
                                              bool (*first)(void *context, uint32_t), void *first_context,
                                              bool (*boundary)(void *context, uint32_t, uint32_t, bool),
                                              void *boundary_context) {
    struct u32_list out = {};
    mounts_mounts_walk(select, self, start, start_arm, first, first_context, boundary, boundary_context,
                       &out);
    return out;
}

// A stack entry or a waiting caller of the walk: the node or arm to visit, the outlet it arrived through,
// and whether it is still pending.
static void mounts_push_use(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list *stack,
                            const struct component_uses_row *u, struct u32_bool_pair_option path,
                            bool pending) {
    PUSH(stack, {u->parent, u->arm, path, pending, u->order});
}

static bool mounts_any_slot_arm(const struct plan *p) {
    for (uint32_t i = 0; i < p->component_use_frames.count; i++) {
        if (p->component_use_frames.at[i].slot_arm.some)
            return true;
    }
    return false;
}

// mounts.rs:257-390
bool mounts_mounts_walk(uint32_t select, const struct mounts_mounts *self, struct u32_option start,
                        struct u32_option start_arm, bool (*first)(void *context, uint32_t),
                        void *first_context, bool (*boundary)(void *context, uint32_t, uint32_t, bool),
                        void *boundary_context, struct u32_list *out) {
    const struct plan *p = self->plan;
    // One lookup without fills can scan the calls without allocating an index.
    // A second lookup shares the index with every later one.
    bool scan_known = false;
    bool scan = false;
    // Plan validation bounds the local chain. Even empty collections
    // would link their cleanup in products without component calls.
    struct component_cache *cache = mounts_mounts_selected_cache(select, self);
    struct branches storage = {};
    struct branches *paths = nullptr;
    if (cache && p->component_uses.count)
        paths = &storage;
    struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple next = {start, start_arm, {}, true, 0};
    bool have_next = true;
    for (;;) {
        struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple cur;
        if (have_next) {
            cur = next;
            have_next = false;
        } else {
            struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *popped =
                paths ? POP(&paths->stack) : nullptr;
            if (!popped)
                break;
            cur = *popped;
        }
        struct u32_option node = cur.first;
        struct u32_option arm = cur.second;
        struct u32_bool_pair_option path = cur.third;
        bool pending = cur.fourth;
        uint32_t order = cur.fifth;

        if (node.some) {
            uint32_t id = node.value;
            struct nodes_row n = plan_node(p, id);
            if (pending && first && !first(first_context, id))
                continue;
            if (out && (!paths || u32_set_add(&paths->seen, id)))
                PUSH(out, id);
            struct u32_u32_bool_pair_option_pair visit_key = {id, path};
            if (!boundary(boundary_context, id, order, pending)
                && (!paths || u32_u32_bool_pair_option_pair_set_add(&paths->nodes, visit_key))) {
                next = (struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple){
                    n.parent, n.arm, path, false, n.order};
                have_next = true;
            }
            continue;
        }

        if (!arm.some) {
            if (!out)
                return true;
            continue;
        }
        struct u32_u32_bool_pair_option_bool_triple arm_key = {arm.value, path, pending};
        if (paths && !u32_u32_bool_pair_option_bool_triple_set_add(&paths->arms, arm_key))
            continue;
        const struct regions_row *r = plan_region(p, plan_arm(p, arm.value)->region);
        if (r->parent.some || r->arm.some) {
            next = (struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple){r->parent, r->arm, path,
                                                                                      pending, r->order};
            have_next = true;
            continue;
        }
        if (!out && mounts_mounts_page_region(select, self, arm.value))
            return true;
        if (!paths || !cache)
            break;
        struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list *stack = &paths->stack;
        if (!scan_known) {
            scan_known = true;
            bool was_scanned = cache->scanned;
            cache->scanned = true;
            scan = !was_scanned && (p->component_slots.count == 0 || !mounts_any_slot_arm(p));
        }
        if (scan) {
            EACH (u, p->component_uses) {
                if (plan_component_def(p, u->def)->arm == arm.value)
                    PUSH(stack, {u->parent, u->arm, (struct u32_bool_pair_option){}, pending, u->order});
            }
            continue;
        }
        if (path.some && plan_component_def(p, path.value.first)->arm == arm.value) {
            struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list *callers =
                u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_get(
                    paths->waiting, path.value);
            if (!callers)
                panic(TEXT("no entry found for key"));
            EACH (c, *callers)
                PUSH(stack, {c->first, c->second, c->third, pending, c->fourth});
        }
        if (!cache->calls.some)
            cache->calls = (struct mounts_calls_box_option){true, mounts_calls_new(p)};
        struct mounts_calls *calls = cache->calls.value;
        struct mounts_entries *entries = u32_mounts_entries_map_get(calls->entries, arm.value);
        if (!entries)
            continue;
        if (path.some) {
            // Each fill returns to its own caller above. Only other linked
            // definitions can also forward this outlet through their body.
            uint32_t owner = path.value.first;
            struct u32_u32_pair forwarding_key = {arm.value, owner};
            struct component_uses_row_ref_list *callers =
                u32_u32_pair_component_uses_row_ref_list_map_get(calls->forwarding, forwarding_key);
            if (!callers) {
                struct component_uses_row_ref_list forwarding = {};
                EACH (pair, entries->bodies) {
                    if (pair->first->def != owner && pair->second
                        && mounts_calls_carries(calls, p, pair->first->arm, owner))
                        PUSH(&forwarding, pair->first);
                }
                callers = u32_u32_pair_component_uses_row_ref_list_map_put(&calls->forwarding, forwarding_key,
                                                                           forwarding);
            }
            EACH (uref, *callers)
                mounts_push_use(stack, *uref, path, pending);
        } else {
            EACH (pair, entries->bodies)
                mounts_push_use(stack, pair->first, path, pending);
        }
        EACH (uref, entries->fills) {
            const struct component_uses_row *u = *uref;
            if (path.some && !mounts_calls_carries(calls, p, u->arm, path.value.first))
                continue;
            uint32_t definition = plan_component_def(p, u->def)->arm;
            struct u32_bool_pair outlet = {u->def, pending};
            struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list *uses =
                u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_entry(
                    &paths->waiting, outlet, nullptr);
            if (!uses->count) {
                struct component_slots_row_ref_list *slots =
                    u32_component_slots_row_ref_list_map_get(calls->outlets, u->def);
                if (!slots)
                    panic(TEXT("no entry found for key"));
                EACH (sref, *slots) {
                    const struct component_slots_row *s = *sref;
                    if (mounts_calls_carries(calls, p, s->arm, u->def))
                        PUSH(stack, {s->parent, s->arm, (struct u32_bool_pair_option){true, outlet}, pending,
                                     s->order});
                }
            }
            PUSH(uses, {u->parent, u->arm, path, u->order});
            for (int k = 0; k < 2; k++) {
                bool remaining = k;
                struct u32_u32_bool_pair_option_bool_triple key = {definition, {true, outlet}, remaining};
                if (u32_u32_bool_pair_option_bool_triple_set_has(paths->arms, key))
                    mounts_push_use(stack, u, path, remaining);
            }
        }
    }
    return false;
}
