// motion/src/gesture/arena/mod.rs
#include "../motion.h"

static struct spec_state spec_state_for_spec(const struct gesture_spec *spec);

// Orders keys as the derived `Ord` of `ContactKey` does: by pointer, then by generation.
static int contact_key_order(const void *a, const void *b) {
    return contact_key_compare(*(const struct contact_key *)a, *(const struct contact_key *)b);
}

// mod.rs:34-41
size_t contact_set_len(const struct contact_set *self) {
    switch (self->kind) {
    case CONTACT_SET_EMPTY:
        return 0;
    case CONTACT_SET_ONE:
        return 1;
    case CONTACT_SET_TWO:
        return 2;
    case CONTACT_SET_MANY:
        return self->many.count;
    }
    UNREACHABLE("contact set kind");
}

// mod.rs:43-50
struct contact_key_list contact_set_as_slice(const struct contact_set *self) {
    switch (self->kind) {
    case CONTACT_SET_EMPTY:
        return (struct contact_key_list){};
    case CONTACT_SET_ONE:
        return (struct contact_key_list){(struct contact_key *)&self->one, 1, 0};
    case CONTACT_SET_TWO:
        return (struct contact_key_list){(struct contact_key *)self->two.at, 2, 0};
    case CONTACT_SET_MANY:
        return self->many;
    }
    UNREACHABLE("contact set kind");
}

// mod.rs:52-54
struct contact_key_list contact_set_iter(const struct contact_set *self) {
    return contact_set_as_slice(self);
}

// mod.rs:56-63
bool contact_set_contains(const struct contact_set *self, struct contact_key key) {
    switch (self->kind) {
    case CONTACT_SET_EMPTY:
        return false;
    case CONTACT_SET_ONE:
        return contact_key_equal(self->one, key);
    case CONTACT_SET_TWO:
        return contact_key_equal(self->two.at[0], key) || contact_key_equal(self->two.at[1], key);
    case CONTACT_SET_MANY:
        return sorted_find(self->many.at, self->many.count, sizeof *self->many.at, &key, contact_key_order)
               != NONE;
    }
    UNREACHABLE("contact set kind");
}

// mod.rs:77-111
bool contact_set_insert(struct contact_set *self, struct contact_key key) {
    switch (self->kind) {
    case CONTACT_SET_EMPTY:
        *self = (struct contact_set){.kind = CONTACT_SET_ONE, .one = key};
        return true;
    case CONTACT_SET_ONE: {
        struct contact_key a = self->one;
        if (contact_key_equal(a, key))
            return false;
        struct contact_key_x2 pair = contact_key_compare(a, key) < 0 ? (struct contact_key_x2){{a, key}}
                                                                     : (struct contact_key_x2){{key, a}};
        *self = (struct contact_set){.kind = CONTACT_SET_TWO, .two = pair};
        return true;
    }
    case CONTACT_SET_TWO: {
        struct contact_key a = self->two.at[0], b = self->two.at[1];
        if (contact_key_equal(a, key) || contact_key_equal(b, key))
            return false;
        struct contact_key_list v = LIST_OF(struct contact_key_list, a, b);
        bool added;
        sorted_add((void **)&v.at, &v.count, &v.room, sizeof *v.at, &key, sizeof key, contact_key_order,
                   &added);
        *self = (struct contact_set){.kind = CONTACT_SET_MANY, .many = v};
        return true;
    }
    case CONTACT_SET_MANY: {
        bool added;
        sorted_add((void **)&self->many.at, &self->many.count, &self->many.room, sizeof *self->many.at, &key,
                   sizeof key, contact_key_order, &added);
        return added;
    }
    }
    UNREACHABLE("contact set kind");
}

// mod.rs:173-175
bool rec_state_is_active(enum rec_state self) {
    return self == REC_STATE_BEGAN || self == REC_STATE_CHANGED;
}

// mod.rs:176-178
bool rec_state_is_terminal(enum rec_state self) {
    return self == REC_STATE_ENDED || self == REC_STATE_CANCELLED || self == REC_STATE_FAILED;
}

// mod.rs:225-267
static struct spec_state spec_state_for_spec(const struct gesture_spec *spec) {
    switch (spec->kind) {
    case GESTURE_SPEC_TAP:
        return (struct spec_state){.kind = SPEC_STATE_TAP};
    case GESTURE_SPEC_LONG_PRESS:
        return (struct spec_state){.kind = SPEC_STATE_LONG_PRESS};
    case GESTURE_SPEC_PAN:
        return (struct spec_state){.kind = SPEC_STATE_PAN, .pan = {.tracker = velocity_tracker_new()}};
    case GESTURE_SPEC_PINCH:
        return (struct spec_state){.kind = SPEC_STATE_PINCH,
                                   .pinch = {.scale = 1.0, .tracker = velocity_tracker_new()}};
    case GESTURE_SPEC_ROTATE:
        return (struct spec_state){.kind = SPEC_STATE_ROTATE, .rotate = {.tracker = velocity_tracker_new()}};
    }
    UNREACHABLE("spec kind");
}

