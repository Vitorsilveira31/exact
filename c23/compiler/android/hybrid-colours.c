// android/hybrid/src/dynamic_colours.rs and jni/dynamic_colours.rs
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_DYNAMIC_COLOURS || EXACT_MATERIAL_BACKDROP)
#include "hybrid-delta-wire.h"

enum { PALETTE_WORDS = 2 * HYBRID_ROLE_COUNT, MAX_SCENE_DEPTH = 256 };
static_assert(PALETTE_WORDS == 24);

struct hybrid_colours {
#if EXACT_DYNAMIC_COLOURS
    uint32_t palette[PALETTE_WORDS];
    bool present;
#endif
    // An ancestor's paint can change accent ink and the solid fill behind glass.
    struct u32_u32_list_map chains;
    struct u32_u32_set_map dependents;
};

static struct hybrid_colours *colours(struct hybrid_session *s) {
    if (!s->colours)
        s->colours = NEW(struct hybrid_colours);
    return s->colours;
}

#if EXACT_DYNAMIC_COLOURS
JNIEXPORT jboolean JNICALL Java_exact_android_DynamicPaletteNative_setDynamicPalette(JNIEnv *env, jclass,
                                                                                     jlong handle,
                                                                                     jintArray roles) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    if (!roles) {
        hybrid_refuse(env, TEXT("dynamic-palette.null: expected 24 words"));
        return false;
    }
    jsize length = (*env)->GetArrayLength(env, roles);
    if ((*env)->ExceptionCheck(env))
        return false;
    if (length != PALETTE_WORDS) {
        hybrid_refuse(env, format("dynamic-palette.length: expected 24 words, got {}", length));
        return false;
    }
    jint words[PALETTE_WORDS];
    (*env)->GetIntArrayRegion(env, roles, 0, length, words);
    if ((*env)->ExceptionCheck(env))
        return false;
    struct hybrid_colours *state = colours(s);
    if (state->present && !memcmp(state->palette, words, sizeof words))
        return false;
    memcpy(state->palette, words, sizeof words);
    state->present = true;
    if (s->delta.snapshot.roots.count)
        s->pending_theme_refresh = true;
    return true;
}

bool hybrid_palette(const struct hybrid_session *s, enum hybrid_material_role role, bool dark,
                    uint32_t *argb) {
    if (!s->colours || !s->colours->present || (unsigned)role >= HYBRID_ROLE_COUNT)
        return false;
    *argb = s->colours->palette[(dark ? HYBRID_ROLE_COUNT : 0) + role];
    return true;
}
#endif

static uint32_t to_argb(uint32_t rgba) {
    return (rgba >> 8) | (rgba << 24);
}

static uint32_t over(uint32_t foreground, uint32_t background) {
    uint32_t a = foreground >> 24;
    uint32_t opaque = 0xff000000;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        uint32_t f = (foreground >> shift) & 255;
        uint32_t b = (background >> shift) & 255;
        opaque |= ((f * a + b * (255 - a) + 127) / 255) << shift;
    }
    return opaque;
}

enum fill_kind { UNBACKED, PLATFORM, COMPOSITED };
struct surface {
    uint32_t argb;
    enum fill_kind fill;
    bool dark;
};

#if EXACT_DYNAMIC_COLOURS
static uint32_t to_rgba(uint32_t argb) {
    return (argb << 8) | (argb >> 24);
}

static uint32_t alpha(uint32_t argb, unsigned percent) {
    return (((argb >> 24) * percent + 50) / 100 << 24) | (argb & 0xffffff);
}

