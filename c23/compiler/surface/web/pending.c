// game/core/src/input.rs and game/core/src/input/contacts.rs
#include "pending.h"
#include "inputs.h"
#include "../hosted/codec.h"
#include <stdlib.h>
#include <string.h>

static void name_bytes(struct codec *c, struct game_text name) {
    struct hosted_section part = {(const uint8_t *)name.at, name.length};
    section(c, &part);
}

static void event_header(struct codec *c, uint64_t tick, uint8_t player, enum web_kind kind) {
    fixed(c, tick, 8);
    fixed(c, player, 1);
    fixed(c, kind, 4);
}

static void held(struct codec *c, const struct web_inputs *in, uint64_t tick, bool holding) {
    unsigned player_count = 0;
    for (unsigned i = 0; i < 256; ++i)
        player_count += in->players[i];
    if (!holding)
        fixed(c, player_count, 4);
    uint32_t end = 0;
    for (unsigned player = 0; player < 256; ++player) {
        uint32_t start = end;
        uint32_t axes = 0, actions = 0;
        while (end < in->control_count && in->controls[end].action.player == player) {
            axes += in->controls[end].axis;
            actions += in->controls[end].action.held;
            ++end;
        }
        if (!in->players[player])
            continue;
        if (!holding) {
            fixed(c, player, 1);
            fixed(c, actions, 4);
        }
        for (uint32_t i = start; i < end; ++i) {
            const struct game_action *a = &in->controls[i].action;
            if (a->held) {
                if (holding)
                    event_header(c, tick, player, WEB_PRESSED);
                name_bytes(c, a->name);
            }
        }
        if (!holding)
            fixed(c, axes, 4);
        for (uint32_t i = start; i < end; ++i) {
            if (!in->controls[i].axis)
                continue;
            struct game_action a = in->controls[i].action;
            if (holding)
                event_header(c, tick, player, WEB_AXIS);
            name_bytes(c, a.name);
            number(c, &a.axis[0]);
            number(c, &a.axis[1]);
        }
    }
}

static void events(struct codec *c, const struct web_event *queue, uint32_t count) {
    for (uint32_t i = 0; i < count && !c->failed; ++i) {
        const struct web_event *e = &queue[i];
        if (e->length > c->size - c->at) {
            c->failed = true;
            return;
        }
        if (c->write)
            memcpy(c->write + c->at, e->bytes, e->length);
        c->at += e->length;
    }
}

// Hash by player and view. A contact's farthest move stays before its latest
// even when the host's sort is unstable.
static int compare_moves(const void *a, const void *b) {
    const struct web_event *x = *(const struct web_event *const *)a;
    const struct web_event *y = *(const struct web_event *const *)b;
    if (x->player != y->player)
        return (int)x->player - (int)y->player;
    if (x->pointer.view != y->pointer.view)
        return x->pointer.view < y->pointer.view ? -1 : 1;
    return (x > y) - (x < y);
}

bool web_hash_moves(struct game_web *s, uint8_t **out, size_t *length) {
    const struct web_inputs *in = s->inputs;
    *out = nullptr;
    *length = 0;
    if (in->move_count == 0)
        return true;
    struct codec size = {.size = UINT32_MAX};
    fixed(&size, in->move_count, 4);
    events(&size, in->moves, in->move_count);
    if (size.failed)
        return false;
    const struct web_event **order = calloc(in->move_count, sizeof *order);
    if (!order)
        return false;
    for (uint32_t i = 0; i < in->move_count; ++i)
        order[i] = &in->moves[i];
    qsort(order, in->move_count, sizeof *order, compare_moves);
    struct codec c = {.write = malloc(size.at), .size = size.at};
    if (c.write) {
        fixed(&c, in->move_count, 4);
        for (uint32_t i = 0; i < in->move_count; ++i)
            events(&c, order[i], 1);
    }
    free(order);
    if (!c.write || c.failed || c.at != c.size) {
        free(c.write);
        return false;
    }
    *out = c.write;
    *length = c.at;
    return true;
}

