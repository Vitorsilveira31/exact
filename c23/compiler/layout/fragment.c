// layout/api/src/fragment.rs
#include "layout.h"

static void fragment_clamp_baselines(struct fragment *self, struct writing writing);
static struct space_id fragment_storage_normalize_and_pack(struct fragment_storage *self,
                                                           const struct constraint_space *space,
                                                           struct subtree_deps deps,
                                                           struct subtree_hints hints);
static void fragment_storage_retain_edges(struct fragment_storage *self,
                                          struct exclusion_space_id_option exclusions,
                                          struct break_token_id_option token);
static struct fragment_id fragment_storage_name_next(struct fragment_storage *self, const struct fragment *f);

// fragment.rs:44-46
struct out_of_flow_list out_of_flows_deref(const struct out_of_flows *self) {
    return self->value ? *self->value : (struct out_of_flow_list){};
}

// fragment.rs:55-57
struct out_of_flows out_of_flows_from_out_of_flow_list(struct out_of_flow_list list) {
    if (!list.count)
        return (struct out_of_flows){};
    return (struct out_of_flows){BOX(list)};
}

// fragment.rs:63-65
static void fragment_clamp_baselines(struct fragment *self, struct writing writing) {
    self->baselines = baselines_clamped(self->baselines, types_logical_size(writing, self->size).at[1]);
}

// fragment.rs:68-86
struct layout_rect fragment_overflow_for_parent(const struct fragment *self,
                                                const struct style_box_style *style) {
    enum overflow inline_axis = style->overflow.at[0];
    enum overflow block_axis = style->overflow.at[1];
    enum overflow x = inline_axis;
    enum overflow y = block_axis;
    if (style->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB) {
        x = block_axis;
        y = inline_axis;
    }
    struct layout_rect rect = self->overflow;
    if (x != OVERFLOW_VISIBLE) {
        rect.x = LAYOUT_UNIT_ZERO;
        rect.width = self->size.width;
    }
    if (y != OVERFLOW_VISIBLE) {
        rect.y = LAYOUT_UNIT_ZERO;
        rect.height = self->size.height;
    }
    return rect;
}

// fragment.rs:119-166
struct intrinsic_input intrinsic_input_normalize_for(const struct intrinsic_input *self, enum solver solver,
                                                     struct subtree_deps deps, struct subtree_hints hints,
                                                     const struct style_box_style *style, bool has_leaf) {
    struct intrinsic_input key = *self;
    if (!subtree_deps_reads_basis(deps, 0, self->orthogonal_flow)
        || (subtree_hints_node_no_own_inline_basis(hints)
            && key.writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB))
        key.percent_basis.at[0] = (struct layout_unit_option){};
    if (!subtree_deps_reads_basis(deps, 1, self->orthogonal_flow))
        key.percent_basis.at[1] = (struct layout_unit_option){};
    if (hints.intrinsic_depends_on_block == 0 && !has_leaf)
        key.ignore_preferred_block_size = false;
    if (hints.intrinsic_depends_on_block == 0 && deps.percentage.at[1] == 0 && deps.calc.at[1] == 0
        && deps.available_block == 0)
        key.definite_block = (struct layout_unit_option){};
    if (!has_leaf && style->leaf_sizing.kind == LEAF_SIZING_INTRINSIC
        && (solver == SOLVER_BLOCK || solver == SOLVER_FLEX || solver == SOLVER_GRID)
        && style->size.at[0].kind == LENGTH_VALUE_AUTO && !style->aspect_ratio.some)
        key.ignore_preferred_inline_size = false;
    if (!has_leaf && style->leaf_sizing.kind == LEAF_SIZING_INTRINSIC
        && style->min_size.at[0].kind == LENGTH_VALUE_AUTO && style->max_size.at[0].kind == LENGTH_VALUE_AUTO
        && !style->aspect_ratio.some)
        key.ignore_inline_bounds = false;
    return key;
}

