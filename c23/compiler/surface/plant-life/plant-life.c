// game/fixtures/plant-life/src/lib.rs
#include "internal.h"

uint32_t plant_u32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint64_t u64(const uint8_t *bytes) {
    return (uint64_t)plant_u32(bytes + 4) << 32 | plant_u32(bytes);
}

// Data encodes a four-byte variant tag, then the exact fields of that variant.
// Entity writes index followed by generation, in little-endian order.
bool plant_decode_command(const struct game_message *message, struct plant_command *out) {
    if (!message->payload || message->size < 4)
        return false;
    uint32_t tag = plant_u32(message->payload);
    if (tag > PLANT_CMD_AWAY)
        return false;
    struct plant_command command = {.kind = (enum plant_command_kind)tag};
    const uint8_t *arg = message->payload + 4;
    switch (command.kind) {
    case PLANT_CMD_BUY:
    case PLANT_CMD_HOLD:
        if (message->size != 5)
            return false;
        command.crop = *arg;
        break;
    case PLANT_CMD_SELL:
    case PLANT_CMD_COMPOST:
        if (message->size != 12)
            return false;
        command.fruit = u64(arg);
        break;
    case PLANT_CMD_AWAY:
        if (message->size != 12)
            return false;
        command.ticks = u64(arg);
        break;
    default:
        if (message->size != 4)
            return false;
        break;
    }
    *out = command;
    return true;
}

static void deliver(struct plant_world *w, const struct game_message *message) {
    struct plant_command command = {};
    if (game_text_equal(message->topic, GAME_TEXT("plant-life.away"))) {
        if (message->payload && message->size == 8) {
            uint64_t ms = u64(message->payload);
            if (ms <= UINT64_MAX / PLANT_HZ) {
                command.kind = PLANT_CMD_AWAY;
                command.ticks = ms * PLANT_HZ / 1000;
                plant_apply(w, command);
                return;
            }
        }
    } else if (game_text_equal(message->topic, GAME_TEXT("plant-life.command"))) {
        if (plant_decode_command(message, &command)) {
            plant_apply(w, command);
            return;
        }
    } else {
        return;
    }
    plant_emit_note(w, (struct plant_note){.what = PLANT_WHAT_UNREADABLE});
}

const struct game_action *plant_action(const struct game_input *input, struct game_text name) {
    for (uint32_t i = 0; i < input->action_count; ++i) {
        const struct game_action *a = &input->actions[i];
        if (a->player == 0 && game_text_equal(a->name, name))
            return a;
    }
    return nullptr;
}

static bool pressed(const struct game_input *input, struct game_text name) {
    const struct game_action *action = plant_action(input, name);
    return action && action->pressed;
}

static float held(const struct game_input *input, struct game_text name) {
    const struct game_action *action = plant_action(input, name);
    return action && action->held ? 1.0f : 0.0f;
}

bool plant_tick(struct plant_world *w, const struct game_input *input) {
    if (!w || w->failed || !input || input->tick != w->tick || w->tick == UINT64_MAX
        || (input->action_count && !input->actions) || (input->message_count && !input->messages))
        return false;
    for (uint32_t i = 0; i < input->action_count; ++i)
        if (input->actions[i].name.length && !input->actions[i].name.at)
            return false;
    for (uint32_t i = 0; i < input->message_count; ++i) {
        const struct game_message *message = &input->messages[i];
        if ((message->topic.length && !message->topic.at) || (message->size && !message->payload))
            return false;
    }
    for (size_t i = 0; i < sizeof w->cue_counts / sizeof *w->cue_counts; ++i)
        w->cue_counts[i] = 0;
    plant_run_due(w, plant_now(w));
    for (uint32_t i = 0; i < input->message_count && !w->failed; ++i)
        deliver(w, &input->messages[i]);
    if (w->failed)
        return false;
    const struct game_action *move = plant_action(input, GAME_TEXT("move"));
    float x = move ? move->axis[0] : 0.0f;
    float y = move ? move->axis[1] : 0.0f;
    x += held(input, GAME_TEXT("east"));
    x -= held(input, GAME_TEXT("west"));
    y += held(input, GAME_TEXT("north"));
    y -= held(input, GAME_TEXT("south"));
    plant_walk(w, x, y, pressed(input, GAME_TEXT("jump")));
    static const struct {
        struct game_text action;
        enum plant_command_kind command;
    } actions[] = {
        {GAME_TEXT("act"), PLANT_CMD_ACT},
        {GAME_TEXT("water"), PLANT_CMD_WATER},
        {GAME_TEXT("refill"), PLANT_CMD_REFILL},
        {GAME_TEXT("feed"), PLANT_CMD_FEED},
    };
    for (size_t i = 0; i < sizeof actions / sizeof *actions && !w->failed; ++i)
        if (pressed(input, actions[i].action))
            plant_apply(w, (struct plant_command){.kind = actions[i].command});
    if (!w->failed)
        plant_contract_tick(w, input);
    if (w->failed || plant_now(w) == UINT64_MAX)
        return false;
    ++w->tick;
    return true;
}