static uint32_t anchor_count(const struct web_inputs *in) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < in->contact_count; ++i)
        count += !in->contacts[i].missing_anchor;
    return count;
}

static int compare_anchors(const void *a, const void *b) {
    const struct web_contact *x = *(const struct web_contact *const *)a;
    const struct web_contact *y = *(const struct web_contact *const *)b;
    return (x->anchor_order > y->anchor_order) - (x->anchor_order < y->anchor_order);
}

// Contacts are sorted by (player, view), as the hash requires. The save
// preserves the order of the corresponding Down events instead.
static void anchors(struct codec *c, const struct web_inputs *in, uint32_t count, bool save) {
    const struct web_contact **order = nullptr;
    if (save && c->write && count > 1) {
        order = calloc(in->contact_count, sizeof *order);
        if (!order) {
            c->failed = true;
            return;
        }
        for (uint32_t i = 0; i < in->contact_count; ++i)
            order[i] = &in->contacts[i];
        qsort(order, in->contact_count, sizeof *order, compare_anchors);
    }
    fixed(c, count, 4);
    for (uint32_t i = 0; i < in->contact_count; ++i) {
        const struct web_contact *p = order ? order[i] : &in->contacts[i];
        if (p->missing_anchor)
            continue;
        fixed(c, p->player, 1);
        fixed(c, p->view, 4);
        fixed(c, (uint32_t)p->anchor[0], 4);
        fixed(c, (uint32_t)p->anchor[1], 4);
    }
    free(order);
}

bool web_hash_anchors(struct game_web *s, uint8_t **out, size_t *length) {
    *out = nullptr;
    *length = 0;
    uint32_t count = anchor_count(s->inputs);
    if (!count)
        return true;
    if (count > (UINT32_MAX - 5) / 13)
        return false;
    size_t size = 5 + count * 13;
    struct codec c = {.write = malloc(size), .size = size};
    if (!c.write)
        return false;
    fixed(&c, 1, 1);
    anchors(&c, s->inputs, count, false);
    *out = c.write;
    *length = c.at;
    return true;
}

static void pending(struct codec *c, const struct web_inputs *in, bool hash) {
    held(c, in, 0, false);
    fixed(c, in->count, 4);
    events(c, in->queue, in->count);
    uint32_t presses = 0;
    for (uint32_t i = 0; i < in->control_count; ++i)
        presses += in->controls[i].buffered;
    if (hash && !presses && !in->contact_count)
        return;
    fixed(c, presses, 4);
    for (uint32_t i = 0; i < in->control_count; ++i) {
        const struct web_control *control = &in->controls[i];
        if (control->buffered) {
            fixed(c, control->action.player, 1);
            name_bytes(c, control->action.name);
            fixed(c, control->tick, 8);
        }
    }
    fixed(c, in->contact_count, 4);
    for (uint32_t i = 0; i < in->contact_count; ++i) {
        const struct web_contact *p = &in->contacts[i];
        fixed(c, p->player, 1);
        fixed(c, p->view, 4);
        flag(c, p->owned);
    }
    if (!hash) {
        uint32_t count = anchor_count(in);
        if (count || in->move_count) {
            fixed(c, in->move_count, 4);
            events(c, in->moves, in->move_count);
            if (count)
                anchors(c, in, count, true);
        }
    }
}

bool web_pending(struct game_web *s, bool hash, uint8_t **out, size_t *length) {
    struct codec measure = {.size = UINT32_MAX};
    pending(&measure, s->inputs, hash);
    if (measure.failed)
        return false;
    struct codec c = {.write = malloc(measure.at), .size = measure.at};
    if (!c.write)
        return false;
    pending(&c, s->inputs, hash);
    if (c.failed || c.at != measure.at) {
        free(c.write);
        return false;
    }
    *out = c.write;
    *length = c.at;
    return true;
}

