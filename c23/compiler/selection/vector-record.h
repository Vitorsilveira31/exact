// vector/src/record.rs
#ifndef EXACT_SELECTION_VECTOR_RECORD_H
#define EXACT_SELECTION_VECTOR_RECORD_H
#include "../vector/vector.h"

struct record_align {
    bool fit;
    uint8_t x, y;
};

enum record_paint_kind : uint8_t {
    RECORD_PAINT_NONE,
    RECORD_PAINT_CURRENT,
    RECORD_PAINT_COLOR,
    RECORD_PAINT_ROW,
    RECORD_PAINT_SYSTEM,
};

struct record_paint {
    enum record_paint_kind kind;
    union {
        struct {
            uint32_t light, dark;
        } color;
        uint16_t row;
        uint8_t system;
    };
};

enum record_cap : uint8_t { RECORD_CAP_BUTT, RECORD_CAP_ROUND, RECORD_CAP_SQUARE };
enum record_join : uint8_t { RECORD_JOIN_MITER, RECORD_JOIN_ROUND, RECORD_JOIN_BEVEL };

struct record_shape {
    struct record_geometry geometry;
    struct record_paint fill;
    float fill_opacity;
    bool even_odd;
    struct record_paint stroke;
    float stroke_opacity, width;
    enum record_cap cap;
    enum record_join join;
    float miter;
    struct f32_list dashes;
    float dash_offset;
};

struct f32_x6_option {
    bool some;
    struct f32_x6 value;
};

struct record_node {
    struct u16_option parent;
    struct f32_x6_option transform;
    float opacity;
    struct record_shape *shape;
};
LIST(record_node_list, struct record_node);

// The discriminants are the wire tags. Only tags 3 through 8 have a receiving shape.
enum record_dynamic_kind : uint8_t {
    RECORD_DYNAMIC_FILL = 0,
    RECORD_DYNAMIC_STROKE = 1,
    RECORD_DYNAMIC_COLOR = 2,
    RECORD_DYNAMIC_PATH = 3,
    RECORD_DYNAMIC_RADIUS = 4,
    RECORD_DYNAMIC_STROKE_WIDTH = 5,
    RECORD_DYNAMIC_STROKE_OPACITY = 6,
    RECORD_DYNAMIC_DASH_OFFSET = 7,
    RECORD_DYNAMIC_DASHES = 8,
};

struct record_dynamic {
    enum record_dynamic_kind kind;
    uint16_t node;
};

struct record_row {
    uint32_t site;
    struct record_dynamic what;
};
LIST(record_row_list, struct record_row);

struct record_record {
    struct f32_x4_option view_box;
    struct record_align align;
    bool slice;
    struct slice_option label;
    struct record_node_list nodes;
    struct record_row_list rows;
};

struct record_outline {
    struct f32_x6 transform;
    bool even_odd;
    struct record_geometry geometry;
};
LIST(record_outline_list, struct record_outline);
MAP(record_clips, uint16_t, struct record_outline_list, u16_order);

enum record_moving : uint8_t {
    RECORD_MOVING_FILL,
    RECORD_MOVING_STROKE,
    RECORD_MOVING_OUTLINE,
    RECORD_MOVING_DASH_OFFSET,
};

struct record_motion {
    uint16_t node;
    enum record_moving what;
    struct native_timing timing;
};
LIST(record_motion_list, struct record_motion);

struct record_part {
    uint32_t site;
    uint16_t node;
    uint8_t nodes;
};
LIST(record_part_list, struct record_part);

struct record_stop {
    float offset, opacity;
    struct record_paint paint;
};
LIST(record_stop_list, struct record_stop);

struct record_gradient {
    uint16_t node;
    bool radial;
    struct f32_x6 matrix;
    struct record_stop_list stops;
};
LIST(record_gradient_list, struct record_gradient);
LIST(u16_f32_pair_list, struct u16_f32_pair);

struct record_shape record_shape_blank(struct record_paint fill, float width);
struct record_seg_list record_geometry_segments(const struct record_geometry *geometry);
float record_estimate_path_length(const struct record_geometry *geometry);
bool record_check_dash_count(float path_length, struct f32_list dashes, struct slice *error);
bool record_check_dash_budget(const struct record_geometry *geometry, struct f32_list dashes,
                              struct slice *error);
bool record_has_live_dashes(const struct record_record *record);
bool record_try_encode_into(const struct record_record *record, struct u8_list *out, struct slice *error);
bool record_append_clips(struct u8_list *out, struct record_clips clips, struct slice *error);
bool record_append_gradients(struct u8_list *out, struct record_gradient_list gradients, struct slice *error);
bool record_append_motions(struct u8_list *out, struct record_motion_list motions, struct slice *error);
bool record_append_path_lengths(struct u8_list *out, struct u16_f32_pair_list lengths, struct slice *error);
bool record_append_parts(struct u8_list *out, struct record_part_list parts, struct slice *error);
#endif
