// game/core/src/input.rs and game/fixtures/plant-life/src/drawn.rs
#ifndef EXACT_SURFACE_PLANT_KEYBOARD_H
#define EXACT_SURFACE_PLANT_KEYBOARD_H
#include "../game-input.h"
#include "../hosted/codec.h"

// The composite movement keys occupy bits 0 through 3. The remaining keys
// follow action name order, as do the saved held and buffered lists.
static const struct game_text movement[] = {
    GAME_TEXT("KeyW"), GAME_TEXT("KeyS"), GAME_TEXT("KeyA"), GAME_TEXT("KeyD"),
};
static const struct {
    struct game_text code, name;
} shortcuts[] = {
    {GAME_TEXT("KeyE"), GAME_TEXT("act")},
    {GAME_TEXT("KeyC"), GAME_TEXT("closeup")},
    {GAME_TEXT("ArrowRight"), GAME_TEXT("east")},
    {GAME_TEXT("KeyF"), GAME_TEXT("feed")},
    {GAME_TEXT("Space"), GAME_TEXT("jump")},
    {GAME_TEXT("KeyV"), GAME_TEXT("look")},
    {GAME_TEXT("ArrowUp"), GAME_TEXT("north")},
    {GAME_TEXT("KeyZ"), GAME_TEXT("overview")},
    {GAME_TEXT("KeyR"), GAME_TEXT("refill")},
    {GAME_TEXT("KeyG"), GAME_TEXT("smooth")},
    {GAME_TEXT("ArrowDown"), GAME_TEXT("south")},
    {GAME_TEXT("KeyQ"), GAME_TEXT("water")},
    {GAME_TEXT("ArrowLeft"), GAME_TEXT("west")},
};

enum { ACTIONS = sizeof shortcuts / sizeof *shortcuts, MOVEMENT = sizeof movement / sizeof *movement };
static_assert(MOVEMENT == 4 && MOVEMENT + ACTIONS <= 32);

static inline uint32_t plant_key_bit(struct game_text code) {
    for (uint32_t i = 0; i < MOVEMENT; ++i)
        if (game_text_equal(movement[i], code))
            return 1u << i;
    for (uint32_t i = 0; i < ACTIONS; ++i)
        if (game_text_equal(shortcuts[i].code, code))
            return 1u << (i + MOVEMENT);
    return 0;
}

struct plant_keyboard {
    uint32_t held, buffered;
    uint64_t pressed_at[ACTIONS];
    float move[2];
    bool player, axis;
};

// Held device state is released on save or mount. The simulation retains
// the last admitted levels until its next tick, including across two saves.
static inline void plant_keys_tick(struct plant_keyboard *keys, const struct game_action *controls,
                                   uint64_t tick, bool moved) {
    keys->axis |= moved;
    keys->player |= keys->axis;
    keys->move[0] = controls[0].axis[0];
    keys->move[1] = controls[0].axis[1];
    keys->held = 0;
    for (uint32_t i = 0; i < ACTIONS; ++i) {
        const struct game_action *a = &controls[i + 1];
        uint32_t bit = 1u << i;
        keys->player |= a->held || a->pressed || a->released;
        if (a->held)
            keys->held |= bit;
        if (a->pressed) {
            keys->buffered |= bit;
            keys->pressed_at[i] = tick;
        } else if (tick - keys->pressed_at[i] > 60) {
            keys->buffered &= ~bit;
        }
    }
}

static inline bool plant_key_list(struct codec *c, struct plant_keyboard *keys, bool buffered) {
    uint32_t *mask = buffered ? &keys->buffered : &keys->held;
    uint32_t count = (uint32_t)bits(c, (uint32_t)__builtin_popcount(*mask), 4);
    if (count > ACTIONS)
        return false;
    uint32_t index = 0;
    for (uint32_t j = 0; j < count; ++j) {
        if (buffered)
            fixed(c, 0, 1);
        struct hosted_section name = {};
        if (!c->read) {
            while (index < ACTIONS && !(*mask & (1u << index)))
                ++index;
            if (index == ACTIONS)
                return false;
            name.bytes = (const uint8_t *)shortcuts[index].name.at;
            name.size = shortcuts[index].name.length;
        }
        section(c, &name);
        if (c->failed)
            return false;
        if (c->read) {
            struct game_text text = {(const char *)name.bytes, (uint32_t)name.size};
            while (index < ACTIONS && !game_text_equal(shortcuts[index].name, text))
                ++index;
            if (index == ACTIONS)
                return false;
            *mask |= 1u << index;
        }
        if (buffered)
            keys->pressed_at[index] = bits(c, keys->pressed_at[index], 8);
        ++index;
    }
    return !c->failed;
}

static inline bool plant_keyboard_codec(struct codec *c, struct plant_keyboard *keys) {
    if (c->read)
        *keys = (struct plant_keyboard){};
    uint64_t players = bits(c, keys->player, 4);
    if (players > 1)
        return false;
    keys->player = players == 1;
    if (keys->player) {
        fixed(c, 0, 1);
        if (!plant_key_list(c, keys, false))
            return false;
        uint64_t axes = bits(c, keys->axis, 4);
        if (axes > 1)
            return false;
        keys->axis = axes == 1;
        if (keys->axis) {
            fixed(c, 4, 4);
            literal(c, "move");
            number(c, &keys->move[0]);
            number(c, &keys->move[1]);
            if (!__builtin_isfinite(keys->move[0]) || !__builtin_isfinite(keys->move[1]))
                return false;
        }
    }
    fixed(c, 0, 4); // The outer queue carries undelivered posts and focus changes.
    if (!plant_key_list(c, keys, true))
        return false;
    fixed(c, 0, 4);
    return !c->failed && (!c->read || c->at == c->size);
}
#endif
