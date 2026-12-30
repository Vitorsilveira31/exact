// scene/src/read.rs
#include "scene.h"

static bool snapshot_snapshot_modal_root(const struct snapshot_snapshot *self, uint32_t node);

LIST(stack_entry_list, struct stack_entry);

// A read of the node's rows or its parent, passed to `input_read` with its context.
struct node_read {
    const struct snapshot_snapshot *self;
    uint32_t node;
};

// The boundary test of an inert walk, with the context it was given.
struct boundary_read {
    bool (*boundary)(void *context, const struct snapshot_snapshot *, uint32_t);
    void *context;
    const struct snapshot_snapshot *self;
    uint32_t node;
};

// The caller's test of a dialog in `authored_inert_with`.
struct dialog_test {
    bool (*dialog)(void *context, uint32_t);
    void *context;
};

// The state of `name_in`: the first part kept apart, the name built so far, and whether the
// last part was in a paragraph.
struct name_walk {
    const struct snapshot_snapshot *self;
    uint32_t node;
    struct slice_option first_part;
    struct builder name;
    bool in_paragraph;
};

static bool read_covered_has(void *context) {
    const struct node_read *r = context;
    return u32_set_has(r->self->covered, r->node);
}

#if EXACT_NATIVE
static struct scene_covered_slice_pair_option read_covered_row(void *context) {
    const struct node_read *r = context;
    const struct scene_covered_slice_pair *row =
        u64_scene_covered_slice_pair_map_get(r->self->sides.covered, r->node);
    if (!row)
        return (struct scene_covered_slice_pair_option){};
    return (struct scene_covered_slice_pair_option){true, *row};
}
#endif

static bool read_authored_inert(void *context) {
    const struct node_read *r = context;
    const struct scene_item *item = item_store_get(&r->self->items, r->node);
    return item && (item->node.flags & AUTHOREDINERT) != 0;
}

static struct u32_option read_parent_of(void *context) {
    const struct node_read *r = context;
    return snapshot_snapshot_parent(r->self, r->node);
}

static bool boundary_modal(void *context) {
    const struct boundary_read *b = context;
    return b->boundary(b->context, b->self, b->node);
}

static bool boundary_plain(void *context, const struct snapshot_snapshot *self, uint32_t node) {
    (void)context;
    return snapshot_snapshot_inert_boundary(self, node);
}

static bool boundary_with_dialog(void *context, const struct snapshot_snapshot *self, uint32_t node) {
    const struct dialog_test *test = context;
    return snapshot_snapshot_inert_boundary(self, node) || test->dialog(test->context, node);
}

static bool no_dialog(void *context, uint32_t node) {
    (void)context;
    (void)node;
    return false;
}

static void no_visit(void *context, size_t place) {
    (void)context;
    (void)place;
}

static bool tables_collect(void *context, const struct scene_item *item) {
    struct scene_item_list *items = context;
    PUSH(items, scene_item_clone(item));
    return true;
}

// The label of a node, borrowed from the scene.
static const struct slice *read_label_of(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_label_slice_pair *row = u64_scene_label_slice_pair_map_get(self->sides.labels, node);
    return row ? &row->second : nullptr;
}

// The text of a node's text row, borrowed from the scene.
static const struct slice *read_text_of(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_text_slice_pair *row = u64_scene_text_slice_pair_map_get(self->sides.texts, node);
    return row ? &row->second : nullptr;
}

static bool read_hidden(const struct snapshot_snapshot *self, uint32_t id) {
    const struct scene_authored_slice_pair *row =
        u64_scene_authored_slice_pair_map_get(self->sides.roles, id);
    return row && (row->first.state & (STATE_HIDDEN | DISPLAYNONE)) != 0;
}

static bool read_parent_is_text(const struct snapshot_snapshot *self, uint32_t id) {
    struct u32_option parent = snapshot_snapshot_parent(self, id);
    if (!parent.some)
        return false;
    const struct scene_item *item = snapshot_snapshot_item(self, parent.value);
    return item && item->node.kind == SCENE_KIND_TEXT;
}

