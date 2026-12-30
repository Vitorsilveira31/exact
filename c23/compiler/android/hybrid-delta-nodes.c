// android/hybrid/src/delta.rs. A bit in the node mask selects one self-contained section.
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid-delta-wire.h"
#include "../core-engine/revision-names.h"
#if ANDROID_MATERIAL_TABS
#include "../core-engine/preferences.h"
#endif
#include "../svg/svg.h"
#if EXACT_ANDROID_SHORTCUTS
#include "../stdlib/stdlib.h"
#endif
#if EXACT_ANDROID_CHILD_ORDER
#include "../scene/child-order.h"

// The packager checks this symbol in the stripped library before signing.
JNIEXPORT const uint8_t EXACT_CHILD_ORDER = 1;
#endif

static uint8_t wire_kind(uint32_t kind) {
    if (hybrid_picker(kind))
        return 3;
    switch (kind) {
    case SCENE_KIND_TEXT: return 1;
    case SCENE_KIND_PRESSABLE: return 2;
    case SCENE_KIND_BUTTON: return 3;
    case SCENE_KIND_FIELD: return 4;
    case SCENE_KIND_SCROLL: return 5;
    case SCENE_KIND_IMAGE: return 6;
    case SCENE_KIND_VIDEO: return 7;
#if EXACT_VECTORS
    case SCENE_KIND_SVG: return 8;
#endif
#if EXACT_ANDROID_FRAMES
    case SCENE_KIND_WEB_VIEW: return 11;
#endif
#if EXACT_DYNAMIC_COLOURS
    case SCENE_KIND_PROGRESS: return 10;
#endif
#if EXACT_ANDROID_TOGGLES
    case SCENE_KIND_CHECKBOX: return 12;
    case SCENE_KIND_SWITCH: return 13;
#endif
#if EXACT_ANDROID_SLIDER
    case SCENE_KIND_RANGE: return 14;
#endif
    default: return 0;
    }
}

// Indices in the states array of scene/tables/scene.json for schema 343.
enum {
    AX_EXPANDED = 1u << 6, AX_LIVE_POLITE = 1u << 7, AX_LIVE_ASSERTIVE = 1u << 8,
    AX_INVALID = 1u << 9, AX_LIVE_OFF = 1u << 11, AX_COLLAPSED = 1u << 12
};

static uint32_t wire_flags(const struct scene_node *node, uint32_t state, bool covered) {
    // Android keeps bit 17 for an unstyled field. Authored inertness goes in geometry.
    uint32_t flags = node->flags & ((IMAGELAZY - 1) & ~AUTHOREDINERT);
    if (node->flags & FIELDBARE)
        flags |= 1u << 17;
    if (state & STATE_SELECTED)
        flags |= 1u << 20;
    if (state & STATE_CHECKED)
        flags |= 1u << 21;
    if (state & PRESSED)
        flags |= 1u << 22;
    if (state & AX_EXPANDED)
        flags |= 1u << 23;
    else if (state & AX_COLLAPSED)
        flags |= 1u << 31;
    if (state & STATE_HIDDEN)
        flags |= 1u << 24;
    if (covered)
        flags |= 1u << 25;
    if (state & AX_LIVE_OFF)
        flags |= 3u << 27;
    else if (state & AX_LIVE_ASSERTIVE)
        flags |= 2u << 27;
    else if (state & AX_LIVE_POLITE)
        flags |= 1u << 27;
    if (state & AX_INVALID)
        flags |= 1u << 29;
    if (state & STATE_VALUED)
        flags |= 1u << 30;
    return flags;
}