static void holding(struct codec *c, const struct game_web *s) {
    const struct web_inputs *in = s->inputs;
    uint64_t count = (uint64_t)in->count + in->contact_count;
    for (uint32_t i = 0; i < in->control_count; ++i)
        count += in->controls[i].axis + in->controls[i].action.held;
    if (count > UINT32_MAX) {
        c->failed = true;
        return;
    }
    fixed(c, count, 4);
    held(c, in, s->tick, true);
    for (uint32_t i = 0; i < in->contact_count; ++i) {
        const struct web_contact *p = &in->contacts[i];
        event_header(c, s->tick, p->player, WEB_POINTER);
        fixed(c, 0, 8);
        fixed(c, 0, 8);
        fixed(c, p->view, 4);
        fixed(c, GAME_POINTER_DOWN, 4);
        flag(c, false);
    }
    events(c, in->queue, in->count);
}

bool web_holding(struct game_web *s) {
    struct codec measure = {.size = UINT32_MAX};
    holding(&measure, s);
    if (measure.failed)
        return false;
    struct codec c = {.write = web_output(s, measure.at), .size = measure.at};
    if (!c.write)
        return false;
    holding(&c, s);
    return !c.failed && c.at == c.size;
}

static bool read_name(struct codec *c, struct game_text *name) {
    struct hosted_section part = {};
    section(c, &part);
    if (c->failed)
        return false;
    *name = (struct game_text){(const char *)part.bytes, (uint32_t)part.size};
    uint32_t at = 0, code;
    while (at < name->length)
        if (!game_next_scalar(*name, &at, &code))
            return false;
    return true;
}

struct action_name {
    uint8_t player;
    struct game_text name;
};

static int compare_names(const void *a, const void *b) {
    const struct action_name *x = a, *y = b;
    if (x->player != y->player)
        return (int)x->player - (int)y->player;
    uint32_t n = x->name.length, m = y->name.length;
    int cmp = memcmp(x->name.at, y->name.at, n < m ? n : m);
    return cmp ? cmp : (n > m) - (n < m);
}

static bool read_held(struct codec *c, struct web_inputs *in) {
    uint32_t players = (uint32_t)bits(c, 0, 4);
    if (players > 256)
        return false;
    int previous_player = -1;
    for (uint32_t i = 0; i < players; ++i) {
        uint8_t player = (uint8_t)bits(c, 0, 1);
        if (c->failed || player <= previous_player)
            return false;
        previous_player = player;
        in->players[player] = true;
        for (unsigned axis = 0; axis < 2; ++axis) {
            uint32_t count = (uint32_t)bits(c, 0, 4);
            struct action_name previous = {};
            for (uint32_t j = 0; j < count; ++j) {
                struct action_name key = {.player = player};
                if (!read_name(c, &key.name) || (j && compare_names(&previous, &key) >= 0))
                    return false;
                previous = key;
                struct web_control *control = web_control(in, player, key.name);
                if (!control)
                    return false;
                if (axis) {
                    control->axis = true;
                    number(c, &control->action.axis[0]);
                    number(c, &control->action.axis[1]);
                } else {
                    control->action.held = true;
                }
            }
        }
    }
    return !c->failed;
}

static bool read_events(struct codec *c, struct web_inputs *in, uint64_t tick, bool moves) {
    uint32_t count = (uint32_t)bits(c, 0, 4);
    uint64_t previous = tick;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t length;
        const uint8_t *start = c->read + c->at;
        if (c->failed || !web_event_size(start, (uint32_t)(c->size - c->at), &length))
            return false;
        uint64_t at = bits(c, 0, 8);
        if (c->failed || at < tick || (!moves && at < previous)
            || !web_restore_event(in, start, length, tick, moves))
            return false;
        previous = at;
        c->at += length - 8;
    }
    return !c->failed;
}

