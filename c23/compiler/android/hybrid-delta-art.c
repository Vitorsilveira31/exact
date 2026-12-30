// android/hybrid/src/vectors.rs, transforms.rs, gradients.rs and schemed_rows.rs.
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_VECTORS || EXACT_TRANSFORMS || EXACT_GRADIENTS || EXACT_INLINE_ATOMS \
                      || EXACT_FIELD_DECORATIONS)
#include "hybrid-delta-wire.h"

static uint8_t fields(const struct hybrid_patch *patch, uint32_t id) {
    return patch->whole ? ALL_FIELDS : *u32_u8_map_get(patch->masks, id);
}

#if EXACT_VECTORS || EXACT_TRANSFORMS
static void start_tail(struct u8_list *buf, uint32_t magic, uint8_t flags,
                       struct u32_set removed, uint32_t rows) {
    wire_word(buf, magic);
    PUSH(buf, flags);
    wire_word(buf, removed.count);
    wire_bytes(buf, removed.at, removed.count * sizeof *removed.at);
    wire_word(buf, rows);
}

#endif
#if EXACT_VECTORS
#if EXACT_BOUND_SHAPES
JNIEXPORT const uint8_t bound_shapes_marker __asm__("EXACT_BOUND_SHAPES") = 1;
#endif
#if EXACT_BOUND_DASHES
JNIEXPORT const uint8_t bound_dashes_marker __asm__("EXACT_BOUND_DASHES") = 1;
#endif

static void mark_svg(const struct snapshot_snapshot *scene, struct u32_set *dirty, uint32_t id) {
    for (unsigned depth = 0; depth < 256; depth++) {
        const struct scene_item *item = snapshot_snapshot_item(scene, id);
        if (item && item->node.kind == SCENE_KIND_SVG) {
            u32_set_add(dirty, id);
            break;
        }
        struct u32_option parent = snapshot_snapshot_parent(scene, id);
        if (!parent.some)
            break;
        id = parent.value;
    }
}

static void vector_part(struct u8_list *buf, const struct vector_paint_slice_pair *part,
                        uint32_t site, bool dark) {
    const struct vector_paint *p = &part->first;
    uint8_t flags = !!p->fill | (!!p->stroke << 1) | (!!p->current << 2);
#if EXACT_BOUND_SHAPES || EXACT_BOUND_DASHES
    struct slice outline = part->second, list = {};
    slice_split_once(part->second, TEXT(";"), &outline, &list);
#endif
#if EXACT_BOUND_SHAPES
    if (outline.length || p->radius || p->stroke_width || p->stroke_opacity)
        flags |= 8;
#endif
#if EXACT_BOUND_DASHES
    if (list.length || p->dash_offset)
        flags |= 16;
#endif
    wire_word(buf, site);
    PUSH(buf, flags);
    wire_word(buf, p->fill ? wire_argb(dark ? p->fill_dark : p->fill_light) : 0);
    wire_word(buf, p->stroke ? wire_argb(dark ? p->stroke_dark : p->stroke_light) : 0);
    wire_word(buf, p->current ? wire_argb(dark ? p->dark : p->light) : 0);
#if EXACT_BOUND_SHAPES
    if (flags & 8) {
        wire_float(buf, p->radius);
        wire_float(buf, p->stroke_width);
        wire_float(buf, p->stroke_opacity);
        wire_string(buf, outline);
    }
#endif
#if EXACT_BOUND_DASHES
    if (flags & 16) {
        wire_float(buf, p->dash_offset);
        struct f32_list lengths = {};
        EACH (piece, slice_split(list, TEXT(" "))) {
            float length;
            if (slice_f32(*piece, &length))
                PUSH(&lengths, length);
        }
        wire_word(buf, lengths.count);
        wire_bytes(buf, lengths.at, lengths.count * sizeof *lengths.at);
    }
#endif
}

static void vector_row(struct hybrid_session *s, uint32_t id) {
    struct u8_list *buf = &s->delta.bytes;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct u64_vector_paint_slice_pair_map vectors = scene->sides.vectors;
    const struct vector_paint *root = &u64_vector_paint_slice_pair_map_get(vectors, id)->first;
    bool dark = hybrid_effective_dark(s, id);
    struct u32_u32_map parts = {};
    struct u32_set seen = {};
    struct u32_list stack = {};
    PUSH(&stack, id);
    while (stack.count) {
        uint32_t node = *POP(&stack);
        if (!u32_set_add(&seen, node))
            continue;
        const struct vector_paint_slice_pair *part = u64_vector_paint_slice_pair_map_get(vectors, node);
        if (part && part->first.site >= root->site)
            u32_u32_map_put(&parts, part->first.site - root->site, node);
        const struct scene_item *item = snapshot_snapshot_item(scene, node);
        if (item)
            EXTEND(&stack, item->children);
    }
    wire_word(buf, id);
    wire_word(buf, root->site);
    PUSH(buf, dark | (!!root->current << 1));
    wire_word(buf, root->current ? wire_argb(dark ? root->dark : root->light) : 0);
    wire_word(buf, parts.count);
    EACH (part, parts)
        vector_part(buf, u64_vector_paint_slice_pair_map_get(vectors, part->value), part->key, dark);
}

