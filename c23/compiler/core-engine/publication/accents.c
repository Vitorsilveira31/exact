// engine/core-engine/src/publication/accents.rs
#include "../core-engine.h"

static struct u32_x2_option publication_sites_nearest_accent(struct publication_sites *self,
                                                             struct accents *accents,
                                                             const struct core_plan_paint_reader *core,
                                                             struct slot_id at);
static struct scope_color_option publication_sites_own_accent(struct publication_sites *self,
                                                              struct accents *accents,
                                                              const struct core_plan_paint_reader *core,
                                                              const struct text_node *row);

// accents.rs:27-42
struct accents_option accents_new(const struct plan *plan, struct core_plan_links links) {
    struct accent_pair_reader pairs = core_plan_links_accent_pairs(&links);
    if (!pairs.call)
        return (struct accents_option){};
    struct u32_list scopes = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        struct u32_list bindings = bindings_range_iter(plan->nodes.at[id].bindings);
        bool accent = false;
        for (uint32_t i = 0; i < bindings.count && !accent; i++)
            accent =
                bindings_row_is_style(plan_binding(plan, bindings.at[i]), GENERATED_STYLE_ID_ACCENT_COLOR);
        if (accent)
            PUSH(&scopes, id);
    }
    if (!scopes.count)
        return (struct accents_option){};
    return (struct accents_option){true, {pairs.call, scopes, {}}};
}

// accents.rs:46-48
const struct text_node *accented_row(const struct accented *self) {
    return &self->row;
}

// accents.rs:50-57
struct computed_style_option accented_style(const struct accented *self, const struct computed_style *style) {
    if (!text_presentation_role_ink(style->text))
        return (struct computed_style_option){};
    struct computed_style out = computed_style_clone(style);
    out.color = self->ink.at[0];
    out.dark = self->ink.at[1];
    out.text = text_presentation_with_pair(out.text);
    return (struct computed_style_option){true, out};
}

// accents.rs:60-69
struct border_paint accented_border(const struct accented *self, struct border_paint border) {
    uint32_t light = self->ink.at[0], dark = self->ink.at[1];
    for (uint32_t side = 0; side < 4; side++)
        if (border.roles & (1u << side)) {
            border.colours.at[side].first = light;
            border.colours.at[side].second = dark;
        }
    border.roles = 0;
    return border;
}

// The pair of a role in the accent that the row follows, and how the role uses it. `nearest` is the
// nearest accent of the row, looked up on the first use.
struct accent_nearest {
    bool found;
    struct u32_x2_option value;
};

static struct u32_x2_accent_use_pair_option accent_role_pair(struct publication_sites *self,
                                                             struct accents *accents,
                                                             const struct core_plan_paint_reader *core,
                                                             const struct text_node *row,
                                                             struct accent_nearest *nearest, uint8_t role) {
    struct u32_x2_accent_use_pair_option own = accents->pairs(self->plan, role);
    if (!own.some)
        return (struct u32_x2_accent_use_pair_option){};
    if (!nearest->found) {
        accents_show(accents, row->id);
        nearest->value = publication_sites_nearest_accent(self, accents, core, row->id);
        nearest->found = true;
    }
    struct u32_x2 pair = accents_follow(own.value.first, own.value.second, nearest->value);
    return (struct u32_x2_accent_use_pair_option){true, {pair, own.value.second}};
}

