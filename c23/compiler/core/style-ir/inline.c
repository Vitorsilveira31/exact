// engine/core/src/style_ir/inline.rs
#include "../core.h"

enum : uint8_t { FLAG_HOVER = 1 };
enum : uint8_t { FLAG_FOCUS = 2 };
enum : uint8_t { FLAG_LAST = 4 };

// The position of a key in a list sorted by key: `found` when the key is there, and `at` where it is
// or where it would go. Keys are unique, so this is Rust's `binary_search_by_key` answer.
struct inline_search {
    bool found;
    uint32_t at;
};

static struct inline_search inline_search_key(struct u16_style_operand_pair_list slice, uint16_t key) {
    uint32_t low = 0, high = slice.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (slice.at[middle].first < key)
            low = middle + 1;
        else
            high = middle;
    }
    return (struct inline_search){low < slice.count && slice.at[low].first == key, low};
}

static struct u16_option flag_option(bool set) {
    return set ? (struct u16_option){true, 1} : (struct u16_option){};
}

// inline.rs:18-23
// The Rust reserves the vector first (`try_reserve_exact`); an allocation here is never refused.
bool inline_copy_slice_u16_style_operand_pair(struct u16_style_operand_pair_list slice,
                                              struct u16_style_operand_pair_list *out,
                                              struct core_fault *error) {
    (void)error;
    *out = COPY(slice);
    return true;
}

// inline.rs:18-23
bool inline_copy_slice_u16_u16_pair(struct u16_u16_pair_list slice, struct u16_u16_pair_list *out,
                                    struct core_fault *error) {
    (void)error;
    *out = COPY(slice);
    return true;
}

// inline.rs:18-23
bool inline_copy_slice_u16_value_style_value_option_pair(struct u16_value_style_value_option_pair_list slice,
                                                         struct u16_value_style_value_option_pair_list *out,
                                                         struct core_fault *error) {
    (void)error;
    *out = COPY(slice);
    return true;
}

// inline.rs:26-35
bool selector_state_try_copy(const struct selector_state *self, struct selector_state *out,
                             struct core_fault *error) {
    struct u16_u16_pair_list_x1 *attrs = nullptr;
    if (self->attrs) {
        struct u16_u16_pair_list copy = {};
        TRY(inline_copy_slice_u16_u16_pair(self->attrs->at[0], &copy, error));
        TRY(slot_try_box_u16_u16_pair_list(copy, &attrs, error));
    }
    *out = (struct selector_state){self->flags, attrs};
    return true;
}

// inline.rs:37-47
struct u16_option selector_state_get(const struct selector_state *self, struct core_style_ir_input input) {
    switch (input.kind) {
    case CORE_STYLE_IR_INPUT_HOVER:
        return flag_option(self->flags & FLAG_HOVER);
    case CORE_STYLE_IR_INPUT_FOCUS:
        return flag_option(self->flags & FLAG_FOCUS);
    case CORE_STYLE_IR_INPUT_LAST:
        return flag_option(self->flags & FLAG_LAST);
    case CORE_STYLE_IR_INPUT_ATTRIBUTE:
        if (self->attrs) {
            EACH (pair, self->attrs->at[0])
                if (pair->first == input.attribute)
                    return (struct u16_option){true, pair->second};
        }
        return (struct u16_option){};
    }
}

// The value a selector reads, where `prior` says what one input read before it changed.
static struct u16_option selector_state_read(const struct selector_state *self,
                                             struct core_style_ir_input input,
                                             struct core_style_ir_input_u16_option_pair_option prior) {
    if (prior.some && core_style_ir_input_equal(input, prior.value.first))
        return prior.value.second;
    return selector_state_get(self, input);
}

// inline.rs:54-56
bool selector_state_matches(const struct selector_state *self, struct selector s) {
    return selector_state_matches_with(self, s, (struct core_style_ir_input_u16_option_pair_option){});
}

