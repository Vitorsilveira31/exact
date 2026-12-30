// vector/src/record.rs
#include "vector.h"
#include "../base/file.h"

struct record_shape record_shape_blank(struct record_paint fill, float width) {
    return (struct record_shape){
        .geometry.kind = RECORD_GEOMETRY_PATH,
        .fill = fill,
        .fill_opacity = 1,
        .stroke.kind = RECORD_PAINT_NONE,
        .stroke_opacity = 1,
        .width = width,
        .cap = RECORD_CAP_BUTT,
        .join = RECORD_JOIN_MITER,
        .miter = 4,
    };
}

static struct record_seg move_to(float x, float y) {
    return (struct record_seg){.kind = RECORD_SEG_MOVE, .move = {x, y}};
}

static struct record_seg line_to(float x, float y) {
    return (struct record_seg){.kind = RECORD_SEG_LINE, .line = {x, y}};
}

static struct record_seg curve_to(float x1, float y1, float x2, float y2, float x, float y) {
    return (struct record_seg){.kind = RECORD_SEG_CUBIC, .cubic = {x1, y1, x2, y2, x, y}};
}

// SVG 2 §10 specifies the starting point and direction of these outlines.
struct record_seg_list record_geometry_segments(const struct record_geometry *geometry) {
    const float kappa = 0.5522848f;
    const struct record_seg close = {.kind = RECORD_SEG_CLOSE};
    switch (geometry->kind) {
    case RECORD_GEOMETRY_PATH:
        return COPY(geometry->path);
    case RECORD_GEOMETRY_ELLIPSE: {
        float cx = geometry->ellipse.cx, cy = geometry->ellipse.cy;
        float rx = geometry->ellipse.rx, ry = geometry->ellipse.ry;
        float kx = rx * kappa, ky = ry * kappa;
        return LIST_OF(struct record_seg_list,
                       move_to(cx + rx, cy),
                       curve_to(cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry),
                       curve_to(cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy),
                       curve_to(cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry),
                       curve_to(cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy),
                       close);
    }
    case RECORD_GEOMETRY_RECT: {
        float x = geometry->rect.x, y = geometry->rect.y;
        float r = x + geometry->rect.w, b = y + geometry->rect.h;
        float rx = geometry->rect.rx, ry = geometry->rect.ry;
        if (rx <= 0 || ry <= 0)
            return LIST_OF(struct record_seg_list, move_to(x, y), line_to(r, y), line_to(r, b),
                           line_to(x, b), close);
        float kx = rx * kappa, ky = ry * kappa;
        return LIST_OF(struct record_seg_list,
                       move_to(x + rx, y),
                       line_to(r - rx, y),
                       curve_to(r - rx + kx, y, r, y + ry - ky, r, y + ry),
                       line_to(r, b - ry),
                       curve_to(r, b - ry + ky, r - rx + kx, b, r - rx, b),
                       line_to(x + rx, b),
                       curve_to(x + rx - kx, b, x, b - ry + ky, x, b - ry),
                       line_to(x, y + ry),
                       curve_to(x, y + ry - ky, x + rx - kx, y, x + rx, y),
                       close);
    }
    }
    UNREACHABLE("geometry kind");
}

// Bound a cubic by the length of its control polygon.
float record_estimate_path_length(const struct record_geometry *geometry) {
    if (geometry->kind == RECORD_GEOMETRY_ELLIPSE) {
        float rx = geometry->ellipse.rx, ry = geometry->ellipse.ry;
        return isfinite(rx) && isfinite(ry) && rx > 0 && ry > 0
                   ? 6.283185307179586f * hypotf(rx, ry)
                   : 0;
    }
    if (geometry->kind == RECORD_GEOMETRY_RECT) {
        float w = geometry->rect.w, h = geometry->rect.h;
        return isfinite(w) && isfinite(h) && w > 0 && h > 0 ? 2 * (w + h) : 0;
    }
    float x = 0, y = 0, sx = 0, sy = 0, length = 0;
    EACH (seg, geometry->path) {
        switch (seg->kind) {
        case RECORD_SEG_MOVE:
            x = sx = seg->move.x;
            y = sy = seg->move.y;
            break;
        case RECORD_SEG_LINE:
            length += hypotf(seg->line.x - x, seg->line.y - y);
            x = seg->line.x;
            y = seg->line.y;
            break;
        case RECORD_SEG_CUBIC: {
            const auto c = seg->cubic;
            length += hypotf(c.x1 - x, c.y1 - y) + hypotf(c.x2 - c.x1, c.y2 - c.y1)
                      + hypotf(c.x - c.x2, c.y - c.y2);
            x = c.x;
            y = c.y;
            break;
        }
        case RECORD_SEG_CLOSE:
            length += hypotf(sx - x, sy - y);
            x = sx;
            y = sy;
            break;
        }
    }
    return length;
}

