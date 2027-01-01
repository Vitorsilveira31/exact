// scene/src/read.rs
#include "child-order.h"

static bool snapshot_snapshot_authored_in_walk(const struct snapshot_snapshot *self,
                                               const struct scene_item *item, bool inherited);
#if EXACT_NATIVE
static bool snapshot_snapshot_native_pointer(const struct snapshot_snapshot *self, uint32_t node);
#endif
static int64_t snapshot_snapshot_paint_rank(const struct snapshot_snapshot *self, uint32_t node);

// A node and the scene it is read in; the context of the reads that `input_read` makes.
struct node_read {
    const struct snapshot_snapshot *self;
    uint32_t node;
};

struct authored_walk {
    const struct snapshot_snapshot *self;
    uint32_t node;
    bool inherited;
};

struct reading_state {
    void (*visit)(void *context);
    void *visit_context;
    struct u32_list out;
};

// Each row of `Rows<R>` is a map from the node to the row and its text.
#if EXACT_NATIVE
static const struct chrome_slice_pair *row_chrome(const struct snapshot_snapshot *self, uint32_t node) {
    return u64_chrome_slice_pair_map_get(self->sides.chrome, node);
}
static const struct chrome_item_slice_pair *row_chrome_item(const struct snapshot_snapshot *self,
                                                            uint32_t node) {
    return u64_chrome_item_slice_pair_map_get(self->sides.chrome_items, node);
}
static const struct tab_bar_slice_pair *row_tab_bar(const struct snapshot_snapshot *self, uint32_t node) {
    return u64_tab_bar_slice_pair_map_get(self->sides.tab_bars, node);
}
static const struct tab_bar_item_slice_pair *row_tab_bar_item(const struct snapshot_snapshot *self,
                                                              uint32_t node) {
    return u64_tab_bar_item_slice_pair_map_get(self->sides.tab_bar_items, node);
}
#endif
static const struct clip_rect_slice_pair *row_clip_rect(const struct snapshot_snapshot *self, uint32_t node) {
    return u64_clip_rect_slice_pair_map_get(self->sides.clips, node);
}
#if EXACT_NATIVE
static const struct scene_effect_slice_pair *row_effect(const struct snapshot_snapshot *self, uint32_t node) {
    return u64_scene_effect_slice_pair_map_get(self->sides.effects, node);
}
#endif
static const struct scene_paint_order_slice_pair *row_paint_order(const struct snapshot_snapshot *self,
                                                                  uint32_t node) {
    return u64_scene_paint_order_slice_pair_map_get(self->sides.stacking, node);
}
static const struct slop_slice_pair *row_slop(const struct snapshot_snapshot *self, uint32_t node) {
    return u64_slop_slice_pair_map_get(self->sides.slops, node);
}

// The reads of `input_read`, each taking its node from the context.
#if EXACT_NATIVE
static const struct tab_bar_item_slice_pair *read_tab_bar_item_at(void *context) {
    const struct node_read *at = context;
    return row_tab_bar_item(at->self, at->node);
}
static const struct tab_bar_slice_pair *read_tab_bar_at(void *context) {
    const struct node_read *at = context;
    return row_tab_bar(at->self, at->node);
}
static const struct chrome_item_slice_pair *read_chrome_item_at(void *context) {
    const struct node_read *at = context;
    return row_chrome_item(at->self, at->node);
}
static const struct chrome_slice_pair *read_chrome_at(void *context) {
    const struct node_read *at = context;
    return row_chrome(at->self, at->node);
}
#endif
static struct u32_option read_parent_at(void *context) {
    const struct node_read *at = context;
    return snapshot_snapshot_parent(at->self, at->node);
}
static struct scene_role_option read_role_at(void *context) {
    const struct node_read *at = context;
    return snapshot_snapshot_role(at->self, at->node);
}
#if EXACT_NATIVE
static bool read_native_pointer_at(void *context) {
    const struct node_read *at = context;
    return snapshot_snapshot_native_pointer(at->self, at->node);
}
#endif
static const struct scene_item *read_item_at(void *context) {
    const struct node_read *at = context;
    return snapshot_snapshot_item(at->self, at->node);
}
static uint64_t read_revision_at(void *context) {
    const struct node_read *at = context;
    return at->self->header.revision;
}

