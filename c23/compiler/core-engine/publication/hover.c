// engine/core-engine/src/publication/hover.rs
#include "../core-engine.h"

#if (EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)) && !EXACT_NO_SCENE_COLOURS
// hover.rs:16-16
const struct u32_x2_u32_pair CANVAS_TEXT = {{{0, 0}}, COLOUR_ROLE_CANVAS_TEXT};
#endif

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// hover.rs:19-25
struct u32_x2_u32_pair hover_resolve(struct hover_colour colour, struct u32_x2_u32_pair own) {
    if (colour.kind == HOVER_COLOUR_PAIR)
        return (struct u32_x2_u32_pair){colour.pair, 0};
    if (colour.kind == HOVER_COLOUR_ROLE)
        return (struct u32_x2_u32_pair){{{0, 0}}, colour.role};
    return own;
}
#endif

// The declarations of the boxes from `id` up to the root, in that order; a box without a site gives
// `u32::MAX`.
static struct u32_list hover_sites(struct publication_sites *self, const struct core_session *core,
                                   struct slot_id id) {
    struct u32_list out = {};
    struct slot_id_option at = {true, id};
    while (at.some) {
        struct scene_kind_sites_site_pair_option site = publication_sites_site(self, core, at.value);
        PUSH(&out, site.some ? site.value.second.declaration : UINT32_MAX);
        struct layout_output_option layout = core_session_layout_output(core, at.value);
        at = layout.some ? layout.value.parent : (struct slot_id_option){};
    }
    return out;
}

// The position of the box with declaration `owner` among `sites`.
static struct u32_option hover_distance(const struct u32_list *sites, uint32_t owner) {
    for (uint32_t i = 0; i < sites->count; i++)
        if (sites->at[i] == owner)
            return (struct u32_option){true, i};
    return (struct u32_option){};
}

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// hover.rs:28-116
struct hover_feedback_option publication_sites_hover_row(struct publication_sites *self, const struct looks *looks, const struct core_session *core, const struct text_node *row, struct sites_site site, uint32_t node, const struct paint_inputs *paint) {
    struct u32_list sites = hover_sites(self, core, row->id);
    bool has_look = false;
    struct hover_look look = {};
    uint32_t look_up = 0;
    struct hover_look_option of = looks_of(looks, site.declaration, core, row);
    if (of.some) {
        struct u32_option up = hover_distance(&sites, of.value.owner);
        if (up.some) {
            has_look = true;
            look = of.value;
            look_up = up.value;
        }
    }
    bool has_ink = false;
    uint32_t ink_up = 0;
    struct hover_colour ink = {};
    struct hover_look_ref_hover_colour_pair_option ink_look = looks_ink(looks, self->plan, core, row, sites);
    if (ink_look.some) {
        struct u32_option up = hover_distance(&sites, ink_look.value.first->owner);
        if (up.some) {
            has_ink = true;
            ink_up = up.value;
            ink = ink_look.value.second;
        }
    }
    if (!has_look && !has_ink)
        return (struct hover_feedback_option){};
    struct hover_feedback out = {.node = node, .opacity = 1.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    if (has_ink) {
        out.flags = HAS_INK;
        out.ink_up = ink_up;
        struct u32_x2_u32_pair resolved = hover_resolve(ink, CANVAS_TEXT);
        out.ink_light = resolved.first.at[0];
        out.ink_dark = resolved.first.at[1];
        out.roles |= resolved.second << 8;
        // A border without a colour of its own is drawn in the text's.
        for (uint32_t side = 0; side < 4; side++)
            if (!paint || (!paint->borders.at[side].some && paint->roles.at[side + 1] == 0))
                out.flags |= (uint32_t)1 << (INK_SIDE_SHIFT + side);
    }
    if (!has_look)
        return (struct hover_feedback_option){true, out};
    out.up = look_up;
    if (look.opacity.some) {
        out.flags |= HOVER_FLAG_HAS_OPACITY;
        out.opacity = look.opacity.value;
    }
    if (look.scale.some) {
        out.flags |= HOVER_FLAG_HAS_SCALE;
        out.scale_x = look.scale.value.at[0];
        out.scale_y = look.scale.value.at[1];
    }
    struct u32_x2_u32_pair own = CANVAS_TEXT;
    if (row->layout.some && text_presentation_colour(row->layout.value.text)) {
        const struct layout_output *l = &row->layout.value;
        uint32_t role = text_presentation_role_ink(l->text) ? l->color : 0;
        own = (struct u32_x2_u32_pair){text_presentation_ink(l->text, l->color, l->dark), role};
    }
    if (look.background.some) {
        struct u32_x2_u32_pair resolved = hover_resolve(look.background.value, own);
        out.flags |= HOVER_FLAG_HAS_BG;
        out.bg_light = resolved.first.at[0];
        out.bg_dark = resolved.first.at[1];
        out.roles |= resolved.second;
    }
    uint32_t *lights[4] = {&out.top_light, &out.right_light, &out.bottom_light, &out.left_light};
    uint32_t *darks[4] = {&out.top_dark, &out.right_dark, &out.bottom_dark, &out.left_dark};
    for (uint32_t side = 0; side < 4; side++) {
        struct hover_colour_option colour = look.borders.at[side];
        if (!colour.some)
            continue;
        uint32_t follows = INK_SIDE_SHIFT + side;
        out.flags &= ~((uint32_t)1 << follows);
        if (colour.value.kind == HOVER_COLOUR_CURRENT && has_ink) {
            out.flags |= (uint32_t)1 << follows;
            continue;
        }
        struct u32_x2_u32_pair resolved = hover_resolve(colour.value, own);
        *lights[side] = resolved.first.at[0];
        *darks[side] = resolved.first.at[1];
        out.flags |= (uint32_t)1 << (HAS_SIDE_SHIFT + side);
        out.border_roles |= resolved.second << (8 * side);
    }
    return (struct hover_feedback_option){true, out};
}
#endif
