// game/core/src/input.rs, game/host/src/placement.rs and game/session/src/live.rs
#include "inputs.h"
#include "../hosted/codec.h"
#include <stdlib.h>
#include <string.h>

static void *reserve(void *ptr, uint32_t *capacity, uint32_t count, size_t stride) {
    if (*capacity >= count)
        return ptr;
    uint32_t room = *capacity ? *capacity : 8;
    while (room < count && room <= UINT32_MAX / 2)
        room *= 2;
    if (room < count || room > SIZE_MAX / stride)
        return nullptr;
    void *next = realloc(ptr, stride * room);
    if (next)
        *capacity = room;
    return next;
}

void web_inputs_drop(struct web_inputs *in) {
    if (!in)
        return;
    for (uint32_t i = 0; i < in->control_count; ++i)
        free((void *)in->controls[i].action.name.at);
    for (uint32_t i = 0; i < in->count; ++i)
        free(in->queue[i].bytes);
    for (uint32_t i = 0; i < in->stamped_count; ++i)
        free(in->stamped[i].bytes);
    for (uint32_t i = 0; i < in->move_count; ++i)
        free(in->moves[i].bytes);
    free(in->moves);
    free(in->queue);
    free(in->stamped);
    free(in->controls);
    free(in->contacts);
    free(in->actions);
    free(in->pointers);
    free(in->messages);
    free(in);
}

static bool text(struct codec *c, struct game_text *out) {
    struct hosted_section bytes = {};
    section(c, &bytes);
    if (c->failed)
        return false;
    *out = (struct game_text){(const char *)bytes.bytes, bytes.size};
    uint32_t at = 0, scalar;
    while (at < out->length)
        if (!game_next_scalar(*out, &at, &scalar))
            return false;
    return true;
}

static bool decode(struct codec *c, struct web_event *event) {
    if (!c->read)
        return false;
    event->at = bits(c, 0, 8);
    event->player = (uint8_t)bits(c, 0, 1);
    uint32_t tag = (uint32_t)bits(c, 0, 4);
    if (c->failed || tag >= WEB_CONTENT)
        return false;
    event->kind = (enum web_kind)tag;
    if (tag <= WEB_AXIS) {
        if (!text(c, &event->name))
            return false;
        if (tag == WEB_AXIS) {
            number(c, &event->axis[0]);
            number(c, &event->axis[1]);
        }
    } else if (tag == WEB_POINTER) {
        struct game_pointer *p = &event->pointer;
        p->player = event->player;
        p->position[0] = (int32_t)bits(c, 0, 4);
        p->position[1] = (int32_t)bits(c, 0, 4);
        p->view_size[0] = (uint32_t)bits(c, 0, 4);
        p->view_size[1] = (uint32_t)bits(c, 0, 4);
        p->view = (uint32_t)bits(c, 0, 4);
        uint32_t phase = (uint32_t)bits(c, 0, 4);
        if (phase > GAME_POINTER_CANCEL)
            return false;
        p->phase = (enum game_pointer_phase)phase;
        if (flag(c, false))
            for (unsigned i = 0; i < 6; ++i)
                bits(c, 0, 4);
    } else {
        if (tag == WEB_MESSAGE) {
            if (!text(c, &event->message.topic))
                return false;
            struct game_text topic = event->message.topic;
            if (topic.length >= 10 && !memcmp(topic.at, "exact.dev/", 10))
                return false;
        }
        struct hosted_section body = {};
        section(c, &body);
        event->message.payload = body.bytes;
        event->message.size = body.size;
        if (tag == WEB_ARGUMENTS) {
#if EXACT_WORLD_PLANT_LIFE
            if (c->failed || body.size != 9 || body.bytes[0] > 1 || body.bytes[1] > 1)
                return false;
            for (unsigned i = 2; i < 9; ++i)
                if (body.bytes[i])
                    return false;
#else
            if (body.size != 4)
                return false;
#endif
        }
    }
    return !c->failed;
}

