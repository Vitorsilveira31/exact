// engine/core/src/keyed/schedule.rs
#include "../core.h"

enum : uint32_t { SCHEDULE_TAG_SHIFT = 30 };
enum : uint32_t { ID_MASK = 1073741823 };

struct schedule_chain {
    uint32_t id;
    size_t hits;
    uint32_t first, last;
};
LIST(schedule_chain_list, struct schedule_chain);

struct schedule_span {
    size_t hits;
    uint32_t first, last;
};
MAP(schedule_span_map, uint32_t, struct schedule_span, u32_order);

struct schedule_entry {
    struct u32_option parent;
    uint32_t order;
    struct u32_option site;
};
LIST(schedule_entry_list, struct schedule_entry);

struct schedule_ranges {
    struct schedule_entry_list entries;
    struct u32_option last_parent;
    size_t cursor;
};

struct schedule_walk {
    struct schedule_group group;
    uint16_t depth;
};
LIST(schedule_walk_list, struct schedule_walk);

struct schedule_order_by {
    uint32_t (*order_of)(void *context, struct schedule_site);
    void *context;
};

struct schedule_extent {
    size_t max_node, max_arm, total;
};

static void schedule_sort_siblings(struct packed_site_list *sites,
                                   uint32_t (*order_of)(void *context, struct schedule_site), void *context);

// schedule.rs:10-19
bool schedule_mark_visited(struct u64_list *bits, size_t count, size_t id) {
    size_t word = id >> 6;
    if (word >= bits->count) {
        size_t words = (count + 63) / 64;
        if (words < word + 1)
            words = word + 1;
        while (bits->count < words)
            PUSH(bits, 0);
    }
    uint64_t bit = (uint64_t)1 << (id & 63);
    bool fresh = (bits->at[word] & bit) == 0;
    bits->at[word] |= bit;
    return fresh;
}

static struct schedule_chain *schedule_chain_find(struct schedule_chain_list chain, uint32_t id) {
    EACH (e, chain)
        if (e->id == id)
            return e;
    return nullptr;
}

// schedule.rs:43-100
struct schedule_interval_u32_option schedule_interval_u32_common(
    struct u32_option_u32_pair_list sites, struct u32_option_u32_pair (*parent)(void *context, uint32_t),
    void *context) {
    if (!sites.count)
        return (struct schedule_interval_u32_option){};
    struct u32_option node = sites.at[0].first;
    uint32_t order = sites.at[0].second;
    struct schedule_chain_list chain = {};
    while (node.some) {
        PUSH(&chain, ((struct schedule_chain){node.value, 1, order, order}));
        struct u32_option_u32_pair next = parent(context, node.value);
        node = next.first;
        order = next.second;
    }
    size_t count = 1;
    if (chain.count <= 16) {
        for (uint32_t s = 1; s < sites.count; s++) {
            node = sites.at[s].first;
            order = sites.at[s].second;
            count++;
            while (node.some) {
                struct schedule_chain *hit = schedule_chain_find(chain, node.value);
                if (hit) {
                    hit->hits++;
                    if (order < hit->first)
                        hit->first = order;
                    if (order > hit->last)
                        hit->last = order;
                }
                struct u32_option_u32_pair next = parent(context, node.value);
                node = next.first;
                order = next.second;
            }
        }
        for (uint32_t c = 0; c < chain.count; c++)
            if (chain.at[c].hits == count)
                return (struct schedule_interval_u32_option){
                    true, {chain.at[c].id, chain.at[c].first, chain.at[c].last}};
        return (struct schedule_interval_u32_option){};
    }
    struct schedule_span_map spans = {};
    EACH (e, chain)
        schedule_span_map_put(&spans, e->id, (struct schedule_span){e->hits, e->first, e->last});
    for (uint32_t s = 1; s < sites.count; s++) {
        node = sites.at[s].first;
        order = sites.at[s].second;
        count++;
        while (node.some) {
            struct schedule_span *entry = schedule_span_map_get(spans, node.value);
            if (entry) {
                entry->hits++;
                if (order < entry->first)
                    entry->first = order;
                if (order > entry->last)
                    entry->last = order;
            }
            struct u32_option_u32_pair next = parent(context, node.value);
            node = next.first;
            order = next.second;
        }
    }
    for (uint32_t c = 0; c < chain.count; c++) {
        struct schedule_span *entry = schedule_span_map_get(spans, chain.at[c].id);
        if (entry->hits == count)
            return (struct schedule_interval_u32_option){true, {chain.at[c].id, entry->first, entry->last}};
    }
    return (struct schedule_interval_u32_option){};
}