static float linear(uint8_t byte) {
    float c = byte / 255.f;
    return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

static uint32_t contrast(uint32_t opaque) {
    // WCAG 2.1. The black and white contrast ratios are equal at sqrt(1.05 * .05) - .05.
    float luminance =
        0.2126f * linear(opaque >> 16) + 0.7152f * linear(opaque >> 8) + 0.0722f * linear(opaque);
    return luminance > 0.17912878f ? 0xff000000 : 0xffffffff;
}

static bool follows(enum colour_role role) {
    switch (role) {
    case COLOUR_ROLE_ACCENT_COLOR:
    case COLOUR_ROLE_ACCENT_COLOR_TEXT:
    case COLOUR_ROLE_LINK_TEXT:
    case COLOUR_ROLE_LINK:
    case COLOUR_ROLE_BUTTON_TEXT:
    case COLOUR_ROLE_HIGHLIGHT:
    case COLOUR_ROLE_SYMBOL:
        return true;
    default:
        return false;
    }
}

struct material_mapping {
    enum hybrid_material_role role;
    unsigned opacity;
};

static const struct material_mapping material[] = {
    [COLOUR_ROLE_CANVAS] = {HYBRID_SURFACE, 100},
    [COLOUR_ROLE_BACKGROUND] = {HYBRID_SURFACE, 100},
    [COLOUR_ROLE_CANVAS_TEXT] = {HYBRID_ON_SURFACE, 100},
    [COLOUR_ROLE_LABEL] = {HYBRID_ON_SURFACE, 100},
    [COLOUR_ROLE_FIELD_TEXT] = {HYBRID_ON_SURFACE, 100},
    [COLOUR_ROLE_HIGHLIGHT_TEXT] = {HYBRID_ON_SURFACE, 100},
    [COLOUR_ROLE_SECONDARY_LABEL] = {HYBRID_ON_SURFACE_VARIANT, 100},
    [COLOUR_ROLE_PLACEHOLDER] = {HYBRID_ON_SURFACE_VARIANT, 100},
    [COLOUR_ROLE_TERTIARY_LABEL] = {HYBRID_ON_SURFACE, 38},
    [COLOUR_ROLE_GRAY_TEXT] = {HYBRID_ON_SURFACE, 38},
    [COLOUR_ROLE_QUATERNARY_LABEL] = {HYBRID_ON_SURFACE, 12},
    [COLOUR_ROLE_SEPARATOR] = {HYBRID_OUTLINE_VARIANT, 100},
    [COLOUR_ROLE_OPAQUE_SEPARATOR] = {HYBRID_OUTLINE_VARIANT, 100},
    [COLOUR_ROLE_ACCENT_COLOR] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_LINK_TEXT] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_LINK] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_BUTTON_TEXT] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_SYSTEM_BLUE] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_SYMBOL] = {HYBRID_PRIMARY, 100},
    [COLOUR_ROLE_ACCENT_COLOR_TEXT] = {HYBRID_ON_PRIMARY, 100},
    [COLOUR_ROLE_FIELD] = {HYBRID_SURFACE_CONTAINER_HIGHEST, 100},
    [COLOUR_ROLE_FILL] = {HYBRID_SURFACE_CONTAINER_HIGHEST, 100},
    [COLOUR_ROLE_SECONDARY_FILL] = {HYBRID_SURFACE_CONTAINER_HIGHEST, 100},
    [COLOUR_ROLE_TERTIARY_FILL] = {HYBRID_SURFACE_CONTAINER_HIGHEST, 100},
    [COLOUR_ROLE_QUATERNARY_FILL] = {HYBRID_SURFACE_CONTAINER_HIGHEST, 100},
    [COLOUR_ROLE_BUTTON_FACE] = {HYBRID_SECONDARY_CONTAINER, 100},
    [COLOUR_ROLE_SECONDARY_BACKGROUND] = {HYBRID_SURFACE_CONTAINER_LOW, 100},
    [COLOUR_ROLE_GROUPED_BACKGROUND] = {HYBRID_SURFACE_CONTAINER_LOW, 100},
    [COLOUR_ROLE_SECONDARY_GROUPED_BACKGROUND] = {HYBRID_SURFACE_CONTAINER, 100},
    [COLOUR_ROLE_TERTIARY_BACKGROUND] = {HYBRID_SURFACE_CONTAINER, 100},
    [COLOUR_ROLE_TERTIARY_GROUPED_BACKGROUND] = {HYBRID_SURFACE_CONTAINER_HIGH, 100},
    [COLOUR_ROLE_HIGHLIGHT] = {HYBRID_PRIMARY, 40},
    [COLOUR_ROLE_SYSTEM_RED] = {HYBRID_ERROR, 100},
};