bool web_event_size(const uint8_t *bytes, uint32_t available, uint32_t *length) {
    struct codec c = {.read = bytes, .size = available};
    struct web_event event = {};
    if (!bytes || !decode(&c, &event))
        return false;
    *length = c.at;
    return true;
}

static struct web_problem bad_variant(const char *outer, const char *name, uint32_t tag) {
    return (struct web_problem){outer, "E0124", 2, {name_id(name), tag}, {}};
}

static struct web_problem bad_value(const char *outer, uint32_t offset, struct game_text expected) {
    return (struct web_problem){outer, "E0121", 1, {offset}, expected};
}

static struct web_problem short_value(const char *outer, uint32_t length) {
    return (struct web_problem){outer, "E0120", 1, {length}, {}};
}

// Keep refusal construction off the successful input path. The decoder
// leaves the failing section and any fields already read available here.
struct web_problem web_input_problem(const struct game_web *s) {
    struct codec c = {.read = s->bytes, .size = s->length};
    struct web_event event = {};
    bool valid = decode(&c, &event);
    if (!c.read || c.at < 13)
        return short_value("E0110", s->length);
    uint32_t tag;
    memcpy(&tag, c.read + 9, 4);
    if (tag > WEB_CONTENT)
        return bad_variant("E0110", "InputKind", tag);
    if (tag == WEB_CONTENT) {
        uint64_t resource = bits(&c, 0, 8);
        bits(&c, 0, 8);
        if (c.failed)
            return short_value("E0110", s->length);
        return (struct web_problem){"E0496", nullptr, 1, {resource}, GAME_TEXT("unknown")};
    }
    if (tag == WEB_POINTER && s->length >= 37) {
        uint32_t phase;
        memcpy(&phase, c.read + 33, 4);
        if (phase > GAME_POINTER_CANCEL)
            return bad_variant("E0110", "PointerPhase", phase);
        if (s->length >= 38 && c.read[37] > 1)
            return bad_value("E0110", 37, GAME_TEXT("a bool"));
    }
    if (c.failed)
        return short_value("E0110", s->length);
    if (c.at != c.size && valid)
        return bad_value("E0110", c.at, GAME_TEXT("the end of the value"));
    if (tag == WEB_MESSAGE && event.message.topic.length >= 10
        && !memcmp(event.message.topic.at, "exact.dev/", 10))
        return (struct web_problem){.code = "E0760"};
    if (!valid && (tag <= WEB_AXIS || tag == WEB_MESSAGE))
        return bad_value("E0110", 13, GAME_TEXT("UTF-8"));
    if (event.at < s->tick)
        return (struct web_problem){"E0161", nullptr, 2, {event.at, s->tick}, {}};
    if (tag == WEB_ARGUMENTS)
        return web_argument_problem("E0166", event.message.payload, event.message.size);
    if (tag == WEB_PRESSED)
        return (struct web_problem){"E0160", nullptr, 1, {event.player}, event.name};
    return (struct web_problem){.code = "E0101"};
}

struct web_problem web_argument_problem(const char *code, const uint8_t *args, uint32_t length) {
#if EXACT_WORLD_PLANT_LIFE
    if (length && args[0] > 1)
        return bad_value(code, 0, GAME_TEXT("a bool"));
    if (length >= 5) {
        uint32_t placement;
        memcpy(&placement, args + 1, 4);
        if (placement > 1)
            return bad_variant(code, "Placement", placement);
    }
    if (length >= 9) {
        uint32_t seeded;
        memcpy(&seeded, args + 5, 4);
        if (seeded)
            return bad_variant(code, "Seeded", seeded);
    }
    enum { expected = 9 };
#else
    (void)args;
    enum { expected = 4 };
#endif
    return length < expected ? short_value(code, length)
                             : bad_value(code, expected, GAME_TEXT("the end of the value"));
}

static int order(struct game_text a, struct game_text b) {
    uint32_t common = a.length < b.length ? a.length : b.length;
    int cmp = common ? memcmp(a.at, b.at, common) : 0;
    return cmp ? cmp : (a.length > b.length) - (a.length < b.length);
}