// fragment.rs:196-211
struct leaf_memo leaf_memo_empty(struct epoch epoch, struct env_revision env) {
    return (struct leaf_memo){
        .epoch = epoch,
        .env = env,
        .min_w = NO_LEAF_UNIT,
        .max_w = NO_LEAF_UNIT,
        .invariant_from = NO_LEAF_UNIT,
        .nat_h = 0,
        .nat_baseline = NO_LEAF_UNIT,
        .nat_block_cap = NO_LEAF_UNIT,
        .last_w = NO_LEAF_UNIT,
        .last_h = 0,
        .last_baseline = NO_LEAF_UNIT,
        .last_block_cap = NO_LEAF_UNIT,
    };
}

// fragment.rs:254-261
struct fragment_pending fragment_pending_default(void) {
    return (struct fragment_pending){.room = QUEUED};
}

// fragment.rs:265-271
void fragment_pending_push_back(struct fragment_pending *self, struct fragment_release work) {
    if (self->first.count < self->room)
        PUSH(&self->first, work);
    else
        fragment_pending_spill(self, work);
}

// fragment.rs:273-280
void fragment_pending_spill(struct fragment_pending *self, struct fragment_release work) {
    struct fragment_release_list *back = LAST(self->spilled);
    if (!back || back->count == QUEUED)
        PUSH(&self->spilled, (struct fragment_release_list){});
    PUSH(LAST(self->spilled), work);
    self->after += 1;
    self->room = 0;
}

// fragment.rs:282-291
struct fragment_release_option fragment_pending_pop_front(struct fragment_pending *self) {
    struct fragment_release_option work = {};
    if (self->first.count) {
        work = (struct fragment_release_option){true, self->first.at[0]};
        REMOVE(&self->first, 0, 1);
    } else if (self->after != 0) {
        work = fragment_pending_refill(self);
    }
    return work;
}

// fragment.rs:293-300
struct fragment_release_option fragment_pending_refill(struct fragment_pending *self) {
    if (!self->spilled.count)
        return (struct fragment_release_option){};
    self->first = self->spilled.at[0];
    REMOVE(&self->spilled, 0, 1);
    self->after -= self->first.count;
    if (self->after == 0)
        self->room = QUEUED;
    if (!self->first.count)
        return (struct fragment_release_option){};
    struct fragment_release work = self->first.at[0];
    REMOVE(&self->first, 0, 1);
    return (struct fragment_release_option){true, work};
}

// fragment.rs:301-303
bool fragment_pending_is_empty(const struct fragment_pending *self) {
    return self->first.count == 0 && self->after == 0;
}

// fragment.rs:411-413
const struct constraint_space *fragment_storage_named(struct fragment_storage *self, struct space_name name) {
    const struct constraint_space *space = interner_constraint_space_get(&self->spaces, name.value);
    if (!space)
        UNREACHABLE("unknown space");
    return space;
}

// fragment.rs:415-423
struct constraint_space fragment_storage_space(struct fragment_storage *self, struct space_id id) {
    struct space_name_option name = space_id_name(id);
    if (!name.some)
        return space_id_unpack(id);
    return *fragment_storage_named(self, name.value);
}

// fragment.rs:426-434
bool fragment_storage_space_answers(struct fragment_storage *self, struct fragment_id id,
                                    const struct constraint_space *asked, const struct node_info *info) {
    struct fragment_u32_pair *layout =
        layout_pages_pages_fragment_u32_pair_get_mut(&self->fragments, fragment_id_slot(id));
    if (!layout)
        UNREACHABLE("unknown fragment");
    return space_id_answers(layout->first.key.first, asked, info, &self->spaces);
}

// fragment.rs:435-437
void fragment_storage_retain(struct fragment_storage *self, struct fragment_id id) {
    struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get_mut(&self->fragments, fragment_id_slot(id));
    if (!entry)
        UNREACHABLE("unknown fragment");
    entry->second += 1;
}

