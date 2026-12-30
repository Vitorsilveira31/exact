// android/hybrid/src/fields.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid-delta-wire.h"
#include "../core-engine/picker-bounds.h"

static uint32_t argb(uint32_t rgba) {
    return (rgba >> 8) | (rgba << 24);
}

#if EXACT_SCENE_ADMISSION && EXACT_CARET_COLOR
static const struct scene_colour_scope *caret_scope(const struct hybrid_session *s, uint32_t node) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    struct u32_option at = {true, node};
    for (unsigned depth = 0; at.some && depth < 256; depth++) {
        const struct scene_colour_scope_slice_pair *scope =
            u64_scene_colour_scope_slice_pair_map_get(snap->sides.scopes, at.value);
        if (scope && scope->first.caret)
            return &scope->first;
        at = snapshot_snapshot_parent(snap, at.value);
    }
    return nullptr;
}
#endif

enum colour_role hybrid_caret_role(const struct hybrid_session *s, uint32_t id) {
#if EXACT_SCENE_ADMISSION && EXACT_CARET_COLOR
    const struct scene_colour_scope *scope = caret_scope(s, id);
    if (scope && scope->caret == 3 && scope->caret_light <= COLOUR_ROLE_SYMBOL)
        return scope->caret_light;
#else
    (void)s;
    (void)id;
#endif
    return COLOUR_ROLE_NONE;
}

static bool caret_colour(const struct hybrid_session *s, uint32_t node, bool dark, uint32_t *colour) {
#if EXACT_SCENE_ADMISSION && EXACT_CARET_COLOR
    const struct scene_colour_scope *scope = caret_scope(s, node);
    if (scope && scope->caret == 2) {
        *colour = argb(dark ? scope->caret_dark : scope->caret_light);
        return true;
    }
#if EXACT_DYNAMIC_COLOURS
    if (scope && scope->caret == 3)
        return hybrid_resolve_ink(s, node, dark, scope->caret_light, colour);
#endif
#else
    (void)s;
    (void)node;
    (void)dark;
    (void)colour;
#endif
    return false;
}

#if EXACT_SELECT_CONTROL
// A select with a bound value that no longer exists shows an empty title.
static struct desktop_choices read_choices(const struct snapshot_snapshot *snap, uint32_t id) {
    struct desktop_choices_option result = desktop_choices_read(snap, id);
    if (!result.some)
        return (struct desktop_choices){};
    struct desktop_choices choices = result.value;
    const struct scene_text_slice_pair *bound = u64_scene_text_slice_pair_map_get(snap->sides.texts, id);
    if (bound && choices.selected.some
        && !slice_equal(choices.options.at[choices.selected.value].value, bound->second))
        choices.selected.some = false;
    return choices;
}

struct slice hybrid_chosen_title(const struct hybrid_session *s, uint32_t id) {
    struct desktop_choices choices = read_choices(&s->delta.snapshot, id);
    if (!choices.selected.some)
        return TEXT("");
    const struct field_choice *choice = &choices.options.at[choices.selected.value];
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_LINES
    return field_choice_lines(choice).first;
#else
    return choice->title;
#endif
}

void hybrid_changed_selects(const struct hybrid_session *s, struct hybrid_patch *patch) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    uint32_t count = patch->nodes.count;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t id = patch->nodes.at[i];
        struct u32_option parent = {true, id};
        for (unsigned depth = 0; parent.some && depth <= 2; depth++) {
            const struct scene_item *item = snapshot_snapshot_item(snap, parent.value);
            if (item && item->node.kind == SCENE_KIND_SELECT) {
                if (depth || (*u32_u8_map_get(patch->masks, id) & (CHILDREN | META_STRING | TEXT_STRING)))
                    hybrid_mark(patch, snap, parent.value, META_STRING | TEXT_STRING);
                break;
            }
            parent = snapshot_snapshot_parent(snap, parent.value);
        }
    }
}

static void encode_option(struct u8_list *buf, const struct field_choice *option) {
    uint64_t key = (uint64_t)option->generation << 32 | option->node;
    wire_bytes(buf, &key, sizeof key);
    wire_string(buf, option->title);
    wire_string(buf, option->value);
    PUSH(buf, option->enabled);
}

static void encode_choices(struct u8_list *buf, struct desktop_choices choices) {
    PUSH(buf, 8);
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
    if (choices.groups.count) {
        struct menu_row_list rows = desktop_choices_rows(&choices);
        uint32_t chosen = UINT32_MAX;
        if (choices.selected.some)
            for (uint32_t i = 0; i < rows.count; i++)
                if (rows.at[i].kind == MENU_ROW_OPTION && rows.at[i].option.first == choices.selected.value) {
                    chosen = i;
                    break;
                }
        wire_word(buf, chosen);
        wire_word(buf, rows.count);
        EACH (row, rows) {
            if (row->kind == MENU_ROW_OPTION) {
                encode_option(buf, row->option.second);
                continue;
            }
            int64_t key = row->kind == MENU_ROW_HEADING ? -1 : -2;
            wire_bytes(buf, &key, sizeof key);
            wire_string(buf, row->kind == MENU_ROW_HEADING ? row->heading : TEXT(""));
            wire_string(buf, TEXT(""));
            PUSH(buf, 0);
        }
        return;
    }
#endif
    wire_word(buf, choices.selected.some ? choices.selected.value : UINT32_MAX);
    wire_word(buf, choices.options.count);
    EACH (option, choices.options)
        encode_option(buf, option);
}
#endif