static bool palette_role(const struct hybrid_session *s, enum colour_role role, bool dark, uint32_t *argb) {
    if (!role || role >= sizeof material / sizeof material[0])
        return false;
    struct material_mapping mapping = material[role];
    if (mapping.opacity && hybrid_palette(s, mapping.role, dark, argb)) {
        *argb = alpha(*argb, mapping.opacity);
        return true;
    }
    const struct color_role *neutral = metrics_role_of(role - 1);
    if (!neutral)
        return false;
    *argb = to_argb(dark ? neutral->neutral_dark : neutral->neutral_light);
    return true;
}

static struct colour_roles paint_roles(const struct snapshot_snapshot *snap, uint32_t id) {
    const struct scene_sides *sides = &snap->sides;
    const struct colour_roles_slice_pair *row =
        u64_colour_roles_slice_pair_map_get(colour_roles_of(sides), id);
    struct colour_roles roles = row ? row->first : (struct colour_roles){};
    const struct scene_item *item = snapshot_snapshot_item(snap, id);
    if (!item)
        return roles;
    uint32_t kind = item->node.kind;
    bool disabled = item->node.flags & FLAG_DISABLED;
    bool slider = EXACT_ANDROID_SLIDER && kind == SCENE_KIND_RANGE;
    bool refresh = false;
#if EXACT_PULL_REFRESH
    refresh = u64_scene_refresh_slice_pair_map_has(sides->refreshes, id);
#endif
    if (slider && disabled)
        roles.tint = COLOUR_ROLE_GRAY_TEXT;
    else if (kind == SCENE_KIND_PROGRESS || slider || refresh)
        roles.tint = COLOUR_ROLE_ACCENT_COLOR;
    else if (EXACT_ANDROID_TOGGLES && (kind == SCENE_KIND_CHECKBOX || kind == SCENE_KIND_SWITCH)) {
        const struct scene_authored_slice_pair *a = u64_scene_authored_slice_pair_map_get(sides->roles, id);
        roles.tint = disabled                                ? COLOUR_ROLE_GRAY_TEXT
                     : a && (a->first.state & STATE_CHECKED) ? COLOUR_ROLE_ACCENT_COLOR
                                                             : COLOUR_ROLE_SECONDARY_LABEL;
    } else if (kind == SCENE_KIND_BUTTON) {
        const struct button_face_slice_pair *face =
            u64_button_face_slice_pair_map_get(sides->button_faces, id);
        if (!face)
            return roles;
        const struct scene_effect_slice_pair *ef = u64_scene_effect_slice_pair_map_get(sides->effects, id);
        disabled &= !ef || !ef->first.disabled_styled;
        enum colour_role bg = COLOUR_ROLE_NONE, ink;
        switch (face->first.style) {
        case 2:
            bg = COLOUR_ROLE_BUTTON_FACE;
            ink = COLOUR_ROLE_CANVAS_TEXT;
            break;
        case 3:
        case 7:
            bg = COLOUR_ROLE_HIGHLIGHT;
            ink = COLOUR_ROLE_ACCENT_COLOR;
            break;
        case 4:
        case 8:
            bg = COLOUR_ROLE_ACCENT_COLOR;
            ink = COLOUR_ROLE_ACCENT_COLOR_TEXT;
            break;
        case 6: {
            enum colour_role edge = disabled ? COLOUR_ROLE_QUATERNARY_LABEL : COLOUR_ROLE_SEPARATOR;
            enum colour_role *edges[] = {&roles.top, &roles.right, &roles.bottom, &roles.left};
            for (unsigned i = 0; i < 4; i++)
                if (!*edges[i])
                    *edges[i] = edge;
            ink = COLOUR_ROLE_ACCENT_COLOR;
            break;
        }
        default:
            return roles;
        }
        if (!roles.background && bg)
            roles.background = disabled ? COLOUR_ROLE_QUATERNARY_LABEL : bg;
        if (!roles.text && !u64_text_colour_slice_pair_map_has(sides->colours, id))
            roles.text = disabled ? COLOUR_ROLE_CANVAS_TEXT : ink;
    }
    return roles;
}

