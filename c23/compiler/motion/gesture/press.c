// motion/src/gesture/press.rs
#include "../motion.h"

#define PRESS_TRAVEL 10.0

static bool drag_is(struct program_id_property_property_motion_property_value_triple c, struct program_id id,
                    enum property_property property) {
    return c.first.value == id.value && c.second == property;
}

// The value where the drag of `id` on `property` caught its element, if it did.
static struct motion_property_value_option press_caught_of(const struct press_claim *self,
                                                           struct program_id id,
                                                           enum property_property property) {
    EACH (c, self->caught)
        if (drag_is(*c, id, property))
            return (struct motion_property_value_option){true, c->third};
    return (struct motion_property_value_option){};
}

// press.rs:24-90
bool press_claim_step(struct press_claim *self, const struct pointer_sample *sample,
                      struct gesture_program_event_list events, const struct gesture_runtime *runtime) {
    struct f64_x2 at = {{sample->x, sample->y}};
    bool found = false;
    uint32_t contact = 0;
    for (uint32_t i = 0; i < self->contacts.count && !found; i++) {
        if (self->contacts.at[i].first == sample->pointer_id) {
            found = true;
            contact = i;
        }
    }
    bool far = false;
    if (found) {
        struct f64_x2 from = self->contacts.at[contact].second;
        far = hypot(at.at[0] - from.at[0], at.at[1] - from.at[1]) >= PRESS_TRAVEL;
    }
    if (found && sample->phase != POINTER_PHASE_MOVE)
        self->contacts.at[contact] = self->contacts.at[--self->contacts.count];
    if (sample->phase == POINTER_PHASE_DOWN) {
        PUSH(&self->contacts, ((struct u32_f64_x2_pair){sample->pointer_id, at}));
        // A gesture that was removed during its drag reports no end.
        RETAIN(c, &self->caught, gesture_runtime_drag_takes_press(runtime, c->first));
    }
    bool takes = false;
    EACH (event, events) {
        if (event->kind == GESTURE_PROGRAM_EVENT_LIFECYCLE
            && gesture_runtime_drag_takes_press(runtime, event->lifecycle.program_id)) {
            struct program_id id = event->lifecycle.program_id;
            enum property_property property = event->lifecycle.property;
            enum gesture_event_kind kind = event->lifecycle.kind;
            struct motion_property_value_option caught = press_caught_of(self, id, property);
            struct motion_property_value_option to = event->lifecycle.committed_target;
            bool flicked = to.some && caught.some
                           && hypot(to.value.x - caught.value.x, to.value.y - caught.value.y) >= PRESS_TRAVEL;
            takes |= kind != GESTURE_EVENT_KIND_CANCELLED && (far || flicked);
            if (kind != GESTURE_EVENT_KIND_CHANGED)
                RETAIN(c, &self->caught, c->first.value != id.value);
            continue;
        }
        // The first value of a drag is where it caught the element. A photo reports its
        // moves only here.
        if (event->kind == GESTURE_PROGRAM_EVENT_PRESENT
            && gesture_runtime_drag_takes_press(runtime, event->present.program_id)) {
            struct program_id id = event->present.program_id;
            enum property_property property = event->present.property;
            takes |= far;
            if (!press_caught_of(self, id, property).some) {
                struct program_id_property_property_motion_property_value_triple drag = {
                    id, property, event->present.value};
                PUSH(&self->caught, drag);
            }
            continue;
        }
        if (event->kind == GESTURE_PROGRAM_EVENT_PRESENT
            && event->present.property == PROPERTY_PROPERTY_TRANSLATE)
            takes |=
                gesture_runtime_knee_takes_press(runtime, event->present.program_id, event->present.value.x);
    }
    return takes;
}