#if EXACT_DATE_INPUT
static void encode_picker(struct u8_list *buf, const struct scene_sides *sides,
                          const struct scene_node *node) {
    const struct form_control_slice_pair *row =
        u64_form_control_slice_pair_map_get(sides->form_controls, node->node);
    struct i64_option_x3 bounds = {};
    if (row)
        bounds = core_engine_core_engine_picker_bounds(node->kind, row->first);
    if (node->kind == SCENE_KIND_DATE) {
        PUSH(buf, 2);
        for (unsigned i = 0; i < 2; i++)
            wire_word(buf, bounds.at[i].some ? (int32_t)bounds.at[i].value : INT32_MIN);
    } else {
        PUSH(buf, 12);
        PUSH(buf, node->kind == SCENE_KIND_DATE_TIME_LOCAL);
        for (unsigned i = 0; i < 2; i++) {
            int64_t bound = bounds.at[i].some ? bounds.at[i].value : INT64_MIN;
            wire_bytes(buf, &bound, sizeof bound);
        }
        wire_word(buf, bounds.at[2].some ? (int32_t)bounds.at[2].value : 0);
    }
}
#endif

void hybrid_field_hints(struct hybrid_session *s, const struct scene_node *n, bool dark) {
    struct u8_list *buf = &s->delta.bytes;
    const struct scene_sides *sides = &s->delta.snapshot.sides;
    const struct field_hints_slice_pair *field = u64_field_hints_slice_pair_map_get(sides->fields, n->node);
#if EXACT_SELECT_CONTROL
    if (n->kind == SCENE_KIND_SELECT) {
        encode_choices(buf, read_choices(&s->delta.snapshot, n->node));
        return;
    }
#endif
#if EXACT_DATE_INPUT
    if (hybrid_picker(n->kind)) {
        encode_picker(buf, sides, n);
        return;
    }
#endif
#if EXACT_ANDROID_SLIDER
    if (n->kind == SCENE_KIND_RANGE) {
        const struct form_control_slice_pair *row =
            u64_form_control_slice_pair_map_get(sides->form_controls, n->node);
        if (row) {
            PUSH(buf, 10);
            wire_float(buf, row->first.value);
            wire_float(buf, row->first.min);
            wire_float(buf, row->first.max);
            wire_float(buf, row->first.step);
            return;
        }
    }
#endif
    if (n->kind == SCENE_KIND_BUTTON) {
        const struct button_face_slice_pair *button =
            u64_button_face_slice_pair_map_get(sides->button_faces, n->node);
        if (button) {
            const struct button_face *face = &button->first;
            PUSH(buf, 7);
            wire_word(buf, (face->image_placement & 7) | ((face->flags & 127) << 3)
                               | ((face->text_align & 7) << 10) | ((face->line_break & 3) << 13)
                               | ((face->control_size & 7) << 15) | ((face->style & 15) << 18));
            wire_float(buf, face->image_padding);
            wire_float(buf, face->inset_top);
            wire_float(buf, face->inset_right);
            wire_float(buf, face->inset_bottom);
            wire_float(buf, face->inset_left);
            return;
        }
    }
    const struct field_insets_slice_pair *edges = nullptr;
    if (n->kind == SCENE_KIND_TEXT || (n->flags & FIELDMULTILINE)
        || ((EXACT_SINGLE_LINE_INPUTS || !EXACT_CORE_PRODUCT) && n->kind == SCENE_KIND_FIELD))
        edges = u64_field_insets_slice_pair_map_get(sides->field_insets, n->node);
    if (field) {
        const struct field_hints *h = &field->first;
        bool margins = h->scroll_margin_top || h->scroll_margin_bottom;
        uint8_t tag = margins ? (edges ? 6 : 5) : (edges ? 3 : 1);
#if !EXACT_CORE_PRODUCT || EXACT_FIELD_LENGTH
        if (h->max_length_plus_one) {
            PUSH(buf, tag | 8);
            wire_word(buf, h->max_length_plus_one - 1);
        } else
#endif
            PUSH(buf, tag);
        uint32_t traits = (h->capitalization & 7) | ((h->keyboard & 7) << 3) | ((h->returnkey & 7) << 6)
                          | ((h->content & 63) << 9) | ((h->correction_off != 0) << 15)
                          | ((h->spelling_off != 0) << 16) | ((h->secure != 0) << 17)
                          | ((h->coloured != 0) << 18);
#if EXACT_FIELD_SIZING
        traits |= (h->content_sizing != 0) << 19;
#endif
#if EXACT_FIELD_SCHEME
        traits |= dark << 21;
#endif
#if EXACT_COMPOSITION
        traits |= ((h->editor_events & 2) << 21) | ((h->editor_events & 8) << 20);
#endif
        uint32_t caret = 0;
        bool custom_caret = caret_colour(s, n->node, dark, &caret);
        uint32_t placeholder = dark ? 0xff94a3b8 : 0xff64748b;
        if (h->coloured)
            placeholder = argb(dark ? h->dark : h->light);
#if EXACT_DYNAMIC_COLOURS
        else
            hybrid_palette(s, HYBRID_ON_SURFACE_VARIANT, dark, &placeholder);
#endif
        wire_word(buf, traits | (custom_caret << 20));
        wire_word(buf, placeholder);
        if (custom_caret)
            wire_word(buf, caret);
        if (margins) {
            wire_float(buf, h->scroll_margin_top);
            wire_float(buf, h->scroll_margin_bottom);
        }
    } else {
        PUSH(buf, edges ? 4 : 0);
    }
    if (edges) {
        wire_float(buf, edges->first.top);
        wire_float(buf, edges->first.right);
        wire_float(buf, edges->first.bottom);
        wire_float(buf, edges->first.left);
    }
}
#endif