static struct u32_option effective_accent(const struct snapshot_snapshot *snap, uint32_t node, bool dark) {
    if (!snap->sides.scopes.count)
        return (struct u32_option){};
    struct u32_option at = {true, node};
    for (unsigned depth = 0; at.some && depth < MAX_SCENE_DEPTH; depth++) {
        const struct scene_colour_scope_slice_pair *scope =
            u64_scene_colour_scope_slice_pair_map_get(snap->sides.scopes, at.value);
        if (scope && scope->first.accent == 2)
            return (struct u32_option){true, to_argb(dark ? scope->first.dark : scope->first.light)};
        if (scope && scope->first.accent == 1)
            break;
        at = snapshot_snapshot_parent(snap, at.value);
    }
    return (struct u32_option){};
}

static bool uses_role(const struct snapshot_snapshot *snap, uint32_t id, bool (*test)(enum colour_role)) {
    const struct image_style_slice_pair *image = u64_image_style_slice_pair_map_get(snap->sides.imagery, id);
    if (image && test(image->first.symbol_ink))
        return true;
    struct colour_roles r = paint_roles(snap, id);
    return test(r.background) || test(r.top) || test(r.right) || test(r.bottom) || test(r.left)
           || test(r.text) || test(r.tint) || test(r.symbol_tint);
}

bool hybrid_follows_accent(const struct hybrid_session *s, uint32_t node) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
#if EXACT_HOVER_LOOK
    const struct hover_feedback_slice_pair *hover =
        u64_hover_feedback_slice_pair_map_get(hover_feedback_of(&snap->sides), node);
    if (hover) {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            if (follows((hover->first.border_roles >> shift) & 255)
                || follows((hover->first.roles >> shift) & 255))
                return true;
        }
    }
#endif
    return uses_role(snap, node, follows);
}

static bool resolve_role(const struct hybrid_session *s, enum colour_role role, bool dark,
                         struct u32_option accent, struct surface behind, uint32_t *argb) {
    if (role == COLOUR_ROLE_ACCENT_COLOR_TEXT) {
        // An opaque platform accent keeps Material OnPrimary until another paint covers it.
        if (behind.fill == PLATFORM && behind.dark == dark)
            return palette_role(s, role, dark, argb);
        if (behind.fill != UNBACKED) {
            *argb = contrast(behind.argb);
            return true;
        }
        if (accent.some) {
            *argb = contrast(over(accent.value, behind.argb));
            return true;
        }
    }
    if (accent.some && follows(role)) {
        *argb = role == COLOUR_ROLE_HIGHLIGHT ? alpha(accent.value, 40) : accent.value;
        return true;
    }
    return palette_role(s, role, dark, argb);
}
#endif

static bool field_surface(const struct scene_node *n) {
    return !(n->flags & FIELDBARE) && (n->kind == SCENE_KIND_FIELD || hybrid_picker(n->kind));
}

// Walk the same paints, glass tints and fallback fields as the delta encoder, from root to leaf.
static struct surface resolve_surface(const struct hybrid_session *s, uint32_t node, bool include_self) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    const struct scene_sides *sides = &snap->sides;
    uint32_t chain[MAX_SCENE_DEPTH];
    unsigned count = 0;
    struct u32_option at =
        include_self ? (struct u32_option){true, node} : snapshot_snapshot_parent(snap, node);
    while (at.some && count < MAX_SCENE_DEPTH) {
        chain[count++] = at.value;
        at = snapshot_snapshot_parent(snap, at.value);
    }
    struct surface surface = {};