// schedule.rs:101-107
struct schedule_interval_u32 schedule_interval_u32_map(struct schedule_interval_u32 self,
                                                       uint32_t (*id)(void *context, uint32_t),
                                                       void *context) {
    uint32_t parent = id(context, self.parent);
    return (struct schedule_interval_u32){parent, self.first, self.last};
}

// schedule.rs:108-110
bool core_schedule_interval_u32_contains(struct schedule_interval_u32 self, struct u32_option parent,
                                         uint32_t order) {
    return parent.some && parent.value == self.parent && self.first <= order && order <= self.last;
}

// Ranks the entries by parent, then order, then site. A `None` site (the interval's own marker) sorts first.
static int schedule_entry_compare(const void *a, const void *b) {
    const struct schedule_entry *x = a, *y = b;
    int by_parent = u32_option_compare(x->parent, y->parent);
    if (by_parent)
        return by_parent;
    if (x->order != y->order)
        return x->order < y->order ? -1 : 1;
    return u32_option_compare(x->site, y->site);
}

// The entries of the children of `parent`, found from the cursor or, when the traversal jumps, by search.
static struct size_range schedule_range_of(struct schedule_ranges *r, struct u32_option parent) {
    struct schedule_entry_list entries = r->entries;
    if (u32_option_compare(parent, r->last_parent) > 0)
        return (struct size_range){};
    // In preorder the cursor already bounds the next group. Seek when
    // declaration IDs and traversal order disagree.
    if ((r->cursor > 0 && u32_option_compare(entries.at[r->cursor - 1].parent, parent) >= 0)
        || (r->cursor < entries.count && u32_option_compare(entries.at[r->cursor].parent, parent) < 0)) {
        size_t low = 0, high = entries.count;
        while (low < high) {
            size_t middle = low + (high - low) / 2;
            if (u32_option_compare(entries.at[middle].parent, parent) < 0)
                low = middle + 1;
            else
                high = middle;
        }
        r->cursor = low;
    }
    size_t start = r->cursor;
    while (r->cursor < entries.count && u32_option_compare(entries.at[r->cursor].parent, parent) == 0)
        r->cursor++;
    return (struct size_range){start, r->cursor};
}

// Pushes the sites of `range` so that the first one is popped first.
static void schedule_push_reversed(struct u32_option_list *pending, struct schedule_entry_list entries,
                                   struct size_range range) {
    for (size_t i = range.end; i > range.start; i--)
        PUSH(pending, entries.at[i - 1].site);
}

// schedule.rs:112-164
struct u32_list_u32_size_pair_option_pair schedule(struct u32_u32_option_u32_triple_list nodes,
                                                   struct schedule_interval_u32_option span) {
    struct schedule_entry_list entries = {};
    EACH (node, nodes)
        if (!(span.some && core_schedule_interval_u32_contains(span.value, node->second, node->third)))
            PUSH(&entries, ((struct schedule_entry){node->second, node->third, {true, node->first}}));
    if (span.some)
        PUSH(&entries, ((struct schedule_entry){{true, span.value.parent}, span.value.first, {}}));
    // Keep declaration order when the input is already sorted. Push each
    // group in reverse so its first child is the next site popped.
    SORT(&entries, schedule_entry_compare);
    struct schedule_entry *last = LAST(entries);
    struct schedule_ranges ranges = {entries, last ? last->parent : (struct u32_option){}, 0};
    struct u32_option_list pending = {};
    schedule_push_reversed(&pending, entries, schedule_range_of(&ranges, (struct u32_option){}));
    struct u32_list sequence = {};
    struct u32_size_pair_option marker = {};
    struct u32_option *top;
    while ((top = POP(&pending))) {
        struct u32_option site = *top;
        if (site.some) {
            PUSH(&sequence, site.value);
            schedule_push_reversed(&pending, entries, schedule_range_of(&ranges, site));
        } else {
            marker = span.some ? (struct u32_size_pair_option){true, {span.value.parent, sequence.count}}
                               : (struct u32_size_pair_option){};
        }
    }
    return (struct u32_list_u32_size_pair_option_pair){sequence, marker};
}

// schedule.rs:187-191
struct schedule_group_option core_schedule_place_group(struct core_schedule_place self) {
    if (self.parent.some)
        return (struct schedule_group_option){true, {.kind = SCHEDULE_GROUP_NODE, .node = self.parent.value}};
    if (self.arm.some)
        return (struct schedule_group_option){true, {.kind = SCHEDULE_GROUP_ARM, .arm = self.arm.value}};
    return (struct schedule_group_option){};
}