// accents.rs:75-127
struct accented_option publication_sites_accent(struct publication_sites *self,
                                                const struct core_plan_paint_reader *core,
                                                const struct text_node *row, struct paint_inputs *paint) {
    struct accents *accents = self->accents;
    if (!accents)
        return (struct accented_option){};
    struct accent_nearest nearest = {};
    if (paint) {
        uint8_t *background = &paint->roles.at[0];
        struct u32_x2_accent_use_pair_option p =
            accent_role_pair(self, accents, core, row, &nearest, *background);
        if (p.some) {
            paint->background = p.value.first;
            *background = 0;
        }
        for (uint32_t side = 0; side < 4; side++) {
            uint8_t *role = &paint->roles.at[side + 1];
            p = accent_role_pair(self, accents, core, row, &nearest, *role);
            if (p.some) {
                paint->borders.at[side] = (struct u32_x2_option){true, p.value.first};
                *role = 0;
            }
        }
        if (paint->tint.some && paint->tint.value.kind == TINT_ROLE) {
            p = accent_role_pair(self, accents, core, row, &nearest, paint->tint.value.role);
            if (p.some)
                paint->tint = (struct tint_option){true, {TINT_PAIR, .pair = p.value.first}};
        }
        struct vector_color_option *colours[2] = {&paint->fill, &paint->stroke};
        for (uint32_t i = 0; i < 2; i++) {
            struct vector_color_option *colour = colours[i];
            if (colour->some && colour->value.kind == VECTOR_COLOR_ROLE) {
                p = accent_role_pair(self, accents, core, row, &nearest, colour->value.role);
                if (p.some)
                    *colour = (struct vector_color_option){true, {VECTOR_COLOR_PAIR, .pair = p.value.first}};
            }
        }
    }
    if (!row->layout.some || !text_presentation_role_ink(row->layout.value.text))
        return (struct accented_option){};
    struct layout_output layout = row->layout.value;
    struct u32_x2_accent_use_pair_option p =
        accent_role_pair(self, accents, core, row, &nearest, (uint8_t)layout.color);
    if (!p.some)
        return (struct accented_option){};
    struct u32_x2 ink = p.value.first;
    struct accent_use how = p.value.second;
    struct text_node copy = text_node_clone(row);
    // UIKit draws a symbol without a tint in the view's own, which follows the accent too.
    struct scene_delta_text_option source =
        properties_properties_string(&copy.properties, STRING_PROPERTY_IMAGE_SOURCE);
    bool native = self->uikit && !EXACT_HOST_APPKIT && how.kind == ACCENT_USE_ACCENT && source.some
                  && slice_starts(source.value.value, TEXT("symbol:"));
    if (!native)
        copy.layout = (struct layout_output_option){true, accents_paired(layout, ink)};
    return (struct accented_option){true, {copy, ink}};
}

// accents.rs:131-147
struct vector_color publication_sites_drawn_accent(struct publication_sites *self,
                                                   const struct core_plan_paint_reader *core,
                                                   struct slot_id part, struct vector_color colour) {
    if (colour.kind != VECTOR_COLOR_ROLE)
        return colour;
    struct accents *accents = self->accents;
    if (!accents)
        return colour;
    struct u32_x2_accent_use_pair_option own = accents->pairs(self->plan, colour.role);
    if (!own.some)
        return colour;
    accents_show(accents, part);
    struct u32_x2_option accent = publication_sites_nearest_accent(self, accents, core, part);
    struct u32_x2 pair = accents_follow(own.value.first, own.value.second, accent);
    return (struct vector_color){VECTOR_COLOR_PAIR, .pair = pair};
}

// accents.rs:150-162
// The pair of the nearest `accent-color`; `None` where that is `auto` or no element sets one.
static struct u32_x2_option publication_sites_nearest_accent(struct publication_sites *self,
                                                             struct accents *accents,
                                                             const struct core_plan_paint_reader *core,
                                                             struct slot_id at) {
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct slot_id_option next = {true, at};
    while (next.some) {
        struct text_node_option row = reader_projection_get(&reader, next.value);
        if (!row.some)
            break;
        struct scope_color_option own = publication_sites_own_accent(self, accents, core, &row.value);
        if (own.some && own.value.kind == SCOPE_COLOR_PAIR)
            return (struct u32_x2_option){true, own.value.pair};
        if (own.some && (own.value.kind == SCOPE_COLOR_AUTO || own.value.kind == SCOPE_COLOR_ROLE))
            return (struct u32_x2_option){};
        next = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    }
    return (struct u32_x2_option){};
}

