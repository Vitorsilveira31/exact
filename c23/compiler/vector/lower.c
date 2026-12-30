// vector/src/lower.rs
#include "vector.h"
#include "../selection/vector-basic.h"

static const uint8_t OUTLINE_HEADER_1[] = {1, 5, 1,   0,  0, 0, 0,   0,  0,   0,   0, 0, 0, 0,
                                           0, 0, 128, 63, 0, 0, 128, 63, 255, 255, 0, 0, 1};
static const struct u8_list OUTLINE_HEADER = {(void *)OUTLINE_HEADER_1, 27, 0};
static const enum ids_prop_id LOWER_PROPS_1[] = {
    IDS_PROP_ID_D, IDS_PROP_ID_POINTS, IDS_PROP_ID_X1, IDS_PROP_ID_Y1, IDS_PROP_ID_X2, IDS_PROP_ID_Y2,
};
const struct ids_prop_id_list LOWER_PROPS = {(void *)LOWER_PROPS_1, 6, 0};

static const enum ids_style_id GEOMETRY_1[] = {
    IDS_STYLE_ID_CX, IDS_STYLE_ID_CY, IDS_STYLE_ID_R,     IDS_STYLE_ID_RX,     IDS_STYLE_ID_RY,
    IDS_STYLE_ID_X,  IDS_STYLE_ID_Y,  IDS_STYLE_ID_WIDTH, IDS_STYLE_ID_HEIGHT,
};
static const struct ids_style_id_list GEOMETRY = {(void *)GEOMETRY_1, 9, 0};

static struct u8_list lower_outline_header(uint8_t kind, size_t extra);
static struct u8_list_option lower_outline_wire(struct path path);

// lower.rs:76-89
struct lower_value lower_value(const struct plan *plan, struct plan_code code) {
    struct u8_list bytes = plan_read_code_at(plan, code).first;
    uint8_t ret = OPCODE_RETURN;
    if (bytes.count >= 2 && bytes.at[bytes.count - 1] == ret && bytes.at[0] == OPCODE_NUMBER
        && bytes.count - 2 == 8) {
        uint64_t bits = 0;
        for (uint32_t i = 8; i > 0; i--)
            bits = bits << 8 | bytes.at[i];
        return (struct lower_value){.kind = LOWER_VALUE_NUM, .num = bits_double(bits)};
    }
    if (bytes.count == 3 && bytes.at[2] == ret && bytes.at[0] == OPCODE_BOOL)
        return (struct lower_value){.kind = LOWER_VALUE_BOOL, .bool_ = bytes.at[1] != 0};
    if (bytes.count == 6 && bytes.at[5] == ret && bytes.at[0] == OPCODE_STR) {
        uint32_t id = bytes.at[1] | bytes.at[2] << 8 | bytes.at[3] << 16 | (uint32_t)bytes.at[4] << 24;
        return (struct lower_value){.kind = LOWER_VALUE_STR, .str = plan_str(plan, (struct str_id){id})};
    }
    return (struct lower_value){.kind = LOWER_VALUE_BOUND};
}

// lower.rs:117-124
bool lower_path_attribute(enum ids_node_type ty, enum ids_prop_id prop) {
    switch (ty) {
    case IDS_NODE_TYPE_SVG_PATH:
        return prop == IDS_PROP_ID_D;
    case IDS_NODE_TYPE_SVG_POLYGON:
    case IDS_NODE_TYPE_SVG_POLYLINE:
        return prop == IDS_PROP_ID_POINTS;
    case IDS_NODE_TYPE_SVG_LINE:
        return prop == IDS_PROP_ID_X1 || prop == IDS_PROP_ID_Y1 || prop == IDS_PROP_ID_X2
               || prop == IDS_PROP_ID_Y2;
    default:
        return false;
    }
}

