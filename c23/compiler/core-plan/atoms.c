// engine/core-plan/src/atoms.rs
#include "shared.h"

// AtomLink::NONE: a product with no declaration of its own.
struct atom_room_option atoms_none_room(struct slice kind, struct slice name) {
    (void)kind;
    (void)name;
    return (struct atom_room_option){};
}

struct atom_paint_option atoms_none_paint(const struct plan *plan, struct slice kind, struct slice name) {
    (void)plan;
    (void)kind;
    (void)name;
    return (struct atom_paint_option){};
}

struct u32_x2_option atoms_none_colour(const struct plan *plan, struct slice text) {
    (void)plan;
    return computed_colour_text(text);
}

// atoms.rs:46-50
const struct atom_link ATOM_LINK_NONE = {
    .room = atoms_none_room,
    .paint = atoms_none_paint,
    .colour = atoms_none_colour,
};

#if EXACT_INLINE_ATOMS
// atoms.rs:57-90
struct slice_option atoms_faces_json(const struct plan_value *value) {
    if (value->kind != PLAN_VALUE_LIST)
        return (struct slice_option){};
    struct builder json = {};
    put(&json, TEXT("["));
    EACH (face, value->list) {
        if (face->kind != PLAN_VALUE_RECORD || face->record.count != ATOM_FACE_FIELDS.count)
            return (struct slice_option){};
        put(&json, json.length > 1 ? TEXT(",{") : TEXT("{"));
        bool first = true;
        for (uint32_t i = 0; i < ATOM_FACE_FIELDS.count; i++) {
            struct slice_option text = plan_value_as_str(&face->record.at[i]);
            if (!text.some)
                return (struct slice_option){};
            if (!text.value.length)
                continue;
            if (!first)
                put_byte(&json, ',');
            first = false;
            value_quote_json(ATOM_FACE_FIELDS.at[i], &json);
            put_byte(&json, ':');
            value_quote_json(text.value, &json);
        }
        put_byte(&json, '}');
    }
    put_byte(&json, ']');
    return (struct slice_option){true, built(&json)};
}
#endif
