// Static admission and hostless boot of a validated format-7 plan. A use is one row, one
// instruction per referring row, or one active feature. Pools count strings or bytes. A positive
// mapping can have a separate value or ownership restriction, so a partially supported binding is
// never lost.
#ifndef COMPILER_CORE_PLAN_H
#define COMPILER_CORE_PLAN_H
#include "../num/num.h"
#include "../color/color.h"
#include "../motion/motion.h"
#include "../route/route.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../core-route/core-route.h"
#include "../scene/scene.h"
#include "../core/core.h"
#include "../core-eval/core-eval.h"
#include "../core-data/core-data.h"
#include "../list-index/list-index.h"
#include "../scroll-placement/scroll-placement.h"
#include "../core-regions/core-regions.h"

// A legacy colour: sRGB channels 0–255 and alpha 0–1, non-premultiplied.
struct legacy_rgba8 {
    // Red.
    uint8_t r;
    // Green.
    uint8_t g;
    // Blue.
    uint8_t b;
    // Alpha, 0–1.
    double a;
};

enum arg_kind : uint8_t {
    ARG_NONE,
    ARG_NUM,
    ARG_PCT,
    ARG_ANGLE,
};
// A component; an angle is in degrees. Only a hue takes an angle (Chrome drops `rgb(90deg 0 0)`).
struct arg {
    enum arg_kind kind;
    union {
        double num;
        double pct;
        double angle;
    };
};

enum core_plan_legacy_legacy_space : uint8_t {
    CORE_PLAN_LEGACY_LEGACY_SPACE_SRGB,
    CORE_PLAN_LEGACY_LEGACY_SPACE_HSL,
    CORE_PLAN_LEGACY_LEGACY_SPACE_HWB,
};

enum admission_site_kind : uint8_t {
    ADMISSION_SITE_NODE,
    ADMISSION_SITE_HANDLER,
    ADMISSION_SITE_MODULE_SOURCE,
    ADMISSION_SITE_SEND,
    ADMISSION_SITE_BINDING,
    ADMISSION_SITE_NODE_BINDING,
    ADMISSION_SITE_RESOURCE,
};
// A plan row responsible for a development admission finding.
struct admission_site {
    enum admission_site_kind kind;
    union {
        uint32_t node;
        struct {
            uint32_t first;
            uint32_t second;
        } handler;
        struct str_id module_source;
        struct str_id send;
        uint32_t binding;
        struct {
            uint32_t first;
            uint32_t second;
        } node_binding;
        uint32_t resource;
    };
};

// What a pill keeps beside its label. `None` takes the platform's measure.
struct atom_room {
    // The padding on each inline side.
    struct f32_x2_option padding;
    // The side of the icon's square.
    struct f32_x2_option icon;
    // The space between the icon and the label.
    struct f32_x2_option gap;
    // The border's width on every side, in points.
    float border;
};

// What a pill paints. Each colour is a light and a dark `0xRRGGBBAA`; `None` takes the platform's
// fill and the text's own ink.
struct atom_paint {
    struct u32_x2_option ink;
    struct u32_x2_option fill;
    struct u32_x2_option border;
    // The radius of every corner, in points.
    struct f32_option radius;
    bool underline;
};

struct atom_room_option;
struct atom_paint_option;
// The declarations of a product's plan, compiled when the product is built. A macOS development
// host opens any plan, so it reads the plan it is given.
struct atom_link {
    // What a kind measures, by the text's `atoms` table and the kind's name in it.
    struct atom_room_option (*room)(struct slice, struct slice);
    // What a kind paints, by the text's `atomStyles` table and the kind's name in it.
    struct atom_paint_option (*paint)(const struct plan *, struct slice, struct slice);
    // A face's colour: a theme entry by its name, or a CSS colour.
    struct u32_x2_option (*colour)(const struct plan *, struct slice);
};

// A bound style whose value can be one that the core cannot read. `None` reads no value.
struct lenient {
    const struct column_link *columns;
    uint16_t style;
    struct bound_style *bound;
};

struct computed_declaration_option;
struct metric_reader {
    struct computed_declaration_option (*call)(const struct plan *, struct bindings_row, const struct plan_value *, enum metrics_column);
};

struct metric_reader_metrics_column_pair {
    struct metric_reader first;
    enum metrics_column second;
};

struct metric_reader_metrics_column_pair_option {
    bool some;
    struct metric_reader_metrics_column_pair value;
};

struct core_plan_paint_op_option_list_option_x30_box_option {
    bool some;
    struct core_plan_paint_op_option_list_option_x30 *value;
};

// The dials' values, and the operations to fill again when one changes.
struct filled {
    struct u64_list values;
    struct u32_list held;
};

// Readers can hold references while another declaration adds operations. Chunks double from eight
// slots and cover every u32 choice index.
struct op_slab {
    struct core_plan_paint_op_option_list_option_x30_box_option chunks;
    uint32_t len;
    struct filled dials;
};

struct preview_filters_box_option {
    bool some;
    struct preview_filters *value;
};

struct paint_source_list {
    struct paint_source *at;
    uint32_t count, room;
};

struct u16_paint_source_pair_list {
    struct u16_paint_source_pair *at;
    uint32_t count, room;
};

struct u16_bool_u32_u32_tuple_paint_source_option_map {
    struct u16_bool_u32_u32_tuple_paint_source_option_map_entry *at;
    uint32_t count, room;
};

struct choice_choices_list {
    struct choice_choices *at;
    uint32_t count, room;
};

struct choice_keys {
    struct u64_u32_pair_list numbers;
    struct u32_u32_pair_list strings;
    struct slice text;
};

struct paint_cache {
    // Zero marks an unvisited declaration and one marks an empty row.
    struct u64_x256_box_list pages;
    struct paint_source_list sources;
    struct u16_paint_source_pair_list winners;
    struct u16_bool_u32_u32_tuple_paint_source_option_map resolved;
    struct choice_choices_list choices;
    struct choice_keys keys;
    struct u32_u16_pair_bindings_row_map dynamic_bindings;
    struct u16_bool_u64_option_triple_u32_map dynamic_scalars;
    struct u16_bool_pair_slice_u32_map_map dynamic_strings;
};

struct paint_rows;
struct paint_inputs_option;
struct basis;
struct paint_rows {
    void (*link_body)(struct paint_rows *, const struct plan *, struct core_session *, struct u32_list);
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *);
    struct metric_reader_metrics_column_pair_option metric;
    bool scoped;
    bool has_corner;
    bool mounted;
    bool dynamic;
    // The name of the design's accent, where the engine resolves that role.
    struct str_id_option accent;
    struct op_slab ops;
    struct op_slab dynamic_ops;
#if !EXACT_CORE_PRODUCT
    struct preview_filters_box_option filters;
#endif
    struct paint_cache cache;
    uint64_t (*prepare_node)(struct paint_rows *, const struct plan *, struct paint_cache *, uint32_t);
    bool (*reads_body_cold)(struct paint_rows *, const struct plan *, uint32_t, struct u16_bool_u32_u32_tuple_bool_option_map *);
    struct paint_inputs_option (*read)(struct paint_rows *, const struct plan *, uint32_t, struct basis);
};

struct paint_rows_option {
    bool some;
    struct paint_rows value;
};

struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple {
    const struct style_unit *first;
    struct schedule_interval_u32_option second;
    bool third;
    struct metrics_column_option fourth;
};

struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option {
    bool some;
    struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple value;
};

// A plan without retained style operands carries only the absent pointer.
struct baked_mounted {
    struct plan *plan;
#if !EXACT_CORE_PRODUCT
    bool fixed;
#endif
    struct paint_rows_option paint;
    struct style_site_option (*sheet_headers)(void *context, uint32_t);
    void *sheet_headers_context;
    struct literal_baked *values;
    struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option dynamic;
};

struct operands {
    void *self;
    struct style_site_lookup (*sheet_headers)(void *);
    struct paint_rows *(*paint)(void *);
    struct paint_rows *(*paint_mut)(void *);
    struct literal_baked *(*values)(void *);
};

struct baked_values {
    struct style_prop_id_bool_u64_triple_value_style_value_map numbers;
    struct style_prop_id_bool_pair_slice_value_style_value_map_map strings;
    struct style_prop_id_bool_pair_slice_set_map clears;
};

// The presenter whose admission rules the tool or session is checking.
enum admission_host : uint8_t {
    ADMISSION_HOST_PORTABLE,
    ADMISSION_HOST_GTK,
    ADMISSION_HOST_UI_KIT,
    ADMISSION_HOST_APP_KIT,
    ADMISSION_HOST_ANDROID_CANVAS,
#if !EXACT_CORE_PRODUCT || EXACT_ANDROID_PLACEMENT
    // The standalone canvas with the windowed list consumer linked.
    ADMISSION_HOST_ANDROID_HYBRID,
#endif
};

struct code_scan {
    char unused;
};

enum clipboard_site_kind : uint8_t {
    CLIPBOARD_SITE_MODULE,
    CLIPBOARD_SITE_COMMAND,
};
struct clipboard_site {
    enum clipboard_site_kind kind;
    union {
        const struct modules_row *module;
        struct slice command;
    };
};

enum code_value_kind : uint8_t {
    CODE_VALUE_BOOL,
    CODE_VALUE_NUMBER,
    CODE_VALUE_STR,
};
struct code_value {
    enum code_value_kind kind;
    union {
        bool bool_;
        double number;
        struct str_id str;
    };
};

enum expression_error_kind : uint8_t {
    EXPRESSION_ERROR_OPCODE,
    EXPRESSION_ERROR_SHAPE,
};
struct expression_error {
    enum expression_error_kind kind;
    union {
        enum opcode opcode;
    };
};

struct code_template {
    struct plan_value_list locals;
    struct plan_value_list stack;
    bool joined;
};

struct writers {
    struct u32_list targets;
    struct u32_u32_pair_set seen;
};

enum writer_use : uint8_t {
    WRITER_USE_REQUIRED,
    WRITER_USE_CONDITIONAL,
};

struct heights_reads {
    size_t remaining;
    bool partial;
    size_t cycles;
    struct bool_u32_pair_plan_value_bool_pair_list_shared_map cache;
    struct bool_u32_pair_set active;
};

enum core_plan_heights_input_kind : uint8_t {
    CORE_PLAN_HEIGHTS_INPUT_LOAD,
    CORE_PLAN_HEIGHTS_INPUT_VALUES,
    CORE_PLAN_HEIGHTS_INPUT_UNKNOWN,
};
struct core_plan_heights_input {
    enum core_plan_heights_input_kind kind;
    union {
        struct {
            bool first;
            uint32_t second;
        } load;
        struct plan_value_bool_pair_list *values;
    };
};

struct core_plan_heights_input_list {
    struct core_plan_heights_input *at;
    uint32_t count, room;
};

struct heights_path {
    struct core_plan_heights_input_list locals;
    struct core_plan_heights_input_list stack;
};

struct scalar_body_list {
    struct scalar_body *at;
    uint32_t count, room;
};

struct scalar_checked {
    struct key_table_type_kind_detail_pair_option seen;
    struct scalar_body_list pending;
    bool calls;
    enum expression mode;
    const struct display_scope *scope;
};

enum goal_kind : uint8_t {
    GOAL_CHOICE,
    GOAL_INPUT,
    GOAL_POSITIONS,
    GOAL_PAYLOAD,
    GOAL_PRODUCER,
};
struct goal {
    enum goal_kind kind;
    union {
        struct {
            uint32_t first;
            bool second;
        } input;
        enum type_kind payload;
        struct {
            uint32_t first;
            bool second;
        } producer;
    };
};

struct scalar_body {
    struct u32_option arm;
    struct plan_code expr;
    struct goal goal;
    size_t depth;
    struct u32_option save;
};

struct column_link {
    // The store and each kind's value rule.
    const struct columns_link *store;
    // The kind a property of this ordinal is carried as, where it is.
    struct columns_kind_option (*kind)(uint16_t);
    // What a host reads of a node's columns beside its authored state: the node's flags with
    // a carried `focusable` and `disabled` applied, given the flags it has and the two bits,
    // as the current engine's walk reads the properties.
    uint32_t (*flags)(const struct properties_properties *, uint32_t, struct u32_x2);
    // The accessibility state bits a node's columns author, by the scene's table of states,
    // and a range's value in millionths of its range: what a host is given of them in the
    // node's authored row.
    struct u32_u32_pair (*state)(const struct properties_properties *);
    // Admission's part: a carried property is not missing, and a shape the carried properties
    // select that the core does not mount is.
    void (*admit)(const struct plan *, struct vm_admission *);
    // Write one node's column from a binding's value through the store given; `false` where
    // the value was of another kind and the column is unset.
    bool (*publish)(const struct columns_link *, struct core_turn *, struct slot_id, uint16_t, enum columns_kind, const struct plan_value *, bool *out, struct core_fault *error);
#if EXACT_FIELD_DECORATIONS
    // What a name of a field's `decorationStyles` table paints.
    struct u32_x5_option (*decoration)(const struct plan *, struct slice, struct slice);
#endif
#if EXACT_INLINE_ATOMS
    struct atom_link atoms;
#endif
#if !EXACT_CORE_PRODUCT
    // An authored test leaves a style at its initial value while the core cannot read the
    // value that the app gives it.
    bool lenient;
    // An authored test ignores what only a host shows or performs.
    bool authored;
#endif
};

struct core_plan_shadows_shadow_layer_list {
    struct core_plan_shadows_shadow_layer *at;
    uint32_t count, room;
};

struct shadow_list;
struct paint_inputs;
struct shadow_list {
    struct core_plan_shadows_shadow_layer_list layers;
    void (*read)(const struct shadow_list *, struct paint_inputs *);
};

// Sorted by property after applying the last declaration for each property.
struct css_list {
    struct u32_transition_timing_pair_list value;
};

struct anim_entry_list {
    struct anim_entry *at;
    uint32_t count, room;
};

struct anim_list {
    struct anim_entry_list entries;
    bool exit;
};

enum motion_timeline_kind : uint8_t {
    MOTION_TIMELINE_SOURCE,
    MOTION_TIMELINE_HORIZONTAL,
    MOTION_TIMELINE_DRAG,
    MOTION_TIMELINE_SCOPE,
    MOTION_TIMELINE_CONSUMER,
    MOTION_TIMELINE_RANGE,
};
// Names index comma-separated tokens in the plan string pool from one. Zero denotes `all` in a
// scope. Range ends keep their units until layout.
struct motion_timeline {
    enum motion_timeline_kind kind;
    union {
        uint32_t source;
        bool horizontal;
        // The translation a gesture gives this node, and whether it reads the horizontal
        // one.
        struct {
            uint32_t first;
            bool second;
        } drag;
        struct u32_list scope;
        uint32_t consumer;
        struct {
            struct u32_x2 first;
            uint8_t second;
        } range;
    };
};

enum paint_field_kind : uint8_t {
    PAINT_FIELD_BACKGROUND,
    PAINT_FIELD_OBJECT_FIT,
    PAINT_FIELD_SYMBOL_RENDERING,
    PAINT_FIELD_SYMBOL_PALETTE,
    PAINT_FIELD_TINT,
    PAINT_FIELD_SHADOWS,
    PAINT_FIELD_GRADIENT,
    PAINT_FIELD_Z_INDEX,
    PAINT_FIELD_OPACITY,
    PAINT_FIELD_PRESS_HAPTIC,
    PAINT_FIELD_POSITION_AREA,
    PAINT_FIELD_FOREGROUND_BLUR,
    PAINT_FIELD_FILL,
    PAINT_FIELD_STROKE,
    PAINT_FIELD_TRANSLATE,
    PAINT_FIELD_TRANSLATE_PERCENT,
    PAINT_FIELD_TRANSLATE_Z,
    PAINT_FIELD_SCALE,
    PAINT_FIELD_ROTATE,
    PAINT_FIELD_TRANSITION,
    PAINT_FIELD_TRANSFORM_ORIGIN,
    PAINT_FIELD_COLOR_SCHEME,
    PAINT_FIELD_ACCENT_COLOR,
    PAINT_FIELD_CARET_COLOR,
    PAINT_FIELD_FONT_SMOOTHING,
    PAINT_FIELD_GLASS_TINT,
    PAINT_FIELD_SCROLL_EDGE_EFFECT,
    PAINT_FIELD_PRESS_OPACITY,
    PAINT_FIELD_PRESS_OPACITY_TO,
    PAINT_FIELD_PRESS_SCALE,
    PAINT_FIELD_PRESS_BACKGROUND_COLOR,
    PAINT_FIELD_ANIMATION,
    PAINT_FIELD_EXIT_ANIMATION,
    PAINT_FIELD_ANIMATION_TIMELINE,
    PAINT_FIELD_ANIMATION_RANGE,
    PAINT_FIELD_TIMELINE_SCOPE,
    PAINT_FIELD_SCROLL_TIMELINE_NAME,
    PAINT_FIELD_SCROLL_TIMELINE_AXIS,
    PAINT_FIELD_DRAG_TIMELINE,
    PAINT_FIELD_SCROLL_EDGE_HIDDEN,
    PAINT_FIELD_CURSOR,
    PAINT_FIELD_BORDER,
    PAINT_FIELD_CORNER,
    PAINT_FIELD_VECTOR_METRIC,
    PAINT_FIELD_STROKE_DASHARRAY,
};
struct paint_field {
    enum paint_field_kind kind;
    union {
        uint8_t border;
        uint8_t corner;
        uint8_t vector_metric;
    };
};

enum paint_value_kind : uint8_t {
    PAINT_VALUE_NONE,
    PAINT_VALUE_CURRENT,
    PAINT_VALUE_PAIR,
    PAINT_VALUE_ACCENT,
    PAINT_VALUE_ORIGIN,
    PAINT_VALUE_ROTATION,
    PAINT_VALUE_FIT,
    PAINT_VALUE_INDEX,
    PAINT_VALUE_OPACITY,
    PAINT_VALUE_ROLE,
    PAINT_VALUE_ACCENT_ROLE,
    PAINT_VALUE_POINTS,
    PAINT_VALUE_EM,
    PAINT_VALUE_REM,
    PAINT_VALUE_PERCENT,
    PAINT_VALUE_CONCENTRIC,
};
struct paint_value {
    enum paint_value_kind kind;
    union {
        struct u32_x2 pair;
        // A role's pair where the platform draws that role in the accent.
        struct u32_x2 accent;
        struct {
            struct u32_x2 first;
            uint8_t second;
        } origin;
        struct {
            struct u32_x3 first;
            uint32_t second;
        } rotation;
        uint32_t fit;
        struct i32_option index;
        uint32_t opacity;
        uint8_t role;
        // A role that the platform draws in the accent, where a presentation can dim it.
        uint8_t accent_role;
        uint32_t points;
        uint32_t em;
        uint32_t rem;
        uint32_t percent;
        // The least radius of a corner that follows the box around.
        uint32_t concentric;
    };
};

// A product's typed literal and its selected reader.
struct paint_op {
    struct paint_field field;
    struct paint_value value;
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis);
};

enum computed_declaration_kind : uint8_t {
    COMPUTED_DECLARATION_SET,
    COMPUTED_DECLARATION_CLEAR,
    COMPUTED_DECLARATION_EMPTY_SHADOW,
    COMPUTED_DECLARATION_PALETTE,
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    COMPUTED_DECLARATION_DASHES,
#endif
    COMPUTED_DECLARATION_SHADOWS,
    COMPUTED_DECLARATION_GRADIENT,
    COMPUTED_DECLARATION_EMPTY_ANIM,
    COMPUTED_DECLARATION_TRANSITION,
    COMPUTED_DECLARATION_KEYFRAME_ANIMS,
    COMPUTED_DECLARATION_TIMELINE,
    COMPUTED_DECLARATION_PAINT,
    COMPUTED_DECLARATION_PLACEHOLDER_COLOUR,
    COMPUTED_DECLARATION_MODED,
    COMPUTED_DECLARATION_INVALID,
    COMPUTED_DECLARATION_MALFORMED_HEIGHT,
};
struct computed_declaration {
    enum computed_declaration_kind kind;
    union {
        struct value_style_value set;
        struct u32_x3_list palette;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        struct slice dashes;
#endif
        struct shadow_list shadows;
        struct linear_fill *gradient;
        bool empty_anim;
        struct css_list transition;
        struct anim_list keyframe_anims;
        struct motion_timeline timeline;
        struct paint_op paint;
        struct u32_x2 placeholder_colour;
        // A paint that reads a colour some mode changes.
        struct moded *moded;
        struct slice invalid;
    };
};

// The node of a mounted style, and whether the plan has a dataset, which the first height that
// needs the answer looks up for the whole mount.
struct computed_mounted {
    const struct nodes_row *node;
    struct bool_option *datasets;
};

// The explicit tracks used by both plan admission and the layout driver.
struct grid_link {
    bool (*guard_in_scope)(const struct plan *, struct u32_option, uint32_t);
    bool (*configure)(const struct plan *, struct layout_driver *, struct layout_driver **out, struct slice *error);
    struct size_option (*tracks)(const struct plan *, struct bindings_row);
};

struct grid_link_option {
    bool some;
    struct grid_link value;
};

struct bound_style;
struct style_unit;
// The function pointer keeps template evaluation and dynamic binding out of products without
// non-enumerated line heights. Only open bindings need the unit scan.
struct line_heights {
    struct computed_declaration_option (*open)(const struct plan *, struct bindings_row, const struct plan_value *);
    struct bound_style *(*prepare)(const struct style_unit *, const struct plan *, struct bindings_row, struct metrics_column_option, bool);
};

struct line_heights_option {
    bool some;
    struct line_heights value;
};

struct display_scope;
struct core_plan_links;
struct computed_mounted_option;
// The generated product supplies the parser's answers for its own wire rows. Only a product with
// a dynamic declaration takes the evaluator for a bound style.
struct style_unit {
    struct border_paint (*borders)(const struct computed_style *);
    // Check flow and slot scope only for bindings that can select block layout.
    void (*block)(const struct plan *, struct bool_option (*)(void *context, uint32_t), void *, struct metrics_column_option, void (*)(void *context, uint32_t), void *);
    // Check display and filter guard inputs in their mounted frame.
    bool (*display_scope)(struct display_scope *, const struct nodes_row *, struct bindings_row);
    struct grid_link_option grid;
    const struct offset_link *offsets;
    bool (*math)(struct layout_driver *, struct layout_driver **out, struct slice *error);
    struct font_calculation_option (*font_math)(uint32_t, double, struct f32_x2, float, float);
    bool (*typography)(struct layout_driver *, struct layout_driver **out, struct slice *error);
    void (*insets)(struct core_session *, struct i32_x4);
    // The reader of the named text styles' rows: present exactly when a declaration of the
    // plan can name one, and the only name of the rows a product holds. Admission refuses a
    // literal that names one without it. A computed alternative is parsed by the product's
    // own `parse`, which lists a named one only beside this reader, so a session asked for
    // one without it has another plan's links and refuses the turn.
    const struct named_named *named;
    struct computed_declaration_option (*metric)(const struct plan *, struct bindings_row, const struct plan_value *, enum metrics_column);
    struct literal_baked *(*baked)(const struct plan *, struct core_plan_links);
    const struct paint_unit *paint;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *);
    // The selected readers for non-enumerated line heights.
    struct line_heights_option line_height;
    struct bound_style *(*bind)(const struct plan *, struct bindings_row, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_mounted_option);
};

// The destination and diagnostics for one bound declaration.
struct style_write {
    const struct plan *plan;
    struct paint_rows *paint;
    struct core_turn *turn;
    struct slot_id site;
    struct properties_field field;
    struct slice_list *journal;
    uint32_t view;
};

struct bound_style {
    void *self;
    bool (*publish)(void *, const struct plan_value *, struct style_write, struct core_fault *error);
};

struct computed_declaration_option {
    bool some;
    struct computed_declaration value;
};

struct u64_computed_declaration_map {
    struct u64_computed_declaration_map_entry *at;
    uint32_t count, room;
};

struct slice_computed_declaration_map {
    struct slice_computed_declaration_map_entry *at;
    uint32_t count, room;
};

struct alternatives {
    struct computed_declaration_option none;
    struct u64_computed_declaration_map numbers;
    struct slice_computed_declaration_map strings;
};

struct dynamic_style_callback {
    struct bindings_row binding;
    struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row, const struct plan_value *);
    void *parse_context;
    struct computed_declaration_option (*open_height)(const struct plan *, struct bindings_row, const struct plan_value *);
    struct u16_bool_pair_option tracked;
};

struct border_binding {
    uint16_t first;
    bool second;
    struct alternatives third;
};

struct u8_dials_dial_pair_list {
    struct u8_dials_dial_pair *at;
    uint32_t count, room;
};

struct ramp_list {
    struct ramp *at;
    uint32_t count, room;
};

// The colours of one declaration that follow a dial.
struct dials_dialed {
    // The declaration, by its place in `Moded::values`.
    uint8_t value;
    // The place of each colour, as `colours` visits them.
    struct u8_dials_dial_pair_list colours;
    struct ramp_list ramps;
};

// A formula and the dial it follows, by its row in the plan.
struct dials_dial {
    uint8_t first;
    struct formula second;
};

struct u32_dials_stop_pair_list {
    struct u32_dials_stop_pair *at;
    uint32_t count, room;
};

// One appearance of a gradient's layer. Its samples depend on the colours at both sides of each,
// so a step bakes the whole ramp again.
struct ramp {
    // Zero for the bottom layer, then those above it in paint order.
    uint8_t layer;
    bool dark;
    struct interpolation how;
    // The binary32 position of each stop from 0 to 1, and its colour.
    struct u32_dials_stop_pair_list stops;
};

enum dials_stop_kind : uint8_t {
    DIALS_STOP_FIXED,
    DIALS_STOP_DIAL,
};
struct dials_stop {
    enum dials_stop_kind kind;
    union {
        struct wide fixed;
        struct dials_dial dial;
    };
};

struct size_moded_box_pair_list {
    struct size_moded_box_pair *at;
    uint32_t count, room;
};

// What a step changes outside the paint of the boxes at rest.
struct inks {
    // The text colours that follow a dial: the place of each in `Modes::inks`, and its value.
    struct size_moded_box_pair_list tokens;
    // The declarations whose look under a pointer reads a dial.
    struct u32_u8_map hovers;
};

struct fill_callers {
    struct key_table_u32_option_list lists;
    struct bool_list bodies;
    struct bool_list regions;
};

struct body_calls_list {
    struct body_calls *at;
    uint32_t count, room;
};

struct callers {
    struct body_calls_list calls;
    struct key_table_u32_option_plan_code_bool_triple_list arguments;
    struct bool_list blocked_arms;
    struct fill_callers fills;
};

struct callers_option {
    bool some;
    struct callers value;
};

// Per-admission answers for derives and local initializers shared by style guards.
struct display_scope {
    const struct plan *plan;
    struct size_list order;
    struct u8_list_option ready;
    struct callers_option callers;
};

struct body_calls {
    size_t count;
    bool unframed;
};

struct linear_fill_list {
    struct linear_fill *at;
    uint32_t count, room;
};

// One linear gradient: baked direction components as binary32 and the resolved stops. With
// `LAYERS`, the bottom layer of a background, which can be radial.
struct linear_fill {
    struct u32_x2 axis;
    bool corner;
    struct u32_x2_list_x2 ramps;
    struct radial_option radial;
    struct linear_fill_list above;
};

enum translate_binding_kind : uint8_t {
    TRANSLATE_BINDING_TEXT,
    TRANSLATE_BINDING_NO_LAYOUT,
    TRANSLATE_BINDING_PAINT,
    TRANSLATE_BINDING_STYLE,
    TRANSLATE_BINDING_LINKED,
    TRANSLATE_BINDING_CLEAR,
};
struct translate_binding {
    enum translate_binding_kind kind;
    union {
        struct str_id text;
        struct {
            struct style_prop_id id;
            struct value_style_value value;
        } style;
        struct {
            struct style_prop_id first;
            struct value_style_value second;
        } linked;
        struct style_prop_id clear;
    };
};

struct translate_binding_option {
    bool some;
    struct translate_binding value;
};

struct checked_binding {
    uint32_t rule_idx;
    struct translate_binding_option literal;
    bool computed;
    bool themed_display;
    struct bool_option block_choice;
    bool reverse_scroll;
    bool check_press_target;
    bool refused_transition;
    // The list names a value that only a drawing has.
    bool svg_transition;
    bool percent_block_offset;
    bool node_check;
    bool refused_layout;
    struct slice_option refused_axis;
};

struct checked_binding_list {
    struct checked_binding *at;
    uint32_t count, room;
};

struct binding_page {
    struct u16_list indices;
    struct checked_binding_list rows;
};

struct box_cache {
    struct u16_x512 slots;
    struct u8_u32_list_box_summary_slice_list_tuple_list entries;
};

enum text_method : uint8_t {
    TEXT_METHOD_SELECT,
    TEXT_METHOD_SELECTION_RANGE,
    TEXT_METHOD_RANGE_TEXT,
};

// A mounted list's logical row count and end tolerance, shared by direct and worker presentation.
// Its placement reaches a host as scene requests (LLP 1172.002.001).
struct list_rows {
    size_t count;
    // Exclusive distance from the native end within which a reader follows it. Zero for a
    // list that does not follow its end.
    double end_slack;
};

// Keep admission and execution together when a host replaces an evaluator. Dynamic readers admit
// by opcode and call in the census instead.
struct core_plan_bodies {
    bool (*admits)(struct u8_list);
    bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error);
};

// The immutable plan's decoder and its matching admission check. Keep the validation entry
// private so only a PlanView can supply a validated plan.
struct decoder {
    struct tables tables;
    bool paged;
    struct slice_option kinds;
};

// Capabilities of generated entries that share the same selection bits.
struct product {
    bool flex;
    bool grid;
    bool buttons;
    struct u16_list bound_edges;
};

struct product_option {
    bool some;
    struct product value;
};

// Only a product with a router links its launch, write checks and turn operations.
struct route_links {
    bool (*launch)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error);
    const struct route_ops *operations;
    // Whether a turn may commit this router value.
    bool (*router)(const struct plan *, struct core_route_routes *, const struct plan_value *);
    // An engine's check of the same value by its location table. It stands beside the
    // product's and replaces nothing: a turn commits a router both admit.
    bool (*location)(const struct plan *, struct core_route_routes *, const struct plan_value *);
};

struct route_links_option {
    bool some;
    struct route_links value;
};

// The entries that keep a keyed region's rows one occurrence at a time.
struct kept_links {
    const struct fns *fns;
    // The root's keyed region, when it is the root's only content.
    struct u32_option (*rows)(struct any);
    bool (*occurrences)(struct any, const struct plan *, uint32_t, struct core_eval_scope *, struct template_kept *, struct occurrences *out, struct trap *error);
    bool (*occurrence)(struct any, const struct template_occurrence *, struct core_eval_scope *, struct instances_instances_plan_value *, struct sole *, struct rendered *out, struct trap *error);
};

struct kept_links_option {
    bool some;
    struct kept_links value;
};

// The entries that keep the rows of the root's lists among its other content.
struct root_lists {
    const struct fns *value;
};

struct root_lists_option {
    bool some;
    struct root_lists value;
};

struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple;
struct style_unit_ref_style_value_reader_metrics_column_option_triple_option;
// Keyed renderer operations selected by products with regions.
struct region_links {
#if !EXACT_CORE_PRODUCT
    // An authored test has no presenter to place the list or retain its initial rows.
    bool hostless_lists;
#endif
    bool (*shape)(const struct plan *, const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *, const struct column_link *, struct slice *error);
    // The child interval the plan's outer regions share, which places the marker.
    struct schedule_interval_u32_option (*interval)(const struct plan *);
    bool (*lower)(const struct plan *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct style_unit_ref_style_value_reader_metrics_column_option_triple_option, const struct column_link *, bool (*)(const struct plan *, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option, const struct column_link *, struct template_template *out, struct slice *error), struct any *out, struct slice *error);
    const struct region_tree *tree;
    bool (*render)(struct any, const struct plan *, struct core_eval_scope *, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct sole *, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
    // Implied margins for fixed description tags mounted by this region renderer.
    const struct description_margins *descriptions;
    // A plan whose regions are all conditional links no kept rows.
    struct kept_links_option kept;
    // A plan whose root has no list among other content links none.
    struct root_lists_option beside;
};

struct region_links_option {
    bool some;
    struct region_links value;
};

// Scroll ports and overflow declarations select the kernel's two-axis clip rule. Only a bound
// horizontal axis also selects the port check.
struct clip_unit {
    struct bool_list (*horizontal_ports)(const struct plan *, struct size_list);
    struct bool_x2 (*axes)(const struct plan *, const struct nodes_row *);
};

struct clip_unit_option {
    bool some;
    struct clip_unit value;
};

struct session_theme;
// A theme's fixed colour entry by name; a product whose plan has no theme names none.
struct theme_link {
    // A dynamic parser may prepare one table for the declarations in a pass.
    void (*batch)(const struct plan *, void (*)(void *context), void *);
    struct slice_option (*colour)(const struct plan *, struct slice);
    // Order the plan's rows by name for a session to search.
    struct session_theme (*open)(const struct plan *);
    struct plan_value (*themed)(const struct plan *, struct u32_list, struct properties_field, struct plan_value);
    bool contextual;
};

struct theme_link_option {
    bool some;
    struct theme_link value;
};

struct core_plan_links {
    struct decoder decoder;
    struct product_option product;
    // Present when the plan declares a native clipboard operation, including an unused
    // action.
    bool (*clipboard)(const struct plan *, struct clipboard_site, bool, struct bool_option *);
    // The host may name a metric column distinct from its typography column.
    struct metrics_column_option style_column;
    // The UIKit grouped cell’s text inset in layout units, sampled at session creation.
    struct i32_option uikit_row_inset;
    // The plan sets a property whose words select layout, publication or secure input, has a
    // list, a region at a delivered list's places (`delivers`) or a row of the admission
    // table with no unit, makes a call in a guard, toggles display, matches an option,
    // computes position, sets a native bar, or declares a tab. The bits are `PROPERTY_WORDS`,
    // `LISTS`, `WINDOWS`, `DELIVERED`, `UNREAD_ROWS`, `GUARD_CALLS`, `DISPLAY_TOGGLE`,
    // `OPTIONAL_DISPLAY`, `POSITION_CHOICES`, `NATIVE_BAR`, `TABS` and `HIDDEN_TEXT`.
    uint32_t property_mask;
    struct core_plan_bodies body;
    // The opcode names admission accepts: the evaluator's own table where admission is
    // dynamic. A product passes every name and links no table: its bodies are selected from
    // its own plan's instructions, and an instruction of another plan is in a body its links
    // do not hold, which is refused whole.
    bool (*opcodes)(struct slice);
    // The session's layout driver over the solvers of LLP 1186. Only sessions that mount
    // nodes or regions need one. A document projects its view separately.
    struct layout_driver *(*layout)(void);
    // Present exactly when the plan needs a session.
    bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error);
    const struct style_unit *styles;
    // Present exactly when the plan has a router.
    struct route_links_option routes;
    // Present exactly when the plan has a keyed region.
    struct region_links_option regions;
    // Present exactly when the plan has a scroll view or an overflow declaration.
    struct clip_unit_option clips;
    // Present for a resource, declared fetch, or action that sends.
    const struct source_links *data;
    struct fetch_link_option fetches;
    // Present exactly when the plan has a theme.
    struct theme_link_option theme;
    // Present exactly when a node carries a property as a column.
    const struct column_link *columns;
    const struct native_tables *native;
};

struct geometry_reading;
struct visits_edits_option;
// The source book and optional current-time scheduler named by a generated product.
struct source_links {
    struct plan_value_option (*geometry)(const struct plan *, const struct resources_row *, const struct geometry_reading *);
    struct plan_value_option (*viewport)(const struct plan *, uint32_t, const struct core_data_viewport_sample *);
    struct plan_value_option (*terminal_surface)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *);
    struct plan_value_option (*host_facts)(const struct plan *, const struct resources_row *, const struct host_facts *);
    bool page;
    bool accounts;
    bool public_account;
    enum link_members members;
    struct core_eval_scope *(*visit_inputs)(const struct plan *, struct visit_inputs_row_list, struct core_eval_scope *, struct visits_edits_option, struct mounted_bodies *, bool (*)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error));
    bool paginated;
    bool failures;
    bool mutation_owners;
    bool (*lower)(const struct plan *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct fetch_link_option, struct size_list, struct size_list, struct viewport_reader_core_data_viewport_sample_pair_option, struct plan_value_option (*)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *), struct plan_value_option (*)(const struct plan *, const struct resources_row *, const struct host_facts *), struct book **out, struct slice *error);
    bool sends;
    bool calls;
    bool schedule;
};

enum window_target_kind : uint8_t {
    WINDOW_TARGET_PREPARE,
    WINDOW_TARGET_PREPARE_END,
    WINDOW_TARGET_ANCHOR,
    WINDOW_TARGET_END,
    WINDOW_TARGET_NATIVE_CLIP,
    WINDOW_TARGET_NATIVE_END,
};
struct window_target {
    enum window_target_kind kind;
    union {
        struct f64_option prepare;
        // A jump to the native limit holds the clip until release, then follows the
        // measured end.
        struct {
            bool completed;
        } native_end;
    };
};

struct follow_reader {
    struct core_eval_step_list body;
    struct size_set reads;
};

enum follow_kind : uint8_t {
    FOLLOW_CHECK,
    FOLLOW_MOUNT,
};
// Admission proves the expression in the list's scope. A mounted window shares the admitted body
// with other occurrences in the same session.
struct follow {
    enum follow_kind kind;
    union {
        struct {
            bool (*first)(const struct plan *, struct u32_option, struct bindings_row);
            bool (*second)(struct u8_list, struct core_eval_step_list *out, struct slice *error);
        } check;
        struct mounted_bodies *mount;
    };
};

enum margin_length_kind : uint8_t {
    MARGIN_LENGTH_PX,
    MARGIN_LENGTH_PERCENT,
};
// One side of a `reach-margin`.
struct margin_length {
    enum margin_length_kind kind;
    union {
        double px;
        // Of the port's extent along the list's axis.
        double percent;
    };
};

struct margin_length_x2 {
    struct margin_length at[2];
};

// How far past the port, before and after it, an edge row may be when its edge fires. The default
// is one port each side.
struct margin {
    struct margin_length_x2 value;
};

struct lists_options {
    double estimate;
    size_t initial;
    struct margin margin;
    bool follow_end;
    struct follow_reader *follow_reader;
    // `scroll-start="end"`, admitted only where a host places the list.
    bool start_end;
};

struct u32_section_space_pair_list {
    struct u32_section_space_pair *at;
    uint32_t count, room;
};

struct cells {
    struct any program;
    struct region_links links;
    double inset;
    struct u32_u8_pair_list fields;
    struct u32_section_space_pair_list sections;
};

enum section_space_kind : uint8_t {
    SECTION_SPACE_FOLLOWING,
    SECTION_SPACE_CHOSEN,
};
// The margins of a windowed section between two others. No margin collapses across the slots.
struct section_space {
    enum section_space_kind kind;
    union {
        // Fixed margins: the top margin of a section after the first.
        double following;
        // Each section's footer chooses its bottom margin. Every section but the last
        // holds the whole space to the next one, so that no slot reads another section's
        // footer.
        struct {
            double top;
            struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *);
        } chosen;
    };
};

enum flex_role_kind : uint8_t {
    FLEX_ROLE_ROW,
    FLEX_ROLE_PORT,
    FLEX_ROLE_SIBLING,
};
struct flex_role {
    enum flex_role_kind kind;
    union {
        int32_t port;
    };
};

struct program_row {
    struct slice caption;
    bool basic_latin;
    struct slice original;
    uint32_t fill;
};

struct program_entry {
    uint16_t page;
    uint32_t name;
    uint32_t caption;
    uint32_t end;
    uint32_t fill;
    bool basic_latin;
};

struct program_entry_list {
    struct program_entry *at;
    uint32_t count, room;
};

struct core_plan_program_rows {
    struct program_entry_list index;
    struct slice_list pages;
};

enum program_column_kind : uint8_t {
    PROGRAM_COLUMN_ITEM,
    PROGRAM_COLUMN_FIELD,
};
struct program_column {
    enum program_column_kind kind;
    union {
        size_t field;
    };
};

enum program_fill_kind : uint8_t {
    PROGRAM_FILL_CONSTANT,
    PROGRAM_FILL_COLUMN,
};
struct program_fill {
    enum program_fill_kind kind;
    union {
        uint32_t constant;
        struct program_column column;
    };
};

struct program_part_list {
    struct program_part *at;
    uint32_t count, room;
};

struct plan_value_list_core_plan_program_rows_shared_pair {
    struct plan_value_list first;
    struct core_plan_program_rows *second;
};

struct plan_value_list_core_plan_program_rows_shared_pair_option {
    bool some;
    struct plan_value_list_core_plan_program_rows_shared_pair value;
};

struct program_bound {
    struct slice name;
    struct program_column key;
    struct program_fill fill;
    struct program_part_list template;
    struct plan_value_list_core_plan_program_rows_shared_pair_option cached;
};

enum program_source_kind : uint8_t {
    PROGRAM_SOURCE_LITERAL,
    PROGRAM_SOURCE_SLOT,
};
struct program_source {
    enum program_source_kind kind;
    union {
        struct core_plan_program_rows *literal;
        struct program_bound slot;
    };
};

struct program_program {
    int32_t height;
    struct program_source source;
    struct slice_u32_pair_option selection;
};

struct program_snapshot {
    bool live;
    bool opening;
    int32_t height;
    struct core_plan_program_rows *rows;
    struct size_u32_pair_option selected;
    struct program_column key;
};

struct handoff {
    struct core_plan_program_rows *value;
};

struct handoff_option {
    bool some;
    struct handoff value;
};

// A closed, full-window list that can be drawn before the first engine update. The caption is
// centered in its row, with an absolute size and opaque sRGB ink.
struct program_opening {
    struct program_snapshot table;
    uint32_t size;
    uint32_t ink;
    struct handoff_option handoff;
};

struct program_program_option {
    bool some;
    struct program_program value;
};

struct program_program_option_option {
    bool some;
    struct program_program_option value;
};

// One plan visit owns both the first projection and the rows used to validate actions. Drop the
// visit when the page changes.
struct program_visit {
    struct handoff_option opening;
    struct program_program_option_option program;
};

enum core_plan_program_input_kind : uint8_t {
    CORE_PLAN_PROGRAM_INPUT_LITERAL,
    CORE_PLAN_PROGRAM_INPUT_FIELDS,
    CORE_PLAN_PROGRAM_INPUT_LIVE,
};
struct core_plan_program_input {
    enum core_plan_program_input_kind kind;
    union {
        struct slice literal;
        struct slice_list fields;
        const struct plan_value *live;
    };
};

enum program_part_kind : uint8_t {
    PROGRAM_PART_TEXT,
    PROGRAM_PART_COLUMN,
    PROGRAM_PART_INDEX,
};
struct program_part {
    enum program_part_kind kind;
    union {
        struct slice text;
        struct program_column column;
        int32_t index;
    };
};

struct time_request {
    double datetime;
    double now;
    struct slice format;
    double utc_offset;
};

// Wall clock origin and locale context for `<time datetime=...>`.
struct time_context {
    double epoch_at_zero;
    double utc_offset;
    struct slice locale;
    struct slice time_zone;
};

struct live_node {
    bool is_time;
    struct f64_option datetime;
    struct u8_option format;
    struct f64_option due;
    struct slice_option text;
    struct slice_option reserve;
    uint32_t duration_shape;
};

struct live_time_interval {
    struct f64_option start;
    struct f64_option end;
    struct f64_option value;
    struct f64_option due;
};

// Staged with the turn so a refusal preserves the committed presentation and deadlines.
struct live_times {
    struct time_context *context;
    bool context_changed;
    const struct column_link *columns;
    struct ordered_ordered_slot_id_live_node nodes;
    struct slot_id_live_time_interval_map *intervals;
    struct f64_option next_due;
};

struct computed_declaration_list {
    struct computed_declaration *at;
    uint32_t count, room;
};

struct dials_dialed_list {
    struct dials_dialed *at;
    uint32_t count, room;
};

// A declaration for each mode, each distinct one held once.
struct moded {
    // The declaration of each mode, as `Modes` packs one.
    struct u8_list by;
    struct computed_declaration_list values;
    // The formulas of the values that follow a dial.
    struct dials_dialed_list dials;
};

struct modes_axis {
    struct slice name;
    struct slice values;
    size_t count;
    uint32_t shift;
    uint8_t mask;
};

enum anim_easing_kind : uint8_t {
    ANIM_EASING_LINEAR,
    ANIM_EASING_EASE,
    ANIM_EASING_EASE_IN,
    ANIM_EASING_EASE_OUT,
    ANIM_EASING_EASE_IN_OUT,
    ANIM_EASING_CUBIC_BEZIER,
    ANIM_EASING_PIECEWISE_LINEAR,
};
struct anim_easing {
    enum anim_easing_kind kind;
    union {
        // Binary32 control points `[x1, y1, x2, y2]`.
        struct u32_x4 cubic_bezier;
        // Piecewise-linear `linear(...)` stops `[input_bits, output_bits]`.
        struct u32_x2_list piecewise_linear;
    };
};

struct anim_easing_option {
    bool some;
    struct anim_easing value;
};

struct anim_stop {
    // Binary32 offset in `[0.0, 1.0]`.
    uint32_t offset;
    struct anim_easing_option easing;
    // Binary32 opacity in `[0.0, 1.0]`.
    struct u32_option opacity;
    // Binary32 `[tx_px, ty_px, tx_pct, ty_pct]`.
    struct u32_x4_option translate;
    // Binary32 scale factors for the width and the height.
    struct u32_x2_option scale;
    // Binary32 angle in degrees.
    struct u32_option rotate;
    // `[light_rgba, dark_rgba]` packed `0xRRGGBBAA`.
    struct u32_x2_option background;
};

struct anim_stop_list {
    struct anim_stop *at;
    uint32_t count, room;
};

struct anim_entry {
    struct slice name;
    // Binary32 duration in milliseconds.
    uint32_t duration_ms;
    // Binary32 delay in milliseconds.
    uint32_t delay_ms;
    // Binary32 iteration count (`0.0` bits when `infinite == true`).
    uint32_t iterations;
    bool infinite;
    bool paused;
    // `0=normal, 1=reverse, 2=alternate, 3=alternate-reverse`.
    uint8_t direction;
    // `0=none, 1=forwards, 2=backwards, 3=both`.
    uint8_t fill_mode;
    struct anim_easing easing;
    struct anim_stop_list stops;
};

enum rotation_kind : uint8_t {
    ROTATION_CLEAR,
    ROTATION_AXIS,
};
// A zero angle establishes a stacking context (CSS Transforms 2). A value of `none` removes that
// context and resets the gesture angle.
struct rotation {
    enum rotation_kind kind;
    union {
        struct {
            struct f32_x3 name;
            float value;
        } axis;
    };
};

struct timeline_inputs {
    uint32_t source;
    bool horizontal;
    bool drag;
    struct u32_list scope;
    uint32_t consumer;
    struct f32_x2_u8_pair_option range;
};

// A component body can be entered by several definitions. A fill can also occupy the same arm,
// but runs in the scope of the call that supplied it.
struct mounts_entries {
    struct component_uses_row_ref_bool_pair_list bodies;
    struct component_uses_row_ref_list fills;
};

struct u32_mounts_entries_map {
    struct u32_mounts_entries_map_entry *at;
    uint32_t count, room;
};

struct mounts_calls {
    struct u32_mounts_entries_map entries;
    struct u32_component_slots_row_ref_list_map outlets;
    struct bool_list_option carriers;
    struct u32_u32_pair_bool_map linked;
    struct u32_u32_pair_component_uses_row_ref_list_map forwarding;
};

struct mounts_calls_box_option {
    bool some;
    struct mounts_calls *value;
};

struct component_cache {
    struct mounts_calls_box_option calls;
    bool scanned;
    struct u32_bool_pair_bool_map independent;
};

// Reuse one call and outlet index for the plan during a host check.
struct mounts_mounts {
    const struct plan *plan;
    struct component_cache *components;
};

struct branches {
    struct u32_set seen;
    struct u32_u32_bool_pair_option_pair_set nodes;
    struct u32_u32_bool_pair_option_bool_triple_set arms;
    struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map waiting;
    struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list stack;
};

// Ordinals of the lift background on a native DragOffer (LLP 1263.003).
enum lift_background : uint8_t {
    LIFT_BACKGROUND_AUTO,
    LIFT_BACKGROUND_TRANSPARENT,
    LIFT_BACKGROUND_BACKGROUND,
    LIFT_BACKGROUND_GROUPED,
    LIFT_BACKGROUND_SECONDARY_GROUPED,
    LIFT_BACKGROUND_TERTIARY_GROUPED,
};

struct panel_command {
    struct slice target;
    struct slice_option source;
    bool opens;
};

struct admission_host_option {
    bool some;
    enum admission_host value;
};

struct u32_presentation_presentation_pair_list;
struct native_tables {
#if CORE_PLAN_DESKTOP_AUDIO
    bool desktop_audio;
    bool desktop_video;
    bool media_time;
    bool media_seek;
    bool media_volume;
    bool media_rate;
#endif
#if CORE_PLAN_TEXT_EXPORT
    bool text_export;
#endif
#if CORE_PLAN_RANGE_TEXT
    bool range_text;
#endif
#if CORE_PLAN_SCROLL_SPACING
    bool scroll_spacing;
#endif
#if CORE_PLAN_WEB_LINKS
    bool web_links;
#endif
#if CORE_PLAN_KEPT_WINDOW
    bool kept_window;
#endif
#if CORE_PLAN_FULL_SCREEN
    bool full_screen;
#endif
#if CORE_PLAN_POINTER_EVENTS
    bool pointer_events;
#endif
#if CORE_PLAN_FRAME_MOVES
    bool frame_moves;
#endif
#if CORE_PLAN_BEFORE_UNLOAD
    bool before_unload;
#endif
#if CORE_PLAN_GTK_LIVE
    bool live_delivery;
#endif
    uint8_t mask;
    struct style_site_lookup (*sheet_headers)(const struct plan *);
    bool style_snapshot;
    bool preview;
    bool record_commands;
    bool unpainted;
    // The presenter measures and draws vertical paragraphs.
    bool vertical_text;
    bool selectable_paragraphs;
    // Transitions can link the presentation reader without the UIKit interaction.
    bool selection_groups;
#if !EXACT_CORE_PRODUCT || !EXACT_NATIVE || EXACT_LINUX
    struct admission_host_option host;
#endif
#if EXACT_NATIVE
    void (*check)(const struct plan *, enum admission_host, struct vm_admission *);
    bool (*field)(const struct properties_properties *, struct slice, struct field_hints *, struct slice *error);
    bool (*viewport)(const struct properties_properties *, uint32_t, bool, struct scene_sides *, struct slice *error);
#endif
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
    bool (*title)(const struct properties_properties *, uint32_t, struct scene_sides *, struct slice *error);
#endif
#if EXACT_NATIVE
    void (*effect)(uint32_t, struct f32_option, struct bool_option, bool, struct scene_sides *);
    bool (*dialog)(const struct properties_properties *, struct u32_slice_u32_triple *out, struct slice *error);
    bool (*dialog_part)(const struct properties_properties *, struct u32_option_bool_pair *out, struct slice *error);
    void (*snap)(const struct core_session *, struct slot_id, uint32_t, uint8_t, struct f32_x4, struct u32_u8_bool_f32_x2_tuple_option, struct scene_sides *);
    struct u32_presentation_presentation_pair_list (*presentation)(const struct plan *, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *));
#endif
};

// Command IDs resolve across mounted views by lowest node number. Inline runs cannot be command
// targets and are outside the core's admitted tree.
struct command_targets {
    struct slice_u32_map value;
};

struct declared_targets {
    struct command_targets literal;
    struct bindings_row_list dynamic;
};

// A rectangular workspace page (LLP 1115.002). A scroll keeps the button-list projection. A table
// has a fixed header and one keyed row template.
struct workspace_table {
    struct slice_list columns;
    struct u32_option button;
};

enum tint_kind : uint8_t {
    TINT_CURRENT,
    TINT_PAIR,
    TINT_ROLE,
};
struct tint {
    enum tint_kind kind;
    union {
        struct u32_x2 pair;
        uint8_t role;
    };
};

enum vector_color_kind : uint8_t {
    VECTOR_COLOR_NONE,
    VECTOR_COLOR_CURRENT,
    VECTOR_COLOR_PAIR,
    VECTOR_COLOR_ROLE,
};
struct vector_color {
    enum vector_color_kind kind;
    union {
        struct u32_x2 pair;
        uint8_t role;
    };
};

enum scope_color_kind : uint8_t {
    SCOPE_COLOR_ROLE,
    SCOPE_COLOR_AUTO,
    SCOPE_COLOR_INHERIT,
    SCOPE_COLOR_PAIR,
};
struct scope_color {
    enum scope_color_kind kind;
    union {
        uint8_t role;
        struct u32_x2 pair;
    };
};

// Only declarations at this node. A pair is selected in the consuming view's scheme.
struct colour_scope {
    struct bool_option dark;
    struct scope_color accent;
    struct scope_color caret;
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    // AppKit reads one plus the kernel's `FontSmoothing`. Zero inherits.
    uint32_t smoothing;
#endif
};

struct tint_option {
    bool some;
    struct tint value;
};

// The corners of a box that follow the box around.
struct concentric_concentric {
    uint8_t corners;
    const struct concentric_following *code;
};

struct vector_color_option {
    bool some;
    struct vector_color value;
};

struct rotation_option {
    bool some;
    struct rotation value;
};

struct scope_color_option {
    bool some;
    struct scope_color value;
};

struct anim_entry_list_x2 {
    struct anim_entry_list at[2];
};

struct paint_inputs {
    struct core_plan_shadows_shadow_layer_list shadows;
    struct core_plan_shadows_shadow_layer_list drop_shadows;
    const struct core_plan_shadows_shadow_layer *text_shadow;
    struct u32_x2 background;
    struct linear_fill *gradient;
    // One plus the schema colour role of the background and each physical side.
    struct u8_x5 roles;
    struct u32_x2_option_x4 borders;
#if EXACT_NATIVE
    // Accent marks for the background, then each physical side.
    uint8_t accent;
#endif
    // Zero for an absent declaration, otherwise one plus the schema enum.
    uint32_t object_fit;
    uint32_t press_haptic;
#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
    uint32_t popover_side;
#endif
    struct f32_option foreground_blur;
    uint32_t symbol_rendering;
    struct u32_x3_list_option symbol_palette;
    struct tint_option tint;
    struct f32_x2_x4 corners;
    struct concentric_concentric concentric;
    bool corners_written;
    struct u32_x2_option placeholder;
    struct i32_option z_index;
    struct f32_option opacity;
    struct vector_color_option fill;
    struct vector_color_option stroke;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    // Radius, stroke width, stroke opacity, cx, cy, x, y, rx, ry and dash offset, in field
    // order.
    struct f32_x10 vector_metrics;
    // A computed `stroke-dasharray`. The vector catalogue has a literal one.
    struct slice_option dashes;
#endif
    struct f32_x2_option translate;
    struct f32_x2_option translate_percent;
    struct f32_option translate_z;
    struct f32_x2_option scale;
    struct rotation_option rotation;
    // An authored none cancels playback without discarding the latest pose.
    struct bool_x2 skip_transition;
    const struct css_list *transition;
    // The duration a mount's layout choice selects, in seconds.
    struct f32_option layout_duration;
    // Position of the authored pivot relative to the centre of the mounted box.
    struct f32_x2_option scale_origin;
    struct u8_option color_scheme;
    struct scope_color_option accent_color;
    struct scope_color_option caret_color;
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    uint32_t font_smoothing;
#endif
    struct u32_x2_option glass_tint;
    struct f32_option press_opacity;
    struct f32_option press_opacity_to;
    struct f32_option press_scale;
    struct u32_x2_option press_background_color;
    // The declaration of the control around the node whose press these rows show, where that
    // is not the node itself. `press_scale` then replaces the node's scale.
    struct u32_option press_owner;
    // Enter and exit tracks borrow the selected operation, including dynamic choices.
    struct anim_entry_list_x2 animations;
    struct timeline_inputs timeline;
    uint16_t scroll_edge_effect;
    uint8_t scroll_edge_hidden;
    enum cursor cursor;
};

struct basis {
    const struct core_session *core;
    struct f32_x2 size;
    const struct text_node *row;
};

struct paint_scalar {
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis);
    struct u32_x2 value;
    struct u32_x2 detail;
};

struct core_plan_paint_op_list {
    struct core_plan_paint_op *at;
    uint32_t count, room;
};

enum core_plan_paint_op_kind : uint8_t {
    CORE_PLAN_PAINT_OP_SCALAR,
    CORE_PLAN_PAINT_OP_ROOT_SCALAR,
    CORE_PLAN_PAINT_OP_SHADOWS,
    CORE_PLAN_PAINT_OP_GRADIENT,
    CORE_PLAN_PAINT_OP_PALETTE,
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    CORE_PLAN_PAINT_OP_DASHES,
#endif
    CORE_PLAN_PAINT_OP_ANIMS,
    CORE_PLAN_PAINT_OP_TIMELINE,
    CORE_PLAN_PAINT_OP_CLEAR_ANIMS,
    CORE_PLAN_PAINT_OP_MODED,
    CORE_PLAN_PAINT_OP_TRANSITION,
#if !EXACT_CORE_PRODUCT
    CORE_PLAN_PAINT_OP_INVALID_FILTER,
#endif
    CORE_PLAN_PAINT_OP_EMPTY,
};
struct core_plan_paint_op {
    enum core_plan_paint_op_kind kind;
    union {
        struct paint_scalar scalar;
        struct paint_scalar root_scalar;
        struct shadow_list shadows;
        struct linear_fill *gradient;
        struct u32_x3_list palette;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        struct slice dashes;
#endif
        struct anim_list anims;
        struct motion_timeline timeline;
        bool clear_anims;
        // The operation of each mode, with each distinct one once.
        struct {
            struct u8_list by;
            struct core_plan_paint_op_list ops;
            // The declaration, where some of its colours follow a dial.
            struct moded *dialed;
        } moded;
        struct css_list transition;
    };
};

enum paint_source_kind : uint8_t {
    PAINT_SOURCE_FIXED,
    PAINT_SOURCE_CHOICE,
    PAINT_SOURCE_DYNAMIC,
    PAINT_SOURCE_INLINE,
};
struct paint_source {
    enum paint_source_kind kind;
    union {
        uint32_t fixed;
        struct {
            uint16_t first;
            uint32_t second;
        } choice;
        uint16_t dynamic;
        struct {
            uint16_t bytes;
            struct paint_field length;
        } inline_;
    };
};

struct preview_filters {
    struct slice_u32_map choices;
    struct op_slab ops;
};

struct u32_x2_accent_use_pair_option;
struct paint_unit {
    struct paint_rows_option (*prepare)(const struct plan *, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *, enum metrics_column), struct metrics_column_option);
    const struct rotation_checks *rotation;
    bool (*scale_origin)(const struct plan *, const struct nodes_row *, struct bindings_row);
    const struct filter_checks *filter;
    struct bound_style *(*bind)(const struct plan *, struct bindings_row, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_mounted_option);
    struct u32_x2_accent_use_pair_option (*accents)(const struct plan *, uint8_t);
};

enum window_reader_kind : uint8_t {
    WINDOW_READER_SINGLE,
    WINDOW_READER_FOREST,
};
struct window_reader {
    enum window_reader_kind kind;
    union {
        struct {
            struct slot_id first;
            struct list_list *second;
            const struct instances_instances_plan_value *third;
        } single;
        const struct windows *forest;
    };
};

struct window_reader_option {
    bool some;
    struct window_reader value;
};

// The core and the fixed operands shared by its mounted rows. A snapshot holds its own bound
// choices, so reading it can never observe a later edit's operand.
struct core_plan_paint_reader {
    struct window_reader_option windows;
    const struct core_session *core;
    const struct plan *plan;
    struct paint_rows *paint;
};

enum accent_use_kind : uint8_t {
    ACCENT_USE_ACCENT,
    ACCENT_USE_SHARE,
    ACCENT_USE_INK,
};
// What an `accent-color` around a colour role gives it on Apple's platforms.
struct accent_use {
    enum accent_use_kind kind;
    union {
        // Another role that the platform draws in its tint, and the alpha of 255 it takes
        // from it.
        uint8_t share;
    };
};

// The code for corners that follow the box around. The operation that sets such a corner holds
// it, so an app without the value links none of it.
struct concentric_following {
    struct f32_x2_x4 (*resolve)(const struct core_plan_paint_reader *, struct u32_option (*)(void *context, struct slot_id), void *, const struct text_node *, const struct paint_inputs *);
    // Keep the boxes that still follow, and add those whose corners differ from the last ones
    // shown to the rows that change. `shown` answers nothing for a box that was never shown.
    void (*refresh)(const struct core_plan_paint_reader *, struct u32_option (*)(void *context, struct slot_id), void *, struct f32_x2_x4_option (*)(void *context, struct slot_id), void *, struct slot_id_list *, struct text_node_list *);
};

enum hover_colour_kind : uint8_t {
    HOVER_COLOUR_CURRENT,
    HOVER_COLOUR_PAIR,
    HOVER_COLOUR_ROLE,
};
struct hover_colour {
    enum hover_colour_kind kind;
    union {
        struct u32_x2 pair;
        // One plus the schema colour role.
        uint8_t role;
    };
};

struct hover_colour_option {
    bool some;
    struct hover_colour value;
};

struct hover_colour_option_x4 {
    struct hover_colour_option at[4];
};

// The properties that a `:hover` block writes. Each replaces the element's own.
struct hover_look {
    // The declaration of the element that the pointer is over.
    uint32_t owner;
    struct hover_colour_option background;
    struct hover_colour_option_x4 borders;
    struct value_style_value_option ink;
    struct f32_option opacity;
    struct f32_x2_option scale;
};

struct hover_look_list {
    struct hover_look *at;
    uint32_t count, room;
};

struct generated_style_id_option_moded_box_pair_list {
    struct generated_style_id_option_moded_box_pair *at;
    uint32_t count, room;
};

struct u64_list_hover_look_list_pair {
    struct u64_list first;
    struct hover_look_list second;
};

// The look of one node.
struct hover_held {
    // One look, or one for each mode where a mode changes it.
    struct hover_look_list looks;
    // The properties whose colours follow a dial.
    struct generated_style_id_option_moded_box_pair_list dialed;
    // The looks at the values that the dials last had here, for all mounts of the node.
    struct u64_list_hover_look_list_pair filled;
};

struct u32_hover_held_map {
    struct u32_hover_held_map_entry *at;
    uint32_t count, room;
};

// The looks of a plan, and which nodes stop an inherited text colour with one of their own.
struct looks {
    struct u32_hover_held_map by_node;
    bool inks;
};

struct choice_choices {
    uint32_t none;
    struct u32_range ops;
    uint32_t num_len;
    uint32_t num_start;
    uint32_t str_start;
    uint32_t str_len;
};

struct dynamic_choice {
    struct bindings_row value;
};

struct presentation_presentation {
    // The declaration owns edge overrides. The mounted order decides adjacency.
    uint32_t grouped_edges;
    bool continuous;
    bool smooth_scroll;
    // Fixed control hit extensions in top, right, bottom, left order.
    struct f32_x4 slop;
    // A local selection boundary. Unspecified children inherit from their owner.
    struct bool_option selection;
    // Low two bits select auto, none, pan-x or pan-y. Bits 2 and 3 request incremental pan
    // deltas and the matching release velocity.
    uint32_t touch;
    // Bits 0..3 select scale, opacity, translate and height respectively. Bit 5 binds
    // translation to a scale pivot instead of a separate transition.
    uint32_t transitions;
    struct transition_timing_x4 timing;
    // Bit 4 governs the box independently of CSS property transitions.
    struct transition_timing layout;
    // Bit 6 animates the native layer that paints the background.
    struct transition_timing background;
    // Bit 7 animates the layer’s planar rotation.
    struct transition_timing rotate;
    // A handle carries the distance to its ancestor, never a global id.
    uint32_t depth;
    bool photo;
    bool target;
};

struct rotation_checks {
    bool (*node)(const struct plan *, const struct nodes_row *, enum admission_host, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *), bool);
    struct u32_u32_pair_option (*photo)(const struct plan *, uint32_t);
};

enum angles : uint8_t {
    ANGLES_STILL,
    ANGLES_MOVING,
    ANGLES_DEGREES,
};

enum dataset_key : uint8_t {
    DATASET_KEY_ABSENT,
    DATASET_KEY_OPTIONAL,
    DATASET_KEY_PRESENT,
};

// A change is valid only for the exact program from which it was prepared.
struct literals_edit {
    struct plan *before;
    struct plan *after;
    struct u32_set sites;
};

// The admission and mount operations are selected together for regional descriptions.
struct description_margins {
    bool (*accepts)(const struct plan *, const struct nodes_row *, struct slice);
    bool (*mount)(const struct plan *, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error);
};

// The renderer shares these operations so each region needs only one pointer to them.
struct region_tree {
    void (*paragraphs)(const struct plan *, struct vm_admission *, void (*)(void *context, struct admission_site, struct slice), void *);
    bool (*attach)(struct core_turn *, struct slot_id, struct core_fault *error);
    bool (*reconcile)(struct core_turn *, struct slot_id, struct core_tree_node_plan_value_list, const struct instances_instances_plan_value *, struct instances_instances_plan_value *, const struct siblings_plan_value *, bool (*)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *, struct value_style_value_option (*)(struct style_prop_id, const struct plan_value *, const struct named_named *), struct core_fault *error);
};

enum remote_kind_kind : uint8_t {
    REMOTE_KIND_SCREEN,
    REMOTE_KIND_WIDGET,
    REMOTE_KIND_REPEATED_WIDGET,
};
struct remote_kind {
    enum remote_kind_kind kind;
    union {
        struct {
            struct slice resource;
            struct slice source;
            struct slice url;
        } screen;
        struct {
            struct slice rows;
            struct slice key;
        } repeated_widget;
    };
};

struct remote_declaration {
    struct slice anchor;
    struct remote_kind kind;
};

enum remote_binding_kind : uint8_t {
    REMOTE_BINDING_SCREEN,
    REMOTE_BINDING_WIDGET,
    REMOTE_BINDING_REPEATED_WIDGET,
};
struct remote_binding {
    enum remote_binding_kind kind;
    union {
        struct {
            uint32_t resource;
            uint32_t source;
        } screen;
        struct {
            uint32_t rows;
            uint32_t repetition;
        } repeated_widget;
    };
};

struct remote_site {
    uint32_t node;
    struct remote_binding binding;
};

enum remote_content_kind : uint8_t {
    REMOTE_CONTENT_SCREEN,
    REMOTE_CONTENT_WIDGET,
};
struct remote_content {
    enum remote_content_kind kind;
    union {
        struct {
            struct slice_option handle;
        } screen;
        struct {
            struct slice_option row;
        } widget;
    };
};

struct sources {
    struct slice_slice_map value;
};

enum shadow_colour_kind : uint8_t {
    SHADOW_COLOUR_CURRENT,
    SHADOW_COLOUR_FIXED,
    SHADOW_COLOUR_PAIR,
};
struct shadow_colour {
    enum shadow_colour_kind kind;
    union {
        uint32_t fixed;
        struct u32_x2 pair;
    };
};

struct core_plan_shadows_shadow_layer {
    // Binary32 points, in x, y, blur, spread order.
    struct u32_x4 geometry;
    struct shadow_colour colour;
    bool inset;
    bool drop;
};

struct filter_checks {
    struct bool_option (*inputs)(const struct plan *, struct bindings_row);
    // Whether the host can blur what this leaf draws.
    bool (*surface)(const struct plan *, struct component_cache *, struct nodes_row, struct bool_option (*)(void *context, uint32_t, struct bindings_row), void *);
};

struct sites_site {
    uint32_t declaration;
    uint8_t node_type;
    // The literal control type, as the plan's string.
    struct str_id_option control;
    bool root;
    bool clips;
    bool hidden;
    struct u32_x2_option placeholder_colour;
    bool press;
#if EXACT_NATIVE
    bool content_sizing;
    bool selection_change;
    bool composition_start;
    bool composition_end;
    bool paste;
#endif
};

enum alias : uint8_t {
    ALIAS_SLOT,
    ALIAS_PROJECTION,
};

struct alias_option {
    bool some;
    enum alias value;
};

struct derived {
    uint32_t slot;
    struct alias_option alias;
};

struct style_target {
    struct slot_id first;
    struct properties_field second;
    struct bound_style *third;
    uint32_t fourth;
    uint32_t fifth;
};

enum destination_kind : uint8_t {
    DESTINATION_RESOURCE,
    DESTINATION_PROPERTY,
    DESTINATION_STYLE,
    DESTINATION_DERIVE,
};
struct destination {
    enum destination_kind kind;
    union {
        size_t resource;
        struct {
            struct slot_id first;
            struct properties_field second;
            uint32_t third;
        } property;
        struct style_target *style;
        struct {
            uint32_t first;
            uint32_t second;
            uint32_t third;
        } derive;
    };
};

struct kept_links_any_pair {
    struct kept_links first;
    struct any second;
};

struct kept_links_any_pair_option {
    bool some;
    struct kept_links_any_pair value;
};

struct mounted_region {
    bool (*render)(struct any, const struct plan *, struct core_eval_scope *, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct sole *, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
    const struct region_tree *tree;
    const struct description_margins *descriptions;
    struct kept_links_option kept_links;
#if !EXACT_CORE_PRODUCT
    bool hostless_lists;
#endif
    bool uikit;
    struct instances_instances_plan_value live;
    struct region_position position;
    struct bool_option row_names;
    struct any program;
    struct siblings_subscriptions_plan_value reads;
    // The kept occurrences, behind the link that keeps them: the region's, when it is the
    // root's only content, or those of the root's lists.
    struct kept_links_any_pair_option rows;
    bool positions;
};

enum region_change_kind : uint8_t {
    REGION_CHANGE_UNREAD,
    REGION_CHANGE_WHOLE,
    REGION_CHANGE_ROWS,
    REGION_CHANGE_WITH_WINDOWS,
};
// A turn's change to the mounted region, installed when the turn commits.
struct region_change {
    enum region_change_kind kind;
    union {
        struct slice_u32_plan_value_map_map unread;
        struct {
            struct siblings_subscriptions_plan_value reads;
            struct instances_instances_plan_value live;
            struct refreshed_plan_value_list refreshed;
            struct kept_links_any_pair_option rows;
        } whole;
        struct any rows;
        struct any with_windows;
    };
};

struct size_data_baked_map {
    struct size_data_baked_map_entry *at;
    uint32_t count, room;
};

struct mounted_region_option {
    bool some;
    struct mounted_region value;
};

struct core_route_routes_mut_route_links_pair {
    struct core_route_routes *first;
    struct route_links second;
};

struct core_route_routes_mut_route_links_pair_option {
    bool some;
    struct core_route_routes_mut_route_links_pair value;
};

struct u64_u64_pair_results_receiver_map {
    struct u64_u64_pair_results_receiver_map_entry *at;
    uint32_t count, room;
};

// The theme readers a product links, and its plan's rows in name order when the theme is long
// enough to search. The plan itself keeps the declared order, which generated types and pages
// follow.
struct session_theme {
    struct plan_value_option (*resolve)(const struct plan *, struct u32_list, struct properties_field, const struct plan_value *);
    struct u32_list order;
    struct u32_option accent;
};

struct session_theme_option {
    bool some;
    struct session_theme value;
};

struct bindings_binding_unit_destination_list {
    struct bindings_binding_unit_destination *at;
    uint32_t count, room;
};

struct bindings_bindings_plan_value_unit_destination {
    struct bindings_source_plan_value_list slots;
    struct bindings_binding_unit_destination_list bindings;
    struct bindings_readers_list readers;
};

struct derived_option_list {
    struct derived_option *at;
    uint32_t count, room;
};

struct route_guard_spec_list {
    struct route_guard_spec *at;
    uint32_t count, room;
};

// What the guards know at the end of a turn.
struct guards_settled {
    struct size_set resources;
    // The tabs that are known to hold nothing of anyone. After a launch or a reset all of
    // them are new, which is `None`.
    struct slice_set_option clean;
};

struct modals {
    struct lists *value;
};

struct reveal_list {
    struct reveal *at;
    uint32_t count, room;
};

struct reveals_waiting {
    uint32_t last;
    struct reveal_list reveals;
};

struct open_swipe_list {
    struct open_swipe *at;
    uint32_t count, room;
};

struct timer_slot_list {
    struct timer_slot *at;
    uint32_t count, room;
};

struct size_slice_pair_timers_instance_map {
    struct size_slice_pair_timers_instance_map_entry *at;
    uint32_t count, room;
};

struct slot_id_saved_pane_map {
    struct slot_id_saved_pane_map_entry *at;
    uint32_t count, room;
};

struct pane_style_state {
    struct slot_id_saved_pane_map saved;
    // Present only when the plan has pages that request their presentation or their column.
    struct requests *requests;
    struct u32_i32_i32_pair_map modal_bounds;
    // Whether the router holds more than one visit, so that a page can cover another.
    bool deep;
    // The width for which that was judged: a page can be a sheet in a narrow window only.
    enum width_class width;
    // The pages that then stand in the flow. When one unmounts, the page below it is on top.
    struct slot_id_list tops;
};

// Whether an action can read from the last layout at all, and whether it can read the language
// around an element or the numbers of a scroller.
struct layout_reads {
    bool any;
    bool langs;
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    bool scrollers;
#endif
};

struct state_state {
    // The text colours that follow a dial of the design.
    struct inks *dials;
#if CORE_PLAN_LOCALIZED
    struct device *locale;
#endif
    struct geometry_samples *geometry;
    struct book *data;
    struct size_data_baked_map baked;
    bool order_members;
    struct core_eval_scope *(*visit_inputs)(const struct plan *, struct visit_inputs_row_list, struct core_eval_scope *, struct visits_edits_option, struct mounted_bodies *, bool (*)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error));
    bool schedule;
    size_t mutation_start;
    struct mounted_region_option region;
    struct core_route_routes_mut_route_links_pair_option routes;
    struct u64_u64_pair_results_receiver_map receivers;
    // The evaluator the product linked; boot refuses a stateful plan without one.
    bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error);
    struct session_theme_option theme;
    // The carried columns' link, in a product whose plan sets a carried property.
    const struct column_link *columns;
    double now_ms;
    double settled_ms;
    struct f64_option change_key;
    struct plan *plan;
    struct bindings_bindings_plan_value_unit_destination graph;
    struct derived_option_list derives;
    struct mounted_bodies bodies;
    struct size_core_eval_step_list_map patched_bodies;
    struct shareable shareable;
    struct route_guard_spec_list route_guards;
    struct guards_settled settled;
    // After a `reset` the guards ask again once no mutation runs. An earlier request could
    // reach the server before the one that signs out.
    bool guards_ask;
    struct modals modals;
    struct slice_plan_value_list_pair_list commands;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    struct reveals_waiting reveals;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
    struct open_swipe_list open_swipes;
#endif
    struct admission_host_option dialog_host;
    // Whether an id can name a search field, which `close` ends like a dialog.
    bool (*names_search)(const struct plan *, struct slice);
#if !EXACT_CORE_PRODUCT
    struct u32_u64_plan_value_list_pair_map *sent;
#endif
    bool last_turn_reset;
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
    bool stopped_key;
#endif
    struct timer_slot_list timers;
    // Each mounted framed instance's own timers (`component_def_timers`).
    struct size_slice_pair_timers_instance_map instance_timers;
    struct viewport_geometry_option split_geometry;
    struct pane_style_state split_saved_styles;
    struct live_times *live_times;
    // Kept answers retained across early post-boot turns so account-gated `keep` resources
    // (e.g. `when account.state == "signed-in"`) hydrate immediately when their gate first
    // opens (`LLP 1172.009` step 3). `None` when no kept image was supplied at boot (`P9`).
    struct kept_image *kept_seed;
    // The first ticket whose answer may be kept. Earlier requests were sent before a `reset`.
    uint64_t kept_from;
    struct action_hook *action_hook;
    struct root_settings *settings;
    struct u32_plan_value_pair_list pending_direct_slots;
    // Held only once an action can measure: a page that measures nothing keeps a word.
    struct geometry_geometry *action_geometry;
#if EXACT_SELECTION_EVENTS || !EXACT_CORE_PRODUCT
    uint64_t selection_revision;
#endif
    // What the plan's actions read from the last layout.
    struct layout_reads layout_reads;
    struct u32_option running_action;
    struct u32_u64_pair_list last_write_pcs;
};

// Only the stateful mount installs a state and its destructor. A static session carries no
// concrete state through its own destruction or through a reader.
struct mounted_state {
    struct any value;
};

struct state_session {
    struct core_session core;
    struct operands *styles;
    // Shared with whoever else holds it: the session borrows nothing from its caller.
    struct plan *plan;
    struct mounted_state state;
    struct mounted_sites mounted;
    struct slot_id_view_report_map *pending_views;
    struct slice_list journal;
    double now_ms;
};

struct timer_update_list {
    struct timer_update *at;
    uint32_t count, room;
};

struct size_slice_pair_timers_instance_map_option {
    bool some;
    struct size_slice_pair_timers_instance_map value;
};

struct prepared_effects {
    struct slice_plan_value_list_pair_list commands;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    // For each command that names an action for its result.
    struct slice_list_list around;
#endif
    struct timer_update_list timer_updates;
    struct size_slice_pair_timers_instance_map_option instance_timers;
    struct live_times *live_times;
};

struct region_change_option {
    bool some;
    struct region_change value;
};

struct state_prepared {
    struct bindings_candidate_plan_value candidate;
    struct region_change_option region_reads;
    struct scene_names_names names;
    size_t runs;
    struct slice_list lines;
    struct any work;
    struct prepared_effects *effects;
};

enum results_intent_kind : uint8_t {
    RESULTS_INTENT_PUSH,
    RESULTS_INTENT_BACK,
};
struct results_intent {
    enum results_intent_kind kind;
    union {
        uint32_t push;
        struct plan_value back;
    };
};

struct results_intent_option {
    bool some;
    struct results_intent value;
};

// The language an action chose. It takes effect with its turn. The tag is kept as written, so
// that a table added in a later release applies.
struct choice {
    struct str_id_option table;
    struct plan_value tag;
};

struct choice_option {
    bool some;
    struct choice value;
};

struct action_intents {
    struct results_intent_option result;
#if CORE_PLAN_LIST_SELECTION
    struct size_core_data_question_map boot_questions;
    // The first order of the keys that a visit or another component instance owns.
    struct slice_u32_plan_value_map_map locals;
    struct instances_context_plan_value_list opened;
#endif
    struct choice_option locale_choice;
    struct u32_plan_value_pair_list writes;
    struct slice_list journal;
    struct size_demand_map demands;
    struct send_list sends;
    // The key of the send that the next instruction makes.
    struct plan_value_option send_key;
    struct slice_plan_value_list_pair_list commands;
#if CORE_PLAN_CLIPBOARD_ORDER
    // How many of `sends` a clipboard text already carries.
    size_t carried;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    struct slice_list_list around;
#endif
    struct size_option head;
    bool did_reset;
};

struct image {
    struct action_intents turn;
    struct instances_context_plan_value context;
    struct state_state *state;
    struct siblings_plan_value *siblings;
    uint32_t deriving;
    bool selecting;
    struct size_core_data_question_map_option questions;
    struct size_plan_value_map changes;
    struct size_set reads;
    struct plan_value_list params;
    struct plan_ref_writes_range_pair_option allowed;
    // Number of nested calls through component bindings.
    uint8_t call_depth;
    struct cache_shared shared;
};

// Refuse an invalid input before reserving a turn. Calls made within a turn use the same check.
struct actions_call {
    uint32_t name;
    struct plan_value_list span;
};

enum history_step_kind : uint8_t {
    HISTORY_STEP_MODAL,
    HISTORY_STEP_NAVIGATE,
    HISTORY_STEP_GUARD,
    HISTORY_STEP_ROUTE,
};
struct history_step {
    enum history_step_kind kind;
    union {
        bool *modal;
        struct plan_value navigate;
        struct slot_id guard;
        struct plan_value route;
    };
};

// Launch inputs that only development and test engines supply. One pointer holds them, so an
// engine without them grows by no more than that.
struct development_launch {
    // A reload supplies its visits before guards and initial tasks run.
    struct router_option router;
    // Keep the latest arguments and send count for authored test assertions.
    bool watch_sends;
};

// A plan these links admitted under this selection, with the constructs admission counted. It
// boots that plan alone, under those links: admission is a function of the plan, the links and
// the selection, so a product that admitted its plan when it was built boots without inspecting
// it again, and no count is paired with another plan. The plan is shared by reference count with
// each session it boots.
struct boot_admitted {
    struct plan *plan;
    struct core_plan_links links;
    struct slice_size_map used;
#if !EXACT_CORE_PRODUCT
    struct development_launch *development;
#endif
    struct root_settings *settings;
};

struct data_baked {
    size_t cell;
    struct plan_value_option decoded;
    bool kept;
};

// Writes and subscriptions for one settlement, held until the turn commits.
struct staging {
    const struct plan *plan;
    struct state_state *state;
    struct bindings_candidate_plan_value candidate;
    struct size_set affected;
    struct size_core_data_question_map questions;
#if CORE_PLAN_LIST_SELECTION
    // See `visits::Edits::opened`.
    struct instances_context_plan_value_list opened;
#endif
};

enum core_plan_data_sample_kind : uint8_t {
    CORE_PLAN_DATA_SAMPLE_VALUE,
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    CORE_PLAN_DATA_SAMPLE_CLEAR,
    CORE_PLAN_DATA_SAMPLE_LOST,
    CORE_PLAN_DATA_SAMPLE_END,
#endif
};
// What a turn commits to a subscription that it does not spend.
struct core_plan_data_sample {
    enum core_plan_data_sample_kind kind;
    union {
        struct plan_value value;
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
        struct {
            struct core_data_failure_option failure;
            bool current;
        } end;
#endif
    };
};

// The committed writes at the carrier boundary. A continuation is a second turn and can refuse
// after the mutation result has committed.
struct delivered {
    // Whether the answer itself committed, before any follow-up turns.
    bool answer_committed;
    struct u32_list writes;
    struct u32_option_action_fault_u32_event_error_trap_pair_option refused;
};

// What a decode left for the turn that delivers it, as its source holds it: the decoder's answer
// to the ask, which is the reply, its places, and the held list and resource.
struct delivered_landing {
    struct plan_value_list reply;
    struct plan_value_list held;
    double resource;
};

struct door {
    char unused;
};

struct native_band_list {
    struct native_band *at;
    uint32_t count, room;
};

struct native_band_list_option {
    bool some;
    struct native_band_list value;
};

struct reserved_region_list {
    struct reserved_region *at;
    uint32_t count, room;
};

struct reserved_region_list_option {
    bool some;
    struct reserved_region_list value;
};

struct keyboard {
    struct i32_x4 occupancy;
    bool docked;
    int32_t bottom;
    struct f64_x4_option guide;
    struct i32_x4_option followed;
    struct u8_x2_option tracking;
};

struct keyboard_option {
    bool some;
    struct keyboard value;
};

struct geometry_reading {
    struct native_band_list_option chain;
    struct reserved_region_list_option reserved;
    struct f32_x4_x2 *auxiliary;
    struct f64_x4_option frame;
    struct i32_x2_option owner_size;
    struct i32_x4_option safe;
    struct i32_x4_option safe_corners;
    struct i32_x4_x4_option regions;
    struct i32_x4_option minimum;
    struct keyboard_option keyboard;
    struct f32_x4_x3_option scroll;
    struct plan_value_list_option visible;
    struct i32_x4_option guide;
    uint8_t vertical_bar_edge;
    uint8_t sidebar_available;
    struct i32_x4_option bar;
    uint64_t generation;
};

struct geometry_insets {
    bool reserved;
    bool observations;
    bool regions;
};

struct geometry_projection {
    const struct plan *plan;
    bool checking;
};

struct view_measurement {
    struct slot_id slot;
    uint32_t generation;
    struct i32_x4_x4_option regions;
    struct i32_x4_option guide;
};

struct view_measurement_option {
    bool some;
    struct view_measurement value;
};

struct geometry_request_view_measurement {
    size_t first;
    uint8_t fields;
    struct view_measurement_option measured;
};

struct geometry_request_slot_id_u32_f32_x4_x3_triple {
    size_t first;
    uint8_t fields;
    struct slot_id_u32_f32_x4_x3_triple_option measured;
};

// A resource that reads the rows that show in one list.
struct watch {
    double threshold;
    // The offsets of the list between which the last answer stands.
    struct f64_f64_pair_option quiet;
};

struct watch_option {
    bool some;
    struct watch value;
};

struct geometry_entry {
    struct size_option view;
    struct slot_id_option target;
    struct size_option scroll;
    struct watch_option rows;
    uint8_t flags;
    struct geometry_reading reading;
    struct plan_value answer;
};

struct size_geometry_entry_pair_list {
    struct size_geometry_entry_pair *at;
    uint32_t count, room;
};

struct geometry_request_view_measurement_list {
    struct geometry_request_view_measurement *at;
    uint32_t count, room;
};

struct geometry_request_slot_id_u32_f32_x4_x3_triple_list {
    struct geometry_request_slot_id_u32_f32_x4_x3_triple *at;
    uint32_t count, room;
};

struct geometry_samples {
    struct plan_value_option (*project)(const struct plan *, const struct resources_row *, const struct geometry_reading *);
    bool safe;
    bool keyboard;
    bool chain;
    bool hierarchy;
    struct size_geometry_entry_pair_list entries;
    struct geometry_request_view_measurement_list views;
    struct geometry_request_slot_id_u32_f32_x4_x3_triple_list scrolls;
    struct slot_id_size_map view_targets;
    struct slot_id_size_map scroll_targets;
    uint64_t generation;
};

// Physical left-to-right window frame and the view's own unconsumed insets.
struct native_band {
    uint32_t relation;
    uint16_t kinds;
    // Zero when unmeasured, then unspecified, leading or trailing.
    uint8_t vertical_bar_edge;
    // Zero when unmeasured, one when unavailable, two when available.
    uint8_t sidebar_available;
    uint32_t available;
    struct f32_x4 frame;
    struct f32_x4 insets;
    // Only the allocation carries a keyboard. Zero is unreported, then resting, docked or
    // floating. The rectangle is in allocation points before clipping.
    uint8_t keyboard_kind;
    // UIKit tracks proximity and distance independently in physical edge order.
    uint8_t keyboard_tracking;
    uint8_t keyboard_near;
    uint8_t keyboard_away;
    struct f32_x4 keyboard_frame;
    // Unreported, clear, physical left or physical right on the allocation.
    uint32_t bar_side;
    float bar_width;
};

// An allocation's local reserved rectangle, including the supplied margins.
struct reserved_region {
    uint32_t id;
    uint8_t kind;
    uint8_t active;
    struct f32_x4 frame;
    struct f32_x4 margins;
};

struct native_report {
    struct native_band_list bands;
    struct reserved_region_list_option reserved;
    const struct f32_x4_x2 *auxiliary;
};

struct native_snapshot {
    struct native_band_list bands;
    struct reserved_region_list_option reserved;
    struct f32_x4_x2 *auxiliary;
};

// How a result reads the router's visits. Only the router link names these reads, so a plan
// without a router links none of them.
struct results_visits {
    struct u64_option (*top)(struct core_route_routes *, const struct plan_value *);
    const struct plan_value *(*entry)(struct core_route_routes *, const struct plan_value *);
    struct u64_u64_pair_set (*pairs)(struct core_route_routes *, const struct plan_value *);
};

struct guard_writes_option;
struct pane_style_state_option;
// The router link supplies these operations at boot and during settlement.
struct route_ops {
    bool (*mount)(bool (*)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error), const struct plan *, struct slice, struct core_route_routes_mut_plan_value_pair *out, struct slice *error);
#if !EXACT_CORE_PRODUCT
    struct plan_value (*reload_value)(struct core_route_routes *, const struct router *);
#endif
    bool (*lower)(const struct plan *, struct state_state *, bool (*)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct size_set *out, struct slice *error);
    struct guard_writes_option (*guards)(const struct plan *, struct state_state *, struct size_plan_value_map, struct guards_settled *, bool);
    bool (*reset)(struct core_route_routes *, const struct plan_value *, const struct plan_value *);
    bool (*windows)(struct core_route_routes *, struct slice_plan_value_list_pair_list *, struct action_fault_u32_event_error_trap *error);
    struct results_visits visits;
    bool (*columns)(const struct plan *, struct state_state *, const struct plan_value *, struct core_turn *, struct viewport_geometry, struct core_fault *error);
    bool (*stage_columns)(const struct plan *, struct state_state *, struct size_plan_value_map, bool, struct core_turn *, struct pane_style_state_option *, struct core_fault *error);
};

// Compiled route guard rule lowered into a session (`LLP 1212.001` D1/D2).
struct route_guard_spec {
    size_t route;
    struct core_eval_step_list steps;
    size_t redirect_to;
    struct size_list resources;
};

// 3-valued result of validating all retained tabs on a restored `exact_route::Router` (`LLP
// 1212.001` D2).
enum tab_guard_verdict : uint8_t {
    TAB_GUARD_VERDICT_ALLOW,
    TAB_GUARD_VERDICT_HOLD,
    TAB_GUARD_VERDICT_REDIRECT,
};

// Apply a redirect before the hold flag, both at boot and in a staged turn.
struct guard_writes {
    struct size_plan_value_pair_option_x2 slots;
    bool reset;
};

enum single_verdict_kind : uint8_t {
    SINGLE_VERDICT_ALLOW,
    SINGLE_VERDICT_HOLD,
    SINGLE_VERDICT_REDIRECT,
};
struct single_verdict {
    enum single_verdict_kind kind;
    union {
        size_t redirect;
    };
};

// The action, arguments and surroundings that a handler has now, for an event that can come after
// its element is gone. The surroundings keep the state of a component that left.
struct held_call {
    uint32_t first;
    struct plan_value_list second;
    struct instances_context_plan_value third;
};

// A row whose swipe actions are open, with the call that says they closed. The row can leave
// first.
struct open_swipe {
    struct slot_id row;
    uint32_t generation;
    struct held_call closed;
};

// A session's host preferences for declared root `state ... persist` values. Return `None` for
// absent or unreadable settings. Saves follow accepted turns.
struct root_settings {
    void *self;
    struct plan_value_option (*load)(void *, const struct plan *, uint32_t);
    void (*save)(void *, const struct plan *, uint32_t, const struct plan_value *);
};

// Hook registered by an origin collection engine to observe marked action write sites and receive
// per-commit conclusion notifications.
struct action_hook {
    void *self;
    // Byte offsets (ascending) of marked write sites in `action`, or `None` for plain eval.
    struct u32_list_option (*markers)(void *, uint32_t);
    // Evaluate a marked action with `exact_core_eval::run_marked`, pushing any staged
    // collection writes (`window`, `pending`, `result`) into `writes` and log lines into
    // `journal`.
    bool (*eval_marked)(void *, const struct plan *, uint32_t, struct core_eval_step_list, struct core_eval_scope *, struct plan_value_list, struct u32_plan_value_pair_list *, struct slice_list *, struct trap *error);
    // Invoked once per `settle` commit boundary (`refused == true` when rolled back).
    void (*commit_concluded)(void *, bool);
};

enum failure_target_kind : uint8_t {
    FAILURE_TARGET_HEAD,
    FAILURE_TARGET_TAIL,
    FAILURE_TARGET_MUTATION,
};
struct failure_target {
    enum failure_target_kind kind;
    union {
        size_t head;
        size_t tail;
        size_t mutation;
    };
};

// What the open actions can measure, by authored id.
struct geometry_geometry {
    // Border boxes from layout.
    struct slice_f64_x4_map frames;
    // Only boxes whose visible bounds differ from layout need an entry.
    struct slice_f64_x4_map transformed;
    // The nearest `lang` on or around each element with an `id`, in the order of the page.
    // The last element with an `id` answers for it, as in the maps.
    struct slice_slice_option_pair_list langs;
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    // `scrollLeft`, `scrollTop`, `scrollWidth`, `scrollHeight`, `clientWidth`,
    // `clientHeight`.
    struct slice_f64_x6_map scrollers;
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    // Node and generation of each text field.
    struct slice_u32_x2_map fields;
    struct f64_x4_option (*ranges)(void *context, struct u32_x2, struct u32_x2);
    void *ranges_context;
#endif
};

enum core_plan_list_child_kind : uint8_t {
    CORE_PLAN_LIST_CHILD_ROW,
    CORE_PLAN_LIST_CHILD_SPACE,
};
struct core_plan_list_child {
    enum core_plan_list_child_kind kind;
    union {
        size_t row;
        struct {
            size_t first;
            double second;
        } space;
    };
};

struct list_mounted {
    struct core_plan_list_child child;
    struct slot_id_option slot;
    struct row_facts *facts;
};

struct row_facts {
    struct size_set reads;
    struct size_row_style_shared_pair_option style;
    size_t bytes;
    struct tabs_facts *panels;
};

struct section_space_option {
    bool some;
    struct section_space value;
};

// The sections of one list, by key. A list whose rows are no sections keeps none.
struct sections {
    bool grouped;
    struct slice_section_shared_map *known;
};

// Measurements keep their body's readers after scrolling offscreen. Each row contributes only
// while its measurement is valid, in the current key order.
struct measured_reads {
    struct directory_directory_size_set_shared rows;
    struct directory_directory_size cells;
    // Since the list was installed: the cells whose count left or reached zero, or that every
    // cell may have, after an invalidation.
    struct size_list toggled;
    bool reset;
};

struct core_plan_placement_placement {
    struct planner planner;
    // Edits not yet in the scene. Keep the issued total unchanged until publication.
    double displacement;
    // All passes for one edit use the same keys and their original tops. The rows within a
    // viewport of the visible ones are marked false.
    struct slice_f64_bool_triple_list_option shown;
    // The section at the reader's line, if the list knows its rows. They stay in place.
    struct slice_option section;
    // Those rows moved inside the section, so its wrapper does not show the host how far.
    bool inside;
    // The first of those rows, for a reader at the start of a longer list whose `reachstart`
    // had asked for rows there.
    struct size_option paging;
    // How far another of those rows moved beyond the reader's own shift. The host can settle
    // there if the reader moved before delivery.
    double other;
    // The next publication moves or removes a row.
    bool moves;
    // The request the last projection carried.
    struct scroll_placement_request_option published;
    // A reveal ran since the planner's last turn.
    bool revealed;
    // A reveal ran since the last host report.
    bool directed;
    // An element reveal may leave a prepared window ahead of the clip.
    bool resume_at_clip;
    // AppKit can reuse mounted rows when it measures the next nearest reveal.
    bool nearest;
    // The row that a smooth reveal is on its way to. It stays mounted, so the host can follow
    // it when heights measured on the way move it.
    struct slice_option goal;
    // The host has reported a step towards that row.
    bool gliding;
#if EXACT_HOST_APPKIT
    struct f32_option top;
#endif
    // The offset an acknowledgement observed: its echo starts nothing.
    struct f64_option echo;
#if EXACT_ANDROID_CANVAS && EXACT_ANDROID_PLACEMENT
    struct u32_option_option requested_top;
#endif
};

enum jump_buffer_kind : uint8_t {
    JUMP_BUFFER_FIXED,
    JUMP_BUFFER_REVEAL,
    JUMP_BUFFER_SHIFT_AT_EDGES,
};
struct jump_buffer {
    enum jump_buffer_kind kind;
    union {
        struct {
            bool retain;
        } shift_at_edges;
    };
};

struct jump_buffer_option {
    bool some;
    struct jump_buffer value;
};

struct list_list {
    struct sole_site *site;
    struct lists_options options;
    struct section_space_option section_space;
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
    bool editing;
#endif
#if !EXACT_CORE_PRODUCT
    bool keep_initial_page;
#endif
    struct template_keyed_list *items;
    // Prepended rows in reverse logical order (`prefix.last()` is logical index 0).
    struct template_keyed_list *prefix;
    // Appended rows in forward logical order.
    struct template_keyed_list *suffix;
    // The rows whose keys a turn ran while the order stood, by index: a staged list reads
    // them over `items`, and installing folds them in, so a turn that changes one row's item
    // copies no other row.
    struct size_template_keyed_pair_list fresh;
    // Staged end pushes and pops, folded into `prefix` and `suffix` on commit.
    struct template_keyed_list staged_prefix;
    struct template_keyed_list staged_suffix;
    size_t staged_pop_front;
    size_t staged_pop_back;
    // Whether any kept row carries a numbered duplicate identity (`d<n>:...`).
    bool duplicates;
    struct size_index *index;
    struct sections sections;
    struct size_set *subject;
    struct u32_set *subject_props;
    bool subject_enclosing;
    bool row_enclosing;
    struct size_set *body_reads;
    struct measured_reads measured_reads;
    size_t bytes;
    struct zeroes *zeroes;
    struct list_mounted_list *mounted;
    // The port's height and width and the session's body at the last report: what the
    // measured heights were measured under.
    struct f64_f64_body_font_triple_option port;
    double offset;
    // Row offset at the last measurement while the reader moves within its buffer.
    struct f64_option quiet_origin;
    // Last accepted position in host coordinates, including leading padding. Preparing a new
    // anchor or padding must not move this reading.
    double observed_offset;
    // Cumulative displacement of the reading row across keyed edits and measurements. The
    // presenter may skip intermediate edits or place the same frame twice.
    double anchor_shift;
    struct core_plan_placement_placement placement;
    bool start_armed;
    bool edge_armed;
    // A mounted row was rendered again since its height was last measured: the extent the
    // list holds may be stale until a report measures it.
    bool remeasure;
    struct generations_mounts *mounts;
    // Pending native reorder drop for scroll-anchor preservation (`LLP 1215.004`).
    struct slice_set_option pending_reorder_drop;
    // An opening edge can cover consecutive clip movements before any velocity is known.
    struct u8_option opening_reserve;
    // Discontinuous jumps use a smaller buffer until movement resumes (LLP 1250.001 D4).
    struct jump_buffer_option jump_buffer;
    // Directional scroll lead multiplier (`[above_mult, below_mult]` in viewport units)
    // driven by recent scroll delta so steady high-speed flings (48k–96k pt/s) stay ahead of
    // the leading edge without enlarging trailing overscan (`LLP 1250.001`).
    struct f64_x2 lead_mult;
    struct bool_option nearby_images;
    // A clipped buffer or a jump may keep adjacent mounted rows.
    bool retain_rows;
    // A tall row kept past its window until a row enters.
    struct size_option passed;
};

// The keys of rows measured at zero height. A list and the copy a turn stages share them, as they
// share the size index, and each change is made in place: while a turn is armed it is journaled,
// and a refused turn undoes it, so a report's work is the window's and not the set's.
struct zeroes {
    struct slice_set keys;
    // Each change of an armed turn: the key, and whether it was held before.
    struct slice_bool_pair_list_option undo;
};

// The outer core turn can still refuse after the list has staged its patch.
struct index_turn {
    struct size_index *first;
    struct zeroes *second;
};

struct index_turn_option {
    bool some;
    struct index_turn value;
};

struct list_patch {
    struct index_turn_option index_turn;
    struct list_list list;
    // The window's instances after the turn, staged before the commit, so installing them is
    // a move. A window's instances are its mounted rows'.
    struct instances_instances_plan_value live;
};

// What a list knows of one section, which it keeps while the section is out of the scene.
struct section {
    // The section's own item when its rows were read.
    struct plan_value item;
    struct template_keyed_list *rows;
    struct section_extent_list *extents;
    double estimate;
    bool measured;
    // The space between two rows, where the Mac draws a separator. Layout adds it between a
    // spacer and a row too.
    double gap;
    // The parts of the section above its first row and below its last.
    double lead;
    double tail;
    // The declaration of the node that holds the rows.
    uint32_t card;
    // The rows in the scene, how many nodes each has, and the spacers above and below them.
    struct size_range built;
    struct size_list nodes;
    struct f64_x2 spacers;
};

struct section_option {
    bool some;
    struct section value;
};

struct rendered_child {
    struct core_tree_node_plan_value node;
    struct row_facts facts;
    struct section_option section;
};

enum list_mount_key_kind : uint8_t {
    LIST_MOUNT_KEY_ROW,
    LIST_MOUNT_KEY_SPACE,
};
struct list_mount_key {
    enum list_mount_key_kind kind;
    union {
        struct slice row;
        size_t space;
    };
};

struct core_plan_list_child_size_option_rendered_child_option_triple_list {
    struct core_plan_list_child_size_option_rendered_child_option_triple *at;
    uint32_t count, room;
};

struct realized {
    struct core_plan_list_child_size_option_rendered_child_option_triple_list children;
    struct instances_instances_plan_value live;
    size_t bytes;
};

struct prepared_list {
    struct list_list next;
    struct index_turn_option index_turn;
    struct u64_u64_pair work;
    bool enclosing_changed;
};

// The membership as a turn's keys read it, with the count of rows read, which a development build
// keeps.
struct list_standing {
    struct list_list *first;
    const struct size_index *second;
    uint64_t third;
};

struct window_feedback {
    double offset;
    double maximum;
    bool measured;
    struct event_kind_option edge;
};

// How the clip reaches the row that a list seeks.
enum seek : uint8_t {
    // The window moves on its own, without a host's scroll view.
    SEEK_PREPARED,
    SEEK_INSTANT,
    SEEK_SMOOTH,
};

// The registry's candidate shares the old roots and copies only edited paths.
struct forest_registry {
    struct directory_directory_forest_window_shared mounted;
    // Each mounted window's node path.
    struct ordered_ordered_slice_slot_id paths;
};

struct forest_registry_option {
    bool some;
    struct forest_registry value;
};

struct forest_subscriptions {
    struct size_directory_directory_unit_map value;
};

struct slot_id_list_patch_pair_list {
    struct slot_id_list_patch_pair *at;
    uint32_t count, room;
};

struct forest_budget {
    size_t outer;
    size_t windows;
};

struct forest_budget_option {
    bool some;
    struct forest_budget value;
};

struct tabs_fact_list {
    struct tabs_fact *at;
    uint32_t count, room;
};

// What the selection reads of one occurrence's rows: the nodes with a property it reads, in
// document order, the declarations of its rows at the region's parent, and the sites of its
// panels left waiting. A row it does not read, as a text or a list's row, changes none of it.
struct tabs_facts {
    struct tabs_fact_list nodes;
    struct u32_list tops;
    struct slice_list waiting;
};

struct tabs_facts_option {
    bool some;
    struct tabs_facts value;
};

struct forest_changes {
    struct forest_registry_option registry;
    struct forest_subscriptions reads;
    struct slot_id_list_patch_pair_list edited;
    struct slot_id_sole_site_pair_list sites;
    struct forest_budget_option budget;
    struct tabs_facts_option panels;
    struct size_set_option selection_cells;
};

enum feedback_change_kind : uint8_t {
    FEEDBACK_CHANGE_WINDOWS,
    FEEDBACK_CHANGE_WINDOW,
};
struct feedback_change {
    enum feedback_change_kind kind;
    union {
        struct {
            struct forest_changes first;
            struct region_change_option second;
        } windows;
        struct list_patch window;
    };
};

struct window_selection;
struct slice_tabs_facts_ref_list_map;
struct window_link {
    bool (*value)(struct window_selection, struct core_eval_scope *, struct slice_tabs_facts_ref_list_map, struct slice_list_size_set_pair *out, struct trap *error);
};

struct window_link_option {
    bool some;
    struct window_link value;
};

struct windows {
    struct u32_set regions;
    struct forest_registry registry;
    struct directory_directory_unit_list readers;
    struct forest_budget budget;
    struct tabs_facts_option panels;
    struct window_link_option select;
    // The cells the last selection over the windows read.
    struct size_set selection_cells;
};

struct forest_payload {
    struct any program;
    struct windows windows;
};

struct rows_program;
// The region's lowered program and the entries that render it one occurrence at a time.
struct rows_program {
    struct kept_links links;
    struct any program;
    struct mounted_bodies *bodies;
    // Staged member deliveries for direct, index-keyed subjects.
    struct book_mut_size_core_data_question_map_pair_option member_questions;
    bool (*page_append)(const struct rows_program *, const struct plan *, uint32_t, struct core_eval_scope *, struct template_kept *, struct occurrences_option *out, struct trap *error);
    // Some body of the plan reads an occurrence's index.
    bool positions;
    // The publisher of a row's field.
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error);
    void *publish_context;
    struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *, const struct named_named *);
    struct window_hook *hook;
    struct enclosing_list enclosing;
};

struct slice_forest_pending_map {
    struct slice_forest_pending_map_entry *at;
    uint32_t count, room;
};

struct slot_id_forest_pending_map {
    struct slot_id_forest_pending_map_entry *at;
    uint32_t count, room;
};

struct forest_landing {
    struct slice_forest_pending_map found;
    struct slot_id_slice_map placed;
    struct slot_id_set retained;
    struct slot_id_list replaced;
    struct slot_id_forest_pending_map scheduled;
    struct forest_budget budget;
    struct slot_id_set released;
    struct slot_id_set retiring;
    bool whole;
    struct tabs_facts_option panels;
};

struct slice_forest_pending_map_option {
    bool some;
    struct slice_forest_pending_map value;
};

struct forest_sites {
    const struct windows *windows;
    struct rows_program program;
    struct size_set changed;
    struct slice_u32_plan_value_map_map writes;
    struct any kept;
    struct forest_landing landing;
    struct slot_id_set wanted;
    struct u32_list_slot_id_pair_list_option earlier;
    struct slice_forest_pending_map_option preserved;
#if CORE_PLAN_LIST_SELECTION
    struct sole_site_list_option selection_sites;
#endif
};

struct forest_window {
    struct list_list list;
    struct instances_instances_plan_value live;
};

enum forest_pending_kind : uint8_t {
    FOREST_PENDING_NEW,
    FOREST_PENDING_EDIT,
    FOREST_PENDING_KEPT,
};
struct forest_pending {
    enum forest_pending_kind kind;
    union {
        struct {
            struct forest_window first;
            struct core_tree_node_plan_value_list second;
        } new;
        struct {
            struct prepared_list first;
            struct realized second;
        } edit;
        struct {
            size_t first;
            struct sole_site_option second;
        } kept;
    };
};

struct ready {
    struct forest_budget budget;
    struct slot_id_forest_pending_map pending;
    struct slot_id_set retired;
    struct slice_u32_plan_value_map_map openings;
    // The cells the selection read, where it ran.
    struct size_set_option selection_cells;
};

struct generations_mounts {
    struct u32_list retired;
    struct slot_id_u32_map live;
};

struct generations_walk {
    struct slot_id_list pending;
};

enum enclosing_change : uint8_t {
    ENCLOSING_CHANGE_SAME,
    ENCLOSING_CHANGE_CONTEXT,
    ENCLOSING_CHANGE_ROWS,
    ENCLOSING_CHANGE_MEMBERSHIP,
};

// Where an edit leaves the window.
struct placement_restored {
    double offset;
    // How far the reading row moved. Zero for a reader who follows the end.
    double shift;
    // How far the rows on screen moved, also at a followed end.
    double displacement;
};

// A stretch of the list, measured from a section's top. A section that ends above the reader is
// measured from its bottom, because the reader reaches it there.
struct section_band {
    double from;
    double to;
    bool bottom;
};

// The section that a window row's render meets.
struct section_slice {
    const struct rows_program *program;
    const struct instances_instances_plan_value *previous;
    const struct plan_value *item;
    const struct section *known;
    double estimate;
    struct section_band band;
    // A reveal looks for a key and builds no row.
    bool keys_only;
    struct section_option built;
};

struct section_slice_option {
    bool some;
    struct section_slice value;
};

struct window_reads {
    bool *row_enclosing;
    struct tabs_facts *facts;
    size_t left;
    uint32_t region;
    struct row_style_option style;
    struct section_slice_option section;
};

// How far a row's top is from the next row's top.
struct section_extent {
    // Nothing before the row's first measurement.
    struct f64_option size;
    // Whether the size is from the row as it is now, and no more than an estimate otherwise.
    bool fresh;
    // Whether the reader has seen the row at this size. A row that comes into the scene with
    // an estimate has to be measured first.
    bool seen;
};

struct section_standing {
    struct template_keyed_list value;
};

struct selection_binding {
    uint32_t action;
    uint32_t keys;
    uint32_t anchor;
    // The state holds one optional key, and `none` is no choice yet.
    bool single;
};

struct list_selection {
    struct list_list *list;
    struct selection_binding binding;
    struct plan_value value;
    // The row where a range starts. The row that the arrow keys go on from follows it after a
    // NUL when it is another one.
    struct plan_value anchor;
    size_t maximum;
};

struct row_selection {
    struct list_selection list;
    size_t row;
};

enum selection_step_kind : uint8_t {
    SELECTION_STEP_ONLY,
    SELECTION_STEP_TOGGLE,
    SELECTION_STEP_RANGE,
    SELECTION_STEP_KEY,
};
// What a click or a key does to the selected rows.
struct selection_step {
    enum selection_step_kind kind;
    union {
        size_t only;
        size_t toggle;
        size_t range;
        uint8_t key;
    };
};

// The rows that show, and the offsets of the list between which the same rows show. There is no
// interval when an offset near the current one already changes them.
struct visible_shown {
    struct plan_value_list keys;
    struct f64_f64_pair_option quiet;
};

struct device {
    struct str_id system;
    struct slice regional;
    // The table of the language that the person chose.
    struct str_id_option chosen;
};

struct closed_dialog_list {
    struct closed_dialog *at;
    uint32_t count, room;
};

struct lists {
    // In the order of opening.
    struct slice_list open;
#if !EXACT_CORE_PRODUCT
    // Each close that an action made, until the engine takes it.
    struct closed_dialog_list closed;
#endif
};

// An open dialog that an action closed with `close(id)`.
struct closed_dialog {
    struct slice id;
    // Whether the dialog was opened again since.
    bool reopened;
};

struct results_receiver {
    struct slice address;
    uint32_t action;
};

struct reveal {
    uint32_t ticket;
    struct slice command;
    struct plan_value_list held;
    struct slice_list around;
    struct slot_id_slice_pair_option row;
};

enum root_font_size_kind : uint8_t {
    ROOT_FONT_SIZE_HOST,
    ROOT_FONT_SIZE_FIXED,
    ROOT_FONT_SIZE_SHARE,
};
struct root_font_size {
    enum root_font_size_kind kind;
    union {
        struct body_font fixed;
        double share;
    };
};

struct root_font {
    struct body_font host;
    struct root_font_size size;
    struct slot_id_list roots;
    bool forward;
};

struct rows_kept_list {
    struct rows_kept *at;
    uint32_t count, room;
};

struct readers_readers {
    struct ordered_ordered_size_ordered_ordered_slice_unit value;
};

// The kept occurrences of a keyed region.
struct core_plan_rows_rows {
#if EXACT_POSITIONS
    struct column *column;
#endif
    struct leaves_projection *projection;
    uint32_t region;
    // The children of the same node that stand before the rows. Only a render of the
    // enclosing occurrence changes their number.
    uint32_t before;
    uint16_t depth;
    // The region's site, which prefixes its frame addresses, and its enclosing context.
    struct slice path;
    struct instances_context_plan_value context;
    // The nodes every occurrence places at the parent; `None` when they differ.
    struct size_option width;
    // The occurrences in order, and each identity's position among them.
    struct rows_kept_list kept;
    struct ordered_ordered_slice_size at;
    struct readers_readers readers;
    // The occurrences whose nested regions read each cell.
    struct readers_readers inner;
    struct size_set subject;
    size_t bytes;
    // Some body of the plan reads an occurrence's index.
    bool positions;
    // Whether any kept occurrence carries a numbered duplicate identity (`d<n>:...`).
    bool duplicates;
    // The most bytes the region may charge; a unit test lowers it.
    size_t limit;
};

// A keyed region kept inside an occurrence: the path of the node its rows stand in, the frames
// that enclose it from the outermost, its rows and the node's slot once placed.
struct nested {
    struct slice node;
    struct enclosing_list frames;
    struct core_plan_rows_rows rows;
    struct slot_id_option parent;
};

struct nested_list {
    struct nested *at;
    uint32_t count, room;
};

// What an occurrence rendered from, and where its rows are.
struct rows_kept {
    struct slice identity;
    struct plan_value key;
    struct plan_value item;
    struct size_set *reads;
    bool first_else;
    size_t key_bytes;
    // The key read nothing but the item and its index.
    bool own;
    size_t bytes;
    struct slot_id_list slots;
    struct nested_list nested;
};

// Compact structural order change carried in `Patch`: surviving runs `(old, new, len)`, the final
// length, and the newly inserted occurrences by `(new_index, identity)`.
struct run_patch {
    struct size_size_size_triple_list runs;
    size_t len;
    struct size_slice_pair_list inserted;
};

struct run_patch_option {
    bool some;
    struct run_patch value;
};

struct slice_rows_kept_option_pair_list {
    struct slice_rows_kept_option_pair *at;
    uint32_t count, room;
};

struct slice_size_rows_patch_triple_list {
    struct slice_size_rows_patch_triple *at;
    uint32_t count, room;
};

struct readers_readers_option {
    bool some;
    struct readers_readers value;
};

struct rows_kept_list_option {
    bool some;
    struct rows_kept_list value;
};

struct install_source_list {
    struct install_source *at;
    uint32_t count, room;
};

struct rows_kept_option_list {
    struct rows_kept_option *at;
    uint32_t count, room;
};

enum moves_kind : uint8_t {
    MOVES_PREFIX,
    MOVES_MOVED,
};
struct moves {
    enum moves_kind kind;
    union {
        // Keep the first rows in order and append any new entries in their final order.
        struct {
            size_t len;
            struct size_list entries;
            struct rows_kept_list_option buffer;
        } prefix;
        // Each position filled from where its occurrence stands or from the patch's
        // entry.
        struct {
            struct install_source_list sources;
            struct rows_kept_option_list before;
            struct rows_kept_list after;
        } moved;
    };
};

// The order a turn leaves, with the positions it leaves.
struct install_order {
    struct ordered_ordered_slice_size at;
    bool duplicates;
    struct moves moves;
};

struct install_order_option {
    bool some;
    struct install_order value;
};

// What a patch leaves, built before the commit.
struct install_staged {
    struct u32_i16_i16_triple_list_option offsets;
    struct size_size_pair_list row_bytes;
    struct readers_readers_option readers;
    struct readers_readers_option inner;
    struct install_order_option order;
    // The whole region's instances; a nested patch's are staged with its region's.
    struct instances_instances_plan_value_option live;
};

// A turn's change to the kept rows, installed when the turn commits.
struct rows_patch {
    struct slice_list_option order;
    struct run_patch_option runs;
    // Each changed occurrence record or removal, by identity.
    struct slice_rows_kept_option_pair_list kept;
    struct size_set_option subject;
    size_t bytes;
    struct slice_list replaced;
    struct slot_id_list dropped;
    struct instances_instances_plan_value live;
    // A nested region's patch, by its occurrence's identity and its place among them.
    struct slice_size_rows_patch_triple_list nested;
    // What the patch leaves, staged before the commit (see `install`).
    struct install_staged staged;
    // Every previously kept occurrence was removed (zero survivors).
    bool all_replaced;
};

enum rows_failure_kind : uint8_t {
    ROWS_FAILURE_TRAP,
    ROWS_FAILURE_FAULT,
};
struct rows_failure {
    enum rows_failure_kind kind;
    union {
        struct trap trap;
        struct core_fault fault;
    };
};

// Only the window registry schedules and places ports across renders.
struct core_plan_rows_placement {
    void *self;
    // A window has its own renderer. Ordinary rows stay with a parent that supplies a panel
    // gate or a component scope.
    bool (*keeps)(void *, const struct plan *, uint32_t, bool);
    // Whether the rows of a region it keeps can stand beside other children of their node.
    bool (*beside)(void *, uint32_t);
    // How many rows the least of the root's own lists has whose rows it keeps, where it keeps
    // those. Each is a site among the root's siblings.
    struct size_option (*roots)(void *);
    bool (*tracks_owned)(void *);
    // A window can check bindings that read cells in the row frame before rendering its
    // children.
    struct row_style_option *(*row_style)(void *, uint32_t);
    // A window row can read an enclosing item directly through the fill's caller.
    void (*entered_fill)(void *);
    bool (*keeps_window)(void *, uint32_t);
    void (*begin)(void *);
    // Charge the enclosing traversal before it evaluates the next site.
    bool (*charge_outer)(void *, const struct plan *, size_t, struct trap *error);
    void (*release_outer)(void *, size_t);
    size_t (*outer_bytes)(void *);
    bool (*retain)(void *, struct slice, size_t);
    void (*panel_facts)(void *, struct any);
    bool (*collects_panel_facts)(void *);
    // The panel facts of the rows of the window at the node `node`, as this render leaves
    // them; none where the hook keeps no windows.
    struct any_list_option (*window_facts)(void *, struct slice);
    bool (*selects_panels)(void *);
    bool (*render)(void *, struct forest *, struct sole_site, const struct plan *, struct core_eval_scope *, struct slice_u32_plan_value_map_map, struct instances_instances_plan_value *, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
    bool (*placed)(void *, struct slice, struct slot_id);
    void (*replaced)(void *, struct slot_id_list);
    void (*retiring)(void *, struct slot_id_list);
    // The nodes of occurrences about to render again: their kept regions' charges are spent
    // before any of them renders.
    void (*released)(void *, struct slot_id_list);
    // Whether kept regions wait to be visited in document order.
    bool (*schedules)(void *);
    // Prepare the windows that come before `node`, or before its child at `child`.
    bool (*before_kept)(void *, const struct plan *, struct slot_id, struct u32_option, struct core_eval_scope *, const struct core_turn *, struct trap *error);
};

// Shared by the keyed renderer and its descendant renders within one turn.
struct window_hook {
    void *self;
    struct core_plan_rows_placement *(*borrow)(void *);
};

// The kept-rows entries, reached only through a product's region link, so that a product without
// a keyed region links none of this module's code.
struct fns {
    // Whether other content stands around the rows. The region then renders through its
    // root's sites, whose reads its subscriptions hold.
    bool around;
    bool (*whole)(const struct rows_program *, const struct plan *, uint32_t, struct core_eval_scope *, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct instances_instances_plan_value *, struct core_tree_node_plan_value_list_any_pair *out, struct trap *error);
    void (*placed)(struct any, const struct core_turn *, struct slot_id);
    bool (*turn)(struct any, const struct rows_program *, const struct plan *, struct core_turn *, struct slot_id, struct core_eval_scope *, struct size_set, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct any *out, struct rows_failure *error);
    void (*install)(struct any, struct any, struct instances_instances_plan_value *, struct siblings_subscriptions_plan_value *);
    // The instances a patch leaves, when they differ from those that stand.
    const struct instances_instances_plan_value *(*staged)(struct any);
    bool (*reads_any)(struct any, struct size_set);
};

// Keeps the keyed regions that an occurrence's render meets among its nodes' children.
struct rows_nest {
    const struct rows_program *program;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    struct nested_list found;
    // In a render of the root, its lists that are not kept (see `beside`).
    struct u32_set *split;
};

// The kept occurrences as a turn's keys read them, with the count of those read, which a
// development build keeps.
struct recurring {
    const struct core_plan_rows_rows *first;
    uint64_t second;
};

struct beside_list_list {
    struct beside_list *at;
    uint32_t count, room;
};

// The root's kept lists, in document order.
struct root {
    struct beside_list_list lists;
    // The bytes that the root's sites charge, the lists among them.
    size_t bytes;
    // The lists that are not kept, since their rows differ in shape: each row is a site.
    struct u32_set split;
};

struct beside_list {
    struct nested at;
    // The rows and bytes that the root's sites count for the list.
    struct size_size_pair counted;
};

struct beside_standing_list {
    struct beside_standing *at;
    uint32_t count, room;
};

struct siblings_subscriptions_plan_value_beside_list_list_pair {
    struct siblings_subscriptions_plan_value first;
    struct beside_list_list second;
};

struct siblings_subscriptions_plan_value_beside_list_list_pair_option {
    bool some;
    struct siblings_subscriptions_plan_value_beside_list_list_pair value;
};

// A turn's change to the root.
struct beside_change {
    // Each list that stands.
    struct beside_standing_list lists;
    // The content's sites and the lists rendered with it, where the content rendered.
    struct siblings_subscriptions_plan_value_beside_list_list_pair_option around;
    struct instances_instances_plan_value_option live;
    size_t bytes;
    struct u32_set split;
    struct refreshed_plan_value_list refreshed;
};

struct rows_patch_option {
    bool some;
    struct rows_patch value;
};

struct beside_standing {
    size_t list;
    uint32_t before;
    struct size_size_pair counted;
    struct rows_patch_option patch;
};

enum install_source_kind : uint8_t {
    INSTALL_SOURCE_KEPT,
    INSTALL_SOURCE_PATCH,
};
struct install_source {
    enum install_source_kind kind;
    union {
        size_t kept;
        size_t patch;
    };
};

struct leaves_refresh {
    struct size_properties_field_pair_list bindings;
    struct f64_list values;
    struct size_size_set_pair_list changed_reads;
};

enum leaves_update_kind : uint8_t {
    LEAVES_UPDATE_OFFSETS,
    LEAVES_UPDATE_FIELDS,
};
struct leaves_update {
    enum leaves_update_kind kind;
    union {
        struct u32_i16_i16_triple_list offsets;
        struct leaves_refresh fields;
    };
};

struct staged_host_row {
    size_t index;
    size_t plan_index;
    size_t bytes;
    bool fields_changed;
};

struct staged_host_row_list {
    struct staged_host_row *at;
    uint32_t count, room;
};

struct host_refresh {
    struct u32_leaf_binding_plan_pair_list plans;
    struct staged_host_row_list rows;
    struct plan_value_list values;
    struct size_size_set_pair_list changed_reads;
    size_t total_bytes;
};

// A clipped, passive layer can leave the solver's rectangles at their original positions. All
// movement is relative to those same rectangles.
struct leaves_projection {
    struct u32_i16_i16_triple_list bases;
    struct u32_number_evaluator_pair_list numbers;
    struct u32_i16_i16_triple_list offsets;
    uint64_t revision;
};

struct column {
    struct leaf_binding_plan plan;
    struct positions base;
    struct size_list charges;
};

// Apply all changes to one cell before putting its reader tree back.
struct readers_edits {
    struct size_slice_bool_pair_list_map value;
};

struct pane_bounds {
    int32_t left;
    int32_t width;
    struct i32_option height;
    // A sheet whose window ends at the bars.
    bool clear;
};

struct pane_bounds_option {
    bool some;
    struct pane_bounds value;
};

struct native_snapshot_option {
    bool some;
    struct native_snapshot value;
};

struct owner_policy {
    bool dialog;
    bool resize_content;
    struct bool_option scroll_bar;
    uint8_t ignored;
    bool boxed;
};

struct saved_pane {
    struct style_operand_option_x9 props;
    bool covered;
    struct pane_bounds_option bounds;
    struct i32_option compact_width;
    struct owner_block_option owner;
    struct native_snapshot_option chain;
    struct i32_x4 clearance;
    bool intrinsic_height;
    struct owner_policy policy;
};

// The presentation and the column width that each mounted page requests, by its visit.
struct requests {
    struct u64_pane_request_map by_visit;
    // Whether `by_visit` has changed since the host's entries were projected from it.
    bool changed;
};

struct owner_frame {
    struct owner_block_option owner;
    struct i64_x4 rect;
    bool consumed;
    struct i32_x4_option safe;
};

// Carried state snapshot extracted from a live terminal `Session` before staging a reload.
struct terminal_carry {
    struct plan *old_plan;
    // Mutated root `state` slots: `(name, old_ty, live_value)`.
    struct slice_u32_plan_value_triple_list root_slots;
    // Ordered open modal dialog IDs.
    struct slice_list open_modals;
    // Settled non-family, non-sampled resource snapshots: `(source, args, old_ty, value)`.
    struct slice_plan_value_list_u32_plan_value_tuple_list settled_resources;
    // Current synchronous `exactSurface("terminal")` sample.
    struct core_data_terminal_surface_sample surface;
};

// Structured outcome of carrying state across a Contract `Plan` reload.
struct carry_report {
    struct slice_list carried_slots;
    struct slice_list reset_slots;
    size_t carried_resources;
    bool route_reset;
};

// Internal mutable accumulator threaded into `mount::stateful_inner<_, _, true>`.
struct carry_seed {
    const struct terminal_carry *carry;
    struct plan_value_option_list boot_inits;
    struct carry_report report;
};

struct timer_slot {
    // The interval that a computed delay had when the timer armed.
    double computed_ms;
    struct core_eval_step_list gate;
    struct core_eval_step_list key;
    bool armed;
    struct plan_value_option current_key;
    double next_ms;
    // Virtual-frame anchor and beat counter (`k >= 1`) for `every(frame)` timers.
    double frame_base;
    uint64_t frame_k;
    // True when the last live firing re-keyed or re-armed this timer so live completion
    // rescheduling anchors at `done + interval` rather than the discarded `nominal` phase.
    bool rearmed_live;
};

struct timer_update {
    double computed_ms;
    size_t index;
    bool armed;
    struct plan_value_option key;
    double next_ms;
    double frame_base;
};

// One framed def's timer in one mounted instance: its slot and the context its gate, key, delay
// and action run in (`LLP 1243.002` D1).
struct timers_instance {
    struct timer_slot slot;
    struct instances_context_plan_value context;
    uint64_t order;
    // The nominal time of a live firing that the host's completion sample reschedules.
    struct f64_option fired;
};

struct visits_edits {
    const struct state_state *state;
    struct slice_u32_plan_value_map_map writes;
    const struct instances_context_plan_value *only;
#if CORE_PLAN_LIST_SELECTION
    // The places of the lists whose keys this turn put in order. A visit that opens in this
    // turn has no mounted states yet.
    struct instances_context_plan_value_list opened;
#endif
};

struct visits_edits_option {
    bool some;
    struct visits_edits value;
};

struct visits_frame {
    const struct plan *plan;
    struct visit_inputs_row_list inputs;
    struct core_eval_scope *root;
    struct u64_instances_context_plan_value_map owners;
    struct visits_edits_option edits;
    struct mounted_bodies *bodies;
    bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error);
    struct plan_value entry;
    struct u32_plan_value_map values;
};

// Share theme and component lookups across the style checks for one host.
struct style_opt_outs {
    struct mounts_mounts mounts;
    enum admission_host host;
    bool preview;
    struct bool_option unthemed;
};

struct style_selection_positions {
    uint8_t mask;
    struct u32_u8_x2_pair_option guard;
};

struct offset_bases;
// A product without percentage offsets omits the checks and their root count.
struct offset_link {
    bool (*covers)(struct offset_bases *, const struct plan *, const struct nodes_row *, struct computed_declaration_option (*)(const struct plan *, struct bindings_row, const struct plan_value *), bool);
    void (*record)(struct offset_bases, struct vm_admission *);
};

// Siblings share one proof, including the scan of all writes to a bound height.
struct offset_bases {
    struct u32_bool_map value;
};

enum support_lower_kind : uint8_t {
    SUPPORT_LOWER_METADATA,
    SUPPORT_LOWER_LITERAL,
    SUPPORT_LOWER_PROPERTY,
    SUPPORT_LOWER_CONTROL_TYPE,
    SUPPORT_LOWER_PLACEHOLDER_COLOUR,
    SUPPORT_LOWER_PAINT,
    SUPPORT_LOWER_NODE,
    SUPPORT_LOWER_STYLE,
    SUPPORT_LOWER_COLUMN,
};
struct support_lower {
    enum support_lower_kind kind;
    union {
        struct properties_field property;
        uint16_t paint;
        enum layout_kind node;
        struct style_prop_id style;
        // A property the node carries as a column: its ordinal in the kernel schema and
        // the schema's kind for it.
        struct {
            uint16_t first;
            enum columns_kind second;
        } column;
    };
};

// A node no region renders: its parent, its place among its parent's children and the bodies of
// the properties the selection reads.
struct tabs_mounted {
    uint32_t node;
    struct u32_option parent;
    uint32_t order;
    struct size_core_eval_step_list_pair_list reads;
    // Its children among the nodes outside the regions, by their place.
    struct size_list kids;
};

struct tabs_mounted_list {
    struct tabs_mounted *at;
    uint32_t count, room;
};

struct slice_slice_tabs_facts_triple_list {
    struct slice_slice_tabs_facts_triple *at;
    uint32_t count, room;
};

struct slice_slice_tabs_facts_triple_list_option {
    bool some;
    struct slice_slice_tabs_facts_triple_list value;
};

// The region's program with the plan's panels.
struct tabbed {
    struct any forest;
    // The panels' declarations, sorted.
    struct u32_list panels;
    struct u32_list windows;
    struct window_link_option window_link;
    // The nodes outside every region, in node order.
    struct tabs_mounted_list mounted;
    // The node the regions render into, and the place of the first among its children.
    uint32_t parent;
    uint32_t first;
    // The regions' parent is a panel, whose contents are the whole region.
    bool root;
    // Facts an active panel selection asks its keyed render to collect.
    struct slice_slice_tabs_facts_triple_list_option seen;
};

// One node of an occurrence's rows the selection reads.
struct tabs_fact {
    // Its nearest ancestor among the occurrence's facts, by place; none at the region's
    // parent. `direct` when that ancestor is its parent.
    struct u32_option up;
    bool direct;
    struct slice_option_x5 strings;
    bool selected;
    // The site of a panel.
    struct slice_option site;
    // The site whose occurrences supply this node's children.
    struct slice_option contents;
    // The contents come from the window registry.
    bool window;
};

struct tabs_facts_ref_list {
    const struct tabs_facts **at;
    uint32_t count, room;
};

struct slice_tabs_facts_ref_list_map {
    struct slice_tabs_facts_ref_list_map_entry *at;
    uint32_t count, room;
};

enum window_facts_kind : uint8_t {
    WINDOW_FACTS_PASS,
    WINDOW_FACTS_HOOK,
};
// Where the selection reads a window's rows.
struct window_facts {
    enum window_facts_kind kind;
    union {
        // The windows' own pass: the candidate windows, then those retained.
        struct {
            struct slice_tabs_facts_ref_list_map candidates;
            const struct windows *windows;
        } pass;
        // A whole render: each window as the render's hook leaves it, so a window the
        // render kept is read from its retained rows and none of them renders.
        struct sole *hook;
    };
};

struct window_facts_option {
    bool some;
    struct window_facts value;
};

// The facts the selection reads, as the occurrences stand: the rows' own in order, those of each
// region kept inside one, by its site, and every occurrence's address, each of the rows' own
// followed by those kept inside it.
struct tabs_blocks {
    struct tabs_facts_ref_list top;
    struct slice_tabs_facts_ref_list_map below;
    struct slice_list order;
    struct window_facts_option windows;
};

// Holds an unmade panel's children back; a panel made or asked for at its site is made.
struct tabs_waiting {
    struct tabbed *tabbed;
    // The sites of the panels left waiting, in document order.
    struct slice_list sites;
    // A kept occurrence holds the sites of nested rows and collects window panels last.
    struct slice_list_mut_slice_list_mut_pair_option nested;
};

struct slice_tabs_facts_map {
    struct slice_tabs_facts_map_entry *at;
    uint32_t count, room;
};

// Kept rows with the facts the selection reads of each kept occurrence, by its address, the
// addresses as the selection reads them in order, and the cells the selection read when it last
// ran.
struct tab_rows {
    struct any rows;
    struct slice_tabs_facts_map facts;
    struct slice_list order;
    struct size_set cells;
    // The whole renders the last whole render of the rows took.
    size_t passes;
};

struct slice_tabs_facts_map_option {
    bool some;
    struct slice_tabs_facts_map value;
};

// A turn's kept-rows patch, the facts of the occurrences it rendered, the occurrences as it
// leaves them and, where the selection ran, the cells it read.
struct tab_patch {
    struct any rows;
    struct slice_tabs_facts_map facts;
    struct slice_list retired_facts;
    struct slice_tabs_facts_map_option replacement_facts;
    struct slice_list order;
    struct size_set_option cells;
};

// A node as the selection reads it.
struct tabs_entry {
    // A panel set back to waiting, whose contents the selection does not read.
    bool reset;
    struct slice_option_x5 strings;
    bool selected;
    // The nodes it reads below it, whose nearest such ancestor it is; `direct` where it is a
    // node's parent.
    struct size_list kids;
    struct size_option parent;
    bool direct;
    // The site of a waiting panel.
    struct slice_option waiting;
};

struct tabs_entry_list {
    struct tabs_entry *at;
    uint32_t count, room;
};

// The tree the selection reads: the nodes outside the regions, with the region's rows where its
// interval stands among its parent's children.
struct tabs_tree {
    struct tabs_entry_list value;
};

struct window_selection {
    struct any program;
    const struct plan *plan;
    const struct windows *windows;
    struct any kept;
    struct any patch;
    const struct tabs_facts *outer;
};

struct font_member {
    struct slice name;
    struct stack_member_kind_u16_pair_option generic;
};

struct gated_walk_tabs_waiting {
    struct forest *forest;
    const struct plan *p;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    struct instances_instances_plan_value *live;
    struct tabs_waiting *gate;
    bool inside_panel;
    uint16_t depth;
    struct size_option first_branch;
    struct u32_option row_region;
    // The key length of the node whose children the walk appends, while a keyed region among
    // them, or in the conditions among them, can be kept. A node keeps one region, so the
    // children before its rows change only when the node renders again. The root holds a
    // region where the hook keeps the root's lists.
    struct size_option holder;
    // How many rows a list of the root has at least when the hook keeps it. The root keeps
    // each such list (`Sole::roots`).
    struct size_option least;
    // The list that fills the part being rendered, while only conditions enclose it.
    struct gated_list_option list;
};

struct bindings_binding_unit_destination {
    struct destination target;
    struct size_set reads;
};

struct slice_support_lower_option_size_u16_x4_tuple_list {
    struct slice_support_lower_option_size_u16_x4_tuple *at;
    uint32_t count, room;
};

// Deterministic `no_std` open-addressed map keyed by packed integer identity, preserving
// insertion order and dense `u32` handles.
struct key_table_slice_support_lower_option_size_u16_x4_tuple {
    struct key_index index;
    struct slice_support_lower_option_size_u16_x4_tuple_list values;
};

struct slice_slice_tabs_facts_triple {
    struct slice first;
    struct slice second;
    struct tabs_facts third;
};

struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple {
    enum admission_host first;
    struct style_unit second;
    struct style_value_reader third;
    struct metrics_column_option fourth;
};

struct slice_section_shared_map {
    struct slice_section_shared_map_entry *at;
    uint32_t count, room;
};

struct section_extent_list {
    struct section_extent *at;
    uint32_t count, room;
};

struct list_mounted_list {
    struct list_mounted *at;
    uint32_t count, room;
};

struct core_plan_paint_op_option_list {
    struct core_plan_paint_op_option *at;
    uint32_t count, room;
};

struct core_plan_paint_op_option_list_option {
    bool some;
    struct core_plan_paint_op_option_list value;
};

struct core_plan_paint_op_option_list_option_x30 {
    struct core_plan_paint_op_option_list_option at[30];
};

struct core_plan_paint_op_option {
    bool some;
    struct core_plan_paint_op value;
};

struct u8_dials_dial_pair {
    uint8_t first;
    struct dials_dial second;
};

struct u32_dials_stop_pair {
    uint32_t first;
    struct dials_stop second;
};

struct u16_paint_source_pair {
    uint16_t first;
    struct paint_source second;
};

struct paint_source_option {
    bool some;
    struct paint_source value;
};

struct paint_inputs_option {
    bool some;
    struct paint_inputs value;
};

struct size_moded_box_pair {
    size_t first;
    struct moded *second;
};

struct size_geometry_entry_pair {
    size_t first;
    struct geometry_entry second;
};

struct atom_room_option {
    bool some;
    struct atom_room value;
};

struct atom_paint_option {
    bool some;
    struct atom_paint value;
};

struct derived_option {
    bool some;
    struct derived value;
};

struct slot_id_live_time_interval_map {
    struct slot_id_live_time_interval_map_entry *at;
    uint32_t count, room;
};

struct guard_writes_option {
    bool some;
    struct guard_writes value;
};

struct pane_style_state_option {
    bool some;
    struct pane_style_state value;
};

struct u32_presentation_presentation_pair_list {
    struct u32_presentation_presentation_pair *at;
    uint32_t count, room;
};

struct u32_presentation_presentation_pair {
    uint32_t first;
    struct presentation_presentation second;
};

struct computed_mounted_option {
    bool some;
    struct computed_mounted value;
};

struct u32_x2_accent_use_pair {
    struct u32_x2 first;
    struct accent_use second;
};

struct u32_x2_accent_use_pair_option {
    bool some;
    struct u32_x2_accent_use_pair value;
};

struct style_unit_ref_style_value_reader_metrics_column_option_triple {
    const struct style_unit *first;
    struct style_value_reader second;
    struct metrics_column_option third;
};

struct style_unit_ref_style_value_reader_metrics_column_option_triple_option {
    bool some;
    struct style_unit_ref_style_value_reader_metrics_column_option_triple value;
};

struct u32_section_space_pair {
    uint32_t first;
    struct section_space second;
};

struct rows_kept_option {
    bool some;
    struct rows_kept value;
};

struct slice_rows_kept_option_pair {
    struct slice first;
    struct rows_kept_option second;
};

struct slice_size_rows_patch_triple {
    struct slice first;
    size_t second;
    struct rows_patch third;
};

struct root_font_option {
    bool some;
    struct root_font value;
};

struct state_state_root_font_option_pair {
    struct state_state first;
    struct root_font_option second;
};

struct region_change_option_forest_changes_pair {
    struct region_change_option first;
    struct forest_changes second;
};

struct slot_id_list_patch_pair {
    struct slot_id first;
    struct list_patch second;
};

struct windows_forest_landing_pair {
    struct windows first;
    struct forest_landing second;
};

struct rendered_child_option {
    bool some;
    struct rendered_child value;
};

struct core_plan_list_child_size_option_rendered_child_option_triple {
    struct core_plan_list_child first;
    struct size_option second;
    struct rendered_child_option third;
};

struct computed_declaration_option_slice_list_pair {
    struct computed_declaration_option first;
    struct slice_list second;
};

struct native_tables_option {
    bool some;
    struct native_tables value;
};

struct slice_tabs_facts_ref_list_pair_list {
    struct slice_tabs_facts_ref_list_pair *at;
    uint32_t count, room;
};

struct slice_tabs_facts_ref_list_pair {
    struct slice first;
    struct tabs_facts_ref_list second;
};

struct slice_forest_pending_pair_list {
    struct slice_forest_pending_pair *at;
    uint32_t count, room;
};

struct slice_forest_pending_pair {
    struct slice first;
    struct forest_pending second;
};

struct state_prepared_u32_list_pair {
    struct state_prepared first;
    struct u32_list second;
};

struct any_box_live_times_box_pair {
    struct any *first;
    struct live_times *second;
};

struct live_times_bool_pair {
    struct live_times first;
    bool second;
};

struct feedback_change_window_feedback_slice_list_triple {
    struct feedback_change first;
    struct window_feedback second;
    struct slice_list third;
};

struct support_lower_option {
    bool some;
    struct support_lower value;
};

struct slice_support_lower_option_size_u16_x4_tuple {
    struct slice first;
    struct support_lower_option second;
    size_t third;
    struct u16_x4 fourth;
};

struct lift_background_option {
    bool some;
    enum lift_background value;
};

struct slot_id_live_node_ref_pair {
    struct slot_id first;
    const struct live_node *second;
};

struct slot_id_live_node_ref_pair_option {
    bool some;
    struct slot_id_live_node_ref_pair value;
};

struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list {
    struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple *at;
    uint32_t count, room;
};

struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple {
    struct properties_field first;
    struct plan_value_option second;
    struct core_eval_step_list_option third;
    struct size_set fourth;
    struct bound_style *fifth;
    uint32_t sixth;
};

struct u64_forest_window_shared_pair_list {
    struct u64_forest_window_shared_pair *at;
    uint32_t count, room;
};

struct u64_forest_window_shared_pair {
    uint64_t first;
    struct forest_window *second;
};

struct size_size_section_triple {
    size_t first;
    size_t second;
    struct section third;
};

struct size_size_section_triple_option {
    bool some;
    struct size_size_section_triple value;
};

struct forest_window_core_tree_node_plan_value_list_pair {
    struct forest_window first;
    struct core_tree_node_plan_value_list second;
};

struct panel_command_list {
    struct panel_command *at;
    uint32_t count, room;
};

struct panel_command_list_option {
    bool some;
    struct panel_command_list value;
};

struct angles_option {
    bool some;
    enum angles value;
};

struct presentation_presentation_option {
    bool some;
    struct presentation_presentation value;
};

struct dataset_key_option {
    bool some;
    enum dataset_key value;
};

struct admission_site_option {
    bool some;
    struct admission_site value;
};

struct legacy_rgba8_option {
    bool some;
    struct legacy_rgba8 value;
};

struct arg_option {
    bool some;
    struct arg value;
};

struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple {
    struct legacy_rgba8 first;
    struct f64_x3 second;
    struct bool_x4 third;
    enum core_plan_legacy_legacy_space fourth;
};

struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option {
    bool some;
    struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple value;
};

struct alternatives_option {
    bool some;
    struct alternatives value;
};

struct plan_value_computed_declaration_pair_list {
    struct plan_value_computed_declaration_pair *at;
    uint32_t count, room;
};

struct plan_value_computed_declaration_pair_list_option {
    bool some;
    struct plan_value_computed_declaration_pair_list value;
};

struct plan_value_computed_declaration_pair {
    struct plan_value first;
    struct computed_declaration second;
};

struct paint_field_option {
    bool some;
    struct paint_field value;
};

struct generated_style_id_option_moded_box_pair {
    struct generated_style_id_option first;
    struct moded *second;
};

struct modes_axis_list {
    struct modes_axis *at;
    uint32_t count, room;
};

struct image_option {
    bool some;
    struct image value;
};

struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple {
    struct core_tree_node_plan_value_list first;
    struct instances_instances_plan_value second;
    struct beside_list_list third;
};

struct tabs_tree_size_set_pair {
    struct tabs_tree first;
    struct size_set second;
};

struct timer_update_option {
    bool some;
    struct timer_update value;
};

struct region_links_any_pair {
    struct region_links first;
    struct any second;
};

struct admission_site_bindings_row_pair_list {
    struct admission_site_bindings_row_pair *at;
    uint32_t count, room;
};

struct admission_site_bindings_row_pair {
    struct admission_site first;
    struct bindings_row second;
};

struct admission_site_generated_style_id_bindings_row_triple_list {
    struct admission_site_generated_style_id_bindings_row_triple *at;
    uint32_t count, room;
};

struct admission_site_generated_style_id_bindings_row_triple {
    struct admission_site first;
    enum generated_style_id second;
    struct bindings_row third;
};

struct slice_support_lower_pair_list {
    struct slice_support_lower_pair *at;
    uint32_t count, room;
};

struct slice_support_lower_pair {
    struct slice first;
    struct support_lower second;
};

struct style_selection_positions_option_list {
    struct style_selection_positions_option *at;
    uint32_t count, room;
};

struct style_selection_positions_option {
    bool some;
    struct style_selection_positions value;
};

struct bool_rows_failure_result {
    bool ok;
    union {
        bool value;
        struct rows_failure error;
    };
};

struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair {
    struct bool_rows_failure_result first;
    struct slice_slice_tabs_facts_triple_list second;
};

struct rows_patch_option_rows_failure_result {
    bool ok;
    union {
        struct rows_patch_option value;
        struct rows_failure error;
    };
};

struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair {
    struct rows_patch_option_rows_failure_result first;
    struct slice_slice_tabs_facts_triple_list second;
};

struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair {
    struct core_tree_node_plan_value_list_any_box_pair_trap_result first;
    struct slice_slice_tabs_facts_triple_list second;
};

struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result first;
    struct slice_slice_tabs_facts_triple_list second;
};

struct slice_tabs_facts_pair_list {
    struct slice_tabs_facts_pair *at;
    uint32_t count, room;
};

struct slice_tabs_facts_pair {
    struct slice first;
    struct tabs_facts second;
};

struct text_method_option {
    bool some;
    enum text_method value;
};

struct leaves_update_option {
    bool some;
    struct leaves_update value;
};

struct host_refresh_option {
    bool some;
    struct host_refresh value;
};

struct slot_id_watch_ref_pair_list {
    struct slot_id_watch_ref_pair *at;
    uint32_t count, room;
};

struct slot_id_watch_ref_pair {
    struct slot_id first;
    struct watch *second;
};

struct tabs_facts_ref_list_option {
    bool some;
    struct tabs_facts_ref_list value;
};

struct f64_window_target_pair {
    double first;
    struct window_target second;
};

struct f64_window_target_pair_option {
    bool some;
    struct f64_window_target_pair value;
};

struct u64_u64_pair_results_receiver_pair {
    struct u64_u64_pair first;
    struct results_receiver second;
};

struct u64_u64_pair_results_receiver_pair_option {
    bool some;
    struct u64_u64_pair_results_receiver_pair value;
};

struct margin_option {
    bool some;
    struct margin value;
};

struct plan_shared_core_plan_links_pair {
    struct plan *first;
    struct core_plan_links second;
};

struct selection_binding_option {
    bool some;
    struct selection_binding value;
};

struct core_plan_rows_rows_ref_rows_patch_ref_pair {
    const struct core_plan_rows_rows *first;
    const struct rows_patch *second;
};

struct core_plan_rows_rows_ref_rows_patch_ref_pair_option {
    bool some;
    struct core_plan_rows_rows_ref_rows_patch_ref_pair value;
};

struct code_value_option {
    bool some;
    struct code_value value;
};

struct rendered_nested_list_pair {
    struct rendered first;
    struct nested_list second;
};

struct core_tree_node_plan_value_list_core_plan_rows_rows_pair {
    struct core_tree_node_plan_value_list first;
    struct core_plan_rows_rows second;
};

struct paint_op_option {
    bool some;
    struct paint_op value;
};

struct root_font_size_option {
    bool some;
    struct root_font_size value;
};

struct visible_shown_option {
    bool some;
    struct visible_shown value;
};

struct owner_policy_option {
    bool some;
    struct owner_policy value;
};

struct geometry_reading_option {
    bool some;
    struct geometry_reading value;
};

struct env_layout_env_native_snapshot_option_bool_triple {
    struct env_layout_env first;
    struct native_snapshot_option second;
    bool third;
};

struct choice_choices_core_plan_paint_op_list_pair {
    struct choice_choices first;
    struct core_plan_paint_op_list second;
};

struct choice_choices_core_plan_paint_op_list_pair_option {
    bool some;
    struct choice_choices_core_plan_paint_op_list_pair value;
};

struct failure_target_slice_pair {
    struct failure_target first;
    struct slice second;
};

struct failure_target_slice_pair_option {
    bool some;
    struct failure_target_slice_pair value;
};

struct slice_rows_kept_pair_list {
    struct slice_rows_kept_pair *at;
    uint32_t count, room;
};

struct slice_rows_kept_pair {
    struct slice first;
    struct rows_kept second;
};

struct hover_look_option {
    bool some;
    struct hover_look value;
};

struct action_intents_option {
    bool some;
    struct action_intents value;
};

struct core_plan_data_sample_option {
    bool some;
    struct core_plan_data_sample value;
};

struct selection_step_option {
    bool some;
    struct selection_step value;
};

struct accent_pair_reader {
    struct u32_x2_accent_use_pair_option (*call)(const struct plan *, uint8_t);
};

struct size_core_plan_data_sample_pair_list {
    struct size_core_plan_data_sample_pair *at;
    uint32_t count, room;
};

struct size_core_plan_data_sample_pair {
    size_t first;
    struct core_plan_data_sample second;
};

struct slot_id_list_list_ref_pair_list {
    struct slot_id_list_list_ref_pair *at;
    uint32_t count, room;
};

struct slot_id_list_list_ref_pair {
    struct slot_id first;
    struct list_list *second;
};

struct paint_source_list_option {
    bool some;
    struct paint_source_list value;
};

struct row_selection_option {
    bool some;
    struct row_selection value;
};

struct list_selection_option {
    bool some;
    struct list_selection value;
};

struct state_state_mut_root_font_mut_pair {
    struct state_state *first;
    struct root_font *second;
};

struct state_state_mut_root_font_mut_pair_option {
    bool some;
    struct state_state_mut_root_font_mut_pair value;
};

struct writer_use_option {
    bool some;
    enum writer_use value;
};

struct linear_fill_option {
    bool some;
    struct linear_fill value;
};

struct list_rows_option {
    bool some;
    struct list_rows value;
};

struct size_section_pair {
    size_t first;
    struct section second;
};

struct size_section_pair_option {
    bool some;
    struct size_section_pair value;
};

struct slot_id_list_list_ref_size_size_section_pair_option_tuple {
    struct slot_id first;
    struct list_list *second;
    size_t third;
    struct size_section_pair_option fourth;
};

struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option {
    bool some;
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple value;
};

struct list_list_mut_instances_instances_plan_value_mut_pair {
    struct list_list *first;
    struct instances_instances_plan_value *second;
};

struct list_list_mut_instances_instances_plan_value_mut_pair_option {
    bool some;
    struct list_list_mut_instances_instances_plan_value_mut_pair value;
};

struct held_call_option {
    bool some;
    struct held_call value;
};

struct owner_frame_option {
    bool some;
    struct owner_frame value;
};

struct core_tree_node_plan_value_list_list_list_pair {
    struct core_tree_node_plan_value_list first;
    struct list_list second;
};

struct core_plan_list_child_list {
    struct core_plan_list_child *at;
    uint32_t count, room;
};

struct core_plan_list_child_list_size_range_x4_pair {
    struct core_plan_list_child_list first;
    struct size_range_x4 second;
};

struct list_list_ref_instances_instances_plan_value_ref_pair {
    struct list_list *first;
    const struct instances_instances_plan_value *second;
};

struct list_list_ref_instances_instances_plan_value_ref_pair_option {
    bool some;
    struct list_list_ref_instances_instances_plan_value_ref_pair value;
};

struct region_shape_check {
    bool (*call)(const struct plan *, const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *, const struct column_link *, struct slice *error);
};

struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple {
    struct core_tree_node_plan_value_list first;
    struct instances_instances_plan_value second;
    struct kept_links_any_pair_option third;
};

struct region_change_size_pair {
    struct region_change first;
    size_t second;
};

struct forest_changes_size_pair {
    struct forest_changes first;
    size_t second;
};

struct delivered_landing_option {
    bool some;
    struct delivered_landing value;
};

struct beside_change_option {
    bool some;
    struct beside_change value;
};

struct forest_pending_core_tree_node_plan_value_list_pair {
    struct forest_pending first;
    struct core_tree_node_plan_value_list second;
};

struct looks_option {
    bool some;
    struct looks value;
};

struct hover_look_ref_hover_colour_pair {
    const struct hover_look *first;
    struct hover_colour second;
};

struct hover_look_ref_hover_colour_pair_option {
    bool some;
    struct hover_look_ref_hover_colour_pair value;
};

struct tabs_blocks_ref_u32_set_slice_set_slice_set_tuple {
    const struct tabs_blocks *first;
    struct u32_set second;
    struct slice_set third;
    struct slice_set fourth;
};

struct slice_tabs_facts_ref_list_pair_option {
    bool some;
    struct slice_tabs_facts_ref_list_pair value;
};

struct colour_scope_option {
    bool some;
    struct colour_scope value;
};

struct state_session_option {
    bool some;
    struct state_session value;
};

struct scene_kind_sites_site_pair_list {
    struct scene_kind_sites_site_pair *at;
    uint32_t count, room;
};

struct scene_kind_sites_site_pair {
    enum scene_kind first;
    struct sites_site second;
};

struct u32_scene_kind_sites_site_pair_option_map {
    struct u32_scene_kind_sites_site_pair_option_map_entry *at;
    uint32_t count, room;
};

struct scene_kind_sites_site_pair_option {
    bool some;
    struct scene_kind_sites_site_pair value;
};

struct concentric_following_ref_slot_id_list_pair {
    const struct concentric_following *first;
    struct slot_id_list second;
};

struct core_route_routes_ref_route_links_pair {
    struct core_route_routes *first;
    struct route_links second;
};

struct core_route_routes_ref_route_links_pair_option {
    bool some;
    struct core_route_routes_ref_route_links_pair value;
};

struct size_section_ref_pair {
    size_t first;
    const struct section *second;
};

struct size_section_ref_pair_option {
    bool some;
    struct size_section_ref_pair value;
};

struct size_section_ref_pair_list {
    struct size_section_ref_pair *at;
    uint32_t count, room;
};

struct dials_dial_option {
    bool some;
    struct dials_dial value;
};

struct dials_dialed_option {
    bool some;
    struct dials_dialed value;
};

struct computed_declaration_dials_dialed_option_pair {
    struct computed_declaration first;
    struct dials_dialed_option second;
};

struct computed_declaration_dials_dialed_option_pair_option {
    bool some;
    struct computed_declaration_dials_dialed_option_pair value;
};

struct computed_declaration_x2 {
    struct computed_declaration at[2];
};

struct ramp_list_option {
    bool some;
    struct ramp_list value;
};

struct linear_fill_shared_option {
    bool some;
    struct linear_fill *value;
};

struct motion_timeline_option {
    bool some;
    struct motion_timeline value;
};

struct computed_declaration_slice_list_pair {
    struct computed_declaration first;
    struct slice_list second;
};

struct computed_declaration_slice_list_pair_option {
    bool some;
    struct computed_declaration_slice_list_pair value;
};

struct accent_use_option {
    bool some;
    struct accent_use value;
};

struct shadow_colour_option {
    bool some;
    struct shadow_colour value;
};

struct core_plan_links_admission_host_pair {
    struct core_plan_links first;
    enum admission_host second;
};

struct sites_site_option {
    bool some;
    struct sites_site value;
};

struct native_band_x6 {
    struct native_band at[6];
};

struct state_session_ref_slot_id_pair {
    struct state_session *first;
    struct slot_id second;
};

struct state_session_ref_slot_id_pair_option {
    bool some;
    struct state_session_ref_slot_id_pair value;
};

struct native_report_option {
    bool some;
    struct native_report value;
};

struct boot_admitted_slice_result {
    bool ok;
    union {
        struct boot_admitted value;
        struct slice error;
    };
};

struct i32_option_boot_admitted_slice_result_pair {
    struct i32_option first;
    struct boot_admitted_slice_result second;
};

struct i32_option_boot_admitted_slice_result_pair_option {
    bool some;
    struct i32_option_boot_admitted_slice_result_pair value;
};

struct admission_site_set {
    struct admission_site *at;
    uint32_t count, room;
};

struct slice_tabs_facts_ref_list_map_entry {
    struct slice key;
    struct tabs_facts_ref_list value;
};

struct slice_tabs_facts_map_entry {
    struct slice key;
    struct tabs_facts value;
};

struct slice_section_shared_map_entry {
    struct slice key;
    struct section *value;
};

struct u16_bool_u32_u32_tuple_paint_source_option_map_entry {
    struct u16_bool_u32_u32_tuple key;
    struct paint_source_option value;
};

struct size_data_baked_map_entry {
    size_t key;
    struct data_baked value;
};

struct u64_u64_pair_results_receiver_map_entry {
    struct u64_u64_pair key;
    struct results_receiver value;
};

struct size_slice_pair_timers_instance_map_entry {
    struct size_slice_pair key;
    struct timers_instance value;
};

struct slot_id_saved_pane_map_entry {
    struct slot_id key;
    struct saved_pane value;
};

struct slot_id_live_time_interval_map_entry {
    struct slot_id key;
    struct live_time_interval value;
};

struct u32_mounts_entries_map_entry {
    uint32_t key;
    struct mounts_entries value;
};

struct slice_forest_pending_map_entry {
    struct slice key;
    struct forest_pending value;
};

struct slot_id_forest_pending_map_entry {
    struct slot_id key;
    struct forest_pending value;
};

struct u64_computed_declaration_map_entry {
    uint64_t key;
    struct computed_declaration value;
};

struct slice_computed_declaration_map_entry {
    struct slice key;
    struct computed_declaration value;
};

struct u32_hover_held_map_entry {
    uint32_t key;
    struct hover_held value;
};

struct u32_scene_kind_sites_site_pair_option_map_entry {
    uint32_t key;
    struct scene_kind_sites_site_pair_option value;
};

#include "support.h"

// ---- kernel/style/src/style/theme.rs -----------------------------------------------------------

// `f`, and the entries its parses read, by name as the table has them (a role's spelling for an
// override read so): what an inspection shows, where `take_named`'s bits may stand for more than
// one name. What `take_named` would answer is left as it was.
struct computed_declaration_option_slice_list_pair theme_recorded_computed_declaration_option(struct computed_declaration_option (*f)(void *context), void *context);
// ---- engine/core/src/demand/bindings.rs --------------------------------------------------------

struct bindings_bindings_plan_value_unit_destination bindings_bindings_plan_value_unit_destination_new(size_t sources);
size_t bindings_bindings_plan_value_unit_destination_clock_source(const struct bindings_bindings_plan_value_unit_destination *self);
// Subscribers woken by the session clock advancing in this candidate.
struct size_set bindings_bindings_plan_value_unit_destination_clock_readers(const struct bindings_bindings_plan_value_unit_destination *self, bool changed);
// Read the candidate value, falling back to the committed source, and subscribe.
const struct plan_value *bindings_bindings_plan_value_unit_destination_read(const struct bindings_bindings_plan_value_unit_destination *self, size_t id, struct size_plan_value_map changes, struct size_set *reads);
bool bindings_bindings_plan_value_unit_destination_source(struct bindings_bindings_plan_value_unit_destination *self, struct core_session *core, struct plan_value value, uint32_t *out, struct core_fault *error);
void bindings_bindings_plan_value_unit_destination_subscribe(struct bindings_bindings_plan_value_unit_destination *self, struct bindings_binding_unit_destination binding);
struct bindings_bindings_plan_value_unit_destination bindings_bindings_plan_value_unit_destination_default(void);
bool bindings_candidate_plan_value_stage(struct bindings_candidate_plan_value *self, const struct bindings_bindings_plan_value_unit_destination *sources, struct core_turn *turn, size_t id, struct plan_value value, struct size_set *affected, bool (*equal)(const struct plan_value *, const struct plan_value *), struct core_fault *error);
void bindings_candidate_plan_value_subscribe(struct bindings_candidate_plan_value *self, const struct bindings_bindings_plan_value_unit_destination *graph, size_t index, struct size_set reads);
struct size_set bindings_candidate_plan_value_reads(const struct bindings_candidate_plan_value *self, const struct bindings_bindings_plan_value_unit_destination *graph, size_t binding);
void bindings_candidate_plan_value_install(struct bindings_candidate_plan_value self, struct bindings_bindings_plan_value_unit_destination *graph);
// ---- engine/core/src/directory.rs --------------------------------------------------------------

struct u64_forest_window_shared_pair_list directory_directory_forest_window_shared_iter(const struct directory_directory_forest_window_shared *self);
struct forest_window *directory_directory_forest_window_shared_get(const struct directory_directory_forest_window_shared *self, uint64_t key);
struct forest_window **directory_directory_forest_window_shared_get_mut(struct directory_directory_forest_window_shared *self, uint64_t key);
void directory_directory_forest_window_shared_put(struct directory_directory_forest_window_shared *self, uint64_t key, struct forest_window *value);
// ---- engine/core/src/lib.rs --------------------------------------------------------------------

bool core_session_deliver_state_prepared_u32_list_pair(struct core_session *self, struct capability_record cap, struct door_completion reply, bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out, struct core_fault *error), void *context, struct state_prepared_u32_list_pair *out, struct core_verdict *error);
bool core_session_turn_any_box_live_times_box_pair(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out, struct core_fault *error), void *context, struct any_box_live_times_box_pair *out, struct core_verdict *error);
bool core_session_turn_live_times_bool_pair(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct live_times_bool_pair *out, struct core_fault *error), void *context, struct live_times_bool_pair *out, struct core_verdict *error);
bool core_session_turn_state_prepared_u32_list_pair(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out, struct core_fault *error), void *context, struct state_prepared_u32_list_pair *out, struct core_verdict *error);
bool core_session_turn_feedback_change_window_feedback_slice_list_triple(struct core_session *self, bool (*action)(void *context, struct core_turn *, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error), void *context, struct feedback_change_window_feedback_slice_list_triple *out, struct core_verdict *error);
bool core_session_run_any_box_live_times_box_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out, struct core_fault *error), void *context, struct any_box_live_times_box_pair *out, struct core_verdict *error);
bool core_session_run_live_times_bool_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct live_times_bool_pair *out, struct core_fault *error), void *context, struct live_times_bool_pair *out, struct core_verdict *error);
bool core_session_run_state_prepared_u32_list_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out, struct core_fault *error), void *context, struct state_prepared_u32_list_pair *out, struct core_verdict *error);
bool core_session_run_feedback_change_window_feedback_slice_list_triple(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error), void *context, struct feedback_change_window_feedback_slice_list_triple *out, struct core_verdict *error);
bool core_session_run_open_any_box_live_times_box_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct any_box_live_times_box_pair *out, struct core_verdict *error);
bool core_session_run_open_live_times_bool_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct live_times_bool_pair *out, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct live_times_bool_pair *out, struct core_verdict *error);
bool core_session_run_open_state_prepared_u32_list_pair(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct state_prepared_u32_list_pair *out, struct core_verdict *error);
bool core_session_run_open_feedback_change_window_feedback_slice_list_triple(struct core_session *self, struct capability_record_option cap, bool (*action)(void *context, struct core_turn *, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error), void *context, struct dedup_stamp stamp, uint64_t epoch, struct feedback_change_window_feedback_slice_list_triple *out, struct core_verdict *error);
// Use the mounting plan's parsed constants while publishing this turn's fields.
bool core_turn_with_baked_styles_any_box_live_times_box_pair(struct core_turn *self, struct literal_baked *baked, bool (*publish)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out, struct core_fault *error), void *context, struct any_box_live_times_box_pair *out, struct core_fault *error);
// Use the mounting plan's parsed constants while publishing this turn's fields.
bool core_turn_with_baked_styles_state_prepared_u32_list_pair(struct core_turn *self, struct literal_baked *baked, bool (*publish)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out, struct core_fault *error), void *context, struct state_prepared_u32_list_pair *out, struct core_fault *error);
// Use the mounting plan's parsed constants while publishing this turn's fields.
bool core_turn_with_baked_styles_feedback_change_window_feedback_slice_list_triple(struct core_turn *self, struct literal_baked *baked, bool (*publish)(void *context, struct core_turn *, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error), void *context, struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error);
// ---- engine/core/src/ordered.rs ----------------------------------------------------------------

// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct slice_tabs_facts_ref_list_map ordered_small_map_slice_tabs_facts_ref_list(struct slice_tabs_facts_ref_list_pair_list entries);
// Collect a short list by insertion. `collect` sorts the entries first, and that sort is compiled
// again for every entry type, about 4 KB each.
struct slice_forest_pending_map ordered_small_map_slice_forest_pending(struct slice_forest_pending_pair_list entries);
const struct live_node *ordered_ordered_slot_id_live_node_get_slot_id(const struct ordered_ordered_slot_id_live_node *self, struct slot_id key);
// The key as the map holds it, with its value.
struct slot_id_live_node_ref_pair_option ordered_ordered_slot_id_live_node_get_key_value_slot_id(const struct ordered_ordered_slot_id_live_node *self, struct slot_id key);
// Visit every entry in key order without allocating an iterator stack.
void ordered_ordered_slot_id_live_node_for_each(const struct ordered_ordered_slot_id_live_node *self, void (*f)(void *context, struct slot_id, const struct live_node *), void *context);
// Set `key`'s value; returns whether the key is new.
bool ordered_ordered_slot_id_live_node_insert(struct ordered_ordered_slot_id_live_node *self, struct slot_id key, struct live_node value);
// ---- engine/core/src/scene_delta.rs ------------------------------------------------------------

struct lift_background_option scene_delta_text_with_str_lift_background_option(const struct scene_delta_text *self, struct lift_background_option (*read)(void *context, struct slice), void *context);
// ---- engine/core/src/scene_delta_properties.rs -------------------------------------------------

// A controlled editor projects its value and placeholder into layout only after its literal
// sizing mode is known, in both static and keyed mounts.
void properties_field_push_binding_properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple(struct properties_field self, struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list *fields, struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple binding);
// ---- engine/core/src/vm.rs ---------------------------------------------------------------------

struct key_table_slice_support_lower_option_size_u16_x4_tuple key_table_slice_support_lower_option_size_u16_x4_tuple_new(void);
bool key_table_slice_support_lower_option_size_u16_x4_tuple_contains_key(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key);
const struct slice_support_lower_option_size_u16_x4_tuple *key_table_slice_support_lower_option_size_u16_x4_tuple_get(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key);
const struct slice_support_lower_option_size_u16_x4_tuple *key_table_slice_support_lower_option_size_u16_x4_tuple_by_index(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, uint32_t idx);
struct slice_support_lower_option_size_u16_x4_tuple *key_table_slice_support_lower_option_size_u16_x4_tuple_by_index_mut(struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, uint32_t idx);
struct u32_bool_pair key_table_slice_support_lower_option_size_u16_x4_tuple_get_or_insert_with(struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key, struct slice_support_lower_option_size_u16_x4_tuple (*value)(void *context), void *context);
struct slice_support_lower_option_size_u16_x4_tuple_list key_table_slice_support_lower_option_size_u16_x4_tuple_values(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self);
// ---- engine/core-regions/src/gated.rs ----------------------------------------------------------

// A whole render, as `Forest::render`, through `gate`.
bool gated_render_tabs_waiting(struct forest *forest, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct tabs_waiting *gate, struct sole *hook, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
// One occurrence of the keyed region `region`, as `Forest::occurrence` renders it, through
// `gate`. A nested row renders with the panel or component it belongs to.
bool gated_occurrence_tabs_waiting(struct forest *forest, const struct template_occurrence *row, struct core_eval_scope *scope, struct instances_instances_plan_value *live, struct tabs_waiting *gate, struct sole *hook, struct rendered *out, struct trap *error);
bool gated_walk_tabs_waiting_descend(struct gated_walk_tabs_waiting *self, bool clear_row, bool (*f)(void *context, struct gated_walk_tabs_waiting *, struct trap *error), void *context, struct trap *error);
// One branch of a region at `path`, keyed `key`, in its frame: the arm's state and its nodes,
// appended to `rows`.
bool gated_walk_tabs_waiting_arm(struct gated_walk_tabs_waiting *self, struct arm at, struct core_regions_item *frame, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
bool gated_walk_tabs_waiting_node(struct gated_walk_tabs_waiting *self, uint32_t declaration, struct slice path, struct core_eval_scope *scope, struct core_regions_run *run, struct core_tree_node_plan_value *out, struct trap *error);
bool gated_walk_tabs_waiting_emit_node(struct gated_walk_tabs_waiting *self, uint32_t id, struct slice path, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
// Render the keyed region at `path` through the hook that keeps its rows, or return the path
// where they render with their node, and the subject where it is known.
bool gated_walk_tabs_waiting_keep(struct gated_walk_tabs_waiting *self, struct u32_slice_bool_triple arg1, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct slice_plan_value_option_pair_option *out, struct trap *error);
bool gated_walk_tabs_waiting_append(struct gated_walk_tabs_waiting *self, struct schedule_group_slice_pair arg1, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_tree_node_plan_value_list *rows, struct core_regions_run *run, struct scope_path slots, struct trap *error);
// ---- engine/core-regions/src/gated_lists.rs ----------------------------------------------------

// Start the part at `position`, which a list can fill.
void gated_walk_tabs_waiting_enter(struct gated_walk_tabs_waiting *self, struct core_eval_scope *scope, size_t position);
// Whether a refresh can update the rows of one of the root's lists in place. The hook that keeps
// rows would render each again.
bool gated_walk_tabs_waiting_refreshes(struct gated_walk_tabs_waiting *self, uint32_t region, const struct core_regions_run *run);
// Whether a list of plain leaves fills the part being rendered.
bool gated_walk_tabs_waiting_leaves(struct gated_walk_tabs_waiting *self, uint32_t region, const struct core_regions_run *run);
// Evaluate the rows' bound fields if `items` keep the keys of the last render. A `false` leaves
// the ordinary render to report a refusal or an exceeded budget. A `translate` of two pixel
// lengths stays a record of them, and charges the most bytes its text could take.
bool gated_walk_tabs_waiting_refresh(struct gated_walk_tabs_waiting *self, uint32_t region, const struct core_regions_region *exec, struct slice path, const struct plan_value *list, struct core_eval_scope *scope, const struct instances_context_plan_value *context, struct core_regions_run *run, bool *out, struct trap *error);
// Keep a list that was rendered whole, so that the next turn can refresh it.
void gated_walk_tabs_waiting_hold(struct gated_walk_tabs_waiting *self, uint32_t region, struct slice path, struct plan_value list, size_t spent, struct core_tree_node_plan_value_list rows);
// ---- engine/core-regions/src/template.rs -------------------------------------------------------

// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
struct size_size_section_triple_option template_within_size_size_section_triple_option(struct enclosing_list frames, struct core_eval_scope *scope, struct size_size_section_triple_option (*f)(void *context, struct core_eval_scope *), void *context);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_bool_rows_failure_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, bool *out, struct rows_failure *error), void *context, bool *out, struct rows_failure *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_rows_patch_option_rows_failure_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct rows_patch_option *out, struct rows_failure *error), void *context, struct rows_patch_option *out, struct rows_failure *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_list_patch_rows_failure_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct list_patch *out, struct rows_failure *error), void *context, struct list_patch *out, struct rows_failure *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_realized_trap_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct realized *out, struct trap *error), void *context, struct realized *out, struct trap *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_rendered_child_trap_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct rendered_child *out, struct trap *error), void *context, struct rendered_child *out, struct trap *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_forest_pending_trap_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct forest_pending *out, struct trap *error), void *context, struct forest_pending *out, struct trap *error);
// Run `f` in the scope `frames` enclose, outermost first, over `scope`.
bool template_within_forest_window_core_tree_node_plan_value_list_pair_trap_result(struct enclosing_list frames, struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error), void *context, struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error);
// ---- exact-core-plan/out/catalog.rs ---

#define IMAGE_NODES (EXACT_CANVAS_IMAGES && (!EXACT_VECTORS || EXACT_VECTOR_IMAGES))
// ---- exact-core-plan/out/admission.rs ---

extern const struct slice_support_lower_pair_list SUPPORT;
extern const struct u16_list PROP_RULES;
#define UNLINKED_STYLES TEXT("grid_auto_flow\000backdrop_filter\000overscroll_behavior_x\000wrap_flow\000shape_outside\000shape_margin\000interpolate_size\000transform_box\000vector_effect\000visibility\000paint_order\000text_anchor\000dominant_baseline\000marker_start\000marker_mid\000marker_end\000mask_type\000flood_color\000flood_opacity\000lighting_color\000color_interpolation_filters\000mix_blend_mode\000isolation\000mask_image\000text_stroke_width\000text_stroke_color\000background_clip\000perspective\000perspective_origin\000backface_visibility\000symbol_value\000symbol_effect\000content_transition\000hover_effect\000smart_invert\000background_attachment\000user_select\000text_indent\000column_count\000column_width\000column_fill\000column_rule_width\000column_rule_style\000column_rule_color\000widows\000orphans\000break_before\000break_after\000break_inside\000dynamic_range_limit\000animation_trigger\000outline_style\000position_try_fallbacks\000press_color\000font_stretch\000font_variation_settings\000font_optical_sizing\000zoom\000vertical_align\000baseline_shift\000border_spacing\000font_variant_ligatures\000outline_width\000outline_color\000outline_offset\000tint_adjustment\000font_feature_settings\000translate_velocity\000view_timeline_name\000view_timeline_axis\000view_timeline_inset\000local_inset_top\000local_inset_right\000local_inset_bottom\000local_inset_left\000image_rendering\000inset_block_start\000inset_block_end\000content_visibility\000contain_intrinsic_height\000press_cursor\000")
extern const struct u16_list STYLE_RULES;
extern const struct u16_list NODE_RULES;
enum : uint16_t { VISIBILITY_ID = 120 };
#define VISIBILITY_KEY TEXT("style.visibility")
#if EXACT_NATIVE
uint8_t support_native_reader(uint16_t prop);
#endif
#define WEB_POSITION TEXT("fixed")
#define DELIVERY_CHECK TEXT("deliveryCheck")
#define DELIVERY_CHECK_KEY TEXT("command.deliveryCheck")
#define LIST_SELECTION TEXT("list.bind")
#define PAGE_ZOOM_COMMAND TEXT("setPageZoom")
#define ROOT_FONT_COMMAND TEXT("setRootFontSize")
#define ROOT_FONT_KEY TEXT("command.setRootFontSize")
extern const struct slice_list APPKIT_WHEEL_EVENTS;
extern const struct slice_support_lower_pair_list LIST_SUPPORT;
extern const struct slice_list MUTATION_WORK;
extern const struct u16_u8_pair_list SUPPORT_CARRIED;
extern const struct slice_list LOCALIZED;
extern const struct slice_list APPKIT_SELECTION;
enum : uint32_t { PLAIN_TEXT_NONE = 201326592 };
enum : uint32_t { SUPPORT_UNREAD_ROWS = 201328128 };
extern const struct slice_u16_u32_triple_list SUPPORT_UNREAD;
bool unread_content_visibility(struct slice key);
bool unread_contain_intrinsic_height(struct slice key);
bool unread_user_select(struct slice key);
bool unread_outline_style(struct slice key);
bool support_unread_key(uint32_t select, uint32_t rows, struct slice key);
bool support_unread_style(uint32_t rows, uint16_t style);
bool support_uikit_none(uint8_t node, uint16_t style);
extern const struct u16_u64_pair_list PROPERTY_GUARDS;
extern const struct u16_stdlib_pair_list SUPPORT_GUARD_CALLS;
// ---- exact-core-plan/out/catalog.rs ---

enum : uint64_t { KERNEL_DIGEST = 4698320947659090349ull };
extern const struct slice_list BASE_LENGTHS;
extern const struct u16_slice_pair_list NODES;
extern const struct u32_list HEADING_LEVEL;
extern const struct slice_list KEYBOARDS;
extern const struct slice_u32_pair_list ROLES;
extern const struct u16_u32_slice_triple_list STATES;
extern const struct u16_list FLAGS;
enum : uint32_t { CATALOG_VALUED = 32 };
extern const struct u16_list RANGE;
extern const struct u16_slice_pair_list CATALOG_PROPS;
extern const struct slice_list PAGE_TABLES;
void catalog_header(const struct plan *p, void (*visit)(void *context, struct slice), void *context);
void catalog_features(const struct plan *p, void (*visit)(void *context, struct slice, struct slice), void *context);
void catalog_module_features(const struct plan *p, const struct modules_row *r, void (*visit)(void *context, struct slice, struct slice), void *context);
// ---- engine/core-plan/src/../../../color/src/legacy.rs -----------------------------------------

struct u8_list_option computed_legacy_ascii_key(struct slice text, struct u8_list *buffer);
// A colour written without a function.
struct legacy_rgba8_option computed_legacy_simple(struct slice s);
extern const struct u8_list LEGACY_HEX;
struct legacy_rgba8_option computed_legacy_hex_color(struct slice hex);
extern const struct f64_list LEGACY_POW10;
// With at most 15 digits both operands of the division are exact in binary64.
struct f64_option computed_legacy_css_number(struct slice word);
// Split off an angle unit and return the numeric token and its scale in degrees.
struct slice_f64_pair_option computed_legacy_angle_unit(struct slice t);
struct arg_option computed_legacy_component(struct slice t);
// CSS's white space: a space, a tab or a newline, of which `\r` and `\f` are two (CSS Syntax 3
// §3.3, §4.2), not every Unicode space.
extern const struct scalar_list LEGACY_SPACE;
bool computed_legacy_is_css_space(uint8_t b);
struct slice computed_legacy_trim(struct slice s);
struct slice computed_legacy_trim_start(struct slice s);
// The words of `s` between CSS's white space.
struct slice_list computed_legacy_words(struct slice s);
// `a, b, c[, d]` or `a b c [/ d]`, plus whether comma-separated legacy syntax was used.
struct slice_x3_slice_option_bool_triple_option computed_legacy_args_kind(struct slice body);
struct f64_bool_pair_option computed_legacy_alpha_arg(struct slice_option t);
uint8_t computed_legacy_channel(double v);
// The 8-bit colour and the colour as written.
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option legacy_function(struct slice name, struct slice body);
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option computed_legacy_function_key(struct u8_list name, struct slice body, bool computed);
double computed_legacy_degrees(double h);
struct f64_f64_f64_triple computed_legacy_hsl(double h, double s, double l);
struct f64_f64_f64_triple computed_legacy_hwb(double h, double w, double b);
// ---- engine/core-plan/src/../../../color/src/named.rs ------------------------------------------

// Sorted by name for a binary search.
extern const struct slice_u8_x3_pair_list CORE_PLAN_NAMED_NAMED;
extern const struct u8_u8_pair_list NAMED_LETTER_BOUNDS;
// The colour a CSS colour keyword names.
struct u8_x3_option legacy_named_named(struct slice text);
// ---- engine/core-plan/src/../../../modules/packages/clipboard/src/identity.rs ------------------

#define CLIPBOARD_IDENTITY_PACKAGE_ID TEXT("@exact/clipboard")
#define CLIPBOARD_IDENTITY_CORE TEXT("core")
// The slice of `writeUrl`.
#define CLIPBOARD_IDENTITY_LINK TEXT("link")
// The slice of `clipboardKinds`.
#define CLIPBOARD_IDENTITY_KINDS TEXT("kinds")
// The slice of the call that finds an address without reading the clipboard.
#define CLIPBOARD_IDENTITY_DETECT TEXT("detect")
#define CLIPBOARD_IDENTITY_READ_TEXT TEXT("readText")
#define CLIPBOARD_IDENTITY_HAS_WEB_URL TEXT("hasProbableWebURL")
#define CLIPBOARD_IDENTITY_WRITE_TEXT TEXT("writeText")
#define CLIPBOARD_IDENTITY_WRITE_HTML TEXT("writeHtml")
#define CLIPBOARD_IDENTITY_WRITE_URL TEXT("writeUrl")
#define CLIPBOARD_IDENTITY_CHANGES TEXT("clipboardKinds")
#define CLIPBOARD_IDENTITY_SENSITIVE TEXT("sensitive")
#define CLIPBOARD_IDENTITY_EXPIRES_IN TEXT("expiresIn")
// The code of a write that Android cannot hand to the system.
#define CLIPBOARD_IDENTITY_TOO_LARGE TEXT("TooLarge")
// ---- engine/core-plan/src/admission_support.rs -------------------------------------------------

// A refused boot's detail: a solver's refusal by its public name, which the host maps to its fix,
// and any other by its verdict.
struct slice admission_support_boot_refused(struct core_verdict e);
// A resource or fetch declaration needs a work book independently of action bodies.
bool admission_support_needs_data(const struct plan *plan);
// The work book is also needed when a decoded action sends to an app source.
bool admission_support_uses_data(const struct plan *plan, struct slice_size_map used);
// Link transport diagnostics only for plans that inspect failure records.
bool admission_support_needs_failure_records(const struct plan *plan, struct slice_size_map used);
// The unsupported keys, with the repair for a product's list selection.
bool admission_support_require_supported(const struct vm_admission *admission, struct slice *error);
bool admission_support_inspect_selected(struct plan_view input, struct support_lower_option (*lookup)(void *context, struct slice), void *lookup_context, enum admission_host host, struct code_scan *scan, struct core_plan_links links, void (*site)(void *context, struct admission_site, struct slice), void *site_context, struct vm_admission *out, struct slice *error);
void admission_support_check_derives(const struct plan *p, struct code_scan *scan, struct u8_list (*code_at)(void *context, struct plan_code), void *code_at_context, void (*record)(void *context, struct slice, size_t), void *record_context);
// ---- engine/core-plan/src/atoms.rs -------------------------------------------------------------

// A product with no declaration of its own.
extern const struct atom_link ATOM_LINK_NONE;
#if EXACT_INLINE_ATOMS
// The bound list of `AtomFace` records as the named JSON the Markdown reader takes. Empty fields
// are left out: the reader gives them their defaults. `None` where the value is not such a list.
struct slice_option atoms_faces_json(const struct plan_value *value);
#endif
// ---- engine/core-plan/src/authored.rs ----------------------------------------------------------

#if !EXACT_CORE_PRODUCT
// The column that carries `visibility` in an authored test. Style ordinals share their numbers
// with properties, so the high bit keeps the two apart.
enum : uint16_t { VISIBILITY_COLUMN = 32888 };
// The columns that mark each style of a node whose present value the core cannot read.
enum : uint16_t { AUTHORED_UNREAD = 16384 };
extern const struct support_lower VISIBILITY;
// A construct that asks a host to paint, measure, play or show something. A malformed plan, a
// provider that these links lack and a list the core cannot mount are refused.
bool authored_inert(struct slice key);
// Finish the write of a style. A value that the core cannot read clears and marks it.
bool authored_settle(const struct column_link *columns, struct core_turn *turn, struct slot_id_properties_field_u16_triple arg2, struct unit_core_fault_result written, bool (*clear)(void *context, struct core_turn *, struct core_fault *error), void *context, struct core_fault *error);
// Write a field of a repeated row or an arm. `write` clears it when its last argument is set.
bool authored_write_row(const struct plan *plan, const struct column_link *columns, struct core_turn *turn, struct slot_id_properties_field_pair arg3, bool (*write)(void *context, struct core_turn *, bool, struct core_fault *error), void *context, struct core_fault *error);
bool lenient_publish(const struct lenient *self, const struct plan_value *value, struct style_write write, struct core_fault *error);
// Whether these links run an authored test that ignores what only a host does.
bool core_plan_links_authored(const struct core_plan_links *self);
void core_plan_links_drop_inert(const struct core_plan_links *self, struct vm_admission *admission);
#endif
// ---- engine/core-plan/src/baked.rs -------------------------------------------------------------

struct style_site_lookup core_plan_links_sheet_headers(struct core_plan_links self, const struct plan *p, enum admission_host host);
struct style_site_lookup baked_sheet_headers(struct operands *styles);
struct style_site_lookup baked_mounted_sheet_headers(struct baked_mounted *self);
struct paint_rows *baked_mounted_operands_paint(struct baked_mounted *self);
struct paint_rows *baked_mounted_paint_mut(struct baked_mounted *self);
struct literal_baked *baked_mounted_values(struct baked_mounted *self);
struct u32_bindings_row_pair_option baked_style_binding(const struct plan *plan, struct bindings_range range, struct style_prop_id prop, bool written);
#if !EXACT_CORE_PRODUCT
bool baked_mounted_contains_fixed(struct baked_mounted *self, uint32_t declaration);
#endif
struct value_style_value_option baked_mounted_get(struct baked_mounted *self, struct u32_option node, struct style_prop_id prop, bool written, struct literal_literal value);
bool baked_mounted_clears(struct baked_mounted *self, struct u32_option node, struct style_prop_id prop, bool written, struct literal_literal value);
struct u32_option baked_mounted_baked_paint(struct baked_mounted *self, uint32_t declaration, uint16_t ordinal, struct literal_literal value);
struct operands *baked_mount_operands(struct plan *p, struct core_plan_links links, bool stateful);
struct slice baked_word(struct style_prop_id p, struct slice s);
struct value_style_value_option baked_values_get(const struct baked_values *self, struct u32_option arg1, struct style_prop_id p, bool written, struct literal_literal value);
bool baked_values_clears(const struct baked_values *self, struct u32_option arg1, struct style_prop_id prop, bool written, struct literal_literal value);
struct u32_option baked_values_paint(const struct baked_values *self, uint32_t arg1, uint16_t arg2, struct literal_literal arg3);
struct style_value_reader baked_row_literals(void);
struct value_style_value_option baked_scalar(struct style_prop_id p, const struct plan_value *v, const struct named_named *names);
struct slice_option baked_table_clear(const struct plan_value *v);
// A theme can replace even a clear keyword before the row sees it.
bool baked_scalar_clear(const struct plan *p, struct slice_option word);
// The table entry a mounted row needs in addition to the scalar parser of a product whose style
// unit holds `names`.
struct value_style_value_option baked_selected_in(struct style_prop_id p, const struct plan_value *v, const struct computed_declaration *declaration, const struct named_named *names);
bool baked_region_value(const struct plan *p, struct bindings_row b, struct style_prop_id prop, const struct plan_value *v, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles);
bool baked_values_store(struct baked_values *self, struct style_prop_id_bool_pair key, const struct plan_value *value, struct value_style_value_option typed);
struct literal_baked *baked_prepare(const struct plan *p, struct core_plan_links links);
// Prepare mounted values with the same guard and display proofs as the binder.
struct literal_baked *baked_prepare_with(const struct plan *p, struct core_plan_links links);
// Prepare mounted values with the same guard and display proofs as the binder.
struct literal_baked *baked_prepare_with_0(const struct plan *p, struct core_plan_links links);
// ---- engine/core-plan/src/catalog.rs -----------------------------------------------------------

// A schema row and its enum value form one admission key.
struct slice catalog_qualified(struct slice prefix, struct slice value);
struct slice_option catalog_name(struct u16_slice_pair_list rows, uint16_t id);
// Whether this host checks the call as a separate text export overload of `saveFile`.
bool admission_host_is_text_export(enum admission_host self, const struct plan *plan, struct slice name, uint64_t arity);
bool admission_host_counts_text_export(enum admission_host self, const struct plan *plan, struct bool_option *required);
bool admission_host_supports_clipboard(enum admission_host self);
// Whether this host shows a press on the element itself and on the children it names.
bool admission_host_plays_press(enum admission_host self);
bool admission_host_uikit_viewport(enum admission_host self, struct metrics_column_option column);
enum admission_host admission_host_presenter(enum admission_host self);
extern const enum admission_host ADMISSION_HOST_CURRENT;
// ---- engine/core-plan/src/code.rs --------------------------------------------------------------

bool code_any_instruction(const struct plan *plan, bool (*pred)(void *context, struct bytecode_instruction), void *context);
bool code_action_command(const struct plan *plan, uint32_t id, bool (*matches)(void *context, struct slice, uint64_t), void *context);
bool code_non_key_stop(const struct plan *plan);
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
// A scalar shortcut owns the key unless its action controls event handling. A detailed handler
// can pass an unhandled key to its parent.
struct u32_set code_bubbling_keys(const struct plan *plan);
#endif
// Distinct action bodies that native hosts can invoke. Contract inlines calls between actions.
// Component action arguments retain their target row.
struct u32_list code_native_action_entries(const struct plan *plan);
bool code_text_export(struct slice name, uint64_t n);
// Only a callable text overload needs a native save panel.
bool code_text_export_required(const struct plan *plan);
// The native writer implements only the SDK's unit effect taking { text: string }.
bool code_clipboard_module(const struct plan *plan, const struct modules_row *row);
// Resolve the operation by its declaration, including an imported alias.
bool code_clipboard_command(const struct plan *plan, struct slice name);
// Whether a clipboard write can be committed by this product.
bool code_clipboard_writer_required(const struct plan *plan);
// An unused action can declare a write without granting the host a writer.
bool code_admit_clipboard(const struct plan *plan, struct clipboard_site site, bool linked, struct bool_option *required);
struct code_value_option code_scan_scalar(struct u8_list bytes);
struct bytecode_instruction_list code_scan_instructions(struct u8_list bytes);
void code_scan_walk(struct code_scan *self, struct u8_list bytes, void (*f)(void *context, struct bytecode_instruction), void *context);
bool code_scan_literal(struct code_scan *self, struct u8_list bytes, struct code_value *out, struct expression_error *error);
// Rank settled roots once. A successor only enters the queue after every referenced derive has
// had a chance to propagate its changed value. The same scan identifies families whose join can
// wait for a derive or resource.
bool code_derive_order(const struct plan *p, bool track_joins, struct size_list_size_list_pair *out, struct slice *error);
enum : size_t { MAX_CHOICE_DEPTH = 32 };
struct plan_value_option domain_literal(const struct plan *p, enum opcode op, uint64_t arg);
struct u64_opcode_u64_triple_list_u64_pair_option domain_decode(struct u8_list code);
bool domain_display(struct bindings_row b);
bool domain_regional(const struct plan *p, bool (*matches)(void *context, struct bindings_row), void *context);
struct plan_value_x2_option domain_optional_display(const struct plan *p, struct bindings_row b, struct u64_opcode_u64_triple_list steps, uint64_t ret);
bool domain_local_display_guard(const struct plan *p, struct bindings_row b);
// The literals that can be the result, whatever the conditions between them compute. A result of
// any other kind has no such list.
struct plan_value_list_option domain_result_literals(const struct plan *p, struct plan_code result);
// Whether some text literal that can be the result passes the test.
bool domain_result_has(const struct plan *p, struct plan_code result, bool (*test)(void *context, struct slice), void *context);
// Each literal that can be the result, and `None` for a result of any other kind. The initial
// value of a state slot stands beside its `None`.
struct plan_value_option_list domain_results(const struct plan *p, struct plan_code result);
struct plan_code_option domain_alternative_body(const struct plan *p, uint32_t id);
bool domain_branch(uint32_t select, const struct plan *p, struct bindings_row row, struct u64_opcode_u64_triple_list steps, uint64_t join, struct plan_value_list *values, struct u64_size_pair_set *seen, size_t depth);
struct plan_code_option domain_value_expr(const struct plan *p, struct bindings_row b);
bool domain_values(uint32_t select, const struct plan *p, struct bindings_row b, struct u32_option nested_slot, bool allow_identical_arms, bool strict_slots, bool (*add)(void *context, struct plan_value), void *context);
bool domain_external_slot(const struct plan *p, uint32_t slot);
struct plan_code_u32_option_pair_option code_settled_expr(const struct plan *p, struct bindings_row b, bool root);
// A length can read one root slot or choose literals with a root Boolean. The closed value scan
// checks the guard type and both jump targets.
bool code_offset_values(const struct plan *p, struct bindings_row b, bool terminal, bool (*accept)(void *context, const struct plan_value *), void *context);
// Both literal arms of a slot test in the binding or its settled derive, with their string
// offsets. Admission prepares the arms with `guarded_values`.
struct u32_option_u32_slice_pair_x2_pair_option code_string_choice(const struct plan *p, struct bindings_row b);
struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option code_tested_strings(const struct plan *p, struct bindings_row b);
bool code_closed_values(const struct plan *p, struct bindings_row b, bool (*add)(void *context, struct plan_value), void *context);
bool code_template_step(struct code_template *self, const struct plan *p, enum opcode op, uint64_t arg);
struct plan_value_option code_template_result(struct u8_list code, const struct plan *p);
struct plan_value_option code_fixed_template(const struct plan *p, struct bindings_row b);
struct plan_value_bool_pair_list_bool_pair_option line_heights_choices(const struct plan *p, struct bindings_row b);
// `closed_values` with the selected guard calls and display option matches.
bool code_guarded_values(uint32_t select, const struct plan *p, struct bindings_row b, bool (*add)(void *context, struct plan_value), void *context);
// Local to rotation checks, independent of the product's property mask.
enum : uint32_t { VIEWPORT_GUARD = 1 };
// Return the call only when the binding's style admits it in the guards table.
struct stdlib_option code_guard_call(struct bindings_row b, enum opcode op, uint64_t function);
// Returns the direct static literal `exact_plan::Value` of a binding expression (matching
// `translate::Binding` / `BoxStyle::inspect`), or `None` for computed expressions.
struct plan_value_option code_binding_literal_value(const struct plan *p, struct bindings_row b);
// Visits every closed `exact_plan::Value` outcome a binding can produce (following `LoadDerive`
// and `LoadSlot`), or returns `None` when the expression is open or backed by
// persisted/late/mutated/host-supplied state (`P13`).
bool code_binding_closed_values(const struct plan *p, struct bindings_row b, bool (*add)(void *context, struct plan_value), void *context);
// Like `binding_closed_values`, with the selected guard calls. Border admission requires distinct
// conditional results when proving a side has its own colour.
bool code_binding_closed_values_with(uint32_t select, const struct plan *p, struct bindings_row b, bool allow_identical_arms, bool (*add)(void *context, struct plan_value), void *context);
// An authored press action or link can turn a label into a press target.
bool code_has_press_action(const struct plan *plan, const struct nodes_row *node);
bool code_selected_press_cue(const struct plan *p, struct bindings_row b, uint32_t mask);
// Visits the known strings and returns whether they exhaust the possible words.
bool code_closed_words(const struct plan *p, struct bindings_row b, void (*word)(void *context, struct slice), void *context);
// Visits the known strings and returns whether every possible value is a string.
//
// Unlike `closed_words`, `none`, booleans, and numbers fail closed (`false`).
bool code_closed_string_words(const struct plan *p, struct bindings_row b, void (*word)(void *context, struct slice), void *context);
// A numeric value coerces to text in a string column and cannot name a native keyword.
bool code_word_domain(bool reject_numbers, const struct plan *p, struct bindings_row b, bool (*valid)(void *context, struct slice), void *context);
// ---- engine/core-plan/src/code/domain/keywords.rs ----------------------------------------------

bool keywords_escapes(struct u64_opcode_u64_triple_list steps, uint64_t end);
struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option keywords_arms(struct u64_opcode_u64_triple_list steps, uint64_t ret);
struct u64_opcode_u64_triple_list_plan_value_x2_pair_option keywords_matched(const struct plan *p, struct u64_opcode_u64_triple_list steps, uint64_t ret);
bool keywords_stores(const struct plan *p, struct bindings_row b, uint32_t slot, struct u8_list code, bool (*add)(void *context, struct plan_value), void *context);
// ---- engine/core-plan/src/code/heights.rs ------------------------------------------------------

struct writers writers_new(const struct plan *p, uint32_t slot);
bool writers_includes(struct writers *self, const struct actions_row *action);
struct writer_use_option line_heights_writer_use(const struct plan *p, struct bindings_row b);
struct plan_value_bool_pair_list_bool_pair_option heights_open(const struct plan *p, struct bindings_row b);
bool heights_reads_charge(struct heights_reads *self, size_t n);
struct plan_value_bool_pair_list *heights_reads_resolve(struct heights_reads *self, const struct plan *p, struct core_plan_heights_input input);
struct plan_value_bool_pair_list *heights_reads_load(struct heights_reads *self, const struct plan *p, bool slot, uint32_t id);
struct plan_value_bool_pair_list_option heights_reads_body(struct heights_reads *self, const struct plan *p, struct plan_code code, struct u32_option writer);
// ---- engine/core-plan/src/code/scalar.rs -------------------------------------------------------

struct type_kind_option code_scalar_choice(uint32_t select, bool filter, uint8_t rows, const struct plan *p, struct u32_option arm, struct bindings_row b, const struct display_scope *scope, bool calls, enum expression mode);
struct type_kind_option scalar_choice_false_0_false_1(const struct plan *p, struct u32_option arm, struct bindings_row b, const struct display_scope *scope, bool calls, enum expression mode);
bool scalar_boolean_choice(const struct plan *p, struct u32_option arm, struct bindings_row b);
bool scalar_boolean_choice_false(const struct plan *p, struct u32_option arm, struct bindings_row b);
bool scalar_filter_choice(const struct display_scope *scope, struct u32_option arm, struct bindings_row b);
bool code_scalar_scalar_choice(const struct plan *p, struct u32_option arm, struct bindings_row b, bool calls, bool degrees);
struct type_kind_detail_pair_option scalar_result(uint32_t select, bool filter, uint8_t rows, const struct plan *plan, struct bindings_row binding, struct scalar_body arg2, struct scalar_checked *checked, struct stack_types *types, struct resume *resume);
struct type_kind_detail_pair_option scalar_result_false_0_false_1(const struct plan *plan, struct bindings_row binding, struct scalar_body arg2, struct scalar_checked *checked, struct stack_types *types, struct resume *resume);
// ---- engine/core-plan/src/code_wheel.rs --------------------------------------------------------

// A wheel veto must be known before AppKit starts native scrolling. A branch before the command
// requires a decision the host cannot make locally.
struct bool_option wheel_consumption(const struct plan *plan, uint32_t id);
bool wheel_conditional_wheel_veto(const struct plan *plan, enum admission_host host, struct slice key);
// ---- engine/core-plan/src/columns.rs -----------------------------------------------------------

bool column_link_authored(const struct column_link *self);
bool column_link_lenient(const struct column_link *self);
extern const struct column_link COLUMNS_COLUMNS;
#if EXACT_FIELD_DECORATIONS
struct slice_option columns_decoration_json(const struct plan_value *record);
#endif
// A binding's value as the operand a column's rule reads: a boolean, a number, a string, or a
// value that is none of them and so of no column's kind.
bool columns_publish(const struct columns_link *store, struct core_turn *turn, struct slot_id id, uint16_t column, enum columns_kind kind, const struct plan_value *value, bool *out, struct core_fault *error);
uint32_t columns_flags(const struct properties_properties *properties, uint32_t flags, struct u32_x2 arg2);
struct u32_u32_pair columns_state(const struct properties_properties *properties);
// The column kind for a property, including selected screen requests.
struct columns_kind_option columns_carried_kind(uint16_t prop);
// A range or a stepper publishes a form-control row even when all its bounds are implicit.
bool columns_needs_columns(const struct plan *p);
// The column the link carries a binding's property as.
struct support_lower_option columns_column(struct bindings_row b, const struct column_link *columns);
// A binding's lowering: its row in the admission table, else its column.
struct support_lower_option columns_rule_of(struct bindings_row b, const struct column_link *columns);
void columns_admit(const struct plan *p, struct vm_admission *a);
// The column link for a plan with a navigation tab's panel, which the panel link
// (`crate::TAB_REGIONS`) makes at its tab's first selection: the panel is admitted.
extern const struct column_link TAB_COLUMNS;
// This link for a host that shows a button with `-exact-menu="status"` outside each of its
// windows.
struct column_link column_link_with_status_items(struct column_link self);
// As `COLUMNS` admits, with the panels admitted whose contents are the one arm the expansion
// makes of a literal role's; any other panel is refused, whatever the plan carries, since the
// panel link is what would run it.
void columns_admit_tabbed(const struct plan *p, struct vm_admission *a);
// ---- engine/core-plan/src/computed.rs ----------------------------------------------------------

extern const struct line_heights LINE_HEIGHTS_FIXED;
struct line_heights line_heights_with_theme(struct computed_declaration_option (*reader)(const struct plan *, struct bindings_row, const struct plan_value *));
extern const struct line_heights LINE_HEIGHTS_THEMED;
struct slice_option style_unit_missing_environment(const struct style_unit *self, struct style_prop_id prop, struct value_style_value value);
struct bound_style *style_unit_prepare(const struct style_unit *self, const struct plan *p, struct bindings_row b, bool paint, struct computed_mounted_option at, struct metrics_column_option column);
struct computed_declaration_option style_unit_reader(const struct style_unit *self, struct metrics_column_option column, const struct plan *arg2, struct bindings_row arg3, const struct plan_value *arg4);
struct bound_style *style_unit_region_height(const struct style_unit *self, const struct plan *p, struct bindings_row b, struct metrics_column_option column);
struct bound_style *style_unit_prepare_height(const struct style_unit *self, const struct plan *p, struct bindings_row b, struct metrics_column_option column, bool regional);
bool computed_inline_guard_calls(const struct plan *p, struct bindings_row b);
// Whether an open (unbounded) runtime style expression can be parsed dynamically by the dynamic
// style link (`exact_core_link::parse_style`). Display, overflow, grid templates, and shorthand
// keep closed admission so layout solver selection stays exact.
bool computed_open_style_supported(struct style_prop_id p);
struct bound_style *computed_dynamic_style(const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct style_prop_id property, struct u16_bool_pair_option tracked);
// A branch may skip the last instruction. A short literal suffix may complete a unit begun in the
// variable part of a concatenation. An empty unit matches every text suffix. Only numeric results
// rule it out.
bool computed_may_return_unit(const struct plan *plan, struct bindings_row binding, struct slice unit);
struct slice_option computed_strip_unit(struct slice token, struct slice expected);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
// The numbers of a computed `stroke-dasharray`, as many dashes as gaps, one space apart. `None`
// is a solid stroke: `none`, lengths that add up to 0, and a list that CSS refuses.
struct slice_option computed_dashes(struct slice css);
#endif
// A direct binding can name a scalar that row mounting resolves through the theme.
struct computed_declaration_option computed_themed_line_height(const struct plan *p, struct bindings_row arg1, const struct plan_value *value);
// Read live lengths and percentages, numeric factors, normal and inherited clears. The caller
// tries exact linked declarations before using this reader.
struct computed_declaration_option computed_open_line_height(const struct plan_value *value);
struct f32_option computed_parse_pixel_length_open(struct slice token);
struct f32_x2_f32_x2_f32_triple_option computed_parse_translate_parts_open(struct slice text);
struct u32_option computed_srgb(struct slice s);
struct value_style_value_option computed_open_colour(struct slice s);
// A CSS colour in sRGB, or a `light-dark()` pair of them, as its light and dark values.
struct u32_x2_option computed_colour_text(struct slice text);
// Read an open style or paint binding with all supported scalar forms.
struct computed_declaration_option computed_parse_scalar_open(const struct plan *p, struct bindings_row b, const struct plan_value *value);
// An open binding can receive a token name that has no generated guard.
struct computed_declaration_option computed_parse_scalar_open_with_numbers(const struct plan *p, struct bindings_row b, const struct plan_value *value);
// Generated products link the sRGB reader only for an open colour binding.
struct computed_declaration_option computed_parse_scalar_open_with(const struct plan *p, struct bindings_row b, const struct plan_value *value);
struct u32_x2_option computed_colour_pair(struct value_style_value colour);
// An empty value or a CSS-wide keyword that resets the property, or one of `also`.
bool computed_css_wide(struct slice raw, struct slice_list also);
// A written family reset keeps the parent’s face across a native control boundary.
bool computed_inherits_family(struct bindings_row b, struct slice raw);
// Leave functions such as `light-dark(…)` intact when splitting shadow layers and tokens.
struct slice_list computed_split_top(struct slice raw, bool (*sep)(void *context, uint32_t), void *context);
// A changed border, gesture-target height or SVG dimension can leave the frame unchanged. Its
// selected scalar also belongs to the immutable host row used to decide whether to publish side
// rows. Admission binds every width and height of the plan without a node, and must not search
// the plan for each.
struct bound_style *computed_bind_painted_style(const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_mounted_option at);
bool dynamic_style_callback_publish(const struct dynamic_style_callback *self, const struct plan_value *value, struct style_write write, struct core_fault *error);
bool alternatives_get(const struct alternatives *self, const struct plan_value *value, const struct computed_declaration **out, struct core_fault *error);
bool border_binding_publish(const struct border_binding *self, const struct plan_value *value, struct style_write write, struct core_fault *error);
bool alternatives_publish(const struct alternatives *self, const struct plan_value *value, struct style_write write, struct core_fault *error);
// The declaration as each mode has it. What a host can draw or must link depends on all of them,
// so a check reads a declaration through this.
struct computed_declaration_list computed_declaration_in_modes(const struct computed_declaration *self);
// Box values an open binding can parse. Precomputed choices exclude letter spacing and add
// display and horizontal overflow.
bool computed_declaration_supports_box_value(struct style_prop_id p);
bool computed_declaration_publish(const struct computed_declaration *self, struct style_write *write, struct core_fault *error);
bool alternatives_insert(struct alternatives *self, struct plan_value v, struct computed_declaration d);
struct alternatives_option computed_alternatives(uint32_t select, const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row, const struct plan_value *), void *context);
// `forms` with the selected guard calls and display option matches.
struct plan_value_computed_declaration_pair_list_option computed_guarded_forms(uint32_t select, const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row, const struct plan_value *), void *context);
// Flex and grid roots used by a generated layout driver and required at admission.
struct bool_bool_pair computed_solvers(const struct plan *p);
struct bool_bool_pair computed_declared_solvers(const struct plan *p);
// The typed literal a generated style link answers for, including numeric paint rows.
struct plan_value_option computed_literal_value(const struct plan *p, struct bindings_row b);
struct plan_value_option computed_scalar_value(const struct plan *p, struct plan_code expr);
// ---- engine/core-plan/src/dials.rs -------------------------------------------------------------

// The most stops that a scene's ramp holds.
enum : size_t { MAX_RAMP = 16 };
// None while the session has no value for the dial.
struct wide_option dials_dial_at(const struct dials_dial *self, struct u64_list values);
struct u8_list dials_dialed_dials(const struct dials_dialed *self);
uint8_t dials_dialed_set(const struct dials_dialed *self);
bool dials_dialed_follows(const struct dials_dialed *self, bool (*changed)(void *context, uint8_t), void *context);
// `declaration` with each colour that follows a dial computed at these values.
struct computed_declaration dials_dialed_fill(const struct dials_dialed *self, const struct computed_declaration *declaration, struct u64_list values);
struct u32_x2_list_option ramp_at(const struct ramp *self, struct u64_list values);
// Whether the paint of `field` can hold a colour.
bool dials_has_colour(struct paint_field field);
// Visit each colour of a declaration, light before dark, in an order that depends only on its
// shape. `Dialed::ramps` has the stops of a gradient, whose samples are mixed from them.
void dials_colours(struct computed_declaration *declaration, void (*visit)(void *context, uint32_t *), void *context);
// None for a design without a dial.
struct inks *inks_of(const struct plan *p, const struct core_plan_links *links);
struct inks inks_read(const struct plan *p, const struct core_plan_links *links, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
// Give `modes` the colours at the values of its dials, and tell which tokens changed.
struct u16_list inks_fill(const struct inks *self, struct modes *modes, bool (*changed)(void *context, uint8_t), void *context);
// Empty on a host that draws no look under a pointer.
struct u32_u8_map dials_hovers(const struct plan *p, const struct core_plan_links *links);
// The defaults of the dials.
struct u64_list dials_initial(const struct plan *p);
// Bring the dials of a turn to the values that its state has settled at.
bool dials_stage(const struct plan *p, struct core_turn *turn, const struct inks *inks, struct paint_rows *paint, struct f64_option (*value)(void *context, uint32_t), void *context, struct core_fault *error);
// The declarations that a step can paint anew, by the slot of a node that mounts once, or by the
// declaration of a repeated one.
struct dial_reader dials_readers(const struct plan *p, const struct core_plan_links *links, struct paint_rows *paint, struct u32_list order);
// Bring the paint to the values that a finished turn shows. A refused one leaves both.
void dials_refill(struct operands *styles, const struct core_session *core);
// ---- engine/core-plan/src/dials/hovers.rs ------------------------------------------------------

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// Each declaration with the dials that its look reads. A text colour also reaches what is inside
// the element and has none of its own.
struct u32_u8_map hovers_of(const struct plan *p, const struct looks *looks);
// The declarations directly inside each one, in any mount of them. A component's outermost box is
// inside each element that uses it, and what fills a slot is inside the element around the slot.
struct u32_u32_list_map hovers_inside(const struct plan *p);
#endif
// ---- engine/core-plan/src/display_scope.rs -----------------------------------------------------

struct u32_option_list *display_scope_group_u32_option(struct key_table_u32_option_list *lists, uint32_t key);
struct u32_option_plan_code_bool_triple_list *display_scope_group_u32_option_plan_code_bool_triple(struct key_table_u32_option_plan_code_bool_triple_list *lists, uint32_t key);
struct bool_u32_option_u32_option_list_triple_option fill_callers_caller(const struct fill_callers *self, uint32_t id);
void fill_callers_add(struct fill_callers *self, const struct plan *p, uint32_t fill, struct u32_option caller);
bool display_scope_guard_frames(bool shared, const struct plan *p, const struct fill_callers *fills, struct u32_option arm, bool (*target)(void *context, uint32_t, size_t), void *target_context, bool (*accepts)(void *context, uint32_t, bool), void *accepts_context);
bool display_scope_guard_in_scope(const struct plan *p, struct u32_option arm, uint32_t owner);
// Root slots finish late initialization after the first derive pass and before mount.
struct u32_option display_scope_guard_slot(bool components, const struct plan *p, struct u32_option arm, uint32_t id, bool mounted);
bool display_scope_reads_at_use(const struct plan *p, const struct derives_row *row);
struct u32_option display_scope_input_type(bool components, const struct plan *p, struct u32_option arm, enum opcode op, uint32_t id, bool rotation, bool mounted);
const struct regions_row *display_scope_guard_payload(bool shared, const struct plan *p, const struct callers *callers, struct u32_option arm, size_t depth, enum opcode op);
const struct regions_row *display_scope_guard_payload_false(bool shared, const struct plan *p, const struct callers *callers, struct u32_option arm, size_t depth, enum opcode op);
enum : uint8_t { UNAVAILABLE = 4 };
bool callers_unframed(const struct callers *self, uint32_t owner);
struct callers display_scope_caller_inputs(const struct plan *p);
// ROWS selects no row reads (0), items, payloads and direct list indices (1), or computed lists
// and constructed component inputs as well (2).
bool display_scope_style_in_scope(struct display_scope *scope, const struct nodes_row *node, struct bindings_row binding);
// A display-only product has no filter condition reader.
bool display_scope_display_in_scope(struct display_scope *scope, const struct nodes_row *node, struct bindings_row binding);
// A binding reads in its node's frame. A derive reads in its own frame, even when the node that
// uses it is deeper in the tree.
bool display_scope_inputs_in_scope(struct display_scope *scope, const struct nodes_row *node, struct bindings_row binding);
struct display_scope display_scope_new(const struct plan *plan, struct size_list order);
const struct callers *display_scope_callers(const struct display_scope *self);
const struct callers *display_scope_callers_false(const struct display_scope *self);
bool display_scope_available(const struct display_scope *self, struct u32_option arm, struct plan_code expr);
uint8_t display_scope_reads(const struct display_scope *self, struct u32_option arm, struct plan_code expr, struct u8_list resolved, const struct callers *callers);
// ---- engine/core-plan/src/field.rs -------------------------------------------------------------

// Publish a bound field's value on a node. A value of another kind refuses its own write and
// nothing else: the property is unset, as the current engine unsets it, and the journal given has
// its line. A carried column is written by the columns' link, which only a product whose plan
// sets one gives, and its line is read from the turn's writes.
bool field_publish(const struct plan *plan, const struct column_link *columns, struct properties_field field, struct core_turn *turn, struct scene_names_names *names, struct slot_id id, const struct plan_value *value, struct slice_list *journal, struct core_fault *error);
bool field_whole(const struct plan_value *value);
// Whether a literal level is one the scene's row holds.
bool field_valid_level(double n);
// Identify the authored field without disclosing the runtime value.
struct slice field_style_refusal(const struct plan *plan, uint32_t binding);
// Each row uses the same selected publisher and the same column store as its parent.
bool field_repeated(const struct plan *plan, const struct column_link *columns, struct operands *styles, const struct session_theme *theme, const struct description_margins *descriptions, struct u32_option *refused, struct properties_field arg6, struct core_turn *arg7, struct slot_id arg8, const struct plan_value *arg9, struct core_fault *error);
bool field_unreadable(struct properties_field field, struct unit_core_fault_result result);
// ---- engine/core-plan/src/gradients.rs ---------------------------------------------------------

// Whether this build holds radial gradients and more than one layer.
#define GRADIENTS_LAYERS true
struct linear_fill linear_fill_linear(struct u32_x2 axis, bool corner, struct u32_x2_list_x2 ramps);
// A radial gradient, in a build with `LAYERS`.
struct linear_fill_option linear_fill_radial(struct radial shape, struct u32_x2_list_x2 ramps);
// This layer below `above`, in a build with `LAYERS`.
struct linear_fill_option linear_fill_below(struct linear_fill self, struct linear_fill_list above);
// The ending shape, unless the gradient is linear.
struct radial_option linear_fill_shape(const struct linear_fill *self);
// The layers painted over this one, in paint order.
struct linear_fill_list linear_fill_above(const struct linear_fill *self);
// This layer at zero, then those above it.
struct linear_fill *linear_fill_layer_mut(struct linear_fill *self, size_t index);
// Whether one linear gradient cannot paint this background.
bool linear_fill_layered(const struct linear_fill *self);
// Whether a value of this `background-image` needs `LAYERS`. Admission and linking take a slot's
// authored values even where the host can supply another, so this does too.
bool gradients_paints_layers(const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
// ---- engine/core-plan/src/icons.rs -------------------------------------------------------------

struct slice icons_text(const struct plan *plan, struct str_id id);
struct slice_option icons_resolve_source(const struct plan *plan, struct slice source);
// ---- engine/core-plan/src/inspection.rs --------------------------------------------------------

enum : size_t { INSPECTION_PAGE = 65536 };
bool inspection_inspect_rows(const struct plan *p, struct support_lower_option (*lookup)(void *context, struct slice), void *lookup_context, enum admission_host target, struct code_scan *scan, struct core_plan_links links, void (*site)(void *context, struct admission_site, struct slice), void *site_context, struct vm_admission *out, struct slice *error);
// ---- engine/core-plan/src/inspection/census.rs -------------------------------------------------

// Returns how often the plan uses each body of code. `pooled` says that `code_at` reads from one
// block and does not copy.
struct key_table_size census_count(const struct plan *p, struct core_plan_links links, enum admission_host host, struct code_scan *scan, struct bool_code_bytes_reader_pair arg4, void (*site)(void *context, struct admission_site, struct slice), void *site_context, void (*record)(void *context, struct slice, size_t), void *record_context);
// ---- engine/core-plan/src/inspection/events.rs -------------------------------------------------

void events_inspect(const struct plan *p, struct core_plan_links links, void (*record)(void *context, struct slice, size_t), void *context);
// ---- engine/core-plan/src/inspection/literals.rs -----------------------------------------------

// Reads the value into `c`, and reports what the product does not link for it.
void literals_inspect(const struct plan *p, struct core_plan_links links, struct bindings_row b, struct slice key, struct support_lower rule, struct code_value value, struct checked_binding *c, void (*emit)(void *context, struct slice), void *context);
// ---- engine/core-plan/src/inspection/resources.rs ----------------------------------------------

void resources_inspect(const struct plan *p, const struct core_plan_links *links, enum admission_host host, void (*site)(void *context, struct admission_site, struct slice), void *site_context, void (*record)(void *context, struct slice, size_t), void *record_context);
// What one `Send` instruction asks of the linked data unit.
void resources_send(const struct plan *p, struct core_plan_links links, const struct sources *sources, const struct bytecode_instruction *i, size_t count, void (*site)(void *context, struct admission_site, struct slice), void *site_context, void (*record)(void *context, struct slice, size_t), void *record_context);
// The resources and completions of each kind of source.
void resources_completions(const struct plan *p, const struct sources *sources, bool controls, void (*site)(void *context, struct admission_site, struct slice), void *site_context, void (*record)(void *context, struct slice, size_t), void *record_context);
// ---- engine/core-plan/src/inspection/selected.rs -----------------------------------------------

// A dynamic mount cannot prove a fixed child count, even when its arm is empty.
enum : size_t { VARIABLE_CHILDREN = 18446744073709551615ull };
struct size_list selected_child_counts(const struct plan *p);
struct box_cache box_cache_new(void);
struct box_summary box_cache_inspect_or_cached(struct box_cache *self, bool cacheable, struct box_kind kind, bool direct_child, struct u32_list sig, void (*record_gap)(void *context, struct slice), void *record_gap_context, struct box_summary (*build)(void *context, struct box_kind, void (*)(void *context, struct slice), void *), void *build_context);
// A bound choice cannot replay another declaration when the guard changes.
struct size_option selected_single_writer(struct style_prop_id_option style);
bool selected_needs_node_check(struct bindings_row b, struct support_lower_option rule, bool computed);
struct slice_option selected_style_refusal(const struct plan *p, const struct nodes_row *n, struct bindings_row b, bool supported, bool uikit);
// ---- engine/core-plan/src/kinds.rs -------------------------------------------------------------

// The keys of the census that an expression can add, and those that another check covers: a
// record holds each style value. An entry with a final dot names a whole group. A first `testId`
// is among them, because without its reader only UI tests miss it.
#define KINDS_OPEN TEXT("header. nodes. opcode. pool. slots. stdlib. style. style-binding. types. value. prop.testId table.actions table.args table.bindings table.date_styles table.derives table.fields table.functions table.handlers table.list_maxima table.nodes table.params table.scalar_counts table.send_keys table.slots table.time_zones table.timer_delays table.types table.writes")
bool kinds_open(struct slice key);
// The kinds of `plan`, whose census is `used`, sorted. One census key can stand for controls and
// paragraphs that a host draws with different code, so each of those has a kind as well.
struct slice_list kinds(const struct plan *plan, struct slice_size_map used);
// Count each kind of `plan` that is not in `own`, the release's kinds, as missing.
void kinds_refuse_others(const struct plan *plan, struct slice own, struct vm_admission *admission);
// ---- engine/core-plan/src/lib.rs ---------------------------------------------------------------

struct text_method_option core_plan_text_method(struct slice name);
// Commands whose host is an AppKit window. Bare focus is shared with other hosts.
bool core_plan_appkit_command(struct slice name);
#define AUDIO_REPORTS (EXACT_AUDIO_REPORTS || !(EXACT_CORE_PRODUCT || EXACT_ANDROID))
#define VIDEO_PICTURE (EXACT_VIDEO_PICTURE || !(EXACT_CORE_PRODUCT || EXACT_ANDROID))
// Whether this product can draw the system's colour well, as UIKit and AppKit do.
#define COLOR_WELLS (EXACT_NATIVE && !EXACT_LINUX && (EXACT_COLOR_INPUT || !(EXACT_CORE_PRODUCT || EXACT_ANDROID_CANVAS)))
// Whether a reveal can run an action with its result (LLP 1070.000 §1).
#define REVEAL_RESULTS (!EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS)
// Whether a row can say that its swipe actions opened or closed (LLP 1263.004 D14).
#define SWIPE_TOGGLES (!EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES)
// Whether a field gives an action its range and takes it back (LLP 1258.001 D3.2).
#define TEXT_RANGES (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES)
// Whether an action can ask where a scroller is.
#define SCROLL_METRICS (!EXACT_CORE_PRODUCT || EXACT_SCROLL_METRICS)
#define MAC_TEXT_EXPORT (!EXACT_CORE_PRODUCT || EXACT_MAC_TEXT_EXPORT)
// The hybrid builder selects the same bridge for the emitter and the Android library. It opens
// URLs and the share sheet.
#define ANDROID_URL_BRIDGE EXACT_ANDROID_OPEN_URL
// Whether a field can report `paste`. An update cannot bring the handler to an app without it.
#define PASTES (!EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_PASTE)
// Whether the host tells the hours that a person chose.
#define CORE_PLAN_FORMAT_HOURS true
// Whether the host tells the first day of the week that a person chose.
#define CORE_PLAN_FIRST_DAY true
// Internal command carrying the dialog that follows a committed blur.
#define BLUR_BEFORE_MODAL TEXT("blurBeforeModal")
// The iOS column needs literal colours even when the build host can carry roles.
bool core_plan_supports_colour_roles(struct metrics_column_option column);
// Contract `InputEvent` in field order with UTF-16 offsets.
struct plan_value core_plan_input_record(const struct plan_value *value, bool checked, struct size_x2 arg2, struct slice direction, struct slice kind, struct slice_option data, bool composing);
// Maximum number of due items a single clock advance may fire.
enum : size_t { CORE_PLAN_TIMER_FIRE_LIMIT = 4096 };
struct decoder decoder_new(uint32_t properties, bool paged);
struct decoder decoder_with_timer_delays(uint32_t properties, bool paged, bool failures);
struct decoder decoder_select(uint32_t properties, bool paged, bool failures, bool timer_delays);
struct decoder decoder_with_field_defaults(struct decoder self);
struct decoder decoder_with_functions(struct decoder self);
struct decoder decoder_with_live_reads(struct decoder self);
struct decoder decoder_with_timeouts(struct decoder self);
struct decoder decoder_with_refusals(struct decoder self);
// Whether a header button takes its words from the system.
bool core_plan_button_role(const struct plan *plan);
// Whether an alert asks for the platform's caution symbol.
bool core_plan_critical_alert(const struct plan *plan);
// Whether a native button shows the system's spinner.
bool core_plan_button_spinner(const struct plan *plan);
// Whether an element asks to be a window's first accessibility target.
bool core_plan_default_focus(const struct plan *plan);
// Whether a slider's fill starts at a neutral value.
bool core_plan_slider_neutral(const struct plan *plan);
// Whether an element offers the presses of other buttons to assistive technology.
bool core_plan_access_actions(const struct plan *plan);
// Whether an element offers a description list to assistive technology.
bool core_plan_access_details(const struct plan *plan);
// Whether a text says how a screen reader reads it.
bool core_plan_speak_as(const struct plan *plan);
// Whether a box moves the window by its empty space.
bool core_plan_app_region(const struct plan *plan);
// Whether a `:hover` block writes something that a native host draws. It draws no `box-shadow`
// and no `outline`.
bool core_plan_hover_looks(const struct plan *plan);
// Whether a button has other names for Voice Control.
bool core_plan_input_labels(const struct plan *plan);
// Whether a button has a value for a screen reader to read after its name.
bool core_plan_button_value(const struct plan *plan);
// Whether an element says where VoiceOver's touch starts.
bool core_plan_activation_point(const struct plan *plan);
bool core_plan_binds_property(const struct plan *plan, enum generated_prop_id prop);
// Screen requests select independent reducers and host readers (LLP 1172.008.001).
bool core_plan_wakelock_required(const struct plan *plan);
bool core_plan_field_decorations(const struct plan *plan);
// Whether a text or a field supplies faces for its atoms, which need a reader on the host.
bool core_plan_atom_faces(const struct plan *plan);
// Whether a press on a pill runs an action.
bool core_plan_atom_press(const struct plan *plan);
// Whether a field supplies them, which draws and edits its atoms as pills.
bool core_plan_field_atoms(const struct plan *plan);
bool core_plan_orientationlock_required(const struct plan *plan);
bool core_plan_sets_root_font(struct slice_size_map used);
bool core_plan_url_opener(enum admission_host host, bool apple, bool preview);
// Dynamic hosts and products accepting replacement plans can receive larger pools.
bool core_plan_links_paged_code(const struct core_plan_links *self);
struct core_plan_links core_plan_links_with_clipboard_writer(struct core_plan_links self, bool linked);
struct core_plan_links core_plan_links_with_orientationlock(struct core_plan_links self, bool linked);
struct core_plan_links core_plan_links_with_wakelock(struct core_plan_links self, bool linked);
// The Format-7 admitted-table mask for this product (`LLP 1248` D4). Admits `BASE_MASK` on plain
// products and adds `COMPONENT_MASK | FRAMES_MASK` whenever `DECODE_COMPONENTS` is set on
// `property_mask` (typed routes OR compiled components), independently of `COMPONENTS` execution
// linking.
unsigned __int128 core_plan_links_admitted_tables_mask(const struct core_plan_links *self);
uint32_t core_plan_links_selection(const struct core_plan_links *self);
const struct column_link *core_plan_links_selected_columns(const struct core_plan_links *self);
struct core_plan_links core_plan_links_in_column(struct core_plan_links self, enum metrics_column column);
unsigned __int128 core_plan_links_inspection_tables(uint32_t select, const struct core_plan_links *self);
bool core_plan_links_admits_pages(const struct core_plan_links *self);
// Use the same presenter for scene publication and admission.
bool core_plan_links_uikit_scene(struct core_plan_links self);
// Whether `close()` reaches this host among its window intents, beside `openWindow`.
bool core_plan_links_closes_by_intent(struct core_plan_links self);
enum admission_host core_plan_links_admission_host(struct core_plan_links self);
struct support_lower_option core_plan_links_lookup(struct core_plan_links self, struct slice arg1);
bool core_plan_links_preview(const struct core_plan_links *self, enum admission_host host);
struct support_lower_option core_plan_links_target_lookup(struct core_plan_links self, enum admission_host host, struct slice arg2);
bool core_plan_links_inspect_input(struct core_plan_links self, struct plan_view input, struct vm_admission *out, struct slice *error);
// ---- engine/core-plan/src/links.rs -------------------------------------------------------------

// Select the committed layout reader only for plans with geometry resources.
struct source_links source_links_with_geometry(const struct source_links *self);
// Select synchronous projection in the destination's field order.
struct source_links source_links_with_viewport(const struct source_links *self);
struct source_links source_links_with_split_reads(const struct source_links *self);
// Select synchronous `exactSurface("terminal")` host surface projection (LLP 1211 D6; linked only
// by terminal hosts).
struct source_links source_links_with_terminal_surface(const struct source_links *self);
// Select synchronous host-owned fact resources (`exactTime`, `exactDelivery`, `exactActivities`,
// `exactSurface`) and activity mutations.
struct source_links source_links_with_host_facts(const struct source_links *self);
// Link the page projector independently of time, delivery, activities and surfaces.
struct source_links source_links_with_page(const struct source_links *self);
bool source_links_reads_page(const struct source_links *self);
// Select account partition sources (`exactAccount`, `exactSignIn`, `exactSignOut`) and sealed
// credential header handles.
struct source_links source_links_with_accounts(const struct source_links *self);
// Activity-scoped account calls bypass the sealed partition's answer cache.
struct source_links source_links_with_public_account(const struct source_links *self);
struct source_links source_links_select(struct source_links self);
struct source_links source_links_with_pages(struct source_links self);
bool source_links_has_schedule(const struct source_links *self);
extern const struct source_links *const LINKS_READS;
extern const struct source_links *const CALL_SENDS;
extern const struct source_links *const LINKS_SOURCES;
extern const struct source_links *const DYNAMIC_SOURCES;
extern const struct theme_link LINKS_THEME;
bool links_needs_layout(const struct plan *p);
extern const struct route_links LINKS_ROUTES;
// Secondary-window launcher booting solely at the target route without ancestor or sibling tab
// history (`LLP 1212.003` D1).
extern bool (*const LAUNCH_ROOTED)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error);
// Guard predicates use the same data access as the plan's other expressions.
struct route_links route_links_selected(void);
// Guard predicates use the same data access as the plan's other expressions.
struct route_links route_links_selected_false(void);
bool route_links_admits(const struct route_links *self, const struct plan *plan, struct core_route_routes *routes, const struct plan_value *value);
extern const struct clip_unit CLIPS;
struct clip_unit links_bound_clips(bool lists);
extern const struct root_lists ROOT_LISTS;
bool links_forest(struct any program, struct forest **out, struct trap *error);
// A row's field as its cache holds it is the field rendered again: equal as an operator compares
// the two, or the same bits, since the cache holds a NaN as the wire does, as the one NaN, which
// no operator finds equal to itself.
bool links_held(const struct plan_value *a, const struct plan_value *b);
enum : uint32_t { CORE_PLAN_LINKS_REGION_ROWS = 211060224 };
const struct region_tree *links_tree(void);
extern const struct region_links REGIONS;
// Bits of the generated product's entry, shared by admission, mount and settlement.
enum : uint32_t { LINKS_CARRIED = 1 };
enum : uint32_t { SCHEDULED = 2 };
enum : uint32_t { STATEFUL = 4 };
enum : uint32_t { STYLED = 8 };
enum : uint32_t { BOUND_STYLE = 16 };
// A binding implies a style unit. The two bits encode no styles, literal styles, bound styles
// with position, or other bound styles, in that order.
enum : uint32_t { STYLE_MASK = 24 };
bool links_positions(uint32_t select);
enum : uint32_t { MOUNTED_STYLE = 32 };
enum : uint32_t { BORDERS = 64 };
enum : uint32_t { PROPERTY_WORDS = 128 };
enum : uint32_t { LISTS = 256 };
// A list whose plan declares a virtual window.
enum : uint32_t { LINKS_WINDOWS = 65536 };
// A product whose scene catalogue carries image nodes and sources.
enum : uint32_t { IMAGES = 131072 };
// A product whose plan declares interval timers.
enum : uint32_t { LINKS_TIMERS = 262144 };
// A product with cursor resources and tail status readers (LLP 1262).
enum : uint32_t { PAGINATED = 524288 };
// A product whose plan decodes Format-7 optional component/typed-route tables (`COMPONENT_MASK |
// FRAMES_MASK`). Decoupled from `COMPONENTS` so typed-route plans with zero component defs decode
// cleanly without linking component execution (`LLP 1243.002` D2, `LLP 1248` D4). This position
// in `Links::property_mask` controls decoding only. The executable selection obtains it from the
// scheduler link.
enum : uint32_t { DECODE_COMPONENTS = 2 };
// The product links a module writer for committed clipboard calls. The run link independently
// selects STATEFUL at this position in the engine mask.
enum : uint32_t { CLIPBOARD_WRITER = 4 };
// The product links a consumer of the session's wake result (LLP 1172.008.001 D2). This bit
// controls admission only. The style link selects STYLED at this position in the engine mask.
enum : uint32_t { WAKELOCK = 8 };
// A plain text root has no styles. For products with a style binder the same property bit selects
// computed position instead of the text driver.
enum : uint32_t { POSITION_CHOICES = 16 };
enum : uint32_t { TEXT_ROOT = 16 };
// The hostless test driver supplies image failures. MOUNTED_STYLE uses this bit at runtime.
enum : uint32_t { IMAGE_ERRORS = 32 };
// Admission only. The executable selection derives BORDERS independently.
enum : uint32_t { ORIENTATIONLOCK = 64 };
// A product whose plan executes compiled-once `component_defs`/`component_uses`.
enum : uint32_t { COMPONENTS = 1048576 };
// Opt-in hostless/SSR control admission (checkbox, switch, radio, range, select, date/time).
enum : uint32_t { LINKS_CONTROLS = 2097152 };
// Opt-in host command draining (`setScheme`, `focus`, `blur`) so `apps/hello` pays `+0 B` (`LLP
// 1258.001` D3).
enum : uint32_t { LINKS_HOST_COMMANDS = 4194304 };
// A session that can override the host's root font size.
enum : uint32_t { ROOT_FONT = 1073741824 };
// Publish listeners for scroll position, completion and drag start.
enum : uint32_t { SCROLL_ACTIONS = 2147483648 };
// Measure hidden labels and project their frames as inert boxes.
enum : uint32_t { HIDDEN_TEXT = 8388608 };
// The bits of the admission table's rows with no unit, one a row. A product's links hold the bit
// of each row its plan declares (`crate::unread_rows`), and the dynamic loader's hold them all;
// an entry compiled without a row's bit holds nothing of the row.
enum : uint32_t { LINKS_UNREAD_ROWS = 201328128 };
// The bit of the admission table's `guards` block: a guard that chooses between a style's two
// closed values may make the calls the block names. A product's links hold it where its plan has
// such a guard (`crate::guard_calls`), and the dynamic loader's hold it; an entry compiled
// without it refuses the guard and holds nothing that reads one.
enum : uint32_t { LINKS_GUARD_CALLS = 32768 };
// A display slot takes its values from a conditional store in an action.
enum : uint32_t { DISPLAY_TOGGLE = 16777216 };
// A display binding matches an optional slot to choose between literal keywords.
enum : uint32_t { OPTIONAL_DISPLAY = 33554432 };
// The bit of a plan that sets a navigation key, bar mode or bar scroller, from which a native
// host draws a bar. An entry compiled without it never asks what a bar covers.
enum : uint32_t { NATIVE_BAR = 16384 };
// Tab admission and host chrome use the property mask. In the executable selection the source
// link uses this position for conditional mutations.
enum : uint32_t { TABS = 8192 };
enum : uint32_t { MUTATION_OWNERS = 8192 };
// The plan needs subtree stacking ranks in the scene.
enum : uint32_t { PAINT_ORDER = 4096 };
// Absolute children of a full viewport root with zero minimum dimensions.
enum : uint32_t { VIEWPORT_MINIMA = 536870912 };
// Bits copied from the plan's property mask into its executable selection. Other selection bits
// are derived from the linked units in `Links::selection`.
enum : uint32_t { PROPERTY_SELECTION = 4026523520u };
// ---- engine/core-plan/src/lists.rs -------------------------------------------------------------

struct support_lower_option lists_lookup(struct slice key);
#define JUMP_THRESHOLD 0.45
#define QUIET_MARGIN 0.65
bool lists_jumps_window(double step, double height);
struct f64_x2_option lists_directional_lead(double step, double height);
double lists_quiet_fling_travel(double lead);
#define EXTENT TEXT("list.extent-range. Reduce the number or height of list rows so their total fits the signed 1/64-point layout range.")
// Synthetic view declaration shared by the row wrappers and unmounted spacers.
enum : uint32_t { VIEW = 4294967295u };
struct f32_option lists_scroll_offset(const struct properties_properties *props, enum generated_prop_id prop);
// Whether an ordinary horizontal scroll opens at its trailing edge.
bool lists_scroll_opens_at_end(const struct properties_properties *props);
struct u32_option lists_selection(const struct plan *p, const struct nodes_row *node);
// Whether the state of this list's `selection` holds one optional key and not a list of keys.
bool lists_selects_one(const struct plan *p, uint32_t selection);
// Whether the action of this list's `reorderdrop` takes `string[]`, and not the key of one row.
// The place and perhaps a `ReorderEvent` follow the keys.
bool lists_drops_several(const struct plan *p, const struct nodes_row *node);
#if CORE_PLAN_LIST_SELECTION
// Whether the row element of this loop can be disabled.
bool lists_refuses_rows(const struct plan *p, uint32_t region);
#endif
bool lists_uses_window(const struct plan *p);
bool lists_sets_virtualized(const struct plan *p, struct bindings_row b, bool value);
bool lists_option(struct bindings_row b, enum generated_prop_id id);
// Only a host with a placement consumer can open a list at its end (LLP 1172.002.001). UIKit and
// AppKit also check that the selected product links the consumer.
bool lists_places_end(enum admission_host host);
struct slice_option lists_window_policy_gap(const struct plan *p, struct bindings_row b, bool end);
struct slice_option lists_window_option(struct bindings_row b);
bool lists_owned_option(struct bindings_row b);
struct bindings_row_list lists_bindings(const struct plan *p, uint32_t id);
struct admission_site_bindings_row_pair_list lists_binding_sites(const struct plan *p, uint32_t id);
struct u32_list lists_ancestors(const struct plan *p, uint32_t id);
struct admission_site_generated_style_id_bindings_row_triple_list lists_written_styles(const struct plan *p, uint32_t id);
struct generated_style_id_bindings_row_pair_list lists_style_bindings(const struct plan *p, uint32_t id);
bool lists_unsupported_window_inset(const struct plan *p, struct bindings_row b, bool vertical);
// Whether the host reports the padding above and below its rows to the window.
bool lists_places_vertical_padding(enum admission_host host, const struct core_plan_links *links);
// Whether a virtualized list uses container insets, a non-block axis, or a window policy outside
// the windowed fast path (rendered eagerly on contextual hosts).
bool lists_fallback_eager(const struct plan *p, uint32_t id, const struct core_plan_links *links);
#define SECTION_REORDER (!EXACT_CORE_PRODUCT || EXACT_SECTION_REORDER)
// Whether a build links the lists that drag their mounted tiles.
#define TILE_REORDER (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
// A list that takes a drop, keeps every row mounted and has no sections is a grid of tiles.
bool lists_is_tile_grid(const struct plan *plan, uint32_t id);
bool lists_is_grouped(const struct plan *plan, const struct nodes_row *node);
// Whether the list declares a style, so that its rows can be sections.
bool lists_has_style(const struct plan *p, uint32_t list);
// The region of the list and the card around `region`, when it repeats the rows of a section.
struct u32_u32_pair_option lists_section_rows(const struct plan *p, uint32_t region);
// Whether `region` repeats the rows of a section and its list windows them.
bool lists_windows_section(const struct plan *p, uint32_t region);
// Whether this node is a list that declares `virtualized=true`.
bool lists_enabled(const struct plan *p, uint32_t id);
bool lists_estimate_expr(const struct plan *p, struct plan_code expr, struct plan_code *out, struct slice *error);
bool lists_options_read(const struct plan *p, uint32_t id, enum admission_host host, struct follow follow, struct lists_options *out, struct slice *error);
bool lists_every_value(const struct plan *p, struct bindings_row b, bool (*allows)(void *context, const struct plan_value *), void *context);
struct bindings_row_option lists_style(const struct plan *p, uint32_t id, enum generated_style_id key);
struct f64_option lists_fixed(const struct plan_value *v);
bool lists_horizontal_direction(const struct plan *p, uint32_t id);
struct bindings_row_option lists_unique_style_binding(const struct plan *p, uint32_t id, enum generated_style_id key);
// The keyed regions for which mount installs a window renderer.
struct u32_u32_pair_list lists_window_regions(const struct plan *p, const struct core_plan_links *links);
struct u32_option_list lists_window_arms(const struct plan *p, const struct core_plan_links *links, struct u32_set *filled);
void lists_inspect(const struct plan *p, uint32_t id, struct core_plan_links links, enum admission_host host, bool (*fixed_children)(void *context, size_t, size_t), void *fixed_children_context, void (*count)(void *context, struct slice, struct admission_site), void *count_context);
void lists_repair(struct slice_size_map missing, struct builder *reason);
struct slice_slice_pair_list lists_repairs(void);
// ---- engine/core-plan/src/lists/cells.rs -------------------------------------------------------

enum : uint8_t { INLINE = 48 };
enum : uint8_t { SECTION = 64 };
struct style_prop_id_list cells_properties(uint8_t mask);
bool cells_pads_rows(const struct plan *p, uint32_t parent);
void cells_rules(const struct plan *p, uint32_t id, const struct core_plan_links *host, struct style_rule_list *out);
bool cells_get(struct any program, const struct cells **out, struct trap *error);
void cells_apply(const struct cells *self, struct core_tree_node_plan_value_list *nodes);
struct any cells_authored(struct any program);
// Whether the last section has another margin than it would have before a section.
bool section_space_follows_end(struct section_space self);
// Whether the section at `index` takes other margins than its own.
bool section_space_places(struct section_space self, size_t index);
void section_space_place(struct section_space self, const struct plan *p, uint32_t section, struct bool_bool_pair arg3, struct properties_field_plan_value_option_pair_mut_list fields);
struct f64_option cells_points(struct value_style_value length);
struct section_space_option cells_section_space(const struct plan *p, uint32_t id, const struct core_plan_links *host);
struct section_space_option cells_section_spacing(struct any program, uint32_t list);
// Keep platform spacing with the region program. Only cell lists need a pass over the rendered
// nodes to supply implied fields.
struct region_links_any_pair cells_select(const struct plan *p, const struct core_plan_links *host, struct region_links links, struct any program);
// ---- engine/core-plan/src/lists/geometry.rs ----------------------------------------------------

bool geometry_fixed_height(const struct plan *p, uint32_t id);
bool geometry_matching_height_limit(const struct plan *p, uint32_t id, enum generated_style_id limit);
bool geometry_placed_by_parent(struct bindings_row b);
bool geometry_block_binding(const struct plan *p, uint32_t id, struct bindings_row b);
bool geometry_flow_block(const struct plan *p, uint32_t id);
struct i32_list_option geometry_exact_block_heights(const struct plan *p, uint32_t id);
bool geometry_absolute(const struct plan_value *v);
bool geometry_eager_height_value(const struct plan_value *v, struct i32_list bases);
bool geometry_full_column_height(const struct plan *p, uint32_t id, bool (*fixed_children)(void *context, size_t, size_t), void *context);
bool geometry_exact_eager_height(const struct plan *p, uint32_t id);
bool geometry_indefinite_flex_row(const struct plan *p, uint32_t id);
bool geometry_single_row_template(const struct plan *p, uint32_t port, struct u32_u32_pair *out, struct slice *error);
struct i32_option geometry_layout_units(const struct plan_value *v);
bool geometry_local_values(const struct plan *p, uint32_t site, struct bindings_row b, bool (*allows)(void *context, const struct plan_value *), void *context);
bool geometry_keyed_min_width(const struct plan *p, uint32_t port);
bool geometry_positive_flex_width(const struct plan *p, uint32_t port);
void geometry_box_shape(const struct plan *p, uint32_t id, bool window, void (*count)(void *context, struct slice, struct admission_site), void *context);
void geometry_box_shape_false(const struct plan *p, uint32_t id, bool window, void (*count)(void *context, struct slice, struct admission_site), void *context);
bool geometry_full_strip_height(const struct plan *p, uint32_t port, uint32_t id, const struct style_unit *styles);
// Both the flow of eager siblings and the measured index add each row's extent. Resolve authored
// nodes through region arms so conditional descendants count too.
void geometry_row_geometry(const struct plan *p, uint32_t port, bool window, bool images, const struct style_unit *styles, bool (*fixed_children)(void *context, size_t, size_t), void *fixed_children_context, void (*count)(void *context, struct slice, struct admission_site), void *count_context);
// Both the flow of eager siblings and the measured index add each row's extent. Resolve authored
// nodes through region arms so conditional descendants count too.
void geometry_row_geometry_false(const struct plan *p, uint32_t port, bool window, bool images, const struct style_unit *styles, bool (*fixed_children)(void *context, size_t, size_t), void *fixed_children_context, void (*count)(void *context, struct slice, struct admission_site), void *count_context);
// ---- engine/core-plan/src/lists/margin.rs ------------------------------------------------------

struct margin margin_default(void);
// One or two nonnegative px or % lengths (the compiler's `lower-reach-margin`); one value is both
// sides.
struct margin_option margin_parse(struct slice text);
// The margin in px for a port of `port` along the list's axis.
struct f64_x2 margin_resolve(struct margin self, double port);
// ---- engine/core-plan/src/live_time.rs ---------------------------------------------------------

double live_time_f64_rem_euclid(double a, double b);
// Contract dates have Gregorian years 1 through 9999.
bool live_time_instant(double n);
uint64_t live_time_seconds(const struct time_request *r);
struct i64_slice_pair live_time_relative(double delta);
uint32_t live_time_duration_shape(const struct time_request *r);
double live_time_relative_delay(double datetime, double now);
struct slice_option live_time_english(const struct time_request *r);
extern const struct slice RELATIVE_RESERVATION;
struct slice live_time_reservation(const struct time_request *r, struct slice text);
struct time_context time_context_default(void);
struct time_context time_context_from_host_facts(const struct host_facts *facts);
uint8_t live_time_format_index(struct slice format);
bool live_time_interval_refresh(struct live_time_interval *self, struct core_turn *turn, const struct column_link *columns, struct slot_id id, double now_ms, double epoch, bool *out, struct core_fault *error);
struct live_times live_times_new(const struct column_link *columns, const struct host_facts *facts);
struct f64_option live_times_due(const struct live_times *self);
bool live_times_has_text(const struct live_times *self, struct slot_id id);
// The instant and the format of a `time`.
struct f64_slice_pair_option live_times_shown(const struct live_times *self, struct slot_id id);
bool live_times_stage(const struct live_times *self, struct core_turn *turn, struct scene_names_names *names, double now_ms, const struct time_context *context, struct live_times_bool_pair *out, struct core_fault *error);
// ---- engine/core-plan/src/modes.rs -------------------------------------------------------------

struct computed_declaration moded_declare(struct u8_list by, struct computed_declaration_list values);
// `Moded::declare` where a value follows a dial.
struct computed_declaration moded_dialed(struct u8_list by, struct computed_declaration_list values, struct dials_dialed_list dials);
// The axes in declared order. The design holds at most 64 modes, so the bits of all its axes fit
// in a byte.
struct modes_axis_list modes_axes(const struct plan *p);
uint32_t modes_bits(const struct plan *p);
// The tuple of each packed mode, in the order of a token's slices. A pattern no value of an axis
// has stands for the default.
struct size_list modes_tuples(const struct plan *p);
// `mode` with `value` on the axis `name`.
struct u8_option modes_set(const struct plan *p, uint8_t mode, struct slice name, struct slice value);
// The modes that `-exact-mode` pins, `axis=value` for each axis it names. A pin the design does
// not declare pins nothing, as on the web.
struct value_style_value core_plan_modes_pin(const struct plan *p, struct slice text);
// Whether a mode or a dial changes this token, and the engine can follow it.
bool modes_follows(const struct plan *p, const struct theme_row *row);
bool modes_dials(const struct plan *p, const struct theme_row *row);
// The one-based row of the colour token `name` that a mode or a dial changes.
struct u16_option modes_token(const struct plan *p, struct slice name);
// The token's value in the modes of `tuple`. One that no axis changes has the same in all.
struct slice modes_slice(const struct plan *p, const struct theme_row *row, size_t tuple);
// The token's distinct places for a value: one for each tuple, or a single one.
struct slice_list modes_slices(const struct plan *p, const struct theme_row *row);
// The role that this token is in some mode, where a platform draws that role in the tint around
// it. A fixed token that names one is refused too.
struct slice_option modes_tint(const struct plan *p, const struct theme_row *row);
// The declaration that a text reads a token's value through.
extern const struct bindings_row INK;
// The design's modes with `window` in force, and what a text takes from each token there. A token
// no text reads has no value in a product.
struct modes modes_open(const struct plan *p, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), uint8_t window);
// The dials that the colour of a token follows in some mode.
uint8_t core_plan_modes_dialled(const struct plan *p, const struct theme_row *row);
// What a text reads for each token in each packed mode, in the order of `Modes::inks`. None for a
// token that nothing changes.
struct slice_option_list modes_ink_texts(const struct plan *p);
// Take each `setMode` from a turn's commands. The last one on an axis stands, and one the design
// does not declare changes nothing.
bool modes_stage(const struct plan *p, struct core_turn *turn, struct slice_plan_value_list_pair_list *commands, struct slice_list *journal, struct core_fault *error);
// ---- engine/core-plan/src/motion.rs ------------------------------------------------------------

// Whether a relative `press_opacity` multiplier differs from the resting `1.0` default.
bool motion_press_opacity_active(float v);
// Whether a `press_scale` factor is positive and differs from the resting `1.0` default.
bool motion_press_scale_active(float v);
struct anim_list anim_list_new(struct anim_entry_list entries, bool exit);
struct anim_entry_list anim_list_entries(const struct anim_list *self);
bool anim_list_is_exit(const struct anim_list *self);
extern const struct f32_x3_f32_pair IDENTITY_ROTATION;
struct f32_x3_f32_pair rotation_transform(struct rotation self);
void motion_timeline_apply(const struct motion_timeline *self, struct timeline_inputs *out);
struct f32_option motion_finite(double value);
// The animations `text` names, each with the last `keyframes` rule of its name.
struct animations_option motion_named_animations(const struct plan *plan, struct slice text);
struct computed_declaration_option motion_parse_keyframe_animation(const struct plan *plan, bool is_exit, const struct plan_value *value);
// ---- engine/core-plan/src/mounts.rs ------------------------------------------------------------

// Nodes above a mounted site, including the starting node. A definition can mount at every use. A
// fill mounts only at the outlets of its own caller.
struct u32_list mounts_ancestor_nodes(const struct plan *p, struct u32_option start, struct u32_option start_arm);
// Whether an element holds nothing, neither directly nor through a region, a component or a slot.
// The first question reads the plan once, and each later one is a lookup.
bool mounts_leaf_test(const struct plan *p, uint32_t arg1);
struct mounts_calls *mounts_calls_new(const struct plan *p);
bool mounts_calls_carries(struct mounts_calls *self, const struct plan *p, struct u32_option start, uint32_t owner);
bool mounts_calls_reaches(struct mounts_calls *self, const struct plan *p, uint32_t start, uint32_t body);
// The ancestors of a declaration, following fills back to their own calls.
struct u32_list mounts_mounts_ancestors(const struct mounts_mounts *self, const struct nodes_row *node);
// Visit each possible (child, parent, order) in child declaration order. The order belongs to the
// site that attaches the child to that parent. Several calls can attach one declaration to the
// same parent.
void mounts_mounts_visit_child_sites(const struct mounts_mounts *self, void (*visit)(void *context, uint32_t, uint32_t, uint32_t), void *context);
// The exclusive borrow keeps two plans from sharing a populated index.
struct mounts_mounts mounts_mounts_new(const struct plan *plan, struct component_cache *index);
bool mounts_mounts_independent(const struct mounts_mounts *self, const struct nodes_row *n);
// Only follow paths whose first mounted node passes the filter. The boundary sees the node, its
// attachment order and whether it starts this path. Include the first boundary on each accepted
// path.
struct u32_list mounts_mounts_ancestors_until(uint32_t select, const struct mounts_mounts *self, struct u32_option start, struct u32_option start_arm, bool (*first)(void *context, uint32_t), void *first_context, bool (*boundary)(void *context, uint32_t, uint32_t, bool), void *boundary_context);
bool mounts_mounts_walk(uint32_t select, const struct mounts_mounts *self, struct u32_option start, struct u32_option start_arm, bool (*first)(void *context, uint32_t), void *first_context, bool (*boundary)(void *context, uint32_t, uint32_t, bool), void *boundary_context, struct u32_list *out);
// ---- engine/core-plan/src/native_tables.rs -----------------------------------------------------

// The type of a drag item without public data, which only this app can take (LLP 1263.003 D1).
struct u32_option native_tables_private_item(const struct plan *p, const struct nodes_row *n);
struct lift_background_option lift_background_parse(struct slice value);
// Asset paths must resolve inside the app bundle on every host.
bool native_tables_bundled_tab_icon(struct slice src);
// HTTPS tab icons must keep their spelling across Foundation URL conversion (LLP 1172.007 E7).
bool native_tables_remote_tab_icon(struct slice src);
// Native fields accept a password or a keyboard from the scene table. Live type changes use the
// field hint reader's fallback (LLP 1246.000).
struct slice_option native_tables_unsupported_field_type(const struct plan *p, struct bindings_row b);
// The builder and mounted link resolve the same Settings command (LLP 1253.001).
bool native_tables_appkit_settings_shortcut(struct slice keys);
// The host labels unnamed windows separately from authored names.
bool native_tables_appkit_window_name(struct slice target);
struct slice_option native_tables_literal_string(const struct plan *plan, struct plan_code expr);
// Core opens a new window for these targets on every host that has windows.
bool native_tables_new_window_target(struct slice target);
bool native_tables_binding_uses_menu_placement(const struct plan *plan, struct bindings_row binding, struct slice token);
// Preserve declaration identity for admission and host feature selection.
struct u32_nodes_row_pair_list native_tables_listeners(const struct plan *plan, enum event_kind event);
// Whether the host needs a changed width or height that leaves every layout box as it was. An SVG
// rectangle is drawn at both. A dataset can hold a gesture that targets a height.
bool native_tables_tracks_dimension(const struct plan *p, struct bindings_row b, struct computed_mounted at);
bool native_tables_node_has(const struct plan *plan, enum generated_node_type kind, enum generated_prop_id prop);
// The ordered list keys of a mounted node. The frame address also contains position, branch and
// component indices, which are local to each declaration.
struct slice_list native_tables_invocation_scope(const struct core_session *core, struct slot_id slot);
#if EXACT_INVOKERS
bool native_tables_uses_invokers(const struct plan *plan);
#endif
// Single source of truth for UIKit popover presentation semantics (`P11`), shared between
// `engine/core-engine` (`Sites::dialog_entry` and `Dialogs::publish`) and `apple/tool`
// (`admit_ios_plan`).
bool native_tables_is_alertdialog_role(struct slice role);
bool native_tables_is_popover_command(struct slice cmd);
// A menu row with this command opens a dialog when it is chosen.
bool native_tables_is_show_modal_command(struct slice cmd);
bool native_tables_is_popover_hide_action(struct slice action);
bool native_tables_uikit_panel_role(struct slice role);
bool native_tables_uikit_panel_mode(struct slice mode);
// Collect literal modal targets for source checks or panel calls for UIKit admission. A jump into
// an argument list means the last arm alone cannot prove its value.
#if !EXACT_CORE_PRODUCT
struct panel_command_list_option native_tables_panel_commands(const struct plan *plan, bool modals);
#else
struct panel_command_list_option native_tables_panel_commands(const struct plan *plan);
#endif
bool native_tables_uikit_refuses_popover_root(bool has_popover, bool is_alertdialog);
bool native_tables_uikit_admits_popover_close(bool has_commandfor, bool action_is_hide, bool target_is_alertdialog_popover);
#if EXACT_NATIVE
enum : uint8_t { NATIVE_TABLES_FIELD = 1 };
enum : uint8_t { VIEWPORT = 2 };
enum : uint8_t { NATIVE_TABLES_DIALOG = 16 };
enum : uint8_t { DIALOG_PART = 32 };
#endif
enum : uint8_t { PRESENTATION = 128 };
// Before the first scene, only a literal on the unconditional root can request cover.
bool native_tables_opening_viewport_cover(const struct plan *plan);
// A hostless native scene run can explicitly request the iOS column.
bool native_tables_uikit_scene(enum admission_host host, struct metrics_column_option column);
uint8_t native_tables_handlers(const struct plan *plan, bool selection);
#if EXACT_NATIVE
uint8_t native_tables_binding(struct bindings_row b);
#endif
struct native_tables native_tables_select(uint8_t mask);
uint8_t native_tables_mask(struct native_tables self);
extern const struct native_tables NATIVE_TABLES_DYNAMIC;
// A portable development session records commands without a presenter.
extern const struct native_tables NATIVE_TABLES_PREVIEW;
struct native_tables native_tables_with_sheet_headers(struct native_tables self);
struct native_tables native_tables_with_selection(struct native_tables self, bool paragraphs, bool groups);
// The semantics comparison reads committed commands without an output device.
extern const struct native_tables NATIVE_TABLES_COMMAND_OBSERVER;
bool native_tables_portable_metadata(const struct native_tables *self, struct slice key);
// The desktop resolves scroll spacing on the same computed boxes as native hosts.
extern const struct native_tables NATIVE_TABLES_GTK;
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
// The test runner can admit a native scene without installing a presenter.
extern const struct native_tables NATIVE_TABLES_UIKIT_TEST;
#endif
#if EXACT_NATIVE
void native_tables_admit(struct native_tables self, const struct plan *plan, enum admission_host sheet_host, struct vm_admission *admission);
#endif
// Shared dialog and route encoding for the host's sheet grabber.
struct u32_option native_tables_grabber(struct slice value);
bool native_tables_sheet_dialog(const struct plan *plan, const struct nodes_row *node);
#if !(EXACT_NATIVE && EXACT_CORE_PRODUCT)
// Native tables check their own sheet bindings. Source checks also validate literal targets.
void native_tables_check_dialog_bindings(const struct plan *plan, enum admission_host sheet_host, struct vm_admission *admission, void (*_site)(void *context, struct admission_site, struct slice), void *context);
#endif
void native_tables_check_sheet(const struct plan *plan, const struct nodes_row *node, struct bindings_row binding, enum admission_host sheet_host, struct vm_admission *admission);
#if EXACT_NATIVE
void command_targets_record(struct command_targets *self, struct slice id, uint32_t node);
struct u32_option command_targets_resolve(const struct command_targets *self, struct slice id);
bool command_targets_is_empty(const struct command_targets *self);
#endif
// Resolve scroll spacing for both reveal and snap, in 1/64 points. Percentages use the settled
// scrollport, before native insets.
struct i32_x4 native_tables_scroll_edges(const struct core_session *core, struct slot_id slot, bool margin);
// Sizing always requires a textarea. Selection also accepts single-line editors when the product
// links field events.
bool native_tables_editor(const struct plan *plan, const struct nodes_row *node, bool single_line);
// Whether `node_type` is a `<scroll>` or `<list>` node eligible for pull-to-refresh.
bool native_tables_is_refresh_owner(uint8_t node_type);
// Whether `node` binds a non-`None` `refreshing=` prop.
bool native_tables_node_binds_refreshing(const struct plan *p, const struct nodes_row *node);
bool native_tables_binding_is_refreshing(const struct plan *p, uint32_t id);
// ---- engine/core-plan/src/native_tables/media.rs -----------------------------------------------

// Contract lowers audio to a video leaf with a fixed semantic tag (LLP 1042).
bool media_is_audio(const struct plan *plan, const struct nodes_row *node);
#if !EXACT_CORE_PRODUCT
// A carried column alone cannot configure the native player (LLP 1258.003 D4).
void media_check_video(const struct plan *plan, uint32_t node, enum admission_host host, struct vm_admission *admission, void (*site)(void *context, struct admission_site, struct slice), void *context);
#endif
bool media_requests_playback_controls(const struct plan *plan, struct bindings_row binding);
// The events of a player, with their handler keys.
extern const struct event_kind_slice_pair_list PLAYER_EVENTS;
bool media_player_event(enum event_kind event);
// The events of a video that floats above other apps, with their handler keys.
extern const struct event_kind_slice_pair_list PICTURE_EVENTS;
bool media_picture_event(enum event_kind event);
// Whether the app moves no playhead of this audio. Android has no player that it can move.
bool media_unmoved_audio(const struct plan *plan, const struct nodes_row *node);
// Only an app that is built for this plan can carry the foreground player.
bool media_foreground_audio(const struct plan *plan, const struct nodes_row *node);
// ---- engine/core-plan/src/native_tables/rows.rs ------------------------------------------------

#if EXACT_NATIVE
void rows_check(const struct plan *plan, enum admission_host sheet_host, struct vm_admission *admission);
struct declared_targets declared_targets_new(const struct plan *plan);
bool declared_targets_accepts(const struct declared_targets *self, const struct plan *plan, struct bindings_row binding);
bool rows_dialog(const struct properties_properties *props, struct u32_slice_u32_triple *out, struct slice *error);
bool rows_part(const struct properties_properties *props, struct u32_option_bool_pair *out, struct slice *error);
bool rows_word(const struct properties_properties *props, enum generated_prop_id key, struct slice_option *out, struct slice *error);
bool rows_field(const struct properties_properties *props, struct slice ty, struct field_hints *row, struct slice *error);
bool rows_autocomplete(struct slice value, struct u32_option_bool_pair *out, struct slice *error);
bool rows_viewport(const struct properties_properties *props, uint32_t node, bool root, struct scene_sides *sides, struct slice *error);
bool rows_viewport_cover(struct slice value, uint32_t *out, struct slice *error);
#endif
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
bool rows_title(const struct properties_properties *props, uint32_t node, struct scene_sides *sides, struct slice *error);
#endif
#if EXACT_NATIVE
void rows_effect(uint32_t node, struct f32_option opacity, struct bool_option interactive, bool styled, struct scene_sides *sides);
void rows_snap(const struct core_session *core, struct slot_id slot, uint32_t node, uint8_t snap, struct f32_x4 frame, struct u32_u8_bool_f32_x2_tuple_option port, struct scene_sides *sides);
#endif
// ---- engine/core-plan/src/native_tables/workspace.rs -------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC || EXACT_MAC_TABLE
struct u32_option workspace_table_unsupported_type_select(const struct workspace_table *self, const struct plan *p, bool enabled);
struct u32_option workspace_table_unsupported_double_click(const struct workspace_table *self, const struct plan *p, bool enabled);
bool workspace_table(const struct plan *p, uint32_t table, struct workspace_table *out, struct u32_slice_pair *error);
#endif
// ---- engine/core-plan/src/paint.rs -------------------------------------------------------------

// Codes 1 through 4 are the physical sides on a Dialog row. Keep the inline sides distinct until
// the containing block has a direction.
struct u32_option paint_popover_side(struct slice word);
uint32_t paint_physical_side(uint32_t side, bool rtl);
struct paint_field_option paint_field(struct slice name);
bool paint_rotates(struct bindings_row b);
struct f32_option paint_degrees(double n);
struct f32_x3_f32_pair_option paint_rotation(const struct plan_value *value);
struct colour_scope_option paint_inputs_colour_scope(const struct paint_inputs *self);
struct u32_u32_x3_list_pair paint_inputs_symbol(const struct paint_inputs *self, uint32_t kind);
bool paint_op_equal(const struct paint_op *self, const struct paint_op *other);
struct paint_op paint_op_new(struct paint_field field, struct paint_value value, void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis));
struct paint_op paint_op_opacity(uint32_t bits);
struct paint_op paint_op_translate_z(uint32_t bits);
struct paint_op paint_op_foreground_blur(uint32_t bits);
struct paint_op paint_op_press_opacity(uint32_t bits);
struct paint_op paint_op_press_opacity_to(uint32_t bits);
struct paint_op paint_op_press_scale(uint32_t bits);
struct paint_op paint_op_layout_duration(uint32_t bits);
struct paint_op paint_op_fit(uint32_t bits);
struct paint_op paint_op_symbol_rendering(uint32_t bits);
struct paint_op paint_op_press_haptic(uint32_t bits);
#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
struct paint_op paint_op_popover_side(uint32_t bits);
#endif
struct paint_op paint_op_scroll_edge_effect(uint32_t bits);
struct paint_op paint_op_scroll_edge_hidden(uint32_t bits);
struct paint_op paint_op_cursor(uint32_t bits);
struct paint_op paint_op_color_scheme(uint32_t bits);
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
struct paint_op paint_op_font_smoothing(uint32_t bits);
#endif
struct paint_op paint_op_z_index(struct i32_option value);
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
struct paint_op paint_op_vector_metric(uint8_t index, uint32_t bits);
#endif
struct paint_op paint_op_background(struct u32_x2 pair);
struct paint_op paint_op_glass_tint(struct u32_x2 pair);
struct paint_op paint_op_press_background_color(struct u32_x2 pair);
struct paint_op paint_op_translate(struct u32_x2 pair);
struct paint_op paint_op_translate_percent(struct u32_x2 pair);
struct paint_op paint_op_scale(struct u32_x2 pair);
struct paint_op paint_op_fill(struct vector_color color);
struct paint_op paint_op_stroke(struct vector_color color);
struct paint_op paint_op_tint(struct tint color);
struct paint_op paint_op_border(uint8_t side, struct u32_x2 pair);
// A literal link keeps the pair of a role the platform draws in the accent, so a host can still
// follow the tint of the view it paints.
struct paint_op paint_op_accent_background(struct u32_x2 pair);
struct paint_op paint_op_accent_border(uint8_t side, struct u32_x2 pair);
struct paint_op paint_op_border_current(uint8_t side);
struct paint_op paint_op_role(struct paint_field field, uint8_t role);
// `Self::role` with the mark of `Self::accent_background` and `Self::accent_border`.
struct paint_op paint_op_accent_role(struct paint_field field, uint8_t role);
struct paint_op paint_op_points(uint8_t i, uint32_t n);
struct paint_op paint_op_concentric(uint8_t i, uint32_t n);
struct paint_op paint_op_em(uint8_t i, uint32_t n);
struct paint_op paint_op_percent(uint8_t i, uint32_t n);
struct paint_op_option paint_op_rem(uint8_t i, float n);
struct paint_op paint_op_clear_rotation(void);
struct paint_op paint_op_rotation(struct u32_x3 axis, uint32_t degrees);
struct paint_op paint_op_transform_origin(struct u32_x2 bits, uint8_t percent);
struct paint_op paint_op_skip_transition(bool layout);
struct paint_op paint_op_accent_color(struct scope_color accent);
struct paint_op paint_op_caret_role(uint8_t role);
struct paint_op paint_op_caret_color(struct u32_x2_option pair);
struct paint_field_option paint_translate_kind(uint16_t ordinal);
// A computed value that a node keeps in its own properties. The others share one interned
// operation per value.
struct paint_field_option paint_inline_kind(uint16_t ordinal);
struct core_plan_paint_op_option core_plan_paint_op_from(struct computed_declaration declaration);
enum : size_t { PAINT_PAGE_SIZE = 256 };
struct size_size_pair op_slab_loc(uint32_t index);
struct u32_option op_slab_push(struct op_slab *self, struct core_plan_paint_op op);
const struct core_plan_paint_op *op_slab_get(struct op_slab *self, uint32_t index);
struct u16_bool_u32_u32_tuple paint_binding_key(struct bindings_row b);
uint64_t paint_cache_tag(const struct paint_cache *self, uint32_t id);
struct paint_source_list_option paint_cache_slice(const struct paint_cache *self, uint64_t tag);
const struct choice_choices *paint_cache_choice_for(const struct paint_cache *self, uint64_t tag, uint16_t ordinal);
bool paint_filter_calls(const struct plan *p, struct bindings_row b);
extern const struct paint_unit FIXED;
extern const struct paint_unit PAINT_BOUND;
// Local to the paint selection. Only a product with this match reads its arms at mount.
enum : uint32_t { OPTIONAL_SCHEME = 1 };
// Local to the paint selection. Only a product with a `crate::pressed_look` reads one at mount.
enum : uint32_t { PRESSED_CHILDREN = 2 };
// `FIXED` for a plan that declares the rows with no unit `ROWS` names (`crate::unread_rows`): the
// walk passes each by.
struct paint_unit paint_fixed_with(uint32_t rows);
// `BOUND` for a plan that declares the rows with no unit `ROWS` names.
struct paint_unit paint_bound_with(uint32_t rows);
// `BOUND` with open dynamic paint parsing for the dynamic loader.
struct paint_unit paint_dynamic_bound_with(uint32_t rows);
// Product preflight uses the loader's colour and scalar readers, but a filter must have a finite
// paint table before the archive can select its presenter.
struct paint_unit paint_loader_with(uint32_t rows, bool preview);
struct size_option paint_corner_index(uint16_t ordinal);
bool paint_may_read_body(const struct plan *p, struct bindings_row b);
struct core_plan_paint_op_option paint_parse_literal_op(struct paint_rows *rows, const struct plan *p, struct bindings_row b, const struct plan_value *v);
// The token that a literal names, unless its value follows the mode.
const struct theme_row *paint_literal_token(const struct plan *p, const struct plan_value *v);
// What `parse` answers for the value of `token`, or for `v` without one.
struct computed_declaration_option paint_literal_declaration(const struct plan *p, const struct plan_value *v, const struct theme_row *token, struct computed_declaration_option (*parse)(void *context, const struct plan_value *), void *context);
bool paint_reads_body_cold(struct paint_rows *rows, const struct plan *p, uint32_t id, struct u16_bool_u32_u32_tuple_bool_option_map *cold);
bool paint_reads_body_cold_true_true_1275102720(struct paint_rows *rows, const struct plan *p, uint32_t id, struct u16_bool_u32_u32_tuple_bool_option_map *cold);
bool paint_is_paint_style(struct bindings_row b);
struct paint_inputs_option paint_read(struct paint_rows *rows, const struct plan *plan, uint32_t declaration, struct basis basis);
struct bound_style *paint_bind(bool open_filters, const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_mounted_option arg3);
struct bound_style *paint_bind_1275102720_true_true(const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_mounted_option arg3);
bool paint_dynamic_paint(const struct plan *p, struct bindings_row b);
uint64_t paint_prepare_node(struct paint_rows *rows, const struct plan *p, struct paint_cache *cache, uint32_t i);
uint64_t paint_prepare_node_true_true_1275102720(struct paint_rows *rows, const struct plan *p, struct paint_cache *cache, uint32_t i);
// Each declaration resolves its winning paint operands lazily on first read and shares constants
// and choice tables across repeated mounts.
struct paint_rows_option paint_prepare(const struct plan *p, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_declaration_option (*metric)(const struct plan *, struct bindings_row, const struct plan_value *, enum metrics_column), struct metrics_column_option column);
// Each declaration resolves its winning paint operands lazily on first read and shares constants
// and choice tables across repeated mounts.
struct paint_rows_option paint_prepare_true_true_1275102720(const struct plan *p, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct computed_declaration_option (*metric)(const struct plan *, struct bindings_row, const struct plan_value *, enum metrics_column), struct metrics_column_option column);
const struct core_session *core_plan_paint_reader_deref(const struct core_plan_paint_reader *self);
// The key of the innermost loop row around `id`, a number as its decimal text.
struct slice_option paint_loop_key(const struct core_session *core, struct slot_id id);
struct u32_option core_plan_paint_reader_list_generation(const struct core_plan_paint_reader *self, struct slot_id id);
// The list's outstanding placement request (LLP 1172.002.001).
struct scroll_placement_request_option core_plan_paint_reader_list_request(const struct core_plan_paint_reader *self, struct slot_id id);
// Whether the host takes that request's total as it is.
bool core_plan_paint_reader_list_counts(const struct core_plan_paint_reader *self, struct slot_id id);
bool core_plan_paint_reader_section_reorder(const struct core_plan_paint_reader *self, uint32_t declaration);
// Whether the list drags its tiles, all of them mounted.
bool core_plan_paint_reader_tile_reorder(const struct core_plan_paint_reader *self, uint32_t declaration);
// The innermost string identity, excluding numbered duplicate occurrences.
struct slice_option core_plan_paint_reader_row_string_key(const struct core_plan_paint_reader *self, struct slot_id id);
struct u32_option core_plan_paint_reader_list_total_count(const struct core_plan_paint_reader *self, struct slot_id id);
struct paint_inputs_option core_plan_paint_reader_paint(const struct core_plan_paint_reader *self, uint32_t declaration, const struct text_node *row, struct f32_x2 size);
// ---- engine/core-plan/src/paint/accents.rs -----------------------------------------------------

// Links that keep the roles that follow `accent-color` for the engine to resolve.
struct paint_unit paint_unit_with_accent_roles(struct paint_unit self, struct u32_x2_accent_use_pair_option (*pairs)(const struct plan *, uint8_t));
// Present exactly when the links keep such roles.
struct accent_pair_reader core_plan_links_accent_pairs(const struct core_plan_links *self);
// ---- engine/core-plan/src/paint/concentric.rs --------------------------------------------------

void concentric_concentric_follow(struct concentric_concentric *self, uint8_t corner);
// Give the corners that follow the box around their radii. Returns the code if there are any.
const struct concentric_following *paint_inputs_round(struct paint_inputs *self, const struct core_plan_paint_reader *core, struct u32_option (*declared)(void *context, struct slot_id), void *context, const struct text_node *row);
void concentric_refresh(const struct core_plan_paint_reader *core, struct u32_option (*declared)(void *context, struct slot_id), void *declared_context, struct f32_x2_x4_option (*shown)(void *context, struct slot_id), void *shown_context, struct slot_id_list *boxes, struct text_node_list *changed);
// The nearest box around with a round corner decides every corner. Until then `input.corners` has
// the least radii. Transforms and scroll positions do not count.
struct f32_x2_x4 concentric_resolve(const struct core_plan_paint_reader *core, struct u32_option (*declared)(void *context, struct slot_id), void *context, const struct text_node *row, const struct paint_inputs *input);
// Corners that would overlap along a side shrink together (CSS Backgrounds 3 §5.5).
struct f32_x2_x4 concentric_fitted(struct f32_x2_x4 corners, struct f32_x2 arg1);
// ---- engine/core-plan/src/paint/dialed.rs ------------------------------------------------------

void filled_hold(struct filled *self, uint32_t index, struct core_plan_paint_op *op);
// Compute the colours that follow a changed dial. False for an operation without any.
bool core_plan_paint_op_fill(struct core_plan_paint_op *self, struct u64_list values, bool (*changed)(void *context, uint8_t), void *context);
bool core_plan_paint_op_follows(const struct core_plan_paint_op *self, uint8_t mode, bool (*changed)(void *context, uint8_t), void *context);
struct core_plan_paint_op *op_slab_get_mut(struct op_slab *self, uint32_t index);
void op_slab_refill(struct op_slab *self, struct u64_list values);
// Fill each operation at the values that the session now shows.
void paint_rows_refill(struct paint_rows *self, struct u64_list values);
// Whether the paint of a mounted declaration, with these choices in this mode, reads a changed
// dial.
bool paint_rows_follows(struct paint_rows *self, const struct plan *p, uint32_t declaration, const struct properties_properties *properties, uint8_t mode, bool (*changed)(void *context, uint8_t), void *context);
// The dials of the `names` that some value of the node's paint can hold. An open value can hold
// each.
uint8_t dialed_may_follow(const struct plan *p, uint32_t id, struct slice_u8_pair_list names);
// ---- engine/core-plan/src/paint/hover.rs -------------------------------------------------------

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
struct hover_colour_option hover_colour_of(struct value_style_value ink);
// The look in `mode`, at the values that the dials have.
struct hover_look_option hover_held_at(struct hover_held *self, const struct core_session *core, uint8_t mode);
void hover_held_fill(struct hover_held *self, struct u64_list dials);
// `None` for a plan in which no `:hover` block writes anything that a native host draws.
struct looks_option looks_new(const struct plan *p, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
// Each node with the dials that its look's paint follows in some mode, and its text colour.
struct u32_u8_value_style_value_option_triple_list looks_dials(const struct looks *self);
// The look of the box `row` in its own mode.
struct hover_look_option looks_of(const struct looks *self, uint32_t declaration, const struct core_session *core, const struct text_node *row);
// The look whose text colour a text takes. `sites` are the text and the elements around it, from
// the inside out. An element that writes a `color`, and has none in a `:hover` block, ends the
// search.
struct hover_look_ref_hover_colour_pair_option looks_ink(const struct looks *self, const struct plan *p, const struct core_session *core, const struct text_node *row, struct u32_list sites);
// The mode of a box, which is 0 without modes.
uint8_t hover_mode(const struct core_session *core, const struct text_node *row);
void hover_look_write(struct hover_look *self, struct generated_style_id_option id, struct computed_declaration declaration);
#endif
// ---- engine/core-plan/src/paint/rows.rs --------------------------------------------------------

uint64_t paint_rows_ensure(struct paint_rows *self, const struct plan *plan, uint32_t declaration);
void paint_rows_warm(struct paint_rows *self, const struct plan *plan, struct u32_list order);
void paint_rows_link_body_paint(struct paint_rows *self, const struct plan *plan, struct core_session *core, struct u32_list order);
bool paint_rows_has_regional(struct paint_rows *self);
struct u32_option paint_rows_regional_choice(struct paint_rows *self, const struct plan *plan, uint32_t declaration, uint16_t ordinal, struct literal_literal value);
struct u32_option paint_rows_intern_binding(struct paint_rows *self, const struct plan *plan, struct bindings_row binding, const struct plan_value *value);
bool paint_rows_publish_host_style(struct paint_rows *self, const struct plan *plan, uint32_t declaration, uint16_t field, const struct plan_value *value, struct core_turn *turn, struct slot_id site, struct core_fault *error);
bool paint_rows_publish_inline(struct paint_rows *self, const struct plan *plan, struct bindings_row binding, uint16_t ordinal, struct paint_field kind, const struct plan_value *value, struct core_turn *turn, struct slot_id site, struct slice_list_mut_u32_pair_option journal, struct core_fault *error);
struct u32_option paint_rows_choice_index(struct paint_rows *self, const struct plan *plan, uint32_t declaration, uint16_t field, const struct plan_value *value);
// ---- engine/core-plan/src/paint_choices.rs -----------------------------------------------------

struct u32_option choice_keys_number(const struct choice_keys *self, const struct choice_choices *range, double n);
struct u32_option choice_keys_string(const struct choice_keys *self, const struct choice_choices *range, struct slice s);
struct u32_option choice_keys_index(const struct choice_keys *self, const struct choice_choices *range, const struct plan_value *value);
struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add(struct choice_keys *self, const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), bool index_literals, uint32_t ops_start);
struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add_1275102720(struct choice_keys *self, const struct plan *p, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), bool index_literals, uint32_t ops_start);
bool dynamic_choice_publish(const struct dynamic_choice *self, const struct plan_value *value, struct style_write write, struct core_fault *error);
// ---- engine/core-plan/src/paint_field.rs -------------------------------------------------------

struct paint_field_option paint_field_field(struct slice name);
bool paint_field_is_timeline(struct paint_field self);
// ---- engine/core-plan/src/panels.rs ------------------------------------------------------------

bool panels_binds(const struct plan *p, uint32_t n, struct slice name);
// The plan's tab panels: each node whose role is the literal `tabpanel` and whose nearest
// ancestor with a navigation key is a navigation root, which binds the back action too.
size_t panels_deferred(const struct plan *p);
// `crate::TABS` where a route of the plan is a tab.
uint32_t panels_tabs(const struct plan *p);
// ---- engine/core-plan/src/presentation.rs ------------------------------------------------------

bool presentation_hears_pan(const struct plan *plan);
bool presentation_owns_drag(const struct plan *plan, const struct nodes_row *node);
enum : uint32_t { ROTATION_GUARDS = 32787 };
struct paint_unit paint_unit_rotation_checks(uint32_t select, bool photo, struct paint_unit self);
struct paint_unit paint_unit_with_scale_origin(struct paint_unit self);
struct size_option presentation_slop_edge(enum generated_style_id id);
// These declarations need a plan-wide presentation policy. Each mounted row supplies its rotation
// directly from paint.
bool presentation_resolves_policy(struct bindings_row b);
struct f32_x3_f32_pair_option presentation_rotation_value(const struct plan *plan, const struct plan_value *value);
// Signed degrees for a literal rotation on AppKit or the Android canvas.
struct f32_option presentation_planar_rotation(const struct plan *plan, struct bindings_row binding);
// Affine presenters turn a negative z axis into the opposite angle.
struct f32_option presentation_planar_degrees(struct f32_x3_f32_pair arg0);
bool css_list_compatible(const struct css_list *self, const struct css_list *other);
void css_list_apply(const struct css_list *self, struct presentation_presentation *policy);
struct computed_declaration_option presentation_css_declaration(const struct plan *arg0, struct bindings_row arg1, const struct plan_value *value);
// Whether a list that the binding can choose names a value of a drawing.
bool presentation_names_svg(const struct plan *plan, struct bindings_row binding);
bool presentation_names(const struct plan *plan, struct bindings_row binding, bool (*wanted)(void *context, enum property_property), void *context);
bool presentation_presentation_styled(struct presentation_presentation self);
struct transition_timing_option presentation_presentation_timing(const struct transition *row);
bool presentation_presentation_layout_transition(struct presentation_presentation *self, struct slice text);
bool presentation_presentation_css(struct presentation_presentation *self, const struct plan *plan, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), bool choices);
bool presentation_presentation_style(struct presentation_presentation *self, const struct plan *plan, struct bindings_row b, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
struct angles_option presentation_angles(const struct plan *plan, struct bindings_row b, bool planar);
// A reduced-motion rule with no base transition selects an absent value on the other branch (LLP
// 1223.001 D2).
struct slice_option presentation_transition_text(const struct plan_value *value);
// The duration in seconds that a mount's layout timing text selects.
struct f32_option presentation_layout_duration(struct slice text);
struct slice_option presentation_android_motion_refusal(const struct plan *plan, struct bindings_row b, bool painted_leaf, bool (*box_moves)(void *context), void *context);
// AppKit plays box geometry, height, planar transforms, opacity and background color on native
// layers.
bool presentation_transition_supported(const struct plan *plan, struct bindings_row binding, enum admission_host host, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
struct u32_u32_pair_option presentation_drag(const struct plan *plan, uint32_t handle, bool photo);
// Photo drags use an unrotated coordinate system from the handle to the root. The target receives
// translation and scale from the gesture presenter.
struct u32_u32_pair_option presentation_photo_rotation(const struct plan *plan, uint32_t handle);
bool presentation_has_grouped_rows(const struct plan *plan);
bool presentation_grouped_row(struct bindings_row b);
bool presentation_readable(const struct plan *plan, struct bindings_row b);
// Marks the title that the separator under its grouped row starts at.
enum : uint32_t { GROUPED_TITLE = 2147483648 };
// Shifts an edge's bit to the one that says its border is computed, so the mounted row decides
// whether the author has the edge. The scene never carries these bits.
enum : uint32_t { GROUPED_ASKED = 28 };
uint32_t presentation_grouped_edges(const struct plan *plan, const struct nodes_row *node, bool uikit);
struct u32_presentation_presentation_pair_list presentation_resolve_with(const struct plan *plan, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *));
struct u32_presentation_presentation_pair_list presentation_resolve_for(const struct plan *plan, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), enum admission_host host);
// A scale uses the translation channel to keep its pivot still. A separately authored translation
// or gesture must retain its own timing and position.
bool presentation_scale_origin(const struct plan *plan, const struct nodes_row *node, struct bindings_row b);
// An opaque dataset can still publish a gesture. Keep the bridge available and leave its
// translation channel free.
bool presentation_may_have_gesture(const struct plan *plan, const struct nodes_row *node);
// A decoded dataset can supply the serialized value directly. An open string cannot establish
// which presenter owns the transform. Only product selection needs to prove that a key is always
// present.
struct dataset_key_option presentation_gesture_owner(const struct plan *plan, const struct nodes_row *node);
struct dataset_key_option presentation_dataset_key(const struct plan *plan, const struct nodes_row *node, struct slice key, struct slice_option expected);
bool presentation_uses_native_panes(struct slice dataset);
struct slice_option presentation_gesture_spec(struct slice dataset);
// Whether the condition of `pan=(off ? none : action)` has its pan off.
bool presentation_pan_off(struct slice dataset);
// The admission key of `cancel-press` in a gesture.
#define CANCEL_PRESS TEXT("prop.gesture.cancel-press")
// The admission key of `haptic` in a gesture.
#define SWIPE_HAPTIC TEXT("prop.gesture.haptic")
// Whether `text` is a gesture, or a piece of one, with `cancel-press=`.
bool presentation_cancels_presses(struct slice text);
// Whether `text` is a gesture, or a piece of one, with `haptic=`.
bool presentation_swipe_haptic(struct slice text);
#if !EXACT_CORE_PRODUCT
// Whether such a text can ask for a cue. `haptic=none` cannot.
bool presentation_swipe_cue(struct slice text);
// Whether the gesture of an element can move it along the x axis, or else the y axis. A gesture
// that reads a value can.
bool presentation_may_drag_along(const struct plan *p, const struct nodes_row *node, bool x);
// Report the site of each gesture whose text `has` an option, or `None` when a gesture that reads
// a value can take the option from text elsewhere in the plan.
void presentation_gesture_option_sites(const struct plan *p, bool (*has)(struct slice), void (*report)(void *context, struct admission_site_option), void *context);
#endif
// Whether a clause of a checked gesture is a swipe.
bool presentation_swipes(struct slice spec);
bool presentation_markdown_links(struct slice dataset);
// ---- engine/core-plan/src/queries.rs -----------------------------------------------------------

// Inspect the command name and argument count, including compiled action bodies.
bool queries_any_command(const struct plan *plan, bool (*pred)(void *context, struct slice, uint64_t), void *context);
// What an Android `iframe` reports. The page host has bit `n + 1` of its flags for row `n`.
extern const struct event_kind_list FRAME_EVENTS;
// Whether the name and argument count are those of a command to the page of an `iframe`.
bool queries_frame_command(struct slice name, size_t arity);
// Whether the name and argument count are those of a command to a document that the app holds.
// Lowering gives a post to an `iframe` a third argument.
bool queries_document_command(struct slice name, size_t arity);
// Whether a handler reads the HTML of a paste. The compiler leaves the field out otherwise.
bool queries_paste_html_required(const struct plan *plan);
// Whether `plan` declares any native dialog / alertdialog / popover / commandfor bindings. Shared
// between `engine/core-engine` (dialog row projection) and `engine/core-link` (`--has-dialogs`
// product selection) (`P11`).
bool queries_needs_dialogs(const struct plan *plan);
// Whether a page can open as a sheet, as its route declares or as the page itself requests.
bool queries_route_sheets(const struct plan *plan);
// Select the native dialog action carrier from executable plan rows.
bool queries_dialog_commands_required(const struct plan *plan);
// The carrier is also needed by imperative commands and buttons that acquire a target on press.
bool queries_direct_dialog_commands_required(const struct plan *plan);
// Whether the plan has a dialog with `bind` (LLP 1259.003).
bool queries_binds_dialog(const struct plan *plan);
// Whether the handler clears the item of a dialog with `bind` (LLP 1259.003).
// `contract_syntax::BOUND_DIALOG_CLOSE` names the action.
bool queries_closes_bound_dialog(const struct plan *plan, const struct handlers_row *handler);
// Whether `id` can name an `input type="search"`.
bool queries_names_search(const struct plan *plan, struct slice id);
// Back can invoke a dialog without a host button press.
bool queries_modal_back_required(const struct plan *plan);
// Whether resources that ask this app's stream the same question share one provider call.
bool queries_shares_stream(const struct plan *plan, const struct modules_row *module);
// Whether `plan` declares a virtualized list seek (`scrollIntoView` with 7 arguments).
bool queries_list_seek_required(const struct plan *plan);
// Select the Back reader from the route plan's authored bindings.
bool queries_back_guards_required(const struct plan *plan);
// Names of the plan's app sources: rows no `fetches` or `modules` row answers and the engine does
// not own.
struct slice_list queries_app_source_names(const struct plan *plan);
// Whether `plan` declares any app source rows needing a call carrier.
bool queries_has_app_sources(const struct plan *plan);
// Whether an element shows the host's time: a `time`, or a `progress` between two instants.
bool queries_shows_time(const struct plan *plan);
// ---- engine/core-plan/src/regions.rs -----------------------------------------------------------

// The keyed forest also mounts static siblings between outer regions and their descendants.
bool regions_in_forest(const struct plan *p, struct schedule_interval_u32_option span, struct nodes_row node);
// A computed border also needs the authored edge ordinal to select its reader.
struct properties_field regions_computed_field(uint16_t ordinal, struct properties_field field);
bool regions_unread(uint32_t rows, struct bindings_row b);
#define LIVE_OPTIONS (EXACT_LIVE_OPTIONS || !(EXACT_CORE_PRODUCT || EXACT_IOS))
// Selects, and groups in them, whose options can change without replacing the control.
struct u32_list regions_select_mounts(const struct plan *p);
bool regions_option(const struct plan *p, const struct nodes_row *n);
void regions_check_options(const struct plan *p, enum admission_host host, struct vm_admission *admission, void (*site)(void *context, struct admission_site, struct slice), void *context);
struct component_scope_list regions_scopes(uint32_t rows, const struct plan *p);
// The template of a plan's regions. `ROWS` selects the bindings, layout kinds and component calls
// an arm can declare.
bool regions_shape(bool lists, uint32_t rows, const struct plan *p, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles, const struct column_link *columns, struct template_template *out, struct slice *error);
void regions_reject(uint32_t id, struct vm_admission *admission, void (*site)(void *context, struct admission_site, struct slice), void *context);
void regions_paragraphs(const struct plan *p, struct vm_admission *admission, void (*site)(void *context, struct admission_site, struct slice), void *context);
bool regions_check(bool lists, uint32_t rows, const struct plan *p, const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles, const struct column_link *columns, struct slice *error);
bool regions_lower(const struct plan *p, bool (*body)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles, const struct column_link *columns, bool (*template)(const struct plan *, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option, const struct column_link *, struct template_template *out, struct slice *error), struct any *out, struct slice *error);
bool region_links_hostless_lists(const struct region_links *self);
// Link the paragraph child check only for plans with inline regions.
struct region_links region_links_with_paragraphs(uint32_t rows, struct region_links self);
// Install the implied margins of fixed description tags on each region mount.
struct region_links region_links_with_descriptions(struct region_links self);
// Keep the rows of the root's lists that stand among other content.
struct region_links region_links_with_rows_beside(struct region_links self);
// Select the same regional features for admission and lowering. `crate::tab_regions_with` wraps
// the lowering to place panels.
struct region_links region_links_with_rows(uint32_t rows, struct region_links self);
struct style_unit_ref_style_value_reader_metrics_column_option_triple_option core_plan_links_region_styles(const struct core_plan_links *self);
struct region_shape_check core_plan_links_region_shape(const struct core_plan_links *self, const struct plan *p);
// ---- engine/core-plan/src/rows.rs --------------------------------------------------------------

bool core_plan_links_supports(const struct core_plan_links *self, struct slice key, struct support_lower_option (*lookup)(void *context, struct slice), void *context, bool routed, struct admission_host_option controls);
struct sources sources_new(const struct plan *p);
struct slice sources_kind(const struct sources *self, struct slice source);
// ---- engine/core-plan/src/runs.rs --------------------------------------------------------------

bool runs_in_text(const struct mounts_mounts *mounts, const struct nodes_row *node);
// Whether the test holds for an element inside a paragraph.
bool runs_any_run(const struct plan *p, bool (*test)(void *context, const struct nodes_row *), void *context);
// Whether every element inside this paragraph is text whose size can follow the paragraph's.
bool runs_sized_runs(const struct mounts_mounts *mounts, uint32_t id);
// Whether an element inside a paragraph has such a binding.
bool runs_run_binds(const struct plan *p, bool (*test)(void *context, struct bindings_row), void *context);
// Whether an image stands among the runs of a paragraph.
bool runs_symbol_runs(const struct plan *p);
// Whether UIKit and AppKit can place this image in a line of text. The paragraph measures the
// room for it before the image has a view, so its size has to be written in pixels.
bool runs_run_symbol(const struct plan *p, const struct nodes_row *n);
// Whether an element inside a paragraph has padding or a border beside its text, or a paragraph
// holds an image.
bool runs_pads_runs(const struct plan *p);
// Whether an element inside a paragraph has a background or a border.
bool runs_inline_pills(const struct plan *p);
// The text view must own a single paragraph and be the one drawing its lines. Android's canvas
// selects in the lines of either renderer.
bool runs_native_paragraph(const struct mounts_mounts *mounts, uint32_t id, enum admission_host host, struct u32_set_option *glyph_sites);
// The paragraphs with nested text that a native reader cannot show and copy as one text. An
// element with text beside its runs is one of them. Once a plan needs the glyph renderer, it
// draws every paragraph with runs.
struct u32_set runs_split_paragraphs(const struct mounts_mounts *mounts);
// ---- engine/core-plan/src/shadows.rs -----------------------------------------------------------

bool shadow_list_equal(const struct shadow_list *self, const struct shadow_list *other);
struct shadow_list shadow_list_new(struct core_plan_shadows_shadow_layer_list layers);
struct shadow_list shadow_list_text(struct core_plan_shadows_shadow_layer_list layers);
struct core_plan_shadows_shadow_layer_list *shadow_list_layers_mut(struct shadow_list *self);
// ---- engine/core-plan/src/sites.rs -------------------------------------------------------------

struct bindings_row_list sites_node_bindings(const struct plan *p, const struct nodes_row *node);
bool bindings_row_is_prop(struct bindings_row self, enum generated_prop_id key);
bool bindings_row_is_style(struct bindings_row self, enum generated_style_id key);
struct generated_style_id_option bindings_row_style_id(struct bindings_row self);
struct slice_option bindings_row_direct_text(struct bindings_row self, const struct plan *p);
// The look that a node takes while a control around it is pressed (LLP 1121 D8). A host shows one
// press on a node, and `exact check` refuses a second.
const struct looks_row *sites_pressed_look(const struct plan *p, uint32_t node);
// A row of a pressed look as the press paint that a node's own `:active` lowers to.
struct bindings_row_option sites_pressed_row(struct bindings_row b);
// The rows of every pressed look, each as `pressed_row` gives it.
struct u32_bindings_row_pair_list sites_pressed_rows(const struct plan *p);
// Parents that can gain children outside the direct node table.
struct u32_list sites_mount_parents(const struct plan *p);
bool sites_svg_part(const struct nodes_row *n);
// An element inside an `svg`, a definition included.
bool sites_in_svg(const struct nodes_row *n);
// Whole minutes since midnight for a canonical HH:mm control value.
struct u16_option sites_clock_minutes(struct slice value);
// A site's enclosing node: its parent, else the parent of its arm's region.
struct u32_option sites_enclosing(const struct plan *p, uint32_t n);
struct u32_option sites_enclosing_row(const struct plan *p, const struct nodes_row *node);
struct u32_option sites_enclosing_site(const struct plan *p, struct u32_option parent, struct u32_option arm);
struct generated_style_id_bindings_row_pair_list sites_styles(const struct plan *p, const struct nodes_row *node);
// A literal needs only the surface check. A choice can call a function through a derive or local
// state initializer, which needs the input walk.
struct paint_unit paint_unit_filter_checks(struct paint_unit self);
// The checks of a host that blurs only decoded pictures.
struct paint_unit paint_unit_picture_filters(struct paint_unit self);
struct slice_option sites_shadow_refusal(const struct plan *plan, struct component_cache *index, struct nodes_row node, struct u16_u32_pair arg3, bool text, bool leaf, const struct filter_checks *filters, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), struct bool_option (*linked)(void *context, uint32_t, struct bindings_row), void *context);
#define SITES_SITE_SELECTION (!EXACT_CORE_PRODUCT || EXACT_SELECTION_EVENTS)
// The complete handler must be just `nav = back(nav)`. Arguments, forwarded action placeholders
// and even one extra write can change the outcome.
bool sites_site_plain_back(const struct sites_site *self, const struct plan *p);
// Follow the enclosing declarations through conditional and keyed regions.
bool sites_site_section_header(const struct plan *p, uint32_t id);
// The build selects the editor from the same declaration that supplies its field hints.
bool sites_site_growing_textarea(const struct plan *p, const struct nodes_row *node);
// The site with the product's style and clip links; admission through the same links has refused
// a plan that needs one the product lacks.
struct sites_site sites_site_with_styles(const struct plan *p, uint32_t id, struct computed_declaration_option (*styles)(const struct plan *, struct bindings_row, const struct plan_value *), struct clip_unit_option clips);
#if EXACT_NATIVE
// Only a compiler default can yield to the native column material.
bool sites_site_implicit_background(const struct sites_site *self, const struct plan *p);
#endif
// The literal control type, read from the plan the site was made from.
struct slice_option sites_site_control(const struct sites_site *self, const struct plan *p);
bool sites_press_handler(const struct plan *p, const struct nodes_row *node);
bool sites_handles(const struct plan *p, const struct nodes_row *node, enum event_kind event);
// Whether code computes the `translate` of a box.
bool sites_computes_translate(const struct plan *p);
// Whether this is an `input` that wraps its value (LLP 1245.001 D4).
bool sites_vertical_input(const struct plan *plan, const struct nodes_row *node);
bool sites_editor_sizing(const struct plan *plan, const struct nodes_row *node, struct bindings_row binding);
// Whether a native host can shrink this text to its box, if it does not wrap.
bool sites_shrinks_one_line(const struct plan *p, uint32_t id, struct bindings_row fit, bool (*leaf)(void *context, uint32_t), void *context);
// Whether a host that also shrinks a text that wraps can shrink this one.
bool sites_shrinks_lines(const struct plan *p, uint32_t id, struct bindings_row fit, bool (*leaf)(void *context, uint32_t), void *context);
// A line of its own that never wraps.
bool sites_plain_line(const struct plan *p, uint32_t id, bool (*leaf)(void *context, uint32_t), void *context);
// Whether this binding can put the ellipsis in the middle of a line.
bool sites_cuts_middle(const struct plan *p, struct bindings_row b);
// Whether the corner of this binding can follow the box around.
bool sites_follows_box_around(const struct plan *p, struct bindings_row b);
// Whether this binding can put room between lines that keep their height.
bool sites_gaps_lines(const struct plan *p, struct bindings_row b);
struct str_id_option sites_literal_prop(const struct plan *p, const struct nodes_row *node, enum generated_prop_id prop);
struct slice_option sites_literal_text(const struct plan *p, const struct nodes_row *node, enum generated_prop_id prop);
// A pressable that may lay out as a button box: any pressable without a literal destination. One
// with a computed destination starts as a button box and switches to `LayoutKind::Link` whenever
// `href` is set.
bool sites_button_box(const struct plan *p, const struct nodes_row *n);
bool sites_dialog_block(const struct plan *p, const struct nodes_row *n);
// Whether the host shows `n` in a window of its own.
bool sites_own_window(const struct plan *p, const struct nodes_row *n);
// Whether an overflow declaration can make `n` scroll.
bool sites_authored_scroller(const struct plan *p, const struct nodes_row *n);
struct layout_kind_option sites_view_kind(const struct plan *p, const struct nodes_row *n);
struct layout_kind_option sites_table_part(const struct plan *p, const struct nodes_row *n);
struct layout_kind_option sites_form_control(const struct plan *p, const struct nodes_row *n);
bool sites_needs_switch(const struct plan *p);
// Whether the plan mounts a checkbox or a switch.
bool sites_needs_toggle(const struct plan *p);
// Whether an alert has a picture of its own.
bool sites_alert_icon(const struct plan *p);
// Whether `node` is an `input type="file"`.
bool sites_file_input(const struct plan *p, const struct nodes_row *node);
struct u32_list sites_range_inputs(const struct plan *p);
// Whether the plan mounts a slider.
bool sites_needs_slider(const struct plan *p);
bool sites_needs_stepper(const struct plan *p);
// Whether a native host can offer `node` as the app's own spinbutton. Assistive technology
// changes the value with the arrow keys, so the box needs `tabindex` and a `keydown` handler.
bool sites_hosts_spinbutton(const struct plan *p, const struct nodes_row *node);
// Whether `node` can be a spinbutton that the app draws itself.
bool sites_is_own_spinbutton(const struct plan *p, const struct nodes_row *node);
// Whether the plan can mount a spinbutton that the app draws itself.
bool sites_own_spinbutton(const struct plan *p);
bool sites_needs_slider_text(const struct plan *p);
bool sites_range_input(const struct plan *p, const struct nodes_row *node);
bool sites_button(const struct plan *p, const struct nodes_row *n);
// The initial progress kind. A timed bar becomes indeterminate when its endpoints no longer
// define a valid interval.
struct layout_kind_option sites_progress(const struct plan *p, const struct nodes_row *n);
// The kind a node mounts as, before a text binding is read: a native button, a button box, or the
// kind its node type lowers to.
struct layout_kind_option sites_selected_layout_kind(bool lists, uint32_t rows, const struct plan *p, const struct nodes_row *n);
// ---- engine/core-plan/src/sites/buttons.rs -----------------------------------------------------

#define BUTTON_METRICS (!EXACT_CORE_PRODUCT || EXACT_BUTTON_METRICS)
bool buttons_control_size(struct bindings_row b);
// The grouped sheet carries a switch metric for the Mac. It never contributes a button operand,
// even in a plan with sized buttons.
bool buttons_implicit_control_size(struct bindings_row b);
bool buttons_button_size_binding(struct bindings_row b);
struct generated_style_id_option buttons_written_style(struct bindings_row b);
bool buttons_caption_style(enum generated_style_id id);
// The symbol role and platform name must both fit the generated measurement table. The host
// measures the system's spinner itself.
struct slice_slice_pair_option buttons_button_symbol(struct slice source);
bool buttons_any_button_child(const struct mounts_mounts *mounts, bool (*check)(void *context, size_t, const struct nodes_row *, bool), void *context);
// Which native buttons qualify for pre-captured `ButtonMetrics` (LLP 1258.004).
struct bool_list buttons_button_metrics_eligible_nodes(const struct plan *p);
// Without `titles`, a button counts as if it named no other titles.
struct bool_list mounts_mounts_button_metrics_eligible_nodes(const struct mounts_mounts *self, bool titles);
bool buttons_needs_button_metrics(const struct plan *p);
// Visit each known size. An open binding or an unsupported size fails admission.
bool buttons_button_sizes(const struct plan *p, struct bindings_row b, void (*visit)(void *context, uint32_t), void *context);
struct u32_option buttons_measured_button_style(struct slice word);
bool buttons_control_sizing(const struct plan *p, const struct nodes_row *n, struct bindings_row b);
// ---- engine/core-plan/src/sites/scroll.rs ------------------------------------------------------

// Whether the node's clipping needs the clip lowering: a scroll view, or an overflow declaration
// on any node.
bool scroll_needs_clips(const struct plan *p, const struct nodes_row *n);
// Only a computed X axis can defer admission until a node uses it.
bool scroll_bound_overflow(const struct plan *p, struct bindings_row b);
// The clipped axes through the product's clip link; a node that needs none clips nothing.
struct bool_x2 scroll_axes(struct clip_unit_option clips, const struct plan *p, const struct nodes_row *n);
struct bool_list scroll_horizontal_ports(const struct plan *p, struct size_list children);
bool scroll_reverses_scroll(const struct plan *p, struct bindings_row binding);
// Resolve the two authored axes with the kernel rule and the scroll node's default.
struct bool_x2 scroll_clip_axes(const struct plan *p, const struct nodes_row *n);
// ---- engine/core-plan/src/state.rs -------------------------------------------------------------

// Keep ordinary trims in place. After a burst, stage room for the survivors alone.
bool state_compact_after_trim(size_t capacity, size_t len);
#define MAX_CLOCK 9007199254740991.0
// After a `reset` no screen starts with a kept answer, and none that is on its way is kept. The
// guards ask for their answers again.
void state_state_end_kept(struct state_state *self);
struct core_route_routes *state_state_routes_mut(struct state_state *self);
struct core_route_routes_ref_route_links_pair_option state_state_routing(struct state_state *self);
struct style_value_reader state_state_row_literals(struct state_state *self);
const struct column_link *state_state_columns(struct state_state *self);
struct state_state *mounted_state_as_ref(const struct mounted_state *self);
struct state_state *mounted_state_as_mut(struct mounted_state *self);
struct region_position_option state_session_position(struct state_session *self);
struct slot_id_option state_session_target(struct state_session *self, struct slice name);
void state_session_for_each_test_identifier(struct state_session *self, void (*f)(void *context, struct slot_id, struct slice), void *context);
struct u32_option state_session_handler(struct state_session *self, struct slot_id target, enum event_kind kind);
struct handlers_row_option state_session_handler_row(struct state_session *self, struct slot_id target, enum event_kind kind);
// Return the authored plan node ID mounted at `slot`, whether static or inside a region.
struct u32_option state_session_node_site(struct state_session *self, struct slot_id slot);
const struct u32_instances_context_plan_value_pair *state_session_occurrence(struct state_session *self, struct slot_id id);
const struct instances_instances_plan_value *state_session_instances(struct state_session *self, struct mounted_region *region, struct slot_id id);
// Sample live time for this delivery and return the root slots its commit changed.
bool state_session_dispatch_at(struct state_session *self, struct slot_id target, enum event_kind kind, struct plan_value_option payload, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// A value captured while the editor still had marked text.
bool state_session_dispatch_marked(struct state_session *self, struct slot_id target, struct plan_value value, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
bool state_session_dispatch_input(struct state_session *self, struct slot_id target, enum event_kind kind, struct plan_value_option payload, struct f64_option now, struct plan_value (*mouse)(void *context, struct state_session *), void *context, bool composing, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Run one turn at the sampled live time; a refused turn keeps the earlier time.
bool state_session_sampled_u32_list(struct state_session *self, struct f64_option now, struct action_fault_u32_event_error_trap missing, bool (*turn)(void *context, struct state_session *, struct u32_list *out, struct action_fault_u32_event_error_trap *error), void *context, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Run one turn at the sampled live time; a refused turn keeps the earlier time.
bool state_session_sampled_delivered(struct state_session *self, struct f64_option now, struct action_fault_u32_event_error_trap missing, bool (*turn)(void *context, struct state_session *, struct delivered *out, struct action_fault_u32_event_error_trap *error), void *context, struct delivered *out, struct action_fault_u32_event_error_trap *error);
// Run one turn at the sampled live time; a refused turn keeps the earlier time.
bool state_session_sampled_window_feedback(struct state_session *self, struct f64_option now, struct action_fault_u32_event_error_trap missing, bool (*turn)(void *context, struct state_session *, struct window_feedback *out, struct action_fault_u32_event_error_trap *error), void *context, struct window_feedback *out, struct action_fault_u32_event_error_trap *error);
// Run one turn at the sampled live time; a refused turn keeps the earlier time.
bool state_session_sampled_unit(struct state_session *self, struct f64_option now, struct action_fault_u32_event_error_trap missing, bool (*turn)(void *context, struct state_session *, struct action_fault_u32_event_error_trap *error), void *context, struct action_fault_u32_event_error_trap *error);
bool state_session_invocation(struct state_session *self, struct slot_id target, enum event_kind kind, struct plan_value_option payload, struct u32_plan_value_list_instances_context_plan_value_triple *out, struct action_fault_u32_event_error_trap *error);
// The session clock, in milliseconds.
double state_session_now(struct state_session *self);
// Set the explicit arrival key inherited by any `change(...)` timer opened during the current
// turn.
void state_session_set_change_key(struct state_session *self, struct f64_option key);
// Reschedule a repeating live timer or polled source after a live completion sample. A frame
// timer beats again after `frame_ms`, or at 60 Hz when it is zero.
void state_session_reschedule_live_due(struct state_session *self, struct due due, double nominal, double done, double cutoff, double frame_ms);
// The display presents a frame at `at`: a frame timer that beats within `reach` is due.
void state_session_meet_frame(struct state_session *self, double at, double reach);
// Advance the session clock. Schedulers run current-time work through the data book.
bool state_session_advance(struct state_session *self, double delta, struct action_fault_u32_event_error_trap *error);
// Apply a host's next router value to the already mounted document, at the live time sampled when
// the turn began.
bool state_session_set_route(struct state_session *self, struct plan_value value, struct f64_option now, struct action_fault_u32_event_error_trap *error);
// One turn that writes a slot for the host.
bool state_session_write_slot(struct state_session *self, uint32_t slot, struct plan_value value, struct f64_option now, struct action_fault_u32_event_error_trap *error);
// Take the lists that `parts` refreshed, and count their work.
struct refreshed_plan_value_list state_refreshes(const struct core_turn *turn, struct siblings_plan_value *parts);
// Whether to render every part after a refusal. A refreshed list can charge the budget more than
// its text takes, so only a render of every part tells whether the budget is spent.
bool state_restarts(struct core_eval_scope *scope);
const struct windows *mounted_region_windows(struct mounted_region *self);
struct any mounted_region_program(struct mounted_region *self);
// Mount and replay must choose the same renderer for a keyed region.
bool mounted_region_whole(const struct plan *p, bool (*render)(struct any, const struct plan *, struct core_eval_scope *, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct sole *, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error), struct any source, const struct rows_program *program, struct u32_option keyed, struct image *image, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map locals, struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *out, struct trap *error);
// Mount and replay must choose the same renderer for a keyed region.
bool mounted_region_whole_false(const struct plan *p, bool (*render)(struct any, const struct plan *, struct core_eval_scope *, const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map, struct sole *, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error), struct any source, const struct rows_program *program, struct u32_option keyed, struct image *image, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map locals, struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple *out, struct trap *error);
bool mounted_region_render_whole(struct mounted_region *self, const struct plan *plan, const struct rows_program *program, struct image *image, struct slice_u32_plan_value_map_map writes, struct core_turn *turn, struct forest_sites *sites, bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context, struct region_change_size_pair *out, struct rows_failure *error);
bool mounted_region_finish_windows(struct mounted_region *self, const struct plan *plan, struct rows_program base, struct image *image, struct slice_u32_plan_value_map_map writes, struct core_turn *turn, struct forest_sites sites, struct region_change_option *change, bool whole, struct forest_changes_size_pair *out, struct rows_failure *error);
void mounted_region_install_region(struct mounted_region *self, struct region_change change);
void state_install(struct state_state *state, struct mounted_sites *sites, struct slice_list *journal, struct state_prepared prepared);
struct image image_new(uint32_t select, struct state_state *state, struct size_plan_value_map changes);
bool image_read_cell(uint32_t select, struct image *self, size_t cell, size_t pc, struct plan_value *out, struct trap *error);
struct bindings_source_plan_value_list_size_plan_value_map_pair_option image_slot_changes(uint32_t select, const struct image *self);
struct siblings_plan_value_mut_size_set_mut_pair_option image_siblings(uint32_t select, struct image *self);
void image_note_route_reset(uint32_t select, struct image *self);
bool image_geometry(uint32_t select, struct image *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
struct size_set *image_reads(uint32_t select, struct image *self);
bool image_component_prop(uint32_t select, struct image *self, const struct plan *_plan, uint32_t derive, size_t _pc, size_t _depth, struct plan_value_option *out, struct trap *error);
bool image_mutation(uint32_t select, struct image *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool image_resource_failure(uint32_t select, struct image *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
bool image_mutation_failure(uint32_t select, struct image *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
bool image_send(uint32_t select, struct image *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
bool image_send_key(uint32_t select, struct image *self, struct plan_value key, size_t _pc, struct trap *error);
bool image_call_action_prop(uint32_t select, struct image *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
bool image_command(uint32_t select, struct image *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
bool image_demand(uint32_t select, struct image *self, size_t index, enum demand demand, size_t pc, struct trap *error);
void image_refuse(uint32_t select, struct image *self, struct slice intent, struct slice message);
bool image_param(uint32_t select, const struct image *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
bool image_store(uint32_t select, struct image *self, uint32_t slot, struct plan_value value, size_t pc, struct trap *error);
struct f64_option image_clock(uint32_t select, struct image *self);
struct core_route_routes *image_routes(uint32_t select, const struct image *self);
bool image_slot(uint32_t select, struct image *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
struct u16_option image_cut(uint32_t select, const struct image *self, struct u32_option region);
bool image_bound(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool image_item(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool image_index(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
struct core_eval_step_list_option image_executable(uint32_t select, const struct image *self, uint32_t id);
struct shareable *image_shareable(uint32_t select, const struct image *self);
struct cache_shared *image_values(uint32_t select, struct image *self, struct u32_option region);
bool image_derive(uint32_t select, struct image *self, uint32_t i, size_t pc, struct plan_value *out, struct trap *error);
bool image_resource(uint32_t select, struct image *self, uint32_t i, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
// Evaluate through the product's linked evaluator, which boot required.
bool state_eval(bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error), struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope, struct plan_value *out, struct trap *error);
struct slice_list state_once(struct slice_list lines);
// ---- engine/core-plan/src/state/actions.rs -----------------------------------------------------

// Contract MouseEvent fields in declaration order. A non-pointer press uses zeroes.
struct plan_value actions_mouse_record(uint8_t flags, double x, double y, double detail, struct f64_x2 offset);
// Follow each binding out to its caller and evaluate its curried arguments there. The resolved
// action runs in the final caller's context (LLP 1243.002 D2).
bool actions_resolve_action_prop(uint32_t select, const struct plan *plan, struct image *scope, uint32_t action, struct plan_value_list args, struct u32_plan_value_list_pair *out, struct action_fault_u32_event_error_trap *error);
// Follow each binding out to its caller and evaluate its curried arguments there. The resolved
// action runs in the final caller's context (LLP 1243.002 D2).
bool actions_resolve_action_prop_false_0(const struct plan *plan, struct image *scope, uint32_t action, struct plan_value_list args, struct u32_plan_value_list_pair *out, struct action_fault_u32_event_error_trap *error);
bool state_session_press_invocation(struct state_session *self, struct slot_id target, struct plan_value_option (*mouse)(void *context), void *context, struct u32_plan_value_list_instances_context_plan_value_triple *out, struct action_fault_u32_event_error_trap *error);
// Resolve component bindings before allocating a mouse record.
bool state_session_dispatch_press_at(struct state_session *self, struct slot_id target, struct f64_option now, struct plan_value (*record)(void *context, struct state_session *), void *context, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Sample live time for a multi-argument event delivery (`LLP 1215.003` D3).
bool state_session_dispatch_at_args(struct state_session *self, struct slot_id target, enum event_kind kind, struct plan_value_list extra_args, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
bool state_session_invoke(struct state_session *self, uint32_t id, struct plan_value_list params, struct instances_context_plan_value context, bool (*before_settlement)(void *context, struct core_turn *, struct state_state *, struct core_fault *error), void *before_settlement_context, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
bool actions_call_new(const struct plan *plan, uint32_t id, struct plan_value_list args, struct actions_call *out, struct action_fault_u32_event_error_trap *error);
bool image_evaluate(struct image *self, const struct plan *plan, struct actions_call input, struct action_fault_u32_event_error_trap *error);
bool image_intents(struct image self, struct action_intents *out, struct action_fault_u32_event_error_trap *error);
#if EXACT_HOST_APPKIT
// Resolve both handlers against the displayed root. A router write by the swipe owns the step,
// including any refusal by router admission.
bool state_session_dispatch_history(struct state_session *self, struct slot_id root, struct plan_value record, struct history_step step, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
#endif
// ---- engine/core-plan/src/state/append.rs ------------------------------------------------------

struct u32_option append_alias(const struct plan *p, size_t index);
bool append_lengths(const struct plan *p, struct u8_list bytes, struct core_eval_step_list *steps, uint32_t deriving);
const struct plan_value *append_committed(const struct plan *p, struct state_state *state, uint32_t id);
bool append_appended(const struct rows_program *program, const struct plan *p, uint32_t region, struct core_eval_scope *scope, struct template_kept *kept, struct occurrences_option *out, struct trap *error);
bool rows_program_occurrences(const struct rows_program *self, const struct plan *p, uint32_t region, struct core_eval_scope *scope, struct template_kept *kept, struct occurrences *out, struct trap *error);
// ---- engine/core-plan/src/state/boot.rs --------------------------------------------------------

bool boot_launchable(double now_ms, struct core_plan_links links, struct slice *error);
// A request session keeps the view for validation and projection. Products always mount their
// admitted scene.
bool core_plan_links_mounts_scene(const struct core_plan_links *self);
struct layout_reads layout_reads_of(struct slice_size_map used);
// The shared plan and the links that admitted it.
struct plan_shared_core_plan_links_pair boot_admitted_selection(const struct boot_admitted *self);
const struct core_plan_links *boot_admitted_links(const struct boot_admitted *self);
// The constructs admission counted.
struct slice_size_map boot_admitted_used(const struct boot_admitted *self);
// Boot with an optional rooted secondary window, initial split geometry (LLP 1212.003 D1),
// host-owned facts and optional commit-0 kept answers (LLP 1240.002 D4).
bool boot_admitted_boot_with_kept(const struct boot_admitted *self, struct session_inputs id, struct constraints space, struct slice location, double now_ms, bool (*launch_rooted)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error), struct viewport_geometry split_geom, struct host_facts_option host_facts, const struct kept_image *kept_seed, struct state_session *out, struct slice *error);
// ---- engine/core-plan/src/state/data.rs --------------------------------------------------------

struct plan_value data_baked_decode(struct state_state *state, size_t index);
const struct plan_value *data_baked_read(struct data_baked *self, struct state_state *state, size_t index, bool expression);
bool data_baked_matches(struct data_baked *self, struct state_state *state, size_t index, const struct plan_value *value);
struct data_baked *state_state_released_baked(struct state_state *self, size_t i);
struct plan_value state_state_resource_write(struct state_state *self, size_t i, struct plan_value value);
const struct plan_value *state_state_resource_cell(struct state_state *self, size_t i);
struct root_reads_option data_root_reads(const struct bindings_bindings_plan_value_unit_destination *graph, const struct bindings_candidate_plan_value *candidate, size_t index);
struct size_list state_data_failure_readers(const struct plan *plan);
struct size_option state_state_failure_cell(struct state_state *self, size_t index);
bool data_sources(struct state_state *state, struct core_session *core, size_t pages, size_t mutations, struct slice *error);
size_t data_mutation_cell(size_t start, size_t index, bool failed);
bool state_data_ask(const struct plan *plan, struct state_state *state, size_t resource, struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior, struct visits_edits_option edits, struct core_data_question_option *out, struct trap *error);
// Start a changed question from the answer that another resource showed before this turn.
void data_take_answers(const struct plan *plan, struct state_state *state, size_t resource, struct core_data_question *question);
struct plan_value_x5_option data_tail_flags(const struct core_data_question *question);
bool data_boot_question(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, struct size_core_data_question_map *questions, size_t resource, struct slice *error);
bool staging_stage(struct staging *self, struct core_turn *turn, size_t index, struct plan_value value, struct core_fault *error);
// Ask again for each visit's resources that read one of these slots.
bool staging_ask_visits(struct staging *self, bool (*edited)(void *context, uint32_t), void *context, struct core_fault *error);
bool staging_mutations(struct staging *self, struct core_turn *turn, const struct mutation_effects *mutations, struct size_slice_pair_list observing, const struct instances_context_plan_value *context, struct slice_u32_plan_value_map_map *locals, struct core_fault *error);
bool staging_flags(struct staging *self, struct core_turn *turn, size_t resource, bool pending, bool failed, bool current, struct core_fault *error);
bool staging_value(struct staging *self, struct core_turn *turn, size_t resource, struct plan_value value, struct core_fault *error);
bool staging_question(struct staging *self, struct core_turn *turn, size_t resource, struct core_data_question question, struct core_fault *error);
#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// Settle an ended stream's flags and keep its last value.
bool staging_end(struct staging *self, struct core_turn *turn, size_t resource, struct core_data_failure_option failure, bool current, struct core_fault *error);
#endif
bool staging_reply(struct staging *self, struct core_turn *turn, size_t resource, struct plan_value_core_data_failure_result answer, struct core_fault *error);
// Record the full array for a successful member call while no member is failed.
bool state_session_member_call_write(struct state_session *self, size_t family, struct builder *out);
// The canonical asked arguments currently held for root resource `index`, if any.
struct plan_value_list_option state_session_resource_asked(struct state_session *self, size_t index);
// After the server refused resource `index` to this person, no earlier answer comes back.
void state_session_drop_kept(struct state_session *self, size_t index);
// Another window called `reset`.
void state_session_end_kept(struct state_session *self);
// Whether the answer to `cap` may be kept: no `reset` came after its request.
bool state_session_keeps(struct state_session *self, struct core_data_capability cap);
enum ticket_state state_session_work_state(struct state_session *self, struct core_data_capability cap);
struct issued_list state_session_take_calls(struct state_session *self);
// The calls to a source that the engine itself carries to the host.
struct issued_list state_session_take_calls_to(struct state_session *self, struct slice source);
struct issued_http_list state_session_take_http(struct state_session *self);
// The target of a live capability, from its issuing record.
struct core_data_target_option state_session_work_target(struct state_session *self, struct core_data_capability cap);
// Resolve the source and any single resource in the issuing session. A later design publication
// can number its strings differently.
struct slice_size_option_pair state_session_work_source(struct state_session *self, struct core_data_target target);
bool state_session_is_http(struct state_session *self, struct core_data_capability cap);
struct u64_list state_session_take_cancelled(struct state_session *self);
// The capability of the request `ticket` if its limit ends it now.
struct core_data_capability_option state_session_time_out(struct state_session *self, uint64_t ticket, bool running);
// The result type from the issuing record of a live app call.
struct u32_option state_session_call_type(struct state_session *self, struct core_data_capability cap);
// A live module call can fill only the space left by the retained pages.
struct u64_size_pair_option state_session_call_page_budget(struct state_session *self, struct core_data_capability cap);
bool state_session_deliver_answer_at(struct state_session *self, struct core_data_capability cap, struct plan_value_core_data_failure_result value, struct f64_option now, struct delivered *out, struct action_fault_u32_event_error_trap *error);
// Settle a reply without automatically draining `Due::Then` / `Due::Queue` continuations (used by
// explicit-landing differential harnesses).
bool state_session_deliver_answer_unlanded(struct state_session *self, struct core_data_capability cap, struct plan_value_core_data_failure_result value, struct f64_option now, struct delivered *out, struct action_fault_u32_event_error_trap *error);
#if CORE_PLAN_APP_MODULES
struct u64_option state_session_next_module_sequence(struct state_session *self, size_t index);
// Commit one subscription value without spending the resource's end token. The book still owns
// cancellation when its gate closes or arguments change.
bool state_session_publish_module_value(struct state_session *self, struct core_data_capability cap, struct plan_value value, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Commit one value of a shared subscription for all its readers in one turn, or for none.
bool state_session_publish_shared_value(struct state_session *self, struct core_data_capability_list readers, struct plan_value value, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// The resource that takes `value`, with the position the value gets there.
bool state_session_sample_reader(struct state_session *self, struct core_data_capability cap, const struct plan_value *value, struct size_core_data_capability_u64_triple *out, struct action_fault_u32_event_error_trap *error);
bool state_session_commit_sample(struct state_session *self, struct size_core_data_capability_u64_triple_list readers, struct plan_value value, struct f64_option now, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
#endif
bool state_session_settle_reply(struct state_session *self, struct core_data_capability cap, struct plan_value_core_data_failure_result value, bool (*before_settlement)(void *context, struct core_turn *, struct state_state *, struct core_fault *error), void *context, struct delivered *out, struct action_fault_u32_event_error_trap *error);
struct book *state_session_data(struct state_session *self);
struct book *state_session_data_mut(struct state_session *self);
// Whether root resource `index` currently holds a live-confirmed answer (`current(r)`).
bool state_session_is_resource_current(struct state_session *self, size_t index);
const struct plan_value *state_session_resource_value(struct state_session *self, size_t index);
// A live update wait joins an outstanding publication. A virtual clock has no presenter and
// observes the timer's nominal beat.
struct f64_due_pair_option state_session_due_for_clock(struct state_session *self, bool live);
// First deadline that can run application work during a seek.
struct f64_due_pair_option state_session_task_due(struct state_session *self, bool live);
// Visit each eligible item through the cutoff. Returns `false` if the per-advance timer fire
// limit was exhausted before all due items ran.
bool state_session_visit_due(struct state_session *self, double through, bool (*visit)(void *context, struct state_session *, double, struct due), void *context);
// Cap total fires for a live clock or consecutive fires at one timestamp for a seek. Recheck
// publication after each action. Even a timer in this batch can create a new update before the
// next timer is considered.
bool state_session_visit_clock_due(struct state_session *self, double through, bool limit_total, bool live, bool (*visit)(void *context, struct state_session *, double, struct due), void *context);
// A host can shorten the cutoff to finish the current deadline, then resume with the fires
// already charged to the same advance. Lend the caller its entire engine between firings so it
// can present each turn and deliver the layout observations the next action reads.
bool state_session_visit_clock_batch_on_state_session_true_4294967295(struct state_session *owner, struct state_session *(*session)(void *context, struct state_session *), void *session_context, double through, bool limit_total, bool live, size_t fires, bool (*visit)(void *context, struct state_session *, double, struct due, double *), void *visit_context);
// Mark a mutation's queued head as deferred (stalled) or ready again.
bool state_session_defer_due_mutation(struct state_session *self, size_t index, bool deferred);
// Run the first due action, queue head, or timer in its own transaction.
bool state_session_run_due(struct state_session *self, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Run the first due action, queue head, or timer with explicit live-clock parameters.
bool state_session_run_due_at(struct state_session *self, bool live, double cutoff, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Drained work events for turn records; empty on products without data links.
struct events state_session_work_events(struct state_session *self);
// ---- engine/core-plan/src/state/delivered.rs ---------------------------------------------------

// The plan has a region that matches at the places of a delivered list (`delivered_regions`).
enum : uint32_t { DELIVERED = 2048 };
// The plan's keyed regions that match at the places of a delivered list, each with the resource
// whose list that is. A product's links name these, so it holds no rule that finds them. The
// region's rows are kept, which an unkept region's are rendered whole; its subject is the
// resource read whole, which a declared fetch answers with a list; and its key reads nothing
// beyond its item and index.
struct u32_u32_pair_list delivered_regions(const struct plan *p);
// The plan's one outer region, where that is a keyed one and the root's only content.
struct u32_option delivered_sole(const struct plan *p);
// The keyed regions whose rows a session keeps: the plan's one outer region, and in each node
// inside it every region that can render as the first whose rows are the node's children,
// directly or in conditions, where every keyed region around that node is kept too. A root with
// other content keeps each of its lists, in its nodes and conditions too, unless the plan has a
// panel or a window. Two conditions count as independent of each other. In a plan with panels
// such a region must be its node's only content. A window's rows hold no region but the rows of a
// section. A region reached through a panel is none of these: it is made with the occurrence that
// holds the panel, or not at all while the panel waits.
struct u32_list delivered_kept(const struct plan *p);
// The admission of a plan by `links`: refused where the links are another plan's and a region
// they name is not as they have it, since matching trusts the region's number. Each body of a
// plan asked here is linked, and its regions have an interval.
struct vm_admission delivered_admitted(const struct plan *p, const struct core_plan_links *links, struct vm_admission a);
// `links`, with the occurrences its plan's links name: `delivered_rows` or `delivered_tabs`, told
// its `delivered_regions`.
struct region_links delivered_delivering(struct region_links links, bool (*occurrences)(struct any, const struct plan *, uint32_t, struct core_eval_scope *, struct template_kept *, struct occurrences *out, struct trap *error));
// `delivered_rows` of a region of `crate::TAB_REGIONS`.
bool delivered_tabs(struct any program, const struct plan *p, uint32_t region, struct core_eval_scope *scope, struct template_kept *kept, struct u32_option (*from)(const struct plan *, uint32_t), struct occurrences *out, struct trap *error);
struct delivered_landing_option delivered_landing_of(const struct plan_value *source);
const struct plan_value *state_state_landing(struct state_state *self, const struct plan *plan);
// Keep no landing.
void state_state_rest(struct state_state *self, const struct plan *plan);
// Whether `answer` to `target` is what its decoder read, against the list its resource holds
// still: each list is known by its allocation.
bool state_state_lands(struct state_state *self, const struct plan *plan, struct core_data_target_option target, const struct plan_value_core_data_failure_result *answer);
// The mutations whose sources a session reserves: the plan's, and after them one for a landing.
size_t delivered_mutations(bool data, uint32_t select, const struct plan *p);
// A new session's source of a landing, where `mask` is of the links that name its lists.
void delivered_named(struct state_state *state, const struct plan *plan, uint32_t mask);
// `data::Staging::reply` of the answer, or of the list whose landing the turn shows. Where that
// is the held list, it is staged and found unchanged. The decoder of any other compared the two
// and found that they differ, and a turn stages one value for a resource: a value of another kind
// is staged, which no comparison reads a list for, and gives the list its place.
bool delivered_stage_reply(struct staging *staging, struct core_turn *turn, size_t resource, struct plan_value_core_data_failure_result answer, struct core_fault *error);
// What the target of a reply holds.
const struct plan_value *state_session_held(bool data, uint32_t select, struct state_session *self, struct core_data_target target);
// A reply decoded against the value its resource holds. A list is asked for its places, and what
// the decoder answers is kept for the turn that delivers it, until one commits.
struct plan_value_option state_session_decode_http(struct state_session *self, struct core_data_capability cap, struct u8_list body);
// The list decoder’s change record, available until the delivery turn consumes it.
const struct plan_value *state_session_decoded(struct state_session *self);
struct plan_value_core_data_failure_result state_session_http_answer(struct state_session *self, struct core_data_capability cap, struct u8_list body);
// Before the turn that delivers `answer`: where it is what its decoder read, the landing stands
// for it, and the door reads no element of it. No other answer's turn is shown one. Answers the
// outcomes before that turn and whether a landing took over `answer`.
struct size_bool_pair state_session_show(bool data, uint32_t select, struct state_session *self, struct core_data_capability cap, struct plan_value_core_data_failure_result *answer);
struct instances_context_plan_value_option state_state_mutation_context(struct state_state *self, size_t index);
// ---- engine/core-plan/src/state/feeds.rs -------------------------------------------------------

// Ask feed `index` again. Nothing on screen changes, so no settlement runs.
bool state_session_ask_feed(struct state_session *self, size_t index, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
struct book_mut_size_pair_option state_session_feed(struct state_session *self, struct core_data_target target);
// What a reply to `target` with this answer is; none when its source is not live. `same` is a
// status that says the answer on screen still holds.
struct hearing_option state_session_hearing(struct state_session *self, struct core_data_target target, struct u8_list_slice_option_pair_option answer, bool same);
// Whether resource `index` already holds `answer`.
bool state_session_shows(struct state_session *self, size_t index, const struct plan_value *answer);
// Whether a reply to `target` is kept from the screen: the `same` answer again, or a failure that
// may pass.
bool state_session_hides_reply(struct state_session *self, struct core_data_target target, bool same);
// Spend `cap` at `now` and leave the resource as it is.
bool state_session_pass_over(struct state_session *self, struct core_data_capability cap, struct f64_option now, struct action_fault_u32_event_error_trap *error);
// Schedule the ask that follows a reply to `target`.
void state_session_heard(struct state_session *self, struct core_data_target target, struct heard heard);
// Stop asking while the page is hidden, and ask at once when it or its focus returns. The server
// holds nothing for a hidden page. Answers whether the next deadline moved.
bool state_session_show_feeds(struct state_session *self, bool hidden, bool focused);
// ---- engine/core-plan/src/state/geometry.rs ----------------------------------------------------

void keyboard_follow(struct keyboard *self, const struct native_band *owner, struct f64_x4 arg2);
uint8_t geometry_measurement_fields(const struct plan *plan, const struct resources_row *row, struct slice family);
bool geometry_hierarchy(const struct plan *plan);
bool geometry_wants(const struct plan *plan, const struct resources_row *row, struct slice group, struct slice name);
bool geometry_wants_guide(const struct plan *plan, const struct resources_row *row);
bool geometry_reads_resource(const struct plan *plan, struct slice source, struct slice_list names);
// Corner insets and view regions need more than the controller's four edges.
struct geometry_insets geometry_insets(const struct plan *plan);
// A keyboard read can be the only reason to sample a mounted controller.
bool state_geometry_geometry_keyboard(const struct plan *plan);
struct plan_value_option geometry_projection_optional(struct geometry_projection self, uint32_t ty, bool available, struct plan_value_option (*read)(void *context, uint32_t), void *context);
struct plan_value_option geometry_projection_wrap(struct geometry_projection self, uint32_t inner, bool available, struct plan_value value);
struct plan_value_option geometry_numbers_2(const struct plan *plan, uint32_t ty, struct slice_x2 names, struct f64_x2 values);
struct plan_value_option geometry_numbers_4(const struct plan *plan, uint32_t ty, struct slice_x4 names, struct f64_x4 values);
double geometry_points(int32_t units);
extern const struct slice_list GEOMETRY_AXES;
extern const struct slice_list EDGES;
struct plan_value_option state_geometry_keyboard(struct geometry_projection fields, uint32_t ty, struct keyboard_option keys);
struct plan_value_option geometry_project(const struct plan *plan, const struct resources_row *row, const struct geometry_reading *reading);
// The literal element id a reader names, if the rest of its arguments are ones it takes.
struct slice_option geometry_target(const struct plan *plan, const struct resources_row *row);
struct plan_value_option geometry_checked(const struct plan *plan, const struct resources_row *row, struct plan_value_option (*project)(const struct plan *, const struct resources_row *, const struct geometry_reading *));
struct slice geometry_target_name(const struct plan *plan, size_t index);
bool geometry_request_view_measurement(const struct plan *plan, const struct resources_row *row, size_t index, struct slice family, struct slice_size_map *targets, struct geometry_request_view_measurement_list *requests, struct size_option *out, struct slice *error);
bool geometry_request_slot_id_u32_f32_x4_x3_triple(const struct plan *plan, const struct resources_row *row, size_t index, struct slice family, struct slice_size_map *targets, struct geometry_request_slot_id_u32_f32_x4_x3_triple_list *requests, struct size_option *out, struct slice *error);
bool geometry_samples_new(const struct plan *plan, struct plan_value_option (*project)(const struct plan *, const struct resources_row *, const struct geometry_reading *), struct geometry_samples **out, struct slice *error);
struct geometry_entry *geometry_samples_entry(const struct geometry_samples *self, size_t index);
struct plan_value_option geometry_samples_answer(const struct geometry_samples *self, size_t index);
struct slice_slot_id_option_map_option geometry_targets(const struct plan *plan, const struct reader_projection *reader, const struct geometry_samples *samples);
const struct geometry_samples *state_session_geometry_samples(struct state_session *self);
bool state_session_reads_geometry(struct state_session *self);
bool state_session_reads_native_chain(struct state_session *self);
bool state_session_reads_native_hierarchy(struct state_session *self);
bool state_session_reads_keyboard_geometry(struct state_session *self);
bool state_session_reads_safe_geometry(struct state_session *self);
struct u32_option state_session_mount_stamp(struct state_session *self, const struct reader_projection *reader, struct slot_id slot);
bool state_session_commit_view_regions(struct state_session *self, struct slice *error);
// Combine readers of the same element before sampling its native view.
struct slot_id_u8_pair_option state_session_next_view_target(struct state_session *self, size_t *cursor);
bool state_session_set_view_geometry(struct state_session *self, struct slot_id slot, uint32_t generation, struct i32_x4_x5_option regions, struct i32_x4_option guide);
// One visit per literal scroll id, even when readers request different fields.
struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option state_session_next_scroll_target(struct state_session *self, size_t *cursor);
// What the readers of one scroller ask for, and what the host last said.
struct u8_u32_f32_x4_x3_pair_option_pair_option state_session_scroll_request(struct state_session *self, struct slot_id slot);
bool state_session_set_scroll_geometry(struct state_session *self, struct slot_id slot, uint32_t generation, struct f32_x4_x3_option values);
// Settle geometry after the producing commit, before freezing the next scene. Changes to the
// generation alone never demand a new answer. `travel` says how far a scroller's content has
// moved across and down.
bool state_session_prepare_geometry(struct state_session *self, struct host_publication *host, struct env_layout_env_native_snapshot_option_bool_triple (*environment)(void *context), void *environment_context, struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id), void *travel_context, struct slice *error);
// ---- engine/core-plan/src/state/geometry/chain.rs ----------------------------------------------

extern const struct slice_list CHAIN_KINDS;
// Physical left and right widths in layout units on a validated allocation.
struct i32_x2_option native_band_bar_widths(const struct native_band *self);
bool native_band_validate(struct native_band_list entries, bool appkit);
struct u32_option chain_unbounded(const struct plan *plan, uint32_t ty);
struct plan_value_option chain_entry(struct geometry_projection fields, uint32_t ty, size_t index, const struct native_band *band);
struct plan_value_option chain_project(struct geometry_projection fields, uint32_t ty, const struct geometry_reading *reading);
struct native_report native_snapshot_report(const struct native_snapshot *self);
struct native_report native_report_chain(struct native_band_list bands);
struct native_snapshot_option native_report_snapshot(struct native_report self);
bool native_report_valid(struct native_report self);
// AppKit views can report negative safe area. Screen and content-layout obstructions still
// describe nonnegative distances.
bool native_report_valid_appkit(struct native_report self);
bool native_report_validate(struct native_report self, bool appkit);
struct plan_value_option chain_reserved(struct geometry_projection fields, uint32_t ty, const struct geometry_reading *reading);
// ---- engine/core-plan/src/state/geometry/visible.rs --------------------------------------------

#define VISIBLE_FIELD TEXT("visibleKeys")
struct watch_option watch_new(const struct plan *plan, const struct resources_row *row);
bool visible_reads(const struct plan *plan, const struct resources_row *row);
// The share of a row that has to show, zero for any part of it. There is none for a resource that
// does not read the rows.
struct f64_option visible_threshold(const struct plan *plan, const struct resources_row *row);
struct plan_value_option visible_keys(const struct plan *plan, uint32_t ty, struct plan_value_list_option keys);
struct slot_id_watch_ref_pair_list state_session_watches(struct state_session *self);
// Whether the plan reads the rows that show in a list.
bool state_session_reads_visible_rows(struct state_session *self);
// Whether the scroll of `id` moves a list inside it whose visible rows are read.
bool state_session_moves_visible_rows(struct state_session *self, struct slot_id id);
// The list moved. Every report counts until the rows that show are read again, which can wait for
// the host to draw a scene.
void state_session_forget_quiet_rows(struct state_session *self, struct slot_id id);
// Narrow a list's quiet interval to the offsets that keep every answer about its rows.
struct f64_f64_pair_option state_session_visible_quiet(struct state_session *self, struct slot_id id, struct f64_f64_pair interval);
// ---- engine/core-plan/src/state/guards.rs ------------------------------------------------------

const struct route_ops *route_ops_selected(void);
const struct route_ops *route_ops_selected_false(void);
bool guards_committed_reset(struct core_route_routes *routes, const struct plan_value *previous, const struct plan_value *next);
bool guards_prepare_windows(struct core_route_routes *routes, struct slice_plan_value_list_pair_list *commands, struct action_fault_u32_event_error_trap *error);
// After a `reset` only the host's own readings still count.
void guards_settled_end_answers(struct guards_settled *self, const struct plan *plan);
bool guards_lower_guards(const struct plan *p, struct state_state *state, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct size_set *out, struct slice *error);
// Every hop answers the original request, including its fragment (LLP 1212.001 D1).
struct slice guards_guard_redirect_url(const struct plan *plan, const struct route_entry *asked, size_t target_idx);
// Evaluate all guards on `route_idx` outermost-to-innermost, short-circuiting on first `Hold` or
// `Redirect`. Fails closed on any non-`Bool(true)` or trap (`LLP 1212.001` D1/D2).
struct single_verdict guards_eval_route_rules(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, struct size_set settled, struct image_option *scope, size_t route_idx);
// The tabs of `clean` that no guard lets anyone into and that hold only the tab's own address.
struct slice_set_option guards_still_clean(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, const struct guards_settled *arg3, const struct router *router);
struct size_option guards_route_index(struct core_route_routes *routes, struct slice name);
// Check every one of `visits` (bottom to top, outermost to innermost guards; `LLP 1212.001`
// D1/D2).
enum tab_guard_verdict guards_check_visits(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, struct size_set settled, struct route_entry_ref_list visits);
// Check every one of `visits` (bottom to top, outermost to innermost guards; `LLP 1212.001`
// D1/D2).
enum tab_guard_verdict guards_check_visits_false(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, struct size_set settled, struct route_entry_ref_list visits);
struct slice_option guards_tab_root_name(const struct route_table *table, size_t idx);
bool guards_same_place(const struct router *a, const struct router *b);
// Evaluate route guards for active and background tabs in a bounded DAG fixpoint (`<=
// routes.len()` hops), preserving original `?next=` across hops, handling depth-1 `Hold ->
// Redirect` safely, and failing closed on any redirect refusal (`LLP 1212.001` D1/D2).
struct guard_writes_option guards_evaluate_active_and_tabs(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, struct guards_settled *settled, bool boot);
// ---- engine/core-plan/src/state/held.rs --------------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
struct held_call_option state_session_hold(struct state_session *self, struct slot_id target, enum event_kind kind, struct plan_value payload);
struct open_swipe_list state_session_open_swipes(struct state_session *self);
struct open_swipe_list *state_session_open_swipes_mut(struct state_session *self);
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair state_session_run_held(struct state_session *self, struct held_call HeldCall, struct f64_option now);
#endif
// ---- engine/core-plan/src/state/hooks.rs -------------------------------------------------------

// Visit each mounted slot in document order, including rows without a plan site.
struct u32_slot_id_pair_list hooks_preorder(const struct reader_projection *reader, struct slot_id_list roots);
// Attach a store before boot. A plan without a store uses its initializers.
void boot_admitted_set_root_settings(struct boot_admitted *self, struct root_settings *settings);
// The attached store, for a host that shares it between sessions.
struct root_settings *boot_admitted_root_settings(const struct boot_admitted *self);
// Open a modal dialog by `id` (for declarative `command="show-modal"` invoker buttons).
void state_session_open_modal(struct state_session *self, struct slice id);
// What this turn can read from the last layout. A hook can evaluate write arguments outside the
// admitted plan, so it can read all of it.
struct layout_reads state_session_layout_reads(struct state_session *self);
// Install what actions can measure in one publication.
void state_session_set_action_geometry(struct state_session *self, struct geometry_geometry geometry);
#if EXACT_SELECTION_EVENTS || !EXACT_CORE_PRODUCT
// Accept each selection of an editor once, in the host's order.
bool state_session_observe_selection(struct state_session *self, uint64_t revision);
#endif
// Settle explicit root-slot writes and journal lines as one transactional turn.
bool state_session_write_slots(struct state_session *self, struct u32_plan_value_pair_list writes, struct slice_list journal, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Read a root slot's committed value by its declared Contract name.
const struct plan_value *state_session_slot_by_name(struct state_session *self, struct slice name);
// Read a root derive's committed value by its declared Contract name.
const struct plan_value *state_session_derive_by_name(struct state_session *self, struct slice name);
// Read a scalar resource's settled value by its declared Contract name.
const struct plan_value *state_session_resource_by_name(struct state_session *self, struct slice name);
// Return `(pending, failed, current, value, failure_message)` for resource `name` from the
// committed state graph.
struct bool_bool_bool_plan_value_slice_option_tuple_option state_session_resource_snapshot(struct state_session *self, struct slice name);
// The projection reads (pending, placeholder, current, value, failure). A released value stays in
// the plan until the projection reads it.
struct bool_bool_bool_plan_value_option_slice_option_tuple_option state_session_resource_snapshot_at(struct state_session *self, size_t i);
// Return the encoded `(action_id << 32) | pc` of the last `StoreSlot` that wrote `slot` during
// the most recent action invocation.
struct u64_option state_session_last_write_pc(struct state_session *self, uint32_t slot);
// Clear recorded action write PCs so non-action turns do not inherit them.
void state_session_clear_last_write_pcs(struct state_session *self);
struct u32_instances_context_plan_value_ref_pair_option state_session_mounted_context(struct state_session *self, struct slot_id slot);
struct plan_value_option state_session_evaluate_mounted(struct state_session *self, const struct instances_context_plan_value *ctx, struct plan_code expr);
// Evaluate all currently mounted `Canvas` nodes whose declared surface is in `drawers`, returning
// `(slot_id, surface_name, arg_names, arg_values)` in document preorder.
struct slot_id_slice_slice_list_plan_value_list_tuple_list state_session_evaluate_canvas_surfaces(struct state_session *self, struct slot_id_list roots, struct slice_set drawers);
// ---- engine/core-plan/src/state/hooks/geometry.rs ----------------------------------------------

bool geometry_geometry_read(const struct geometry_geometry *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
struct plan_value geometry_record(struct f64_x4_option rect);
// ---- engine/core-plan/src/state/host_reads.rs --------------------------------------------------

// Why layout refused the last refused turn: the box, and the solver's words or the repair.
struct slice host_reads_layout_refusal(const struct core_session *core, const struct scene_names_names *names, enum layout_refusal_key key);
struct core_plan_paint_reader state_session_style_reader(struct state_session *self);
// Read the admitted router through Contract's settled router slot.
struct core_route_routes_ref_plan_value_ref_pair_option state_session_route(struct state_session *self);
const struct plan_value *state_session_slot(struct state_session *self, uint32_t id);
const struct plan_value *state_session_derive(struct state_session *self, uint32_t id);
struct slice state_session_layout_refusal(struct state_session *self, enum layout_refusal_key key);
// Read a repeated declaration and the test name from the same keyed row.
struct u32_option_slice_option_pair state_session_display_site(struct state_session *self, struct slot_id id);
struct bool_slice_option_pair_option state_session_role(struct state_session *self, struct slot_id id);
// The instant of a `time`, in Unix milliseconds, and its format.
struct f64_slice_pair_option state_session_live_time(struct state_session *self, struct slot_id id);
// Dialog IDs currently opened via `showModal(...)` commands.
struct slice_list_option state_session_open_modals(struct state_session *self);
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
// Belongs to the last committed action, never to the host command queue.
bool state_session_stopped_key(struct state_session *self);
#endif
// Commands executed by committed actions (`(name, args)`).
struct slice_plan_value_list_pair_list state_session_commands(struct state_session *self);
// Drain pending host commands executed by committed actions.
struct slice_plan_value_list_pair_list state_session_drain_commands(struct state_session *self);
// Drain commands whose names match `pred` in one single ordered pass, leaving all other queued
// commands untouched (`LLP 1258.001` D3).
struct slice_plan_value_list_pair_list state_session_drain_matching_commands(struct state_session *self, bool (*pred)(void *context, struct slice), void *context);
// An element reveal and a virtual list seek share a command name, but belong to different
// consumers. Keep the order of both subsequences.
struct slice_plan_value_list_pair_list state_session_drain_command_overloads(struct state_session *self, bool (*pred)(void *context, struct slice, size_t), void *context);
// Re-prepend previously drained host commands ahead of any commands enqueued later.
void state_session_restore_commands(struct state_session *self, struct slice_plan_value_list_pair_list prior);
// Drain only pending host commands matching `target`, preserving all other commands (such as
// `close`) for the host to consume.
struct plan_value_list_list state_session_drain_named_commands(struct state_session *self, struct slice target);
// Drop uncollected launches before the next continuation can add its own.
void state_session_discard_launches(struct state_session *self);
// Refuse `showModal` / `close` commands whose target is absent or not a dialog/popover. `close`
// can also name a search field.
void state_session_select_dialog_commands(struct state_session *self, const struct core_plan_links *links);
// Whether the last turn or its mutation continuations reset the router (LLP 1212.000 D4).
bool state_session_take_did_reset(struct state_session *self);
// Evaluate `route_guards` against `router` across ALL visits on ALL retained tabs (`LLP 1212.000`
// D4, `LLP 1212.001` D1/D2).
enum tab_guard_verdict state_session_check_guards_all_tabs(struct state_session *self, const struct router *router);
// Update or clear a replaced image box's host-reported natural size in points.
bool state_session_set_intrinsic_size(struct state_session *self, struct slot_id id, struct f32_f32_pair_option size, struct core_verdict *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
// Replace the natural size and the first baseline that a native view reported.
bool state_session_set_native_measurement(struct state_session *self, struct slot_id id, struct f32_f32_pair_option size, struct f32_option baseline, struct core_verdict *error);
#endif
// Apply the host's measurements together so layout sees one complete batch.
bool state_session_set_intrinsic_sizes(struct state_session *self, struct slot_id_f32_f32_pair_option_pair_list sizes, struct core_verdict *error);
// Cover or uncover native route headers in layout without mutating authored styles.
bool state_session_set_covered_headers(struct state_session *self, struct slot_id_list leaving, struct slot_id_list entering, struct core_verdict *error);
// Close an open modal dialog by `id` (for host-driven Escape / backdrop dismiss).
bool state_session_close_modal(struct state_session *self, struct slice id);
#if !EXACT_CORE_PRODUCT
// The open dialogs that actions closed since the last call, in order. None on a host that takes
// dialog commands.
struct closed_dialog_list state_session_take_closed_dialogs(struct state_session *self);
#endif
// ---- engine/core-plan/src/state/list.rs --------------------------------------------------------

void measured_reads_settle(struct measured_reads *self);
void measured_reads_record(struct measured_reads *self, size_t row, struct size_set reads);
void measured_reads_forget(struct measured_reads *self, size_t row);
void zeroes_arm(struct zeroes *self);
void zeroes_disarm(struct zeroes *self);
void zeroes_rollback(struct zeroes *self);
bool zeroes_contains(const struct zeroes *self, struct slice key);
void zeroes_insert(struct zeroes *self, struct slice key);
void zeroes_remove(struct zeroes *self, struct slice key);
// Every key, each removed.
struct slice_list zeroes_take(struct zeroes *self);
struct index_turn index_turn_arm(struct list_list *list);
void index_turn_drop(struct index_turn *self);
struct tabs_facts_ref_list realized_panel_facts(const struct realized *self, struct list_list *old);
void realized_count_superseded(const struct realized *self, const struct table_work_table_work *work);
struct tabs_facts_ref_list list_list_panel_facts(struct list_list *self);
struct slice list_list_node_path(struct list_list *self);
bool prepared_list_realize(struct prepared_list *self, struct list_list *old, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, size_t limit, struct realized *out, struct trap *error);
bool prepared_list_place(struct prepared_list self, struct realized realized, struct list_list *old, const struct rows_program *program, struct core_turn *turn, struct slot_id parent, const struct instances_instances_plan_value *previous, struct list_patch *out, struct rows_failure *error);
struct trap list_corrupt(enum index_error arg0);
struct list_list *list(struct any value);
struct list_list *list_mut(struct any value);
bool list_below(struct slice parent, struct slice path);
struct region_links list_select(const struct plan *p, uint32_t parent, struct region_links link);
extern const struct fns LIST_FNS;
void list_patch_install(struct list_patch self, struct list_list *target, struct instances_instances_plan_value *live);
void list_standing_visit(struct list_standing *self);
// Reads the row `stands` read at the same index, so it counts no visit.
struct slice_option list_standing_identity(struct list_standing *self, size_t index, const struct plan_value *key);
struct size_option list_standing_stands(struct list_standing *self, size_t index, const struct plan_value *item);
struct slice list_standing_at(struct list_standing *self, size_t index);
struct size_option list_standing_unique_len(struct list_standing *self, bool arg1);
struct size_option list_standing_identity_index(struct list_standing *self, struct slice id);
void list_list_prime(struct list_list *self, const struct core_turn *turn, struct slot_id parent);
bool list_list_new(struct sole_site *site, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, size_t limit, struct core_tree_node_plan_value_list_list_list_pair *out, struct trap *error);
bool list_list_reads_any(struct list_list *self, struct size_set cells);
// The owner, a mounted row or a measurement reads this cell.
bool list_list_subscribes(struct list_list *self, size_t cell);
struct size_list list_list_body_cells(struct list_list *self);
bool list_list_prepare(struct list_list *self, struct sole_site *site, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, struct size_set changed, struct slice_u32_plan_value_map_map writes, struct prepared_list *out, struct trap *error);
bool list_list_stage(struct list_list *self, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct list_patch *out, struct rows_failure *error);
void list_list_apply_anchor(struct list_list *self, struct placement_restored to);
size_t list_list_len(struct list_list *self);
const struct template_keyed *list_list_get_row(struct list_list *self, size_t index);
// The row at `index` as this list holds it: the one a turn's key ran, or the kept one.
const struct template_keyed *list_list_row(struct list_list *self, size_t index);
// Take the rows whose keys ran or were pushed/popped into the membership, in place once this list
// alone holds it.
void list_list_fold(struct list_list *self);
// Read the subject again and take its rows. Returns the keys the turn compared and the kept rows
// it read: while the order stands or only ends are added/removed, work and allocation stay
// proportional to the changed rows; a general reorder rebuilds the index.
bool list_list_replace(struct list_list *self, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, bool body_changed, struct u64_u64_pair *out, struct trap *error);
bool list_list_children(struct list_list *self, struct core_plan_list_child_list *out, struct trap *error);
bool list_list_window_children(struct list_list *self, struct core_plan_list_child_list_size_range_x4_pair *out, struct trap *error);
void list_list_placed(struct list_list *self, const struct core_turn *turn, struct slot_id parent);
struct list_mount_key list_list_mount_key(struct list_list *self, struct core_plan_list_child child);
struct slice list_list_key(struct list_list *self, struct core_plan_list_child child);
bool list_list_charge_row(struct list_list *self, size_t total, size_t row, size_t limit, size_t *out, struct trap *error);
struct size_option list_list_prior_mounts(struct list_list *self, struct list_list *old, struct core_plan_list_child arg2);
bool list_list_realize(struct list_list *self, struct core_plan_list_child_list window, struct list_list *old, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, bool enclosing_changed, size_t limit, struct realized *out, struct trap *error);
const struct windows *state_session_windows(struct state_session *self);
// A live scroll mounts rows at the input sample even when it has no listener.
bool state_session_measure_window_at(struct state_session *self, struct slot_id id, double offset, struct window_target target, struct f64_option now, struct window_feedback *out, struct action_fault_u32_event_error_trap *error);
struct slot_id_option state_session_shown_target(struct state_session *self, const struct node_numbers *numbers, uint32_t node, uint32_t generation);
// ---- engine/core-plan/src/state/list/feedback.rs -----------------------------------------------

#define APPKIT_OPENING_RESERVE 0.125
#define APPKIT_OPENING_TRAVEL 1200.0
enum : size_t { APPKIT_OPENING_ROWS = 24 };
double feedback_physical_max(const struct size_index *index, const struct scroll_port *port);
// The height of all rows, mounted or not, and of the padding around them.
double feedback_extent(const struct size_index *index, const struct scroll_port *port);
double feedback_row_width(const struct scroll_port *port);
struct window_reader_option window_reader_new(struct state_state *state);
struct list_list_ref_instances_instances_plan_value_ref_pair_option window_reader_get(struct window_reader self, struct slot_id id);
struct scroll_placement_request_option window_reader_request(struct window_reader self, struct slot_id id);
bool window_reader_counts(struct window_reader self, struct slot_id id);
struct u32_option window_reader_total_count(struct window_reader self, struct slot_id id);
struct u32_option window_reader_generation(struct window_reader self, const struct core_session *core, struct slot_id id);
struct window_reader_option state_session_window_reader(struct state_session *self);
struct window_reader_option state_session_unnamed_windows(struct state_session *self);
struct slot_id_list_list_ref_pair_list state_session_mounted_lists(struct state_session *self);
struct slot_id_list_list_ref_pair_list window_reader_lists(struct window_reader_option reader);
struct list_list *state_session_list(struct state_session *self, struct slot_id id);
// Whether the action of this list's `reorderdrop` takes the keys of all the rows that move.
bool state_session_drops_several(struct state_session *self, struct slot_id id);
// The identities (`"s:card-1"`) of the rows that a drop of `item` moves, in the order of the
// source, and the row in front of which they land, or `None` for the end. The full index holds
// them also when they are out of the window. There is no answer for a row that a list does not
// have, or when every row would stay where it is.
struct slice_list_slice_option_pair_option state_session_reorder_drop(struct state_session *self, struct slot_id source, struct slot_id target, struct slice item, struct slice_option before, bool several);
#if CORE_PLAN_LIST_SELECTION
struct size_list_option state_session_selected_with(struct state_session *self, struct list_list *list, size_t at);
#else
struct size_list_option state_session_selected_with(struct state_session *self, struct list_list *arg1, size_t arg2);
#endif
// Hold the scroll position when the next edit moves these rows, as the drop showed it.
void state_session_list_remember_reorder_drop(struct state_session *self, struct slot_id id, struct slice_set rows);
// Mounted virtualized list container slots (`LLP 1251.000`). Returns empty with zero code linked
// when `WINDOWS == 0`.
struct slot_id_list state_session_virtualized_list_slots(struct state_session *self);
struct list_rows_option state_session_list_rows(struct state_session *self, struct slot_id id);
// The reading row's cumulative displacement across keyed edits and measurements.
struct f64_option state_session_list_shift(struct state_session *self, struct slot_id id);
// Seek a virtualized list window named by `id="list_id"` to the logical row matching `key`. When
// multiple sibling or nested windows share `list_id`, resolves `(list_id, key)` together before
// moving any window so an unrelated sibling is never scrolled or misrouted.
bool state_session_seek_window_by_id(struct state_session *self, struct slice list_id, const struct plan_value *key, bool *out, struct action_fault_u32_event_error_trap *error);
// Return the mounted wrapper, materializing a distant list window when needed. An explicit offset
// counts from its top. One that ends far outside the row counts from the row there.
bool state_session_reveal_row(struct state_session *self, struct slice list_id, const struct plan_value *key, struct slice block, const struct plan_value *outer, struct f64_option offset, bool smooth, struct slot_id_f64_option_pair_option *out, struct action_fault_u32_event_error_trap *error);
bool state_session_seek_row(struct state_session *self, struct slice list_id, const struct plan_value *key, struct slice block, const struct plan_value *outer, struct f64_option offset, enum seek how, struct slot_id_f64_option_pair_option *out, struct action_fault_u32_event_error_trap *error);
bool state_session_hostless_lists(struct state_session *self);
// A mounted row can replace an estimate and move the target. A native presenter aligns the
// measured wrapper and reports the actual offset.
bool state_session_settle_window(struct state_session *self, struct slot_id id, struct f64_option (*target)(void *context, struct state_session *), void *context, struct action_fault_u32_event_error_trap *error);
struct list_list_mut_instances_instances_plan_value_mut_pair_option state_session_window_mut(struct state_session *self, struct slot_id id);
// Whether an edit resized a mounted row, or a picture that loaded resized one above the reader. A
// host keeps the rows on screen only if the scene that moves them carries their displacement.
// Compare frames, because the index can hold estimates after an edit.
bool state_session_rows_resized(struct state_session *self, struct list_list *list, const struct size_index *index);
// Return the offset and target to prepare before publication. Preparation measures the visible
// rows without firing scroll or reach handlers.
struct f64_window_target_pair_option state_session_window_preparation(struct state_session *self, struct slot_id id);
// The event names the authored key, never an index identity or an overscan row.
struct plan_value_f64_pair_option state_session_first_visible_row(struct state_session *self, struct slot_id id, double offset, double height);
struct f64_f64_pair_option state_session_window_position(struct state_session *self, struct slot_id id);
// A native inset can move the clip past the last full window of rows. Retain that reading without
// extending the measured index.
void state_session_observe_native_offset(struct state_session *self, struct slot_id id, double offset);
struct f64_f64_pair_option state_session_observed_window_position(struct state_session *self, struct slot_id id);
// The height of the content of a virtual list.
struct f64_option state_session_window_extent(struct state_session *self, struct slot_id id);
// Whether a mounted row of the window was rendered again since its height was last measured, so
// that the extent it reports may be stale until a report measures it.
bool state_session_window_remeasures(struct state_session *self, struct slot_id id);
// An earlier refill for slow UIKit samples inside the ordinary quiet interval. Edge retention can
// keep the same mounted rows through the next refill.
struct f64_f64_pair_option state_session_window_coast_interval(struct state_session *self, struct slot_id id);
// Scroll offset interval along the main axis over which the currently mounted, measured window
// keeps its buffer and crosses no active end-edge threshold.
struct f64_f64_pair_option state_session_window_quiet_interval(struct state_session *self, struct slot_id id);
void state_session_rearm_window(struct state_session *self, struct slot_id id, enum event_kind kind);
bool state_session_report_window(struct state_session *self, struct slot_id id, double offset, struct window_feedback *out, struct action_fault_u32_event_error_trap *error);
// Preparation measures the rows without reporting a position or consuming an edge.
bool state_session_measure_window(struct state_session *self, struct slot_id id, double offset, struct window_target target, struct window_feedback *out, struct action_fault_u32_event_error_trap *error);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
struct slot_id_slice_pair_option state_session_list_row(struct state_session *self, struct slot_id row);
#endif
// Only a live index can confirm deletion (Some(None)). A missing window or unavailable geometry
// gives no answer.
struct f64_option_option state_session_list_item_top(struct state_session *self, struct slot_id id, struct slice ident);
// ---- engine/core-plan/src/state/list/feedback/reveal.rs ----------------------------------------

// The clip offset that shows a span of content, as the hosts align it: scroll padding keeps as
// much clearance as leaves the span visible.
double reveal_align(struct slice block, double from, double port, struct f64_x2 arg3, struct f64_x2 arg4);
// A scroller's scroll padding, or a target's scroll margin, above and below.
struct f64_x2 state_session_clearance(struct state_session *self, struct slot_id id, bool margin);
// Where a list's clip stands. AppKit can move between reports. Use the prepared row position
// there, excluding the pending anchor movement that a reveal cancels.
struct f64_option state_session_clip_start(struct state_session *self, struct list_list *list);
// The offset at which a list shows a target of its content with that target's margins.
struct f64_option state_session_landing(struct state_session *self, struct slot_id id, struct slice block, struct f64_option start, struct f64_x2 arg4, struct f64_x2 margins);
// An offset within a list's range.
struct f64_option state_session_reach(struct state_session *self, struct slot_id id, double at);
// The mounted row at an offset of the clip, and that offset from the row's top. The list's own
// padding belongs to the row beside it.
struct slot_id_f64_option_pair_option state_session_row_at(struct state_session *self, struct slot_id id, double at);
// Mount the rows that the windowed list around an element will show when a host reveals it.
bool state_session_prepare_reveal(struct state_session *self, struct slot_id target, struct slice block, bool smooth, struct action_fault_u32_event_error_trap *error);
struct size_option list_list_goal(struct list_list *self, const struct size_index *index);
// The window keeps a row that is on screen by itself.
void list_list_reach_goal(struct list_list *self, const struct size_index *index, double height);
// Whether a smooth reveal reports on its way. AppKit jumps a viewport or more at once.
bool list_list_glides_to(struct list_list *self, struct f64_option start, double offset, float port);
// ---- engine/core-plan/src/state/list/feedback/window.rs ----------------------------------------

bool list_list_row_window(struct list_list *self, const struct size_index *index, double height, struct list_index_window *out, enum index_error *error);
struct size_size_pair_option list_list_contiguous_rows(struct list_list *self);
// Whether mounted rows, and no spacer, fill the port at this scroll offset. The margin covers a
// host that aligns the row inside its own insets.
bool list_list_fills_port_at(struct list_list *self, const struct size_index *index, double offset);
struct size_list list_list_mounted_row_indices(struct list_list *self);
struct size_f64_pair_option list_list_opening_extension(struct list_list *self, const struct size_index *index, double height);
struct size_option list_list_opening_side(struct list_list *self, const struct size_index *index, double height);
void list_list_appkit_scroll_lead(struct list_list *self, const struct size_index *index, struct list_list *old, double step, bool reports);
bool list_list_feedback(struct list_list *self, double height, struct f64_f64_pair before, struct size_range_x4 bands, bool handles_start, bool handles_end, struct window_feedback *out, struct core_fault *error);
// ---- engine/core-plan/src/state/list/forest.rs -------------------------------------------------

size_t forest_pending_bytes(struct forest_pending *self);
struct slice_tabs_facts_ref_list_pair_option forest_pending_panel_facts(struct forest_pending *self, struct forest_window *old);
struct window_hook *forest_row_hook(struct forest_sites *sites);
bool forest_sites_keeps(const struct forest_sites *self, const struct plan *arg1, uint32_t region, bool arg3);
bool forest_sites_tracks_owned(const struct forest_sites *self);
void forest_sites_entered_fill(const struct forest_sites *self);
bool forest_sites_selects_panels(const struct forest_sites *self);
bool forest_sites_keeps_window(const struct forest_sites *self, uint32_t region);
void forest_sites_begin(struct forest_sites *self);
// The refusal is bare: the binding or region that charged it names its site.
bool forest_sites_charge_outer(struct forest_sites *self, const struct plan *arg1, size_t bytes, struct trap *error);
void forest_sites_release_outer(struct forest_sites *self, size_t bytes);
size_t forest_sites_outer_bytes(const struct forest_sites *self);
bool forest_sites_retain(struct forest_sites *self, struct slice path, size_t outer);
bool forest_sites_collects_panel_facts(const struct forest_sites *self);
void forest_sites_panel_facts(struct forest_sites *self, struct any facts);
struct any_list_option forest_sites_window_facts(const struct forest_sites *self, struct slice node);
bool forest_sites_render(struct forest_sites *self, struct forest *arg1, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *arg6, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
bool forest_sites_placed(struct forest_sites *self, struct slice key, struct slot_id id);
void forest_sites_replaced(struct forest_sites *self, struct slot_id_list ids);
void forest_sites_retiring(struct forest_sites *self, struct slot_id_list ids);
void forest_sites_released(struct forest_sites *self, struct slot_id_list ids);
bool forest_sites_schedules(const struct forest_sites *self);
bool forest_sites_before_kept(struct forest_sites *self, const struct plan *p, struct slot_id node, struct u32_option child, struct core_eval_scope *scope, const struct core_turn *turn, struct trap *error);
bool forest_sites_scroll(struct forest_sites *self, struct slot_id id, struct list_list next, struct core_plan_list_child_list window, struct index_turn armed, const struct plan *p, struct core_eval_scope *scope, struct rows_failure *error);
struct forest_landing forest_sites_into_landing(struct forest_sites self);
struct forest_sites forest_sites_resume(struct forest_sites self, struct forest_landing landing);
bool forest_sites_new_window(const struct forest_sites *self, struct sole_site *site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, size_t limit, struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error);
bool forest_sites_realize(const struct forest_sites *self, struct forest_window *old, struct prepared_list *prepared, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, size_t limit, struct realized *out, struct trap *error);
bool forest_sites_prepare(const struct forest_sites *self, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct forest_pending_core_tree_node_plan_value_list_pair *out, struct trap *error);
bool forest_sites_order_affected(const struct forest_sites *self, const struct core_turn *turn, struct u32_list_slot_id_pair_list *out, struct core_fault *error);
struct slice_u32_plan_value_map_map forest_sites_prepare_turn(struct forest_sites *self, const struct table_work_table_work *work);
void forest_sites_release(struct forest_sites *self, struct slot_id id, size_t bytes);
bool forest_sites_prepare_kept(const struct forest_sites *self, struct slot_id id, const struct sole_site *site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, size_t limit, struct forest_pending *out, struct trap *error);
void forest_sites_preserve(struct forest_sites *self, struct ready prepared);
bool forest_sites_place(struct forest_sites *self, struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list nodes, const struct instances_instances_plan_value *old, struct instances_instances_plan_value *live, const struct siblings_plan_value *siblings, struct core_fault *error);
bool forest_sites_stage(struct forest_sites self, bool whole, const struct plan *p, struct core_turn *turn, struct core_eval_scope *scope, struct forest_changes *out, struct rows_failure *error);
bool forest_sites_ready(struct forest_sites *self, bool whole, const struct plan *p, const struct core_turn *turn, struct core_eval_scope *scope, const struct region_change *change, struct ready *out, struct rows_failure *error);
bool forest_sites_stage_ready(struct forest_sites self, struct ready ready, struct core_turn *turn, struct forest_changes *out, struct rows_failure *error);
uint64_t forest_slot_key(struct slot_id id);
struct slot_id forest_slot(uint64_t key);
struct slot_id_option forest_registry_find(const struct forest_registry *self, struct slice path);
void forest_registry_insert(struct forest_registry *self, struct slot_id id, struct forest_window window, const struct table_work_table_work *work);
void forest_registry_remove(struct forest_registry *self, struct slot_id id, struct slice path, const struct table_work_table_work *work);
// Whether a panel the windows' selection reads waits: one outside the windows, or one in a
// mounted window row.
bool windows_waits(const struct windows *self);
struct windows windows_new(struct u32_set regions, size_t sources, struct window_link_option select);
struct forest_sites windows_sites(const struct windows *self, struct rows_program program, struct size_set changed, struct slice_u32_plan_value_map_map writes, struct any kept);
#if CORE_PLAN_LIST_SELECTION
struct list_list *windows_at_site(const struct windows *self, const struct sole_site *site);
#endif
struct slot_id_option windows_write_owner(const struct windows *self, struct slice address);
bool windows_reads_changed(const struct windows *self, struct size_set changed);
struct slot_id_set windows_affected(const struct windows *self, struct size_set changed, struct slice_u32_plan_value_map_map writes, const struct table_work_table_work *_work);
struct forest_window *windows_get(const struct windows *self, struct slot_id id);
struct slot_id_list_list_ref_pair_list windows_lists(const struct windows *self);
struct forest_window *windows_get_mut(struct windows *self, struct slot_id id);
struct tabs_facts_ref_list_option windows_row_panel_facts(const struct windows *self, struct slice path);
struct forest_window *windows_owner(const struct windows *self, const struct core_session *core, struct slot_id id);
struct u32_option windows_generation(const struct windows *self, const struct core_session *core, struct slot_id id);
// Every window's instances as `changes` leave them, or as they stand.
struct instances_instances_plan_value_ref_list windows_lives(const struct windows *self, const struct forest_changes *changes);
const struct instances_instances_plan_value *windows_instances(const struct windows *self, const struct core_session *core, struct slot_id id);
size_t forest_budget_remaining(struct forest_budget self);
size_t forest_budget_remaining_for_outer(struct forest_budget self);
bool forest_budget_remove(struct forest_budget *self, size_t old, struct core_fault *error);
void forest_budget_uncharge(struct forest_budget *self, size_t bytes);
bool forest_budget_charge(struct forest_budget *self, size_t bytes, uint32_t region, struct trap *error);
bool forest_budget_check(struct forest_budget self, uint32_t region, struct trap *error);
void forest_subscriptions_change(struct forest_subscriptions *self, const struct windows *windows, struct slot_id id, struct list_list *old, struct list_list *new, const struct table_work_table_work *work);
void forest_subscriptions_install(struct forest_subscriptions self, struct windows *windows);
struct list_list *forest_changes_edited_list(struct forest_changes *self, struct slot_id id);
bool forest_changes_is_empty(const struct forest_changes *self);
void forest_changes_install(struct forest_changes self, struct windows *windows);
// ---- engine/core-plan/src/state/list/generations.rs --------------------------------------------

struct slot_id_list generations_walk_subtree(struct generations_walk *self, const struct core_turn *turn, struct slot_id root);
void generations_mounts_keep_or_take(struct generations_mounts *self, struct slot_id node);
// The generation after the last is 1, and never zero: no mount is refused for its number.
void generations_mounts_take(struct generations_mounts *self, struct slot_id node);
void generations_mounts_retire(struct generations_mounts *self, struct slot_id_list removed);
void generations_mounts_exchange(struct generations_mounts *self, struct list_mounted_list *mounted, struct slot_id_list inserted, struct slot_id_list retired, struct generations_walk *walk, const struct core_turn *turn);
// ---- engine/core-plan/src/state/list/invalidation.rs -------------------------------------------

bool enclosing_change_refreshes_rows(enum enclosing_change self);
bool list_list_enclosing_reads(struct list_list *self, struct size_list reads, struct slice_u32_plan_value_map_map writes);
enum enclosing_change list_list_enclosing_change(struct list_list *self, const struct plan *p, const struct sole_site *site);
// Invalidate only the mounted rows that read a changed cell when a strict subset of mounted rows
// depend on `changed` and no offscreen measured row reads `changed` (e.g. a streaming tail
// message or inline widget cell), avoiding O(N) whole-index invalidation (`LLP 1210.000` D6.3,
// S1).
bool list_list_invalidate_for_changes(struct list_list *self, struct list_list *old, struct size_index *index, struct size_set changed, enum index_error *error);
bool list_list_invalidate_row(struct list_list *self, struct size_index *index, struct slice id, enum index_error *error);
bool list_list_invalidate(struct list_list *self, struct size_index *index, enum index_error *error);
// ---- engine/core-plan/src/state/list/nodes.rs --------------------------------------------------

struct properties_field_plan_value_option_pair nodes_style(struct style_prop_id p, struct plan_value v);
struct properties_field_plan_value_option_pair nodes_column(enum generated_prop_id id, struct plan_value v);
struct properties_field_plan_value_option_pair_list nodes_fields(struct list_list *list, struct core_plan_list_child child);
struct core_tree_node_plan_value nodes_view(struct list_list *list, struct core_plan_list_child child, struct core_tree_node_plan_value_list children);
// The space of rows that are not in the scene.
struct core_tree_node_plan_value nodes_spacer(struct slice key, double height);
struct core_tree_node_plan_value nodes_container(struct slice key, struct properties_field_plan_value_option_pair_list fields, struct core_tree_node_plan_value_list children);
// ---- engine/core-plan/src/state/list/place.rs --------------------------------------------------

bool list_list_place(struct list_list self, struct list_list *old, const struct rows_program *program, struct core_turn *turn, struct slot_id parent, const struct instances_instances_plan_value *previous, struct realized realized, struct list_patch *out, struct rows_failure *error);
// ---- engine/core-plan/src/state/list/placement.rs ----------------------------------------------

// UIKit and AppKit consume scene requests. Android links the consumer for windowed products.
#define PLACEMENT_PLACES (!EXACT_WASM && (!EXACT_ANDROID_CANVAS || (EXACT_NATIVE && EXACT_ANDROID_PLACEMENT)))
// Points per physical pixel when the host does not say: a 2x display.
#define PIXEL 0.5
struct placement_restored placement_restored_moved(double offset, double by);
// Whether the wrappers do not show the host how far the reader's rows moved.
bool core_plan_placement_placement_counts(struct core_plan_placement_placement *self);
// The rows at the reader's line moved inside their section.
void core_plan_placement_placement_move_section(struct core_plan_placement_placement *self, double by);
struct core_plan_placement_placement core_plan_placement_placement_new(const struct lists_options *options);
double core_plan_placement_placement_staged(struct core_plan_placement_placement *self);
void core_plan_placement_placement_displace(struct core_plan_placement_placement *self, double by);
double core_plan_placement_placement_unapplied(struct core_plan_placement_placement *self);
void core_plan_placement_placement_reveal(struct core_plan_placement_placement *self, bool nearest);
bool list_list_follow_anchor(struct list_list *self);
// Only edits need the old tops. Ordinary movement keeps the single index lookup in
// capture_anchor.
void list_list_remember_rows(struct list_list *self, const struct size_index *index, double at);
bool list_list_restore_edit(struct list_list *self, const struct size_index *index, double at, double port, const struct anchor *anchor, struct size_option (*resolve)(void *context, size_t), void *context, struct placement_restored *out, enum index_error *error);
struct f64_window_target_pair list_list_prepare_current(struct list_list *self, const struct size_index *index);
// A gesture may begin after preparation but before the host applies the first request. Cover that
// position even on an idle edit.
struct f64_option list_list_deferred_offset(struct list_list *self);
bool list_list_deferred_bands(struct list_list *self, const struct size_index *index, double height, struct size_range_x3 *out, enum index_error *error);
// Subscribe separately from the keys. A policy-only change must not walk the membership, and an
// append must capture its anchor under the new policy.
bool list_list_read_follow(struct list_list *self, const struct plan *p, struct core_eval_scope *scope, struct trap *error);
// Whether every row a port of `viewport` shows at the end has a measured extent.
bool placement_end_measured(struct list_list *list, const struct size_index *index, double viewport);
#if EXACT_HOST_APPKIT
// A top that AppKit will write after placement supersedes a competing end.
void state_session_note_list_top(struct state_session *self, struct slot_id id);
#endif
struct f32_option state_session_list_top(struct state_session *self, struct slot_id id);
// Which offset to measure before publication and how to follow its movement. Settling the
// destination measures the deferred host band in the same pass.
struct f64_window_target_pair_option state_session_list_preparation(struct state_session *self, struct slot_id id);
struct list_list *state_session_placing_mut(struct state_session *self, struct slot_id id);
// A visible target can leave the clip still. Mark its lists for the next projection so it can
// withdraw any published requests.
void state_session_reveal_list_ancestors(struct state_session *self, struct slot_id target);
// Run the planner and record the request this projection carries. Return whether it changed since
// the previous projection.
bool state_session_publish_list(struct state_session *self, struct slot_id id, double pixel, bool offer_end);
// Whether a request changed or AppKit needs one to resolve an element reveal.
bool state_session_placements_moved(struct state_session *self, bool offer_end);
struct scroll_placement_request_option state_session_list_request(struct state_session *self, struct slot_id id);
// Record a host's report of a list's position and return that offset in core's frame, including
// edits before the next publication.
double state_session_report_list(struct state_session *self, struct slot_id id, double offset, double maximum, bool live, double pixel);
// Record a host's answer to a request, or with sequence 0 the input epoch a gesture began or
// ended in. Return whether the request changed and the window offset to prepare when the reveal
// left the clip still.
struct bool_f64_option_pair state_session_acknowledge_list(struct state_session *self, struct slot_id id, struct ack ack);
// ---- engine/core-plan/src/state/list/render.rs -------------------------------------------------

bool window_reads_keeps(const struct window_reads *self, const struct plan *p, uint32_t region, bool needs_parent);
bool window_reads_tracks_owned(const struct window_reads *self);
struct row_style_option *window_reads_row_style(struct window_reads *self, uint32_t region);
void window_reads_entered_fill(const struct window_reads *self);
bool window_reads_collects_panel_facts(const struct window_reads *self);
void window_reads_panel_facts(struct window_reads *self, struct any facts);
bool window_reads_keeps_window(const struct window_reads *self, uint32_t arg1);
bool window_reads_selects_panels(const struct window_reads *self);
void window_reads_begin(struct window_reads *self);
bool window_reads_charge_outer(struct window_reads *self, const struct plan *arg1, size_t bytes, struct trap *error);
void window_reads_release_outer(struct window_reads *self, size_t bytes);
bool window_reads_render(struct window_reads *self, struct forest *arg1, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
struct size_set row_facts_reads(const struct row_facts *self);
bool row_facts_changed(const struct row_facts *self, struct list_list *list, size_t index, const struct plan *p, struct core_eval_scope *scope, struct core_eval_scratch *scratch, struct size_set changed);
// Whether a section that moved between two places, each an index and the length of its list,
// takes other margins. The first and the last section have their own.
bool list_list_changed_edge(struct list_list *self, struct size_size_pair arg1, struct size_size_pair arg2);
// Read the rows of a section's loop without building one.
bool list_list_read_rows(struct list_list *self, size_t i, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, struct section_option *out, struct trap *error);
#if CORE_PLAN_LIST_SELECTION
bool list_list_render(struct list_list *self, struct core_plan_list_child child, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, size_t left, struct size_set_option *initial, struct rendered_child *out, struct trap *error);
#else
bool list_list_render(struct list_list *self, struct core_plan_list_child child, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, size_t left, struct rendered_child *out, struct trap *error);
#endif
// ---- engine/core-plan/src/state/list/section.rs ------------------------------------------------

// A release whose plan has no such list omits this code.
#define LINKED true
// A section with at most this many rows is built whole.
enum : size_t { SECTION_WHOLE = 16 };
// The height of a row until the first rows of the list are measured.
#define SECTION_ROW 44.0
struct slice_option section_standing_identity(const struct section_standing *self, size_t index, const struct plan_value *key);
struct size_option section_standing_stands(const struct section_standing *self, size_t index, const struct plan_value *item);
struct slice section_standing_at(const struct section_standing *self, size_t index);
struct section section_new(const struct plan_value *item, uint32_t card, double estimate);
// Take the rows that the section's loop has now. A row keeps its extent under its key.
void section_take(struct section *self, struct occurrences found);
// Every known height becomes an estimate.
void section_forget(struct section *self);
// The reader has not seen a row that only now comes into the scene, unless its height is known.
void section_enter(struct section *self, const struct section *scene);
struct size_option section_position(const struct section *self, struct slice identity);
double section_extent(const struct section *self, size_t row);
double section_sum(const struct section *self, struct size_range rows);
// The top and bottom of a row below the section's top.
struct f64_x2 section_span(const struct section *self, size_t row);
double section_height(const struct section *self);
bool section_sliced(const struct section *self);
// The rows in a band, or the row nearest to it.
struct size_range section_slice(const struct section *self, struct section_band band);
// The row at a distance from the section's top, or the row nearest to it.
size_t section_row_at(const struct section *self, double at);
struct f64_x2 section_wanted_spacers(const struct section *self);
// Whether every row in the scene has been measured.
bool section_settled(const struct section *self);
// The nodes in the section's card, the spacers included.
struct slot_id_slot_id_slot_id_list_triple_option section_children(const struct section *self, const struct core_session *core, struct slot_id wrapper);
// The first node of a row in the scene.
struct slot_id_option section_slot(const struct section *self, const struct core_session *core, struct slot_id wrapper, size_t row);
// The section with the extents that layout gave the rows in the scene. A hidden row takes no
// space.
struct section_option section_measure(const struct section *self, const struct core_session *core, struct slot_id wrapper);
// How far the rows in the view at `at` moved between two states of the section. After a
// measurement the first one that the reader has seen tells it. After an edit the one that moved
// least does, so a row that the edit carried away does not take the reader along. If all of them
// left, the reader stays at the same place of the section.
double section_moved(const struct section *self, const struct section *after, double at, double port);
// An edit can move the reader's row inside its section. Take the window there before the edit
// reaches the scene. Returns whether the window moved.
bool prepared_list_follow_section(struct prepared_list *self, struct list_list *old, const struct realized *realized, bool *out, enum index_error *error);
struct sections sections_new(const struct plan *p, uint32_t list);
bool sections_grouped(const struct sections *self);
struct section *sections_get(const struct sections *self, struct slice key);
void sections_put(struct sections *self, struct slice key, struct section_option section);
void sections_retain(struct sections *self, bool (*held)(void *context, struct slice), void *context);
// The known heights in these sections become estimates.
void sections_forget(struct sections *self, bool (*changed)(void *context, struct slice), void *context);
double sections_estimate(const struct sections *self);
// Render the wanted rows of the section's loop between their spacers.
bool section_slice_render(struct section_slice *self, struct sole *hook, const struct sole_site *site, uint32_t card, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
// Whether a region repeats the rows in the card of one of this list's sections.
struct u32_option list_list_section_rows(const struct plan *p, uint32_t list, uint32_t region);
const struct section *list_list_section(struct list_list *self, size_t row);
// The reader's port with a share of the window's lead, as `row` sees it.
struct section_band list_list_band(struct list_list *self, size_t row, double share);
struct section_slice_option list_list_slice(struct list_list *self, size_t row, const struct rows_program *program, const struct instances_instances_plan_value *previous);
// Whether the rows that a mounted section has in the scene still serve the reader. They stand
// until the reader has used half of the lead.
bool list_list_section_stands(struct list_list *self, size_t row);
// Keep what a render or a reveal read of a section.
void list_list_take_section(struct list_list *self, size_t row, struct section_option section);
// Keep a render of a section that replaces what the `scene` has of it.
void list_list_place_section(struct list_list *self, size_t row, struct section_option section, struct list_list *scene);
void list_list_drop_sections(struct list_list *self);
// Learn the height of a section that is not in the scene, so that a reveal can reach a row in it.
void list_list_expect_section(struct list_list *self, size_t row, struct section section);
// Take a section's height before layout measures it.
bool list_list_expect_height(struct list_list *self, struct size_index *index, size_t row, double height, enum index_error *error);
// Whether layout measured these rows of the list and every row inside a mounted section.
bool list_list_rows_measured(struct list_list *self, const struct size_index *index, struct size_range rows);
// The top and bottom of a row of the list, or of a row inside one of its sections.
struct f64_x2_option list_list_span(struct list_list *self, const struct size_index *index, size_t row, struct size_section_ref_pair_option inside);
bool list_list_sections_stand(struct list_list *self);
bool list_list_sections_measured(struct list_list *self);
// Read a mounted section's rows. Returns the section's height with the spacers that its next
// render gives it.
struct f64_option list_list_measure_section(struct list_list *self, const struct core_session *core, size_t row, struct slot_id wrapper);
// The section at the reader's line and the reader's distance from its top. Every pass of one edit
// reads the same section. A reader at the start stays there.
struct size_f64_pair_option list_list_read_section(struct list_list *self, const struct size_index *index, double offset);
// How far a later state of the section at the reader's line moved the rows there.
double list_list_moved_inside(struct list_list *self, struct size_f64_pair arg1, double port, const struct section *after);
// The stretches of the list where a mounted section has no rows in the scene.
struct f64_x2_list list_list_unbuilt(struct list_list *self, const struct size_index *index);
// ---- engine/core-plan/src/state/list/selection.rs ----------------------------------------------

#if CORE_PLAN_LIST_SELECTION
struct plan_value list_list_ordered(struct list_list *self, const struct selection_binding *binding, const struct plan_value *previous, struct plan_value_list values);
bool list_list_project_selection(struct list_list *self, const struct plan *p, struct core_eval_scope *scope, size_t i, struct size_set_option *initial, struct core_tree_node_plan_value_list *nodes, struct size_set *reads, struct trap *error);
struct selection_binding_option selection_binding_at(const struct plan *p, uint32_t region);
// The keys in `value`, or `None` while the list is out of its selection mode.
struct plan_value_list_option selection_binding_held(const struct selection_binding *self, const struct plan_value *value);
struct plan_value selection_binding_selection(const struct selection_binding *self, const struct plan_value *previous, struct plan_value_list keys);
// A slot of the root, or of the visit or other component instance around a list.
struct plan_value_option selection_bound(struct state_state *state, struct size_plan_value_map changes, const struct instances_context_plan_value *context, uint32_t slot);
// Map an old position through the retained runs of a pending membership edit. With no runs, gaps
// between fresh rows retain their previous positions.
struct size_option selection_retained_position(size_t i, const struct occurrences *edit);
// Towards the first row, and not the last.
enum : uint8_t { UP = 1 };
// Shift: the rows that are selected stay.
enum : uint8_t { KEYS_EXTEND = 2 };
// Option: as far as the list goes.
enum : uint8_t { TO_END = 4 };
// Select All.
enum : uint8_t { ALL = 8 };
struct action_intents_option state_state_initial_selection(struct state_state *self, const struct plan *plan);
struct u32_plan_value_list_instances_context_plan_value_triple state_session_press_row(struct state_session *self, const struct row_selection *row, struct plan_value_option mouse);
bool state_session_refusals(struct state_session *self, struct list_list *list, size_t arg2);
// A range leaves out a disabled row, also one that is not built. AppKit's table does the same
// with each row that its delegate refuses.
bool state_session_refuses_selection(struct state_session *self, struct list_list *list, size_t row);
struct row_selection_option state_session_row_selection(struct state_session *self, struct slot_id target);
struct list_selection_option state_session_list_selection(struct state_session *self, struct list_list *list);
bool row_selection_editing(const struct row_selection *self);
bool list_selection_editing(const struct list_selection *self);
// The action that a step takes, and the row that it reached. The rules are those of AppKit's
// table (`NSTableView`), which leaves out each row that its delegate refuses.
struct u32_plan_value_list_size_option_triple list_selection_change(const struct list_selection *self, struct selection_step_option step, bool (*refuses)(void *context, size_t), void *context);
// The selected rows after a step, the row where the next range starts, and the row that the arrow
// keys go on from. `None` is a step that changes nothing.
struct size_set_size_option_size_option_triple_option list_selection_stepped(const struct list_selection *self, struct selection_step step, struct size_set before, bool (*refuses)(void *context, size_t), void *context);
bool staging_reconcile_selection(struct staging *self, struct core_turn *turn, struct slice_u32_plan_value_map_map *locals, struct operands *styles, struct u32_option *refused_style, bool *out, struct rows_failure *error);
#endif
// ---- engine/core-plan/src/state/list/tall.rs ---------------------------------------------------

#define TALL_ROWS (!(EXACT_HOST_APPKIT || EXACT_ANDROID_CANVAS))
// The share of a viewport by which the ordinary lead exceeds the refill guard.
extern const double SHARE;
bool tall_row(const struct size_index *index, size_t row, double height);
// The tall row behind the reader that this report would release while fewer rows enter. It stays
// until a row enters, which can then take its views in the same revision (LLP 1172.002 E4). A
// second measurement of the same position keeps it.
struct size_option list_list_passed_row(struct list_list *self, struct list_list *old, const struct size_index *index, double step, double height);
// ---- engine/core-plan/src/state/list/visible.rs ------------------------------------------------

void visible_cut(struct f64_x4 *clip, struct f64_x2 arg1, struct f64_x4 arg2);
// Whether the rows of a list wait to be measured. Its reading stays until they are.
bool state_session_rows_unsettled(struct state_session *self, struct slot_id id);
// The keys of the rows that show at least `threshold` of their area, or any of it for zero.
struct visible_shown_option state_session_shown_rows(struct state_session *self, struct slot_id id, double threshold, struct owner_block_option document, struct f64_x2 (*travel)(void *context, struct state_session *, struct slot_id), void *context);
// Whether `ancestor` holds this list, so that its scroll moves the rows.
bool state_session_holds(struct state_session *self, struct slot_id ancestor, struct slot_id list);
// ---- engine/core-plan/src/state/locale.rs ------------------------------------------------------

#if CORE_PLAN_LOCALIZED
struct device *device_sample(const struct plan *plan, const struct host_facts *facts, const struct device *old);
struct str_id device_table(const struct device *self);
// Take the language that a person chose in an earlier session. An update can drop the picker, and
// then the choice too.
void device_restore(struct device *self, const struct plan *plan, struct root_settings *store);
struct u32_plan_value_pair_option device_format(const struct device *self, const struct plan *plan, struct slice table);
bool device_command(const struct device *self, const struct plan *plan, struct plan_value_list args, size_t pc, struct u32_plan_value_pair_list *writes, struct choice *out, struct trap *error);
struct slice locale_regional(const struct host_facts *facts);
// Refresh only the exactTime readers of the resolved table or its direction. The caller restores
// the previous projection if any later part of this turn refuses.
struct slice_option locale_project(const struct plan *plan, struct state_state *state, struct u32_plan_value_pair_list writes, struct size_demand_map *demands);
#endif
// ---- engine/core-plan/src/state/modals.rs ------------------------------------------------------

struct slice_list modals_open(const struct modals *self);
void modals_show(struct modals *self, struct slice id);
// Returns whether the dialog was open.
bool modals_close(struct modals *self, struct slice id);
// Close the dialog for an action. Keep the close if the engine has to send its event.
void modals_close_from_action(struct modals *self, struct slice id, bool _keep);
#if !EXACT_CORE_PRODUCT
struct closed_dialog_list modals_take_closed(struct modals *self);
#endif
// ---- engine/core-plan/src/state/mount.rs -------------------------------------------------------

bool mount_prepare_style(const struct core_plan_links *links, const struct plan *plan, struct bindings_row binding, bool paint, struct computed_mounted at, struct bound_style **out, struct slice *error);
bool mount_boot_admitted(const struct boot_admitted *admitted, struct session_inputs inputs, struct constraints space, struct slice location, double now_ms, bool (*launch_rooted)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error), struct viewport_geometry split_geom, struct host_facts_option host_facts, const struct kept_image *kept_seed, struct carry_seed *carry, struct state_session *out, struct slice *error);
bool mount_stateful(struct state_session session, const struct boot_admitted *admitted, struct u32_list order, struct u32_size_pair_option marker, const struct launch_scene *launch, struct slice location, struct core_data_viewport_sample viewport_sample, bool (*launch_rooted)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out, struct slice *error), struct viewport_geometry split_geom, struct host_facts_option host_facts, struct carry_seed *carry, const struct kept_image *kept_seed, struct state_session *out, struct slice *error);
bool mount_windowed_parent(const struct plan *plan, uint32_t parent);
struct plan_value_option mount_restored_setting(const struct plan *plan, struct state_state *state, size_t index);
// ---- engine/core-plan/src/state/results.rs -----------------------------------------------------

extern const struct results_visits VISITS;
bool results_intent_stage(struct results_intent self, const struct plan *plan, struct state_state *state, const struct instances_context_plan_value *context, const struct plan_value *next, struct slice_u32_plan_value_map_map *locals, struct slice_list *journal, struct u64_u64_pair_results_receiver_pair_option *out, struct action_fault_u32_event_error_trap *error);
void state_state_commit_results(struct state_state *self, const struct plan *plan, struct u64_u64_pair_results_receiver_pair_option opening);
// ---- engine/core-plan/src/state/reveals.rs -----------------------------------------------------

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// Answers the ticket of this reveal. No ticket is used twice.
uint32_t reveals_waiting_wait(struct reveals_waiting *self, struct slice command, struct plan_value_list held, struct slice_list around);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS) && EXACT_MOTION_RESULTS
// The `id` of the element whose motion `command` waits for, and the values that its action gets.
struct plan_value_option_plan_value_list_pair reveals_moved(struct slice command, struct plan_value_list args);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// The host's `selected start end`.
struct slice_f64_x2_pair_option reveals_selected(struct slice answer);
// Note the row of a windowed list that a reveal goes to, until the host sets off for it.
void state_session_aim_reveal(struct state_session *self, uint32_t ticket, struct slot_id_option row);
#endif
#if (!EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS) && EXACT_MOTION_RESULTS
// The motion of `ticket` was superseded, so its action never runs.
void state_session_forget_motion(struct state_session *self, uint32_t ticket);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// Run the action that waits for `ticket`. A second answer finds nothing to run. Neither does an
// answer whose action needs the state of a row or component that is gone.
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option state_session_finish_reveal(struct state_session *self, uint64_t ticket, struct slice outcome, struct f64_option now);
#endif
// ---- engine/core-plan/src/state/root_font.rs ---------------------------------------------------

const struct named_named *root_font_readers(struct core_plan_links links, struct slice_size_map used);
struct root_font_size_option root_font_size_parse(const struct plan_value *value);
bool root_font_size_resolve(struct root_font_size self, struct body_font host, struct body_font *out, struct core_fault *error);
struct root_font root_font_new(const struct plan *plan, struct u32_list order, struct body_font host, bool forward);
bool root_font_stage(const struct root_font *self, struct core_turn *turn, struct slice_plan_value_list_pair_list *commands, struct slice_list *journal, struct root_font_size_option *out, struct core_fault *error);
struct state_state_mut_root_font_mut_pair_option mounted_state_parts_mut(struct mounted_state *self);
bool mounted_state_effective(struct mounted_state *self, struct body_font host, struct body_font *out, struct action_fault_u32_event_error_trap *error);
bool mounted_state_resized(struct mounted_state *self, struct body_font host, struct unit_action_fault_u32_event_error_trap_result result, struct action_fault_u32_event_error_trap *error);
// ---- engine/core-plan/src/state/rows.rs --------------------------------------------------------

struct rows_failure rows_failure_from_core_fault(struct core_fault f);
struct rows_failure rows_failure_from_trap(struct trap t);
struct core_plan_rows_placement *forest_sites_borrow(struct forest_sites *self);
// The occurrence identity and the remaining path below it. Keys may contain delimiters.
struct slice_slice_pair_option rows_owner(struct slice path, struct slice address);
const struct core_plan_rows_rows *rows(struct any kept);
struct core_plan_rows_rows *rows_mut(struct any kept);
extern const struct fns ROWS_FNS;
bool rows_nest_keeps(const struct rows_nest *self, const struct plan *p, uint32_t region, bool needs_parent);
struct size_option rows_nest_roots(const struct rows_nest *self);
bool rows_nest_retain(struct rows_nest *self, struct slice arg1, size_t arg2);
bool rows_nest_beside(const struct rows_nest *self, uint32_t region);
bool rows_nest_keeps_window(const struct rows_nest *self, uint32_t region);
bool rows_nest_tracks_owned(const struct rows_nest *self);
void rows_nest_entered_fill(const struct rows_nest *self);
void rows_nest_panel_facts(struct rows_nest *self, struct any arg1);
bool rows_nest_collects_panel_facts(const struct rows_nest *self);
bool rows_nest_selects_panels(const struct rows_nest *self);
void rows_nest_begin(struct rows_nest *self);
bool rows_nest_charge_outer(struct rows_nest *self, const struct plan *p, size_t bytes, struct trap *error);
void rows_nest_release_outer(struct rows_nest *self, size_t arg1);
bool rows_nest_render(struct rows_nest *self, struct forest *forest, struct sole_site site, const struct plan *p, struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
// Run `f` with the scope's reads recorded apart; returns what `f` read, which the scope keeps as
// well.
bool rows_reading_tabs_tree(struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct tabs_tree *out, struct trap *error), void *context, struct tabs_tree_size_set_pair *out, struct trap *error);
// Run `f` with the scope's reads recorded apart; returns what `f` read, which the scope keeps as
// well.
bool rows_reading_occurrences(struct core_eval_scope *scope, bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error), void *context, struct occurrences_size_set_pair *out, struct trap *error);
bool rows_reading_with_bool(struct core_eval_scope *scope, struct size_set empty, bool (*f)(void *context, struct core_eval_scope *, bool *out, struct trap *error), void *context, struct bool_size_set_pair *out, struct trap *error);
bool rows_reading_with_size_option(struct core_eval_scope *scope, struct size_set empty, bool (*f)(void *context, struct core_eval_scope *, struct size_option *out, struct trap *error), void *context, struct size_option_size_set_pair *out, struct trap *error);
bool rows_reading_with_plan_value_option(struct core_eval_scope *scope, struct size_set empty, bool (*f)(void *context, struct core_eval_scope *, struct plan_value_option *out, struct trap *error), void *context, struct plan_value_option_size_set_pair *out, struct trap *error);
bool rows_reading_with_tabs_tree(struct core_eval_scope *scope, struct size_set empty, bool (*f)(void *context, struct core_eval_scope *, struct tabs_tree *out, struct trap *error), void *context, struct tabs_tree_size_set_pair *out, struct trap *error);
bool rows_reading_with_occurrences(struct core_eval_scope *scope, struct size_set empty, bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error), void *context, struct occurrences_size_set_pair *out, struct trap *error);
struct forest *rows_program_forest(const struct rows_program *self);
struct rows_program rows_program_new(struct state_state *state, struct kept_links links, struct any program, bool positions, bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id, const struct plan_value *, struct core_fault *error), void *context);
struct enclosing_list rows_program_window_frames(const struct rows_program *self, struct enclosing_list frames);
bool rows_program_place(const struct rows_program *self, struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list edits, const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *live, struct slot_id_list replaced, struct slot_id_list *out, struct core_fault *error);
// Render one occurrence and keep its nested regions.
bool rows_program_render(const struct rows_program *self, const struct plan *p, const struct core_plan_rows_rows *rows, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, const struct template_keyed *keyed, size_t index, size_t charged, struct rendered_nested_list_pair *out, struct trap *error);
// Render every occurrence, as a whole render does, and keep each; the rows' slots are kept by
// `Rows::placed` once the nodes are reconciled.
bool rows_program_whole(const struct rows_program *self, const struct plan *p, struct u32_slice_instances_context_plan_value_u16_size_tuple at, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_core_plan_rows_rows_pair *out, struct trap *error);
struct size_set rows_nested_cells(struct nested_list nested);
struct size_set *rows_share_reads(struct size_set **prev, struct size_set reads);
void recurring_visit(struct recurring *self);
bool rows_kept_same_keys(const struct rows_kept *self, const struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list nodes);
// The occurrence as its key last ran.
struct template_keyed rows_kept_keyed(const struct rows_kept *self);
// Every occurrence in order, each whose key stood taken from the one kept there.
struct template_keyed_list core_plan_rows_rows_every(const struct core_plan_rows_rows *self, struct occurrences items, struct recurring *kept);
// Every cell the rows read, nested regions included, as `patch` leaves them.
void core_plan_rows_rows_cells(const struct core_plan_rows_rows *self, const struct rows_patch *patch, struct size_set *into);
// Keep each occurrence's row slots after a whole render was reconciled at `parent`.
void core_plan_rows_rows_placed(struct core_plan_rows_rows *self, const struct core_turn *turn, struct slot_id parent);
// Whether a change to `cells` reaches anything the rows read.
bool core_plan_rows_rows_reads_any(const struct core_plan_rows_rows *self, struct size_list cells);
// The kept occurrence with this identity.
size_t core_plan_rows_rows_position(const struct core_plan_rows_rows *self, struct slice identity);
const struct rows_kept *core_plan_rows_rows_get(const struct core_plan_rows_rows *self, struct slice identity);
// The region's work for one turn: `Ok(None)` when it must render whole. `changed` holds every
// changed cell, the clock among them when it moved.
bool core_plan_rows_rows_turn(const struct core_plan_rows_rows *self, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct rows_patch_option *out, struct rows_failure *error);
// The region's charge once the turn is decided: every superseded charge (an occurrence removed or
// rendered again, a nested region turned) is deducted before the candidate total is checked
// against the limit, once.
bool core_plan_rows_rows_charged(const struct core_plan_rows_rows *self, struct rows_patch *patch, struct slice_rows_kept_pair_list inserted, struct rows_failure *error);
// Find each nested region's node under an occurrence's rows at `parent` and keep the region's row
// slots there.
void rows_nested_placed(const struct core_turn *turn, struct slot_id parent, struct slot_id_list slots, struct nested_list *nested);
// The slot of the node at `path` among `slots` at `parent` and the rows below them.
struct slot_id_option rows_find(const struct core_turn *turn, struct slot_id parent, struct slot_id_list slots, struct slice path);
// Every slot dropped by `patch` and its nested patches, added to `out`.
void rows_collect_dropped(const struct rows_patch *patch, struct slot_id_list *out);
bool rows_same_fields(struct properties_field_plan_value_option_pair_list old, struct properties_field_plan_value_option_pair_list new);
// Every slot at or under `id`, through the keyed collections mounted below it, added to `out`.
void rows_subtree(const struct core_turn *turn, struct slot_id id, struct slot_id_list *out);
// An occurrence copied into a new order, and one's item compared with the reply's: each read of a
// kept occurrence, counted in a development build.
struct template_keyed rows_copied(struct recurring *kept, const struct rows_kept *old);
const struct plan_value *rows_compared(struct recurring *kept, const struct rows_kept *old);
// ---- engine/core-plan/src/state/rows/beside.rs -------------------------------------------------

// How many rows a list has at least when a render keeps it. The work of a turn over the sites of
// fewer is small beside the rest of the turn.
enum : size_t { LEAST = 64 };
extern const struct fns BESIDE_FNS;
// Whether the region stands inside a row of another.
bool beside_in_row(const struct plan *p, uint32_t region);
// Whether the root has a list, wherever its content places it.
bool beside_has_lists(const struct plan *p);
// The root's sites and what the content among them reads.
bool beside_sites(struct core_eval_scope *scope, struct siblings_plan_value_mut_size_set_mut_pair *out, struct trap *error);
// Render the root's sites that do not stand, keeping each list among them.
bool beside_render(const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct u32_set *split, struct core_tree_node_plan_value_list_instances_instances_plan_value_beside_list_list_triple *out, struct trap *error);
// Render the content around the lists where a change or a write reaches it, and turn each list
// that stands in it. `Ok(None)` where a list has no turn of its own, or a whole render could
// refuse the turn at another place.
bool root_turn(const struct root *self, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct u32_set *split, struct beside_change_option *out, struct rows_failure *error);
// Count the list's rows and bytes at its site as `new`, where it counts `old`.
void beside_list_count(const struct beside_list *self, struct siblings_plan_value *parts, struct size_size_pair old, struct size_size_pair new);
// Whether the write at `address` is under one of the rows.
bool nested_owns(const struct nested *self, struct slice address);
// Find the node that holds a list of the root's at `root`, and the list's row slots.
void nested_place(struct nested *self, const struct core_turn *turn, struct slot_id root);
// The rows that stand after `patch`, which agree on a width, and the bytes they charge.
struct size_size_pair core_plan_rows_rows_size(const struct core_plan_rows_rows *self, const struct rows_patch *patch);
// ---- engine/core-plan/src/state/rows/install.rs ------------------------------------------------

const struct instances_instances_plan_value *rows_patch_staged_instances(const struct rows_patch *self);
// The staged instances, for an owner that installs them itself.
struct instances_instances_plan_value_option rows_patch_take_instances(struct rows_patch *self);
// Stage everything `patch` changes, before the commit.
void core_plan_rows_rows_prepare_install(const struct core_plan_rows_rows *self, struct rows_patch *patch, const struct instances_instances_plan_value *previous, bool alone);
// Stage the readers and the order `patch` leaves, its nested patches' first.
void core_plan_rows_rows_prepare(const struct core_plan_rows_rows *self, struct rows_patch *patch);
// Install a committed turn's patch: every record moves in as it was staged.
void core_plan_rows_rows_install(struct core_plan_rows_rows *self, struct rows_patch patch, struct instances_instances_plan_value *live);
// Put each rendered occurrence the patch holds where it stands, below `len`.
void core_plan_rows_rows_replace(struct core_plan_rows_rows *self, struct slice_rows_kept_option_pair_list *fresh, size_t len);
// ---- engine/core-plan/src/state/rows/leaves.rs -------------------------------------------------

// Prepare the complete candidate before the first write. If any field needs a new byte charge,
// all rows take the ordinary path together.
bool core_plan_rows_rows_retained_styles(const struct core_plan_rows_rows *self, struct forest *forest, const struct plan *p, const struct core_turn *turn, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct leaves_update_option *out, struct rows_failure *error);
bool core_plan_rows_rows_publish_styles(const struct core_plan_rows_rows *self, struct leaves_refresh updates, struct core_turn *turn, const struct instances_instances_plan_value *previous, const struct rows_program *program, struct rows_patch *patch, struct rows_failure *error);
bool core_plan_rows_rows_labels(const struct core_plan_rows_rows *self, const struct rows_program *program, struct forest *forest, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct rows_patch_option *out, struct rows_failure *error);
// Stage host-only leaf updates across all dirty occurrences before writing to `turn`. Tracks each
// distinct expression's byte-length delta, field values, and observed reads together so a refused
// turn leaves the prior charge and state intact.
bool core_plan_rows_rows_retained_host_styles(const struct core_plan_rows_rows *self, struct forest *forest, const struct plan *p, const struct core_turn *turn, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, bool all_readers_dirty, struct slice_set dirty, struct host_refresh_option *out, struct rows_failure *error);
bool core_plan_rows_rows_publish_host_styles(const struct core_plan_rows_rows *self, struct host_refresh updates, struct core_turn *turn, const struct instances_instances_plan_value *previous, const struct rows_program *program, struct rows_patch *patch, struct rows_failure *error);
struct rows_kept leaves_with_reads(const struct rows_kept *kept, struct size_set reads, size_t bytes);
struct i16_option leaves_pixel(double n);
struct u32_i16_i16_triple_option leaves_refresh_displacement(const struct leaves_refresh *self, struct u32_i16_i16_triple arg1, struct f64_list values);
// ---- engine/core-plan/src/state/rows/positions.rs ----------------------------------------------

#if EXACT_POSITIONS
struct f32_x2_option positions_pixels(const struct plan_value *value);
void state_session_settle_positions(struct state_session *self);
bool state_session_mount_positions(struct state_session *self, const struct snapshot_snapshot *scene);
struct f32_x2_list_option column_refresh(const struct column *self, const struct core_plan_rows_rows *rows, const struct rows_program *program, const struct plan *p, struct core_eval_scope *scope);
#endif
// ---- engine/core-plan/src/state/rows/readers.rs ------------------------------------------------

// The identities that read `cell`.
struct slice_list readers_readers_ids(const struct readers_readers *self, size_t cell);
bool readers_readers_contains(const struct readers_readers *self, size_t cell);
size_t readers_readers_count(const struct readers_readers *self, size_t cell);
// Every cell some occurrence reads, in order.
struct size_list readers_readers_cells(const struct readers_readers *self);
void readers_edits_change(struct readers_edits *self, struct slice id, struct size_set before, struct size_set after);
struct readers_readers_option readers_edits_stage(struct readers_edits self, const struct readers_readers *base, bool reset);
void readers_edits_apply(struct readers_edits self, struct readers_readers *readers);
// ---- engine/core-plan/src/state/rows/remade.rs -------------------------------------------------

bool core_plan_rows_rows_turn_nested(const struct core_plan_rows_rows *self, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct slice id, struct rows_patch *patch, bool *out, struct rows_failure *error);
// The occurrences' identities in order: the patch's order where it changes it.
struct slice_list core_plan_rows_rows_identities(const struct core_plan_rows_rows *self, const struct rows_patch *patch);
// The frame address of the occurrence `identity`, under which its rows' sites are.
struct slice core_plan_rows_rows_address(const struct core_plan_rows_rows *self, struct slice identity);
struct slice_option core_plan_rows_rows_panel_owner(const struct core_plan_rows_rows *self, const struct rows_patch *patch, struct slice site);
// The region kept at `path` inside `identity` and the patch that applies to it.
struct core_plan_rows_rows_ref_rows_patch_ref_pair_option core_plan_rows_rows_kept_under(const struct core_plan_rows_rows *self, const struct rows_patch *patch, struct slice identity, struct slice path);
// Make the panels at `sites` by rendering again, after `patch`, the innermost kept occurrence
// that holds each: one of a region kept inside an occurrence that stays, else one of the rows'
// own. `Ok(false)` where no occurrence holds a site, or `Rows::remake` answers so, and the region
// renders whole.
bool core_plan_rows_rows_remake_at(const struct core_plan_rows_rows *self, struct rows_patch *patch, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct slice_list sites, bool *out, struct rows_failure *error);
// ---- engine/core-plan/src/state/rows/runs.rs ---------------------------------------------------

// Map a surviving old index to its new index, or `None` if it was removed.
struct size_option run_patch_map_old(const struct run_patch *self, size_t old_idx);
// Position of `id` after this patch, in O(runs + inserted).
struct size_option run_patch_index_of(const struct run_patch *self, struct slice id, const struct ordered_ordered_slice_size *old_at);
// Every identity in order after this patch.
struct slice_list run_patch_identities(const struct run_patch *self, struct rows_kept_list kept);
// Emit order edits from surviving runs without visiting unchanged survivors.
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair core_plan_rows_rows_structure_runs(const struct core_plan_rows_rows *self, const struct core_turn *turn, struct size_size_size_triple_list runs, size_t new_len, struct size_template_keyed_pair_list keyed, struct recurring *kept_tracker, bool has_live, struct rows_patch *patch);
// The order edits that take the kept order to `items`' (one row per occurrence): the removals and
// the moved rows taken to the end, which apply first, then each moved row with the index it is
// placed at. Rows on a longest increasing run of old positions stay where they are.
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple core_plan_rows_rows_structure(const struct core_plan_rows_rows *self, const struct core_turn *turn, struct template_keyed_list items, bool has_live, struct rows_patch *patch);
// For each entry, whether it lies on one longest strictly increasing run of the present values,
// found by patience sorting.
struct bool_list runs_increasing(struct size_option_list values);
// Reads the occurrence `stands` read at the same index, so it counts no visit.
struct slice_option recurring_identity(struct recurring *self, size_t index, const struct plan_value *key);
struct size_option recurring_stands(struct recurring *self, size_t index, const struct plan_value *item);
struct slice recurring_at(struct recurring *self, size_t index);
struct size_option recurring_unique_len(struct recurring *self, bool appending);
struct size_option recurring_identity_index(struct recurring *self, struct slice id);
// ---- engine/core-plan/src/state/scheduled.rs ---------------------------------------------------

struct book *scheduled_book(struct state_session *session);
bool scheduled_step(struct state_session *session, double at, struct due due, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
bool scheduled_deliver(struct state_session *session, struct core_data_capability cap, struct plan_value_core_data_failure_result value, struct f64_option now, struct delivered *out, struct action_fault_u32_event_error_trap *error);
// ---- engine/core-plan/src/state/selection.rs ---------------------------------------------------

struct plan_value_list selection_event_args(enum event_kind kind, struct plan_value_list args, size_t remaining);
// Admission and the link generator use the same proof. The only box must be a text leaf with no
// authored style or changing content.
bool selection_plain_text_root(const struct plan *p);
// Whether a plan needs a session; `opcodes` is the links' admitted opcode names.
bool selection_needs_session(const struct plan *p, struct slice_size_map usage, bool (*opcodes)(struct slice));
// Single-chain layout driver pipeline (`LLP 1236.000` D1): constructs or adopts the driver once,
// attaches an optional Tier-2 shaper hook, then runs `grid -> math -> typography` identically for
// generated Tier-1, generated Tier-2, dynamic Tier-1, dynamic Tier-2, and terminal.
#if !EXACT_TIER2_TEXT
bool selection_build_layout_driver(const struct plan *p, struct core_plan_links links, struct layout_driver *override_driver, struct layout_driver **out, struct slice *error);
#else
bool selection_build_layout_driver(const struct plan *p, struct core_plan_links links, struct layout_driver *override_driver, bool (*shaper_hook)(void *context, struct layout_driver *, struct layout_driver **out, struct slice *error), void *context, struct layout_driver **out, struct slice *error);
#endif
// ---- engine/core-plan/src/state/settlement.rs --------------------------------------------------

#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
void settlement_pair_modal_blurs(struct slice_plan_value_list_pair_list *commands);
#endif
bool style_target_publish(const struct style_target *self, const struct plan *plan, struct paint_rows *paint, struct core_turn *turn, const struct plan_value *value, struct slice_list *journal, struct u32_option *refused, struct core_fault *error);
bool mounted_region_reads_any(struct mounted_region *self, struct size_set changed);
// Whether the region renders through its root's sites, whose reads it holds: all of it, or the
// content around the lists it keeps.
bool mounted_region_has_sites(struct mounted_region *self);
bool state_state_eval_binding(struct state_state *self, const struct plan *plan, size_t index, const struct destination *target, struct image *scope, struct core_eval_scratch *scratch, struct plan_value_size_pair *out, struct trap *error);
bool state_state_eval_binding_false(struct state_state *self, const struct plan *plan, size_t index, const struct destination *target, struct image *scope, struct core_eval_scratch *scratch, struct plan_value_size_pair *out, struct trap *error);
bool settlement_check_derive(const struct plan *plan, uint32_t ty, uint32_t id, const struct plan_value *v, size_t pc, struct action_fault_u32_event_error_trap *error);
bool state_session_settle(struct state_session *self, const struct instances_context_plan_value *context, bool (*writes)(void *context, const struct plan *, struct state_state *, struct action_intents *out, struct action_fault_u32_event_error_trap *error), void *writes_context, bool (*before_settlement)(void *context, struct core_turn *, struct state_state *, struct core_fault *error), void *before_settlement_context, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
bool state_session_settle_with_reply(struct state_session *self, const struct instances_context_plan_value *context, bool (*writes)(void *context, const struct plan *, struct state_state *, struct action_intents *out, struct action_fault_u32_event_error_trap *error), void *writes_context, bool (*before_settlement)(void *context, struct core_turn *, struct state_state *, struct core_fault *error), void *before_settlement_context, struct core_data_capability_plan_value_core_data_failure_result_pair_option reply, bool landed, struct size_plan_value_pair_list overlays, struct size_core_plan_data_sample_pair_list *samples, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Generic parameters here would compile the whole settlement once for each caller.
bool state_session_settle_turn(struct state_session *self, const struct instances_context_plan_value *context, bool (*writes)(void *context, const struct plan *, struct state_state *, struct action_intents *out, struct action_fault_u32_event_error_trap *error), void *writes_context, bool (*before_settlement)(void *context, struct core_turn *, struct state_state *, struct core_fault *error), void *before_settlement_context, struct core_data_capability_plan_value_core_data_failure_result_pair_option reply, bool landed, struct size_plan_value_pair_list overlays, struct size_core_plan_data_sample_pair_list *samples, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
struct core_fault settlement_region_fault(const struct plan *plan, struct rows_failure failure, struct core_fault (*refuse)(void *context, struct action_fault_u32_event_error_trap, struct core_fault), void *context);
// A region's refusal as its turn reports it. A row slot's refused value is the refusal a root
// slot's write has, naming the slot: a number that is not finite, or a value of another kind (LLP
// 1190 C10).
struct action_fault_u32_event_error_trap settlement_region_refusal(const struct plan *plan, struct trap e);
// Keep the final write of each slot, in slot order.
void settlement_last_writes(struct u32_plan_value_pair_list *writes);
// ---- engine/core-plan/src/state/splits.rs ------------------------------------------------------

struct slice_list splits_detents(const struct plan *plan, uint32_t route_one_based);
bool splits_route_uses_fit_content_detent(const struct plan *plan, uint32_t route_one_based);
// Android draws a modal route without heights in the main window, over the pages below.
bool splits_opens_sheet(const struct plan *plan, uint32_t route);
uint8_t owner_policy_reserved(struct owner_policy self, bool cover);
bool saved_pane_set_owner(struct saved_pane *self, struct owner_block_option owner, struct owner_policy policy);
struct owner_policy_option saved_pane_changed_policy(const struct saved_pane *self, const struct core_turn *turn, struct slot_id slot);
// The mounted controller, or a sheet that no bar reaches.
struct owner_block_option saved_pane_holder(const struct saved_pane *self);
// A mounted controller supersedes the route projection until it withdraws its report.
struct i32_i32_i32_i32_option_tuple_option saved_pane_allocation(const struct saved_pane *self);
struct i32_i32_option_pair_option saved_pane_container(const struct saved_pane *self);
struct value_style_value_option_x9 saved_pane_overrides(const struct saved_pane *self);
bool saved_pane_apply(struct saved_pane *self, struct core_turn *turn, struct slot_id slot, struct value_style_value_option_x9 previous, struct core_fault *error);
// A covered page leaves the flow, unless its style or its container places it already.
bool saved_pane_stand(const struct saved_pane *self, struct core_turn *turn, struct slot_id slot, struct core_fault *error);
bool saved_pane_overwritten(const struct saved_pane *self, const struct core_turn *turn, struct slot_id slot);
// Whether a binding of `navigationSplit` can ask for the width of a column.
bool splits_asks_width(const struct plan *plan);
// The size a page is laid out in, where a native controller reports it, and whether another page
// covers this one.
struct owner_block_option_bool_pair pane_style_state_pane(const struct pane_style_state *self, struct slot_id id);
// Whether this turn mounts, unmounts or presents anew a page that covers another.
bool pane_style_state_stack_changed(const struct pane_style_state *self, const struct core_turn *turn, struct viewport_geometry_option geom);
// Whether no page has bounds from a column, a sheet or a requested presentation.
bool pane_style_state_plain(const struct pane_style_state *self, const struct plan *plan);
bool pane_style_state_any_saved_pane_overwritten(const struct pane_style_state *self, const struct core_turn *turn);
// The geometry with each pane that the person has hidden, as the plan's slots hold it.
struct viewport_geometry splits_hide_panes(const struct plan *plan, struct viewport_geometry geom, const struct plan_value *(*value)(void *context, uint32_t), void *context);
struct viewport_geometry state_state_hide_panes(struct state_state *self, const struct plan *plan, struct viewport_geometry geom, struct size_plan_value_map changes);
// The geometry with each pane that the person has hidden.
struct viewport_geometry state_session_hide_panes(struct state_session *self, struct viewport_geometry geom);
// Write the person's choice for the pane of a split row that the app names, in one turn. The
// result is the slot that changed.
struct u32_action_fault_u32_event_error_trap_result_option state_session_hide_pane(struct state_session *self, size_t row, bool hidden, struct f64_option now);
struct stack_presentation_option state_session_presentation_request(struct state_session *self, uint64_t visit);
// The declared splits, with the widths that mounted visits ask for.
struct split_panes state_session_split_panes(struct state_session *self, struct core_route_routes *routes);
// Whether a turn has changed the presentation or the column width that a mounted page requests
// since the host last called `pane_requests_projected`.
bool state_session_pane_requests_changed(struct state_session *self);
void state_session_pane_requests_projected(struct state_session *self);
struct requests *state_session_requests(struct state_session *self);
uint8_t state_session_ignored_edges(struct state_session *self, struct slot_id slot);
// A detached result controller may withdraw only an allocation it held.
bool state_session_has_content_owner(struct state_session *self, struct slot_id slot);
// A named scroll can mount or retire without a new controller measurement. Stage the controller
// changes with native headers so a refusal leaves both intact.
bool state_session_set_navigation_coverage(struct state_session *self, struct slot_id_list leaving, struct slot_id_list entering, struct slot_id_bool_option_slot_id_option_triple_list bars, bool *out, struct core_verdict *error);
// Stage one mounted route's allocation in the same transaction as layout.
bool state_session_update_owner(struct state_session *self, struct slot_id slot, struct owner_block_option owner, struct u32_option modal_route, bool resize_content, struct bool_option_slot_id_option_pair binding, bool dialog, bool *out, struct core_verdict *error);
bool state_session_set_native_chain(struct state_session *self, struct slot_id slot, struct native_report entries);
const struct native_snapshot *state_session_native_chain(struct state_session *self, struct slot_id slot, const struct native_snapshot *document);
// Scroll clearance honors the port's own ignored edges. Keep physical safe-area measurements
// intact for env() and local_safe_area().
struct i32_x4_i32_x4_i64_i32_option_tuple_option state_session_port_observation(struct state_session *self, struct slot_id slot, struct owner_block_option document);
struct owner_frame_option state_session_owner_frame(struct state_session *self, struct slot_id slot, struct owner_block_option document);
struct slot_id_option splits_enclosing_outlet(const struct core_turn *turn, struct slot_id id, struct slot_id_list outlets);
// Whether each page is below another. On top is the last mounted page of the selected stack in
// each outlet and, on a host with sheets, the last page of each, whose presenter stays in place
// below it.
struct bool_list splits_covered_pages(const struct plan *plan, const struct router *router, struct projected_visit_list projected, struct slot_id_u64_slot_id_triple_list pages, bool sheets);
struct pane_bounds_option splits_projected_bounds(struct column_rect column);
bool splits_set_pane_bounds(struct core_turn *turn, struct slot_id_saved_pane_map *saved, struct slot_id slot, struct pane_bounds_option bounds, struct i32_option compact_width, bool covered, struct core_fault *error);
bool splits_stage_columns(const struct plan *plan, struct state_state *state, struct size_plan_value_map changes, bool has_demands, struct core_turn *turn, struct pane_style_state_option *before, struct core_fault *error);
bool splits_route_columns(const struct plan *plan, struct state_state *state, const struct plan_value *router_override, struct core_turn *turn, struct viewport_geometry geom, struct core_fault *error);
// Apply pre-flush column and modal container bounds to mounted/staged route panes and activate or
// hide native `empty=` placeholder boxes in the current `turn`.
bool splits_apply_column_styles(const struct plan *plan, struct state_state *state, const struct plan_value *router_override, struct core_turn *turn, struct viewport_geometry geom, struct core_fault *error);
// ---- engine/core-plan/src/state/streams.rs -----------------------------------------------------

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// Commit an opening, or an event with its callback's writes. The request stays live.
bool state_session_stream_event(struct state_session *self, struct core_data_capability cap, struct plan_value_option value, uint32_t callback, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Start a subscription, which shows no event of the arguments before it. `None` when there is
// none to clear.
bool state_session_clear_stream(struct state_session *self, struct core_data_capability cap, struct u32_list_option *out, struct action_fault_u32_event_error_trap *error);
#endif
#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS) && (!EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS)
// Send the messages of later actions to this connection of a WebSocket stream.
bool state_session_connect_stream(struct state_session *self, struct core_data_capability cap, uint64_t id, struct action_fault_u32_event_error_trap *error);
#endif
#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// Wait for the next connection of a stream that opens again by itself.
bool state_session_lose_stream(struct state_session *self, struct core_data_capability cap, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Commit the end with its callback's writes, then spend the request. If the callback refuses, the
// stream ends as failed without it. An end before any event leaves the placeholder, which is not
// `current`. Return the writes and what the callback refused.
bool state_session_end_stream(struct state_session *self, struct core_data_capability cap, struct core_data_failure_option failure, struct u32_option callback, struct u32_list_action_fault_u32_event_error_trap_option_pair *out, struct action_fault_u32_event_error_trap *error);
// The callback sees the proposed sample. Its writes and the resource commit together.
bool state_session_stream_turn(struct state_session *self, size_t index, struct core_plan_data_sample_option sample, struct u32_option callback, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
#endif
// ---- engine/core-plan/src/state/terminal_reload.rs ---------------------------------------------

// Whether root slot `id` is ordinary user-authored state eligible for reload carry. Excludes
// router, locale, format, late child slots, and mutation-backing slots (M1).
bool terminal_reload_is_carryable_root_slot(const struct plan *plan, uint32_t id);
// Structural + field-name compatibility check between `old_ty` in `old_plan` and `new_ty` in
// `new_plan` (LLP 1211.003 D3; guards against positional-only `Value::conforms`).
bool terminal_reload_types_compatible(const struct plan *old_plan, uint32_t old_ty, const struct plan *new_plan, uint32_t new_ty);
// ---- engine/core-plan/src/state/timers.rs ------------------------------------------------------

extern const double FRAME_MS;
// Frame timer rows store `interval_ms == 0` and beat at the 60 Hz virtual frame.
double timers_row_interval(const struct timers_row *row);
// Virtual 60 Hz frame beat matching Lean's `virtualFrame base k = base + k * 1000 / 60`
// (`semantics/Contract/Runtime.lean:669`, `LLP 1258.003` D3): multiply before dividing so 6
// frames land at exact `base + 100.0 ms` and 60 frames land at exact `base + 1000.0 ms`.
double timers_virtual_frame(double base, uint64_t k);
double timer_slot_interval(const struct timer_slot *self, const struct timers_row *row);
bool timers_init(const struct plan *p, bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct state_state *state, struct size_core_data_question_map questions, struct slice *error);
// Evaluate gated/keyed timers against the candidate settled state inside the turn's transaction
// boundary. A trap or non-key value refuses the whole turn cleanly.
bool timers_gate_step(const struct plan *p, struct state_state *state, struct size_plan_value_map changes, struct size_core_data_question_map_option questions, double now_ms, struct timer_update_list *out, struct action_fault_u32_event_error_trap *error);
// A gated or keyed timer's next arming against `scope`, when it changes: `None` keeps the slot as
// it is. The root's timers and each framed instance's share it.
bool timers_transition(const struct plan *p, struct state_state *state, size_t index, const struct timer_slot *slot, struct image *scope, double now_ms, struct timer_update_option *out, struct action_fault_u32_event_error_trap *error);
// A gated or keyed timer's next arming against `scope`, when it changes: `None` keeps the slot as
// it is. The root's timers and each framed instance's share it.
bool timers_transition_false(const struct plan *p, struct state_state *state, size_t index, const struct timer_slot *slot, struct image *scope, double now_ms, struct timer_update_option *out, struct action_fault_u32_event_error_trap *error);
void timers_apply(struct timer_slot_list *timers, struct timer_update_list updates);
void timers_apply_update(struct timer_slot *slot, struct timer_update u);
struct f64_size_pair_option timers_due(struct timer_slot_list timers, const struct plan *plan, bool pending);
// The first beat of a timer's phase (`beat + k * interval`) strictly after `t` and `beat`.
double timers_beat_after(double beat, double interval, double t);
struct timer_slot *timers_slot_mut(struct state_state *state, struct size_slice_option_pair key);
// Fire one due interval timer in its own turn. A framed def's row fires its earliest due
// instance, its action in the instance's frame.
bool timers_step(struct state_session *session, size_t index, bool live, double cutoff, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// `frame_ms` is the display's frame, or zero while no display paces the frame timers.
void timers_reschedule_live(const struct timers_row *row, struct timer_slot *slot, double nominal, double done, double cutoff, double frame_ms);
// Bring each frame timer that beats within `reach` after `at` forward to `at`, the frame that the
// display is presenting. Displays and clocks jitter, and a beat just ahead would wait a whole
// frame.
void timers_meet_frame(struct state_state *state, const struct plan *plan, double at, double reach);
// The instances of the mounted region and of each of its windows, as `change` leaves them, or as
// they stand.
struct instances_instances_plan_value_ref_list timers_instance_lives(struct state_state *state, const struct region_change *change);
struct instances_instances_plan_value_ref_list timers_staged_lives(struct mounted_region *region, const struct region_change *outer, const struct forest_changes *windows);
// Arm each mounted framed instance's timers at boot, as `init` arms the root's.
bool timers_boot_instances(const struct plan *plan, struct state_state *state, struct size_core_data_question_map questions, struct action_fault_u32_event_error_trap *error);
// Boot and scrolling mount frames without writing state.
bool timers_mount(const struct plan *p, struct state_state *state, struct instances_instances_plan_value_ref_list live, struct size_core_data_question_map_option questions, struct size_slice_pair_timers_instance_map *out, struct action_fault_u32_event_error_trap *error);
struct u32_size_pair_list timers_mount_path(const struct plan *p, const struct instances_context_plan_value *context);
// The instance timers a turn leaves, staged inside it as `gate_step` stages the root's: an
// instance that mounts arms its def's timers (from `now_ms`, as the root's arm at boot), one that
// unmounts drops them, and every gated or keyed one re-reads its gate, key and delay in the
// instance's candidate frame, so a refusal refuses the turn.
bool timers_reconcile(const struct plan *p, struct state_state *state, struct instances_instances_plan_value_ref_list live, struct size_plan_value_map changes, struct slice_u32_plan_value_map_map locals, struct size_core_data_question_map_option questions, double now_ms, struct size_slice_pair_timers_instance_map *out, struct action_fault_u32_event_error_trap *error);
// The instance timers a turn leaves, staged inside it as `gate_step` stages the root's: an
// instance that mounts arms its def's timers (from `now_ms`, as the root's arm at boot), one that
// unmounts drops them, and every gated or keyed one re-reads its gate, key and delay in the
// instance's candidate frame, so a refusal refuses the turn.
bool timers_reconcile_false(const struct plan *p, struct state_state *state, struct instances_instances_plan_value_ref_list live, struct size_plan_value_map changes, struct slice_u32_plan_value_map_map locals, struct size_core_data_question_map_option questions, double now_ms, struct size_slice_pair_timers_instance_map *out, struct action_fault_u32_event_error_trap *error);
// The first due instance timer, as `due` orders the root's.
struct f64_size_pair_option timers_instance_due(struct size_slice_pair_timers_instance_map timers, const struct plan *plan, bool pending);
// ---- engine/core-plan/src/state/turns.rs -------------------------------------------------------

#if CORE_PLAN_LOCALIZED
// Resolve the table once for both `t` and `exactTime().resolvedLocale`. Only a host resource
// needs the full sample and its rollback value.
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts(struct state_state *self, const struct plan *plan, struct host_facts_option facts, const struct device *pending);
#endif
// Resolve the table once for both `t` and `exactTime().resolvedLocale`. Only a host resource
// needs the full sample and its rollback value.
#if CORE_PLAN_LOCALIZED
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_false(struct state_state *self, const struct plan *plan, struct host_facts_option facts, const struct device *pending);
#else
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_false(struct state_state *self, const struct plan *plan, struct host_facts_option facts);
#endif
#if !CORE_PLAN_LOCALIZED
// Resolve the table once for both `t` and `exactTime().resolvedLocale`. Only a host resource
// needs the full sample and its rollback value.
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_true(struct state_state *self, const struct plan *plan, struct host_facts_option facts);
#endif
struct action_intents turns_refresh_rows(struct size_list rows);
// Take the layout release queue at shutdown, leaving the session ready to drop.
struct pending_step state_session_take_layout_retirement(struct state_session *self);
// Opt-in native button caption sizing policy (`LLP 1258.003` D1).
void state_session_set_native_button_sizing(struct state_session *self, bool enabled);
// Bump the layout driver's environment revision (Dynamic Type, Bold Text, locale, or registered
// fonts changed) so cached text runs re-shape.
void state_session_set_layout_env_revision(struct state_session *self, uint64_t rev);
#if EXACT_BUTTON_METRICS
bool state_session_replace_button_metrics(struct state_session *self, struct button_metrics *next, struct core_verdict *error);
#endif
struct reader_projection state_session_reader(struct state_session *self);
// Give back what a bulk revision grew the pending delta's records to, once it is taken.
void state_session_release_records(struct state_session *self);
#if EXACT_HOST_APPKIT
bool state_session_remeasure_text(struct state_session *self, struct core_verdict *error);
#endif
const struct core_session *state_session_core(struct state_session *self);
// The mounted ancestor a height handle can resize, checked again when a queued gesture arrives.
struct slot_id_option state_session_height_owner(struct state_session *self, struct slot_id handle);
// Commit a drag and both pane allocations together.
bool state_session_set_split_width(struct state_session *self, size_t index, uint32_t width, bool *out, struct core_verdict *error);
// Set or clear host-reported container bounds (in points) for a presented modal group
// (`modal_group != 0`), re-applying modal pane layout constraints in one turn (`P1`). Passing
// `None` clears the override and restores authored pane styles. Returns
// `Err(CoreVerdict::Refused(InvalidPlan))` when `bounds` are not representable as positive layout
// constraints (`P13`), and rolls back pane bookkeeping on turn refusal.
bool state_session_set_modal_container_bounds(struct state_session *self, uint32_t modal_group, struct f32_f32_pair_option bounds, bool *out, struct core_verdict *error);
bool state_session_resize_sample(struct state_session *self, struct slot_id_list roots, struct constraints space, struct body_font body, struct f32_x2 points, struct action_fault_u32_event_error_trap *error);
bool state_session_resize_sample_using(struct state_session *self, struct slot_id_list roots, struct constraints space, struct body_font host, struct f32_x2 points, bool (*change)(void *context, struct core_turn *, struct core_fault *error), void *context, struct action_fault_u32_event_error_trap *error);
// Atomically apply a complete viewport, `LayoutEnv`, `exactViewport()` sample, and split geometry
// in one staged turn (`LLP 1245.000` S1), rolling back all copies on refusal.
bool state_session_resize_env_sample(struct state_session *self, struct slot_id_list roots, struct constraints space, struct body_font host, struct core_data_viewport_sample viewport_sample, struct env_layout_env_option env, struct viewport_geometry_option split_geom, struct action_fault_u32_event_error_trap *error);
bool state_session_resize_with(struct state_session *self, struct slot_id_list roots, struct constraints space, struct body_font host, struct viewport_geometry_option split_geom, struct core_data_viewport_sample (*next_sample)(void *context, struct core_data_viewport_sample), void *next_sample_context, bool (*change)(void *context, struct core_turn *, struct core_fault *error), void *change_context, struct action_fault_u32_event_error_trap *error);
bool state_session_settle_intents(struct state_session *self, struct action_intents intents, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Requests what the guards wait for after a `reset`, when no mutation runs any more. The turn
// before has `asked` for some of it.
void state_session_ask_guards(struct state_session *self, bool reset, struct size_list asked);
// Force-refresh all mounted resources backed by `sources` (or all non-runner-owned resources when
// `sources` is empty) without requiring a dummy `terminal.seq` argument (`ibex3` LLP 0016.001
// §3.3).
bool state_session_refresh_terminal_sources(struct state_session *self, struct slice_list sources, bool *out, struct action_fault_u32_event_error_trap *error);
// Current host-owned facts held by the session's data book, when linked.
const struct host_facts *state_session_host_facts(struct state_session *self);
// Change only the subscribed page rows. Large surface answers stay in place.
bool state_session_set_window_page(struct state_session *self, struct page_page page, bool *out, struct action_fault_u32_event_error_trap *error);
// Settle the locale, host resources and live time elements in one turn.
bool state_session_update_host_facts(struct state_session *self, struct host_facts next, bool *out, struct action_fault_u32_event_error_trap *error);
// Update `<time datetime=...>` wall-clock and locale context in a presentation turn.
bool state_session_set_time_context(struct state_session *self, struct time_context next_ctx, bool *out, struct action_fault_u32_event_error_trap *error);
// Presentation-only tick for due `<time datetime=...>` nodes.
bool state_session_tick_live_times(struct state_session *self, struct u32_list *out, struct action_fault_u32_event_error_trap *error);
// Freeze the reader for a host revision just taken.
bool state_session_taken(struct state_session *self, struct host_publication *host, struct u64_option revision, struct core_fault *error);
// Settle the host's receipt for the revision in flight: present it, or recover.
bool state_session_settle_receipt(struct state_session *self, struct host_publication *host, uint64_t revision, bool present, struct core_fault *error);
// Append a line to the session's journal buffer.
void state_session_push_log(struct state_session *self, struct slice line);
// Forget the core's record of every settled transaction but the last refusal's, which the core
// reports as its status: what a host that forgets the turns it has read leaves.
void state_session_forget_outcomes(struct state_session *self);
// ---- engine/core-plan/src/state/visits.rs ------------------------------------------------------

struct core_eval_scope *visits_frame(const struct plan *plan, struct visit_inputs_row_list inputs, struct core_eval_scope *root, struct visits_edits_option edits, struct mounted_bodies *bodies, bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *, struct plan_value *out, struct trap *error));
bool visits_frame_enter_visit(struct visits_frame *self, const struct plan_value *entry, bool *out, struct trap *error);
struct u16_option visits_frame_cut(const struct visits_frame *self, struct u32_option region);
bool visits_frame_item(const struct visits_frame *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_slot(struct visits_frame *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_derive(struct visits_frame *self, uint32_t id, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_resource(struct visits_frame *self, uint32_t id, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_mutation(struct visits_frame *self, size_t id, bool failed, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_resource_failure(struct visits_frame *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
bool visits_frame_mutation_failure(struct visits_frame *self, size_t id, size_t pc, struct plan_value *out, struct trap *error);
struct core_eval_step_list_option visits_frame_executable(const struct visits_frame *self, uint32_t id);
struct f64_option visits_frame_clock(struct visits_frame *self);
struct core_route_routes *visits_frame_routes(const struct visits_frame *self);
struct size_set *visits_frame_reads(struct visits_frame *self);
// ---- engine/core-plan/src/style_selection.rs ---------------------------------------------------

// The core operand for a schema style row, from the same table admission and mount read.
struct style_prop_id_option style_selection_style_operand(enum generated_style_id id);
bool style_selection_layout_prop(uint16_t id);
// For each binding that can select block, `choice` says whether it can also select none.
void style_selection_unsupported_blocks(const struct plan *p, struct bool_option (*choice)(void *context, uint32_t), void *choice_context, struct metrics_column_option column, void (*refuse)(void *context, uint32_t), void *refuse_context);
bool style_selection_opt_out_row(uint16_t style);
struct style_opt_outs style_opt_outs_new(struct mounts_mounts mounts, enum admission_host host);
// `Some(true)` means the host already honours the opt-out. For `Some(false)`, admission must find
// a presenter or refuse the value. Unselected and unrelated rows return `None`.
struct bool_option style_opt_outs_for_node(struct style_opt_outs *self, struct nodes_row node, struct bindings_row arg2);
bool style_selection_passive(const struct plan *p, const struct nodes_row *node);
bool style_selection_binds_focus_or_link(const struct plan *p, const struct nodes_row *node);
bool style_selection_selection_binding(const struct plan *p, struct bindings_row b);
bool style_selection_uses_text_selection(const struct plan *p);
// A single paragraph uses the native text view. An enclosing box needs an interaction shared by
// several labels, and so does UIKit's label with the runs of a paragraph.
bool style_selection_uses_selection_group(const struct plan *p, bool uikit);
bool style_selection_uses_selectable_paragraph(const struct plan *p, enum admission_host host);
// A presenter can also load a plan that uses only passive exclusions.
bool core_plan_links_publishes_selectable_text(const struct core_plan_links *self, const struct plan *p, struct slice_size_map used);
bool style_selection_selectable_group(const struct plan *p, uint32_t id, struct bindings_row b, bool (*leaf)(void *context, uint32_t), void *context);
// Explicit exclusions and inner groups stop traversal. A selectable paragraph already has its own
// native presenter.
struct bool_option style_selection_selection_boundary(const struct plan *p, uint32_t id, bool uikit);
// Whether a native text row should present a read-only selectable paragraph.
bool style_selection_selectable_text(const struct plan *p, uint32_t id, enum admission_host host);
#define PARAGRAPH_MENUS (!EXACT_CORE_PRODUCT || EXACT_MAC_PARAGRAPH_MENUS)
// A named popover can be unmounted. The text menu still needs a static decision.
struct bool_option style_selection_paragraph_menu_veto(const struct plan *p, const struct nodes_row *node);
// Whether the text of this paragraph comes from its runs alone.
bool style_selection_reads_runs(const struct plan *p, uint32_t id);
bool style_selection_literal_none(const struct plan *p, struct bindings_row b);
bool style_selection_outline_binding(struct bindings_row b);
// Whether this mounted site suppresses its AppKit focus ring. Admission has already checked the
// theme.
bool style_selection_suppress_focus_ring(const struct plan *p, const struct nodes_row *node);
bool style_selection_grid_binding(struct bindings_row b);
// Whether a grid or list binding can read the frame that owns its guard.
bool style_selection_grid_guard_in_scope(bool components, const struct plan *p, struct u32_option arm, uint32_t owner);
// Resolve IDs against the loaded plan. A product can receive the same words at different offsets
// from the ones seen by the generator.
struct u32_slice_pair_list style_selection_grid_templates(const struct plan *p, struct bindings_row b);
struct u32_option style_selection_grid_template_id(const struct plan *p, struct bindings_row b, struct slice word);
// The fewest tracks a binding can choose. Every alternative must be linked.
struct size_option style_selection_grid_track_count(const struct plan *p, struct bindings_row b, struct size_option (*tracks)(struct slice));
struct style_selection_positions_option style_selection_positions_of(const struct plan *p, struct bindings_row b, const struct style_unit *styles);
uint8_t style_selection_positions_possible(struct style_selection_positions self, struct u32_size_pair_option guard);
void style_selection_solver_gaps(struct u8_option (*positions)(void *context, size_t), void *positions_context, const struct plan *plan, const struct style_unit *styles, struct box_summary_list boxes, struct size_option (*parent)(void *context, size_t), void *parent_context, void (*gap)(void *context, struct slice), void *gap_context);
// Whether the plan declares a property consumed by extended text measurement.
bool style_selection_measures_typography(const struct plan *plan);
bool style_selection_typography_style(struct bindings_row b);
bool style_selection_stacking_style(struct bindings_row b);
bool style_selection_percent_block_offset(const struct plan *p, struct bindings_row b, const struct style_unit *style);
extern const struct offset_link OFFSET_BASES;
bool offset_bases_covers(struct offset_bases *self, const struct plan *p, const struct nodes_row *node, struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row, const struct plan_value *), bool terminal);
void offset_bases_record(struct offset_bases self, struct vm_admission *admission);
struct slice style_selection_paint_order_key(struct core_plan_links links);
bool style_selection_needs_paint_order(struct slice_size_map counts);
struct slice style_selection_binding_name(struct bindings_row b);
struct slice style_selection_ordinal(struct slice kind, struct u16_slice_pair_list rows, uint16_t id);
#define POSITIONED_VIEWPORT_GEOMETRY TEXT("layout.positioned-viewport-geometry")
struct plan_value_option style_selection_unthemed_literal(const struct plan *p, struct bindings_row b);
size_t style_selection_positioned_gaps(struct style_selection_positions_option_list choices, const struct plan *p, struct core_plan_links links, struct box_summary_list boxes, struct size_list children, struct size_option (*layout_parent)(void *context, size_t), void *layout_parent_context, void (*gap)(void *context, struct slice), void *gap_context);
// ---- engine/core-plan/src/support.rs -----------------------------------------------------------

struct style_prop_id_option support_lower_style(struct support_lower self);
bool support_lower_column(struct support_lower self);
struct properties_field_option support_lower_field(struct support_lower self, bool written);
// The kind a property of this ordinal is carried as: each property of the kernel schema without a
// row of its own. Reached through the columns' link alone.
struct columns_kind_option support_carried(uint16_t prop);
#define HOST_TOOL (!(EXACT_IOS || EXACT_ANDROID || EXACT_WASM || (EXACT_HOST_APPKIT && EXACT_CORE_PRODUCT)))
#define URL_ROWS (HOST_TOOL || ANDROID_URL_BRIDGE)
#define SHARE_ROWS (HOST_TOOL || NATIVE_SHARE)
#define FRAME_ROWS (HOST_TOOL || EXACT_ANDROID_FRAMES)
// The dynamic host and an app with a command to its own document can open Find in it.
#define FIND_ROWS (!EXACT_CORE_PRODUCT || EXACT_DOCUMENT_COMMANDS)
#define SEEK_ROWS (HOST_TOOL || EXACT_MEDIA_SEEK)
#define MOTION_ROWS (HOST_TOOL || EXACT_MOTION_TRANSACTION)
// No native host answers `motion("id", then=action)` yet, so no host tool admits it.
#define MOTION_RESULTS EXACT_MOTION_RESULTS
#define WHEEL_ROWS (!EXACT_CORE_PRODUCT || EXACT_NATIVE)
#define FIELD_PAINT (HOST_TOOL || EXACT_FIELD_DECORATIONS)
#define INLINE_ATOMS (HOST_TOOL || EXACT_INLINE_ATOMS)
#define ATOM_PRESS (HOST_TOOL || EXACT_ATOM_PRESS)
#define SUPPORT_VIDEO_POLICY (HOST_TOOL || EXACT_VIDEO_POLICY)
#define WAKE_ROWS (HOST_TOOL || EXACT_WAKELOCK)
#define ORIENTATION_ROWS (HOST_TOOL || EXACT_ORIENTATIONLOCK)
// Whether a field can turn off inline predictions and Writing Tools.
#define WRITING_SUGGESTIONS (!EXACT_CORE_PRODUCT || EXACT_WRITING_SUGGESTIONS)
// The sound table and its commands need a player, which the Apple hosts and Android link (LLP
// 1096).
bool support_sound(struct slice key);
// Each screen property needs a reader on this host (LLP 1172.008.001).
struct support_lower_option support_screen(enum admission_host host, struct slice key, uint32_t mask);
// Host-specific columns have a storage kind even when another host refuses the key.
struct columns_kind_option support_held_kind(uint16_t prop);
// A property of a binding that a host reads from the plan itself. The core keeps nothing of it.
bool support_noted(struct bindings_row b);
// The name of the property a field of a node's own is lowered from.
struct slice_option support_named(struct properties_field field);
// Android shares growing textareas with the Apple hosts. Only the Apple hosts read property
// transitions.
struct support_lower_option support_lookup_for(struct slice key, bool uikit, enum admission_host host);
// A value that a host refuses when it draws. It moves no box.
bool support_drawing_value(struct slice key);
// A style that moves no box in a session with no presenter, which measures every font alike. A
// style that would move one stays refused, because an authored test can measure it.
bool support_moves_no_box(struct slice key);
struct support_lower_option support_binding(enum binding_kind kind, uint16_t id);
// A style index past SUPPORT names a missing rule by its byte offset in UNLINKED_STYLES. This
// keeps one copy of the names already present in admission keys.
struct slice_option support_style_name(uint16_t id);
// The rows that show in a list, which a host answers from its own scroll reports.
#define VISIBLE_KEYS TEXT("resource.exactGeometry.visibleKeys")
struct support_lower_option support_node(uint8_t id);
// The table's row of a key. An opcode has no row: admission asks the links' names for it where it
// counts the key.
struct support_lower_option support_lookup(struct slice key);
// ---- engine/core-plan/src/swipes.rs ------------------------------------------------------------

// Whether `b` is a group that its author wrote with `SwipeActions`.
bool swipes_authored_swipe_group(const struct plan *plan, struct bindings_row b);
struct u32_option swipes_swipe_group(const struct plan *plan, struct bindings_row b);
// Whether `node` is the scroll of a row's swipe actions.
bool swipes_has_swipe(const struct plan *plan, const struct nodes_row *node);
// The place of the content among the children of a row's swipe, whose leading buttons come first.
struct size_option swipes_swipe_content(const struct plan *plan, uint32_t id);
// ---- engine/core-plan/src/tabs.rs --------------------------------------------------------------

// The region link with the tab panels: the plan's program wrapped with its panels, its render and
// its kept rows. A plan with no panel keeps its program, and renders and keeps rows as
// `crate::KEYED_REGIONS` does.
extern const struct region_links TAB_REGIONS;
// `TAB_REGIONS` with the same selection as `crate::regions_with`.
struct region_links tabs_tab_regions_with(uint32_t rows);
// The kept rows' entries: those of `rows::FNS` for a program with no panel.
extern const struct fns TABS_FNS;
// The site of the regions' parent when it is itself a panel: its contents are the region.
#define TABS_ROOT TEXT("")
// The forest a region's program renders, with the panels or without.
bool tabs_forest(struct any program, struct forest **out, struct trap *error);
// The plan's tab panels, by declaration, in order: each node whose role is the literal `tabpanel`
// and whose nearest ancestor with a navigation key is a navigation root, which binds the back
// action too.
struct u32_list tabs_panel_sites(const struct plan *p);
// How many of the plan's panels hold contents the expansion gave no arm of their own. Where a
// panel's role is written as the literal `tabpanel` the expansion makes its contents one arm, a
// conditional on the constant `true`, unless the panel is a virtualized list. A role that only
// lowers to that literal, as a template of constants does, gets none: the current engine then
// takes a sole conditional child for that arm and makes its first branch whatever its condition
// says, and contents declared outside the regions are mounted at boot. Admission refuses such a
// plan by `navigation.tab-panel-role` (`crate::TAB_COLUMNS`).
size_t tabs_unwrapped_panels(const struct plan *p);
// The properties the selection reads, as the current engine's selection reads them.
extern const struct generated_prop_id_list TABS_READ;
enum : size_t { ID = 1 };
enum : size_t { TABS_BACK = 3 };
enum : size_t { TABS_CONTROLS = 4 };
struct slice_option tabs_fact_keyed(const struct tabs_fact *self);
struct slice_list tabs_blocks_waiting(const struct tabs_blocks *self);
bool tabs_lower(const struct plan *p, bool (*body)(struct u8_list, struct core_eval_step_list *out, struct slice *error), struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles, const struct column_link *columns, bool (*template)(const struct plan *, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option, const struct column_link *, struct template_template *out, struct slice *error), struct any *out, struct slice *error);
bool tabs_waiting_nested(struct tabs_waiting *self, struct sole *keep, struct sole_site site, bool (*render)(void *context, struct sole *, struct sole_site, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error), void *context, struct core_tree_node_plan_value_list_size_pair *out, struct trap *error);
enum stand tabs_waiting_holds(struct tabs_waiting *self, uint32_t id, struct slice path, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live);
// `writes` with each of `sites` asked for.
struct slice_u32_plan_value_map_map tabs_asking(struct slice_u32_plan_value_map_map writes, struct slice_set sites);
// A whole render of a region that keeps no rows: rendered again, with the panels the selection
// asks for made, while it asks for one it has not.
bool tabs_render(struct any program, const struct plan *p, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct sole *hook, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error);
// One occurrence through the gate, its facts recorded for the selection.
bool tabs_occurrence(struct any program, const struct template_occurrence *input, struct core_eval_scope *scope, struct instances_instances_plan_value *live, struct sole *hook, struct rendered *out, struct trap *error);
// Facts belong to the render that gathered them, including when it refuses.
struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair tabs_collecting_bool_rows_failure_result(struct tabbed *tabbed, bool (*render)(void *context, bool *out, struct rows_failure *error), void *context);
// Facts belong to the render that gathered them, including when it refuses.
struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair tabs_collecting_rows_patch_option_rows_failure_result(struct tabbed *tabbed, bool (*render)(void *context, struct rows_patch_option *out, struct rows_failure *error), void *context);
// Facts belong to the render that gathered them, including when it refuses.
struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair tabs_collecting_core_tree_node_plan_value_list_any_box_pair_trap_result(struct tabbed *tabbed, bool (*render)(void *context, struct core_tree_node_plan_value_list_any_box_pair *out, struct trap *error), void *context);
// Facts belong to the render that gathered them, including when it refuses.
struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair tabs_collecting_core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result(struct tabbed *tabbed, bool (*render)(void *context, struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out, struct trap *error), void *context);
bool tabs_facts_informs_selection(const struct tabs_facts *self);
// Whether a panel among these waits for the selection to open it.
bool tabs_facts_waits(const struct tabs_facts *self);
bool tabs_collecting_rows(struct any program);
struct window_link_option tabs_window_link(struct any program);
struct slice_tabs_facts_pair_list tabs_addressed(struct slice_slice_tabs_facts_triple_list seen);
bool tab_rows_waits(const struct tab_rows *self);
// The facts as the occurrences stand after `patch`, `fresh` those it rendered.
struct tabs_blocks tab_rows_blocks(const struct tab_rows *self, struct slice_tabs_facts_map fresh, struct any patch);
void tab_rows_install(struct tab_rows *self, struct any patch, struct instances_instances_plan_value *live, struct siblings_subscriptions_plan_value *reads);
// A whole render of kept rows: every occurrence, rendered again with the panels the selection
// asks for made, while it asks for one it has not.
bool tabs_whole(const struct rows_program *program, const struct plan *p, uint32_t region, struct core_eval_scope *scope, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live, struct core_tree_node_plan_value_list_any_pair *out, struct trap *error);
// A kept turn: the rows' own turn, then, while a panel waits and the turn changed what the
// selection reads, the selection, each panel it makes made by rendering its occurrence again; a
// panel no kept occurrence holds is made by a whole render.
bool tabs_turn(struct any kept, const struct rows_program *program, const struct plan *p, struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope, struct size_set changed, const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map writes, struct any *out, struct rows_failure *error);
// What the selection reads of `nodes`, the panels among them left waiting at `waiting`; a node a
// keyed region at one of `holes` fills stands for that region's occurrences.
struct tabs_facts tabs_facts_of(struct core_tree_node_plan_value_list nodes, struct tabbed *tabbed, struct slice_list waiting, struct slice_list holes);
struct slice_option tabs_entry_str(const struct tabs_entry *self, size_t i);
void tabs_entry_read(struct tabs_entry *self, size_t i, const struct plan_value *value);
// The selection's tree over the occurrences' facts `blocks`, in order, with the panels at `reset`
// waiting as they were before their contents were made, and the cells the nodes outside the
// regions read for it.
bool tabbed_tree(struct tabbed *self, const struct plan *p, struct core_eval_scope *scope, const struct tabs_blocks *blocks, struct slice_set reset, struct tabs_tree_size_set_pair *out, struct trap *error);
// The rows' own occurrences under `parent`, each region kept inside one under the node it fills.
void tabs_tree_add_rows(struct tabs_tree *self, const struct tabs_blocks *blocks, size_t parent, struct slice_set waiting, struct slice_set reset);
// A root's panels in tab order: those the tabs of its first tablist that names any name with
// `aria-controls`. A route's own tablist is the route's.
struct size_list tabs_tree_tab_panels(const struct tabs_tree *self, size_t root);
// The sites of the waiting panels to make now: at most one for each navigation root, and every
// waiting panel no root's tablist names. A root whose made panels hold no route with its key
// makes its waiting panel whose tab is selected, else its first waiting one in tab order.
struct slice_list tabs_tree_to_open(const struct tabs_tree *self);
// ---- engine/core-plan/src/tabs/windows.rs ------------------------------------------------------

struct tabs_facts_ref_list_option window_facts_at(struct window_facts self, struct slice path);
// A window a render that collects the selection's facts kept without rendering its rows: the
// panels its rows leave waiting stand as the rows' render would have recorded them.
void windows_kept_window(struct any program, struct slice node, struct tabs_facts_ref_list rows);
// Candidate windows replace their retained facts at each port. A waiting panel can belong to a
// port that did not itself change.
bool windows_window_selection(struct window_selection at, struct core_eval_scope *scope, struct slice_tabs_facts_ref_list_map candidates, struct slice_list_size_set_pair *out, struct trap *error);
// ---- engine/core-plan/src/tags.rs --------------------------------------------------------------

struct slice_option tags_literal(const struct plan *p, struct bindings_row b);
struct bindings_row_list tags(const struct plan *p, const struct nodes_row *n);
bool tags_conditional_scope(const struct plan *p, const struct nodes_row *n, struct slice word);
// Report tag refusals and identify regional descriptions whose style writers must agree.
bool tags_inspect(const struct plan *p, const struct nodes_row *n, const struct description_margins *descriptions, bool (*in_region)(void *context, struct nodes_row), void *in_region_context, void (*missing)(void *context, struct slice, size_t), void *missing_context);
bool tags_mount(const struct plan *p, struct core_turn *turn, struct slot_id node, const struct plan_value *value, struct core_fault *error);
void tags_implied(struct style_rule_list *rules, struct style_prop_id property, struct value_style_value value);
// CSS Position 3 and Filter Effects. Mere positioning and overflow do not change the containing
// block of a fixed descendant.
extern const struct generated_style_id_list FIXED_EFFECTS;
bool tags_fixed_transition(const struct transitions *rows);
// At rest these surfaces and transitions need a containing block even when the browser has no
// active transform or filter.
bool tags_fixed_boundary(const struct plan *p, const struct nodes_row *n);
bool tags_contains_fixed(const struct plan *p, const struct nodes_row *n);
void tags_defaults(bool regional, const struct plan *p, const struct nodes_row *n, struct style_rule_list *rules);
// Only a lone heading at the top of a sheet gets the platform layout. A branch or component
// beside the heading can introduce another child later.
struct u32_list tags_sheet_headers(const struct plan *p);
struct style_site_lookup tags_prepare_headers(const struct plan *p);
// ---- engine/core-plan/src/terminal.rs ----------------------------------------------------------

// Style rows admitted only on terminal sessions.
struct support_lower_option terminal_style(struct slice key);
struct support_lower_option terminal_style_name(struct slice name);
// Constructs admitted only when `StyleColumn::Terminal` is selected.
struct support_lower_option terminal_lookup(struct slice key);
// Whether a declared `exactSurface("terminal")` resource matches the terminal surface schema.
bool terminal_surface_fields_ok(const struct plan *p, const struct resources_row *r, struct plan_value_option (*project)(const struct plan *, uint32_t, const struct core_data_terminal_surface_sample *));
// ---- engine/core-plan/src/theme.rs -------------------------------------------------------------

const struct theme_row *theme_entry(const struct plan *p, struct slice name);
// A plan without a theme has nothing to read, whatever its product links.
struct session_theme_option session_theme_of(const struct core_plan_links *links, const struct plan *p);
// Rows of one name keep their order, so the first still answers for it.
struct session_theme session_theme_open(const struct plan *p);
// Rows of one name keep their order, so the first still answers for it.
struct session_theme session_theme_open_true(const struct plan *p);
struct plan_value theme_themed_full(const struct plan *p, struct u32_list order,
                                    struct properties_field field, struct plan_value v);
struct plan_value session_theme_themed(const struct session_theme *self, const struct plan *p, struct properties_field field, struct plan_value v);
struct plan_value_option session_theme_resolve(const struct session_theme *self, const struct plan *p, struct properties_field field, const struct plan_value *v);
struct str_id_option theme_accent_name(const struct core_plan_links *links, const struct plan *p);
// Whether `name` stays a colour role that the engine resolves, though the design has a colour for
// it.
bool theme_follows_accent(const struct core_plan_links *links, const struct plan *p, struct slice name);
// `entry` by a search of `order`, or by a scan where there is no order.
const struct theme_row *theme_find(const struct plan *p, struct u32_list order, struct slice name);
// Out of line, so that reading a short theme costs what its scan costs.
const struct theme_row *theme_search(const struct plan *p, struct u32_list order, struct slice name);
// A colour entry's fixed value: the theme row of that name, when its value is a hex literal or a
// `light-dark(#hex, #hex)` pair, as the current engine's row setter reads the name with the
// plan's theme bound.
struct slice_option theme_colour(const struct plan *p, struct slice name);
// A product can also recognise fixed CSS literals checked by its generator.
struct slice_option theme_colour_with(const struct plan *p, struct slice name, bool (*accepts)(void *context, struct slice), void *context);
struct slice_option theme_fixed_colour(const struct plan *p, const struct theme_row *row);
// The declared stack of a fixed family token.
struct u16_option theme_family(const struct plan *p, struct slice name);
struct u16_option theme_fixed_family(const struct plan *p, const struct theme_row *row);
// A number or length literal, including a single base name for the column reader.
struct u8_slice_pair_option theme_fixed_scalar(const struct plan *p, struct slice name);
// Non-colour values shared by product admission and the baked choice table.
struct slice_option theme_fixed_style(const struct plan *p, const struct theme_row *row, bool allow_scale);
struct u8_slice_pair_option theme_token(const struct plan *p, struct slice name, bool contextual);
struct u8_slice_pair_option theme_read_token(const struct plan *p, const struct theme_row *row, bool contextual);
// A fixed colour, length, number or box shadow.
struct slice_option theme_fixed_literal(const struct plan *p, struct slice name);
bool theme_takes_number(uint16_t id);
struct literal_literal theme_literal(struct u8_slice_pair arg0, bool number);
struct plan_value theme_value(struct u8_slice_pair token, bool number);
// Read only number entries when a binding has no generated guard.
struct f64_option theme_fixed_number(const struct plan *p, struct slice name);
struct u8_slice_pair_option theme_paint_token(const struct plan *p, uint16_t id, struct slice name);
struct plan_value_option theme_paint_value(const struct plan *p, enum generated_style_id id, struct slice name);
// Resolve a mounted field using the product's fixed tokens or the contextual theme.
struct plan_value theme_themed(const struct plan *p, struct u32_list order, struct properties_field field, struct plan_value v);
struct plan_value_option theme_resolve(const struct plan *p, struct u32_list order, struct properties_field field, const struct plan_value *v);
// Any theme entry's default value by name (colours, lengths, numbers, font families).
struct slice_option theme_any_token(const struct plan *p, struct slice name);
// Generated products already have the parser's answers and skip this hook.
struct u32_u8_map theme_in_batch_u32_u8_map(const struct core_plan_links *links, const struct plan *plan, struct u32_u8_map (*parse)(void *context), void *context);
// Generated products already have the parser's answers and skip this hook.
bool theme_in_batch_vm_admission_slice_result(const struct core_plan_links *links, const struct plan *plan, bool (*parse)(void *context, struct vm_admission *out, struct slice *error), void *context, struct vm_admission *out, struct slice *error);
// Generated products already have the parser's answers and skip this hook.
bool theme_in_batch_state_session_slice_result(const struct core_plan_links *links, const struct plan *plan, bool (*parse)(void *context, struct state_session *out, struct slice *error), void *context, struct state_session *out, struct slice *error);
// Generated products already have the parser's answers and skip this hook.
struct modes theme_in_batch_modes(const struct core_plan_links *links, const struct plan *plan, struct modes (*parse)(void *context), void *context);
// Generated products already have the parser's answers and skip this hook.
struct inks theme_in_batch_inks(const struct core_plan_links *links, const struct plan *plan, struct inks (*parse)(void *context), void *context);
// Whether `links` carries the full contextual theme (origin / development hosts).
bool theme_contextual(struct core_plan_links links);
// Combined image and contextual-host lookup helper.
struct support_lower_option theme_lookup_extra(struct core_plan_links links, struct slice key);
// The plan reserves one stack per generic, in wire order after the Family tag.
struct stack_member_kind_u16_pair_option theme_generic_font_stack(struct slice name);
// Prefer an exact stack such as `"Display", sans-serif` over any of its members.
struct u16_option theme_font_family_stack(const struct plan *plan, struct slice text);
// Carried string column for dynamic `prop.type` on text inputs.
struct properties_field_option theme_dynamic_control_field(const struct plan *p, struct bindings_row b);
// Whether `b` is a non-literal `prop.type` binding attached to a `NodeType::TextInput` (excluding
// `textarea`) whose values stay inside text-field keyboard/password kinds (`LLP 1246.000` D1).
bool theme_dynamic_text_input_type(const struct plan *p, struct bindings_row b);
bool theme_skips_table(struct core_plan_links links, struct slice key);
// ---- engine/core-plan/src/tier2.rs -------------------------------------------------------------

// Admission needs only the promoted sites. The build also reports why.
struct generated_style_id_slice_pair_list tier2_promotions(const struct plan *p, const struct nodes_row *node);
// Whether the authored plan promotes to Tier-2 inline text (`LLP 1186.003` D1).
bool tier2_needs_tier2_text(const struct plan *plan);
// ---- engine/core-plan/src/translate.rs ---------------------------------------------------------

// Fallback in points for linking a grouped row before UIKit supplies its inset (LLP 1263.004 D5).
enum : int32_t { UIKIT_GROUPED_ROW_INSET = 20 };
// Empty links, absolute app paths and URLs are valid. Only non-native hosts accept fragments.
bool translate_href(struct slice s);
bool translate_valid_href_scheme(struct slice s);
// Whether the position can be `fixed`, also behind a condition that only the page can compute.
// Any other open position has a computed-style diagnostic.
bool translate_fixed_position(const struct plan *p, struct bindings_row b);
bool core_plan_links_measures_fixed(const struct core_plan_links *self, const struct plan *p);
// Whether this catalogue accepts the named value on the first revision.
bool translate_first_word(struct support_lower rule, struct slice word);
struct translate_binding_option translate_binding(uint32_t select, const struct plan *plan, struct bindings_row binding, struct support_lower rule, struct code_value v, struct core_plan_links links);
// A literal beyond the scalar parser is compiled into the node's style program, including on an
// otherwise stateful mount. Settlement has no parser to run for it.
struct value_style_value_option translate_linked_literal(const struct plan *p, struct bindings_row b, struct core_plan_links links);
// The generator needs a parse arm for a clear even when the row reads it directly.
struct computed_declaration_option translate_linked_declaration(const struct plan *p, struct bindings_row b, struct core_plan_links links);
bool translate_scene(const struct plan *p, struct constraints space, struct support_lower_option (*lookup)(void *context, struct slice), void *context, struct core_plan_links links, bool defer_properties, struct u32_list nodes, struct launch_scene *out, struct slice *error);
struct plan_value translate_resolve_theme_literal(const struct plan *plan, struct bindings_row binding, const struct core_plan_links *links, struct plan_value value);
// Parents precede children, with siblings in declared order on the validated plan.
struct u32_list translate_mount_order(const struct plan *p, struct region_links_option regions);
// The marker follows the first `cut` static mounts, before any trailing sibling. Only the region
// link computes an interval; admission has refused a plan with a region and none.
struct u32_list_u32_size_pair_option_pair translate_schedule(const struct plan *p, struct region_links_option regions);
// ---- engine/core-plan/src/visibility.rs --------------------------------------------------------

bool visibility_selected(struct slice_size_map used);
bool visibility_declaration(struct bindings_row b);
// Scene projection of an admitted declaration. Admission checked the value and its owner.
bool visibility_at(const struct plan *p, uint32_t id);
// This checks the declaration. Callers check for children and admission verifies that the label
// owns its frame at every mount.
bool visibility_passive_hidden_text(const struct plan *p, const struct nodes_row *n);
// A native caption or paragraph may draw its descendants as a single string. `leaf` answers
// whether an element holds nothing.
bool mounts_mounts_hidden_content(const struct mounts_mounts *self, bool (*leaf)(void *context, uint32_t), void *context, uint32_t arg2);
bool visibility_passive(const struct plan *p, const struct nodes_row *n, bool inherited);
// ---- engine/core-plan/src/vocab.rs -------------------------------------------------------------

// Apple presenters can use the web column for ordinary styles. Keep their measured
// safeAreaPadding default in either case (LLP 1123 D11).
float vocab_safe_area_padding(enum metrics_column column);
struct f32_option vocab_list_row_inset(enum metrics_column column);
bool vocab_f64_fract_is_zero(double n);
double vocab_f64_round(double n);
#endif