// schedule.rs:212-217
bool packed_site_pack(uint32_t tag, size_t id, struct packed_site *out, struct slice *error) {
    if (id > ID_MASK) {
        *error = TEXT("regions.container");
        return false;
    }
    *out = (struct packed_site){(tag << SCHEDULE_TAG_SHIFT) | (uint32_t)id};
    return true;
}

// The packed site of a row that is known to fit.
static struct packed_site schedule_packed_site_of(uint32_t tag, size_t id) {
    return (struct packed_site){(tag << SCHEDULE_TAG_SHIFT) | ((uint32_t)id & ID_MASK)};
}

// schedule.rs:220-228
struct schedule_site packed_site_unpack(struct packed_site self) {
    uint32_t id = self.value & ID_MASK;
    switch (self.value >> SCHEDULE_TAG_SHIFT) {
    case 0:
        return (struct schedule_site){.kind = SCHEDULE_SITE_BRANCH, .branch = id};
    case 1:
        return (struct schedule_site){.kind = SCHEDULE_SITE_USE, .use = id};
    case 2:
        return (struct schedule_site){.kind = SCHEDULE_SITE_SLOT, .slot = id};
    default:
        return (struct schedule_site){.kind = SCHEDULE_SITE_NODE, .node = id};
    }
}

static int schedule_compare_sites(void *context, const void *a, const void *b) {
    const struct schedule_order_by *by = context;
    uint32_t x = by->order_of(by->context, packed_site_unpack(*(const struct packed_site *)a));
    uint32_t y = by->order_of(by->context, packed_site_unpack(*(const struct packed_site *)b));
    return (x > y) - (x < y);
}

// schedule.rs:232-234
// Apart from `Topology::from_places`, which is compiled for each kind of place it reads.
static void schedule_sort_siblings(struct packed_site_list *sites,
                                   uint32_t (*order_of)(void *context, struct schedule_site), void *context) {
    struct schedule_order_by by = {order_of, context};
    SORT_WITH(sites, schedule_compare_sites, &by);
}

static struct schedule_group schedule_node_group(uint32_t id) {
    return (struct schedule_group){.kind = SCHEDULE_GROUP_NODE, .node = id};
}

static struct schedule_group schedule_arm_group(uint32_t id) {
    return (struct schedule_group){.kind = SCHEDULE_GROUP_ARM, .arm = id};
}

static bool schedule_skipped(struct bool_list skip, size_t i) {
    return i < skip.count && skip.at[i];
}

// A place that is inside the interval but not in its arm's span is not a site of the interval.
static bool schedule_place_outside(struct schedule_interval_u32 span, struct core_schedule_place p) {
    return !p.arm.some && p.parent.some && p.parent.value == span.parent
           && !core_schedule_interval_u32_contains(span, p.parent, p.order);
}

// The group of a place, refused when its parent node is not in the arm the place names.
static bool schedule_place_group(struct core_schedule_place p, uint32_t tag, size_t id,
                                 struct u32_option (*node_arm)(void *context, uint32_t),
                                 void *node_arm_context, struct schedule_group *group, struct slice *error) {
    struct packed_site packed;
    TRY(packed_site_pack(tag, id, &packed, error));
    if (p.parent.some && !u32_option_equal(node_arm(node_arm_context, p.parent.value), p.arm)) {
        *error = TEXT("regions.container");
        return false;
    }
    struct schedule_group_option found = core_schedule_place_group(p);
    if (!found.some) {
        *error = TEXT("regions.container");
        return false;
    }
    *group = found.value;
    return true;
}

// Counts one site of a group: a node's count is at its index, an arm's after the nodes' counts.
static void schedule_count_site(struct u32_list *offsets, size_t node_cap, struct schedule_extent *extent,
                                struct schedule_group group) {
    extent->total++;
    if (group.kind == SCHEDULE_GROUP_NODE) {
        size_t index = group.node;
        if (index >= offsets->count)
            panic(format("index out of bounds: the len is {} but the index is {}", offsets->count, index));
        if (index + 1 > extent->max_node)
            extent->max_node = index + 1;
        offsets->at[index]++;
    } else {
        size_t index = group.arm;
        if (index + 1 > extent->max_arm)
            extent->max_arm = index + 1;
        if (node_cap + index >= offsets->count)
            while (offsets->count < node_cap + index + 2)
                PUSH(offsets, 0);
        offsets->at[node_cap + index]++;
    }
}