struct web_control *web_control(struct web_inputs *in, uint8_t player, struct game_text name) {
    uint32_t start = 0, end = in->control_count;
    while (start < end) {
        uint32_t at = start + (end - start) / 2;
        struct game_action *a = &in->controls[at].action;
        if (a->player < player || (a->player == player && order(a->name, name) < 0))
            start = at + 1;
        else
            end = at;
    }
    in->players[player] = true;
    if (start < in->control_count && in->controls[start].action.player == player
        && game_text_equal(in->controls[start].action.name, name))
        return &in->controls[start];
    struct web_control *controls =
        reserve(in->controls, &in->control_capacity, in->control_count + 1, sizeof *controls);
    if (!controls)
        return nullptr;
    in->controls = controls;
    char *copy = malloc(name.length ? name.length : 1);
    if (!copy)
        return nullptr;
    if (name.length)
        memcpy(copy, name.at, name.length);
    memmove(controls + start + 1, controls + start, (in->control_count - start) * sizeof *controls);
    controls[start] = (struct web_control){.action = {.name = {copy, name.length}, .player = player}};
    ++in->control_count;
    return &controls[start];
}

struct web_contact *web_contact(struct web_inputs *in, uint8_t player, uint32_t view, bool insert) {
    uint32_t at = 0;
    while (at < in->contact_count) {
        struct web_contact *p = &in->contacts[at];
        if (p->player == player && p->view == view)
            return p;
        if (p->player > player || (p->player == player && p->view > view))
            break;
        ++at;
    }
    if (!insert)
        return nullptr;
    struct web_contact *contacts =
        reserve(in->contacts, &in->contact_capacity, in->contact_count + 1, sizeof *contacts);
    if (!contacts)
        return nullptr;
    in->contacts = contacts;
    memmove(contacts + at + 1, contacts + at, (in->contact_count - at) * sizeof *contacts);
    contacts[at] = (struct web_contact){.view = view, .player = player};
    ++in->contact_count;
    return &contacts[at];
}

bool web_pointer_held(struct game_web *s, uint32_t *view, int32_t anchor[2]) {
    const struct web_inputs *in = s->inputs;
    if (!in->contact_count || in->contacts[0].player != 0 || !in->contacts[0].owned)
        return false;
    *view = in->contacts[0].view;
    memcpy(anchor, in->contacts[0].anchor, sizeof in->contacts[0].anchor);
    return true;
}

static bool can_press(const struct web_inputs *in, const struct web_event *event) {
    if (event->kind != WEB_PRESSED || in->count + in->stamped_count + in->control_count < 256)
        return true;
    struct game_text names[256];
    unsigned count = 0;
    for (uint32_t i = 0; i < in->control_count; ++i) {
        const struct web_control *control = &in->controls[i];
        if (control->action.player == event->player && control->buffered) {
            if (game_text_equal(control->action.name, event->name))
                return true;
            if (count == 256)
                return false;
            names[count++] = control->action.name;
        }
    }
    for (uint32_t i = 0; i < in->count + in->stamped_count; ++i) {
        const struct web_event *queued = i < in->count ? &in->queue[i] : &in->stamped[i - in->count];
        if (queued->player != event->player || queued->kind != WEB_PRESSED)
            continue;
        if (game_text_equal(queued->name, event->name))
            return true;
        unsigned j = 0;
        while (j < count && !game_text_equal(names[j], queued->name))
            ++j;
        if (j == count && count < 256)
            names[count++] = queued->name;
    }
    return count < 256;
}

static bool enqueue(struct web_inputs *in, struct web_event event, bool stamped) {
    struct web_event **items = stamped ? &in->stamped : &in->queue;
    uint32_t *count = stamped ? &in->stamped_count : &in->count;
    uint32_t *capacity = stamped ? &in->stamped_capacity : &in->capacity;
    struct web_event *list = reserve(*items, capacity, *count + 1, sizeof *list);
    if (!list)
        return false;
    *items = list;
    uint32_t i = *count;
    while (i && (stamped ? event.stamp < list[i - 1].stamp : event.at < list[i - 1].at)) {
        list[i] = list[i - 1];
        --i;
    }
    list[i] = event;
    ++*count;
    return true;
}