static bool dash_limit(float length, float period, uint32_t entries, struct slice *error) {
    if (length / period * (float)entries <= 1000)
        return true;
    *error = TEXT("stroke-dasharray exceeds maximum 1,000 computed dashes");
    return false;
}

bool record_check_dash_count(float path_length, struct f32_list dashes, struct slice *error) {
    float period = 0;
    EACH (d, dashes)
        period += *d;
    return dash_limit(path_length, period, dashes.count, error);
}

bool record_check_dash_budget(const struct record_geometry *geometry, struct f32_list dashes,
                              struct slice *error) {
    if (!dashes.count)
        return true;
    float period = 0;
    EACH (d, dashes) {
        if (!isfinite(*d) || *d < 0) {
            *error = TEXT("stroke-dasharray entry must be finite and non-negative");
            return false;
        }
        period += *d;
    }
    if (!isfinite(period)) {
        *error = TEXT("stroke-dasharray period must be finite");
        return false;
    }
    if (period < 0.25f) {
        *error = TEXT("stroke-dasharray period is below minimum 0.25 user units");
        return false;
    }
    return dash_limit(record_estimate_path_length(geometry), period, dashes.count, error);
}

static const struct record_shape *target(const struct record_record *r, uint16_t node) {
    return node < r->nodes.count ? r->nodes.at[node].shape : nullptr;
}

static bool live_dashes(const struct record_record *r, struct record_dynamic what) {
    if (what.kind != RECORD_DYNAMIC_PATH && what.kind != RECORD_DYNAMIC_RADIUS
        && what.kind != RECORD_DYNAMIC_DASH_OFFSET && what.kind != RECORD_DYNAMIC_DASHES)
        return false;
    const struct record_shape *shape = target(r, what.node);
    return shape && shape->stroke.kind != RECORD_PAINT_NONE
           && (shape->dashes.count || what.kind == RECORD_DYNAMIC_DASHES);
}

bool record_has_live_dashes(const struct record_record *record) {
    EACH (row, record->rows)
        if (live_dashes(record, row->what))
            return true;
    return false;
}

static void write_float(struct bytes_writer *w, float value) {
    bytes_writer_u32(w, float_bits(value));
}

static void write_floats(struct bytes_writer *w, const float *values, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        write_float(w, values[i]);
}

static uint32_t paint_size(struct record_paint paint) {
    switch (paint.kind) {
    case RECORD_PAINT_NONE:
    case RECORD_PAINT_CURRENT:
        return 1;
    case RECORD_PAINT_ROW:
        return 3;
    case RECORD_PAINT_SYSTEM:
        return 2;
    case RECORD_PAINT_COLOR:
        return paint.color.light == paint.color.dark ? 5 : 9;
    }
    UNREACHABLE("paint kind");
}

static void write_paint(struct bytes_writer *w, struct record_paint paint) {
    switch (paint.kind) {
    case RECORD_PAINT_NONE:
        bytes_writer_u8(w, 0);
        break;
    case RECORD_PAINT_CURRENT:
        bytes_writer_u8(w, 1);
        break;
    case RECORD_PAINT_COLOR: {
        bool fixed = paint.color.light == paint.color.dark;
        bytes_writer_u8(w, fixed ? 2 : 3);
        bytes_writer_u32(w, paint.color.light);
        if (!fixed)
            bytes_writer_u32(w, paint.color.dark);
        break;
    }
    case RECORD_PAINT_ROW:
        bytes_writer_u8(w, 4);
        bytes_writer_u16(w, paint.row);
        break;
    case RECORD_PAINT_SYSTEM:
        w->buf.at[0] |= 32;
        bytes_writer_u8(w, 5);
        bytes_writer_u8(w, paint.system);
        break;
    }
}