// Writes one site at the next free place of its group.
static void schedule_site_push(struct u32_list *offsets, size_t arm_start, struct packed_site_list *sites,
                               struct schedule_group group, struct packed_site site) {
    size_t slot = group.kind == SCHEDULE_GROUP_NODE ? group.node : arm_start + group.arm;
    sites->at[offsets->at[slot]] = site;
    offsets->at[slot]++;
}

// Sorts the sites of the groups `first` to `last - 1` that are not already in order.
static void schedule_sort_runs(struct packed_site_list *sites, const struct u32_list *offsets, size_t first,
                               size_t last, uint32_t (*order_of)(void *context, struct schedule_site),
                               void *context) {
    for (size_t i = first; i < last; i++) {
        size_t start = offsets->at[i], end = offsets->at[i + 1];
        if (end - start <= 1)
            continue;
        struct packed_site_list run = SUBLIST(*sites, start, end);
        bool ordered = true;
        for (uint32_t k = 0; ordered && k + 1 < run.count; k++)
            ordered = order_of(context, packed_site_unpack(run.at[k]))
                      <= order_of(context, packed_site_unpack(run.at[k + 1]));
        if (!ordered)
            schedule_sort_siblings(&run, order_of, context);
    }
}

// schedule.rs:286-434
bool topology_from_places(struct schedule_interval_u32 span, size_t arm_count,
                          struct core_schedule_place_list nodes,
                          struct u32_option (*node_arm)(void *context, uint32_t), void *node_arm_context,
                          struct core_schedule_place_list regions, struct core_schedule_place_list uses,
                          struct core_schedule_place_list slots, struct bool_list skip_regions,
                          uint32_t (*order_of)(void *context, struct schedule_site), void *order_of_context,
                          struct topology *out, struct slice *error) {
    size_t node_cap = nodes.count + 1;
    struct u32_list offsets = {};
    while (offsets.count < node_cap + arm_count + 1)
        PUSH(&offsets, 0);
    struct schedule_extent extent = {};
    for (size_t i = 0; i < regions.count; i++) {
        if (schedule_skipped(skip_regions, i))
            continue;
        struct schedule_group group;
        TRY(schedule_place_group(regions.at[i], 0, i, node_arm, node_arm_context, &group, error));
        schedule_count_site(&offsets, node_cap, &extent, group);
    }
    for (size_t i = 0; i < uses.count; i++) {
        if (schedule_place_outside(span, uses.at[i]))
            continue;
        struct schedule_group group;
        TRY(schedule_place_group(uses.at[i], 1, i, node_arm, node_arm_context, &group, error));
        schedule_count_site(&offsets, node_cap, &extent, group);
    }
    for (size_t i = 0; i < slots.count; i++) {
        struct schedule_group group;
        TRY(schedule_place_group(slots.at[i], 2, i, node_arm, node_arm_context, &group, error));
        schedule_count_site(&offsets, node_cap, &extent, group);
    }
    for (size_t i = 0; i < nodes.count; i++) {
        struct schedule_group_option group = core_schedule_place_group(nodes.at[i]);
        if (!group.some || schedule_place_outside(span, nodes.at[i]))
            continue;
        struct packed_site packed;
        TRY(packed_site_pack(3, i, &packed, error));
        schedule_count_site(&offsets, node_cap, &extent, group.value);
    }
    if (extent.total > UINT32_MAX) {
        *error = TEXT("regions.container");
        return false;
    }
    // The arms' counts move down behind the nodes' counts, and the offsets end where the sites of the arms start.
    size_t arm_start = extent.max_node + 1;
    if (arm_start < node_cap && extent.max_arm > 0)
        memmove(offsets.at + arm_start, offsets.at + node_cap, extent.max_arm * sizeof *offsets.at);
    size_t kept = arm_start + extent.max_arm + 1;
    if (offsets.count > kept)
        offsets.count = (uint32_t)kept;
    uint32_t cur = 0;
    for (size_t i = 0; i < extent.max_node; i++) {
        uint32_t n = offsets.at[i];
        offsets.at[i] = cur;
        cur += n;
    }
    offsets.at[extent.max_node] = cur;
    uint32_t arm_base = cur;
    for (size_t i = arm_start; i < arm_start + extent.max_arm; i++) {
        uint32_t n = offsets.at[i];
        offsets.at[i] = cur;
        cur += n;
    }
    offsets.at[arm_start + extent.max_arm] = cur;
    struct packed_site_list sites = {};
    while (sites.count < cur)
        PUSH(&sites, (struct packed_site){});
    for (size_t i = 0; i < regions.count; i++)
        if (!schedule_skipped(skip_regions, i))
            schedule_site_push(&offsets, arm_start, &sites, core_schedule_place_group(regions.at[i]).value,
                               schedule_packed_site_of(0, i));
    for (size_t i = 0; i < uses.count; i++)
        if (!schedule_place_outside(span, uses.at[i]))
            schedule_site_push(&offsets, arm_start, &sites, core_schedule_place_group(uses.at[i]).value,
                               schedule_packed_site_of(1, i));
    for (size_t i = 0; i < slots.count; i++)
        schedule_site_push(&offsets, arm_start, &sites, core_schedule_place_group(slots.at[i]).value,
                           schedule_packed_site_of(2, i));
    for (size_t i = 0; i < nodes.count; i++) {
        struct schedule_group_option group = core_schedule_place_group(nodes.at[i]);
        if (group.some && !schedule_place_outside(span, nodes.at[i]))
            schedule_site_push(&offsets, arm_start, &sites, group.value, schedule_packed_site_of(3, i));
    }
    // Each group's offset is now its end: shift the ends up one place, so that each group starts where the one before ends.
    if (extent.max_node > 0) {
        memmove(offsets.at + 1, offsets.at, extent.max_node * sizeof *offsets.at);
        offsets.at[0] = 0;
    }
    if (extent.max_arm > 0) {
        memmove(offsets.at + arm_start + 1, offsets.at + arm_start, extent.max_arm * sizeof *offsets.at);
        offsets.at[arm_start] = arm_base;
    }
    schedule_sort_runs(&sites, &offsets, 0, extent.max_node, order_of, order_of_context);
    schedule_sort_runs(&sites, &offsets, arm_start, arm_start + extent.max_arm, order_of, order_of_context);
    *out = (struct topology){
        .offsets = offsets,
        .node_count = extent.max_node,
        .sites = sites,
        .root = schedule_node_group(span.parent),
    };
    return true;
}

