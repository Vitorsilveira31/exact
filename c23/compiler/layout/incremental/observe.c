// layout/api/src/incremental/observe.rs
#include "../layout.h"

enum : uint8_t { MIXED = 1 };
enum : uint8_t { GAPS = 2 };
enum : uint8_t { NAMELESS = 4 };
enum : uint8_t { WIDTHS = 8 };
enum : uint8_t { OWN = 128 };
static const struct fragment_id NO_FRAGMENT = {.value = UINT32_MAX};
static const struct observe_asked OBSERVE_ASKED_OWN = {.value = {.value = UINT32_MAX}};

static struct observed_questions observed_questions_from_vec(struct observed_entry_list list);
static struct min_max_sizes_option observed_node_held_at(const struct observed_node *self, enum solver solver,
                                                         struct intrinsic_input key);

// observe.rs:60-62
bool observe_held_below(enum observe_held self) {
    return self == OBSERVE_HELD_BELOW || self == OBSERVE_HELD_FORGOTTEN;
}

// observe.rs:84-90
struct observe_asked observe_asked_new(const struct fragment_arena *arena, struct space_id space,
                                       struct fragment_id answer) {
    if (space_id_equal(fragment_arena_get(arena, answer)->key.first, space))
        return OBSERVE_ASKED_OWN;
    return (struct observe_asked){fragment_arena_name_space(arena, space)};
}

// observe.rs:92-94
struct space_name_option observe_asked_name(struct observe_asked self) {
    if (self.value.value == OBSERVE_ASKED_OWN.value.value)
        return (struct space_name_option){};
    return (struct space_name_option){true, self.value};
}

// observe.rs:96-101
struct space_id observe_asked_space(struct observe_asked self, const struct fragment_arena *arena,
                                    struct fragment_id answer) {
    struct space_name_option name = observe_asked_name(self);
    if (!name.some)
        return fragment_arena_get(arena, answer)->key.first;
    return fragment_arena_named_space(arena, name.value);
}

// observe.rs:117-119
bool observe_within(struct min_max_sizes now, struct min_max_sizes limits) {
    return layout_unit_compare(now.min_content, limits.min_content) <= 0
           && layout_unit_compare(now.max_content, limits.max_content) >= 0;
}

// observe.rs:139-144
struct intrinsic_answer intrinsic_answer_new(enum solver solver, struct intrinsic_input input,
                                             struct min_max_sizes sizes) {
    return (struct intrinsic_answer){compact_intrinsic_key_pack(solver, input), sizes};
}

// observe.rs:146-148
struct intrinsic_input intrinsic_answer_input(const struct intrinsic_answer *self) {
    return compact_intrinsic_key_unpack_input(&self->input);
}

// observe.rs:150-153
bool intrinsic_answer_agrees(const struct intrinsic_answer *self, struct min_max_sizes now) {
    return layout_unit_equal(now.max_content, self->sizes.max_content)
           && (intrinsic_answer_input(self).max_content_only
               || layout_unit_equal(now.min_content, self->sizes.min_content));
}

// observe.rs:155-157
bool intrinsic_answer_allows(const struct intrinsic_answer *self, struct min_max_sizes now) {
    return observe_within(now, self->sizes);
}

// observe.rs:165-171
enum solver observed_entry_solver(const struct observed_entry *self) {
    switch (self->kind) {
    case OBSERVED_ENTRY_BOX:
        return self->box.second;
    case OBSERVED_ENTRY_INTRINSIC:
        return self->intrinsic.first;
    default:
        return self->allows.first;
    }
}

// observe.rs:172-179
void observed_entry_retain(const struct observed_entry *self, const struct fragment_arena *arena) {
    if (self->kind != OBSERVED_ENTRY_BOX)
        return;
    struct space_name_option name = observe_asked_name(self->box.third);
    if (name.some)
        fragment_arena_retain_name(arena, name.value);
    fragment_arena_retain(arena, self->box.fourth);
}