static bool same_contact(const struct web_event *a, const struct web_event *b) {
    return a->kind == WEB_POINTER && a->player == b->player && a->pointer.view == b->pointer.view;
}

static const int32_t *anchor(struct web_inputs *in, const struct web_event *e) {
    const struct web_contact *p = web_contact(in, e->player, e->pointer.view, false);
    const int32_t *position = p && !p->missing_anchor ? p->anchor : nullptr;
    for (uint32_t i = 0; i < in->count && in->queue[i].at == e->at; ++i) {
        const struct web_event *q = &in->queue[i];
        if (same_contact(q, e) && q->pointer.phase != GAME_POINTER_MOVE)
            position = q->pointer.phase == GAME_POINTER_DOWN ? q->pointer.position : nullptr;
    }
    return position;
}

// The squared distance between two signed 32-bit points needs 65 bits.
struct distance {
    uint64_t low;
    bool carry;
};

static struct distance reach(const int32_t origin[2], const struct web_event *e) {
    uint64_t x = (int64_t)e->pointer.position[0] - origin[0];
    uint64_t y = (int64_t)e->pointer.position[1] - origin[1];
    uint64_t sum = x * x + y * y;
    return (struct distance){sum, sum < x * x};
}

static bool insert_move(struct web_inputs *in, uint32_t at, struct web_event event) {
    struct web_event *list = reserve(in->moves, &in->move_capacity, in->move_count + 1, sizeof *list);
    if (!list)
        return false;
    in->moves = list;
    memmove(list + at + 1, list + at, (in->move_count - at) * sizeof *list);
    list[at] = event;
    ++in->move_count;
    return true;
}

static void remove_move(struct web_inputs *in, uint32_t at) {
    --in->move_count;
    memmove(in->moves + at, in->moves + at + 1, (in->move_count - at) * sizeof *in->moves);
}

static bool release_move(struct web_inputs *in, uint32_t at) {
    if (!enqueue(in, in->moves[at], false))
        return false;
    remove_move(in, at);
    return true;
}

// Keep each contact's farthest excursion followed by its latest sample. A
// release flushes only that contact, preserving arrival order for the others.
static bool deliver(struct web_inputs *in, struct web_event event, uint64_t tick) {
    if (event.kind != WEB_POINTER || event.at != tick)
        return enqueue(in, event, false);
    uint32_t i = 0;
    while (i < in->move_count && !same_contact(&in->moves[i], &event))
        ++i;
    if (event.pointer.phase != GAME_POINTER_MOVE) {
        while (i < in->move_count && same_contact(&in->moves[i], &event))
            if (!release_move(in, i))
                return false;
        return enqueue(in, event, false);
    }
    if (i == in->move_count)
        return insert_move(in, i, event);
    const int32_t *origin = anchor(in, &event);
    bool pair = i + 1 < in->move_count && same_contact(&in->moves[i + 1], &event);
    if (origin) {
        struct distance held = reach(origin, &in->moves[i]), next = reach(origin, &event);
        if (held.carry != next.carry ? held.carry : held.low > next.low) {
            if (!pair)
                return insert_move(in, i + 1, event);
            ++i;
            pair = false;
        }
    }
    free(in->moves[i].bytes);
    in->moves[i] = event;
    if (pair) {
        free(in->moves[i + 1].bytes);
        remove_move(in, i + 1);
    }
    return true;
}

enum admission { ADMIT_INPUT, ADMIT_STAMPED, RESTORE_EVENT, RESTORE_MOVE };

