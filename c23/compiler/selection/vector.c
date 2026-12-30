// vector/src/lib.rs and vector/src/lower.rs
#include "android.h"
#include "vector.h"

static const struct slice refused[] = {
    TEXT("gradients outside UIKit"), TEXT("focal points and repeated gradients"), TEXT("patterns"),
    TEXT("use"), TEXT("symbol"), TEXT("text"), TEXT("filters"), TEXT("masks with translucent or coloured paint"),
    TEXT("markers"), TEXT("nested svg"), TEXT("foreignObject"), TEXT("animations"), TEXT("percentage lengths"),
    TEXT("paint-order"), TEXT("vector-effect"), TEXT("transform-origin"), TEXT("miter-clip and arcs joins"),
    TEXT("mix-blend-mode"), TEXT("visibility"), TEXT("dynamic transform or opacity"),
};
const struct slice_list LOWER_REFUSED = {(void *)refused, sizeof refused / sizeof *refused, 0};

struct vector_bindings vector_bindings(const struct plan *plan, uint32_t site) {
    struct vector_bindings out = {};
    EACH (i, bindings_range_iter(plan_node(plan, site).bindings)) {
        struct bindings_row row = plan_binding(plan, *i);
        struct vector_binding_list *dst = row.kind == BINDING_KIND_PROP ? &out.props : &out.styles;
        struct lower_value value = lower_value(plan, row.expr);
        if (row.kind == BINDING_KIND_STYLE && value.kind == LOWER_VALUE_STR && vector_mode_published(plan, value.str))
            value = (struct lower_value){.kind = LOWER_VALUE_BOUND};
        uint32_t start = 0, end = dst->count;
        while (start < end) {
            uint32_t mid = start + (end - start) / 2;
            if (dst->at[mid].id < row.id)
                start = mid + 1;
            else
                end = mid;
        }
        if (start < dst->count && dst->at[start].id == row.id)
            dst->at[start].value = value;
        else
            INSERT(dst, start, (struct vector_binding){row.id, value});
    }
    return out;
}

bool vector_is_paint(enum ids_style_id style) {
    switch (style) {
    case IDS_STYLE_ID_FILL:
    case IDS_STYLE_ID_STROKE:
    case IDS_STYLE_ID_STROKE_WIDTH:
    case IDS_STYLE_ID_STROKE_LINECAP:
    case IDS_STYLE_ID_STROKE_LINEJOIN:
    case IDS_STYLE_ID_STROKE_MITERLIMIT:
    case IDS_STYLE_ID_STROKE_DASHARRAY:
    case IDS_STYLE_ID_STROKE_DASHOFFSET:
    case IDS_STYLE_ID_FILL_OPACITY:
    case IDS_STYLE_ID_STROKE_OPACITY:
    case IDS_STYLE_ID_FILL_RULE:
    case IDS_STYLE_ID_CLIP_RULE:
    case IDS_STYLE_ID_TEXT_COLOR:
        return true;
    default:
        return false;
    }
}

void vector_refuse(struct vector_lowering *l, uint32_t site, struct slice what, struct slice fix) {
    PUSH(&l->scratch.refusals, format("svg plan node {}: {}; {}", site, what, fix));
}

void vector_refuse_binding(struct vector_lowering *l, uint32_t site, enum binding_kind kind, uint16_t id,
                           struct slice what, struct slice fix) {
    // The package diagnostic names the site. Only the source checker needs the binding index.
    (void)kind;
    (void)id;
    vector_refuse(l, site, what, fix);
}

void vector_dynamic_style(struct vector_lowering *l, uint32_t site, enum ids_style_id style, struct slice fix) {
    vector_refuse(l, site, format("a dynamic {}", vector_attribute_name(vector_style_debug(style))), fix);
}

void vector_bad_clip(struct vector_lowering *l, uint32_t site, enum ids_style_id style, struct slice reason) {
    struct slice name = style == IDS_STYLE_ID_SVG_MASK ? TEXT("mask") : TEXT("clip-path");
    vector_refuse(l, site, format("{} {}", name, reason),
                  TEXT("Use one literal url(#id) per group or shape and define it in the same svg. "
                       "Nest groups for multiple effects."));
}

static struct vector_inherited initial_paint(void) {
    struct record_paint black = {.kind = RECORD_PAINT_COLOR, .color = {0xff, 0xff}};
    return (struct vector_inherited){
        .shape = record_shape_blank(black, 1.0f),
        .current = {.kind = RECORD_PAINT_CURRENT},
    };
}

static struct record_record initial_record(void) {
    return (struct record_record){.align = {.fit = true, .x = 1, .y = 1}};
}

static struct f32_x4_option view_box_values(struct view_box box) {
    return (struct f32_x4_option){.some = true, .value.at = {box.x, box.y, box.width, box.height}};
}