// inline.rs:58-68
bool selector_state_matches_with(const struct selector_state *self, struct selector s,
                                 struct core_style_ir_input_u16_option_pair_option prior) {
    if (s.hover
        && !selector_state_read(self, (struct core_style_ir_input){.kind = CORE_STYLE_IR_INPUT_HOVER}, prior)
                .some)
        return false;
    if (s.focus
        && !selector_state_read(self, (struct core_style_ir_input){.kind = CORE_STYLE_IR_INPUT_FOCUS}, prior)
                .some)
        return false;
    if (s.last_child
        && !selector_state_read(self, (struct core_style_ir_input){.kind = CORE_STYLE_IR_INPUT_LAST}, prior)
                .some)
        return false;
    if (!s.attribute.some)
        return true;
    struct core_style_ir_input attribute = {.kind = CORE_STYLE_IR_INPUT_ATTRIBUTE,
                                            .attribute = s.attribute.value.first};
    struct u16_option read = selector_state_read(self, attribute, prior);
    return read.some && read.value == s.attribute.value.second;
}

// Sets an attribute's value in the selector state: `changed` says whether the state changed.
static bool selector_state_set_attribute(struct selector_state *self, uint16_t key, struct u16_option value,
                                         bool *changed, struct core_fault *error) {
    if (self->attrs) {
        struct u16_u16_pair_list *attrs = &self->attrs->at[0];
        for (uint32_t i = 0; i < attrs->count; i++) {
            if (attrs->at[i].first != key)
                continue;
            if (value.some && value.value == attrs->at[i].second) {
                *changed = false;
                return true;
            }
            if (value.some) {
                attrs->at[i].second = value.value;
            } else {
                attrs->at[i] = attrs->at[--attrs->count];
                if (!attrs->count)
                    self->attrs = nullptr;
            }
            *changed = true;
            return true;
        }
        if (value.some) {
            PUSH(attrs, {key, value.value});
            *changed = true;
            return true;
        }
        *changed = false;
        return true;
    }
    if (!value.some) {
        *changed = false;
        return true;
    }
    struct u16_u16_pair_list list = {};
    PUSH(&list, {key, value.value});
    TRY(slot_try_box_u16_u16_pair_list(list, &self->attrs, error));
    *changed = true;
    return true;
}

// inline.rs:70-117
bool selector_state_set(struct selector_state *self, struct core_style_ir_input input,
                        struct u16_option value, bool *out, struct core_fault *error) {
    uint8_t bit = 0;
    switch (input.kind) {
    case CORE_STYLE_IR_INPUT_HOVER:
        bit = FLAG_HOVER;
        break;
    case CORE_STYLE_IR_INPUT_FOCUS:
        bit = FLAG_FOCUS;
        break;
    case CORE_STYLE_IR_INPUT_LAST:
        bit = FLAG_LAST;
        break;
    case CORE_STYLE_IR_INPUT_ATTRIBUTE:
        return selector_state_set_attribute(self, input.attribute, value, out, error);
    }
    bool was = (self->flags & bit) != 0;
    bool now = value.some;
    if (now)
        self->flags |= bit;
    else
        self->flags &= (uint8_t)~bit;
    *out = was != now;
    return true;
}

// inline.rs:132-137
bool inline_style_equal(const struct inline_style *self, const struct inline_style *other) {
    if (self->kind == INLINE_STYLE_SHARED && other->kind == INLINE_STYLE_SHARED
        && self->shared.at == other->shared.at)
        return true;
    return u16_style_operand_pair_list_equal(inline_style_as_slice(self), inline_style_as_slice(other));
}

// inline.rs:143-149
struct u16_style_operand_pair_list inline_style_as_slice(const struct inline_style *self) {
    if (self->kind == INLINE_STYLE_EMPTY)
        return (struct u16_style_operand_pair_list){};
    return self->kind == INLINE_STYLE_OWNED ? self->owned : self->shared;
}

// inline.rs:152-154
bool inline_style_is_empty(const struct inline_style *self) {
    return self->kind == INLINE_STYLE_EMPTY;
}