static bool geometry_size(const struct record_geometry *geometry, uint64_t *size, struct slice *error) {
    switch (geometry->kind) {
    case RECORD_GEOMETRY_PATH:
        if (geometry->path.count > UINT16_MAX) {
            *error = format("path has {} segments (limit 65535); simplify or split the path to at most 65,535 segments",
                            geometry->path.count);
            return false;
        }
        *size += 2 + geometry->path.count;
        EACH (seg, geometry->path)
            *size += record_seg_coord_bytes(*seg);
        break;
    case RECORD_GEOMETRY_ELLIPSE:
        *size += 16;
        break;
    case RECORD_GEOMETRY_RECT:
        *size += 24;
        break;
    }
    return true;
}

static bool reserve_bytes(struct u8_list *out, uint64_t more, struct slice *error) {
    if (more > UINT32_MAX - out->count) {
        *error = TEXT("encoded record exceeds u32::MAX bytes; simplify the svg");
        return false;
    }
    if (out->count + more > out->room)
        list_grow((void **)&out->at, &out->room, out->count, (uint32_t)more, 1);
    return true;
}

static bool reserve_record(const struct record_record *r, struct u8_list *out, struct slice *error) {
    if (r->nodes.count > UINT16_MAX) {
        *error = format("record has {} nodes (limit 65535); simplify the svg to at most 65,535 nodes",
                        r->nodes.count);
        return false;
    }
    if (r->rows.count > UINT16_MAX) {
        *error = format("record has {} dynamic paint rows (limit 65535); reduce state-bound paints to at most 65,535",
                        r->rows.count);
        return false;
    }
    uint64_t size = 6 + 16 * r->view_box.some;
    if (r->label.some) {
        if (r->label.value.length > UINT16_MAX) {
            *error = format("accessible label is {} bytes (limit 65535); shorten the svg aria-label to at most 65,535 UTF-8 bytes",
                            r->label.value.length);
            return false;
        }
        size += 2 + r->label.value.length;
    }
    EACH (node, r->nodes) {
        size += 4 + 24 * node->transform.some + 4 * (node->opacity != 1);
        const struct record_shape *shape = node->shape;
        if (!shape)
            continue;
        size += paint_size(shape->fill) + 4 * (shape->fill_opacity != 1);
        if (shape->stroke.kind != RECORD_PAINT_NONE) {
            if (shape->dashes.count > UINT8_MAX) {
                *error = format("stroke-dasharray has {} entries (limit 255); shorten the dash list to at most 255 entries",
                                shape->dashes.count);
                return false;
            }
            size += paint_size(shape->stroke) + 10 + 4 * (shape->stroke_opacity != 1);
            if (shape->dashes.count)
                size += 5 + 4 * shape->dashes.count;
        }
        TRY(geometry_size(&shape->geometry, &size, error));
    }
    // A bound dash list also writes a count and offset for an empty initial list.
    EACH (row, r->rows)
        size += 5 + 2 * (row->what.kind >= RECORD_DYNAMIC_PATH) + 5 * (row->what.kind == RECORD_DYNAMIC_DASHES);
    out->count = 0;
    return reserve_bytes(out, size, error);
}

