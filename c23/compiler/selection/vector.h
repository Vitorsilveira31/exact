// vector/src/lower.rs
#ifndef COMPILER_SELECTION_VECTOR_H
#define COMPILER_SELECTION_VECTOR_H
#include "vector-record.h"
#include "vector-loops.h"

struct vector_binding {
    uint16_t id;
    struct lower_value value;
};
LIST(vector_binding_list, struct vector_binding);

struct vector_bindings {
    struct vector_binding_list props, styles;
};

struct vector_value_option {
    bool some;
    struct lower_value value;
};

struct vector_paint_motion {
    struct native_timing_option at[2];
};

struct vector_inherited {
    struct record_shape shape;
    struct record_paint current;
    bool clip_even_odd, masked;
    struct u16_option gradients[2];
    struct vector_paint_motion motion;
};

struct vector_clip {
    enum ids_node_type kind;
    struct f32_x6 transform;
    struct record_outline_list *out;
};

struct vector_definition {
    uint32_t site;
    enum ids_node_type kind;
    struct record_outline_list shapes;
    struct vector_gradient_source *gradient;
    bool used;
};
MAP(vector_definitions, struct slice, struct vector_definition, slice_order);

struct vector_reference {
    uint32_t site;
    struct u16_option target;
    enum ids_style_id style;
    struct slice id;
};
LIST(vector_reference_list, struct vector_reference);

struct vector_paint_reference {
    uint32_t site;
    enum ids_style_id style;
    struct slice id;
};
LIST(vector_paint_reference_list, struct vector_paint_reference);

struct vector_scratch {
    struct slice_list refusals;
    struct record_record record;
    struct vector_definitions definitions;
    struct vector_reference_list references;
    struct vector_paint_reference_list paints;
    struct u16_u16_pair_list painted;
    struct record_motion_list motions;
    struct u16_f32_pair_list path_lengths;
    struct record_part_list parts;
    struct u64_u32_map rows;
    bool in_loop, node_limit_refused, row_limit_refused;
};

struct vector_lowering {
    const struct plan *plan;
    const struct vector_tree *tree;
    bool apple;
    struct vector_scratch scratch;
};

struct vector_bindings vector_bindings(const struct plan *plan, uint32_t site);
bool vector_is_paint(enum ids_style_id style);
void vector_refuse(struct vector_lowering *l, uint32_t site, struct slice what, struct slice fix);
void vector_refuse_binding(struct vector_lowering *l, uint32_t site, enum binding_kind kind, uint16_t id,
                           struct slice what, struct slice fix);
void vector_dynamic_style(struct vector_lowering *l, uint32_t site, enum ids_style_id style, struct slice fix);
void vector_bad_clip(struct vector_lowering *l, uint32_t site, enum ids_style_id style, struct slice reason);
bool vector_template(struct slice bounds, struct slice paths, bool even_odd, struct record_record *out,
                     struct slice *error);
struct u8_list vector_system_colors(const struct plan *plan);
bool vector_moves_apple(const struct plan *plan);
bool vector_loops_apple(const struct plan *plan);

extern const enum ids_style_id VECTOR_GEOMETRY[9];
struct slice vector_prop_debug(enum ids_prop_id prop);
struct slice vector_style_debug(enum ids_style_id style);
struct slice vector_node_debug(enum ids_node_type ty);
struct slice vector_value_debug(struct lower_value value);
struct slice vector_attribute_name(struct slice name);
struct slice vector_tag(enum ids_node_type ty);
void vector_node(struct vector_lowering *l, uint32_t site, struct u16_option parent,
                 const struct vector_inherited *inherited, struct vector_clip *clip);
struct u16_option vector_next_node(struct vector_lowering *l, uint32_t site, uint16_t more);
void vector_define(struct vector_lowering *l, uint32_t site, enum ids_node_type kind, struct slice_option name,
                   struct record_outline_list shapes, struct vector_gradient_source *gradient);

bool vector_mode_published(const struct plan *plan, struct slice name);
struct record_paint vector_row(struct vector_lowering *l, uint32_t site, struct record_dynamic what);
bool vector_color(struct vector_lowering *l, uint32_t site, struct record_dynamic what,
                  struct lower_value value, struct record_paint current, struct record_paint *out);
struct vector_inherited vector_paint(struct vector_lowering *l, uint32_t site, const struct vector_bindings *b,
                                     const struct vector_inherited *inherited);
struct slice_option vector_paint_url(struct slice text);

struct u16_option vector_gradient_reference(struct vector_lowering *l, uint32_t site, enum ids_style_id style,
                                            struct lower_value value);
void vector_gradient(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                     const struct vector_inherited *inherited);
struct record_gradient_list vector_resolve_gradients(struct vector_lowering *l);

bool vector_geometry(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                     const struct vector_value_option text[6], const struct f32_option lengths[9],
                     struct record_geometry *out);
struct view_box_option vector_view_box(struct slice text);
bool vector_aspect(struct slice text, struct record_align *align, bool *slice);
bool vector_dashes(struct slice text, struct f32_list *out);
void vector_dashes_to_user_units(struct record_shape *shape, const struct record_geometry *outline,
                                 float path_length, double margin);

struct native_timing_option vector_timing(const struct transitions *list, enum property_property property);
struct transitions vector_transitions(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                                      bool definition);
void vector_refuse_transition(struct vector_lowering *l, uint32_t site, struct slice what, struct slice fix);
struct vector_paint_motion vector_paint_motion(const struct vector_bindings *b, const struct transitions *list,
                                               struct vector_paint_motion inherited);
struct native_timing_option vector_outline_motion(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                                                 const struct vector_bindings *b, bool radius,
                                                 const struct transitions *list);
void vector_moves(struct vector_lowering *l, uint16_t node, enum record_moving what,
                  struct native_timing_option timing);
void vector_moves_paint(struct vector_lowering *l, uint16_t node, const struct record_shape *shape,
                        struct vector_paint_motion motion);
#endif