// lower.rs:126-134
bool lower_live_length(enum ids_node_type ty, enum ids_style_id id) {
    switch (ty) {
    case IDS_NODE_TYPE_SVG_CIRCLE:
        return id == IDS_STYLE_ID_CX || id == IDS_STYLE_ID_CY;
    case IDS_NODE_TYPE_SVG_ELLIPSE:
        return id == IDS_STYLE_ID_CX || id == IDS_STYLE_ID_CY || id == IDS_STYLE_ID_RX
               || id == IDS_STYLE_ID_RY;
    case IDS_NODE_TYPE_SVG_RECT:
        return id == IDS_STYLE_ID_X || id == IDS_STYLE_ID_Y || id == IDS_STYLE_ID_RX || id == IDS_STYLE_ID_RY
               || id == IDS_STYLE_ID_WIDTH || id == IDS_STYLE_ID_HEIGHT;
    default:
        return false;
    }
}

// lower.rs:142-153
bool lower_has_bound_path(const struct plan *plan, uint32_t site) {
    const struct nodes_row node = plan_node(plan, site);
    struct ids_node_type_option ty = ids_node_type_from_wire(node.node_type);
    if (!ty.some)
        return false;
    struct u32_list ids = bindings_range_iter(node.bindings);
    EACH (id, ids) {
        const struct bindings_row b = plan_binding(plan, *id);
        bool outline = false;
        if (b.kind == BINDING_KIND_PROP) {
            struct ids_prop_id_option p = ids_prop_id_from_wire(b.id);
            outline = p.some && lower_path_attribute(ty.value, p.value);
        } else {
            struct ids_style_id_option s = ids_style_id_from_bit(b.id);
            outline = s.some && lower_live_length(ty.value, s.value);
        }
        if (outline && lower_value(plan, b.expr).kind == LOWER_VALUE_BOUND)
            return true;
    }
    return false;
}

// lower.rs:157-162
struct u8_list_option lower_path_wire(struct slice d) {
    if (d.length > RUNTIME_MAX_WIRE_BYTES || slice_contains(d, TEXT(";")))
        return (struct u8_list_option){};
    struct path_option path = path_parse_d_whole(d);
    if (!path.some)
        return (struct u8_list_option){};
    return lower_outline_wire(path.value);
}

// lower.rs:164-173
struct u8_list_option lower_points_wire(struct slice points, bool closed) {
    if (points.length > RUNTIME_MAX_WIRE_BYTES)
        return (struct u8_list_option){};
    struct f32_f32_pair_list parsed = path_parse_points(points);
    if (parsed.count < 2)
        return (struct u8_list_option){};
    return lower_outline_wire(path_polyline(parsed, closed));
}

// lower.rs:175-177
float lower_line_coordinate(struct slice value) {
    struct f32_option n = lower_length((struct lower_value){.kind = LOWER_VALUE_STR, .str = value});
    return n.some ? n.value : 0.0f;
}

// lower.rs:179-181
struct u8_list_option lower_line_wire(struct f32_x4 arg0) {
    struct f32_f32_pair pairs[] = {{arg0.at[0], arg0.at[1]}, {arg0.at[2], arg0.at[3]}};
    struct f32_f32_pair_list points = {pairs, 2, 0};
    return lower_outline_wire(path_polyline(points, false));
}

// lower.rs:187-192
static struct u8_list lower_outline_header(uint8_t kind, size_t extra) {
    (void)extra;
    struct u8_list bytes = {};
    EXTEND(&bytes, OUTLINE_HEADER);
    bytes.at[24] = kind;
    return bytes;
}