static void vectors(struct hybrid_session *s, const struct scene_revision *rev,
                    const struct hybrid_patch *patch) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct u32_set *live = &s->delta.vectors;
    struct u32_set dirty = {}, removed = {}, rows = {};
    if (patch->whole) {
        live->count = 0;
    } else if (rev) {
        EACH (row, rev->vectors)
            mark_svg(scene, &dirty, row->node);
        EACH (rem, rev->removals) {
            if (rem->table != SCENE_TABLE_VECTOR_PAINT && rem->table != SCENE_TABLE_NODE)
                continue;
            uint32_t id = rem->key;
            if (u32_set_has(*live, id) && !u64_vector_paint_slice_pair_map_has(scene->sides.vectors, id)) {
                u32_set_remove(live, id);
                u32_set_add(&removed, id);
            } else if (rem->table == SCENE_TABLE_VECTOR_PAINT) {
                mark_svg(scene, &dirty, id);
            }
        }
    }
    EACH (id, patch->nodes) {
        const struct scene_item *item = snapshot_snapshot_item(scene, *id);
        if (item->node.kind == SCENE_KIND_SVG && ((fields(patch, *id) & PAINT) || !u32_set_has(*live, *id)))
            u32_set_add(&dirty, *id);
    }
    EACH (id, dirty) {
        if (u64_vector_paint_slice_pair_map_has(scene->sides.vectors, *id)) {
            u32_set_add(live, *id);
            u32_set_remove(&removed, *id);
            u32_set_add(&rows, *id);
        }
    }
    if (!removed.count && !rows.count)
        return;
    start_tail(&s->delta.bytes, 0x45585643, patch->whole, removed, rows.count);
    EACH (id, rows)
        vector_row(s, *id);
}
#endif

#if EXACT_TRANSFORMS
struct transform_values {
    float columns[6];
};
MAP(transform_rows, uint32_t, struct transform_values, u32_order);

static void transform(struct hybrid_delta *delta, struct transform_rows *rows, uint32_t id, bool changed) {
    const struct transform_slice_pair *row = u64_transform_slice_pair_map_get(delta->snapshot.sides.transforms, id);
    if (!row)
        return;
    const struct transform *t = &row->first;
    float angle = fmodf(t->axis_z < 0 ? -t->angle : t->angle, 360);
    if (t->tx || t->ty || t->tx_pct || t->ty_pct || t->tz || angle)
        u32_set_add(&delta->transforms, id);
    else if (changed)
        u32_set_remove(&delta->transforms, id);
    else
        return;
    transform_rows_put(rows, id, (struct transform_values){{t->tx, t->ty, t->tx_pct, t->ty_pct, t->tz, angle}});
}

static void transforms(struct hybrid_delta *delta, const struct scene_revision *rev,
                       const struct hybrid_patch *patch) {
    struct transform_rows rows = {};
    struct u32_set removed = {};
    if (patch->whole) {
        delta->transforms.count = 0;
    } else if (rev) {
        EACH (row, rev->transforms)
            transform(delta, &rows, row->node, true);
        EACH (rem, rev->removals) {
            if (rem->table != SCENE_TABLE_TRANSFORM && rem->table != SCENE_TABLE_NODE)
                continue;
            uint32_t id = rem->key;
            if (!u64_transform_slice_pair_map_has(delta->snapshot.sides.transforms, id)
                && u32_set_remove(&delta->transforms, id))
                u32_set_add(&removed, id);
        }
    }
    EACH (id, patch->nodes) {
        if (!transform_rows_has(rows, *id)
            && (fields(patch, *id) == ALL_FIELDS || !u32_set_has(delta->transforms, *id)))
            transform(delta, &rows, *id, false);
    }
    if (!rows.count && !removed.count)
        return;
    bool rotated = false;
    EACH (row, rows)
        rotated |= row->value.columns[5] != 0;
    struct u8_list *buf = &delta->bytes;
    start_tail(buf, 0x45585446, patch->whole | (rotated << 1), removed, rows.count);
    EACH (row, rows) {
        wire_word(buf, row->key);
        wire_bytes(buf, row->value.columns, (rotated ? 6 : 5) * sizeof(float));
    }
}
#endif

#if EXACT_INLINE_ATOMS
static struct slice symbol_paths(struct slice wire) {
    const struct slice marker = TEXT("\",2,\"");
    struct slice_list parts = slice_split(wire, marker);
    if (parts.count < 2)
        return wire;
    struct builder out = {};
    put(&out, parts.at[0]);
    for (uint32_t i = 1; i < parts.count; i++) {
        struct slice name = parts.at[i], rest = {};
        slice_split_once(parts.at[i], TEXT("\""), &name, &rest);
        put(&out, marker);
        put(&out, hybrid_symbol_image(name));
        put_text(&out, "\"");
        put(&out, rest);
    }
    return built(&out);
}
#endif