static void geometry(struct hybrid_session *s, const struct scene_node *n,
                     const struct hybrid_sent *sent, struct u32_list *values) {
    struct hybrid_delta *delta = &s->delta;
    struct u8_list *buf = &delta->bytes;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    const struct scene_sides *sides = &scene->sides;
    uint32_t id = n->node;
    const struct scene_authored_slice_pair *ax = u64_scene_authored_slice_pair_map_get(sides->roles, id);
    uint32_t state = ax ? ax->first.state : 0;
    bool covered = sent->covered;
    if (state & STATE_VALUED) {
        PUSH(values, id);
        PUSH(values, ax->first.value < 1000000 ? ax->first.value : 1000000);
    }
    struct scene_role_option role = snapshot_snapshot_role(scene, id);
    struct u32_option parent = snapshot_snapshot_parent(scene, id);
    wire_word(buf, n->generation);
    uint8_t kind = wire_kind(n->kind);
#if EXACT_NATIVE_VIEWS
    if (n->kind == SCENE_KIND_NATIVE_VIEW && hybrid_native_payload(scene, id).length)
        kind = 9;
#endif
    PUSH(buf, kind);
    PUSH(buf, role.some ? role.value : SCENE_ROLE_NONE);
    uint32_t bits = wire_flags(n, state, covered);
#if ANDROID_MATERIAL_TABS
    const struct tab_bar_slice_pair *bar = u64_tab_bar_slice_pair_map_get(sides->tab_bars, id);
    if (bar && !bar->first.hidden && !bar->first.accessory) {
        struct bool_option slot = core_engine_core_engine_tab_bar_slot(s->engine, bar->first);
        if (slot.some)
            bits |= FIELDREADONLY | (slot.value ? FIELDEDITABLE : 0);
    }
#endif
#if EXACT_DIALOGS
    if (hybrid_dialog_window(s, id))
        bits |= 1u << 26;
#endif
#if EXACT_ANDROID_TOGGLES
    if (n->kind == SCENE_KIND_BOX && u64_form_control_slice_pair_map_has(sides->form_controls, id))
        bits |= FIELDMULTILINE;
#endif
#if EXACT_KEYBOARD_DISMISSAL || EXACT_SCROLL_DRAGS
    if (n->kind == SCENE_KIND_SCROLL) {
        const struct scroll_extent_slice_pair *extent = u64_scroll_extent_slice_pair_map_get(sides->scroll_extents, id);
        if (extent) {
#if EXACT_KEYBOARD_DISMISSAL
            switch (extent->first.keyboard_dismissal) {
            case 1:
            case 3:
                bits |= FIELDLITERAL;
                break;
            case 2:
            case 4:
                bits |= FIELDCOMPUTED;
                break;
            }
#endif
#if EXACT_SCROLL_DRAGS
            if (extent->first.drag_start)
                bits |= FIELDFOCUS;
#endif
        }
    }
#endif
#if EXACT_PULL_REFRESH
    const struct scene_refresh_slice_pair *refresh = u64_scene_refresh_slice_pair_map_get(sides->refreshes, id);
    if (refresh) {
        if (refresh->first.flags & 1)
            bits |= FIELDCHANGE;
        if (refresh->first.flags & 2)
            bits |= FIELDINPUT;
    }
#endif
#if EXACT_SCROLL_ZOOM
    if (sides->sparse.value && u64_scroll_zoom_slice_pair_map_has(sides->sparse.value->scroll_zooms, id))
        bits |= FIELDBLUR;
#endif
#if EXACT_ANDROID_SELECTION
    const struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(sides->texts, id);
    if (n->kind == SCENE_KIND_TEXT && text && text->first.selectable)
        bits |= FIELDLITERAL;
#endif
#if EXACT_ANDROID_GROUPS
    const struct text_selection_slice_pair *selection =
        u64_text_selection_slice_pair_map_get(sides->text_selections, id);
    if (selection)
        bits |= selection->first.enabled ? FIELDLITERAL : FIELDCOMPUTED;
#endif
    wire_word(buf, bits);
    wire_word(buf, parent.some ? parent.value : 0);
    wire_float(buf, n->x);
    wire_float(buf, n->y);
    wire_float(buf, n->width);
    wire_float(buf, n->height);

    const struct hybrid_feedback *scroll = hybrid_feedback_map_get(delta->feedback, id);
    const struct scene_scroll_position_slice_pair *position =
        scroll ? u64_scene_scroll_position_slice_pair_map_get(sides->scroll_positions, id) : nullptr;
    const struct snap_port_slice_pair *port = u64_snap_port_slice_pair_map_get(sides->snapports, id);
    const struct snap_area_slice_pair *area = u64_snap_area_slice_pair_map_get(sides->snapareas, id);
    uint8_t flags = (covered || sent->inert) | ((scroll && scroll->across) << 1);
#if EXACT_LIST_REVEALS
    if (scroll && core_engine_core_engine_list_rows(s->engine, id).some)
        flags |= 128;
#endif
    if (position)
        flags |= position->first.axes << 2;
    if (n->flags & (AUTOFOCUS | SCROLLCOMPLETION))
        flags |= 16;
    PUSH(buf, flags | (port ? 32 : 0) | (area ? 64 : 0));
    if (position) {
        if (position->first.axes & 1)
            wire_float(buf, position->first.left);
        if (position->first.axes & 2)
            wire_float(buf, position->first.top);
    }
    if (port) {
        PUSH(buf, port->first.axes);
        PUSH(buf, port->first.mandatory);
        wire_float(buf, port->first.padding_top);
        wire_float(buf, port->first.padding_right);
        wire_float(buf, port->first.padding_bottom);
        wire_float(buf, port->first.padding_left);
    }
    if (area) {
        wire_word(buf, area->first.owner);
        PUSH(buf, area->first.x_align);
        PUSH(buf, area->first.y_align);
        PUSH(buf, area->first.stop_always);
        wire_float(buf, area->first.x);
        wire_float(buf, area->first.y);
        wire_float(buf, area->first.width);
        wire_float(buf, area->first.height);
    }
}