// observe.rs:180-187
void observed_entry_release(const struct observed_entry *self, const struct fragment_arena *arena) {
    if (self->kind != OBSERVED_ENTRY_BOX)
        return;
    struct space_name_option name = observe_asked_name(self->box.third);
    if (name.some)
        fragment_arena_release_name(arena, name.value);
    fragment_arena_release(arena, self->box.fourth);
}

// observe.rs:246-251
struct constraint_space_option observed_entry_space(const struct observed_entry *self,
                                                    const struct fragment_arena *arena) {
    if (self->kind != OBSERVED_ENTRY_BOX)
        return (struct constraint_space_option){};
    struct space_id id = observe_asked_space(self->box.third, arena, self->box.fourth);
    return (struct constraint_space_option){true, fragment_arena_space(arena, id)};
}

// observe.rs:255-260
struct fragment_id_option observed_entry_layout(const struct observed_entry *self) {
    if (self->kind != OBSERVED_ENTRY_BOX)
        return (struct fragment_id_option){};
    if (self->box.first == CACHE_KIND_LAYOUT || self->box.first == CACHE_KIND_MEASURED_BY_LAYOUT)
        return (struct fragment_id_option){true, self->box.fourth};
    return (struct fragment_id_option){};
}

// observe.rs:277-288
static struct observed_questions observed_questions_from_vec(struct observed_entry_list list) {
    switch (list.count) {
    case 0:
        return (struct observed_questions){.kind = OBSERVED_QUESTIONS_EMPTY};
    case 1:
        return (struct observed_questions){.kind = OBSERVED_QUESTIONS_ONE, .one = *POP(&list)};
    case 2: {
        struct observed_entry b = *POP(&list);
        struct observed_entry a = *POP(&list);
        return (struct observed_questions){.kind = OBSERVED_QUESTIONS_TWO, .two = {.at = {a, b}}};
    }
    default:
        return (struct observed_questions){.kind = OBSERVED_QUESTIONS_MANY, .many = list};
    }
}

// observe.rs:290-297
struct observed_entry_list observed_questions_as_slice(const struct observed_questions *self) {
    switch (self->kind) {
    case OBSERVED_QUESTIONS_ONE:
        return (struct observed_entry_list){(struct observed_entry *)&self->one, 1, 0};
    case OBSERVED_QUESTIONS_TWO:
        return (struct observed_entry_list){(struct observed_entry *)self->two.at, 2, 0};
    case OBSERVED_QUESTIONS_MANY:
        return self->many;
    default:
        return (struct observed_entry_list){};
    }
}

// observe.rs:299-301
size_t observed_questions_len(const struct observed_questions *self) {
    return observed_questions_as_slice(self).count;
}

// observe.rs:303-305
bool observed_questions_is_empty(const struct observed_questions *self) {
    return self->kind == OBSERVED_QUESTIONS_EMPTY;
}

// observe.rs:307-309
struct observed_entry_list observed_questions_iter(const struct observed_questions *self) {
    return observed_questions_as_slice(self);
}

// observe.rs:311-319
bool observed_questions_widths_without_height(const struct observed_questions *self) {
    bool found = false;
    EACH (q, observed_questions_iter(self)) {
        if (q->kind == OBSERVED_ENTRY_BOX)
            continue;
        found = true;
        struct intrinsic_answer *held =
            q->kind == OBSERVED_ENTRY_INTRINSIC ? q->intrinsic.second : q->allows.second;
        if (intrinsic_answer_input(held).definite_block.some)
            return false;
    }
    return found;
}

// observe.rs:320-327
struct observed_entry observed_questions_replace_at(struct observed_questions *self, size_t index,
                                                    struct observed_entry entry) {
    switch (self->kind) {
    case OBSERVED_QUESTIONS_ONE:
        return REPLACE(&self->one, entry);
    case OBSERVED_QUESTIONS_TWO:
        return REPLACE(&self->two.at[index], entry);
    case OBSERVED_QUESTIONS_MANY:
        return REPLACE(&self->many.at[index], entry);
    default:
        UNREACHABLE("replace_at on empty questions");
    }
}