// schedule.rs:436-446
struct packed_site_list topology_children(const struct topology *self, struct schedule_group group) {
    bool node = group.kind == SCHEDULE_GROUP_NODE;
    size_t first = node ? 0 : self->node_count + 1;
    size_t length = node ? self->node_count + 1 : self->offsets.count - first;
    size_t id = node ? group.node : group.arm;
    if (id + 1 < length)
        return SUBLIST(self->sites, self->offsets.at[first + id], self->offsets.at[first + id + 1]);
    return (struct packed_site_list){};
}

// schedule.rs:447-482
bool topology_visit_nodes_with_uses(const struct topology *self,
                                    struct u32_range (*arms)(void *context, uint32_t), void *arms_context,
                                    struct u32_option_u32_option_pair (*use_arms)(void *context, uint32_t),
                                    void *use_arms_context, struct slice (*depth_err)(void *context),
                                    void *depth_err_context,
                                    bool (*visit)(void *context, uint32_t, struct slice *error),
                                    void *visit_context, struct slice *error) {
    struct schedule_walk_list stack = {};
    PUSH(&stack, ((struct schedule_walk){self->root, 0}));
    struct u64_list visited_arms = {};
    struct schedule_walk *top;
    while ((top = POP(&stack))) {
        struct schedule_walk walk = *top;
        if (walk.depth > MAX_KEYED_DEPTH) {
            *error = depth_err(depth_err_context);
            return false;
        }
        EACH (packed, topology_children(self, walk.group)) {
            struct schedule_site site = packed_site_unpack(*packed);
            switch (site.kind) {
            case SCHEDULE_SITE_NODE:
                if (!visit(visit_context, site.node, error))
                    return false;
                PUSH(&stack,
                     ((struct schedule_walk){schedule_node_group(site.node), (uint16_t)(walk.depth + 1)}));
                break;
            case SCHEDULE_SITE_BRANCH: {
                struct u32_range range = arms(arms_context, site.branch);
                for (uint32_t arm = range.start; arm < range.end; arm++)
                    PUSH(&stack,
                         ((struct schedule_walk){schedule_arm_group(arm), (uint16_t)(walk.depth + 1)}));
                break;
            }
            case SCHEDULE_SITE_USE: {
                struct u32_option_u32_option_pair arms_of_use = use_arms(use_arms_context, site.use);
                struct u32_option both[2] = {arms_of_use.first, arms_of_use.second};
                for (size_t k = 0; k < 2; k++)
                    if (both[k].some && schedule_mark_visited(&visited_arms, 0, both[k].value))
                        PUSH(&stack, ((struct schedule_walk){schedule_arm_group(both[k].value),
                                                             (uint16_t)(walk.depth + 1)}));
                break;
            }
            case SCHEDULE_SITE_SLOT:
                break;
            }
        }
    }
    return true;
}