uint32_t hybrid_fallback_fill(const struct scene_sides *sides, uint32_t id, bool dark,
                              const struct button_face *face) {
    const struct scene_material_slice_pair *row = u64_scene_material_slice_pair_map_get(sides->materials, id);
    if (row && row->first.material) {
        const struct scene_material *mat = &row->first;
        uint32_t tint = dark ? mat->tint_dark : mat->tint_light;
        if (mat->tinted && (tint & 255))
            return tint;
        if (mat->material <= MATERIALS.count) {
            struct material_option m = generated_material(MATERIALS.at[mat->material - 1]);
            if (m.some) {
                struct u8_x4 rgba = dark ? m.value.dark : m.value.light;
                return ((uint32_t)rgba.at[0] << 24) | (rgba.at[1] << 16) | (rgba.at[2] << 8) | rgba.at[3];
            }
        }
        return dark ? 0x262629b3 : 0xffffffb3;
    }
    if (!face || face->style < 9 || face->style > 12)
        return 0;
    uint32_t tint = dark ? face->tint_dark : face->tint_light;
    if ((face->flags & 64) && (tint & 255))
        return tint;
    if (face->style == 10 || face->style == 12)
        return 0x0a84ffcc;
    if (face->style == 11)
        return dark ? 0xffffff1a : 0xffffff26;
    return dark ? 0x262629b3 : 0xffffffb3;
}

static uint32_t surface(const struct hybrid_session *s, enum hybrid_material_role role, bool dark,
                        uint32_t fallback) {
#if EXACT_DYNAMIC_COLOURS
    uint32_t color;
    if (hybrid_palette(s, role, dark, &color))
        return (color << 8) | (color >> 24);
#else
    (void)s;
    (void)role;
    (void)dark;
#endif
    return fallback;
}

#if EXACT_MATERIAL_BACKDROP
JNIEXPORT const uint8_t material_backdrop_marker __asm__("EXACT_MATERIAL_BACKDROP") = 1;

static void backdrop(struct hybrid_session *s, uint32_t id, bool dark, uint32_t fill,
                     struct hybrid_extras *extras) {
    const struct scene_material_slice_pair *mat =
        u64_scene_material_slice_pair_map_get(s->delta.snapshot.sides.materials, id);
    if (!mat || !mat->first.tinted || !mat->first.material || mat->first.material > MATERIALS.count
        || !(fill & 255) || (fill & 255) == 255)
        return;
    uint32_t tint = dark ? mat->first.tint_dark : mat->first.tint_light;
    if (!(tint & 255))
        return;
    struct material_option material = generated_material(MATERIALS.at[mat->first.material - 1]);
    if (!material.some || !(material.value.blur > 0))
        return;
    float blur = material.value.blur;
    uint32_t bits;
    memcpy(&bits, &blur, sizeof bits);
    PUSH(&extras->backdrops, id);
    PUSH(&extras->backdrops, bits);
    PUSH(&extras->backdrops, hybrid_glass_surface(s, id, dark));
}
#endif