// The walk of `name_in`: a node's part, its text or label, joins the name in reading order.
static bool name_enter(void *context, const struct scene_item *item) {
    struct name_walk *w = context;
    const struct snapshot_snapshot *self = w->self;
    uint32_t id = item->node.node;
    if (id != w->node && read_hidden(self, id))
        return false;
    bool text = item->node.kind == SCENE_KIND_TEXT;
    // The outer Text starts a paragraph even when only its leaves have strings.
    w->in_paragraph = w->in_paragraph && text && read_parent_is_text(self, id);
    const struct slice *label = read_label_of(self, id);
    const struct slice *part = label ? label : read_text_of(self, id);
    if (part && part->length == 0)
        part = nullptr;
    if (part) {
        if (w->name.length == 0 && !w->first_part.some) {
            w->first_part = (struct slice_option){true, *part};
        } else {
            if (w->first_part.some) {
                put(&w->name, w->first_part.value);
                w->first_part = (struct slice_option){};
            }
            if (!w->in_paragraph)
                put_byte(&w->name, ' ');
            put(&w->name, *part);
        }
        w->in_paragraph = text;
    }
    return label == nullptr;
}

// `BinaryHeap::sift_down_range`: the element at `pos` moves down while `end` bounds the heap.
static void stack_entry_sift_down(struct stack_entry *at, size_t pos, size_t end) {
    struct stack_entry moved = at[pos];
    size_t hole = pos, child = 2 * pos + 1;
    while (end >= 2 && child <= end - 2) {
        child += stack_entry_compare(&at[child], &at[child + 1]) <= 0;
        if (stack_entry_compare(&moved, &at[child]) >= 0) {
            at[hole] = moved;
            return;
        }
        at[hole] = at[child];
        hole = child;
        child = 2 * hole + 1;
    }
    if (end >= 1 && child == end - 1 && stack_entry_compare(&moved, &at[child]) < 0) {
        at[hole] = at[child];
        hole = child;
    }
    at[hole] = moved;
}

// `BinaryHeap::from(entries).into_sorted_vec()`, in place.
static void stack_entry_heap_sort(struct stack_entry *at, size_t len) {
    for (size_t n = len / 2; n > 0;) {
        n--;
        stack_entry_sift_down(at, n, len);
    }
    for (size_t end = len; end > 1;) {
        end--;
        SWAP(&at[0], &at[end]);
        stack_entry_sift_down(at, 0, end);
    }
}

#if EXACT_NATIVE
// Reverses `at[low..high]`.
static void stack_entries_reverse(struct stack_entry *at, size_t low, size_t high) {
    while (low + 1 < high) {
        high--;
        SWAP(&at[low], &at[high]);
        low++;
    }
}
#endif

// The order of a stack entry: its stack order, then its visit.
static struct u32_u64_pair stack_entry_key(const struct stack_entry *self) {
    const struct scene_entry *entry = &self->value->first;
    return (struct u32_u64_pair){scene_entry_stack_order(entry), entry->visit};
}