bool vector_template(struct slice bounds, struct slice paths, bool even_odd, struct record_record *out,
                     struct slice *error) {
    struct view_box_option box = vector_view_box(bounds);
    if (!box.some) {
        *error = TEXT("invalid template viewBox");
        return false;
    }
    struct record_record record = initial_record();
    record.view_box = view_box_values(box.value);
    struct record_shape style = record_shape_blank((struct record_paint){.kind = RECORD_PAINT_CURRENT}, 1.0f);
    style.even_odd = even_odd;
    EACH (d, slice_split(paths, TEXT(";"))) {
        struct path_option path = path_parse_d_whole(*d);
        if (!path.some) {
            *error = TEXT("invalid template path");
            return false;
        }
        if (!path.value.value.count || path.value.value.count > UINT16_MAX || record.nodes.count == UINT16_MAX) {
            *error = TEXT("empty or oversized template path list");
            return false;
        }
        struct record_shape *shape = BOX(style);
        EACH (segment, path.value.value)
            PUSH(&shape->geometry.path, lower_seg(*segment));
        PUSH(&record.nodes, (struct record_node){.opacity = 1.0f, .shape = shape});
    }
    *out = record;
    return true;
}

static void root_props(struct vector_lowering *l, uint32_t site, struct vector_binding_list props) {
    struct record_record *record = &l->scratch.record;
    bool hidden = false;
    EACH (binding, props) {
        struct ids_prop_id_option prop = ids_prop_id_from_wire(binding->id);
        if (!prop.some) {
            vector_refuse(l, site, format("property id {}", binding->id), TEXT("Rebuild with this toolchain"));
            continue;
        }
        struct lower_value v = binding->value;
        switch (prop.value) {
        case IDS_PROP_ID_VIEW_BOX: {
            if (v.kind != LOWER_VALUE_STR) {
                vector_refuse(l, site, TEXT("a viewBox bound to state"), TEXT("Write the viewBox as a literal"));
                break;
            }
            struct view_box_option box = vector_view_box(v.str);
            if (box.some && box.value.width > 0 && box.value.height > 0)
                record->view_box = view_box_values(box.value);
            else
                vector_refuse(l, site, format("viewBox {:?} has no area or does not parse", v.str),
                              TEXT("Write four numbers with a positive width and height"));
            break;
        }
        case IDS_PROP_ID_PRESERVE_ASPECT_RATIO:
            if (v.kind != LOWER_VALUE_STR)
                vector_refuse(l, site, TEXT("a preserveAspectRatio bound to state"), TEXT("Write it as a literal"));
            else if (!vector_aspect(v.str, &record->align, &record->slice))
                vector_refuse(l, site, format("preserveAspectRatio {:?}", v.str),
                              TEXT("Write none, or xMin|xMid|xMax with YMin|YMid|YMax, then meet or slice"));
            break;
        case IDS_PROP_ID_ACCESSIBILITY_LABEL:
            if (v.kind == LOWER_VALUE_STR) {
                bool visible = slice_trim(v.str).length > 0;
                if (visible && v.str.length > UINT16_MAX)
                    vector_refuse(l, site, format("accessible label is {} bytes (limit 65535)", v.str.length),
                                  TEXT("Shorten the svg aria-label to at most 65,535 UTF-8 bytes"));
                else if (visible)
                    record->label = (struct slice_option){true, v.str};
            } else if (v.kind != LOWER_VALUE_BOUND)
                vector_refuse(l, site, TEXT("an accessible name on an svg that is not text"),
                              TEXT("Write the label as text"));
            break;
        case IDS_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN:
            hidden = (v.kind == LOWER_VALUE_BOOL && v.bool_) || (v.kind == LOWER_VALUE_STR && slice_is(v.str, "true"));
            break;
        case IDS_PROP_ID_TEST_ID:
            break;
        default:
            vector_refuse(l, site, format("the {} property on an svg", vector_prop_debug(prop.value)),
                          TEXT("Remove it; the vector catalogue reads viewBox, preserveAspectRatio, aria-label and aria-hidden"));
        }
    }
    if (hidden)
        record->label = (struct slice_option){};
}