static void paint(struct hybrid_session *s, const struct scene_node *n, bool dark,
                  struct hybrid_extras *extras) {
    (void)extras;
    struct u8_list *buf = &s->delta.bytes;
    const struct scene_sides *sides = &s->delta.snapshot.sides;
    uint32_t id = n->node;
    const struct scene_paint_slice_pair *row = u64_scene_paint_slice_pair_map_get(sides->paints, id);
    struct scene_paint p = row ? row->first : (struct scene_paint){};
    uint32_t bg = dark ? p.background_dark : p.background_light;
    float widths[] = {p.top, p.right, p.bottom, p.left};
    uint32_t colors[] = {dark ? p.top_dark : p.top_light, dark ? p.right_dark : p.right_light,
                         dark ? p.bottom_dark : p.bottom_light, dark ? p.left_dark : p.left_light};
    float corners[] = {p.top_left_x, p.top_right_x, p.bottom_right_x, p.bottom_left_x};
    const struct button_face_slice_pair *button = u64_button_face_slice_pair_map_get(sides->button_faces, id);
    const struct button_face *face = button ? &button->first : nullptr;
#if EXACT_DYNAMIC_COLOURS
    hybrid_paint_roles(s, id, dark, &bg, colors);
#endif
    if (!(bg & 255)) {
        uint32_t fill = hybrid_fallback_fill(sides, id, dark, face);
        if (fill) {
            bg = fill;
#if EXACT_MATERIAL_BACKDROP
            backdrop(s, id, dark, fill, extras);
#endif
            if (!p.top && !p.right && !p.bottom && !p.left) {
                for (unsigned i = 0; i < 4; i++) {
                    widths[i] = 0.5f;
                    colors[i] = dark ? 0xffffff2e : 0x0000001f;
                }
            }
        }
    }
#if EXACT_DYNAMIC_COLOURS
    if (face && face->style == 6 && !widths[0] && !widths[1] && !widths[2] && !widths[3])
        for (unsigned i = 0; i < 4; i++)
            widths[i] = 1;
#endif
    float pill = fminf(n->width, n->height) * 0.5f;
    if (face && !corners[0] && !corners[1] && !corners[2] && !corners[3]) {
        float radius = 0;
        if (face->flags & 32)
            radius = face->corner_radius;
        else if (face->corner_style >= 2 && face->corner_style <= 4)
            radius = (face->corner_style - 1) * 4;
        else if (face->corner_style == 5)
            radius = pill;
#if EXACT_DYNAMIC_COLOURS
        else if ((face->style >= 2 && face->style <= 4) || (face->style >= 6 && face->style <= 8))
            radius = pill;
#endif
        else if (face->style >= 9 && face->style <= 12)
            radius = 8;
        if (radius > 0)
            for (unsigned i = 0; i < 4; i++)
                corners[i] = radius;
    }
    if (!(bg & 255) && !(n->flags & FIELDBARE) && (n->kind == SCENE_KIND_FIELD || hybrid_picker(n->kind)))
        bg = surface(s, HYBRID_SURFACE_CONTAINER_HIGHEST, dark, dark ? 0x1e293bff : 0xf1f5f9ff);
    const struct scene_authored_slice_pair *ax = u64_scene_authored_slice_pair_map_get(sides->roles, id);
    if (ax && n->kind == SCENE_KIND_BUTTON && ax->first.role == SCENE_ROLE_RADIO
        && (ax->first.state & STATE_CHECKED) && !(bg & 255)) {
        bg = surface(s, HYBRID_SECONDARY_CONTAINER, dark, dark ? 0x4a4458ff : 0xe8def8ff);
        for (unsigned i = 0; i < 4; i++)
            corners[i] = pill;
    }
    if (ax && ax->first.role == SCENE_ROLE_TAB && (ax->first.state & STATE_SELECTED) && !widths[2]
        && (n->kind == SCENE_KIND_BUTTON || (n->kind == SCENE_KIND_PRESSABLE
                                             && u64_tab_bar_item_slice_pair_map_has(sides->tab_bar_items, id)))) {
        widths[2] = 3;
        colors[2] = surface(s, HYBRID_PRIMARY, dark, dark ? 0xd0bcffff : 0x6750a4ff);
    }
    wire_word(buf, wire_argb(bg));
    wire_bytes(buf, widths, sizeof widths);
    for (unsigned i = 0; i < 4; i++)
        wire_word(buf, wire_argb(colors[i]));
    wire_bytes(buf, corners, sizeof corners);
}