// read.rs:11-16
bool read_input_read_bool(const struct walk_facts *facts, bool (*read)(void *context), void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
const struct chrome_item_slice_pair *read_input_read_chrome_item_slice_pair_ref(
    const struct walk_facts *facts, const struct chrome_item_slice_pair *(*read)(void *context),
    void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
const struct chrome_slice_pair *read_input_read_chrome_slice_pair_ref(
    const struct walk_facts *facts, const struct chrome_slice_pair *(*read)(void *context), void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
struct scene_covered_slice_pair_option read_input_read_scene_covered_slice_pair_option(
    const struct walk_facts *facts, struct scene_covered_slice_pair_option (*read)(void *context),
    void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
const struct scene_item *read_input_read_scene_item_ref(const struct walk_facts *facts,
                                                        const struct scene_item *(*read)(void *context),
                                                        void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
struct scene_role_option read_input_read_scene_role_option(const struct walk_facts *facts,
                                                           struct scene_role_option (*read)(void *context),
                                                           void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
const struct tab_bar_item_slice_pair *read_input_read_tab_bar_item_slice_pair_ref(
    const struct walk_facts *facts, const struct tab_bar_item_slice_pair *(*read)(void *context),
    void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
const struct tab_bar_slice_pair *read_input_read_tab_bar_slice_pair_ref(
    const struct walk_facts *facts, const struct tab_bar_slice_pair *(*read)(void *context), void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
struct u32_option read_input_read_u32_option(const struct walk_facts *facts,
                                             struct u32_option (*read)(void *context), void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:11-16
uint64_t read_input_read_u64(const struct walk_facts *facts, uint64_t (*read)(void *context), void *context) {
    if (facts)
        walk_facts_count_input(facts);
    return read(context);
}

// read.rs:19-27
struct bool_option read_inert_at(bool blocked, bool (*modal)(void *context), void *context) {
    if (blocked)
        return (struct bool_option){true, true};
    if (modal(context))
        return (struct bool_option){true, false};
    return (struct bool_option){};
}

// read.rs:35-38
struct u32_u64_pair stack_entry_order(const struct stack_entry *self) {
    return stack_entry_key(self);
}

// read.rs:42-48
int stack_entry_compare(const struct stack_entry *self, const struct stack_entry *other) {
    struct u32_u64_pair a = stack_entry_key(self), b = stack_entry_key(other);
    if (a.first != b.first)
        return a.first < b.first ? -1 : 1;
    if (a.second != b.second)
        return a.second < b.second ? -1 : 1;
    return 0;
}

// read.rs:60-62
bool stack_entry_equal(const struct stack_entry *self, const struct stack_entry *other) {
    struct u32_u64_pair a = stack_entry_key(self), b = stack_entry_key(other);
    return a.first == b.first && a.second == b.second;
}

// read.rs:68-70
size_t snapshot_snapshot_node_count(const struct snapshot_snapshot *self) {
    return item_store_len(&self->items);
}

// read.rs:73-75
const struct scene_item *snapshot_snapshot_item_at(const struct snapshot_snapshot *self, size_t place) {
    return item_store_at(&self->items, place);
}

// read.rs:77-79
const struct scene_item *snapshot_snapshot_item(const struct snapshot_snapshot *self, uint32_t node) {
    return item_store_get(&self->items, node);
}

// read.rs:82-84
struct u32_list snapshot_snapshot_roots(const struct snapshot_snapshot *self) {
    return self->roots;
}

// read.rs:87-89
struct f64_x2 snapshot_snapshot_padding_edge(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_paint_slice_pair *row = u64_scene_paint_slice_pair_map_get(self->sides.paints, node);
    if (!row)
        return (struct f64_x2){{0., 0.}};
    return (struct f64_x2){{row->first.left, row->first.top}};
}

// read.rs:92-94
struct u32_option snapshot_snapshot_parent(const struct snapshot_snapshot *self, uint32_t node) {
    return compact_map_get(&self->parents, node);
}

// read.rs:97-99
void *snapshot_snapshot_row(const struct side *side, const struct snapshot_snapshot *self, uint32_t node) {
    const struct side_map *rows = snapshot_snapshot_rows(side, self);
    uint32_t i = side_find(side, rows, node);
    return i == NONE ? nullptr : side_entry_row(side, rows, i);
}

// read.rs:102-104
const struct side_map *snapshot_snapshot_rows(const struct side *side, const struct snapshot_snapshot *self) {
    return side_of(side, &self->sides);
}

// read.rs:109-114
struct scene_entry_slice_pair_ref_list snapshot_snapshot_entries(const struct snapshot_snapshot *self) {
    return snapshot_snapshot_ordered_entries(self);
}

// read.rs:118-162
struct scene_entry_slice_pair_ref_list snapshot_snapshot_ordered_entries(
    const struct snapshot_snapshot *self) {
    struct stack_entry_list entries = {};
    EACH (row, self->sides.entries)
        PUSH(&entries, ((struct stack_entry){&row->value}));
    bool found = false;
    uint32_t split = 0;
    for (uint32_t i = 0; i + 1 < entries.count && !found; i++) {
        if (stack_entry_compare(&entries.at[i], &entries.at[i + 1]) > 0) {
            found = true;
            split = i;
        }
    }
#if EXACT_NATIVE
    if (found) {
        uint32_t middle = split + 1;
        uint32_t prefix = 0;
        while (prefix < middle && stack_entry_compare(&entries.at[prefix], &entries.at[middle]) <= 0)
            prefix++;
        // Unselected tab visits commonly follow a selected stack in visit order.
        // Move their ordered run before the selected suffix in one rotation.
        bool rotate =
            prefix < middle && stack_entry_compare(&entries.at[entries.count - 1], &entries.at[prefix]) < 0;
        for (uint32_t i = middle; rotate && i + 1 < entries.count; i++)
            rotate = stack_entry_compare(&entries.at[i], &entries.at[i + 1]) <= 0;
        if (rotate) {
            struct stack_entry *run = entries.at + prefix;
            size_t len = entries.count - prefix, k = middle - prefix;
            stack_entries_reverse(run, 0, k);
            stack_entries_reverse(run, k, len);
            stack_entries_reverse(run, 0, len);
        } else {
            stack_entry_heap_sort(entries.at, entries.count);
        }
    }
#else
    (void)split;
    if (found)
        stack_entry_heap_sort(entries.at, entries.count);
#endif
    struct scene_entry_slice_pair_ref_list out = {};
    EACH (entry, entries)
        PUSH(&out, entry->value);
    return out;
}

// read.rs:165-175
struct scene_tables snapshot_snapshot_tables(const struct snapshot_snapshot *self) {
    struct scene_item_list items = {};
    struct u32_bool_pair_list stack = {};
    EACH (root, self->roots)
        snapshot_snapshot_walk_preorder_with(self, *root, false, &stack, no_visit, nullptr, tables_collect,
                                             &items);
    return (struct scene_tables){u32_list_clone(self->roots), items, scene_sides_clone(&self->sides)};
}

// read.rs:178-181
struct scene_role_option snapshot_snapshot_role(const struct snapshot_snapshot *self, uint32_t node) {
    struct scene_role_option authored = {};
    const struct scene_authored_slice_pair *row =
        u64_scene_authored_slice_pair_map_get(self->sides.roles, node);
    if (row)
        authored = scene_role_of(row->first.role);
    const struct scene_item *item = item_store_get(&self->items, node);
    if (!item)
        return (struct scene_role_option){};
    struct scene_kind_option kind = scene_kind_of(item->node.kind);
    if (!kind.some)
        return (struct scene_role_option){};
    if (authored.some)
        return authored;
    return (struct scene_role_option){true, scene_kind_role(kind.value)};
}

// read.rs:185-188
struct tier_option snapshot_snapshot_tier(const struct snapshot_snapshot *self, uint32_t node,
                                          enum host host) {
    const struct scene_item *item = item_store_get(&self->items, node);
    if (!item)
        return (struct tier_option){};
    struct scene_kind_option kind = scene_kind_of(item->node.kind);
    if (!kind.some)
        return (struct tier_option){};
    enum tier own = scene_kind_tier(kind.value, host, item->node.flags);
    return (struct tier_option){true, scene_sides_tier(&self->sides, node, host, own)};
}

// read.rs:197-199
struct slice_option snapshot_snapshot_name(const struct snapshot_snapshot *self, uint32_t node) {
    return snapshot_snapshot_name_in(self, node, true);
}

// read.rs:206-256
struct slice_option snapshot_snapshot_name_in(const struct snapshot_snapshot *self, uint32_t node,
                                              bool live) {
    const struct slice *label = read_label_of(self, node);
    if (label)
        return (struct slice_option){true, *label};
    struct name_walk walk = {self, node};
    struct scene_role_option role = snapshot_snapshot_role(self, node);
    if (!role.some)
        return (struct slice_option){};
    if (!scene_role_from_content(role.value))
        return (struct slice_option){true, TEXT("")};
    snapshot_snapshot_walk_preorder(self, node, live, no_visit, nullptr, name_enter, &walk);
    if (walk.first_part.some)
        return (struct slice_option){true, walk.first_part.value};
    return (struct slice_option){true, built(&walk.name)};
}

// read.rs:259-261
bool snapshot_snapshot_inert(const struct snapshot_snapshot *self, uint32_t node) {
    return snapshot_snapshot_inert_reading(self, node, nullptr, self->authored_inert != 0);
}

// read.rs:270-279
bool snapshot_snapshot_inert_reading(const struct snapshot_snapshot *self, uint32_t node,
                                     const struct walk_facts *facts, bool inherits) {
    return snapshot_snapshot_inert_reading_skipping(self, node, facts, inherits,
                                                    snapshot_snapshot_has_coverage(self),
                                                    (struct u32_option){}, boundary_plain, nullptr);
}

// read.rs:281-308
bool snapshot_snapshot_inert_reading_skipping(
    const struct snapshot_snapshot *self, uint32_t node, const struct walk_facts *facts, bool inherits,
    bool coverage, struct u32_option skip_table_cover,
    bool (*boundary)(void *context, const struct snapshot_snapshot *, uint32_t), void *context) {
    struct u32_option at = {true, node};
    while (at.some && (coverage || inherits)) {
        uint32_t id = at.value;
        if (coverage && snapshot_snapshot_covered_at(self, id, facts, skip_table_cover))
            return true;
        if (inherits) {
            struct node_read own_read = {self, id};
            bool own = read_input_read_bool(facts, read_authored_inert, &own_read);
            struct boundary_read modal = {boundary, context, self, id};
            struct bool_option inert = read_inert_at(own, boundary_modal, &modal);
            if (inert.some) {
                if (inert.value)
                    return true;
                inherits = false;
            }
        }
        struct node_read parent = {self, id};
        at = read_input_read_u32_option(facts, read_parent_of, &parent);
    }
    return false;
}

// read.rs:311-313
bool snapshot_snapshot_navigation_covered(const struct snapshot_snapshot *self, uint32_t node) {
    return snapshot_snapshot_inert_reading(self, node, nullptr, false);
}

// read.rs:326-328
// Whether an uncovered sheet, full screen or page inside one starts at `node`.
static bool snapshot_snapshot_modal_root(const struct snapshot_snapshot *self, uint32_t node) {
    return u32_set_has(self->modals, node);
}

#if EXACT_NATIVE
// read.rs:333-345
// The presenter gates closed dialogs separately. Inline alerts and popovers still inherit from
// their position in the document.
#if EXACT_NATIVE
bool snapshot_snapshot_modal_dialog(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_dialog_slice_pair *row =
        u64_scene_dialog_slice_pair_map_get(self->sides.dialogs, node);
    if (!row)
        return false;
    if (row->first.commanded == 0)
        return false;
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    if (row->first.kind == 3 && self->modal_panels.count) {
        const struct scene_item *item = snapshot_snapshot_item(self, node);
        if (!item)
            return false;
        EACH (panel, self->modal_panels) {
            if (panel->first == node && panel->second == item->node.generation)
                return true;
        }
        return false;
    }
#endif
    return row->first.kind != 3;
}
#endif
#endif

// read.rs:373-379
bool snapshot_snapshot_inert_boundary(const struct snapshot_snapshot *self, uint32_t node) {
#if EXACT_NATIVE
    if (snapshot_snapshot_modal_dialog(self, node))
        return true;
#endif
    return snapshot_snapshot_modal_root(self, node);
}

// read.rs:381-387
bool snapshot_snapshot_has_inert_boundaries(const struct snapshot_snapshot *self) {
#if EXACT_NATIVE
    if (self->sides.dialogs.count != 0)
        return true;
#endif
    return self->modals.count != 0;
}

// read.rs:390-392
bool snapshot_snapshot_authored_inert(const struct snapshot_snapshot *self, uint32_t node) {
    return snapshot_snapshot_authored_inert_with(self, node, no_dialog, nullptr);
}

// read.rs:395-399
bool snapshot_snapshot_authored_inert_with(const struct snapshot_snapshot *self, uint32_t node,
                                           bool (*dialog)(void *context, uint32_t), void *context) {
    struct dialog_test test = {dialog, context};
    return snapshot_snapshot_inert_reading_skipping(self, node, nullptr,
                                                    snapshot_snapshot_has_authored_inert(self), false,
                                                    (struct u32_option){}, boundary_with_dialog, &test);
}

// read.rs:401-403
bool snapshot_snapshot_has_coverage(const struct snapshot_snapshot *self) {
    return snapshot_snapshot_has_covered(self) || self->covered.count != 0;
}

// read.rs:405-414
bool snapshot_snapshot_covered_at(const struct snapshot_snapshot *self, uint32_t id,
                                  const struct walk_facts *facts, struct u32_option _skip) {
    struct node_read at = {self, id};
#if EXACT_NATIVE
    if ((!_skip.some || _skip.value != id) && (facts || snapshot_snapshot_has_covered(self))) {
        struct scene_covered_slice_pair_option row =
            read_input_read_scene_covered_slice_pair_option(facts, read_covered_row, &at);
        if (row.some && row.value.first.whole != 0)
            return true;
    }
#else
    (void)_skip;
#endif
    return read_input_read_bool(facts, read_covered_has, &at);
}

#if EXACT_NATIVE
// read.rs:417-428
bool snapshot_snapshot_presenter_blocked(const struct snapshot_snapshot *self) {
    if (self->modals.count == 0)
        return false;
    if (self->entry_index)
        return entry_index_mode(self->entry_index).third.some;
    EACH (row, self->sides.entries) {
        if (u32_set_has(self->modals, row->value.first.node)
            && !scene_entry_presenter_live(&row->value.first))
            return true;
    }
    return false;
}
#endif

// read.rs:431-433
bool snapshot_snapshot_native_chrome_control_exposed(const struct snapshot_snapshot *self, uint32_t id) {
    return snapshot_snapshot_is_native_chrome_item(self, id, nullptr, true);
}
