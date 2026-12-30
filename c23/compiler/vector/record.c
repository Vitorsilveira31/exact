// vector/src/record.rs
#include "vector.h"

static void record_push_f32s(struct u8_list *o, struct f32_list vals);

// record.rs:123-129
uint8_t record_geometry_wire_kind(const struct record_geometry *self) {
    switch (self->kind) {
    case RECORD_GEOMETRY_PATH:
        return 1;
    case RECORD_GEOMETRY_ELLIPSE:
        return 2;
    case RECORD_GEOMETRY_RECT:
        return 3;
    }
    UNREACHABLE("geometry kind");
}

// record.rs:131-137
void record_geometry_write(const struct record_geometry *self, struct u8_list *o) {
    switch (self->kind) {
    case RECORD_GEOMETRY_PATH:
        record_write_segs(o, self->path);
        return;
    case RECORD_GEOMETRY_ELLIPSE:
        record_push_f32s(o, LIST_OF(struct f32_list, self->ellipse.cx, self->ellipse.cy, self->ellipse.rx,
                                    self->ellipse.ry));
        return;
    case RECORD_GEOMETRY_RECT:
        record_push_f32s(o, LIST_OF(struct f32_list, self->rect.x, self->rect.y, self->rect.w, self->rect.h,
                                    self->rect.rx, self->rect.ry));
        return;
    }
    UNREACHABLE("geometry kind");
}

// record.rs:420-426
size_t record_seg_coord_bytes(struct record_seg seg) {
    switch (seg.kind) {
    case RECORD_SEG_MOVE:
    case RECORD_SEG_LINE:
        return 8;
    case RECORD_SEG_CUBIC:
        return 24;
    case RECORD_SEG_CLOSE:
        return 0;
    }
    UNREACHABLE("segment kind");
}

// record.rs:429-437
// Each value's bits, four bytes, least significant first: the same bytes as Rust's pairs packed in a u64.
static void record_push_f32s(struct u8_list *o, struct f32_list vals) {
    EACH (v, vals) {
        uint32_t bits = float_bits(*v);
        for (int i = 0; i < 4; i++)
            PUSH(o, (uint8_t)(bits >> (8 * i)));
    }
}

// record.rs:439-454
void record_write_segs(struct u8_list *o, struct record_seg_list segs) {
    PUSH(o, (uint8_t)segs.count);
    PUSH(o, (uint8_t)(segs.count >> 8));
    EACH (seg, segs) {
        switch (seg->kind) {
        case RECORD_SEG_MOVE:
            PUSH(o, 0);
            break;
        case RECORD_SEG_LINE:
            PUSH(o, 1);
            break;
        case RECORD_SEG_CUBIC:
            PUSH(o, 2);
            break;
        case RECORD_SEG_CLOSE:
            PUSH(o, 3);
            break;
        }
    }
    EACH (seg, segs) {
        switch (seg->kind) {
        case RECORD_SEG_MOVE:
            record_push_f32s(o, LIST_OF(struct f32_list, seg->move.x, seg->move.y));
            break;
        case RECORD_SEG_LINE:
            record_push_f32s(o, LIST_OF(struct f32_list, seg->line.x, seg->line.y));
            break;
        case RECORD_SEG_CUBIC:
            record_push_f32s(o, LIST_OF(struct f32_list, seg->cubic.x1, seg->cubic.y1, seg->cubic.x2,
                                        seg->cubic.y2, seg->cubic.x, seg->cubic.y));
            break;
        case RECORD_SEG_CLOSE:
            break;
        }
    }
}