static void root(struct vector_lowering *l, uint32_t site) {
    struct vector_bindings b = vector_bindings(l->plan, site);
    root_props(l, site, b.props);
    EACH (binding, b.styles) {
        struct ids_style_id_option style = ids_style_id_from_bit(binding->id);
        if (!style.some) {
            vector_refuse(l, site, format("style id {}", binding->id), TEXT("Rebuild with this toolchain"));
            continue;
        }
        struct lower_value v = binding->value;
        if (style.value == IDS_STYLE_ID_OVERFLOW_X || style.value == IDS_STYLE_ID_OVERFLOW_Y) {
            if (v.kind != LOWER_VALUE_STR || !slice_in(v.str, "hidden", "clip"))
                vector_refuse(l, site, TEXT("an svg whose overflow is not hidden"),
                              TEXT("Remove overflow: the record clips to its box"));
        } else if (style.value == IDS_STYLE_ID_CLIP_PATH || style.value == IDS_STYLE_ID_SVG_MASK)
            vector_bad_clip(l, site, style.value, TEXT("on the SVG root"));
    }
    vector_refuse_regions(l, site, vector_inside(site), l->apple);
    struct vector_inherited initial = initial_paint();
    struct vector_inherited inherited = vector_paint(l, site, &b, &initial);
    struct transitions list = vector_transitions(l, site, IDS_NODE_TYPE_SVG, false);
    inherited.motion = vector_paint_motion(&b, &list, initial.motion);
    vector_draw(l, site, vector_inside(site), (struct u16_option){}, &inherited);
}

static struct record_clips resolve_clips(struct vector_lowering *l) {
    struct record_clips clips = {};
    uint32_t budget = UINT16_MAX;
    EACH (ref, l->scratch.references) {
        enum ids_node_type kind = ref->style == IDS_STYLE_ID_SVG_MASK ? IDS_NODE_TYPE_SVG_MASK
                                                                      : IDS_NODE_TYPE_SVG_CLIP_PATH;
        struct vector_definition *def = vector_definitions_get(l->scratch.definitions, ref->id);
        if (!def || def->kind != kind) {
            vector_bad_clip(l, ref->site, ref->style, format("with missing {} {:?}", vector_tag(kind), ref->id));
            continue;
        }
        def->used = true;
        if (!ref->target.some)
            continue;
        EACH (shape, def->shapes) {
            const struct record_geometry *geometry = &shape->geometry;
            uint32_t cost = geometry->kind == RECORD_GEOMETRY_PATH && geometry->path.count
                                ? geometry->path.count : 1;
            if (cost > budget) {
                vector_bad_clip(l, ref->site, ref->style, TEXT("expansion exceeds 65,535 outlines or path segments"));
                return clips;
            }
            budget -= cost;
        }
        record_clips_put(&clips, ref->target.value, def->shapes);
    }
    EACH (entry, l->scratch.definitions) {
        struct vector_definition *def = &entry->value;
        if (!def->used)
            vector_refuse(l, def->site, format("unused <{}> {:?}", vector_tag(def->kind), entry->key),
                          TEXT("Remove the unused definition"));
    }
    return clips;
}

struct lowered_vector {
    uint32_t site;
    struct record_record record;
    struct record_clips clips;
    struct record_gradient_list gradients;
    struct record_motion_list motions;
    struct u16_f32_pair_list path_lengths;
    struct record_part_list parts;
};
LIST(lowered_vectors, struct lowered_vector);

static struct lowered_vectors lower_catalogue(const struct plan *plan, bool apple, struct slice_list *refusals) {
    struct vector_tree tree = vector_tree_of(plan);
    struct lowered_vectors out = {};
    EACH (site, tree.roots) {
        struct vector_lowering l = {.plan = plan, .apple = apple, .tree = &tree};
        l.scratch.record = initial_record();
        root(&l, *site);
        struct record_gradient_list gradients = vector_resolve_gradients(&l);
        struct record_clips clips = resolve_clips(&l);
        if (l.scratch.refusals.count) {
            if (refusals)
                EXTEND(refusals, l.scratch.refusals);
            continue;
        }
        PUSH(&out, (struct lowered_vector){
            .site = *site,
            .record = l.scratch.record,
            .clips = clips,
            .gradients = gradients,
            .motions = l.scratch.motions,
            .path_lengths = l.scratch.path_lengths,
            .parts = l.scratch.parts,
        });
    }
    return out;
}

// A refused SVG does not suppress the dash reader needed by a different drawing.
bool android_bound_dashes(const struct plan *plan) {
    EACH (drawing, lower_catalogue(plan, false, nullptr))
        if (record_has_live_dashes(&drawing->record))
            return true;
    return false;
}

struct u8_list vector_system_colors(const struct plan *plan) {
    bool used[UINT8_MAX + 1] = {};
    EACH (r, lower_catalogue(plan, true, nullptr)) {
        EACH (node, r->record.nodes) {
            const struct record_shape *shape = node->shape;
            if (!shape)
                continue;
            if (shape->fill.kind == RECORD_PAINT_SYSTEM)
                used[shape->fill.system] = true;
            if (shape->stroke.kind == RECORD_PAINT_SYSTEM)
                used[shape->stroke.system] = true;
        }
        EACH (gradient, r->gradients)
            EACH (stop, gradient->stops)
                if (stop->paint.kind == RECORD_PAINT_SYSTEM)
                    used[stop->paint.system] = true;
    }
    struct u8_list colors = {};
    for (unsigned role = 0; role <= UINT8_MAX; role++)
        if (used[role])
            PUSH(&colors, (uint8_t)role);
    return colors;
}