// The boundary that `Self::inert_boundary` is for the inert walks.
static bool inert_boundary_callback(void *context, const struct snapshot_snapshot *self, uint32_t node) {
    (void)context;
    return snapshot_snapshot_inert_boundary(self, node);
}

static bool authored_boundary(void *context) {
    const struct authored_walk *walk = context;
    return walk->inherited && snapshot_snapshot_inert_boundary(walk->self, walk->node);
}

static void no_visit(void *context) {
    (void)context;
}

// Whether `at` lies in the box that starts at (x, y) with the size (w, h).
static bool within(struct f32_f32_pair at, float x, float y, float w, float h) {
    return at.first >= x && at.first < x + w && at.second >= y && at.second < y + h;
}

// `Vec::reserve`: the stack's capacity is what a visit reads.
static void stack_reserve(struct u32_bool_pair_list *stack, size_t additional) {
    if (stack->room - stack->count < additional)
        list_grow((void **)&stack->at, &stack->room, stack->count, (uint32_t)additional, sizeof *stack->at);
}

static int rank_pair_order(const void *a, const void *b) {
    int64_t x = ((const struct i64_u32_pair *)a)->first, y = ((const struct i64_u32_pair *)b)->first;
    return (x > y) - (x < y);
}

static bool pairs_sorted(const struct i64_u32_pair *at, uint32_t count) {
    for (uint32_t i = 1; i < count; i++)
        if (at[i - 1].first > at[i].first)
            return false;
    return true;
}

static bool children_ranks_sorted(const struct snapshot_snapshot *self, struct u32_list children) {
    int64_t previous = 0;
    for (uint32_t i = 0; i < children.count; i++) {
        int64_t rank = snapshot_snapshot_paint_rank(self, children.at[i]);
        if (i && previous > rank)
            return false;
        previous = rank;
    }
    return true;
}

static struct target_refusal_option refusal(enum target_refusal_kind kind) {
    return (struct target_refusal_option){true, {.kind = kind}};
}

// The state of `reading_order_visiting`: each step calls its `visit`, each node it enters is pushed.
static void reading_step(void *context, size_t capacity) {
    (void)capacity;
    struct reading_state *state = context;
    state->visit(state->visit_context);
}

static bool reading_enter(void *context, const struct scene_item *item) {
    struct reading_state *state = context;
    PUSH(&state->out, item->node.node);
    return true;
}

// read.rs:440-493
bool snapshot_snapshot_is_native_chrome_item(const struct snapshot_snapshot *self, uint32_t id,
                                             const struct walk_facts *facts, bool allow_disabled) {
#if EXACT_NATIVE
    struct node_read at = {self, id};
    const struct tab_bar_item_slice_pair *tab_item =
        read_input_read_tab_bar_item_slice_pair_ref(facts, read_tab_bar_item_at, &at);
    if (tab_item) {
        const struct tab_bar_item *item = &tab_item->first;
        struct node_read bar_at = {self, item->bar};
        const struct tab_bar_slice_pair *tab_bar =
            read_input_read_tab_bar_slice_pair_ref(facts, read_tab_bar_at, &bar_at);
        if (tab_bar) {
            bool bar_visible = tab_bar->first.hidden == 0;
            bool enabled = (item->flags & (1u << 1)) == 0;
            bool modal_open = snapshot_snapshot_presenter_blocked(self);
            if (!bar_visible || (!enabled && !allow_disabled) || modal_open)
                return false;
            return !snapshot_snapshot_inert_reading_skipping(
                self, id, facts, self->authored_inert != 0, snapshot_snapshot_has_coverage(self),
                (struct u32_option){true, item->bar}, inert_boundary_callback, nullptr);
        }
    }
    const struct chrome_item_slice_pair *chrome_item =
        read_input_read_chrome_item_slice_pair_ref(facts, read_chrome_item_at, &at);
    if (chrome_item) {
        const struct chrome_item *item = &chrome_item->first;
        struct node_read route_at = {self, item->route};
        const struct chrome_slice_pair *chrome_pair =
            read_input_read_chrome_slice_pair_ref(facts, read_chrome_at, &route_at);
        if (chrome_pair) {
            const struct chrome *chrome = &chrome_pair->first;
            bool bar_visible;
            if ((item->flags & (1u << 6)) != 0) {
                struct node_read header_at = {self, item->header};
                bar_visible = false;
                if ((item->flags & (1u << 7)) == 0) {
                    struct u32_option parent = read_input_read_u32_option(facts, read_parent_at, &header_at);
                    if (parent.some && parent.value == item->route) {
                        struct scene_role_option role =
                            read_input_read_scene_role_option(facts, read_role_at, &header_at);
                        bar_visible = role.some && role.value == SCENE_ROLE_TOOLBAR;
                    }
                }
            } else {
                bar_visible = chrome->bar != 2 && chrome->header == item->header;
            }
            bool enabled = (item->flags & (1u << 1)) == 0;
            bool readout = (item->flags & (1u << 5)) != 0;
            if (!bar_visible || (!enabled && !allow_disabled) || readout)
                return false;
            if (snapshot_snapshot_presenter_blocked(self) && !u32_set_has(self->modals, item->route))
                return false;
            return !snapshot_snapshot_inert_reading_skipping(
                self, id, facts, self->authored_inert != 0, snapshot_snapshot_has_coverage(self),
                (struct u32_option){true, item->header}, inert_boundary_callback, nullptr);
        }
    }
#else
    (void)self;
    (void)id;
    (void)facts;
    (void)allow_disabled;
#endif
    return false;
}