#if EXACT_DYNAMIC_COLOURS
    if (!palette_role(s, COLOUR_ROLE_CANVAS, s->dark, &surface.argb))
        surface.argb = s->dark ? 0xff000000 : 0xffffffff;
#else
    surface.argb = s->dark ? 0xff0f172a : 0xfff8fafc;
#endif
    while (count) {
        uint32_t id = chain[--count];
        bool dark = hybrid_effective_dark(s, id);
        uint32_t bg = 0;
#if EXACT_DYNAMIC_COLOURS
        enum colour_role role = paint_roles(snap, id).background;
        struct u32_option accent = follows(role) ? effective_accent(snap, id, dark) : (struct u32_option){};
        bool resolved = resolve_role(s, role, dark, accent, surface, &bg);
        bool platform = role == COLOUR_ROLE_ACCENT_COLOR && !accent.some && (bg >> 24) == 255;
#else
        bool resolved = false;
#endif
        if (!resolved) {
            const struct scene_paint_slice_pair *paint =
                u64_scene_paint_slice_pair_map_get(sides->paints, id);
            if (paint)
                bg = to_argb(dark ? paint->first.background_dark : paint->first.background_light);
        }
        if (!(bg >> 24)) {
            const struct button_face_slice_pair *face =
                u64_button_face_slice_pair_map_get(sides->button_faces, id);
            bg = to_argb(hybrid_fallback_fill(sides, id, dark, face ? &face->first : nullptr));
        }
        if (!(bg >> 24)) {
            const struct scene_item *item = snapshot_snapshot_item(snap, id);
            if (item && field_surface(&item->node)) {
                bg = dark ? 0xff1e293b : 0xfff1f5f9;
#if EXACT_DYNAMIC_COLOURS
                hybrid_palette(s, HYBRID_SURFACE_CONTAINER_HIGHEST, dark, &bg);
#endif
            }
        }
        if (bg >> 24)
            surface.argb = over(bg, surface.argb);
#if EXACT_DYNAMIC_COLOURS
        if ((bg >> 24) && surface.fill != UNBACKED)
            surface.fill = COMPOSITED;
        if (role == COLOUR_ROLE_ACCENT_COLOR || role == COLOUR_ROLE_ACCENT_COLOR_TEXT) {
            surface.fill = platform ? PLATFORM : COMPOSITED;
            surface.dark = dark;
        }
#endif
    }
    return surface;
}

uint32_t hybrid_glass_surface(const struct hybrid_session *s, uint32_t node, bool) {
    return resolve_surface(s, node, true).argb;
}

#if EXACT_DYNAMIC_COLOURS
bool hybrid_resolve_ink(const struct hybrid_session *s, uint32_t node, bool dark, enum colour_role role,
                        uint32_t *argb) {
    struct u32_option accent =
        follows(role) ? effective_accent(&s->delta.snapshot, node, dark) : (struct u32_option){};
    struct surface surface =
        role == COLOUR_ROLE_ACCENT_COLOR_TEXT ? resolve_surface(s, node, true) : (struct surface){};
    return resolve_role(s, role, dark, accent, surface, argb);
}

