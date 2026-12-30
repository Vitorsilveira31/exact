// engine/core-engine/src/publication/structure.rs
#include "../core-engine.h"

#if EXACT_TIER2_TEXT
void publication_sites_add_text_ancestors(struct publication_sites *self,
                                          const struct core_plan_paint_reader *core,
                                          struct text_node_list *updates);
#endif

// One parent's changed run, as the walk stages it: its place, its new child order and its splices.
LIST(structure_run_list, struct structure_run);

// A parent's new child order, by the parent's id.
struct structure_parent {
    struct slot_id first;
    struct u32_list second;
};
LIST(structure_parent_list, struct structure_parent);

// One staging event of a run: a parent's own place, or a created child of one of its splices.
struct structure_event {
    size_t key_at, key_depth, key_index;
    size_t run;
    bool created;
    size_t splice, part;
};
LIST(structure_event_list, struct structure_event);

// The changed children of a run that stay under their parent, to read their numbers.
struct publication_came {
    struct slot_id_set holds_change;
    struct slot_id_list came;
};

static int publication_size_compare(size_t a, size_t b) {
    return (a > b) - (a < b);
}

static int publication_span_order(const void *pa, const void *pb) {
    const struct size_size_size_triple *a = pa, *b = pb;
    if (a->first != b->first)
        return publication_size_compare(a->first, b->first);
    if (a->second != b->second)
        return publication_size_compare(b->second, a->second);
    return publication_size_compare(a->third, b->third);
}

static int publication_splice_order(const void *pa, const void *pb) {
    const struct structure_splice *a = pa, *b = pb;
    if (a->at != b->at)
        return publication_size_compare(a->at, b->at);
    return publication_size_compare(b->depth, a->depth);
}

static int publication_event_order(const void *pa, const void *pb) {
    const struct structure_event *a = pa, *b = pb;
    int order = publication_size_compare(a->key_at, b->key_at);
    if (!order)
        order = publication_size_compare(a->key_depth, b->key_depth);
    if (!order)
        order = publication_size_compare(a->key_index, b->key_index);
    if (!order)
        order = publication_size_compare(a->run, b->run);
    if (!order)
        order = publication_size_compare(a->created, b->created);
    if (!order)
        order = publication_size_compare(a->splice, b->splice);
    if (!order)
        order = publication_size_compare(a->part, b->part);
    return order;
}

static int publication_removed_order(const void *pa, const void *pb) {
    const struct size_u32_u64_triple *a = pa, *b = pb;
    if (a->first != b->first)
        return publication_size_compare(a->first, b->first);
    if (a->second != b->second)
        return publication_size_compare(a->second, b->second);
    return publication_size_compare(a->third, b->third);
}

static int publication_row_order(const void *pa, const void *pb) {
    const struct text_node *a = pa, *b = pb;
    return slot_id_compare(a->id, b->id);
}

static int publication_parent_order(const void *pa, const void *pb) {
    const struct structure_parent *a = pa, *b = pb;
    return slot_id_compare(a->first, b->first);
}