// read.rs:495-500
static bool snapshot_snapshot_authored_in_walk(const struct snapshot_snapshot *self,
                                               const struct scene_item *item, bool inherited) {
    struct authored_walk walk = {self, item->node.node, inherited};
    struct bool_option inert =
        read_inert_at((item->node.flags & AUTHOREDINERT) != 0, authored_boundary, &walk);
    return inert.some ? inert.value : inherited;
}

// read.rs:514-523
void snapshot_snapshot_walk_preorder(const struct snapshot_snapshot *self, uint32_t node, bool live,
                                     void (*visit)(void *context, size_t), void *visit_context,
                                     bool (*enter)(void *context, const struct scene_item *),
                                     void *enter_context) {
    struct u32_bool_pair_list stack = {};
    snapshot_snapshot_walk_preorder_with(self, node, live, &stack, visit, visit_context, enter,
                                         enter_context);
}

// read.rs:525-569
void snapshot_snapshot_walk_preorder_with(const struct snapshot_snapshot *self, uint32_t node, bool live,
                                          struct u32_bool_pair_list *stack,
                                          void (*visit)(void *context, size_t), void *visit_context,
                                          bool (*enter)(void *context, const struct scene_item *),
                                          void *enter_context) {
    bool check_inert = live && self->authored_inert != 0;
    struct u32_option parent = {};
    if (check_inert)
        parent = snapshot_snapshot_parent(self, node);
    if (parent.some && snapshot_snapshot_navigation_covered(self, parent.value))
        return;
    // A chain of only children needs no pending siblings. Inertness around `node` does
    // not change its name.
    struct u32_bool_pair next = {node, false};
    bool has_next = true;
    struct u32_bool_pair inline_[16] = {};
    uint32_t len = 0;
    stack->count = 0;
    for (;;) {
        struct u32_bool_pair current;
        if (has_next) {
            current = next;
            has_next = false;
        } else if (stack->count) {
            current = *POP(stack);
        } else if (len) {
            current = inline_[--len];
        } else {
            break;
        }
        visit(visit_context, stack->room);
        const struct scene_item *item = snapshot_snapshot_item(self, current.first);
        if (!item
            || (live && snapshot_snapshot_covered_at(self, current.first, nullptr, (struct u32_option){})))
            continue;
        bool inert = check_inert && snapshot_snapshot_authored_in_walk(self, item, current.second);
        bool descend = inert ? snapshot_snapshot_has_inert_boundaries(self) : enter(enter_context, item);
        if (!descend)
            continue;
        const struct u32_list children = item->children;
        has_next = children.count > 0;
        if (has_next)
            next = (struct u32_bool_pair){children.at[0], inert};
        // The siblings, last first: the first ones fill the inline buffer and the rest the stack.
        size_t siblings = children.count ? children.count - 1 : 0;
        size_t room_inline = 16 - len;
        stack_reserve(stack, siblings > room_inline ? siblings - room_inline : 0);
        for (uint32_t i = children.count; i-- > 1;) {
            struct u32_bool_pair pair = {children.at[i], inert};
            if (len < 16)
                inline_[len++] = pair;
            else
                PUSH(stack, pair);
        }
    }
}