// lower.rs:194-212
static struct u8_list_option lower_outline_wire(struct path path) {
    uint32_t n = path.value.count;
    if (n > RUNTIME_MAX_SEGMENTS)
        return (struct u8_list_option){};
    size_t total = 2 + n;
    EACH (segment, path.value) {
        if (!seg_within(*segment, RUNTIME_MAX_COORD))
            return (struct u8_list_option){};
        total += record_seg_coord_bytes(lower_seg(*segment));
    }
    if (total + OUTLINE_HEADER.count > RUNTIME_MAX_WIRE_BYTES)
        return (struct u8_list_option){};
    struct u8_list o = lower_outline_header(1, total);
    struct record_seg_list segs = {};
    EACH (segment, path.value)
        PUSH(&segs, lower_seg(*segment));
    record_write_segs(&o, segs);
    return (struct u8_list_option){true, o};
}

// lower.rs:373-376
// (The table of geometry styles: GEOMETRY_1 and GEOMETRY above.)

// lower.rs:1252-1283
// A shape without area draws nothing (SVG 2 §10). `flat` keeps the outline of one that a
// transition can open or close.
static bool lower_sized(float a, float b, bool flat) {
    return (a > 0.0f && b > 0.0f) || (flat && a >= 0.0f && b >= 0.0f);
}

struct record_geometry_option lower_basic_shape(enum ids_node_type ty,
                                                struct f32_option (*len)(void *, enum ids_style_id),
                                                void *context, bool flat) {
    switch (ty) {
    case IDS_NODE_TYPE_SVG_CIRCLE:
    case IDS_NODE_TYPE_SVG_ELLIPSE: {
        float rx, ry;
        if (ty == IDS_NODE_TYPE_SVG_CIRCLE) {
            struct f32_option r = len(context, IDS_STYLE_ID_R);
            rx = ry = r.some ? r.value : 0.0f;
        } else {
            struct f32_option a = len(context, IDS_STYLE_ID_RX), b = len(context, IDS_STYLE_ID_RY);
            if (!a.some && !b.some)
                return (struct record_geometry_option){};
            rx = a.some ? a.value : b.value;
            ry = b.some ? b.value : a.value;
        }
        if (!lower_sized(rx, ry, flat))
            return (struct record_geometry_option){};
        struct f32_option cx = len(context, IDS_STYLE_ID_CX), cy = len(context, IDS_STYLE_ID_CY);
        struct record_geometry g = {
            .kind = RECORD_GEOMETRY_ELLIPSE,
            .ellipse = {
                .cx = cx.some ? cx.value : 0.0f, .cy = cy.some ? cy.value : 0.0f, .rx = rx, .ry = ry}};
        return (struct record_geometry_option){true, g};
    }
    case IDS_NODE_TYPE_SVG_RECT: {
        struct f32_option wo = len(context, IDS_STYLE_ID_WIDTH), ho = len(context, IDS_STYLE_ID_HEIGHT);
        float w = wo.some ? wo.value : 0.0f, h = ho.some ? ho.value : 0.0f;
        if (!lower_sized(w, h, flat))
            return (struct record_geometry_option){};
        struct f32_option ao = len(context, IDS_STYLE_ID_RX), bo = len(context, IDS_STYLE_ID_RY);
        struct f32_option a = ao.some && ao.value >= 0.0f ? ao : (struct f32_option){};
        struct f32_option b = bo.some && bo.value >= 0.0f ? bo : (struct f32_option){};
        float rx = 0.0f, ry = 0.0f;
        if (a.some || b.some) {
            rx = a.some ? a.value : b.value;
            ry = b.some ? b.value : a.value;
        }
        rx = fminf(rx, w / 2.0f);
        ry = fminf(ry, h / 2.0f);
        if (!(rx > 0.0f && ry > 0.0f))
            rx = ry = 0.0f;
        struct f32_option x = len(context, IDS_STYLE_ID_X), y = len(context, IDS_STYLE_ID_Y);
        struct record_geometry g = {.kind = RECORD_GEOMETRY_RECT,
                                    .rect = {.x = x.some ? x.value : 0.0f,
                                             .y = y.some ? y.value : 0.0f,
                                             .w = w,
                                             .h = h,
                                             .rx = rx,
                                             .ry = ry}};
        return (struct record_geometry_option){true, g};
    }
    default:
        return (struct record_geometry_option){};
    }
}