static void write_node(struct bytes_writer *w, const struct record_node *node, bool live) {
    const struct record_shape *shape = node->shape;
    bool stroke = shape && shape->stroke.kind != RECORD_PAINT_NONE;
    bool dashed = live || (stroke && shape->dashes.count);
    uint8_t bits = node->transform.some | (node->opacity != 1) << 1
                   | (shape && shape->even_odd) << 2 | stroke << 3 | dashed << 4
                   | (shape && shape->fill_opacity != 1) << 5
                   | (stroke && shape->stroke_opacity != 1) << 6 | live << 7;

    bytes_writer_u16(w, node->parent.some ? node->parent.value : UINT16_MAX);
    bytes_writer_u8(w, shape ? record_geometry_wire_kind(&shape->geometry) : 0);
    bytes_writer_u8(w, bits);
    if (node->transform.some)
        write_floats(w, node->transform.value.at, 6);
    if (node->opacity != 1)
        write_float(w, node->opacity);
    if (!shape)
        return;
    write_paint(w, shape->fill);
    if (shape->fill_opacity != 1)
        write_float(w, shape->fill_opacity);
    if (stroke) {
        write_paint(w, shape->stroke);
        write_float(w, shape->width);
        bytes_writer_u8(w, shape->cap);
        bytes_writer_u8(w, shape->join);
        write_float(w, shape->miter);
        if (dashed) {
            bytes_writer_u8(w, shape->dashes.count);
            write_floats(w, shape->dashes.at, shape->dashes.count);
            write_float(w, shape->dash_offset);
        }
        if (shape->stroke_opacity != 1)
            write_float(w, shape->stroke_opacity);
    }
    record_geometry_write(&shape->geometry, &w->buf);
}

bool record_try_encode_into(const struct record_record *r, struct u8_list *out, struct slice *error) {
    TRY(reserve_record(r, out, error));
    struct bytes_writer w = {.buf = *out};
    bytes_writer_u8(&w, r->view_box.some | r->slice << 1 | r->label.some << 2);
    bytes_writer_u8(&w, r->align.fit ? 1 + r->align.x + 3 * r->align.y : 0);
    bytes_writer_u16(&w, r->nodes.count);
    bytes_writer_u16(&w, r->rows.count);
    if (r->view_box.some)
        write_floats(&w, r->view_box.value.at, 4);
    if (r->label.some) {
        bytes_writer_u16(&w, r->label.value.length);
        bytes_writer_bytes(&w, bytes_of_text(r->label.value));
    }
    bool *live = nullptr;
    EACH (row, r->rows) {
        if (live_dashes(r, row->what)) {
            if (!live)
                live = allocate(r->nodes.count * sizeof *live);
            live[row->what.node] = true;
        }
    }
    for (uint32_t i = 0; i < r->nodes.count; i++) {
        const struct record_node *node = &r->nodes.at[i];
        if (node->parent.some && node->parent.value == UINT16_MAX) {
            *error = TEXT("node parent 0xffff collides with the root sentinel; simplify the svg to at most 65,535 nodes");
            return false;
        }
        write_node(&w, node, live && live[i]);
    }
    EACH (row, r->rows) {
        bytes_writer_u32(&w, row->site);
        bytes_writer_u8(&w, row->what.kind);
        if (row->what.kind >= RECORD_DYNAMIC_PATH) {
            if (!target(r, row->what.node)) {
                *error = TEXT("invalid path row target");
                return false;
            }
            bytes_writer_u16(&w, row->what.node);
        }
    }
    *out = w.buf;
    return true;
}

static bool section_count(uint32_t count, struct slice message, struct slice *error) {
    if (count <= UINT16_MAX)
        return true;
    *error = message;
    return false;
}

// All optional sections set a flag in the first byte except loop parts, which use the alignment byte.
static bool begin_section(struct bytes_writer *w, uint32_t count, uint64_t size, uint8_t byte,
                          uint8_t flag, struct slice *error) {
    if (w->buf.count < 6) {
        *error = TEXT("missing vector record header");
        return false;
    }
    TRY(reserve_bytes(&w->buf, 2 + size, error));
    w->buf.at[byte] |= flag;
    bytes_writer_u16(w, count);
    return true;
}