// read.rs:573-575
struct u32_list snapshot_snapshot_reading_order(const struct snapshot_snapshot *self) {
    return snapshot_snapshot_reading_order_visiting(self, no_visit, nullptr);
}

// read.rs:579-593
struct u32_list snapshot_snapshot_reading_order_visiting(const struct snapshot_snapshot *self,
                                                         void (*visit)(void *context), void *context) {
    struct reading_state state = {visit, context, {}};
    struct u32_bool_pair_list stack = {};
    EACH (root, self->roots) {
        snapshot_snapshot_walk_preorder_with(self, *root, true, &stack, reading_step, &state, reading_enter,
                                             &state);
    }
    return state.out;
}

// read.rs:609-617
struct f32_f32_f32_f32_tuple_option snapshot_snapshot_window_frame(const struct snapshot_snapshot *self,
                                                                   uint32_t node) {
    const struct scene_item *item = snapshot_snapshot_item(self, node);
    if (!item)
        return (struct f32_f32_f32_f32_tuple_option){};
    const struct scene_node *n = &item->node;
    float x = n->x, y = n->y;
    uint32_t at = node;
    struct u32_option parent;
    while ((parent = snapshot_snapshot_parent(self, at)).some) {
        const struct scene_item *ancestor = snapshot_snapshot_item(self, parent.value);
        if (!ancestor)
            return (struct f32_f32_f32_f32_tuple_option){};
        x = x + ancestor->node.x;
        y = y + ancestor->node.y;
        at = parent.value;
    }
    return (struct f32_f32_f32_f32_tuple_option){true, {x, y, n->width, n->height}};
}

#if EXACT_NATIVE
// read.rs:684-686
// Input eligibility, including the covered-entry gate.
static bool snapshot_snapshot_native_pointer(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_effect_slice_pair *effect = row_effect(self, node);
    return !effect || effect->first.interactive != 0;
}
#endif

// read.rs:696-698
static int64_t snapshot_snapshot_paint_rank(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_paint_order_slice_pair *order = row_paint_order(self, node);
    return order ? order->first.rank : 0;
}

// read.rs:701-728
// Stable sibling ranks and IDs, or `None` when the caller can use the child list directly.
struct i64_u32_pair_list_option snapshot_snapshot_rank_children(
    const struct snapshot_snapshot *self, struct u32_list children,
    struct i64_u32_pair_x16 *inline_, struct i64_u32_pair_list *spill) {
    if (children.count <= 1 || self->sides.stacking.count == 0)
        return (struct i64_u32_pair_list_option){};
    struct i64_u32_pair_list ranked = {};
    if (children.count <= 16) {
        for (uint32_t i = 0; i < children.count; i++)
            inline_->at[i] =
                (struct i64_u32_pair){snapshot_snapshot_paint_rank(self, children.at[i]), children.at[i]};
        if (pairs_sorted(inline_->at, children.count))
            return (struct i64_u32_pair_list_option){};
        ranked = (struct i64_u32_pair_list){inline_->at, children.count, 16};
    } else {
        if (children_ranks_sorted(self, children))
            return (struct i64_u32_pair_list_option){};
        spill->count = 0;
        for (uint32_t i = 0; i < children.count; i++)
            PUSH(spill,
                 ((struct i64_u32_pair){snapshot_snapshot_paint_rank(self, children.at[i]), children.at[i]}));
        ranked = *spill;
    }
    SORT(&ranked, rank_pair_order);
    return (struct i64_u32_pair_list_option){true, ranked};
}

