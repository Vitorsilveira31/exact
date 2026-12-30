// engine/core-plan/src/paint/hover.rs
#include "../core-plan.h"

// The look in a list at `mode`, or the first one when the list has none for it.
static struct hover_look_option look_pick(struct hover_look_list looks, uint8_t mode) {
    if (mode < looks.count)
        return (struct hover_look_option){true, looks.at[mode]};
    if (looks.count)
        return (struct hover_look_option){true, looks.at[0]};
    return (struct hover_look_option){};
}

static struct hover_colour_option colour_pair(struct u32_x2 pair) {
    return (struct hover_colour_option){true, {HOVER_COLOUR_PAIR, .pair = pair}};
}

static struct hover_colour_option colour_role(uint8_t role) {
    return (struct hover_colour_option){true, {HOVER_COLOUR_ROLE, .role = role}};
}

// f32::clamp keeps a NaN, which fmaxf and fminf would replace.
static float clamp_unit(float x) {
    if (x < 0.f)
        x = 0.f;
    if (x > 1.f)
        x = 1.f;
    return x;
}

// The plan and the binding that a literal's parser reads, for `paint_literal_declaration`.
struct looks_parse {
    const struct plan *p;
    struct bindings_row b;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
};

static struct computed_declaration_option looks_parse_value(void *context, const struct plan_value *v) {
    struct looks_parse *c = context;
    return c->parse(c->p, c->b, v);
}

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// hover.rs:21-28
struct hover_colour_option hover_colour_of(struct value_style_value ink) {
    switch (ink.kind) {
    case VALUE_STYLE_VALUE_COLOR:
        return colour_pair((struct u32_x2){{ink.color, ink.color}});
    case VALUE_STYLE_VALUE_COLOR_PAIR:
        return colour_pair(ink.color_pair);
    case VALUE_STYLE_VALUE_COLOR_ROLE:
        return colour_role(ink.color_role);
    default:
        return (struct hover_colour_option){};
    }
}

// hover.rs:57-67
struct hover_look_option hover_held_at(struct hover_held *self, const struct core_session *core, uint8_t mode) {
    if (self->dialed.count) {
        hover_held_fill(self, core_session_modes(core)->dials);
        return look_pick(self->filled.second, mode);
    }
    return look_pick(self->looks, mode);
}

// hover.rs:70-87
void hover_held_fill(struct hover_held *self, struct u64_list dials) {
    if (u64_list_equal(self->filled.first, dials))
        return;
    struct hover_look_list looks = hover_look_list_clone(self->looks);
    for (uint32_t mode = 0; mode < looks.count; mode++) {
        EACH (entry, self->dialed) {
            struct moded *moded = entry->second;
            if (!moded->by.count)
                continue;
            uint8_t by = moded->by.at[mode < moded->by.count ? mode : 0];
            EACH (dial, moded->dials) {
                if (dial->value != by)
                    continue;
                struct computed_declaration declared =
                    dials_dialed_fill(dial, &moded->values.at[dial->value], dials);
                hover_look_write(&looks.at[mode], entry->first, declared);
                break;
            }
        }
    }
    self->filled = (struct u64_list_hover_look_list_pair){u64_list_clone(dials), looks};
}

