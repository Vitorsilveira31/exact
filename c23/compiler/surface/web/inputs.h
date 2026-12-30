// game/core/src/input.rs
#ifndef EXACT_WEB_GAME_INPUTS_H
#define EXACT_WEB_GAME_INPUTS_H
#include "worker.h"

enum web_kind {
    WEB_PRESSED,
    WEB_RELEASED,
    WEB_AXIS,
    WEB_POINTER,
    WEB_ARGUMENTS,
    WEB_MESSAGE,
    WEB_CONTENT,
};

struct web_control {
    struct game_action action;
    uint64_t tick;
    bool buffered, axis;
};

struct web_contact {
    uint32_t view;
    uint8_t player;
    bool owned, missing_anchor;
    int32_t anchor[2];
    uint64_t anchor_order;
};

struct web_event {
    uint8_t *bytes; // Owned canonical InputEvent, including tick, player and variant.
    uint32_t length;
    uint64_t at;
    double stamp;
    uint8_t player;
    enum web_kind kind;
    struct game_text name;
    float axis[2];
    struct game_pointer pointer;
    struct game_message message;
};

struct web_inputs {
    bool players[256];            // Held rows, even for a player that released the last action.
    struct web_control *controls; // Sorted by (player, name). The names are owned.
    uint32_t control_count, control_capacity;
    struct web_event *queue, *stamped;
    uint32_t count, capacity, stamped_count, stamped_capacity;
    struct web_event *moves;
    uint32_t move_count, move_capacity;
    struct web_contact *contacts; // Sorted by (player, view).
    uint32_t contact_count, contact_capacity;
    uint64_t last_anchor;
    struct game_action *actions;
    struct game_pointer *pointers;
    struct game_message *messages;
    uint32_t action_capacity, pointer_capacity, message_capacity;
};

void web_inputs_drop(struct web_inputs *inputs);
bool web_event_size(const uint8_t *bytes, uint32_t available, uint32_t *length);
struct web_problem web_input_problem(const struct game_web *s);
struct web_problem web_argument_problem(const char *code, const uint8_t *bytes, uint32_t length);
struct web_control *web_control(struct web_inputs *inputs, uint8_t player, struct game_text name);
struct web_contact *web_contact(struct web_inputs *inputs, uint8_t player, uint32_t view, bool insert);
bool web_queue_event(struct web_inputs *inputs, const uint8_t *bytes, uint32_t length, uint64_t tick,
                     bool stamped, double stamp);
bool web_restore_event(struct web_inputs *inputs, const uint8_t *bytes, uint32_t length, uint64_t tick,
                       bool move);
bool web_release_saved(struct game_web *s, uint8_t *bytes, size_t length);
bool web_flush(struct game_web *s, double now, uint64_t remaining);
const char *web_input_tick(struct game_web *s, bool last);
#endif