void hybrid_paint_roles(const struct hybrid_session *s, uint32_t node, bool dark, uint32_t *background,
                        uint32_t borders[4]) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    struct colour_roles r = paint_roles(snap, node);
    enum colour_role sides[4] = {r.top, r.right, r.bottom, r.left};
    bool contrast_border = false;
    bool scoped = follows(r.background);
    for (unsigned i = 0; i < 4; i++) {
        scoped |= follows(sides[i]);
        contrast_border |= sides[i] == COLOUR_ROLE_ACCENT_COLOR_TEXT;
    }
    struct u32_option accent = scoped ? effective_accent(snap, node, dark) : (struct u32_option){};
    struct surface surface =
        r.background == COLOUR_ROLE_ACCENT_COLOR_TEXT ? resolve_surface(s, node, false) : (struct surface){};
    uint32_t argb;
    if (resolve_role(s, r.background, dark, accent, surface, &argb))
        *background = to_rgba(argb);
    if (contrast_border)
        surface = resolve_surface(s, node, true);
    for (unsigned i = 0; i < 4; i++) {
        if (!resolve_role(s, sides[i], dark, accent, surface, &argb))
            continue;
        uint32_t rgba = to_rgba(argb);
        borders[i] = (r.inset & (1u << i)) ? border_inset_rgba(rgba, i == 0 || i == 3) : rgba;
    }
}

bool hybrid_text_roles(const struct hybrid_session *s, uint32_t node, bool dark, bool symbol,
                       uint32_t *argb) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    struct colour_roles roles = paint_roles(snap, node);
    enum colour_role role = roles.tint ? roles.tint : roles.text;
    if (symbol) {
        const struct image_style_slice_pair *image =
            u64_image_style_slice_pair_map_get(snap->sides.imagery, node);
        if (image && !image->first.symbol_ink && image->first.tint)
            return false;
        role = image && image->first.symbol_ink ? image->first.symbol_ink : roles.symbol_tint;
    }
    return hybrid_resolve_ink(s, node, dark, role, argb);
}

bool hybrid_resolve_look(const struct hybrid_session *s, uint32_t node, bool dark, enum colour_role role,
                         uint32_t *argb) {
    struct u32_option accent =
        follows(role) ? effective_accent(&s->delta.snapshot, node, dark) : (struct u32_option){};
    struct surface surface = {};
    if (role == COLOUR_ROLE_ACCENT_COLOR_TEXT && accent.some)
        palette_role(s, COLOUR_ROLE_CANVAS, dark, &surface.argb);
    return resolve_role(s, role, dark, accent, surface, argb);
}

static bool accent_text(enum colour_role role) {
    return role == COLOUR_ROLE_ACCENT_COLOR_TEXT;
}
#endif

static uint8_t surface_mask(const struct hybrid_session *s, uint32_t id) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    uint8_t mask = 0;
#if EXACT_DYNAMIC_COLOURS
    if (uses_role(snap, id, accent_text))
        mask |= PAINT | TEXT_STYLE;
#if EXACT_CARET_COLOR
    if (u64_field_hints_slice_pair_map_has(snap->sides.fields, id) && accent_text(hybrid_caret_role(s, id)))
        mask |= META_STRING;
#endif
#endif
#if EXACT_MATERIAL_BACKDROP
    const struct scene_material_slice_pair *material =
        u64_scene_material_slice_pair_map_get(snap->sides.materials, id);
    if (material && material->first.tinted) {
        uint8_t light = material->first.tint_light, dark = material->first.tint_dark;
        if ((light && light < 255) || (dark && dark < 255))
            mask |= PAINT;
    }
#endif
    return mask;
}

void hybrid_surface_clear(struct hybrid_session *s) {
    if (s->colours) {
        s->colours->chains = (struct u32_u32_list_map){};
        s->colours->dependents = (struct u32_u32_set_map){};
    }
}

void hybrid_surface_remove(struct hybrid_session *s, uint32_t id) {
    struct hybrid_colours *state = s->colours;
    struct u32_list chain = {};
    if (!state || !u32_u32_list_map_remove(&state->chains, id, &chain))
        return;
    EACH (ancestor, chain) {
        struct u32_set *dependents = u32_u32_set_map_get(state->dependents, *ancestor);
        if (dependents) {
            u32_set_remove(dependents, id);
            if (!dependents->count)
                u32_u32_set_map_remove(&state->dependents, *ancestor, nullptr);
        }
    }
}