// fragment.rs:439-446
void fragment_storage_release(struct fragment_storage *self, struct fragment_id id) {
    struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get_mut(&self->fragments, fragment_id_slot(id));
    if (!entry)
        UNREACHABLE("unknown fragment");
    uint32_t *refs = &entry->second;
    if (*refs > 1)
        *refs -= 1;
    else
        fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                       .kind = FRAGMENT_RELEASE_FRAGMENT,
                                                       .fragment = id,
                                                   });
}

// fragment.rs:448-453
void fragment_storage_release_space(struct fragment_storage *self, struct space_id id) {
    struct space_name_option name = space_id_name(id);
    if (name.some)
        fragment_storage_release_name(self, name.value);
}

// fragment.rs:454-464
void fragment_storage_release_name(struct fragment_storage *self, struct space_name name) {
    const struct constraint_space *space = fragment_storage_named(self, name);
    struct exclusion_space_id_option exclusions = space->exclusions;
    struct break_token_id_option token = space->incoming_break;
    interner_constraint_space_release(&self->spaces, name.value);
    if (exclusions.some)
        fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                       .kind = FRAGMENT_RELEASE_EXCLUSIONS,
                                                       .exclusions = exclusions.value,
                                                   });
    if (token.some)
        fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                       .kind = FRAGMENT_RELEASE_BREAK,
                                                       .break_ = token.value,
                                                   });
}

// fragment.rs:466-471
void fragment_storage_retain_space(struct fragment_storage *self, struct space_id id) {
    struct space_name_option name = space_id_name(id);
    if (name.some)
        fragment_storage_retain_name(self, name.value);
}

// fragment.rs:472-476
void fragment_storage_retain_name(struct fragment_storage *self, struct space_name name) {
    const struct constraint_space *space = interner_constraint_space_retain(&self->spaces, name.value);
    struct exclusion_space_id_option exclusions = space->exclusions;
    struct break_token_id_option token = space->incoming_break;
    fragment_storage_retain_edges(self, exclusions, token);
}

// fragment.rs:477-481
struct space_name fragment_storage_name_space(struct fragment_storage *self, struct constraint_space space) {
    fragment_storage_retain_edges(self, space.exclusions, space.incoming_break);
    return (struct space_name){interner_constraint_space_intern(&self->spaces, space)};
}

// fragment.rs:483-491
struct space_id fragment_storage_pack_space(struct fragment_storage *self,
                                            const struct constraint_space *space, struct subtree_deps deps,
                                            struct subtree_hints hints) {
    struct space_id_option packed = space_id_of_normal_form(space, deps, hints);
    if (packed.some)
        return packed.value;
    return fragment_storage_normalize_and_pack(self, space, deps, hints);
}

// fragment.rs:494-501
// Out of line, as the copy of the space would be in the frame of every solver.
static struct space_id fragment_storage_normalize_and_pack(struct fragment_storage *self,
                                                           const struct constraint_space *space,
                                                           struct subtree_deps deps,
                                                           struct subtree_hints hints) {
    struct constraint_space normalized = constraint_space_normalize_for(space, deps, hints);
    return fragment_storage_pack_normalized(self, &normalized);
}

// fragment.rs:503-508
struct space_id fragment_storage_pack_normalized(struct fragment_storage *self,
                                                 const struct constraint_space *space) {
    struct space_id_option packed = space_id_of(space);
    if (packed.some)
        return packed.value;
    return space_id_named(fragment_storage_name_space(self, *space));
}

// fragment.rs:510-517
static void fragment_storage_retain_edges(struct fragment_storage *self,
                                          struct exclusion_space_id_option exclusions,
                                          struct break_token_id_option token) {
    if (exclusions.some)
        exclusion_space_interner_retain(&self->exclusions, exclusions.value);
    if (token.some)
        interner_u8_list_retain(&self->breaks, token.value.value);
}

