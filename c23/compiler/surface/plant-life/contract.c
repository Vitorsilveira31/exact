// game/fixtures/plant-life/src/{contract_hud,drawn,picture}.rs
#include "contract.h"
#include "internal.h"

struct game_text plant_look_name(uint8_t look) {
    static const struct game_text names[] = {
        GAME_TEXT("Art pass"), GAME_TEXT("Golden hour"), GAME_TEXT("Storybook"), GAME_TEXT("Classic"),
    };
    return names[look % 4];
}

static bool number(struct game_text word, uint64_t max, uint64_t *out) {
    uint32_t i = word.length && word.at[0] == '+' ? 1 : 0;
    if (i == word.length)
        return false;
    uint64_t value = 0;
    for (; i < word.length; ++i) {
        unsigned digit = (unsigned)(word.at[i] - '0');
        if (digit > 9 || value > (max - digit) / 10)
            return false;
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

// Each command is one or two words. Reject trailing arguments before changing
// any state, including view choices and the duration of an absence.
static bool split(struct game_text text, struct game_text *head, struct game_text *argument) {
    uint32_t cursor = 0, start = 0, count = 0;
    bool word = false;
    while (cursor < text.length) {
        uint32_t at = cursor, scalar;
        if (!game_next_scalar(text, &cursor, &scalar))
            return false;
        if (game_space(scalar)) {
            word = false;
            continue;
        }
        if (!word) {
            if (++count > 2)
                return false;
            start = at;
            word = true;
        }
        struct game_text *part = count == 1 ? head : argument;
        *part = (struct game_text){text.at + start, cursor - start};
    }
    return count != 0;
}

bool plant_parse_say(struct game_text text, struct plant_say *out) {
    static const struct {
        struct game_text name;
        enum plant_say_kind kind;
        uint64_t max;
    } commands[] = {
        {GAME_TEXT("act"), PLANT_SAY_ACT, 0},
        {GAME_TEXT("water"), PLANT_SAY_WATER, 0},
        {GAME_TEXT("refill"), PLANT_SAY_REFILL, 0},
        {GAME_TEXT("feed"), PLANT_SAY_FEED, 0},
        {GAME_TEXT("jump"), PLANT_SAY_JUMP, 0},
        {GAME_TEXT("buy"), PLANT_SAY_BUY, PLANT_KINDS - 1},
        {GAME_TEXT("hold"), PLANT_SAY_HOLD, PLANT_KINDS - 1},
        {GAME_TEXT("sell"), PLANT_SAY_SELL, UINT32_MAX},
        {GAME_TEXT("sell_all"), PLANT_SAY_SELL_ALL, 0},
        {GAME_TEXT("compost"), PLANT_SAY_COMPOST, UINT32_MAX},
        {GAME_TEXT("deliver"), PLANT_SAY_DELIVER, 0},
        {GAME_TEXT("harvest_all"), PLANT_SAY_HARVEST_ALL, 0},
        {GAME_TEXT("expand"), PLANT_SAY_EXPAND, 0},
        {GAME_TEXT("away"), PLANT_SAY_AWAY_SECONDS, UINT64_MAX},
        {GAME_TEXT("page"), PLANT_SAY_PAGE, UINT32_MAX},
        {GAME_TEXT("look"), PLANT_SAY_LOOK, UINT8_MAX},
        {GAME_TEXT("closeup"), PLANT_SAY_CLOSEUP, 0},
        {GAME_TEXT("overview"), PLANT_SAY_OVERVIEW, 0},
        {GAME_TEXT("smooth"), PLANT_SAY_SMOOTH, 0},
    };
    if (!text.at)
        return false;
    struct plant_say action = {};
    struct game_text body = game_read_origin(text, &action.origin);
    struct game_text head = {}, arg = {};
    if (!split(body, &head, &arg))
        return false;
    for (size_t i = 0; i < sizeof commands / sizeof *commands; ++i) {
        if (!game_text_equal(head, commands[i].name))
            continue;
        action.kind = commands[i].kind;
        if (action.kind == PLANT_SAY_LOOK && (!arg.length || game_text_equal(arg, GAME_TEXT("next")))) {
            action.kind = PLANT_SAY_LOOK_NEXT;
        } else if (commands[i].max) {
            if (!number(arg, commands[i].max, &action.value))
                return false;
            if (action.kind == PLANT_SAY_LOOK)
                action.value %= 4;
        } else if (arg.length) {
            return false;
        }
        *out = action;
        return true;
    }
    return false;
}

// A first page choice owns an entity even for page zero. A style owns one
// only after it first leaves the default, and keeps it if it later returns.
static void choose(struct plant_world *w, uint32_t first, bool overview, bool smooth) {
    struct plant_shown *shown = &w->shown;
    if (shown->entity == PLANT_NONE)
        shown->entity = plant_spawn(w, PLANT_SLOT_SHOWN);
    else if (shown->first != first || shown->overview != overview || shown->smooth != smooth)
        plant_dirty(w, shown->entity);
    shown->first = first;
    shown->overview = overview;
    shown->smooth = smooth;
}

static void style(struct plant_world *w, uint8_t look, bool closeup) {
    struct plant_style *next = &w->style;
    look %= 4;
    if (next->look == look && next->closeup == closeup)
        return;
    if (next->entity == PLANT_NONE)
        next->entity = plant_spawn(w, PLANT_SLOT_STYLE);
    else
        plant_dirty(w, next->entity);
    next->look = look;
    next->closeup = closeup;
}

static void toggle_overview(struct plant_world *w) {
    choose(w, w->shown.first, !w->shown.overview, w->shown.smooth);
    style(w, w->style.look, false);
}

static void toggle_closeup(struct plant_world *w) {
    style(w, w->style.look, !w->style.closeup);
    choose(w, w->shown.first, false, w->shown.smooth);
}

static void bag_action(struct plant_world *w, enum plant_command_kind kind, uint32_t serial) {
    for (uint32_t i = w->count; i > 0; --i) {
        const struct plant_slot *slot = &w->slots[i - 1];
        if (slot->kind == PLANT_SLOT_BAGGED && slot->bagged.serial == serial) {
            plant_apply(w, (struct plant_command){.kind = kind, .fruit = slot->id});
            return;
        }
    }
}

bool plant_apply_say(struct plant_world *w, struct game_text text) {
    struct plant_say say;
    if (!plant_parse_say(text, &say))
        return false;
    switch (say.kind) {
    case PLANT_SAY_ACT: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_ACT}); break;
    case PLANT_SAY_WATER: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_WATER}); break;
    case PLANT_SAY_REFILL: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_REFILL}); break;
    case PLANT_SAY_FEED: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_FEED}); break;
    case PLANT_SAY_JUMP: plant_walk(w, 0.0f, 0.0f, true); break;
    case PLANT_SAY_BUY:
        plant_apply(w, (struct plant_command){.kind = PLANT_CMD_BUY, .crop = (uint8_t)say.value});
        break;
    case PLANT_SAY_HOLD:
        plant_apply(w, (struct plant_command){.kind = PLANT_CMD_HOLD, .crop = (uint8_t)say.value});
        break;
    case PLANT_SAY_SELL: bag_action(w, PLANT_CMD_SELL, (uint32_t)say.value); break;
    case PLANT_SAY_SELL_ALL: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_SELL_ALL}); break;
    case PLANT_SAY_COMPOST: bag_action(w, PLANT_CMD_COMPOST, (uint32_t)say.value); break;
    case PLANT_SAY_DELIVER: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_DELIVER}); break;
    case PLANT_SAY_HARVEST_ALL: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_HARVEST_ALL}); break;
    case PLANT_SAY_EXPAND: plant_apply(w, (struct plant_command){.kind = PLANT_CMD_EXPAND}); break;
    case PLANT_SAY_AWAY_SECONDS: {
        uint64_t ticks = say.value > PLANT_MAX_AWAY / PLANT_HZ ? PLANT_MAX_AWAY : say.value * PLANT_HZ;
        plant_apply(w, (struct plant_command){.kind = PLANT_CMD_AWAY, .ticks = ticks});
        break;
    }
    case PLANT_SAY_PAGE: choose(w, (uint32_t)say.value, w->shown.overview, w->shown.smooth); break;
    case PLANT_SAY_LOOK: style(w, (uint8_t)say.value, w->style.closeup); break;
    case PLANT_SAY_LOOK_NEXT: style(w, w->style.look + 1, w->style.closeup); break;
    case PLANT_SAY_CLOSEUP: toggle_closeup(w); break;
    case PLANT_SAY_OVERVIEW: toggle_overview(w); break;
    case PLANT_SAY_SMOOTH: choose(w, w->shown.first, w->shown.overview, !w->shown.smooth); break;
    }
    return true;
}