// Whether the sorted list holds `key`.
static bool accents_scopes_hold(struct u32_list scopes, uint32_t key) {
    uint32_t low = 0, high = scopes.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (scopes.at[mid] == key)
            return true;
        if (scopes.at[mid] < key)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

// accents.rs:165-177
// The accent of an element that can set one; `ScopeColor::Inherit` while it does not.
static struct scope_color_option publication_sites_own_accent(struct publication_sites *self,
                                                              struct accents *accents,
                                                              const struct core_plan_paint_reader *core,
                                                              const struct text_node *row) {
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(self, core_plan_paint_reader_deref(core), row->id);
    if (!site.some)
        return (struct scope_color_option){};
    if (!accents_scopes_hold(accents->scopes, site.value.second.declaration))
        return (struct scope_color_option){};
    struct f32_x4 frame = core_session_host_frame(core_plan_paint_reader_deref(core), row);
    struct f32_x2 size = {{frame.at[2], frame.at[3]}};
    struct paint_inputs_option paint =
        core_plan_paint_reader_paint(core, site.value.second.declaration, row, size);
    struct scope_color_option own = paint.some ? paint.value.accent_color : (struct scope_color_option){};
    if (own.some)
        return (struct scope_color_option){true, own.value};
    return (struct scope_color_option){true, {.kind = SCOPE_COLOR_INHERIT}};
}

// The row whose id is smaller comes first.
static int by_row_id(const void *a, const void *b) {
    return slot_id_compare(((const struct text_node *)a)->id, ((const struct text_node *)b)->id);
}

// The layout parent of the row with `id`, if the row is shown.
static struct slot_id_option accents_around(const struct reader_projection *reader, struct slot_id id) {
    struct text_node_option row = reader_projection_get(reader, id);
    if (!row.some || !row.value.layout.some)
        return (struct slot_id_option){};
    return row.value.layout.value.parent;
}

// Whether `id` or one of its layout ancestors is in `moved`.
static bool accents_chain_moved(const struct reader_projection *reader, struct slot_id id,
                                struct slot_id_list moved) {
    struct slot_id_option at = {true, id};
    while (at.some) {
        for (uint32_t i = 0; i < moved.count; i++)
            if (slot_id_equal(moved.at[i], at.value))
                return true;
        at = accents_around(reader, at.value);
    }
    return false;
}

// accents.rs:181-222
void publication_sites_add_accented(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                    const struct node_numbers *numbers, const struct helpers_projection *last,
                                    struct text_node_list *changed) {
    struct accents *accents = self->accents;
    if (!accents)
        return;
    struct slot_id_list moved = {};
    for (uint32_t i = 0; i < changed->count; i++) {
        const struct text_node *row = &changed->at[i];
        struct scope_color_option now = publication_sites_own_accent(self, accents, core, row);
        if (!now.some)
            continue;
        struct u32_option node = node_numbers_held(numbers, row->id);
        struct scope_color_option published =
            node.some ? accents_published(last, node.value) : (struct scope_color_option){};
        struct scope_color_option wanted = {true, now.value};
        if (!node.some || !scope_color_option_equal(published, wanted))
            PUSH(&moved, row->id);
    }
    if (!moved.count)
        return;
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct u32_slot_id_map shown = TAKE(&accents->shown);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < shown.count; i++) {
        struct u32_slot_id_map_entry *entry = &shown.at[i];
        struct text_node_option row = reader_projection_get(&reader, entry->value);
        if (!row.some)
            continue;
        // A node can have its slot before it is published.
        bool held = published_rows_index(&last->rows, entry->value).some;
        for (uint32_t j = 0; held && j < changed->count; j++)
            held = !slot_id_equal(changed->at[j].id, entry->value);
        if (held && accents_chain_moved(&reader, entry->value, moved))
            PUSH(changed, row.value);
        shown.at[kept++] = *entry;
    }
    shown.count = kept;
    accents->shown = shown;
    SORT(changed, by_row_id);
}

// accents.rs:226-230
void accents_show(struct accents *self, struct slot_id id) {
    struct u32_slot_id_map shown = TAKE(&self->shown);
    u32_slot_id_map_put(&shown, id.slot, id);
    self->shown = shown;
}

// accents.rs:234-254
// The accent in the last scene, where the scene has that table.
struct scope_color_option accents_published(const struct helpers_projection *last, uint64_t node) {
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
    struct scene_colour_scope_slice_pair *held =
        u64_scene_colour_scope_slice_pair_map_get(last->tables.sides.scopes, node);
    if (!held)
        return (struct scope_color_option){true, {.kind = SCOPE_COLOR_INHERIT}};
    const struct scene_colour_scope *row = &held->first;
    // The values of ScopeAccent in order: inherit, auto, rgba.
    switch (row->accent) {
    case 0:
        return (struct scope_color_option){true, {.kind = SCOPE_COLOR_INHERIT}};
    case 1:
        return (struct scope_color_option){true, {.kind = SCOPE_COLOR_AUTO}};
    case 2:
        return (struct scope_color_option){true,
                                           {.kind = SCOPE_COLOR_PAIR, .pair = {{row->light, row->dark}}}};
    default:
        return (struct scope_color_option){};
    }
#else
    (void)last;
    (void)node;
    return (struct scope_color_option){};
#endif
}

// accents.rs:256-259
struct layout_output accents_paired(struct layout_output layout, struct u32_x2 arg1) {
    layout.color = arg1.at[0];
    layout.dark = arg1.at[1];
    layout.text = text_presentation_with_pair(layout.text);
    return layout;
}

// accents.rs:262-273
struct u32_x2 accents_follow(struct u32_x2 own, struct accent_use how, struct u32_x2_option accent) {
    if (!accent.some)
        return own;
    if (how.kind == ACCENT_USE_ACCENT)
        return accent.value;
    if (how.kind == ACCENT_USE_SHARE) {
        struct u32_x2 out;
        for (uint32_t i = 0; i < 2; i++) {
            uint32_t c = accent.value.at[i];
            out.at[i] = (c & ~255u) | (((c & 255u) * how.share + 127) / 255);
        }
        return out;
    }
    return (struct u32_x2){
        {border_contrast_ink(accent.value.at[0], false), border_contrast_ink(accent.value.at[1], true)}};
}