// observe.rs:328-347
void observed_questions_push(struct observed_questions *self, struct observed_entry entry) {
    struct observed_questions old = TAKE(self);
    switch (old.kind) {
    case OBSERVED_QUESTIONS_EMPTY:
        *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_ONE, .one = entry};
        break;
    case OBSERVED_QUESTIONS_ONE:
        *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_TWO, .two = {.at = {old.one, entry}}};
        break;
    case OBSERVED_QUESTIONS_TWO: {
        struct observed_entry_list list = {};
        PUSH(&list, old.two.at[0]);
        PUSH(&list, old.two.at[1]);
        PUSH(&list, entry);
        *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_MANY, .many = list};
        break;
    }
    case OBSERVED_QUESTIONS_MANY:
        PUSH(&old.many, entry);
        *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_MANY, .many = old.many};
        break;
    }
}

// observe.rs:348-357
void observed_questions_move_to(struct observed_questions *self, size_t from, size_t to) {
    switch (self->kind) {
    case OBSERVED_QUESTIONS_TWO:
        if (from != to)
            SWAP(&self->two.at[from], &self->two.at[to]);
        break;
    case OBSERVED_QUESTIONS_MANY: {
        struct observed_entry item = self->many.at[from];
        REMOVE(&self->many, from, 1);
        INSERT(&self->many, to, item);
        break;
    }
    default:
        break;
    }
}

// observe.rs:358-386
void observed_questions_drain_from(struct observed_questions *self, size_t start,
                                   const struct fragment_arena *arena) {
    struct observed_questions old = TAKE(self);
    switch (old.kind) {
    case OBSERVED_QUESTIONS_EMPTY:
        break;
    case OBSERVED_QUESTIONS_ONE:
        if (start == 0)
            observed_entry_release(&old.one, arena);
        else
            *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_ONE, .one = old.one};
        break;
    case OBSERVED_QUESTIONS_TWO: {
        struct observed_entry *a = &old.two.at[0], *b = &old.two.at[1];
        switch (start) {
        case 0:
            observed_entry_release(a, arena);
            observed_entry_release(b, arena);
            break;
        case 1:
            observed_entry_release(b, arena);
            *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_ONE, .one = *a};
            break;
        default:
            *self = (struct observed_questions){.kind = OBSERVED_QUESTIONS_TWO, .two = old.two};
            break;
        }
        break;
    }
    case OBSERVED_QUESTIONS_MANY: {
        struct observed_entry_list list = old.many;
        for (size_t i = start; i < list.count; i++)
            observed_entry_release(&list.at[i], arena);
        list.count = (uint32_t)start;
        *self = observed_questions_from_vec(list);
        break;
    }
    }
}

// observe.rs:410-423
struct observed_node observed_node_default(void) {
    return (struct observed_node){
        .parent_raw = NO_NODE,
        .parent_epoch = {},
        .parent_run = 0,
        .run_serial = 0,
        .questions = {.kind = OBSERVED_QUESTIONS_EMPTY},
        .accepted_raw = NO_FRAGMENT,
        .standing = 0,
        .missed = MISSED_NOTHING,
        .held = OBSERVE_HELD_NOTHING,
        .flags = 0,
    };
}

// observe.rs:440-442
bool observed_node_mixed(const struct observed_node *self) {
    return (self->flags & (MIXED | NAMELESS)) != 0;
}

// observe.rs:445-450
void observed_node_set_run(struct observed_node *self, uint64_t serial, bool known) {
    if (serial != self->run_serial) {
        self->run_serial = serial;
        self->flags = (uint8_t)((self->flags & ~(NAMELESS | OBSERVE_LEFT)) | (known ? 0 : NAMELESS));
    }
}

// observe.rs:455-457
bool observed_node_left(const struct observed_node *self) {
    return (self->flags & OBSERVE_LEFT) != 0;
}

