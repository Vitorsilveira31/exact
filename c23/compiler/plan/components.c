// plan/src/components.rs
#include "plan.h"

enum : uint32_t { EMPTY_REGION = 4294967295u };


static uint32_t components_saturating_add(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

static int components_pair_key_order(const void *a, const void *b) {
    const struct u32_u32_pair *x = a, *y = b;
    if (x->first != y->first)
        return x->first < y->first ? -1 : 1;
    return 0;
}

// components.rs:20-26
struct region_map region_map_new(size_t regions, size_t expected) {
    size_t limit = expected > SIZE_MAX / 8 ? SIZE_MAX : expected * 8;
    limit = limit > SIZE_MAX - 64 ? SIZE_MAX : limit + 64;
    if (expected > 0 && regions <= limit) {
        struct region_map map = {.kind = REGION_MAP_DENSE};
        for (size_t i = 0; i < regions; i++)
            PUSH(&map.dense, EMPTY_REGION);
        return map;
    }
    return (struct region_map){.kind = REGION_MAP_SPARSE};
}

// components.rs:28-33
void region_map_insert(struct region_map *self, uint32_t k, uint32_t v) {
    if (self->kind == REGION_MAP_SPARSE) {
        PUSH(&self->sparse, ((struct u32_u32_pair){k, v}));
        return;
    }
    if (k >= self->dense.count)
        UNREACHABLE("region map key out of range");
    self->dense.at[k] = v;
}

// components.rs:35-43
struct region_map region_map_finish(struct region_map self) {
    if (self.kind == REGION_MAP_SPARSE) {
        // Keep the last owner of a repeated region, as the dense map does.
        REVERSE(&self.sparse);
        SORT(&self.sparse, components_pair_key_order);
        DEDUP(&self.sparse, components_pair_key_order);
    }
    return self;
}

// components.rs:46-57
struct u32_option region_map_get(const struct region_map *self, uint32_t key) {
    if (self->kind == REGION_MAP_DENSE) {
        if (key >= self->dense.count || self->dense.at[key] == EMPTY_REGION)
            return (struct u32_option){};
        return (struct u32_option){true, self->dense.at[key]};
    }
    uint32_t lo = 0, hi = self->sparse.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (self->sparse.at[mid].first < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < self->sparse.count && self->sparse.at[lo].first == key)
        return (struct u32_option){true, self->sparse.at[lo].second};
    return (struct u32_option){};
}

// components.rs:63-71
bool plan_is_component_region(const struct plan *self, uint32_t region) {
    EACH (d, self->component_defs)
        if (plan_arm(self, d->arm)->region == region)
            return true;
    EACH (uf, self->component_use_frames)
        if (uf->slot_arm.some && plan_arm(self, uf->slot_arm.value)->region == region)
            return true;
    return false;
}

static struct bool_list components_false_list(uint32_t count) {
    struct bool_list flags = {};
    for (uint32_t i = 0; i < count; i++)
        PUSH(&flags, false);
    return flags;
}

// components.rs:74-82
// Mark every synthetic region once for a pass over a validated plan.
struct bool_list plan_component_regions(const struct plan *self) {
    struct bool_list regions = components_false_list(self->regions.count);
    EACH (d, self->component_defs)
        regions.at[plan_arm(self, d->arm)->region] = true;
    EACH (uf, self->component_use_frames)
        if (uf->slot_arm.some)
            regions.at[plan_arm(self, uf->slot_arm.value)->region] = true;
    return regions;
}

// components.rs:85-91
// Identify definition arms separately from other arms in a carrier region.
struct bool_list plan_component_bodies(const struct plan *self) {
    struct bool_list bodies = components_false_list(self->arms.count);
    EACH (d, self->component_defs)
        bodies.at[d->arm] = true;
    return bodies;
}

// components.rs:141-146
struct u32_u32_pair_option plan_component_action_prop(const struct plan *self, uint32_t action) {
    EACH (df, self->component_def_frames) {
        if (action < df->action_props.start)
            continue;
        uint32_t k = action - df->action_props.start;
        if (k < df->action_props.len)
            return (struct u32_u32_pair_option){true, {df->def, k}};
    }
    return (struct u32_u32_pair_option){};
}

// The outer arm of a use: its own arm, else the arm of its parent node.
static struct u32_option components_site_arm(const struct plan *self, const struct component_uses_row *site) {
    if (site->arm.some)
        return site->arm;
    if (site->parent.some)
        return plan_node(self, site->parent.value).arm;
    return (struct u32_option){};
}

static void components_link(struct u32_u32_pair_list *callers, const struct plan *self, uint32_t body,
                            const struct component_uses_row *site) {
    struct u32_option outer = components_site_arm(self, site);
    if (outer.some)
        PUSH(callers, ((struct u32_u32_pair){body, outer.value}));
}

// The first link whose body is at least `body`, for the links sorted by body.
static uint32_t components_first_link(const struct u32_u32_pair_list *callers, uint32_t body) {
    uint32_t lo = 0, hi = callers->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (callers->at[mid].first < body)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// components.rs:150-186
// Arms that enclose a component timer, through nested calls and slot fills. Each row on these
// paths contributes its position to the mount order.
struct u32_set plan_timed_arms(const struct plan *self) {
    struct u32_set arms = {};
    if (self->component_def_timers.count == 0)
        return arms;
    // (body, caller) links, sorted by body.
    struct u32_u32_pair_list callers = {};
    EACH (site, self->component_uses)
        components_link(&callers, self, plan_component_def(self, site->def)->arm, site);
    EACH (frame, self->component_use_frames)
        if (frame->slot_arm.some)
            components_link(&callers, self, frame->slot_arm.value, plan_component_use(self, frame->use_id));
    SORT(&callers, components_pair_key_order);
    struct u32_list pending = {};
    EACH (r, self->component_def_timers)
        PUSH(&pending, plan_component_def(self, r->def)->arm);
    while (pending.count) {
        uint32_t arm = pending.at[--pending.count];
        if (!u32_set_add(&arms, arm))
            continue;
        const struct regions_row *region = plan_region(self, plan_arm(self, arm)->region);
        if (region->arm.some)
            PUSH(&pending, region->arm.value);
        // Each arm is added once, so each of its callers is pushed once.
        for (uint32_t i = components_first_link(&callers, arm);
             i < callers.count && callers.at[i].first == arm; i++)
            PUSH(&pending, callers.at[i].second);
    }
    return arms;
}

// components.rs:196-200
size_t plan_root_timers(const struct plan *self) {
    if (self->component_def_timers.count == 0)
        return self->timers.count;
    return self->component_def_timers.at[0].timers.start;
}

// The slot's action bound and whether an action takes a record, for `plan_takes_record`.
static struct u32_u32_pair_option components_prop_of(const struct plan *self, uint32_t min_prop,
                                                     uint32_t max_prop, uint32_t action) {
    if (action < min_prop || action >= max_prop)
        return (struct u32_u32_pair_option){};
    return plan_component_action_prop(self, action);
}

static bool components_takes(const struct plan *self, bool (*selected)(void *context, uint32_t),
                             void *context, uint32_t action, uint32_t bound) {
    return plan_action(self, action)->params.len > bound && selected(context, action);
}

// components.rs:310-385
bool plan_takes_record(const struct plan *self, struct handlers_row_ref_list handlers, uint32_t scalars,
                       bool (*selected)(void *context, uint32_t), void *context) {
    uint32_t min_prop = UINT32_MAX;
    uint32_t max_prop = 0;
    EACH (df, self->component_def_frames) {
        if (df->action_props.len > 0) {
            if (df->action_props.start < min_prop)
                min_prop = df->action_props.start;
            uint32_t end = components_saturating_add(df->action_props.start, df->action_props.len);
            if (end > max_prop)
                max_prop = end;
        }
    }
    // The pending states are kept in a set, popped last first. Whether a state takes a record does not
    // depend on the order of the visits, so the set gives the same answer as a stack.
    struct u32_u32_u32_u32_tuple_set pending = {};
    EACH (hp, handlers) {
        const struct handlers_row *h = *hp;
        uint32_t bound = components_saturating_add(h->args.len, scalars);
        struct u32_u32_pair_option prop = components_prop_of(self, min_prop, max_prop, h->action);
        if (prop.some) {
            u32_u32_u32_u32_tuple_set_add(
                &pending,
                (struct u32_u32_u32_u32_tuple){h->action, prop.value.first, prop.value.second, bound});
        } else if (components_takes(self, selected, context, h->action, bound)) {
            return true;
        }
    }
    if (pending.count == 0)
        return false;
    // The smallest bound seen for each action. A state with a larger bound adds nothing.
    struct u32_u32_map seen = {};
    while (pending.count) {
        struct u32_u32_u32_u32_tuple item = pending.at[pending.count - 1];
        REMOVE(&pending, pending.count - 1, 1);
        uint32_t action = item.first, def = item.second, slot = item.third, bound = item.fourth;
        const uint32_t *prior = u32_u32_map_get(seen, action);
        if (prior && *prior <= bound)
            continue;
        u32_u32_map_put(&seen, action, bound);
        EACH (frame, self->component_use_frames) {
            if (plan_component_use(self, frame->use_id)->def != def)
                continue;
            if (slot >= frame->action_args.len)
                continue;
            const struct component_use_actions_row *arg =
                plan_component_use_action(self, frame->action_args.start + slot);
            uint32_t next_bound = components_saturating_add(bound, arg->curried.len);
            struct u32_u32_pair_option next = components_prop_of(self, min_prop, max_prop, arg->target);
            if (next.some) {
                u32_u32_u32_u32_tuple_set_add(&pending,
                                              (struct u32_u32_u32_u32_tuple){arg->target, next.value.first,
                                                                             next.value.second, next_bound});
            } else if (components_takes(self, selected, context, arg->target, next_bound)) {
                return true;
            }
        }
    }
    return false;
}

// components.rs:388-390
const struct component_def_frames_row *plan_def_frame(const struct plan *self, uint32_t def) {
    EACH (df, self->component_def_frames)
        if (df->def == def)
            return df;
    return nullptr;
}

// components.rs:393-397
const struct component_use_frames_row *plan_use_frame(const struct plan *self, uint32_t use_id) {
    EACH (uf, self->component_use_frames)
        if (uf->use_id == use_id)
            return uf;
    return nullptr;
}

// components.rs:400-405
struct u32_u32_pair_option plan_component_prop(const struct plan *self, uint32_t derive) {
    for (uint32_t i = 0; i < self->component_defs.count; i++) {
        const struct component_defs_row *d = &self->component_defs.at[i];
        if (derive < d->props.start)
            continue;
        uint32_t k = derive - d->props.start;
        if (k < d->props.len)
            return (struct u32_u32_pair_option){true, {i, k}};
    }
    return (struct u32_u32_pair_option){};
}

// components.rs:407-439
bool plan_walk_slot_ancestors_u32(const struct plan *self, struct u32_option node, struct u32_option arm,
                                  const struct region_map *slot_region_to_use,
                                  struct u32_list *visited_slot_regions,
                                  bool (*on_region)(void *context, uint32_t, struct u32_option *out),
                                  void *context, struct u32_option *out) {
    visited_slot_regions->count = 0;
    *out = (struct u32_option){};
    for (size_t step = 0; step <= MAX_SITE_DEPTH; step++) {
        if (node.some) {
            struct nodes_row n = plan_node(self, node.value);
            node = n.parent;
            arm = n.arm;
        } else if (arm.some) {
            uint32_t region = plan_arm(self, arm.value)->region;
            struct u32_option found = {};
            if (!on_region(context, region, &found))
                return false;
            if (found.some) {
                *out = found;
                return true;
            }
            struct u32_option owner_use = region_map_get(slot_region_to_use, region);
            if (owner_use.some) {
                for (uint32_t i = 0; i < visited_slot_regions->count; i++)
                    if (visited_slot_regions->at[i] == region)
                        return false;
                PUSH(visited_slot_regions, region);
                const struct component_uses_row *parent_u = plan_component_use(self, owner_use.value);
                node = parent_u->parent;
                arm = parent_u->arm;
            } else {
                const struct regions_row *r = plan_region(self, region);
                node = r->parent;
                arm = r->arm;
            }
        } else {
            return true;
        }
    }
    return false;
}

struct components_unit_walk {
    bool (*on_region)(void *context, uint32_t, bool *out);
    void *context;
};

static bool components_unit_region(void *context, uint32_t region, struct u32_option *out) {
    struct components_unit_walk *walk = context;
    bool found = false;
    if (!walk->on_region(walk->context, region, &found))
        return false;
    *out = found ? (struct u32_option){true, 0} : (struct u32_option){};
    return true;
}

// components.rs:407-439
bool plan_walk_slot_ancestors_unit(const struct plan *self, struct u32_option node, struct u32_option arm,
                                   const struct region_map *slot_region_to_use,
                                   struct u32_list *visited_slot_regions,
                                   bool (*on_region)(void *context, uint32_t, bool *out), void *context,
                                   bool *out) {
    struct components_unit_walk walk = {on_region, context};
    struct u32_option found = {};
    if (!plan_walk_slot_ancestors_u32(self, node, arm, slot_region_to_use, visited_slot_regions,
                                      components_unit_region, &walk, &found))
        return false;
    *out = found.some;
    return true;
}