// read.rs:750-762
struct u32_option snapshot_snapshot_hit(const struct snapshot_snapshot *self, float x, float y,
                                        struct f32_f32_pair (*offset)(void *context, uint32_t),
                                        void *context) {
    EACH_BACK (root, self->roots) {
        struct u32_option hit = snapshot_snapshot_hit_in(self, *root, (struct f32_f32_pair){0.f, 0.f},
                                                         (struct f32_f32_pair){x, y}, offset, context, false);
        if (hit.some)
            return hit;
    }
    return (struct u32_option){};
}

// read.rs:764-820
struct u32_option snapshot_snapshot_hit_in(const struct snapshot_snapshot *self, uint32_t id,
                                           struct f32_f32_pair origin, struct f32_f32_pair at,
                                           struct f32_f32_pair (*offset)(void *context, uint32_t),
                                           void *context, bool inherited) {
    const struct scene_item *item = snapshot_snapshot_item(self, id);
    if (!item || snapshot_snapshot_covered_at(self, id, nullptr, (struct u32_option){}))
        return (struct u32_option){};
    bool inert = self->authored_inert != 0 && snapshot_snapshot_authored_in_walk(self, item, inherited);
    if (inert && !snapshot_snapshot_has_inert_boundaries(self))
        return (struct u32_option){};
    const struct scene_node *n = &item->node;
    float ox = origin.first + n->x, oy = origin.second + n->y;
    if (item->children.count) {
        // A ClipRect bounds descendants only, in the owner's box before its own offset (R16).
        const struct clip_rect_slice_pair *clip = row_clip_rect(self, id);
        bool open =
            !clip
            || within(at, ox + clip->first.x, oy + clip->first.y, clip->first.width, clip->first.height);
        if (open) {
            float sx = 0.f, sy = 0.f;
            if (n->flags & SCROLLS) {
                struct f32_f32_pair scroll = offset(context, id);
                sx = scroll.first;
                sy = scroll.second;
            }
            struct f32_f32_pair child_origin = {ox - sx, oy - sy};
            struct i64_u32_pair_x16 inline_ = {};
            struct i64_u32_pair_list spill = {};
            struct i64_u32_pair_list_option ranked =
                snapshot_snapshot_rank_children(self, item->children, &inline_, &spill);
            struct u32_option hit = {};
            if (!ranked.some) {
                for (uint32_t i = item->children.count; i-- > 0 && !hit.some;)
                    hit = snapshot_snapshot_hit_in(self, item->children.at[i], child_origin, at, offset,
                                                   context, inert);
            } else {
                for (uint32_t i = ranked.value.count; i-- > 0 && !hit.some;)
                    hit = snapshot_snapshot_hit_in(self, ranked.value.at[i].second, child_origin, at, offset,
                                                   context, inert);
            }
            if (hit.some)
                return hit;
        }
    }
#if EXACT_NATIVE
    if (!snapshot_snapshot_native_pointer(self, id))
        return (struct u32_option){};
#endif
    if (!read_takes(n->flags) || inert)
        return (struct u32_option){};
    const struct slop_slice_pair *slop = row_slop(self, id);
    struct slop s = slop ? slop->first : (struct slop){};
    float w = n->width + s.left + s.right, h = n->height + s.top + s.bottom;
    if (within(at, ox - s.left, oy - s.top, w, h))
        return (struct u32_option){true, id};
    return (struct u32_option){};
}

// read.rs:687-696
bool snapshot_snapshot_takes_input(const struct snapshot_snapshot *self, uint32_t node) {
#if EXACT_NATIVE
    if (!snapshot_snapshot_native_pointer(self, node))
        return false;
#endif
    const struct scene_item *item = snapshot_snapshot_item(self, node);
    return item && read_takes(item->node.flags) && !snapshot_snapshot_inert(self, node);
}

// read.rs:840-842
bool snapshot_snapshot_accepts_target(const struct snapshot_snapshot *self, struct scene_target target) {
    return !snapshot_snapshot_target_refusal(self, target, nullptr, (struct scene_observed_option){}).some;
}