void hybrid_surface_track(struct hybrid_session *s, uint32_t id) {
    if (!surface_mask(s, id)) {
        hybrid_surface_remove(s, id);
        return;
    }
    uint32_t nodes[MAX_SCENE_DEPTH];
    struct u32_list chain = {nodes, 0, MAX_SCENE_DEPTH};
    struct u32_option at = {true, id};
    while (at.some && chain.count < MAX_SCENE_DEPTH) {
        nodes[chain.count++] = at.value;
        at = snapshot_snapshot_parent(&s->delta.snapshot, at.value);
    }
    struct hybrid_colours *state = colours(s);
    const struct u32_list *last = u32_u32_list_map_get(state->chains, id);
    if (last && u32_list_equal(*last, chain))
        return;
    hybrid_surface_remove(s, id);
    u32_u32_list_map_put(&state->chains, id, COPY(chain));
    EACH (ancestor, chain)
        u32_set_add(u32_u32_set_map_entry(&state->dependents, *ancestor, nullptr), id);
}

void hybrid_colour_changes(struct hybrid_session *s, const struct scene_revision *rev,
                           struct hybrid_patch *patch) {
    const struct snapshot_snapshot *snap = &s->delta.snapshot;
    struct u32_set changed = {};
#if EXACT_DYNAMIC_COLOURS
    EACH (row, rev->colour_roles) {
        hybrid_mark(patch, snap, row->node, PAINT | TEXT_STYLE);
        u32_set_add(&changed, row->node);
    }
#endif
    EACH (row, rev->nodes) {
        if (row->kind == SCENE_KIND_BUTTON
            && u64_button_face_slice_pair_map_has(snap->sides.button_faces, row->node)) {
            hybrid_mark(patch, snap, row->node, PAINT | TEXT_STYLE);
            u32_set_add(&changed, row->node);
        }
        if ((EXACT_ANDROID_TOGGLES && (row->kind == SCENE_KIND_CHECKBOX || row->kind == SCENE_KIND_SWITCH))
            || (EXACT_ANDROID_SLIDER && row->kind == SCENE_KIND_RANGE))
            hybrid_mark(patch, snap, row->node, TEXT_STYLE);
        const struct hybrid_sent *old = hybrid_sent_map_get(s->delta.sent, row->node);
        const struct scene_item *item = snapshot_snapshot_item(snap, row->node);
        if (old && item && !u32_list_equal(old->children, item->children))
            u32_set_add(&changed, row->node);
    }
    EACH (row, rev->roles)
        if (EXACT_ANDROID_TOGGLES)
            hybrid_mark(patch, snap, row->node, TEXT_STYLE);
    EACH (row, rev->removals) {
        uint32_t id = row->key;
        switch (row->table) {
        case SCENE_TABLE_NODE:
            hybrid_surface_remove(s, id);
            u32_set_add(&changed, id);
            break;
        case SCENE_TABLE_COLOUR_ROLES:
            hybrid_mark(patch, snap, id, PAINT | TEXT_STYLE);
            u32_set_add(&changed, id);
            break;
        case SCENE_TABLE_BUTTON_FACE:
        case SCENE_TABLE_PAINT:
        case SCENE_TABLE_MATERIAL:
        case SCENE_TABLE_COLOUR_SCOPE:
            u32_set_add(&changed, id);
            break;
        default:
            break;
        }
    }
    if (!s->colours || !s->colours->chains.count)
        return;
    EACH (row, rev->paints)
        u32_set_add(&changed, row->node);
    EACH (row, rev->materials)
        u32_set_add(&changed, row->node);
    EACH (row, rev->scopes)
        u32_set_add(&changed, row->node);
    EACH (row, rev->button_faces)
        u32_set_add(&changed, row->node);
    struct u32_set affected = {};
    EACH (id, changed) {
        const struct u32_set *dependents = u32_u32_set_map_get(s->colours->dependents, *id);
        if (dependents)
            EACH (node, *dependents)
                u32_set_add(&affected, *node);
    }
    EACH (id, affected)
        hybrid_mark(patch, snap, *id, surface_mask(s, *id));
}
#endif