// hover.rs:98-158
struct looks_option looks_new(const struct plan *p,
                              struct computed_declaration_option (*parse)(const struct plan *,
                                                                          struct bindings_row,
                                                                          const struct plan_value *)) {
    if (!core_plan_hover_looks(p))
        return (struct looks_option){};
    struct u32_hover_held_map by_node = {};
    EACH (row, p->looks) {
        if ((row->state & 3) != 1)
            continue;
        struct u32_option row_owner = plan_look_owner(p, row);
        if (!row_owner.some)
            continue;
        uint32_t owner = row_owner.value;
        struct hover_look bare = {.owner = owner};
        struct hover_look_list looks = {};
        PUSH(&looks, bare);
        struct generated_style_id_option_moded_box_pair_list dialed = {};
        EACH (id, bindings_range_iter(row->bindings)) {
            struct bindings_row b = plan_binding(p, *id);
            struct plan_value_option value = computed_literal_value(p, b);
            struct computed_declaration_option declaration = {};
            if (value.some) {
                struct looks_parse parse_with = {p, b, parse};
                declaration = paint_literal_declaration(p, &value.value, paint_literal_token(p, &value.value),
                                                        looks_parse_value, &parse_with);
            }
            if (!declaration.some)
                continue;
            struct generated_style_id_option style = bindings_row_style_id(b);
            // Mode-dependent declarations give one look for each mode.
            if (declaration.value.kind == COMPUTED_DECLARATION_MODED) {
                struct moded *moded = declaration.value.moded;
                if (looks.count == 1) {
                    struct hover_look first = looks.at[0];
                    looks = (struct hover_look_list){};
                    for (uint32_t i = 0; i < moded->by.count; i++)
                        PUSH(&looks, first);
                }
                uint32_t n = looks.count < moded->by.count ? looks.count : moded->by.count;
                for (uint32_t i = 0; i < n; i++)
                    hover_look_write(&looks.at[i], style,
                                     computed_declaration_clone(&moded->values.at[moded->by.at[i]]));
                if (moded->dials.count)
                    PUSH(&dialed, ((struct generated_style_id_option_moded_box_pair){style, moded}));
                continue;
            }
            for (uint32_t i = 0; i < looks.count; i++)
                hover_look_write(&looks.at[i], style, computed_declaration_clone(&declaration.value));
        }
        // A node shows one look. The block of the node itself goes before one that names it.
        bool drawn = false;
        for (uint32_t i = 0; i < looks.count; i++)
            drawn |= !hover_look_equal(&looks.at[i], &bare);
        if (drawn && (owner == row->node || !u32_hover_held_map_has(by_node, row->node))) {
            struct hover_held held = {.looks = looks, .dialed = dialed};
            u32_hover_held_map_put(&by_node, row->node, held);
        }
    }
    bool inks = false;
    EACH (entry, by_node) {
        EACH (look, entry->value.looks)
            inks |= look->ink.some;
    }
    if (!by_node.count)
        return (struct looks_option){};
    return (struct looks_option){true, {by_node, inks}};
}

// hover.rs:162-174
struct u32_u8_value_style_value_option_triple_list looks_dials(const struct looks *self) {
    struct u32_u8_value_style_value_option_triple_list out = {};
    EACH (entry, self->by_node) {
        uint8_t set = 0;
        EACH (pair, entry->value.dialed) {
            EACH (dial, pair->second->dials)
                set |= dials_dialed_set(dial);
        }
        struct value_style_value_option ink = {};
        if (entry->value.looks.count)
            ink = entry->value.looks.at[0].ink;
        PUSH(&out, ((struct u32_u8_value_style_value_option_triple){entry->key, set, ink}));
    }
    return out;
}

// hover.rs:177-179
struct hover_look_option looks_of(const struct looks *self, uint32_t declaration, const struct core_session *core, const struct text_node *row) {
    struct hover_held *held = u32_hover_held_map_get(self->by_node, declaration);
    if (!held)
        return (struct hover_look_option){};
    return hover_held_at(held, core, hover_mode(core, row));
}