bool record_append_clips(struct u8_list *out, struct record_clips clips, struct slice *error) {
    if (!clips.count)
        return true;
    TRY(section_count(clips.count, TEXT("too many clips"), error));
    uint64_t size = 4 * clips.count;
    EACH (clip, clips) {
        TRY(section_count(clip->value.count, TEXT("too many clip shapes"), error));
        size += 26 * clip->value.count;
        EACH (shape, clip->value)
            TRY(geometry_size(&shape->geometry, &size, error));
    }
    struct bytes_writer w = {.buf = *out};
    TRY(begin_section(&w, clips.count, size, 0, 8, error));
    EACH (clip, clips) {
        bytes_writer_u16(&w, clip->key);
        bytes_writer_u16(&w, clip->value.count);
        EACH (shape, clip->value) {
            bytes_writer_u8(&w, record_geometry_wire_kind(&shape->geometry));
            bytes_writer_u8(&w, shape->even_odd);
            write_floats(&w, shape->transform.at, 6);
            record_geometry_write(&shape->geometry, &w.buf);
        }
    }
    *out = w.buf;
    return true;
}

bool record_append_gradients(struct u8_list *out, struct record_gradient_list gradients, struct slice *error) {
    if (!gradients.count)
        return true;
    TRY(section_count(gradients.count, TEXT("too many gradients"), error));
    uint64_t size = 29 * gradients.count;
    EACH (g, gradients) {
        TRY(section_count(g->stops.count, TEXT("too many gradient stops"), error));
        EACH (stop, g->stops)
            size += 8 + paint_size(stop->paint);
    }
    struct bytes_writer w = {.buf = *out};
    TRY(begin_section(&w, gradients.count, size, 0, 16, error));
    EACH (g, gradients) {
        bytes_writer_u16(&w, g->node);
        bytes_writer_u8(&w, g->radial);
        bytes_writer_u16(&w, g->stops.count);
        write_floats(&w, g->matrix.at, 6);
        EACH (stop, g->stops) {
            write_float(&w, stop->offset);
            write_float(&w, stop->opacity);
            write_paint(&w, stop->paint);
        }
    }
    *out = w.buf;
    return true;
}

bool record_append_motions(struct u8_list *out, struct record_motion_list motions, struct slice *error) {
    if (!motions.count)
        return true;
    TRY(section_count(motions.count, TEXT("too many transitions"), error));
    uint64_t size = 12 * motions.count;
    EACH (motion, motions)
        size += motion->timing.curve == 5 ? 12 : motion->timing.curve == 6 ? 16 : 0;
    struct bytes_writer w = {.buf = *out};
    TRY(begin_section(&w, motions.count, size, 0, 64, error));
    EACH (motion, motions) {
        const struct native_timing *t = &motion->timing;
        bytes_writer_u16(&w, motion->node);
        bytes_writer_u8(&w, motion->what);
        bytes_writer_u8(&w, t->curve);
        write_float(&w, t->duration);
        write_float(&w, t->delay);
        if (t->curve == 5) {
            write_float(&w, t->stiffness);
            write_float(&w, t->damping);
            write_float(&w, t->mass);
        } else if (t->curve == 6) {
            write_floats(&w, t->points.at, 4);
        }
    }
    *out = w.buf;
    return true;
}

bool record_append_path_lengths(struct u8_list *out, struct u16_f32_pair_list lengths, struct slice *error) {
    if (!lengths.count)
        return true;
    TRY(section_count(lengths.count, TEXT("too many path lengths"), error));
    struct bytes_writer w = {.buf = *out};
    TRY(begin_section(&w, lengths.count, 6 * lengths.count, 0, 128, error));
    EACH (length, lengths) {
        bytes_writer_u16(&w, length->first);
        write_float(&w, length->second);
    }
    *out = w.buf;
    return true;
}

bool record_append_parts(struct u8_list *out, struct record_part_list parts, struct slice *error) {
    if (!parts.count)
        return true;
    TRY(section_count(parts.count, TEXT("too many shapes in loops"), error));
    struct bytes_writer w = {.buf = *out};
    TRY(begin_section(&w, parts.count, 7 * parts.count, 1, 128, error));
    EACH (part, parts) {
        bytes_writer_u16(&w, part->node);
        bytes_writer_u8(&w, part->nodes);
        bytes_writer_u32(&w, part->site);
    }
    *out = w.buf;
    return true;
}