static void refused(struct plant_world *w, struct game_text text) {
    if (w->failed)
        return;
    struct game_text prefix = GAME_TEXT("Unknown command: ");
    text = game_text_trim(text);
    if (text.length > UINT32_MAX - prefix.length) {
        w->failed = true;
        return;
    }
    uint32_t length = prefix.length + text.length;
    char *bytes = (char *)plant_scratch(w, 1 + (length - 1) / sizeof(plant_entity));
    if (!bytes)
        return;
    for (uint32_t i = 0; i < prefix.length; ++i)
        bytes[i] = prefix.at[i];
    for (uint32_t i = 0; i < text.length; ++i)
        bytes[i + prefix.length] = text.at[i];
    struct plant_cue cue = {.kind = PLANT_CUE_SAY_REFUSED, .entity = PLANT_NONE, .refusal = {bytes, length}};
    plant_publish_cue(w, &cue);
}

void plant_update_light(struct plant_world *w, uint64_t tick_offset) {
    uint64_t now = plant_now(w);
    if (UINT64_MAX - now < tick_offset) {
        w->failed = true;
        return;
    }
    float dark = 1.0f;
    if (w->weather.sky != PLANT_SKY_STORM) {
        uint64_t day = plant_seconds(PLANT_DAY_S);
        float fraction = (float)(((now + tick_offset) % day + day / 12) % day) / (float)day;
        float d = (float)(uint32_t)(fraction * 3600.0f) / 3600.0f;
        float daylight = game_sin(d * 0x1.921fb6p+2f) * 4.0f;
        dark = 1.0f - (daylight < 0.0f ? 0.0f : daylight > 1.0f ? 1.0f : daylight);
    }
    uint8_t step = (uint8_t)game_round(dark * 4.0f);
    if (w->light.size != w->plots.size || w->light.step != step) {
        w->light = (struct plant_light){.size = w->plots.size, .step = step};
        plant_dirty(w, plant_gardener_entity(w));
    }
}