static bool read_presses(struct codec *c, struct web_inputs *in) {
    uint32_t count = (uint32_t)bits(c, 0, 4);
    struct action_name previous = {};
    for (uint32_t i = 0; i < count; ++i) {
        struct action_name key = {.player = (uint8_t)bits(c, 0, 1)};
        if (!read_name(c, &key.name) || (i && compare_names(&previous, &key) >= 0))
            return false;
        previous = key;
        bool held_player = in->players[key.player];
        struct web_control *control = web_control(in, key.player, key.name);
        if (!control)
            return false;
        in->players[key.player] = held_player;
        control->buffered = true;
        control->tick = bits(c, 0, 8);
    }
    if (c->failed)
        return false;
    size_t total = count;
    for (uint32_t i = 0; i < in->count; ++i)
        total += in->queue[i].kind == WEB_PRESSED;
    if (total <= 256)
        return true;
    // The 256-action limit applies to unique names per player across both sources.
    struct action_name *keys = calloc(total, sizeof *keys);
    if (!keys)
        return false;
    size_t n = 0;
    for (uint32_t i = 0; i < in->count; ++i) {
        const struct web_event *e = &in->queue[i];
        if (e->kind == WEB_PRESSED)
            keys[n++] = (struct action_name){e->player, e->name};
    }
    for (uint32_t i = 0; i < in->control_count; ++i) {
        const struct web_control *control = &in->controls[i];
        if (control->buffered)
            keys[n++] = (struct action_name){(uint8_t)control->action.player, control->action.name};
    }
    qsort(keys, n, sizeof *keys, compare_names);
    uint32_t unique = 0;
    for (size_t i = 0; i < n && unique <= 256; ++i) {
        if (!i || keys[i].player != keys[i - 1].player)
            unique = 1;
        else if (compare_names(keys + i, keys + i - 1))
            ++unique;
    }
    free(keys);
    return unique <= 256;
}

static bool read_contacts(struct codec *c, struct web_inputs *in, uint64_t tick) {
    uint32_t count = (uint32_t)bits(c, 0, 4);
    uint64_t previous = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t player = (uint8_t)bits(c, 0, 1);
        uint32_t view = (uint32_t)bits(c, 0, 4);
        uint64_t key = (uint64_t)player << 32 | view;
        if (c->failed || (i && key <= previous))
            return false;
        previous = key;
        struct web_contact *p = web_contact(in, player, view, true);
        if (!p)
            return false;
        p->owned = flag(c, false);
        p->missing_anchor = true;
    }
    if (c->at != c->size && !read_events(c, in, tick, true))
        return false;
    if (c->at != c->size) {
        uint32_t anchors = (uint32_t)bits(c, 0, 4);
        if (anchors > count)
            return false;
        for (uint32_t i = 0; i < anchors; ++i) {
            uint8_t player = (uint8_t)bits(c, 0, 1);
            uint32_t view = (uint32_t)bits(c, 0, 4);
            struct web_contact *p = web_contact(in, player, view, false);
            if (!p || !p->missing_anchor)
                return false;
            p->missing_anchor = false;
            p->anchor_order = ++in->last_anchor;
            p->anchor[0] = (int32_t)bits(c, 0, 4);
            p->anchor[1] = (int32_t)bits(c, 0, 4);
        }
    }
    return !c->failed && c->at == c->size;
}

bool web_pending_restore(struct game_web *s, uint64_t tick, const uint8_t *bytes, size_t length) {
    if (!bytes || length < 8 || length > UINT32_MAX)
        return false;
    struct codec c = {.read = bytes, .size = length};
    struct web_inputs *next = calloc(1, sizeof *next);
    if (!next)
        return false;
    if (!read_held(&c, next) || !read_events(&c, next, tick, false)
        || (length != 8 && (!read_presses(&c, next) || !read_contacts(&c, next, tick)))) {
        web_inputs_drop(next);
        return false;
    }
    web_inputs_drop(s->inputs);
    s->inputs = next;
    return true;
}