static void text_style(struct hybrid_session *s, const struct scene_node *n, bool dark) {
    struct u8_list *buf = &s->delta.bytes;
    const struct scene_sides *sides = &s->delta.snapshot.sides;
    uint32_t id = n->node;
    const struct image_source_slice_pair *src = u64_image_source_slice_pair_map_get(sides->images, id);
    bool symbol = n->kind == SCENE_KIND_IMAGE && src && src->first.kind == 2;
    const struct text_colour_slice_pair *ink = u64_text_colour_slice_pair_map_get(sides->colours, id);
    bool coloured = ink && (n->kind != SCENE_KIND_IMAGE || symbol);
    uint32_t color = coloured ? wire_argb(dark ? ink->first.dark : ink->first.light) : 0;
    const struct image_style_slice_pair *image = u64_image_style_slice_pair_map_get(sides->imagery, id);
    if (image && image->first.tint) {
        color = wire_argb(dark ? image->first.dark : image->first.light);
        coloured = true;
    }
    bool caption = false;
#if EXACT_DYNAMIC_COLOURS
    coloured |= hybrid_text_roles(s, id, dark, symbol, &color);
    if (symbol || n->kind == SCENE_KIND_TEXT) {
        struct u32_option up = snapshot_snapshot_parent(&s->delta.snapshot, id);
        const struct scene_item *parent = up.some ? snapshot_snapshot_item(&s->delta.snapshot, up.value) : nullptr;
        caption = parent && parent->node.kind == SCENE_KIND_BUTTON;
    }
#endif
    if (!coloured && !caption && (symbol || n->kind == SCENE_KIND_TEXT || n->kind == SCENE_KIND_FIELD
                                || hybrid_picker(n->kind)
                                || (EXACT_DYNAMIC_COLOURS && n->kind == SCENE_KIND_BUTTON))) {
        color = wire_argb(surface(s, HYBRID_ON_SURFACE, dark, dark ? 0xf8fafcff : 0x0f172aff));
        coloured = true;
    }
    const struct scene_font_slice_pair *font = u64_scene_font_slice_pair_map_get(sides->fonts, id);
    const struct heading_slice_pair *heading = u64_heading_slice_pair_map_get(sides->headings, id);
    const struct scene_text_style_slice_pair *style =
        u64_scene_text_style_slice_pair_map_get(sides->typography, id);
    struct scene_text_style t = style ? style->first : (struct scene_text_style){};
    uint16_t weight = t.weight ? t.weight : (heading ? heading->first.weight : 400);
    uint16_t family = t.family < UINT16_MAX ? t.family : UINT16_MAX;
    uint8_t align = 0;
#if !EXACT_TEXT_ROOT
    if (t.alignment == 1)
        align = 3;
#endif
    if (t.alignment == 2)
        align = 1;
    else if (t.alignment == 3 || t.alignment == 6)
        align = 2;
    if (t.overflow == 2)
        align |= 0x40;
    if (t.spacing)
        align |= 0x80;
    uint8_t flags = (t.numeric & 1) | ((t.slant != 0) << 1) | (coloured << 4);
#if EXACT_TEXT_DECORATION
    flags |= (t.decoration & 3) << 2;
#endif
    uint32_t lines = t.whitespace == WHITE_SPACE_NOWRAP ? 1 : t.clamp;
    if (lines > INT32_MAX)
        lines = INT32_MAX;
    if (lines == 1)
        flags |= t.clamp != 1 && !t.overflow ? 0x40 : 0xc0;
    else if (lines)
        flags |= 0x80;
    const struct scene_effect_slice_pair *effect = u64_scene_effect_slice_pair_map_get(sides->effects, id);
    float opacity = effect ? effect->first.opacity : 1;
    if (effect && !effect->first.interactive)
        flags |= 32;
    if (n->kind == SCENE_KIND_PRESSABLE && (n->flags & FLAG_DISABLED) && opacity == 1
        && !(effect && effect->first.disabled_styled))
        opacity = 0.45f;
    const struct scene_text_language_slice_pair *language =
        sides->sparse.value ? u64_scene_text_language_slice_pair_map_get(sides->sparse.value->text_languages, id)
                            : nullptr;
    if (language && language->second.length)
        align |= 0x20;
    wire_word(buf, color);
    wire_float(buf, font ? font->first.size : (heading ? heading->first.size : 0));
    wire_bytes(buf, &weight, sizeof weight);
    wire_float(buf, t.line_height_set ? t.line_height : 0);
    PUSH(buf, align);
    PUSH(buf, flags);
    wire_float(buf, opacity);
    PUSH(buf, image && image->first.fit ? image->first.fit - 1 : 0);
    wire_bytes(buf, &family, sizeof family);
    if (lines > 1)
        wire_word(buf, lines);
    if (t.spacing)
        wire_float(buf, t.spacing);
    if (align & 0x20)
        wire_string(buf, language->second);
}

struct extent_visit {
    const struct scene_item *item;
    float x, y;
};
LIST(extent_stack, struct extent_visit);

static void scroll(struct hybrid_delta *delta, const struct scene_item *item) {
    uint32_t id = item->node.node;
    const struct hybrid_feedback *feedback = hybrid_feedback_map_get(delta->feedback, id);
    float width = 0, height = 0;
    if (feedback) {
        const struct scroll_extent_slice_pair *extent =
            u64_scroll_extent_slice_pair_map_get(delta->snapshot.sides.scroll_extents, id);
        if (extent) {
            width = extent->first.width;
            height = extent->first.height;
        }
        if (width <= 0 || height <= 0) {
            float right = 0, bottom = 0;
            struct extent_stack stack = {};
            PUSH(&stack, {item, 0, 0});
            while (stack.count) {
                struct extent_visit at = *POP(&stack);
                EACH (child_id, at.item->children) {
                    const struct scene_item *child = snapshot_snapshot_item(&delta->snapshot, *child_id);
                    if (!child)
                        continue;
                    float x = at.x + child->node.x, y = at.y + child->node.y;
                    right = fmaxf(right, x + child->node.width);
                    bottom = fmaxf(bottom, y + child->node.height);
                    if (!(child->node.flags & SCROLLS) && child->children.count)
                        PUSH(&stack, {child, x, y});
                }
            }
            if (width <= 0)
                width = right;
            if (height <= 0)
                height = bottom;
        }
        width = fmaxf(width, item->node.width);
        height = fmaxf(height, item->node.height);
    }
    wire_float(&delta->bytes, width);
    wire_float(&delta->bytes, height);
    wire_float(&delta->bytes, feedback ? feedback->lo : INFINITY);
    wire_float(&delta->bytes, feedback ? feedback->hi : -INFINITY);
#if EXACT_SCROLL_ZOOM
    const struct sparse_sides *sparse = delta->snapshot.sides.sparse.value;
    const struct scroll_zoom_slice_pair *zoom =
        sparse ? u64_scroll_zoom_slice_pair_map_get(sparse->scroll_zooms, id) : nullptr;
    if (zoom)
        wire_float(&delta->bytes, zoom->first.max);
#endif
}