// fragment.rs:520-536
// The name of the next fragment, `f`, with what it names besides its space retained.
static struct fragment_id fragment_storage_name_next(struct fragment_storage *self,
                                                     const struct fragment *f) {
    if (f->exclusions_out.some)
        exclusion_space_interner_retain(&self->exclusions, f->exclusions_out.value);
    if (f->lines.some)
        self->lines->retain(self->lines->self, f->lines.value.value);
    if (f->break_token.some)
        interner_u8_list_retain(&self->breaks, f->break_token.value.value);
    if (self->next == UINT32_MAX)
        UNREACHABLE("fragment arena exhausted");
    return (struct fragment_id){self->next++};
}

// fragment.rs:539-543
void fragment_storage_release_lines(struct fragment_storage *self, struct lines_id id) {
    struct fragment_steps *steps = self->lines->release(self->lines->self, id.value);
    if (steps)
        fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                       .kind = FRAGMENT_RELEASE_ITEMS,
                                                       .items = steps,
                                                   });
}

// fragment.rs:553-579 the take of the release: the last reference takes the fragment out of its slot
static struct
    space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option
    release_last_reference(void *context, struct fragment_u32_pair_option *slot) {
    struct fragment_id *inline_ids = context;
    struct
        space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option
            none = {};
    if (!slot->some)
        return none;
    struct fragment *f = &slot->value.first;
    uint32_t *refs = &slot->value.second;
    *refs -= 1;
    if (*refs != 0)
        return none;
    struct released_size_result released = {};
    struct placed_child_list_option inline_children = child_list_inline_slice(&f->children);
    if (inline_children.some) {
        struct placed_child_list children = inline_children.value;
        for (uint32_t i = 0; i < children.count && i < INLINE_LIST_CAP; i++)
            inline_ids[i] = children.at[i].fragment;
        released = (struct released_size_result){.ok = false, .error = children.count};
    } else {
        released = (struct released_size_result){.ok = true, .value = child_list_released(&f->children)};
    }
    bool named = f->exclusions_out.some || f->break_token.some || f->lines.some;
    struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option named_edges = {
        named,
        {f->exclusions_out, f->break_token, f->lines},
    };
    struct
        space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple
            held = {f->key.first, named_edges, released};
    *slot = (struct fragment_u32_pair_option){};
    return (
        struct
        space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option){
        true,
        held,
    };
}

// fragment.rs:550-603
// Releases a fragment and, with the last reference, what it holds. The last child of
// a short list is returned for the caller to release.
struct fragment_id_option fragment_storage_release_fragment(struct fragment_storage *self,
                                                            struct fragment_id id) {
    struct fragment_id inline_ids[INLINE_LIST_CAP] = {};
    struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option
        last =
            layout_pages_pages_fragment_u32_pair_vacate_space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple(
                &self->fragments, fragment_id_slot(id), release_last_reference, inline_ids);
    if (!last.some)
        return (struct fragment_id_option){};
    fragment_storage_release_space(self, last.value.first);
    struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option named =
        last.value.second;
    if (named.some) {
        if (named.value.first.some)
            fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                           .kind = FRAGMENT_RELEASE_EXCLUSIONS,
                                                           .exclusions = named.value.first.value,
                                                       });
        if (named.value.second.some)
            fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                           .kind = FRAGMENT_RELEASE_BREAK,
                                                           .break_ = named.value.second.value,
                                                       });
        if (named.value.third.some)
            fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                           .kind = FRAGMENT_RELEASE_LINES,
                                                           .lines = named.value.third.value,
                                                       });
    }
    struct released_size_result released = last.value.third;
    if (!released.ok) {
        size_t len = released.error;
        if (len == 0)
            return (struct fragment_id_option){};
        for (size_t i = 0; i + 1 < len; i++)
            fragment_storage_release(self, inline_ids[i]);
        return (struct fragment_id_option){true, inline_ids[len - 1]};
    }
    if (!released_is_empty(&released.value))
        fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                       .kind = FRAGMENT_RELEASE_CHILDREN,
                                                       .children = released.value,
                                                   });
    return (struct fragment_id_option){};
}

