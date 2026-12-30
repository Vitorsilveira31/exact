// scene/src/entry_index.rs
#include "scene.h"

enum : uint64_t { REF = 0 };
enum : uint64_t { OUTLET = 72057594037927936ull };
enum : uint64_t { EFFECT = 3ull << 56 };
enum : uint64_t { COVERED = 288230376151711744ull };
enum : uint64_t { MODAL = 360287970189639680ull };
enum : uint64_t { SELECTED = 9ull << 56 };
#if !EXACT_NATIVE
enum : uint64_t { BOUND = 6ull << 56 };
enum : uint64_t { UNBOUND = 7ull << 56 };
enum : uint64_t { TAG = 0xffull << 56 };
#endif
enum : uint64_t { MODAL_ENTRY = 576460752303423488ull };
enum : size_t { SMALL_KEYS_MAX = 128 };
enum : size_t { SMALL_KEYS_DEMOTE = 32 };
enum : size_t { SMALL_U64_INLINE_MAX = 16 };

static struct u64_list small_u64_set_as_sorted_unique(struct small_u64_set *self);
static bool entry_index_same_index_fields(struct scene_entry a, struct scene_entry b);
static bool entry_index_blocks_presenter(struct scene_entry entry);
static bool entry_index_is_modal(struct scene_entry entry);
static uint64_t entry_index_modal_entry_word(struct scene_entry entry);

// entry_index.rs:14-16
int entry_index_key_compare(struct entry_index_key self, struct entry_index_key other) {
    if (self.first != other.first)
        return self.first < other.first ? -1 : 1;
    if (self.second != other.second)
        return self.second < other.second ? -1 : 1;
    if (self.third != other.third)
        return self.third < other.third ? -1 : 1;
    return 0;
}

#if !EXACT_IOS || EXACT_NATIVE
// entry_index.rs:64-66
struct small_u64_set small_u64_set_new(void) {
    return (struct small_u64_set){.kind = SMALL_U64_SET_INLINE};
}

// entry_index.rs:68-86
void small_u64_set_insert(struct small_u64_set *self, uint64_t value) {
    if (self->kind == SMALL_U64_SET_HEAP) {
        PUSH(&self->heap, value);
        return;
    }
    for (size_t i = 0; i < self->inline_.len; i++)
        if (self->inline_.buf.at[i] == value)
            return;
    if (self->inline_.len < SMALL_U64_INLINE_MAX) {
        self->inline_.buf.at[self->inline_.len++] = value;
        return;
    }
    struct u64_list heap = {};
    for (size_t i = 0; i < SMALL_U64_INLINE_MAX; i++)
        PUSH(&heap, self->inline_.buf.at[i]);
    PUSH(&heap, value);
    self->kind = SMALL_U64_SET_HEAP;
    self->heap = heap;
}

// entry_index.rs:88-92
void small_u64_set_extend(struct small_u64_set *self, struct u64_list iter) {
    EACH (value, iter)
        small_u64_set_insert(self, *value);
}

// entry_index.rs:94-109
static struct u64_list small_u64_set_as_sorted_unique(struct small_u64_set *self) {
    if (self->kind == SMALL_U64_SET_HEAP) {
        SORT(&self->heap, u64_order);
        DEDUP(&self->heap, u64_order);
        return self->heap;
    }
    struct u64_list sorted = {};
    for (size_t i = 0; i < self->inline_.len; i++)
        PUSH(&sorted, self->inline_.buf.at[i]);
    SORT(&sorted, u64_order);
    return sorted;
}
#endif

// The keys of either variant: both are sorted arrays.
static const struct entry_index_key *compact_keys_items(const struct compact_keys *self, uint32_t *count) {
    if (self->kind == COMPACT_KEYS_VEC) {
        *count = self->vec.count;
        return self->vec.at;
    }
    *count = self->tree.count;
    return self->tree.at;
}