struct slice hybrid_symbol_image(struct slice name) {
    struct symbol_path_option art = symbols_symbol_path_in(name, SYMBOL_SET_MATERIAL);
    if (!art.some)
        return (struct slice){};
    struct view_box_option view = view_box_parse_view_box(art.value.view_box);
    if (!view.some || view.value.width <= 0 || view.value.height <= 0)
        return (struct slice){};
    uint8_t flags = art.value.filled | (art.value.even_odd << 1);
    struct builder out = {};
    put_format(&out, "exact-vec:{},{},{},{},{}:", view.value.x, view.value.y, view.value.width,
               view.value.height, flags);
    uint32_t header = built(&out).length;
    EACH (part, slice_split(art.value.d, TEXT(";"))) {
        struct slice text = slice_trim(*part);
        if (!text.length)
            continue;
        struct path_option path = path_parse_d_whole(text);
        if (!path.some)
            return (struct slice){};
        EACH (seg, path.value.value) {
            switch (seg->kind) {
            case SEG_MOVE:
                put_format(&out, "M{},{};", seg->move.x, seg->move.y);
                break;
            case SEG_LINE:
                put_format(&out, "L{},{};", seg->line.x, seg->line.y);
                break;
            case SEG_CUBIC:
                put_format(&out, "C{},{},{},{},{},{};", seg->cubic.x1, seg->cubic.y1, seg->cubic.x2,
                           seg->cubic.y2, seg->cubic.x, seg->cubic.y);
                break;
            case SEG_CLOSE:
                put_text(&out, "Z;");
                break;
            }
        }
    }
    return built(&out).length > header ? built(&out) : (struct slice){};
}

static struct slice image_source(const struct image_source_slice_pair *row) {
    if (!row)
        return (struct slice){};
    struct slice value = row->second;
    if (row->first.kind == 2) {
        struct slice vector = hybrid_symbol_image(value);
        return vector.length ? vector : format("symbol:{}", value);
    }
    if (slice_starts(value, TEXT("exact-vec:")) || slice_starts(value, TEXT(":")))
        return format(":{}", value);
    return value;
}

static void children(struct hybrid_delta *delta, struct u32_list ids) {
    struct u8_list *buf = &delta->bytes;
#if EXACT_ANDROID_CHILD_ORDER
    struct i64_u32_pair_x16 local;
    struct i64_u32_pair_list spill = {};
    struct i64_u32_pair_list_option ranked =
        snapshot_snapshot_rank_children(&delta->snapshot, ids, &local, &spill);
    if (ranked.some) {
        // The high bit announces separate paint and reading orders of equal length.
        wire_word(buf, ids.count | (1u << 31));
        EACH (entry, ranked.value)
            wire_word(buf, entry->second);
        wire_bytes(buf, ids.at, ids.count * sizeof *ids.at);
        return;
    }
#endif
    wire_ids(buf, ids);
}

static struct slice placeholder(const struct scene_sides *sides, uint32_t id) {
#if EXACT_ACCESS_OPTIONS
    const struct advisory_title_slice_pair *title =
        u64_advisory_title_slice_pair_map_get(sides->advisory_titles, id);
    if (title) {
        // The third delimiter distinguishes a button value from a picker placeholder.
        struct slice row = title->second;
        unsigned seen = 0;
        for (uint32_t i = 0; i + 1 < row.length; i++)
            if (row.at[i] == 1 && ++seen == 3)
                return slice_range(row, i, row.length);
    }
#endif
    const struct field_hints_slice_pair *field = u64_field_hints_slice_pair_map_get(sides->fields, id);
    return field ? field->second : (struct slice){};
}

#if ANDROID_PRESS || EXACT_HOVER_LOOK
static uint32_t above(const struct snapshot_snapshot *scene, uint32_t id, uint32_t up) {
    while (up--) {
        struct u32_option parent = snapshot_snapshot_parent(scene, id);
        if (!parent.some)
            return 0;
        id = parent.value;
    }
    return id;
}
#endif

#if EXACT_HOVER_LOOK
static void hover(struct hybrid_session *s, const struct hover_feedback *look, bool dark) {
    struct u8_list *buf = &s->delta.bytes;
    PUSH(buf, 0x29);
    wire_word(buf, look->flags);
    wire_word(buf, above(&s->delta.snapshot, look->node, look->up));
    wire_word(buf, above(&s->delta.snapshot, look->node, look->ink_up));
    wire_float(buf, look->opacity);
    wire_float(buf, look->scale_x);
    wire_float(buf, look->scale_y);
    uint32_t light[] = {look->bg_light, look->top_light, look->right_light,
                        look->bottom_light, look->left_light, look->ink_light};
    uint32_t night[] = {look->bg_dark, look->top_dark, look->right_dark,
                        look->bottom_dark, look->left_dark, look->ink_dark};
    for (unsigned i = 0; i < 6; i++) {
        uint32_t color = wire_argb(dark ? night[i] : light[i]);
#if EXACT_DYNAMIC_COLOURS
        uint32_t role = i == 0 ? look->roles : i == 5 ? look->roles >> 8
                                                       : look->border_roles >> (8 * (i - 1));
        struct colour_role_option parsed = colour_role_of(role & 255);
        uint32_t resolved;
        if (parsed.some && hybrid_resolve_look(s, look->node, dark, parsed.value, &resolved))
            color = resolved;
#endif
        wire_word(buf, color);
    }
}
#endif