static bool admit(struct web_inputs *in, const uint8_t *bytes, uint32_t length, uint64_t tick,
                  enum admission admission, double stamp) {
    if (!bytes || length < 13)
        return false;
    struct web_event event = {.bytes = malloc(length), .length = length, .stamp = stamp};
    if (!event.bytes)
        return false;
    memcpy(event.bytes, bytes, length);
    struct codec c = {.read = event.bytes, .size = length};
    bool ok = decode(&c, &event) && c.at == length && (admission == ADMIT_STAMPED || event.at >= tick)
              && can_press(in, &event);
    if (ok) {
        switch (admission) {
        case ADMIT_INPUT:
            ok = deliver(in, event, tick);
            break;
        case RESTORE_MOVE:
            ok = event.at == tick && event.kind == WEB_POINTER && event.pointer.phase == GAME_POINTER_MOVE
                 && insert_move(in, in->move_count, event);
            break;
        case ADMIT_STAMPED:
        case RESTORE_EVENT:
            ok = enqueue(in, event, admission == ADMIT_STAMPED);
            break;
        }
    }
    if (!ok) {
        free(event.bytes);
        return false;
    }
    return true;
}

bool web_queue_event(struct web_inputs *in, const uint8_t *bytes, uint32_t length, uint64_t tick,
                     bool stamped, double stamp) {
    return admit(in, bytes, length, tick, stamped ? ADMIT_STAMPED : ADMIT_INPUT, stamp);
}

bool web_restore_event(struct web_inputs *in, const uint8_t *bytes, uint32_t length, uint64_t tick,
                       bool move) {
    return admit(in, bytes, length, tick, move ? RESTORE_MOVE : RESTORE_EVENT, 0);
}

// Move each timestamped event into the first open tick at or after capture.
// Explicit advance and save admit the full queue without reading a clock.
bool web_flush(struct game_web *s, double now, uint64_t remaining) {
    struct web_inputs *in = s->inputs;
    uint32_t i = 0;
    bool ok = true;
    while (i < in->stamped_count) {
        struct web_event event = in->stamped[i];
        if (remaining > 1) {
            double age = now > event.stamp ? (now - event.stamp) * 1e6 + 0.5 : 0;
            uint64_t periods = age > 4e9 ? remaining : (uint64_t)age * game_web_hz() / 1000000000;
            if (periods + 1 < remaining)
                break;
        }
        event.at = s->tick;
        memcpy(event.bytes, &event.at, 8);
        if (!deliver(in, event, s->tick)) {
            ok = false;
            break;
        }
        ++i;
    }
    if (i) {
        in->stamped_count -= i;
        memmove(in->stamped, in->stamped + i, in->stamped_count * sizeof *in->stamped);
    }
    return ok;
}

static void clear_actions(struct web_inputs *in, uint64_t tick) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < in->control_count; ++i) {
        struct web_control c = in->controls[i];
        c.action.pressed = c.action.released = false;
        if (c.tick > tick || tick - c.tick > 60)
            c.buffered = false;
        if (c.axis || c.buffered || c.action.held)
            in->controls[kept++] = c;
        else
            free((void *)c.action.name.at);
    }
    in->control_count = kept;
}

static bool pointer(struct web_inputs *in, const struct web_event *e, bool fold, uint32_t *count) {
    bool down = e->pointer.phase == GAME_POINTER_DOWN;
    struct web_contact *contact = web_contact(in, e->player, e->pointer.view, false);
    if (!contact) {
        if (!down)
            return true;
        contact = web_contact(in, e->player, e->pointer.view, true);
        if (!contact)
            return false;
        contact->owned = !fold;
    }
    if (contact->owned)
        in->pointers[(*count)++] = e->pointer;
    if (down) {
        if (!contact->anchor_order)
            contact->anchor_order = ++in->last_anchor;
        contact->missing_anchor = false;
        memcpy(contact->anchor, e->pointer.position, sizeof contact->anchor);
    } else if (e->pointer.phase == GAME_POINTER_UP || e->pointer.phase == GAME_POINTER_CANCEL) {
        uint32_t index = (uint32_t)(contact - in->contacts);
        --in->contact_count;
        memmove(contact, contact + 1, (in->contact_count - index) * sizeof *contact);
    }
    return true;
}