// mod.rs:337-403
struct gesture_payload recognizer_current_payload(const struct recognizer *self, double now_s) {
    const struct spec_state *s = &self->spec_state;
    switch (s->kind) {
    case SPEC_STATE_TAP: {
        if (s->tap.pending_payload.some)
            return s->tap.pending_payload.value;
        struct f64_x2 at = s->tap.last_up_pos.some ? s->tap.last_up_pos.value
                           : s->tap.down_pos.some  ? s->tap.down_pos.value
                                                   : (struct f64_x2){};
        uint8_t taps = s->tap.taps_completed > 1 ? s->tap.taps_completed : 1;
        return (struct gesture_payload){.kind = GESTURE_PAYLOAD_TAP,
                                        .tap = {.x = at.at[0], .y = at.at[1], .taps = taps}};
    }
    case SPEC_STATE_LONG_PRESS: {
        double start = s->long_press.down_time_s.some ? s->long_press.down_time_s.value : now_s;
        return (struct gesture_payload){.kind = GESTURE_PAYLOAD_LONG_PRESS,
                                        .long_press = {.x = s->long_press.cur_pos.at[0],
                                                       .y = s->long_press.cur_pos.at[1],
                                                       .duration_s = fmax(now_s - start, 0.0)}};
    }
    case SPEC_STATE_PAN: {
        struct f64_x2 cur = s->pan.cur_centroid, anchor = s->pan.anchor_centroid, acc = s->pan.accumulated;
        size_t count = contact_set_len(&self->bound);
        return (struct gesture_payload){
            .kind = GESTURE_PAYLOAD_PAN,
            .pan = {.x = cur.at[0],
                    .y = cur.at[1],
                    .translation = {.at = {acc.at[0] + (cur.at[0] - anchor.at[0]),
                                           acc.at[1] + (cur.at[1] - anchor.at[1])}},
                    .velocity = s->pan.last_velocity,
                    .pointers = (uint8_t)(count < UINT8_MAX ? count : UINT8_MAX)},
        };
    }
    case SPEC_STATE_PINCH:
        return (struct gesture_payload){.kind = GESTURE_PAYLOAD_PINCH,
                                        .pinch = {.focal = s->pinch.focal,
                                                  .scale = s->pinch.scale,
                                                  .scale_velocity = s->pinch.last_velocity}};
    case SPEC_STATE_ROTATE:
        return (struct gesture_payload){
            .kind = GESTURE_PAYLOAD_ROTATE,
            .rotate = {.focal = s->rotate.focal,
                       .rotation_rad = s->rotate.unwrapped_total - s->rotate.began_offset,
                       .angular_velocity_rad_s = s->rotate.last_velocity}};
    }
    UNREACHABLE("spec state kind");
}

// mod.rs:445-449
void gesture_arena_untrack_timed(struct gesture_arena *self, struct gesture_id id) {
    uint32_t pos =
        sorted_find(self->timed.at, self->timed.count, sizeof *self->timed.at, &id, gesture_id_order);
    if (pos != NONE)
        REMOVE(&self->timed, pos, 1);
}

// mod.rs:452-488
bool gesture_arena_register(struct gesture_arena *self, uint64_t node, struct gesture_spec spec,
                            enum scroll_policy scroll, struct gesture_id *out, struct gesture_error *error) {
    if (!gesture_spec_validate(&spec, error))
        return false;
    if (self->recognizers.count >= MAX_RECOGNIZERS) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED};
        return false;
    }
    if (self->next_gesture_id == UINT32_MAX) {
        *error = (struct gesture_error){.kind = GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED};
        return false;
    }
    struct gesture_id id = {self->next_gesture_id + 1};
    self->next_gesture_id = id.value;
    struct spec_state spec_state = spec_state_for_spec(&spec);
    gesture_id_recognizer_map_put(&self->recognizers, id,
                                  (struct recognizer){.id = id,
                                                      .node = node,
                                                      .spec = spec,
                                                      .scroll = scroll,
                                                      .state = REC_STATE_POSSIBLE,
                                                      .spec_state = spec_state});
    struct gesture_id_list *ids = u64_gesture_id_list_map_entry(&self->by_node, node, nullptr);
    PUSH(ids, id);
    *out = id;
    return true;
}
