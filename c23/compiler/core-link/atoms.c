// engine/core-link/src/atoms.rs
#include "core-link.h"

// Whether a node carries `atomFaces`, and sits inside a `text` in the mounts.
static bool atoms_nested_in_text(const struct plan *plan, const struct mounts_mounts *mounts,
                                 const struct nodes_row *node) {
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    bool faces = false;
    EACH (b, bindings)
        faces |= bindings_row_is_prop(*b, GENERATED_PROP_ID_ATOM_FACES);
    if (!faces)
        return false;
    struct u32_list ancestors = mounts_mounts_ancestors(mounts, node);
    EACH (id, ancestors)
        if (plan_node(plan, *id).node_type == GENERATED_NODE_TYPE_TEXT)
            return true;
    return false;
}

// atoms.rs:25-47
bool atoms_check_canvas_atoms(const struct plan *plan, bool tier2, struct slice *error) {
    if (!core_plan_atom_faces(plan))
        return true;
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    bool nested = false;
    EACH (node, plan->nodes)
        if (atoms_nested_in_text(plan, &mounts, node)) {
            nested = true;
            break;
        }
    if (core_plan_field_atoms(plan)) {
        *error =
            TEXT("prop.atomFaces: Android draws atoms in a `text`, not in a `textarea`. Remove `atoms` and "
                 "`atomFaces` from the field.");
        return false;
    }
    if (nested) {
        *error = TEXT(
            "prop.atomFaces: Android draws atoms in a `text` that is not inside another. Move it out, or "
            "remove `atoms` and `atomFaces`.");
        return false;
    }
    if (tier2) {
        *error =
            TEXT("prop.atomFaces: Tier-2 text cannot draw them. Remove them, or the styles that need Tier-2 "
                 "text.");
        return false;
    }
    return true;
}

// The length of one row field in px or em, as `[px, 0]` or `[0, em]`. Rust's `f32::min` ignores NaN and
// caps the value at `f32::MAX`, which `fminf` does too.
static bool atoms_read_length(struct slice text, struct slice unit, float *out) {
    struct slice number = {};
    float n = 0;
    if (!slice_strip_suffix(text, unit, &number) || !slice_f32(number, &n))
        return false;
    *out = fminf(n, FLT_MAX);
    return true;
}

static struct f32_x2_option atoms_length(const struct json *row, struct slice key) {
    struct slice text = {};
    const struct json *value = json_get(row, key);
    if (!value || !json_is_text(value, &text))
        return (struct f32_x2_option){};
    float n = 0;
    if (atoms_read_length(text, TEXT("px"), &n))
        return (struct f32_x2_option){true, {{n, 0}}};
    if (atoms_read_length(text, TEXT("em"), &n))
        return (struct f32_x2_option){true, {{0, n}}};
    return (struct f32_x2_option){};
}

// A border's width; a value that is not a number is 0.
static float atoms_border(const struct json *row) {
    double width = 0;
    const struct json *value = json_get(row, TEXT("border"));
    if (value)
        json_is_f64(value, &width);
    return (float)fmin(width, FLT_MAX);
}

// atoms.rs:51-65
struct atom_room atoms_room(const struct json *row) {
    return (struct atom_room){
        .padding = atoms_length(row, TEXT("padding")),
        .icon = atoms_length(row, TEXT("iconSize")),
        .gap = atoms_length(row, TEXT("gap")),
        .border = atoms_border(row),
    };
}

// The colour of one paint field, when the style has it. Its error is the decoration's.
static bool atoms_colour(const struct plan *plan, const struct style_props *style, enum generated_style_id id,
                         struct slice owner, struct color_value value, struct u32_x2_option *out,
                         struct slice *error) {
    *out = (struct u32_x2_option){};
    if (!style_mask_has(style->mask, id))
        return true;
    struct u32_x2 pair = {};
    if (!decorations_pair(plan, owner, value, &pair, error))
        return false;
    *out = (struct u32_x2_option){true, pair};
    return true;
}