// fragment.rs:604-641
void fragment_storage_release_one(struct fragment_storage *self, struct fragment_release work) {
    switch (work.kind) {
    case FRAGMENT_RELEASE_ITEMS:
        UNREACHABLE("drained outside the arena borrow");
    case FRAGMENT_RELEASE_EXCLUSIONS:
        exclusion_space_interner_release(&self->exclusions, work.exclusions);
        break;
    case FRAGMENT_RELEASE_BREAK:
        interner_u8_list_release(&self->breaks, work.break_.value);
        break;
    case FRAGMENT_RELEASE_LINES:
        fragment_storage_release_lines(self, work.lines);
        break;
    case FRAGMENT_RELEASE_DIRECTORY: {
        struct child_list_chunk_shared_list directory = work.directory;
        POP(&directory);
        if (directory.count)
            fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                           .kind = FRAGMENT_RELEASE_DIRECTORY,
                                                           .directory = directory,
                                                       });
        break;
    }
    case FRAGMENT_RELEASE_FRAGMENT: {
        struct fragment_id_option child = fragment_storage_release_fragment(self, work.fragment);
        if (child.some)
            fragment_storage_release(self, child.value);
        break;
    }
    case FRAGMENT_RELEASE_CHILDREN: {
        struct released children = work.children;
        struct child_list_chunk *chunk = released_take_last_chunk(&children);
        if (chunk) {
            if (child_list_chunk_release(chunk))
                fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                               .kind = FRAGMENT_RELEASE_CHUNK,
                                                               .chunk = {chunk, 0},
                                                           });
            if (!released_is_empty(&children)) {
                fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                               .kind = FRAGMENT_RELEASE_CHILDREN,
                                                               .children = children,
                                                           });
            } else {
                struct child_list_chunk_shared_list_option directory = released_take_directory(children);
                if (directory.some && directory.value.count)
                    fragment_pending_push_back(&self->pending, (struct fragment_release){
                                                                   .kind = FRAGMENT_RELEASE_DIRECTORY,
                                                                   .directory = directory.value,
                                                               });
            }
        }
        break;
    }
    case FRAGMENT_RELEASE_CHUNK:
        UNREACHABLE("drained with its children");
    }
}

// fragment.rs:651-659
struct fragment_arena fragment_arena_default(void) {
    struct fragment_storage store = fragment_storage_default();
    store.fragments = layout_pages_pages_fragment_u32_pair_dense();
    return (struct fragment_arena){BOX(store)};
}

// fragment.rs:671 the fragment with its first reference
static struct fragment_u32_pair fragment_with_one_ref(void *context) {
    return (struct fragment_u32_pair){*(struct fragment *)context, 1};
}

// fragment.rs:662-673
struct fragment_id fragment_arena_insert(const struct fragment_arena *self, struct fragment f) {
    child_list_take_into(&f.children, self);
    struct fragment_storage *s = self->store;
    if (f.scroll) {
        struct writing writing = fragment_storage_space(s, f.key.first).writing;
        fragment_clamp_baselines(&f, writing);
    }
    fragment_storage_retain_space(s, f.key.first);
    struct fragment_id id = fragment_storage_name_next(s, &f);
    layout_pages_pages_fragment_u32_pair_insert_fresh_with(&s->fragments, fragment_id_slot(id),
                                                           fragment_with_one_ref, &f);
    return id;
}

// fragment.rs:677-695
struct fragment_id fragment_arena_insert_in_space(const struct fragment_arena *self,
                                                  const struct constraint_space *space,
                                                  struct subtree_deps deps, struct subtree_hints hints,
                                                  struct epoch epoch, struct fragment f) {
    child_list_take_into(&f.children, self);
    if (f.scroll)
        fragment_clamp_baselines(&f, space->writing);
    struct fragment_storage *s = self->store;
    struct space_id space_id = fragment_storage_pack_space(s, space, deps, hints);
    f.key = (struct space_id_epoch_pair){space_id, epoch};
    struct fragment_id id = fragment_storage_name_next(s, &f);
    layout_pages_pages_fragment_u32_pair_insert_fresh_with(&s->fragments, fragment_id_slot(id),
                                                           fragment_with_one_ref, &f);
    return id;
}
