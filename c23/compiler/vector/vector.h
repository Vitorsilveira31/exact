// Build-time vector catalogue. Hosts receive bounded records.
#ifndef COMPILER_VECTOR_H
#define COMPILER_VECTOR_H
#include "../svg/svg.h"
#include "../motion/motion.h"
#include "../plan/plan.h"

enum lower_value_kind : uint8_t {
    LOWER_VALUE_STR,
    LOWER_VALUE_NUM,
    LOWER_VALUE_BOOL,
    LOWER_VALUE_BOUND,
};
// A binding's value when its code is one constant.
struct lower_value {
    enum lower_value_kind kind;
    union {
        struct slice str;
        double num;
        bool bool_;
    };
};

struct record_seg_list {
    struct record_seg *at;
    uint32_t count, room;
};

enum record_geometry_kind : uint8_t {
    RECORD_GEOMETRY_PATH,
    RECORD_GEOMETRY_ELLIPSE,
    RECORD_GEOMETRY_RECT,
};
// What a shape draws, in its own user units.
//
// Path data, points, `line`, `polyline` and `polygon` are segments. A circle, an ellipse and a
// rect keep their compact forms: 4 and 6 numbers against 26 and up to 34 as segments. Their
// outline, start point and direction are SVG 2 §10's, rebuilt by `Geometry::segments` and by the
// host.
struct record_geometry {
    enum record_geometry_kind kind;
    union {
        struct record_seg_list path;
        struct {
            float cx;
            float cy;
            float rx;
            float ry;
        } ellipse;
        struct {
            float x;
            float y;
            float w;
            float h;
            float rx;
            float ry;
        } rect;
    };
};

enum record_seg_kind : uint8_t {
    RECORD_SEG_MOVE,
    RECORD_SEG_LINE,
    RECORD_SEG_CUBIC,
    RECORD_SEG_CLOSE,
};
// One absolute segment. Relative and shorthand commands, implicit repeats, quadratics (elevated
// exactly) and arcs (as cubics of at most 90°) are resolved by the build.
struct record_seg {
    enum record_seg_kind kind;
    union {
        struct {
            float x;
            float y;
        } move;
        struct {
            float x;
            float y;
        } line;
        struct {
            float x1;
            float y1;
            float x2;
            float y2;
            float x;
            float y;
        } cubic;
    };
};

struct record_geometry_option {
    bool some;
    struct record_geometry value;
};

#include "support.h"

// ---- vector/src/lower.rs -----------------------------------------------------------------------

struct lower_value lower_value(const struct plan *plan, struct plan_code code);
bool lower_path_attribute(enum ids_node_type ty, enum ids_prop_id prop);
bool lower_live_length(enum ids_node_type ty, enum ids_style_id id);
// A literal outline stays only in the shared catalogue.
bool lower_has_bound_path(const struct plan *plan, uint32_t site);
// Parse exactly one path with the catalogue parser. Invalid or over-budget data clears this
// outline, leaving its siblings and paint bindings intact.
struct u8_list_option lower_path_wire(struct slice d);
struct u8_list_option lower_points_wire(struct slice points, bool closed);
float lower_line_coordinate(struct slice value);
struct u8_list_option lower_line_wire(struct f32_x4 arg0);
extern const struct ids_prop_id_list LOWER_PROPS;
// Use the catalogue's geometry rules with the current values of bound lengths.
struct u8_list_option lower_shape_wire(const struct plan *plan, uint32_t site, struct f32_option (*read)(void *context, uint16_t), void *context);
// What of SVG this build refuses by name rather than draw wrong.
extern const struct slice_list LOWER_REFUSED;
struct record_seg lower_seg(struct seg s);
// An absolute length in SVG user units.
struct f32_option lower_length(struct lower_value v);
// ---- vector/src/lower/motion.rs ----------------------------------------------------------------

// Whether an element of a drawing has a `transition`, so that an outline without area keeps its
// place.
bool motion_may_move(const struct plan *plan, uint32_t site);
struct plan_code_option motion_declared(const struct plan *plan, uint32_t site);
// ---- vector/src/record.rs ----------------------------------------------------------------------

uint8_t record_geometry_wire_kind(const struct record_geometry *self);
void record_geometry_write(const struct record_geometry *self, struct u8_list *o);
size_t record_seg_coord_bytes(struct record_seg seg);
void record_write_segs(struct u8_list *o, struct record_seg_list segs);
enum : size_t { RUNTIME_MAX_SEGMENTS = 2048 };
enum : size_t { RUNTIME_MAX_WIRE_BYTES = 65536 };
#define RUNTIME_MAX_COORD 100000.0f
#endif