// lower.rs:1286-1313
// Position of a style in `GEOMETRY`, or -1.
static int lower_geometry_position(uint32_t style) {
    for (uint32_t i = 0; i < GEOMETRY.count; i++)
        if (GEOMETRY.at[i] == style)
            return (int)i;
    return -1;
}

// The lengths of a shape, indexed like `GEOMETRY`; the context is that array.
struct f32_option lower_geometry_length(void *context, enum ids_style_id style) {
    const struct f32_option *lengths = context;
    int i = lower_geometry_position(style);
    return i < 0 ? (struct f32_option){} : lengths[i];
}

struct u8_list_option lower_shape_wire(const struct plan *plan, uint32_t site,
                                       struct f32_option (*read)(void *context, uint16_t), void *context) {
    const struct nodes_row node = plan_node(plan, site);
    struct ids_node_type_option ty = ids_node_type_from_wire(node.node_type);
    if (!ty.some)
        return (struct u8_list_option){};
    struct f32_option lengths[9] = {};
    struct u32_list ids = bindings_range_iter(node.bindings);
    EACH (id, ids) {
        const struct bindings_row b = plan_binding(plan, *id);
        if (b.kind != BINDING_KIND_STYLE)
            continue;
        int i = lower_geometry_position(b.id);
        if (i < 0)
            continue;
        struct lower_value v = lower_value(plan, b.expr);
        struct f32_option n;
        if (v.kind == LOWER_VALUE_BOUND)
            n = read(context, b.id);
        else
            n = lower_length(v);
        if (!n.some)
            return (struct u8_list_option){};
        if (!isfinite(n.value) || fabsf(n.value) > RUNTIME_MAX_COORD)
            return (struct u8_list_option){};
        lengths[i] = n;
    }
    bool moves = motion_may_move(plan, site);
    struct record_geometry_option geometry =
        lower_basic_shape(ty.value, lower_geometry_length, lengths, moves);
    if (!geometry.some)
        return (struct u8_list_option){};
    // Kind 4 is a rect whose square corners are ones with radius zero, so that they can open.
    uint8_t kind = record_geometry_wire_kind(&geometry.value) + (moves && ty.value == IDS_NODE_TYPE_SVG_RECT);
    struct u8_list bytes = lower_outline_header(kind, 24);
    record_geometry_write(&geometry.value, &bytes);
    return (struct u8_list_option){true, bytes};
}

// lower.rs:1362-1369
struct record_seg lower_seg(struct seg s) {
    switch (s.kind) {
    case SEG_MOVE:
        return (struct record_seg){.kind = RECORD_SEG_MOVE, .move = {s.move.x, s.move.y}};
    case SEG_LINE:
        return (struct record_seg){.kind = RECORD_SEG_LINE, .line = {s.line.x, s.line.y}};
    case SEG_CUBIC:
        return (struct record_seg){
            .kind = RECORD_SEG_CUBIC,
            .cubic = {s.cubic.x1, s.cubic.y1, s.cubic.x2, s.cubic.y2, s.cubic.x, s.cubic.y}};
    case SEG_CLOSE:
        return (struct record_seg){.kind = RECORD_SEG_CLOSE};
    default:
        UNREACHABLE("lower_seg");
    }
}

// lower.rs:1401-1408
struct f32_option lower_length(struct lower_value v) {
    float n;
    switch (v.kind) {
    case LOWER_VALUE_NUM:
        n = (float)v.num;
        break;
    case LOWER_VALUE_STR: {
        struct f32_option a = svg_absolute_length(slice_trim(v.str), true);
        if (!a.some)
            return (struct f32_option){};
        n = a.value;
        break;
    }
    default:
        return (struct f32_option){};
    }
    return isfinite(n) ? (struct f32_option){true, n} : (struct f32_option){};
}