// The first index in `[from, count)` whose key is not less than `key`.
static uint32_t keys_partition(const struct entry_index_key *at, uint32_t from, uint32_t count,
                               struct entry_index_key key) {
    uint32_t low = from, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (entry_index_key_compare(at[middle], key) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// entry_index.rs:124-126
struct compact_keys compact_keys_default(void) {
    return (struct compact_keys){.kind = COMPACT_KEYS_VEC};
}

// entry_index.rs:130-138
bool compact_keys_equal(const struct compact_keys *self, const struct compact_keys *other) {
    uint32_t count, other_count;
    const struct entry_index_key *items = compact_keys_items(self, &count);
    const struct entry_index_key *other_items = compact_keys_items(other, &other_count);
    if (count != other_count)
        return false;
    for (uint32_t i = 0; i < count; i++)
        if (!entry_index_key_equal(items[i], other_items[i]))
            return false;
    return true;
}

#if !EXACT_IOS || EXACT_NATIVE
// entry_index.rs:159-174
void compact_keys_insert(struct compact_keys *self, struct entry_index_key key) {
    if (self->kind == COMPACT_KEYS_TREE) {
        entry_index_key_set_add(&self->tree, key);
        return;
    }
    uint32_t pos = keys_partition(self->vec.at, 0, self->vec.count, key);
    if (pos < self->vec.count && entry_index_key_equal(self->vec.at[pos], key))
        return;
    if (self->vec.count < SMALL_KEYS_MAX) {
        INSERT(&self->vec, pos, key);
        return;
    }
    struct entry_index_key_set tree = {};
    EACH (item, self->vec)
        entry_index_key_set_add(&tree, *item);
    entry_index_key_set_add(&tree, key);
    self->kind = COMPACT_KEYS_TREE;
    self->tree = tree;
}

// entry_index.rs:176-187
void compact_keys_remove(struct compact_keys *self, struct entry_index_key key) {
    if (self->kind == COMPACT_KEYS_TREE) {
        entry_index_key_set_remove(&self->tree, key);
        return;
    }
    uint32_t pos = keys_partition(self->vec.at, 0, self->vec.count, key);
    if (pos < self->vec.count && entry_index_key_equal(self->vec.at[pos], key))
        REMOVE(&self->vec, pos, 1);
}

// entry_index.rs:189-198
struct entry_index_key_list compact_keys_range(const struct compact_keys *self,
                                               struct entry_index_key_range keys) {
    uint32_t count;
    const struct entry_index_key *items = compact_keys_items(self, &count);
    uint32_t low = keys_partition(items, 0, count, keys.start);
    uint32_t high = keys_partition(items, low, count, keys.end);
    struct entry_index_key_list out = {};
    for (uint32_t i = low; i < high; i++)
        PUSH(&out, items[i]);
    return out;
}

// entry_index.rs:200-208
struct entry_index_key_option compact_keys_first(const struct compact_keys *self,
                                                 struct entry_index_key_range keys) {
    uint32_t count;
    const struct entry_index_key *items = compact_keys_items(self, &count);
    uint32_t low = keys_partition(items, 0, count, keys.start);
    if (low < count && entry_index_key_compare(items[low], keys.end) < 0)
        return (struct entry_index_key_option){true, items[low]};
    return (struct entry_index_key_option){};
}

// entry_index.rs:210-218
struct entry_index_key_option compact_keys_last(const struct compact_keys *self,
                                                struct entry_index_key_range keys) {
    uint32_t count;
    const struct entry_index_key *items = compact_keys_items(self, &count);
    uint32_t high = keys_partition(items, 0, count, keys.end);
    if (high > 0 && entry_index_key_compare(items[high - 1], keys.start) >= 0)
        return (struct entry_index_key_option){true, items[high - 1]};
    return (struct entry_index_key_option){};
}

// entry_index.rs:220-234
void compact_keys_maybe_shrink(struct compact_keys *self) {
    if (self->kind != COMPACT_KEYS_TREE || self->tree.count > SMALL_KEYS_DEMOTE)
        return;
    struct entry_index_key_list vec = {};
    EACH (item, self->tree)
        PUSH(&vec, *item);
    self->kind = COMPACT_KEYS_VEC;
    self->vec = vec;
}

// entry_index.rs:243-250
// Whether two versions of the same visit produce identical index keys and coverage effects.
static bool entry_index_same_index_fields(struct scene_entry a, struct scene_entry b) {
    struct u64_u64_pair order_a = entry_index_order(a), order_b = entry_index_order(b);
    return order_a.first == order_b.first && order_a.second == order_b.second && a.node == b.node
           && entry_index_outlet(a) == entry_index_outlet(b) && a.modal_group == b.modal_group
           && entry_index_is_modal(a) == entry_index_is_modal(b)
           && scene_entry_pane_hidden(&a) == scene_entry_pane_hidden(&b);
}

// entry_index.rs:253-255
struct u64_u64_pair entry_index_order(struct scene_entry entry) {
    return (struct u64_u64_pair){scene_entry_stack_order(&entry), entry.visit};
}

// entry_index.rs:258-260
// Whether the active sheet or full screen covers the presenter.
static bool entry_index_blocks_presenter(struct scene_entry entry) {
    return entry.modal_group != 0 && !scene_entry_presenter_live(&entry);
}

// entry_index.rs:263-265
// Whether `entry` acts as a modal root or descendant for inert escape and chrome blocking.
static bool entry_index_is_modal(struct scene_entry entry) {
    return entry.modal_group != 0 || entry.presentation == SCENE_PRESENTATION_SHEET;
}

// entry_index.rs:268-276
uint64_t entry_index_outlet(struct scene_entry entry) {
    bool selected = scene_entry_stack(&entry).some;
    // An undimmed sheet has its own stack top. It cannot displace a presenter
    // in any split column, and a later blocking group still covers both.
    if (scene_entry_presenter_live(&entry))
        return (1ull << 35) | ((uint64_t)entry.modal_group << 1) | (uint64_t)selected;
    return ((uint64_t)entry.outlet << 3) | ((uint64_t)(entry.column & 3) << 1) | (uint64_t)selected;
}

// entry_index.rs:279-282
// First word of a `MODAL_ENTRY` key for `entry`.
static uint64_t entry_index_modal_entry_word(struct scene_entry entry) {
    uint64_t selected = (uint64_t)scene_entry_stack(&entry).some << 55;
    return MODAL_ENTRY | selected | entry.modal_group;
}

// entry_index.rs:285-290
struct entry_index_key_range entry_index_prefix(uint64_t a, struct u64_option b) {
    uint64_t second = b.some ? b.value : 0;
    if (b.some && b.value < UINT64_MAX)
        return (struct entry_index_key_range){{a, second, 0}, {a, second + 1, 0}};
    return (struct entry_index_key_range){{a, second, 0}, {a + 1, 0, 0}};
}

// entry_index.rs:293-295
struct entry_index_key_range entry_index_relation(uint64_t tag) {
    return (struct entry_index_key_range){{tag, 0, 0}, {tag + (1ull << 56), 0, 0}};
}

// entry_index.rs:298-304
void entry_index_set(struct entry_index *self, struct entry_index_key key, bool present) {
    if (present)
        compact_keys_insert(&self->first, key);
    else
        compact_keys_remove(&self->first, key);
}

// entry_index.rs:306-310
struct entry_index_key_option entry_index_first(const struct entry_index *self,
                                                struct entry_index_key_range keys) {
    return compact_keys_first(&self->first, keys);
}

// entry_index.rs:312-316
struct entry_index_key_option entry_index_last(const struct entry_index *self,
                                               struct entry_index_key_range keys) {
    return compact_keys_last(&self->first, keys);
}
#endif

// The second word of a key, or none.
static struct u64_option key_option_second(struct entry_index_key_option key) {
    return key.some ? (struct u64_option){true, key.value.second} : (struct u64_option){};
}

#if !EXACT_IOS || EXACT_NATIVE
// entry_index.rs:319-321
struct u64_list entry_index_referring(const struct entry_index *self, uint32_t node) {
    struct entry_index_key_list keys =
        compact_keys_range(&self->first, entry_index_prefix(REF | node, (struct u64_option){}));
    struct u64_list visits = {};
    EACH (key, keys)
        PUSH(&visits, key->second);
    return visits;
}

#if !EXACT_NATIVE
// entry_index.rs:324-327
// The outlet of the last placed visit before `order`, in any outlet.
static uint64_t entry_index_previous_outlet(const struct entry_index *self, uint64_t order, uint64_t visit) {
    struct entry_index_key_option last =
        entry_index_last(self, (struct entry_index_key_range){{BOUND, 0, 0}, {BOUND | order, visit, 0}});
    return last.some ? last.value.third << 1 : 0;
}

// The key that starts the visits after `last` in the relation `tag`, or the start of that relation.
static struct entry_index_key entry_index_unplaced_from(struct entry_index_key_option last, uint64_t tag) {
    if (!last.some)
        return (struct entry_index_key){tag, 0, 0};
    return entry_index_prefix(tag | last.value.second, (struct u64_option){true, last.value.third}).end;
}
#endif

// entry_index.rs:330-353
void entry_index_place(struct entry_index *self, struct scene_entry entry, bool present,
                       struct small_u64_set *affected) {
    struct u64_u64_pair order_visit = entry_index_order(entry);
    uint64_t stack_order = order_visit.first, visit = order_visit.second;
    struct u32_list nodes = entry_index_references(entry);
    EACH (node, nodes)
        entry_index_set(self, (struct entry_index_key){REF | *node, visit, 0}, present);
    if (entry_index_blocks_presenter(entry))
        entry_index_set(
            self, (struct entry_index_key){entry_index_modal_entry_word(entry), stack_order, visit}, present);
#if !EXACT_NATIVE
    // With no selected stack an unplaced visit follows the last placed visit, even across outlets.
    if (!scene_entry_stack(&entry).some) {
        small_u64_set_insert(affected, entry_index_previous_outlet(self, stack_order, visit));
        if (entry.node == 0) {
            entry_index_set(self, (struct entry_index_key){UNBOUND | stack_order, visit, 0}, present);
            return;
        }
        entry_index_set(self,
                        (struct entry_index_key){BOUND | stack_order, visit, entry_index_outlet(entry) >> 1},
                        present);
    }
#endif
    if (scene_entry_stack(&entry).some)
        entry_index_set(self, (struct entry_index_key){SELECTED | stack_order, visit, entry.outlet}, present);
    uint64_t outlet = entry_index_outlet(entry);
    small_u64_set_insert(affected, outlet);
    entry_index_set(self, (struct entry_index_key){OUTLET | outlet, stack_order, visit}, present);
}

// entry_index.rs:355-369
struct u64_option entry_index_top(const struct entry_index *self, uint64_t outlet) {
#if EXACT_NATIVE
    return key_option_second(
        entry_index_last(self, entry_index_prefix(OUTLET | outlet, (struct u64_option){})));
#else
    struct entry_index_key_option last =
        entry_index_last(self, entry_index_prefix(OUTLET | outlet, (struct u64_option){}));
    if ((outlet & 1) == 0 && (last.some || (outlet >> 3) == 0)) {
        // The unplaced visits after the top and before the next placed visit join it.
        struct entry_index_key_range placed = {entry_index_unplaced_from(last, BOUND),
                                               entry_index_relation(BOUND).end};
        struct entry_index_key_option next = entry_index_first(self, placed);
        struct entry_index_key until =
            next.some ? (struct entry_index_key){(next.value.first & ~TAG) | UNBOUND, next.value.second, 0}
                      : entry_index_relation(UNBOUND).end;
        struct entry_index_key_option unplaced = entry_index_last(
            self, (struct entry_index_key_range){entry_index_unplaced_from(last, UNBOUND), until});
        if (unplaced.some)
            return (struct u64_option){true, unplaced.value.first & ~TAG};
    }
    return key_option_second(last);
#endif
}

// entry_index.rs:374-386
struct bool_bool_u32_u64_pair_option_triple entry_index_mode(const struct entry_index *self) {
    // The selected entries sort just after the modal ones, so one search serves an app without tabs.
    struct entry_index_key_option last =
        entry_index_last(self, (struct entry_index_key_range){entry_index_relation(MODAL_ENTRY).start,
                                                              entry_index_relation(SELECTED).end});
    bool tabbed = last.some && last.value.first >= SELECTED;
    bool pending = tabbed && last.value.third == 0;
    struct entry_index_key_option modal = last;
    if (tabbed)
        modal = entry_index_last(self, (struct entry_index_key_range){{MODAL_ENTRY | (1ull << 55), 0, 0},
                                                                      entry_index_relation(MODAL_ENTRY).end});
    struct u32_u64_pair_option modal_top = {};
    if (modal.some)
        modal_top = (struct u32_u64_pair_option){true, {(uint32_t)modal.value.first, modal.value.second}};
    return (struct bool_bool_u32_u64_pair_option_triple){tabbed, pending, modal_top};
}
#endif

// Adds the visits of the keys in `keys` to `visits`.
static void visit_rows(const struct entry_index *self, struct entry_index_key_range keys,
                       struct small_u64_set *visits) {
    struct entry_index_key_list rows = compact_keys_range(&self->first, keys);
    EACH (row, rows)
        small_u64_set_insert(visits, row->third);
}

// The effect that a visited entry has on its content: the node, whether it is a sheet, and its payload.
struct visit_effect {
    bool some;
    uint32_t node;
    bool sheet;
    uint64_t payload;
};

#if !EXACT_IOS || EXACT_NATIVE
// entry_index.rs:390-523
void entry_index_update(struct entry_index *self,
                        struct scene_entry_option_scene_entry_option_pair_list changes,
                        struct u64_scene_entry_slice_pair_map entries, struct u32_set *covered,
                        struct u32_set *modals) {
    bool have_previous = false;
    struct bool_bool_u32_u64_pair_option_triple previous_mode = {};
    struct small_u64_set affected = small_u64_set_new();
    struct small_u64_set visits = small_u64_set_new();
    EACH (change, changes) {
        struct scene_entry_option sides[2] = {change->first, change->second};
        if (sides[0].some && sides[1].some && entry_index_same_index_fields(sides[0].value, sides[1].value))
            continue;
        for (int side = 0; side < 2; side++) {
            if (!sides[side].some)
                continue;
            if (!have_previous) {
                previous_mode = entry_index_mode(self);
                have_previous = true;
            }
            entry_index_place(self, sides[side].value, side == 1, &affected);
            small_u64_set_insert(&visits, sides[side].value.visit);
        }
    }
    if (!have_previous)
        return;

    struct bool_bool_u32_u64_pair_option_triple mode = entry_index_mode(self);
    struct u64_list outlets = small_u64_set_as_sorted_unique(&affected);
    EACH (outlet, outlets) {
        struct u64_option previous = key_option_second(
            entry_index_first(self, entry_index_prefix(TOP | *outlet, (struct u64_option){})));
        struct u64_option next = entry_index_top(self, *outlet);
        if (u64_option_equal(previous, next))
            continue;
        struct u64_option tops[2] = {previous, next};
        for (int side = 0; side < 2; side++) {
            if (!tops[side].some)
                continue;
            entry_index_set(self, (struct entry_index_key){TOP | *outlet, tops[side].value, 0}, side == 1);
            visit_rows(self, entry_index_prefix(OUTLET | *outlet, tops[side]), &visits);
        }
    }
    if (!bool_bool_u32_u64_pair_option_triple_equal(mode, previous_mode)) {
        // A tab change, pending top, or modal-group top change alters which outlet tops
        // or modal entries take input.
        struct entry_index_key_list tops = compact_keys_range(&self->first, entry_index_relation(TOP));
        EACH (top, tops)
            visit_rows(self,
                       entry_index_prefix(top->first - TOP + OUTLET, (struct u64_option){true, top->second}),
                       &visits);
        uint64_t selected_bits[2] = {0, 1ull << 55};
        uint32_t bit_count = mode.first || previous_mode.first ? 2 : 1;
        struct u32_u64_pair_option modal_tops[2] = {previous_mode.third, mode.third};
        if (u32_u64_pair_option_equal(previous_mode.third, mode.third))
            modal_tops[1] = (struct u32_u64_pair_option){};
        for (int side = 0; side < 2; side++) {
            if (!modal_tops[side].some)
                continue;
            struct u32_u64_pair modal = modal_tops[side].value;
            for (uint32_t bit = 0; bit < bit_count; bit++)
                visit_rows(self,
                           entry_index_prefix(MODAL_ENTRY | selected_bits[bit] | modal.first,
                                              (struct u64_option){true, modal.second}),
                           &visits);
        }
    }

    bool tabbed = mode.first, pending = mode.second;
    struct u32_u64_pair_option modal_top = mode.third;
    bool have_cache = false;
    uint64_t cached_outlet = 0;
    struct u64_option cached_top = {};
    struct u64_list sorted_visits = small_u64_set_as_sorted_unique(&visits);
    EACH (visit, sorted_visits) {
        uint64_t id = *visit;
        struct visit_effect next = {};
        const struct scene_entry_slice_pair *found = u64_scene_entry_slice_pair_map_get(entries, id);
        if (found && found->first.node != 0) {
            struct scene_entry entry = found->first;
            uint64_t outlet = entry_index_outlet(entry);
            uint64_t stack_order = scene_entry_stack_order(&entry);
            bool hidden = pending || scene_entry_pane_hidden(&entry);
            bool covered_entry;
            if (hidden || (tabbed && (outlet & 1) == 0)) {
                covered_entry = true;
            } else if (modal_top.some && entry.modal_group <= modal_top.value.first) {
                covered_entry =
                    !(entry.modal_group == modal_top.value.first && stack_order == modal_top.value.second);
            } else {
                if (!have_cache || cached_outlet != outlet) {
                    cached_outlet = outlet;
                    cached_top = key_option_second(
                        entry_index_first(self, entry_index_prefix(TOP | outlet, (struct u64_option){})));
                    have_cache = true;
                }
                covered_entry = !(cached_top.some && cached_top.value == stack_order);
            }
            if (covered_entry || entry_index_is_modal(entry))
                next = (struct visit_effect){true, entry.node, !covered_entry,
                                             ((uint64_t)entry.node << 1) | (uint64_t)!covered_entry};
        }
        struct entry_index_key_option existing =
            entry_index_first(self, entry_index_prefix(EFFECT, (struct u64_option){true, id}));
        if (existing.some == next.some && (!existing.some || existing.value.third == next.payload))
            continue;
        if (existing.some) {
            compact_keys_remove(&self->first, existing.value);
            uint64_t node = existing.value.third >> 1;
            bool sheet = (existing.value.third & 1) != 0;
            uint64_t tag = sheet ? MODAL : COVERED;
            struct u32_set *ids = sheet ? modals : covered;
            compact_keys_remove(&self->first, (struct entry_index_key){tag | node, id, 0});
            if (!entry_index_first(self, entry_index_prefix(tag | node, (struct u64_option){})).some)
                u32_set_remove(ids, (uint32_t)node);
        }
        if (next.some) {
            compact_keys_insert(&self->first, (struct entry_index_key){EFFECT, id, next.payload});
            uint64_t tag = next.sheet ? MODAL : COVERED;
            struct u32_set *ids = next.sheet ? modals : covered;
            compact_keys_insert(&self->first, (struct entry_index_key){tag | next.node, id, 0});
            u32_set_add(ids, next.node);
        }
    }
    compact_keys_maybe_shrink(&self->first);
}

// entry_index.rs:536-540
struct u32_list entry_index_references(struct scene_entry entry) {
    struct u32_list nodes = {};
    if (entry.node != 0)
        PUSH(&nodes, entry.node);
    uint32_t outlet = entry.outlet == entry.node ? 0 : entry.outlet;
    if (outlet != 0)
        PUSH(&nodes, outlet);
    return nodes;
}
#endif