// observe.rs:458-460
void observed_node_set_left(struct observed_node *self) {
    self->flags |= OBSERVE_LEFT;
}

// observe.rs:462-464
void observed_node_set_mixed(struct observed_node *self, bool mixed) {
    self->flags = (uint8_t)((self->flags & ~MIXED) | (mixed ? MIXED : 0));
}

// observe.rs:467-469
bool observed_node_gaps(const struct observed_node *self) {
    return (self->flags & GAPS) != 0;
}

// observe.rs:471-473
void observed_node_set_gaps(struct observed_node *self) {
    self->flags |= GAPS;
}

// observe.rs:478-480
bool observed_node_unrecorded_widths(const struct observed_node *self) {
    return (self->flags & (WIDTHS | OWN)) != 0;
}

// observe.rs:482-484
bool observed_node_own_widths(const struct observed_node *self) {
    return (self->flags & OWN) != 0;
}

// observe.rs:485-487
void observed_node_set_own_widths(struct observed_node *self, bool own) {
    self->flags = (uint8_t)((self->flags & ~OWN) | (own ? OWN : 0));
}

// observe.rs:489-491
void observed_node_set_unrecorded_widths(struct observed_node *self) {
    self->flags |= WIDTHS;
}

// The recorded answer to `solver` and `key` among the intrinsic answers of the node.
static struct min_max_sizes_option observed_node_held_at(const struct observed_node *self, enum solver solver,
                                                         struct intrinsic_input key) {
    EACH (entry, observed_questions_iter(&self->questions)) {
        if (entry->kind == OBSERVED_ENTRY_INTRINSIC
            && compact_intrinsic_key_matches(&entry->intrinsic.second->input, solver, key))
            return (struct min_max_sizes_option){true, entry->intrinsic.second->sizes};
    }
    return (struct min_max_sizes_option){};
}

// observe.rs:494-516
struct min_max_sizes_option observed_node_held_widths(const struct observed_node *self, enum solver solver,
                                                      struct intrinsic_input *key) {
    struct min_max_sizes_option held = observed_node_held_at(self, solver, *key);
    if (held.some)
        return held;
    struct intrinsic_input both = *key;
    both.max_content_only = false;
    struct min_max_sizes_option sizes = observed_node_held_at(self, solver, both);
    if (!key->max_content_only || !sizes.some)
        return (struct min_max_sizes_option){};
    *key = both;
    return sizes;
}

// observe.rs:518-520
struct node_key_option observed_node_parent(const struct observed_node *self) {
    if (node_key_equal(self->parent_raw, NO_NODE))
        return (struct node_key_option){};
    return (struct node_key_option){true, self->parent_raw};
}

// observe.rs:522-524
void observed_node_set_parent(struct observed_node *self, struct node_key_option parent) {
    self->parent_raw = parent.some ? parent.value : NO_NODE;
}

// observe.rs:526-528
struct fragment_id_option observed_node_accepted(const struct observed_node *self) {
    if (self->accepted_raw.value == NO_FRAGMENT.value)
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, self->accepted_raw};
}

// observe.rs:530-534
struct fragment_id_option observed_node_replace_accepted(struct observed_node *self,
                                                         struct fragment_id_option next) {
    struct fragment_id_option old = observed_node_accepted(self);
    self->accepted_raw = next.some ? next.value : NO_FRAGMENT;
    return old;
}

// observe.rs:535-542
void observed_node_set_accepted(struct observed_node *self, const struct fragment_arena *arena,
                                struct fragment_id frag) {
    struct fragment_id_option accepted = observed_node_accepted(self);
    if (accepted.some && fragment_id_equal(accepted.value, frag))
        return;
    fragment_arena_retain(arena, frag);
    struct fragment_id_option old =
        observed_node_replace_accepted(self, (struct fragment_id_option){true, frag});
    if (old.some)
        fragment_arena_release(arena, old.value);
}