// atoms.rs:67-109
bool atoms_paint(const struct plan *plan, struct slice name, const struct style_table *styles,
                 struct atom_paint *out, struct slice *error) {
    const struct style_props *style = slice_style_props_map_get(styles->value, name);
    if (!style) {
        *out = (struct atom_paint){};
        return true;
    }
    struct slice owner = format("atom {}", name);
    const struct ordinary_rows *rows = style_props_deref(style);
    if (style_mask_has(style->mask, GENERATED_STYLE_ID_OUTLINE_WIDTH)
        && rare_deref(&rows->rare)->outline_width > 0) {
        *error = format("A native text cannot draw an atom's `outline`. Use `border` in `{}`.", owner);
        return false;
    }
    struct u32_x2_option ink = {};
    if (!atoms_colour(plan, style, GENERATED_STYLE_ID_TEXT_COLOR, owner, rows->text_color, &ink, error))
        return false;
    struct u32_x2_option fill = {};
    if (rows->background_color.some) {
        if (!atoms_colour(plan, style, GENERATED_STYLE_ID_BACKGROUND_COLOR, owner,
                          rows->background_color.value, &fill, error))
            return false;
    } else if (style_mask_has(style->mask, GENERATED_STYLE_ID_BACKGROUND_COLOR)) {
        *error = format(
            "A pill filled with `currentcolor` hides its label. Use another `background-color` in `{}`.",
            owner);
        return false;
    }
    // A border without a colour of its own, as with `currentcolor`, takes the pill's ink.
    const struct cold_rows *cold = cold_deref(&rows->cold);
    struct u32_x2_option border = {};
    if (cold->border_color_top.some
        && !atoms_colour(plan, style, GENERATED_STYLE_ID_BORDER_COLOR_TOP, owner,
                         cold->border_color_top.value, &border, error))
        return false;
    struct f32_option radius = {};
    if (rows->border_radius_top_left.kind == DIMENSION_POINTS
        && style_mask_has(style->mask, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT))
        radius = (struct f32_option){true, fminf(rows->border_radius_top_left.points, FLT_MAX)};
    *out = (struct atom_paint){
        .ink = ink,
        .fill = fill,
        .border = border,
        .radius = radius,
        .underline = rows->text_decoration_line == TEXT_DECORATION_LINE_UNDERLINE,
    };
    return true;
}

#if EXACT_CORE_DYNAMIC && EXACT_INLINE_ATOMS
// atoms.rs:113-129
// The row of `kinds` that names `name`, measured.
static struct atom_room_option opened_room(struct slice kinds, struct slice name) {
    struct json rows = {};
    struct slice error = {};
    if (!json_parse(kinds, &rows, &error))
        return (struct atom_room_option){};
    struct json_list *list = json_is_array(&rows);
    if (!list)
        return (struct atom_room_option){};
    EACH (row, *list) {
        const struct json *label = json_get(row, TEXT("name"));
        struct slice text = {};
        if (label && json_is_text(label, &text) && slice_equal(text, name))
            return (struct atom_room_option){true, atoms_room(row)};
    }
    return (struct atom_room_option){};
}

static struct atom_paint_option opened_paint(const struct plan *plan, struct slice styles,
                                             struct slice name) {
    struct declaration_scope profiles = style_bind_profiles(plan);
    struct theme_scope theme = theme_batch_bind(plan);
    struct style_table decoded = {};
    struct slice error = {};
    struct atom_paint paint = {};
    struct atom_paint_option result = {};
    if (decorations_decode(plan, TEXT("atom"), styles, &decoded, &error)
        && atoms_paint(plan, name, &decoded, &paint, &error))
        result = (struct atom_paint_option){true, paint};
    theme_scope_drop(&theme);
    declaration_scope_drop(&profiles);
    return result;
}

static struct u32_x2_option opened_colour(const struct plan *plan, struct slice text) {
    struct slice_u32_x2_pair_list pairs = style_theme_pairs(plan);
    EACH (pair, pairs)
        if (slice_equal(pair->first, text))
            return (struct u32_x2_option){true, pair->second};
    return computed_colour_text(text);
}

const struct atom_link OPENED = {
    .room = opened_room,
    .paint = opened_paint,
    .colour = opened_colour,
};
#endif