// inline.rs:156-162
bool inline_style_try_copy(const struct inline_style *self, struct inline_style *out,
                           struct core_fault *error) {
    if (self->kind == INLINE_STYLE_OWNED) {
        struct u16_style_operand_pair_list copy = {};
        TRY(inline_copy_slice_u16_style_operand_pair(self->owned, &copy, error));
        *out = (struct inline_style){.kind = INLINE_STYLE_OWNED, .owned = copy};
        return true;
    }
    if (self->kind == INLINE_STYLE_SHARED)
        mark_shared(self->shared.at);
    *out = *self;
    return true;
}

// inline.rs:164-170
struct style_operand_option inline_style_get(const struct inline_style *self, struct style_prop_id p) {
    struct u16_style_operand_pair_list slice = inline_style_as_slice(self);
    struct inline_search found = inline_search_key(slice, p.value);
    if (!found.found)
        return (struct style_operand_option){};
    return (struct style_operand_option){true, slice.at[found.at].second};
}

// inline.rs:172-237
bool inline_style_set(struct inline_style *self, struct style_prop_id p, struct style_operand_option value,
                      uint8_t initial, bool *out, struct core_fault *error) {
    (void)initial;
    if (value.some) {
        TRY(style_prop_id_validate_operand(p, value.value, error));
    } else if (!style_prop_id_available(p)) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    struct u16_style_operand_pair_list slice = inline_style_as_slice(self);
    struct inline_search found = inline_search_key(slice, p.value);
    if (found.found && value.some) {
        if (style_operand_equal(&slice.at[found.at].second, &value.value)) {
            *out = false;
            return true;
        }
        switch (self->kind) {
        case INLINE_STYLE_OWNED:
            self->owned.at[found.at].second = value.value;
            break;
        case INLINE_STYLE_SHARED: {
            struct u16_style_operand_pair_list next = {};
            TRY(inline_copy_slice_u16_style_operand_pair(self->shared, &next, error));
            next.at[found.at].second = value.value;
            *self = (struct inline_style){.kind = INLINE_STYLE_OWNED, .owned = next};
            break;
        }
        case INLINE_STYLE_EMPTY:
            UNREACHABLE("entered unreachable code");
        }
        *out = true;
        return true;
    }
    if (found.found) {
        if (slice.count == 1) {
            *self = (struct inline_style){};
        } else if (self->kind == INLINE_STYLE_OWNED) {
            REMOVE(&self->owned, found.at, 1);
        } else {
            struct u16_style_operand_pair_list next = {};
            EXTEND(&next, SUBLIST(slice, 0, found.at));
            EXTEND(&next, SUBLIST(slice, found.at + 1, slice.count));
            *self = (struct inline_style){.kind = INLINE_STYLE_OWNED, .owned = next};
        }
        *out = true;
        return true;
    }
    if (!value.some) {
        *out = false;
        return true;
    }
    if (self->kind == INLINE_STYLE_OWNED) {
        INSERT(&self->owned, found.at, {p.value, value.value});
    } else {
        struct u16_style_operand_pair_list next = {};
        EXTEND(&next, SUBLIST(slice, 0, found.at));
        PUSH(&next, {p.value, value.value});
        EXTEND(&next, SUBLIST(slice, found.at, slice.count));
        *self = (struct inline_style){.kind = INLINE_STYLE_OWNED, .owned = next};
    }
    *out = true;
    return true;
}

// inline.rs:240-253
void inline_style_share_with(struct inline_style *self, struct inline_style *peer) {
    if (inline_style_is_empty(self) || !inline_style_equal(self, peer))
        return;
    if (peer->kind == INLINE_STYLE_SHARED) {
        if (!(self->kind == INLINE_STYLE_SHARED && self->shared.at == peer->shared.at)) {
            mark_shared(peer->shared.at);
            *self = (struct inline_style){.kind = INLINE_STYLE_SHARED, .shared = peer->shared};
        }
        return;
    }
    // Rc::from copies the slice into memory that both rows own.
    struct u16_style_operand_pair_list rc = COPY(peer->owned);
    mark_shared(rc.at);
    *peer = (struct inline_style){.kind = INLINE_STYLE_SHARED, .shared = rc};
    *self = (struct inline_style){.kind = INLINE_STYLE_SHARED, .shared = rc};
}