#if EXACT_ANDROID_SHORTCUTS
static void shortcuts(struct u8_list *buf, struct slice chords) {
    PUSH(buf, 0x27);
    uint32_t count = buf->count;
    PUSH(buf, 0);
    EACH (chord, slice_split_whitespace(chords)) {
        if (buf->at[count] == UINT8_MAX)
            break;
        struct slice_list_slice_pair binding;
        struct slice error;
        if (!shortcut_split_chord(*chord, TEXT("Control"), &binding, &error))
            continue;
        uint8_t held = 0;
        EACH (modifier, binding.first)
            held |= slice_is(*modifier, "Shift") ? 1 : slice_is(*modifier, "Alt") ? 4 : 2;
        buf->at[count]++;
        PUSH(buf, held);
        struct slice key = binding.second;
        wire_string(buf, slice_is(key, "Space") ? TEXT(" ") : slice_is(key, "Plus") ? TEXT("+") : slice_lower(key));
    }
}
#endif

// Scene.kt reads each optional tag once in this order before reading the field tag.
static void metadata(struct hybrid_session *s, const struct scene_node *node, bool dark) {
    struct u8_list *buf = &s->delta.bytes;
    const struct scene_sides *sides = &s->delta.snapshot.sides;
    uint32_t id = node->node;
    (void)buf;
    (void)sides;
    (void)id;
    (void)dark;
#if ANDROID_STATUS_BAR
    const struct system_bars_slice_pair *bars = u64_system_bars_slice_pair_map_get(sides->system_bars, id);
    if (bars && bars->first.style >= 1 && bars->first.style <= 3)
        PUSH(buf, 0x40 | (bars->first.style == 1 ? dark : bars->first.style == 2));
#endif
#if ANDROID_BOX_SHADOWS
    const struct scene_box_shadow_slice_pair *shadow = u64_scene_box_shadow_slice_pair_map_get(sides->shadows, id);
    if (shadow) {
        struct scene_shadow_shadow_layer_list layers;
        struct slice error;
        if (!shadow_decode_base64_wire(shadow->second, &layers, &error))
            UNREACHABLE("scene shadow");
        EACH (layer, layers) {
            if (layer->drop)
                continue;
            PUSH(buf, 0x80 | layer->inset);
            wire_float(buf, layer->offset_x);
            wire_float(buf, layer->offset_y);
            wire_float(buf, layer->blur);
            wire_float(buf, layer->spread);
            wire_word(buf, wire_argb(dark ? layer->dark_rgba : layer->light_rgba));
        }
    }
#endif
#if ANDROID_BORDER_PATTERNS
    const struct border_pattern_slice_pair *border =
        u64_border_pattern_slice_pair_map_get(sides->border_patterns, id);
    if (border) {
        PUSH(buf, 0x21);
        wire_word(buf, border->first.styles);
    }
#endif
#if ANDROID_IMAGE_BLUR
    const struct foreground_blur_slice_pair *blur =
        u64_foreground_blur_slice_pair_map_get(sides->foreground_blurs, id);
    if (blur) {
        PUSH(buf, 0x22);
        wire_float(buf, blur->first.radius);
    }
#endif
#if ANDROID_HIT_SLOP
    const struct slop_slice_pair *slop = u64_slop_slice_pair_map_get(sides->slops, id);
    if (slop) {
        PUSH(buf, 0x20);
        wire_float(buf, slop->first.top);
        wire_float(buf, slop->first.right);
        wire_float(buf, slop->first.bottom);
        wire_float(buf, slop->first.left);
    }
#endif
#if EXACT_CONTEXT_EVENTS
    const struct context_menu_slice_pair *menu = u64_context_menu_slice_pair_map_get(sides->context_menus, id);
    bool acts = node->flags & NATIVECONTEXTMENU;
    if (acts || (menu && menu->first.target)) {
        PUSH(buf, 0x24 | acts);
        wire_word(buf, menu ? menu->first.target : 0);
    }
#endif
#if ANDROID_PRESS
    const struct press_feedback_slice_pair *press = u64_press_feedback_slice_pair_map_get(sides->press_feedback, id);
    if (press) {
        uint32_t up = press->first.flags >> UP_SHIFT;
        PUSH(buf, (up ? 0x30 : 0x10) | (press->first.flags & 15));
        if (up)
            wire_word(buf, above(&s->delta.snapshot, id, up));
        wire_float(buf, press->first.opacity);
        wire_float(buf, press->first.scale);
        wire_word(buf, wire_argb(dark ? press->first.bg_dark : press->first.bg_light));
    }
#endif
#if EXACT_HOVER_LOOK
    const struct hover_feedback_slice_pair *look =
        u64_hover_feedback_slice_pair_map_get(hover_feedback_of(sides), id);
    if (look)
        hover(s, &look->first, dark);
#endif
#if EXACT_ACCESS_ACTIONS
    const struct access_actions_slice_pair *actions = u64_access_actions_slice_pair_map_get(sides->access_actions, id);
    if (actions) {
        PUSH(buf, 0x23);
        struct u32_list ids = {};
        EACH (token, slice_split(actions->second, TEXT(" "))) {
            uint32_t button;
            if (slice_u32(*token, &button))
                PUSH(&ids, button);
        }
        wire_ids(buf, ids);
    }
#endif
#if EXACT_ACCESS_SETS
    const struct access_set_slice_pair *group = u64_access_set_slice_pair_map_get(sides->access_sets, id);
    if (group) {
        PUSH(buf, 0x28);
        wire_word(buf, group->first.position);
        wire_word(buf, group->first.size);
        wire_word(buf, group->first.rows);
        wire_word(buf, group->first.columns);
        wire_word(buf, group->first.row);
        wire_word(buf, group->first.column);
        wire_word(buf, group->first.multiselectable);
        wire_string(buf, group->second);
    }
#endif
#if EXACT_SHARED_ELEMENTS
    struct slice_option shared = core_engine_core_engine_shared_element(s->engine, id);
    if (shared.some && shared.value.length) {
        PUSH(buf, 0x26);
        wire_string(buf, shared.value);
    }
#endif
#if EXACT_ANDROID_SHORTCUTS
    const struct shortcut_slice_pair *binding = u64_shortcut_slice_pair_map_get(sides->shortcuts, id);
    if (binding)
        shortcuts(buf, binding->second);
#endif
}