#if EXACT_GRADIENTS
static void gradient(struct u8_list *buf, const struct linear_gradient *row, bool dark) {
    wire_float(buf, row->start_x);
    wire_float(buf, row->start_y);
    wire_float(buf, row->end_x);
    wire_float(buf, row->end_y);
    const struct gradient_ramp *ramp = dark ? &row->dark : &row->light;
    PUSH(buf, ramp->count);
    for (uint32_t i = 0; i < ramp->count; i++) {
        wire_float(buf, ramp->stops.at[i].at);
        wire_word(buf, wire_argb(ramp->stops.at[i].rgba));
    }
}
#endif

#if EXACT_GRADIENTS || EXACT_INLINE_ATOMS || EXACT_FIELD_DECORATIONS
// A scope can repaint a node without replacing its table row. Remember which
// scheme the canvas has so unrelated paint changes leave the table alone.
static void schemed(struct hybrid_session *s, const struct scene_revision *rev,
                    const struct hybrid_patch *patch, struct u32_bool_map *sent,
                    const struct side *side, uint32_t magic) {
    const struct side_map *map = side_of(side, &s->delta.snapshot.sides);
    struct u32_list removed = {};
    struct u32_set removed_text = {};
    struct u32_bool_map dirty = {};
    if (patch->whole) {
        sent->count = 0;
    } else if (rev) {
        EACH (rem, rev->removals) {
            if (rem->table != side->table && rem->table != SCENE_TABLE_NODE)
                continue;
            uint32_t id = rem->key;
            if (side_find(side, map, id) != NONE || !u32_bool_map_remove(sent, id, nullptr))
                continue;
            if (side->table == SCENE_TABLE_LINEAR_GRADIENT)
                PUSH(&removed, id);
            else
                u32_set_add(&removed_text, id);
        }
        struct side_rows changed = *side_rows(side, rev);
        EACH_ROW(row, side, changed)
            u32_bool_map_put(&dirty, side_key(side, row), true);
    }
    EACH (id, patch->nodes) {
        uint8_t mask = fields(patch, *id);
        if ((mask & PAINT) && !u32_bool_map_has(dirty, *id))
            u32_bool_map_put(&dirty, *id, mask == ALL_FIELDS);
    }
    struct u32_u32_map rows = {};
    EACH (node, dirty) {
        uint32_t id = node->key;
        uint32_t index = side_find(side, map, id);
        if (index == NONE)
            continue;
        bool dark = hybrid_effective_dark(s, id);
        const bool *old = u32_bool_map_get(*sent, id);
        if (old && !node->value) {
            if (dark == *old)
                continue;
#if EXACT_GRADIENTS
            if (side->table == SCENE_TABLE_LINEAR_GRADIENT) {
                const struct linear_gradient *g = side_entry_row(side, map, index);
                if (gradient_ramp_equal(&g->light, &g->dark))
                    continue;
            }
#endif
        }
        u32_bool_map_put(sent, id, dark);
        u32_u32_map_put(&rows, id, index);
    }
    if (!rows.count && !removed.count && !removed_text.count)
        return;
    struct u8_list *buf = &s->delta.bytes;
    wire_word(buf, magic);
    if (side->table == SCENE_TABLE_LINEAR_GRADIENT) {
        PUSH(buf, patch->whole);
        wire_ids(buf, removed);
    } else {
        wire_word(buf, removed_text.count);
        wire_bytes(buf, removed_text.at, removed_text.count * sizeof *removed_text.at);
    }
    wire_word(buf, rows.count);
    EACH (row, rows) {
        uint32_t id = row->key;
        bool dark = *u32_bool_map_get(*sent, id);
        wire_word(buf, id);
#if EXACT_GRADIENTS
        if (side->table == SCENE_TABLE_LINEAR_GRADIENT) {
            gradient(buf, side_entry_row(side, map, row->value), dark);
            continue;
        }
#endif
        PUSH(buf, dark);
        struct slice text = *side_entry_text(side, map, row->value);
#if EXACT_INLINE_ATOMS
        if (side->table == SCENE_TABLE_MARKDOWN_RUNS)
            text = symbol_paths(text);
#endif
        wire_string(buf, text);
    }
}

static const struct side *paint_side(uint32_t table) {
    EACH_SIDE(side)
        if (side->table == table)
            return side;
    UNREACHABLE("scene paint table");
}
#endif

void hybrid_encode_art(struct hybrid_session *s, const struct scene_revision *rev,
                       const struct hybrid_patch *patch) {
#if EXACT_VECTORS
    vectors(s, rev, patch);
#endif
#if EXACT_TRANSFORMS
    transforms(&s->delta, rev, patch);
#endif
#if EXACT_GRADIENTS
    schemed(s, rev, patch, &s->delta.gradients, paint_side(SCENE_TABLE_LINEAR_GRADIENT), 0x45584752);
#endif
#if EXACT_INLINE_ATOMS
    schemed(s, rev, patch, &s->delta.atoms, paint_side(SCENE_TABLE_MARKDOWN_RUNS), 0x4d4f5441);
#endif
#if EXACT_FIELD_DECORATIONS
    schemed(s, rev, patch, &s->delta.decorations, paint_side(SCENE_TABLE_FIELD_DECORATIONS), 0x4f434544);
#endif
}
#endif