// hover.rs:184-212
struct hover_look_ref_hover_colour_pair_option looks_ink(const struct looks *self, const struct plan *p, const struct core_session *core, const struct text_node *row, struct u32_list sites) {
    if (!self->inks)
        return (struct hover_look_ref_hover_colour_pair_option){};
    EACH (site, sites) {
        struct hover_held *held = u32_hover_held_map_get(self->by_node, *site);
        const struct hover_look *look = held && held->looks.count ? &held->looks.at[0] : nullptr;
        if (look && look->ink.some) {
            // Each text reads a token in its own mode.
            struct value_style_value ink = look->ink.value;
            if (ink.kind == VALUE_STYLE_VALUE_MODE_COLOR) {
                struct value_style_value_option mode_ink =
                    modes_ink(core_session_modes(core), ink.mode_color.first, hover_mode(core, row));
                if (!mode_ink.some)
                    return (struct hover_look_ref_hover_colour_pair_option){};
                ink = mode_ink.value;
            }
            struct hover_colour_option colour = hover_colour_of(ink);
            if (!colour.some)
                return (struct hover_look_ref_hover_colour_pair_option){};
            return (struct hover_look_ref_hover_colour_pair_option){true, {look, colour.value}};
        }
        // A generated wrapper has no declaration in the plan.
        if (*site < p->nodes.count) {
            struct bindings_row_list bindings = sites_node_bindings(p, &p->nodes.at[*site]);
            EACH (b, bindings) {
                if (bindings_row_is_style(*b, GENERATED_STYLE_ID_TEXT_COLOR))
                    return (struct hover_look_ref_hover_colour_pair_option){};
            }
        }
    }
    return (struct hover_look_ref_hover_colour_pair_option){};
}

// hover.rs:216-224
uint8_t hover_mode(const struct core_session *core, const struct text_node *row) {
    return row->layout.some ? row->layout.value.mode : core_session_modes(core)->window;
}

// hover.rs:227-263
void hover_look_write(struct hover_look *self, struct generated_style_id_option id,
                      struct computed_declaration declaration) {
    if (declaration.kind == COMPUTED_DECLARATION_SET) {
        if (id.some && id.value == GENERATED_STYLE_ID_TEXT_COLOR)
            self->ink = (struct value_style_value_option){true, declaration.set};
        return;
    }
    if (declaration.kind == COMPUTED_DECLARATION_CLEAR) {
        // An initial value, which here undoes the element's own.
        if (id.some && id.value == GENERATED_STYLE_ID_BACKGROUND_COLOR)
            self->background = colour_pair((struct u32_x2){});
        else if (id.some && id.value == GENERATED_STYLE_ID_OPACITY)
            self->opacity = (struct f32_option){true, 1.f};
        else if (id.some && id.value == GENERATED_STYLE_ID_SCALE)
            self->scale = (struct f32_x2_option){true, {{1.f, 1.f}}};
        return;
    }
    if (declaration.kind != COMPUTED_DECLARATION_PAINT)
        return;
    struct paint_op op = declaration.paint;
    struct hover_colour_option colour = {};
    switch (op.value.kind) {
    case PAINT_VALUE_PAIR:
        colour = colour_pair(op.value.pair);
        break;
    case PAINT_VALUE_ACCENT:
        colour = colour_pair(op.value.accent);
        break;
    case PAINT_VALUE_ROLE:
        colour = colour_role(op.value.role);
        break;
    case PAINT_VALUE_CURRENT:
        colour = (struct hover_colour_option){true, {.kind = HOVER_COLOUR_CURRENT}};
        break;
    default:
        break;
    }
    if (op.field.kind == PAINT_FIELD_BACKGROUND) {
        self->background = colour;
    } else if (op.field.kind == PAINT_FIELD_BORDER && op.field.border <= 3) {
        self->borders.at[op.field.border] = colour;
    } else if (op.field.kind == PAINT_FIELD_OPACITY && op.value.kind == PAINT_VALUE_OPACITY) {
        self->opacity = (struct f32_option){true, clamp_unit(bits_float(op.value.opacity))};
    } else if (op.field.kind == PAINT_FIELD_SCALE && op.value.kind == PAINT_VALUE_PAIR) {
        struct u32_x2 bits = op.value.pair;
        self->scale = (struct f32_x2_option){true, {{bits_float(bits.at[0]), bits_float(bits.at[1])}}};
    }
}
#endif