void hybrid_encode_node(struct hybrid_session *s, const struct scene_item *item, uint8_t mask,
                        const struct hybrid_sent *sent, struct hybrid_extras *extras) {
    struct hybrid_delta *delta = &s->delta;
    struct u8_list *buf = &delta->bytes;
    const struct scene_sides *sides = &delta->snapshot.sides;
    const struct scene_node *node = &item->node;
    uint32_t id = node->node;
    wire_word(buf, id);
    PUSH(buf, mask);
    if (mask & GEOMETRY)
        geometry(s, node, sent, &extras->values);
    if (mask & PAINT)
        paint(s, node, sent->dark, extras);
    if (mask & TEXT_STYLE)
        text_style(s, node, sent->dark);
    if (mask & CLIP) {
        const struct clip_rect_slice_pair *clip = u64_clip_rect_slice_pair_map_get(sides->clips, id);
        const struct scroll_clip_slice_pair *past = nullptr;
#if EXACT_SCROLL_CLIP
        if (sides->sparse.value)
            past = u64_scroll_clip_slice_pair_map_get(sides->sparse.value->scroll_clips, id);
#endif
        PUSH(buf, (clip != nullptr) | ((past != nullptr) << 1));
        wire_float(buf, clip ? clip->first.x : 0);
        wire_float(buf, clip ? clip->first.y : 0);
        wire_float(buf, clip ? clip->first.width : 0);
        wire_float(buf, clip ? clip->first.height : 0);
        if (past) {
            wire_float(buf, past->first.x);
            wire_float(buf, past->first.y);
        }
    }
    if (mask & SCROLL)
        scroll(delta, item);
    if (mask & CHILDREN)
        children(delta, item->children);
    if (mask & TEXT_STRING) {
        const struct scene_text_slice_pair *row = u64_scene_text_slice_pair_map_get(sides->texts, id);
        struct slice text = row ? row->second : (struct slice){};
#if EXACT_SELECT_CONTROL
        if (node->kind == SCENE_KIND_SELECT)
            text = hybrid_chosen_title(s, id);
#endif
        wire_string(buf, text);
    }
    if (mask & META_STRING) {
        const struct scene_label_slice_pair *label = u64_scene_label_slice_pair_map_get(sides->labels, id);
        wire_string(buf, label ? label->second : (struct slice){});
        struct slice_option name = core_engine_core_engine_test_identifier(s->engine, id);
        wire_string(buf, name.some ? name.value : (struct slice){});
        if (delta->dynamic_names) {
            if (name.some)
                u32_slice_map_put(&delta->names, id, name.value);
            else
                u32_slice_map_remove(&delta->names, id, nullptr);
        }
        wire_string(buf, image_source(u64_image_source_slice_pair_map_get(sides->images, id)));
        wire_string(buf, placeholder(sides, id));
        metadata(s, node, sent->dark);
        hybrid_field_hints(s, node, sent->dark);
    }
}
#endif