static bool pressed(const struct game_input *input, struct game_text name) {
    const struct game_action *action = plant_action(input, name);
    return action && action->pressed;
}

void plant_contract_tick(struct plant_world *w, const struct game_input *input) {
    // Drawn processes each channel as a group before ContractWindowed applies
    // the HUD's text commands, regardless of the order the topics arrived in.
    for (uint32_t i = 0; i < input->message_count && !w->failed; ++i) {
        const struct game_message *m = &input->messages[i];
        if (game_text_equal(m->topic, GAME_TEXT("plant-life.page")) && m->size == 4)
            choose(w, plant_u32(m->payload), w->shown.overview, w->shown.smooth);
    }
    for (uint32_t i = 0; i < input->message_count && !w->failed; ++i) {
        const struct game_message *m = &input->messages[i];
        if (game_text_equal(m->topic, GAME_TEXT("plant-life.style")) && m->size == 2 && m->payload[1] <= 1) {
            bool closeup = m->payload[1] != 0;
            style(w, m->payload[0], closeup);
            if (closeup)
                choose(w, w->shown.first, false, w->shown.smooth);
        }
    }
    if (w->failed)
        return;
    if (pressed(input, GAME_TEXT("overview")))
        toggle_overview(w);
    if (pressed(input, GAME_TEXT("look")))
        style(w, w->style.look + 1, w->style.closeup);
    if (pressed(input, GAME_TEXT("closeup")))
        toggle_closeup(w);
    plant_update_light(w, 1);
    if (pressed(input, GAME_TEXT("smooth")))
        choose(w, w->shown.first, w->shown.overview, !w->shown.smooth);
    for (uint32_t i = 0; i < input->message_count && !w->failed; ++i) {
        const struct game_message *m = &input->messages[i];
        struct game_text text;
        if (game_text_equal(m->topic, PLANT_SAY_TOPIC) && game_message_text(m, &text) && !plant_apply_say(w, text))
            refused(w, text);
    }
}