bool vector_moves_apple(const struct plan *plan) {
    EACH (r, lower_catalogue(plan, true, nullptr))
        if (r->motions.count || record_has_live_dashes(&r->record))
            return true;
    for (uint32_t site = 0; site < plan->nodes.count; site++)
        if (lower_has_bound_path(plan, site) && motion_may_move(plan, site))
            return true;
    return false;
}

bool vector_loops_apple(const struct plan *plan) {
    EACH (r, lower_catalogue(plan, true, nullptr))
        if (r->parts.count)
            return true;
    return false;
}

bool android_bound_outlines(const struct plan *plan) {
    for (uint32_t site = 0; site < plan->nodes.count; site++)
        if (lower_has_bound_path(plan, site))
            return true;
    return false;
}

bool android_bound_shapes(const struct plan *plan) {
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        struct nodes_row node = plan_node(plan, site);
        if (!generated_node_type_is_svg_shape((enum generated_node_type)node.node_type))
            continue;
        if (lower_has_bound_path(plan, site))
            return true;
        EACH (id, bindings_range_iter(node.bindings)) {
            struct bindings_row b = plan_binding(plan, *id);
            if (b.kind != BINDING_KIND_STYLE)
                continue;
            bool radius = node.node_type == IDS_NODE_TYPE_SVG_CIRCLE && b.id == IDS_STYLE_ID_R;
            if ((radius || b.id == IDS_STYLE_ID_STROKE_WIDTH || b.id == IDS_STYLE_ID_STROKE_OPACITY
                 || b.id == IDS_STYLE_ID_STROKE_DASHARRAY || b.id == IDS_STYLE_ID_STROKE_DASHOFFSET)
                && lower_value(plan, b.expr).kind == LOWER_VALUE_BOUND)
                return true;
        }
    }
    return false;
}

static bool encode(struct lowered_vector *r, struct u8_list *bytes, struct slice *error) {
    EACH (row, r->record.rows)
        row->site -= r->site;
    EACH (part, r->parts)
        part->site -= r->site;
    return record_try_encode_into(&r->record, bytes, error)
           && record_append_clips(bytes, r->clips, error)
           && record_append_gradients(bytes, r->gradients, error)
           && record_append_motions(bytes, r->motions, error)
           && record_append_path_lengths(bytes, r->path_lengths, error)
           && record_append_parts(bytes, r->parts, error);
}

struct stored_vector {
    uint32_t site, offset, length;
};
LIST(stored_vectors, struct stored_vector);

struct catalogue {
    struct u8_list bytes, scratch;
    struct stored_vectors records;
    struct hash_index index;
};

static bool same_record(void *context, uint32_t index) {
    const struct catalogue *catalogue = context;
    struct stored_vector r = catalogue->records.at[index];
    return r.length == catalogue->scratch.count
           && !memcmp(catalogue->bytes.at + r.offset, catalogue->scratch.at, r.length);
}

static void write_u32(struct u8_list *bytes, uint32_t word) {
    for (unsigned i = 0; i < 32; i += 8)
        PUSH(bytes, (uint8_t)(word >> i));
}

bool selected_vectors(const struct plan *plan, bool apple, struct u8_list *out, struct slice *error) {
    struct slice_list refusals = {};
    struct lowered_vectors lowered = lower_catalogue(plan, apple, &refusals);
    if (refusals.count) {
        *error = slice_join(refusals, TEXT("\n"));
        return false;
    }
    struct catalogue catalogue = {};
    write_u32(&catalogue.bytes, lowered.count);
    EACH (r, lowered) {
        struct slice why = {};
        catalogue.scratch.count = 0;
        if (!encode(r, &catalogue.scratch, &why)) {
            *error = format("svg plan node {}: {}", r->site, why);
            return false;
        }
        uint64_t hash = 0;
        EACH (byte, catalogue.scratch)
            hash = hash_add(hash, *byte);
        uint32_t previous = hash_index_find(catalogue.index, hash, same_record, &catalogue);
        write_u32(&catalogue.bytes, r->site);
        if (previous != NONE) {
            write_u32(&catalogue.bytes, 0);
            write_u32(&catalogue.bytes, catalogue.records.at[previous].site);
        } else {
            write_u32(&catalogue.bytes, catalogue.scratch.count);
            struct stored_vector entry = {r->site, catalogue.bytes.count, catalogue.scratch.count};
            hash_index_add(&catalogue.index, hash, catalogue.records.count);
            PUSH(&catalogue.records, entry);
            EXTEND(&catalogue.bytes, catalogue.scratch);
        }
    }
    *out = catalogue.bytes;
    return true;
}