// Whether the sorted `ids` holds `id`.
static bool publication_sorted_has(struct slot_id_list ids, struct slot_id id) {
    uint32_t lo = 0, hi = ids.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        int order = slot_id_compare(ids.at[mid], id);
        if (!order)
            return true;
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

// Whether the first `n` rows, in ascending id order, hold `id`.
static bool publication_rows_has(struct text_node_list rows, uint32_t n, struct slot_id id) {
    uint32_t lo = 0, hi = n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        int order = slot_id_compare(rows.at[mid].id, id);
        if (!order)
            return true;
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

// The place of `id` among the published items.
static bool publication_index(const struct helpers_projection *last, struct slot_id id, size_t *out,
                              struct slice *error) {
    struct size_option at = published_rows_index(&last->rows, id);
    if (!at.some) {
        *error = TEXT("a changed node was never published");
        return false;
    }
    *out = at.value;
    return true;
}

// The slot that a published number names.
static bool publication_number_slot(const struct node_numbers *numbers, uint32_t n, struct slot_id *out,
                                    struct slice *error) {
    struct slot_id_option id = node_numbers_id(numbers, n);
    if (!id.some) {
        *error = TEXT("a published number names no node");
        return false;
    }
    *out = id.value;
    return true;
}

// One past the last descendant of the held node that has number `n`.
static bool publication_end_of(const struct helpers_projection *last, const struct node_numbers *numbers,
                               uint32_t n, size_t *out, struct slice *error) {
    struct slot_id id;
    size_t i;
    if (!publication_number_slot(numbers, n, &id, error) || !publication_index(last, id, &i, error))
        return false;
    for (;;) {
        const struct u32_list *children = &last->tables.items.at[i].children;
        if (!children->count)
            break;
        if (!publication_number_slot(numbers, children->at[children->count - 1], &id, error)
            || !publication_index(last, id, &i, error))
            return false;
    }
    *out = i + 1;
    return true;
}

// The parent of `id` in the reader, if it has one.
static struct slot_id_option publication_parent(const struct reader_projection *reader, struct slot_id id) {
    struct text_node_option row = reader_projection_get(reader, id);
    if (!row.some || !row.value.layout.some)
        return (struct slot_id_option){};
    return row.value.layout.value.parent;
}

// The number of strict ancestors of `x` in the reader.
static size_t publication_depth(const struct reader_projection *reader, struct slot_id x) {
    size_t depth = 0;
    for (struct slot_id_option p = publication_parent(reader, x); p.some;
         p = publication_parent(reader, p.value))
        depth++;
    return depth;
}

// The number staged for `id`, with the fault as the text of the error.
static bool publication_stage(const struct node_numbers *numbers, const struct reader_projection *reader,
                              struct staged_numbers *staged, struct slot_id id, uint32_t *out,
                              struct slice *error) {
    struct core_fault fault = {};
    if (!node_numbers_stage(numbers, reader, staged, id, out, &fault)) {
        *error = helpers_fault(fault);
        return false;
    }
    return true;
}

// Whether the held node that has number `n` is removed by the change.
static bool publication_is_gone(const struct node_numbers *numbers, struct slot_id_list removed, uint32_t n) {
    struct slot_id_option id = node_numbers_id(numbers, n);
    return id.some && publication_sorted_has(removed, id.value);
}

static bool publication_same_numbers(struct u32_list a, struct u32_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (a.at[i] != b.at[i])
            return false;
    return true;
}

// The weight of a child that stays: a child holding another changed parent outweighs all the others.
static uint64_t publication_came_weight(void *context, size_t i) {
    const struct publication_came *came = context;
    if (slot_id_set_has(came->holds_change, came->came.at[i]))
        return (uint64_t)came->came.count + 1;
    return 1;
}

static struct structure_slot publication_created_slot(struct slot_id id) {
    return (struct structure_slot){STRUCTURE_SLOT_CREATED, .created = id};
}

// Whether the child at `i` of a run was held before the change.
static bool publication_held_at(struct size_option_list places, size_t i) {
    return i < places.count && places.at[i].some;
}

#if EXACT_NATIVE
// structure.rs:558-568
bool publication_sites_keeps_scene_wide(struct publication_sites *self,
                                        const struct core_plan_paint_reader *core,
                                        const struct node_numbers *numbers,
                                        const struct helpers_projection *last,
                                        const struct structure_built *built) {
    if (self->reorder && (built->list_changed || !publication_sites_keeps_lists(self, core, numbers, last)))
        return false;
    return !self->snap
           || publication_sites_keeps_snap(self, core, numbers, last, built->items, &built->rows,
                                           built->rebuilt_removals);
}

// structure.rs:596-636
void publication_sites_add_parents(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                   const struct node_numbers *numbers, const struct helpers_projection *last,
                                   struct text_node_list *updates) {
    size_t changed = updates->count;
#if EXACT_TIER2_TEXT
    publication_sites_add_text_ancestors(self, core, updates);
#endif
    struct reader_projection reader = core_session_reader(core->core);
    struct slot_id_set extras = {};
    EACH (row, *updates) {
        if (!row->layout.some || !row->layout.value.parent.some)
            continue;
        struct slot_id pid = row->layout.value.parent.value;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(self, core_plan_paint_reader_deref(core), pid);
        if (!site.some || site.value.first != SCENE_KIND_BUTTON || slot_id_set_has(extras, pid)
            || helpers_is_updated(core_plan_paint_reader_deref(core), SUBLIST(*updates, 0, changed), pid))
            continue;
        struct child_order order = reader_projection_child_order(&reader, pid);
        bool has_image = false;
        for (uint32_t i = 0; i < child_order_len(&order) && !has_image; i++) {
            struct slot_id_option child = child_order_get(&order, i);
            if (!child.some)
                continue;
            struct scene_kind_sites_site_pair_option s =
                publication_sites_site(self, core_plan_paint_reader_deref(core), child.value);
            has_image = s.some && s.value.second.node_type == IDS_NODE_TYPE_IMAGE;
        }
        const struct computed_style *style =
            core_session_computed_style(core_plan_paint_reader_deref(core), row->id);
        bool text_face_styled = style
                                && (computed_style_written(style, STYLE_PROP_ID_TEXT_ALIGN)
                                    || computed_style_written(style, STYLE_PROP_ID_LINE_CLAMP)
                                    || computed_style_written(style, STYLE_PROP_ID_WHITE_SPACE));
        bool had_text_face = false;
        struct u32_option held = node_numbers_held(numbers, pid);
        if (held.some) {
            struct button_face_slice_pair *face =
                u64_button_face_slice_pair_map_get(last->tables.sides.button_faces, (uint64_t)held.value);
            had_text_face = face && (face->first.text_align != 0 || face->first.line_break != 0);
        }
        if (has_image || text_face_styled || had_text_face)
            slot_id_set_add(&extras, pid);
    }
    EACH (id, extras) {
        struct text_node_option row = reader_projection_get(&reader, *id);
        if (row.some)
            PUSH(updates, row.value);
    }
}
#endif

// structure.rs:645-1045
bool publication_sites_structure(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                 const struct node_numbers *numbers, const struct helpers_projection *last,
                                 struct pending_change change, struct u64_scene_entry_slice_pair_map entries,
                                 struct structure_built_option *out, struct slice *error) {
    // Ok(None): a change only a walk publishes leaves `out` empty.
    *out = (struct structure_built_option){};
    struct reader_projection reader = core_session_reader(core->core);
    const struct scene_item_list *held = &last->tables.items;
    struct slot_id_list created = change.created;
    SORT(&created, slot_id_order);
    DEDUP(&created, slot_id_order);
    struct slot_id_list removed = change.removed;
    SORT(&removed, slot_id_order);
    DEDUP(&removed, slot_id_order);
    struct staged_numbers staged = {};
    struct structure_built built = {};
    built.entries = u64_scene_entry_slice_pair_map_clone(entries);
#if EXACT_NATIVE
    built.has_dialogs = PROPERTY_WORDS != 0 && self->dialogs;
    if (self->native)
        built.links = (struct native_tables_option){true, *self->native};
#endif
    // A child holding another changed parent must stay outside its parent's splices.
    struct slot_id_set holds_change = {};
    if (change.parents.count > 1)
        EACH (parent, change.parents) {
            struct slot_id_option next = {true, *parent};
            while (next.some && slot_id_set_add(&holds_change, next.value))
                next = publication_parent(&reader, next.value);
        }
    // Each changed parent's run, found with provisional numbers: a number staged for a
    // created node never equals a held one, and the held ones are the numbers' values.
    struct staged_numbers provisional = {};
    bool reuse_staged = change.parents.count == 1;
    struct structure_run_list runs = {};
    EACH (parent, change.parents) {
        struct slot_id x = *parent;
        size_t ix;
        if (!publication_index(last, x, &ix, error))
            return false;
        struct slot_id_list ids = {};
        struct child_order order = reader_projection_child_order(&reader, x);
        for (uint32_t i = 0; i < child_order_len(&order); i++) {
            struct slot_id_option child = child_order_get(&order, i);
            if (child.some)
                PUSH(&ids, child.value);
        }
        struct staged_numbers *target = reuse_staged ? &staged : &provisional;
        struct u32_list new_numbers = {};
        if (!structure_stage_children(numbers, &reader, target, ids, &new_numbers, error))
            return false;
        const struct u32_list *old = &held->at[ix].children;
        size_t k = 0;
        while (k < old->count && k < new_numbers.count && old->at[k] == new_numbers.at[k])
            k++;
        size_t rest = (old->count < new_numbers.count ? old->count : new_numbers.count) - k;
        size_t m = 0;
        while (m < rest && old->at[old->count - 1 - m] == new_numbers.at[new_numbers.count - 1 - m])
            m++;
        struct u32_list gone = SUBLIST(*old, k, old->count - m);
        struct slot_id_list came = SUBLIST(ids, k, ids.count - m);
        struct u32_list came_numbers = SUBLIST(new_numbers, k, new_numbers.count - m);
        struct size_size_structure_slot_list_triple_list splices = {};
        bool shifted_window = false;
        if (gone.count && came.count) {
            size_t g_lead = 0;
            while (g_lead < gone.count && publication_is_gone(numbers, removed, gone.at[g_lead]))
                g_lead++;
            size_t c_tail = 0;
            while (c_tail < came.count && publication_sorted_has(created, came.at[came.count - 1 - c_tail]))
                c_tail++;
            size_t c_end = came.count - c_tail;
            size_t c_lead = 0;
            while (c_lead < came.count && publication_sorted_has(created, came.at[c_lead]))
                c_lead++;
            size_t g_tail = 0;
            while (g_tail < gone.count
                   && publication_is_gone(numbers, removed, gone.at[gone.count - 1 - g_tail]))
                g_tail++;
            size_t g_end = gone.count - g_tail;
            if (g_lead > 0 && c_tail > 0 && c_end > 0
                && publication_same_numbers(SUBLIST(gone, g_lead, gone.count),
                                            SUBLIST(came_numbers, 0, c_end))) {
                size_t e;
                if (!publication_end_of(last, numbers, came_numbers.at[c_end - 1], &e, error))
                    return false;
                size_t first_at, first_end;
                struct slot_id first;
                if (!publication_number_slot(numbers, gone.at[0], &first, error)
                    || !publication_index(last, first, &first_at, error)
                    || !publication_end_of(last, numbers, gone.at[g_lead - 1], &first_end, error))
                    return false;
                PUSH(&splices, {first_at, first_end, {}});
                struct structure_slot_list created_parts = {};
                for (uint32_t c = c_end; c < came.count; c++)
                    PUSH(&created_parts, publication_created_slot(came.at[c]));
                PUSH(&splices, {e, e, created_parts});
                shifted_window = true;
            } else if (c_lead > 0 && g_tail > 0 && g_end > 0
                       && publication_same_numbers(SUBLIST(gone, 0, g_end),
                                                   SUBLIST(came_numbers, c_lead, came_numbers.count))) {
                size_t pos = ix + 1;
                if (k > 0 && !publication_end_of(last, numbers, old->at[k - 1], &pos, error))
                    return false;
                struct structure_slot_list created_parts = {};
                for (uint32_t c = 0; c < c_lead; c++)
                    PUSH(&created_parts, publication_created_slot(came.at[c]));
                PUSH(&splices, {pos, pos, created_parts});
                size_t last_at, last_end;
                struct slot_id last_id;
                if (!publication_number_slot(numbers, gone.at[g_end], &last_id, error)
                    || !publication_index(last, last_id, &last_at, error)
                    || !publication_end_of(last, numbers, gone.at[gone.count - 1], &last_end, error))
                    return false;
                PUSH(&splices, {last_at, last_end, {}});
                shifted_window = true;
            }
        }
        if (!shifted_window && !(gone.count == 0 && came.count == 0)) {
            struct size_option_list places = {};
            struct size_size_pair_list cuts = {};
            bool all_created = true;
            for (uint32_t i = 0; i < came.count && all_created; i++)
                all_created = publication_sorted_has(created, came.at[i]);
            if (all_created) {
                for (uint32_t g = 0; g < gone.count; g++) {
                    struct slot_id gone_id;
                    if (!publication_number_slot(numbers, gone.at[g], &gone_id, error))
                        return false;
                    if (!publication_sorted_has(removed, gone_id))
                        return true;
                }
                PUSH(&cuts, {came.count, gone.count});
            } else {
                struct u32_size_map was = {};
                for (uint32_t g = 0; g < gone.count; g++)
                    u32_size_map_put(&was, gone.at[g], g);
                for (uint32_t i = 0; i < came_numbers.count; i++) {
                    size_t *was_at = u32_size_map_get(was, came_numbers.at[i]);
                    PUSH(&places, was_at ? (struct size_option){true, *was_at} : (struct size_option){});
                }
                struct publication_came weight = {holds_change, came};
                struct bool_list stays =
                    structure_heaviest_increasing(places, publication_came_weight, &weight, gone.count);
                for (uint32_t i = 0; i < places.count; i++) {
                    if (!stays.at[i])
                        continue;
                    if (!places.at[i].some)
                        UNREACHABLE("a child that stays was held");
                    PUSH(&cuts, {i, places.at[i].value});
                }
                PUSH(&cuts, {came.count, gone.count});
            }
            size_t c0 = 0, g0 = 0;
            EACH (cut, cuts) {
                size_t c1 = cut->first, g1 = cut->second;
                struct u32_list gap = SUBLIST(gone, g0, g1);
                size_t seg_start = c0, seg_end = c1;
                c0 = c1 + 1;
                g0 = g1 + 1;
                if (!gap.count && seg_start == seg_end)
                    continue;
                size_t at_, end_;
                if (gap.count) {
                    struct slot_id first_id;
                    if (!publication_number_slot(numbers, gap.at[0], &first_id, error)
                        || !publication_index(last, first_id, &at_, error)
                        || !publication_end_of(last, numbers, gap.at[gap.count - 1], &end_, error))
                        return false;
                } else if (seg_start > 0 || k > 0) {
                    uint32_t before = seg_start == 0 ? old->at[k - 1] : came_numbers.at[seg_start - 1];
                    if (!publication_end_of(last, numbers, before, &end_, error))
                        return false;
                    at_ = end_;
                } else {
                    at_ = ix + 1;
                    end_ = ix + 1;
                }
                struct structure_slot_list parts = {};
                for (size_t i = seg_start; i < seg_end; i++) {
                    struct slot_id c = came.at[i];
                    if (publication_sorted_has(created, c)) {
                        PUSH(&parts, publication_created_slot(c));
                    } else if (publication_held_at(places, i)) {
                        size_t from, to;
                        if (!publication_index(last, c, &from, error)
                            || !publication_end_of(last, numbers, came_numbers.at[i], &to, error))
                            return false;
                        PUSH(&parts, ((struct structure_slot){STRUCTURE_SLOT_HELD, .held = {from, to}}));
                    } else {
                        return true;
                    }
                }
                PUSH(&splices, {at_, end_, parts});
            }
        }
        PUSH(&runs, ((struct structure_run){
                        .x = x,
                        .ix = ix,
                        .depth = change.parents.count > 1 ? publication_depth(&reader, x) : 0,
                        .ids = ids,
                        .staged_children = reuse_staged ? (struct u32_list_option){true, new_numbers}
                                                        : (struct u32_list_option){},
                        .splices = splices,
                    }));
    }
    struct size_size_size_triple_list spans = {};
    EACH (run, runs)
        EACH (s, run->splices)
            PUSH(&spans, {s->first, run->depth, s->second});
    SORT(&spans, publication_span_order);
    // Of two runs at one place, the first must be an insertion at the end of a deeper parent's
    // children, whose subtree ends where the other run begins; any other pair at one place, or
    // overlapping, only a walk orders.
    for (uint32_t i = 0; i + 1 < spans.count; i++) {
        const struct size_size_size_triple *a = &spans.at[i], *b = &spans.at[i + 1];
        if (a->third > b->first || (a->first == b->first && (a->third != a->first || a->second <= b->second)))
            return true;
    }
    // A changed parent inside another parent's run is moved or removed with it, and its own run's
    // place is in the moved items: only a walk places it.
    EACH (run, runs) {
        size_t lo = 0, hi = spans.count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (spans.at[mid].first <= run->ix)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo > 0 && run->ix < spans.at[lo - 1].third)
            return true;
    }
    // Stage the numbers as the walk issues them, a node's children when it is visited in the new
    // preorder: no changed parent is in a run, so a parent's place is its held index, and a created
    // child's is its run's, after every held item before the run.
    struct structure_event_list events = {};
    for (uint32_t r = 0; r < runs.count; r++) {
        struct structure_run *run = &runs.at[r];
        PUSH(&events, ((struct structure_event){.key_at = 2 * run->ix + 1, .run = r}));
        for (uint32_t si = 0; si < run->splices.count; si++) {
            struct structure_slot_list *parts = &run->splices.at[si].third;
            for (uint32_t j = 0; j < parts->count; j++)
                if (parts->at[j].kind == STRUCTURE_SLOT_CREATED)
                    PUSH(&events, ((struct structure_event){.key_at = 2 * run->splices.at[si].first,
                                                            .key_depth = SIZE_MAX - run->depth,
                                                            .key_index = j + 1,
                                                            .run = r,
                                                            .created = true,
                                                            .splice = si,
                                                            .part = j}));
        }
    }
    SORT(&events, publication_event_order);
    // Stage retirements before new keys and back actions can reuse their numbers.
    EACH (r, removed) {
        size_t i;
        if (!publication_index(last, *r, &i, error))
            return false;
        uint32_t node = held->at[i].node.node;
        PUSH(&built.removed, ((struct size_u32_u64_triple){i, node, scene_node_key(&held->at[i].node)}));
        if (u32_u64_u32_pair_map_has(last->keyed.nodes, node))
            u32_u64_u32_pair_option_map_put(&built.keyed, node, (struct u64_u32_pair_option){});
        if (u32_set_has(last->keyed.backs, node))
            PUSH(&built.backs, ((struct u32_bool_pair){node, false}));
    }
    struct slot_id_u32_pair_list scratch_pending = {};
    struct slot_id_list scratch_ids = {};
    struct structure_parent_list parents = {};
    for (uint32_t e = 0; e < events.count; e++) {
        struct structure_event *event = &events.at[e];
        struct structure_run *run = &runs.at[event->run];
        if (!event->created) {
            struct u32_list_option taken = TAKE(&run->staged_children);
            struct u32_list children = {};
            if (taken.some)
                children = taken.value;
            else if (!structure_stage_children(numbers, &reader, &staged, run->ids, &children, error))
                return false;
            PUSH(&parents, ((struct structure_parent){run->x, children}));
            continue;
        }
        struct structure_slot_list *parts = &run->splices.at[event->splice].third;
        if (parts->at[event->part].kind != STRUCTURE_SLOT_CREATED)
            UNREACHABLE("an event names a created child");
        struct slot_id c = parts->at[event->part].created;
        uint32_t n;
        if (!publication_stage(numbers, &reader, &staged, c, &n, error))
            return false;
        struct size_range_option fresh = {};
        if (!publication_sites_created(self, core, numbers, &staged, created, c, n, &scratch_pending,
                                       &scratch_ids, &built, &fresh, error))
            return false;
        if (!fresh.some)
            return true;
        parts->at[event->part] = (struct structure_slot){STRUCTURE_SLOT_FRESH, .fresh = fresh.value};
    }
    EACH (run, runs)
        EACH (s, run->splices)
            PUSH(&built.splices, structure_splice_new(s->first, s->second, run->depth, s->third));
    SORT(&built.splices, publication_splice_order);
    structure_built_index_held(&built);
    // Every held item a splice drops is a removed node, and every removed node is one.
    size_t replaced = 0, kept = 0;
    EACH (s, built.splices) {
        replaced += s->end - s->at;
        kept += structure_splice_held(s);
    }
    size_t dropped = replaced - kept;
    if (dropped != removed.count)
        return true;
    EACH (r, built.removed)
        if (!structure_built_drops(&built, r->first))
            return true;
    SORT(&built.removed, publication_removed_order);
    struct text_node_list rows = change.updated;
    SORT(&rows, publication_row_order);
    uint32_t updated = rows.count;
    EACH (p, parents) {
        if (publication_rows_has(rows, updated, p->first))
            continue;
        struct text_node_option row = reader_projection_get(&reader, p->first);
        if (!row.some) {
            *error = TEXT("a changed parent is not mounted");
            return false;
        }
        PUSH(&rows, row.value);
    }
#if EXACT_TIER2_TEXT
    // A paragraph owns the glyphs of its runs, including runs added or removed below it.
    publication_sites_add_text_ancestors(self, core, &rows);
#endif
    if (rows.count != updated)
        SORT(&rows, publication_row_order);
    SORT(&parents, publication_parent_order);
    struct scene_sides scratch_sides = {};
    size_t next_parent = 0;
    EACH (r, rows) {
        struct text_node row = *r;
        struct slot_id id = row.id;
        size_t i;
        if (!publication_index(last, id, &i, error))
            return false;
        uint32_t node;
        if (!publication_stage(numbers, &reader, &staged, id, &node, error))
            return false;
        // A back action added to or removed from a node that stays moves the outlet of every keyed
        // node below it: only a walk finds them.
        if (helpers_has_back_action(&row) != u32_set_has(last->keyed.backs, node))
            return true;
        struct u64_option key = structure_key_of(&row);
        if (key.some || u32_u64_u32_pair_map_has(last->keyed.nodes, node)) {
            struct u32_option outlet = {};
            struct u64_u32_pair *known = u32_u64_u32_pair_map_get(last->keyed.nodes, node);
            if (known)
                outlet = (struct u32_option){true, known->second};
            else if (!structure_outlet(&reader, numbers, &staged, &row, &outlet, error))
                return false;
            u32_u64_u32_pair_option_map_put(
                &built.keyed, node,
                (struct u64_u32_pair_option){key.some && outlet.some, {key.value, outlet.value}});
        }
        struct u32_list_option children = {};
        if (next_parent < parents.count && slot_id_compare(parents.at[next_parent].first, id) == 0) {
            children = (struct u32_list_option){true, parents.at[next_parent].second};
            next_parent++;
        }
        if (!publication_sites_rebuild(self, core,
#if EXACT_NATIVE
                                       numbers,
#endif
                                       last, i, node, row, children, &scratch_sides, &built, error))
            return false;
    }
    built.numbers = staged;
    if (!publication_sites_entries(self, core, last, numbers, &built, entries, error))
        return false;
    *out = (struct structure_built_option){true, built};
    return true;
}