// read.rs:845-853
bool snapshot_snapshot_accepts_target_with(const struct snapshot_snapshot *self, struct scene_target target,
                                           bool (*inert)(void *context, uint32_t), void *context) {
    struct target_refusal_option refused =
        snapshot_snapshot_target_refusal(self, target, nullptr, (struct scene_observed_option){});
    if (!refused.some)
        return true;
    if (refused.value.kind != TARGET_REFUSAL_INERT)
        return false;
    const struct scene_item *item = snapshot_snapshot_item(self, target.node);
    return item && read_takes(item->node.flags) && !inert(context, target.node);
}

#if EXACT_NATIVE
// read.rs:858-880
bool snapshot_snapshot_accepts_back_target(const struct snapshot_snapshot *self, struct scene_target target) {
    uint32_t id = target.node;
    struct target_refusal_option refused =
        snapshot_snapshot_target_refusal(self, target, nullptr, (struct scene_observed_option){});
    if (!refused.some)
        return true;
    const struct scene_item *item = snapshot_snapshot_item(self, id);
    if (refused.value.kind != TARGET_REFUSAL_INERT || !item || !read_takes(item->node.flags))
        return false;
    EACH (entry, self->sides.chrome) {
        const struct chrome *bar = &entry->value.first;
        if (bar->back == id && bar->bar != 2 && bar->header != 0
            && (!snapshot_snapshot_presenter_blocked(self) || u32_set_has(self->modals, bar->node))
            && !snapshot_snapshot_inert_reading_skipping(
                self, id, nullptr, snapshot_snapshot_has_authored_inert(self), true,
                (struct u32_option){true, bar->header}, inert_boundary_callback, nullptr))
            return true;
    }
    return false;
}
#endif

// read.rs:882-916
struct target_refusal_option snapshot_snapshot_target_refusal(const struct snapshot_snapshot *self,
                                                              struct scene_target target,
                                                              const struct walk_facts *facts,
                                                              struct scene_observed_option observation) {
    bool observed_scroll = observation.some && observation.value == SCENE_OBSERVED_SCROLL;
    uint32_t node = target.node;
    struct node_read at = {self, node};
    if (!observed_scroll) {
        uint64_t held = read_input_read_u64(facts, read_revision_at, &at);
        if (target.revision > held)
            return (struct target_refusal_option){true, {.kind = TARGET_REFUSAL_AHEAD, .ahead = held}};
    }
    const struct scene_item *item = read_input_read_scene_item_ref(facts, read_item_at, &at);
    if (!item)
        return refusal(TARGET_REFUSAL_GONE);
    if (item->node.generation != target.generation)
        return (struct target_refusal_option){
            true, {.kind = TARGET_REFUSAL_REBOUND, .rebound = item->node.generation}};
    uint32_t flags = item->node.flags;
    if (observed_scroll && (flags & SCROLLS) == 0)
        return refusal(TARGET_REFUSAL_KIND);
#if EXACT_NATIVE
    if (!observed_scroll && !read_input_read_bool(facts, read_native_pointer_at, &at))
        return refusal(TARGET_REFUSAL_POINTER);
#endif
    if (snapshot_snapshot_inert_reading(self, node, facts, self->authored_inert != 0)
        && !snapshot_snapshot_is_native_chrome_item(self, node, facts, false))
        return refusal(TARGET_REFUSAL_INERT);
    if (!observed_scroll && !read_takes(flags))
        return refusal(TARGET_REFUSAL_KIND);
    return (struct target_refusal_option){};
}

// read.rs:929-931
bool read_takes(uint32_t flags) {
    return (flags & (PRESSABLE | EDITABLE)) != 0 && (flags & FLAG_DISABLED) == 0;
}

// read.rs:1062-1064
const struct scene_entry *snapshot_snapshot_entry(const struct snapshot_snapshot *self, uint64_t visit) {
    const struct scene_entry_slice_pair *entry =
        u64_scene_entry_slice_pair_map_get(self->sides.entries, visit);
    return entry ? &entry->first : nullptr;
}

// read.rs:1067-1069
bool snapshot_snapshot_field_accepts_submit(const struct snapshot_snapshot *self, uint32_t node) {
    const struct scene_item *item = snapshot_snapshot_item(self, node);
    return item && (item->node.flags & FIELDSUBMIT) != 0;
}