static bool action(struct web_inputs *in, const struct web_event *e, uint64_t tick, bool fold) {
    struct web_control *c = web_control(in, e->player, e->name);
    if (!c)
        return false;
    if (e->kind == WEB_AXIS) {
        c->axis = true;
        memcpy(c->action.axis, e->axis, sizeof e->axis);
    } else if (e->kind == WEB_PRESSED) {
        if (!fold) {
            c->action.pressed = true;
            c->buffered = true;
            c->tick = tick;
        } else {
            c->action.released = false;
        }
        c->action.held = true;
    } else {
        if (!fold || c->action.held)
            c->action.released = true;
        c->action.held = false;
    }
    return true;
}

const char *web_input_tick(struct game_web *s, bool last) {
    struct web_inputs *in = s->inputs;
    while (in->move_count)
        if (!release_move(in, 0))
            return "E0101";
    uint32_t due = 0;
    bool fold = s->paused;
    while (due < in->count && in->queue[due].at <= s->tick) {
        const struct web_event *e = &in->queue[due++];
        if (e->kind == WEB_ARGUMENTS) {
            const char *error = game_web_arguments(s, e->message.payload, e->message.size);
            if (error)
                return error;
            fold |= s->paused;
        }
    }
    if (s->paused)
        return nullptr;
    clear_actions(in, s->tick);
    if (due) {
        struct game_pointer *pointers = reserve(in->pointers, &in->pointer_capacity, due, sizeof *pointers);
        if (!pointers)
            return "E0101";
        in->pointers = pointers;
        struct game_message *messages = reserve(in->messages, &in->message_capacity, due, sizeof *messages);
        if (!messages)
            return "E0101";
        in->messages = messages;
    }
    struct game_input input = {.tick = s->tick, .messages = in->messages, .pointers = in->pointers};
    for (uint32_t i = 0; i < due; ++i) {
        const struct web_event *e = &in->queue[i];
        if (e->kind <= WEB_AXIS) {
            if (!action(in, e, s->tick, fold))
                return "E0101";
        } else if (e->kind == WEB_POINTER) {
            if (!pointer(in, e, fold, &input.pointer_count))
                return "E0101";
        } else if (e->kind == WEB_MESSAGE) {
            in->messages[input.message_count++] = e->message;
        }
    }
    if (in->control_count) {
        struct game_action *actions =
            reserve(in->actions, &in->action_capacity, in->control_count, sizeof *actions);
        if (!actions)
            return "E0101";
        in->actions = actions;
        input.actions = actions;
        for (uint32_t i = 0; i < in->control_count; ++i)
            actions[input.action_count++] = in->controls[i].action;
    }
    const char *error = game_web_tick(s, &input, last);
    for (uint32_t i = 0; i < due; ++i)
        free(in->queue[i].bytes);
    if (due) {
        in->count -= due;
        memmove(in->queue, in->queue + due, in->count * sizeof *in->queue);
    }
    return error;
}

#if EXACT_WORLD_PLANT_LIFE
// The live host resumes with no physical controls down. The release stream
// follows the same ordering as bridge_holding, including future controls.
bool web_release_saved(struct game_web *s, uint8_t *bytes, size_t length) {
    if (!bytes || length < 4)
        return false;
    struct codec c = {.read = bytes, .size = length};
    uint32_t n = (uint32_t)bits(&c, 0, 4);
    for (uint32_t i = 0; i < n; ++i) {
        struct web_event event = {};
        uint8_t *begin = bytes + c.at;
        if (!decode(&c, &event))
            return false;
        uint32_t size = (uint32_t)(bytes + c.at - begin);
        if (event.kind > WEB_POINTER)
            continue;
        memcpy(begin, &s->tick, 8);
        if (event.kind == WEB_AXIS)
            memset(begin + size - 8, 0, 8);
        else if (event.kind == WEB_POINTER)
            begin[13 + 20] = GAME_POINTER_CANCEL;
        else
            begin[9] = WEB_RELEASED;
        if (!web_queue_event(s->inputs, begin, size, s->tick, false, 0))
            return false;
    }
    return !c.failed && c.at == length;
}
#endif
