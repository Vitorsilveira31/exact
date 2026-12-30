// Taffy-free CSS style storage, value grammars, color roles/themes, and wire codecs generated
// from `kernel/tables/schema.json` (P11, P15).
#ifndef COMPILER_STYLE_H
#define COMPILER_STYLE_H
#include "../schema/schema.h"

// A size resolved from the box's intrinsic contributions.
enum intrinsic_size : uint8_t {
    // The narrowest size obtainable by wrapping.
    INTRINSIC_SIZE_MIN_CONTENT,
    // The size without soft wrapping.
    INTRINSIC_SIZE_MAX_CONTENT,
    // The available size clamped between the intrinsic bounds.
    INTRINSIC_SIZE_FIT_CONTENT,
};

// An edge of the viewport: which safe-area inset an `env()` length names.
enum env_edge : uint8_t {
    // `safe-area-inset-top`.
    ENV_EDGE_TOP = 0,
    // `safe-area-inset-right`.
    ENV_EDGE_RIGHT = 1,
    // `safe-area-inset-bottom`.
    ENV_EDGE_BOTTOM = 2,
    // `safe-area-inset-left`.
    ENV_EDGE_LEFT = 3,
};

// A layout region a native host reports beside the safe area (LLP 1123 D10): UIKit's and AppKit's
// `LayoutRegion`s, each an inset per edge from the layout viewport, which
// `env(-exact-<region>-inset-<edge>)` names. The `Corners` regions are the same region with the
// host's corner adaptation: left and right adapt on the horizontal axis, top and bottom on the
// vertical one.
enum region : uint8_t {
    // `-exact-safe-area-corners-inset-`: the safe area kept clear of the display's or
    // window's corners.
    REGION_SAFE_AREA_CORNERS = 0,
    // `-exact-layout-margins-inset-`: the platform's layout margins, at least the safe area.
    REGION_LAYOUT_MARGINS = 1,
    // `-exact-layout-margins-corners-inset-`: the layout margins kept clear of the corners.
    REGION_LAYOUT_MARGINS_CORNERS = 2,
    // `-exact-readable-content-inset-`: a width comfortable for reading, inside the margins.
    REGION_READABLE_CONTENT = 3,
    // `-exact-readable-content-corners-inset-`: the readable content kept clear of the
    // corners.
    REGION_READABLE_CONTENT_CORNERS = 4,
};

// A viewport segment variable (CSS-ENV-1 §2.3): which length of segment `(x, y)` an
// `env(viewport-segment-<var> x y)` names.
enum segment_var : uint8_t {
    // `viewport-segment-width`.
    SEGMENT_VAR_WIDTH = 0,
    // `viewport-segment-height`.
    SEGMENT_VAR_HEIGHT = 1,
    // `viewport-segment-top`: the top edge, from the viewport's top.
    SEGMENT_VAR_TOP = 2,
    // `viewport-segment-left`: the left edge, from the viewport's left.
    SEGMENT_VAR_LEFT = 3,
    // `viewport-segment-bottom`: the bottom edge, from the viewport's top (a `DOMRect`'s
    // `bottom`, as Chromium resolves it).
    SEGMENT_VAR_BOTTOM = 4,
    // `viewport-segment-right`: the right edge, from the viewport's left.
    SEGMENT_VAR_RIGHT = 5,
};

// The viewport dimension a CSS length uses (CSS Values 4 §6.1.2).
enum viewport_unit : uint8_t {
    // Large viewport width (`vw`).
    VIEWPORT_UNIT_VW,
    // Large viewport height (`vh`).
    VIEWPORT_UNIT_VH,
    // The smaller large viewport dimension.
    VIEWPORT_UNIT_VMIN,
    // The larger large viewport dimension.
    VIEWPORT_UNIT_VMAX,
    // Small viewport width.
    VIEWPORT_UNIT_SVW,
    // Small viewport height.
    VIEWPORT_UNIT_SVH,
    // Large viewport width.
    VIEWPORT_UNIT_LVW,
    // Large viewport height.
    VIEWPORT_UNIT_LVH,
    // Dynamic viewport width.
    VIEWPORT_UNIT_DVW,
    // Dynamic viewport height.
    VIEWPORT_UNIT_DVH,
};

// A calculation a row holds: a handle to its interned entry.
struct calc_comparison {
    struct style_intern_value_u8_list_style_style_calc_entry *value;
};

enum dimension_kind : uint8_t {
    DIMENSION_AUTO,
    DIMENSION_INTRINSIC,
    DIMENSION_POINTS,
    DIMENSION_PERCENT,
    DIMENSION_CALC,
    DIMENSION_ENV,
    DIMENSION_REGION,
    DIMENSION_SEGMENT,
    DIMENSION_VIEWPORT,
    DIMENSION_COMPARE,
};
// A length: automatic, absolute points, a percentage of the parent (0–100), a percentage plus
// points — CSS's `calc(<p>% + <n>px)`, which the engine resolves against the percentage's basis —
// or a safe-area inset of the viewport plus points — `env(safe-area-inset-<edge>)` and
// `calc(env(safe-area-inset-<edge>) + <n>px)`, resolved against the kernel's `Env` at layout.
struct dimension {
    enum dimension_kind kind;
    union {
        // A size resolved during layout of the box.
        enum intrinsic_size intrinsic;
        // Layout points.
        float points;
        // Percent of the containing block, authored as 0–100.
        float percent;
        // Percent of the containing block (0–100) plus points: `calc(50% - 89px)` is
        // `Calc(50.0, -89.0)`.
        struct {
            float percent;
            float pixels;
        } calc;
        // The viewport's safe-area inset at an edge, plus points (zero for a bare
        // `env()`).
        struct {
            enum env_edge edge;
            float fallback;
        } env;
        // A layout region's inset at an edge plus points (LLP 1123 D10; `env`).
        struct {
            enum region first;
            enum env_edge second;
            float third;
        } region;
        // A viewport segment's length (LLP 1078 D3): `env(viewport-segment-<var> <x>
        // <y>)`, plus points. Undefined on a viewport with one segment, or past its grid:
        // the row's initial value then (CSS-ENV-1 §2.3).
        struct {
            enum segment_var first;
            uint8_t second;
            uint8_t third;
            float fourth;
        } segment;
        // A percentage of a viewport dimension, resolved at layout.
        struct {
            enum viewport_unit unit;
            float value;
        } viewport;
        // A math function the other forms do not hold exactly: its simplified calculation
        // tree (CSS Values 4 §10.10), interned, so the row holds a handle; resolved as
        // `env()` is, or at layout against its basis when it holds a percentage (`calc`).
        struct calc_comparison compare;
    };
};

// A packed RGBA color, `0xRRGGBBAA`.
struct style_color {
    uint32_t value;
};

enum color_value_kind : uint8_t {
    COLOR_VALUE_FIXED,
    COLOR_VALUE_LIGHT_DARK,
    COLOR_VALUE_ROLE,
    COLOR_VALUE_PLATFORM,
    COLOR_VALUE_WIDE,
    COLOR_VALUE_MOVING,
    COLOR_VALUE_PROFILED,
};
// A colour as authored, which may not be a single colour yet.
//
// The deferred-value shape `Dimension` already has: the row stores what was written and something
// else resolves it later. A length resolves in the kernel because layout depends on it; a colour
// resolves in the **host**, because nothing about layout depends on a colour and because the
// browser is the one that should resolve `light-dark()` — handed the function it does so per
// element against the inherited `color-scheme`, with no work of ours. @ref LLP 1034 D1/D2
struct color_value {
    enum color_value_kind kind;
    union {
        // One colour, whatever the appearance.
        struct style_color fixed;
        // CSS `light-dark(a, b)`: the first under a light scheme, the second under a dark
        // one.
        struct {
            struct style_color light;
            struct style_color dark;
        } light_dark;
        // A colour role (LLP 1095 D2), by id into `COLOR_ROLES`: the platform's own
        // colour where a host has it, the role's pair everywhere else.
        uint8_t role;
        // A `-exact-platform-color()` (LLP 1095 D3), by id into the interned table.
        uint16_t platform;
        // A colour in its own space, or a `light-dark()` with one (LLP 1100 D2), by id
        // into `style::wide`.
        uint16_t wide;
        // A paint-motion frame (LLP 1100 D2): extended linear sRGB in 1/2048ths and 8-bit
        // alpha. Never authored; not interned.
        struct {
            struct i16_x3 offsets;
            uint8_t count;
        } moving;
        // A colour in a profile's space (LLP 1100 D3), by id into `style::profiled`.
        uint16_t profiled;
    };
};

struct color_value_option {
    bool some;
    struct color_value value;
};

enum line_height_kind : uint8_t {
    LINE_HEIGHT_NORMAL,
    LINE_HEIGHT_NUMBER,
    LINE_HEIGHT_LENGTH,
};
// CSS line-height, preserved through inheritance and resolved per receiving font.
struct line_height {
    enum line_height_kind kind;
    union {
        // A unitless multiple of the receiving font size.
        float number;
        // An absolute length in logical pixels.
        float length;
    };
};

enum paint_fallback_kind : uint8_t {
    PAINT_FALLBACK_DEFAULT,
    PAINT_FALLBACK_NONE,
    PAINT_FALLBACK_CURRENT_COLOR,
    PAINT_FALLBACK_COLOR,
};
// What a `url()` paint falls back to when its server is missing or of the wrong type (SVG 2
// §13.2): `none` unless the author gave one.
struct paint_fallback {
    enum paint_fallback_kind kind;
    union {
        // A colour.
        struct color_value color;
    };
};

enum paint_kind : uint8_t {
    PAINT_NONE,
    PAINT_CURRENT_COLOR,
    PAINT_COLOR,
    PAINT_URL,
};
// SVG paint (`fill`, `stroke`, `stop-color`): `none`, `currentcolor`, a colour, or a paint server
// `url(#id)` with an optional fallback (LLP 1055.000 D3, D7). Only same-document references: an
// external URL is refused.
struct paint {
    enum paint_kind kind;
    union {
        // A colour, fixed or `light-dark()`.
        struct color_value color;
        // A paint server by id, and what paints when it does not resolve.
        struct {
            struct slice url;
            struct paint_fallback fallback;
        } url;
    };
};

// SVG `stroke-dasharray`: `none` (empty) or non-negative lengths in user units. An odd list
// repeats to make it even, as SVG 2 §13.5.7 says; a negative value makes the whole value invalid.
struct dash_array {
    struct f32_list value;
};

// SVG 2 `paint-order`: the order fill (0), stroke (1) and markers (2) paint in; `normal` is `[0,
// 1, 2]`.
struct paint_order {
    struct u8_x3 value;
};

// SVG `marker-start`, `marker-mid` and `marker-end`: `none`, or a `marker` by `url(#id)` (LLP
// 1055.000 D9).
struct marker_ref {
    struct slice_option value;
};

// Two floats.
struct vec2 {
    // Horizontal.
    float x;
    // Vertical.
    float y;
};

// One text shadow.
struct glyph_shadow {
    // The colour; `None` is `currentcolor`, the text's own colour.
    struct color_value_option color;
    // `<offset-x> <offset-y>`, points.
    struct vec2 offset;
    // The blur radius, points (a Gaussian of standard deviation half of it).
    float blur;
};

struct glyph_shadow_option {
    bool some;
    struct glyph_shadow value;
};

// CSS `text-shadow`: `none`, or one shadow under the node's glyphs and decorations, inherited
// (LLP 1077 D3).
struct text_shadow {
    struct glyph_shadow_option value;
};

struct color_value_list {
    struct color_value *at;
    uint32_t count, room;
};

// `-exact-symbol-palette`: `none`, or one to three colours for a symbol drawn with
// `-exact-symbol-rendering: palette`.
struct symbol_palette {
    struct color_value_list value;
};

// The rare rows of a style: shared, and absent while every one holds its initial value. Reads see
// the initial values then; a write makes them the style's own.
struct rare {
    struct rare_rows *value;
};

// The cold rows of a style: shared, and absent while every one holds its initial value. Reads see
// the initial values then; a write makes them the style's own.
struct cold {
    struct cold_rows *value;
};

// Style values shared independently of animation declarations.
struct ordinary_rows {
    struct dimension width;
    struct dimension height;
    struct dimension min_width;
    struct dimension min_height;
    struct dimension max_width;
    struct dimension max_height;
    struct dimension padding_top;
    struct dimension padding_right;
    struct dimension padding_bottom;
    struct dimension padding_left;
    struct dimension margin_top;
    struct dimension margin_right;
    struct dimension margin_bottom;
    struct dimension margin_left;
    enum flex_direction flex_direction;
    enum flex_wrap flex_wrap;
    enum justify_content justify_content;
    enum align_items align_items;
    enum align_self align_self;
    enum align_content align_content;
    float flex_grow;
    float flex_shrink;
    struct dimension flex_basis;
    enum position_type position_type;
    struct dimension top;
    struct dimension right;
    struct dimension bottom;
    struct dimension left;
    float row_gap;
    float column_gap;
    enum display display;
    enum box_sizing box_sizing;
    enum generated_overflow overflow_x;
    enum generated_overflow overflow_y;
    enum grid_auto_flow grid_auto_flow;
    enum justify_items justify_items;
    enum generated_direction direction;
    float border_width_top;
    float border_width_right;
    float border_width_bottom;
    float border_width_left;
    struct color_value_option background_color;
    float opacity;
    struct dimension border_radius_top_left;
    struct dimension border_radius_top_right;
    struct dimension border_radius_bottom_right;
    struct dimension border_radius_bottom_left;
    struct color_value_option caret_color;
    float font_size;
    uint16_t font_weight;
    enum font_style font_style;
    uint16_t font_family;
    enum text_align text_align;
    struct line_height line_height;
    float letter_spacing;
    enum text_decoration_line text_decoration_line;
    uint8_t font_variant_numeric;
    uint32_t line_clamp;
    struct color_value text_color;
    enum white_space white_space;
    enum field_sizing field_sizing;
    enum overflow_wrap overflow_wrap;
    enum border_style border_style_top;
    enum border_style border_style_right;
    enum border_style border_style_bottom;
    enum border_style border_style_left;
    enum wrap_flow wrap_flow;
    float shape_margin;
    enum interpolate_size interpolate_size;
    struct paint fill;
    struct paint stroke;
    float stroke_width;
    enum stroke_linecap stroke_linecap;
    enum stroke_linejoin stroke_linejoin;
    float stroke_miterlimit;
    struct dash_array stroke_dasharray;
    float stroke_dashoffset;
    float fill_opacity;
    float stroke_opacity;
    enum fill_rule fill_rule;
    enum visibility visibility;
    struct paint_order paint_order;
    enum clip_rule clip_rule;
    enum text_anchor text_anchor;
    enum dominant_baseline dominant_baseline;
    enum pointer_events pointer_events;
    struct marker_ref marker_start;
    struct marker_ref marker_mid;
    struct marker_ref marker_end;
    enum color_interpolation_filters color_interpolation_filters;
    enum text_transform text_transform;
    struct color_value_option accent_color;
    enum appearance appearance;
    struct text_shadow text_shadow;
    float text_stroke_width;
    struct color_value_option text_stroke_color;
    enum symbol_rendering symbol_rendering;
    struct symbol_palette symbol_palette;
    enum cursor cursor;
    int32_t order;
    float text_indent;
    enum hyphens hyphens;
    uint16_t column_count;
    enum column_fill column_fill;
    uint16_t widows;
    uint16_t orphans;
    enum break_between break_before;
    enum break_between break_after;
    enum break_inside break_inside;
    enum dynamic_range_limit dynamic_range_limit;
    enum color_scheme color_scheme;
    enum control_size control_size;
    enum text_box_trim text_box_trim;
    enum text_box_edge text_box_edge;
    enum outline_style outline_style;
    enum text_wrap_style text_wrap_style;
    uint32_t mode;
    float font_stretch;
    struct font_variations font_variation_settings;
    enum font_optical_sizing font_optical_sizing;
    enum font_smoothing font_smoothing;
    uint8_t font_variant_ligatures;
    struct font_features font_feature_settings;
    struct dimension local_inset_top;
    struct dimension local_inset_right;
    struct dimension local_inset_bottom;
    struct dimension local_inset_left;
    enum image_rendering image_rendering;
    // The rows few nodes set (`RareRows`).
    struct rare rare;
    // Effect rows, shared until written.
    struct cold cold;
};

// A computed `aspect-ratio`. The initial value is `auto`.
struct aspect_ratio {
    // `auto` was given: a replaced element's natural ratio wins.
    bool auto_;
    // `<ratio>` as authored, `[width, height]`; a lone number `n` is `n / 1`.
    struct f32_x2_option ratio;
};

struct grid_track_component_list {
    struct grid_track_component *at;
    uint32_t count, room;
};

// A grid template, including the names on its explicit lines.
struct grid_tracks {
#if !EXACT_WASM
    struct grid_track_component_list components;
    struct slice_list_list line_names;
#endif
    struct slice css;
#if EXACT_WASM
    bool finite;
    bool valid;
#endif
};

enum grid_line_kind : uint8_t {
    GRID_LINE_AUTO,
    GRID_LINE_LINE,
    GRID_LINE_NAMED_LINE,
    GRID_LINE_SPAN,
    GRID_LINE_NAMED_SPAN,
};
// One edge of a grid placement.
struct grid_line {
    enum grid_line_kind kind;
    union {
        // A 1-based line index (negative counts from the end).
        int16_t line;
        // The nth line with a custom name (`0` means the first).
        struct {
            struct slice name;
            int16_t line;
        } named_line;
        // Span this many tracks.
        uint16_t span;
        // Span to the nth line with a custom name (`0` means the first).
        struct {
            struct slice name;
            uint16_t count;
        } named_span;
    };
};

// An item's placement on one grid axis.
struct grid_placement {
#if !EXACT_WASM
    // Start edge.
    struct grid_line start;
    // End edge.
    struct grid_line end;
#else
    struct slice css;
    bool valid;
#endif
};

enum clip_kind : uint8_t {
    CLIP_NONE,
    CLIP_URL,
    CLIP_PATH,
    CLIP_SHAPE,
};
struct clip {
    enum clip_kind kind;
    union {
        struct slice url;
        struct {
            enum fill_rule rule;
            struct scalar_f32_list_pair_list commands;
        } path;
        struct css_shape *shape;
    };
};

// A validated clipping path. The initial value has no clipping.
struct clip_path {
    struct clip value;
};

enum shape_length_kind : uint8_t {
    SHAPE_LENGTH_PX,
    SHAPE_LENGTH_PERCENT,
};
// A CSS `<length-percentage>` in a `shape-outside` value.
struct shape_length {
    enum shape_length_kind kind;
    union {
        // Length in CSS pixels.
        float px;
        // Percentage of the reference extent.
        float percent;
    };
};

enum shape_radius_kind : uint8_t {
    SHAPE_RADIUS_LENGTH,
    SHAPE_RADIUS_CLOSEST,
    SHAPE_RADIUS_FARTHEST,
};
// A CSS `<shape-radius>` in `circle()` or `ellipse()`.
struct shape_radius {
    enum shape_radius_kind kind;
    union {
        // Non-negative `<length-percentage>`.
        struct shape_length length;
    };
};

struct shape_length_x2 {
    struct shape_length at[2];
};

struct shape_radius_x2 {
    struct shape_radius at[2];
};

struct shape_length_x4 {
    struct shape_length at[4];
};

struct shape_length_shape_length_pair_list {
    struct shape_length_shape_length_pair *at;
    uint32_t count, room;
};

enum basic_shape_kind : uint8_t {
    BASIC_SHAPE_NONE,
    BASIC_SHAPE_CIRCLE,
    BASIC_SHAPE_ELLIPSE,
    BASIC_SHAPE_INSET,
    BASIC_SHAPE_POLYGON,
};
// The parsed basic shape stored inside `ShapeOutside`.
struct basic_shape {
    enum basic_shape_kind kind;
    union {
        // `circle(<radius> at <x> <y>)`.
        struct {
            // Circle radius.
            struct shape_radius radius;
            // Center `[x, y]`.
            struct shape_length_x2 position;
        } circle;
        // `ellipse(<rx> <ry> at <x> <y>)`.
        struct {
            // Radii `[rx, ry]`.
            struct shape_radius_x2 radii;
            // Center `[x, y]`.
            struct shape_length_x2 position;
        } ellipse;
        // `inset(<top> <right> <bottom> <left> round <radius>)`.
        struct {
            // `[top, right, bottom, left]`.
            struct shape_length_x4 edges;
            // Uniform corner radius.
            struct shape_length radius;
        } inset;
        // `polygon([nonzero | evenodd,] <x> <y>, ...)`.
        struct {
            // Up to 64 `(x, y)` vertices.
            struct shape_length_shape_length_pair_list points;
            // `true` for `evenodd`, `false` for `nonzero`.
            bool evenodd;
        } polygon;
    };
};

// A validated `shape-outside` value; default is `none` (the exclusion's box).
//
// Accepts circle, ellipse, inset with one round radius, and up to 64 polygon vertices. Polygon
// fill rules and disjoint band intervals are preserved.
struct shape_outside {
    struct basic_shape value;
};

// The axis of a held translate a drag timeline reads.
enum style_timeline_axis : uint8_t {
    // The horizontal translate.
    STYLE_TIMELINE_AXIS_X,
    // The vertical translate.
    STYLE_TIMELINE_AXIS_Y,
};

// `-exact-drag-timeline`: the timeline a node's held translate drives.
struct drag_timeline {
    // The timeline's name, a `<dashed-ident>`; `None` is `none`.
    struct slice_option name;
    // The axis it reads.
    enum style_timeline_axis axis;
};

// `animation-timeline`: `auto` (the clock), a named timeline, or a clock timeline,
// `-exact-clock(<ident>)`: the clock, from a start every animation on the same one shares (LLP
// 1055.002 D2, a deviation LLP 1001 declares).
struct animation_timeline {
    struct slice_option value;
};

enum timeline_scope_kind : uint8_t {
    TIMELINE_SCOPE_NONE,
    TIMELINE_SCOPE_ALL,
    TIMELINE_SCOPE_NAMES,
};
// `timeline-scope` (Scroll-driven Animations 1 §4.2): the timeline names a node declares in scope
// for its subtree.
struct timeline_scope {
    enum timeline_scope_kind kind;
    union {
        // A list of `<dashed-ident>`s, as its canonical text: `--a, --b`. One string, not
        // a list of them, is less code in every artifact that carries the row and sets
        // none (LLP 1047 D9).
        struct slice names;
    };
};

struct gradient_list {
    struct gradient *at;
    uint32_t count, room;
};

// The row: `none` (the initial value, no layers) or gradient layers, the first painted on top, as
// CSS paints them.
struct background_image {
    struct gradient_list value;
};

enum corner_kind : uint8_t {
    CORNER_SUPERELLIPSE,
    CORNER_APPLE_CONTINUOUS,
};
// One corner's shape.
struct corner {
    enum corner_kind kind;
    union {
        // `superellipse(K)`; the keywords are values of K.
        float superellipse;
    };
};

struct corner_x4 {
    struct corner at[4];
};

// The row: top-left, top-right, bottom-right, bottom-left, as CSS orders the shorthand.
struct corner_shape {
    struct corner_x4 value;
};

// CSS `transform-origin`: two positions (a third, `z`, must be zero). Its CSS initial value is
// `50% 50%`; an SVG element without the row takes the UA stylesheet's `0 0`
// (`TransformOrigin::SVG`).
struct transform_origin {
    // Horizontal: user units, or a percentage of the reference box.
    struct dimension x;
    // Vertical.
    struct dimension y;
};

// `scroll-timeline-name` or `view-timeline-name`: `none`, or one `<dashed-ident>`.
struct timeline_name {
    struct slice_option value;
};

enum range_offset_kind : uint8_t {
    RANGE_OFFSET_PX,
    RANGE_OFFSET_PERCENT,
};
// A `<length-percentage>` along a timeline or one of its ranges: points from its start, or a
// percentage of its length.
struct range_offset {
    enum range_offset_kind kind;
    union {
        // Points (`px`, or a bare number).
        float px;
        // A percentage, as written (`50` for `50%`).
        float percent;
    };
};

struct range_offset_option {
    bool some;
    struct range_offset value;
};

struct range_offset_option_x2 {
    struct range_offset_option at[2];
};

// `view-timeline-inset`: how far the scrollport's start and end edges move in for a view
// timeline; `None` is `auto`, the scroller's `scroll-padding` on that side.
struct view_timeline_inset {
    struct range_offset_option_x2 value;
};

// The rows few nodes set (`OrdinaryRows::rare`).
struct rare_rows {
    struct aspect_ratio aspect_ratio;
    struct grid_tracks grid_template_columns;
    struct grid_tracks grid_template_rows;
    struct grid_placement grid_column;
    struct grid_placement grid_row;
    struct clip_path clip_path;
    struct shape_outside shape_outside;
    struct paint stop_color;
    float stop_opacity;
    struct marker_ref svg_mask;
    struct paint flood_color;
    float flood_opacity;
    struct paint lighting_color;
    struct animations exit_animation;
    struct transitions layout_transition;
    struct drag_timeline drag_timeline;
    struct animation_timeline animation_timeline;
    struct timeline_scope timeline_scope;
    struct background_image mask_image;
    struct corner_shape corner_shape;
    struct transform_origin perspective_origin;
    struct dimension column_width;
    enum animation_trigger animation_trigger;
    struct dimension scroll_padding_top;
    struct dimension scroll_padding_right;
    struct dimension scroll_padding_bottom;
    struct dimension scroll_padding_left;
    struct color_value placeholder_color;
    struct dimension scroll_margin_top;
    struct dimension scroll_margin_right;
    struct dimension scroll_margin_bottom;
    struct dimension scroll_margin_left;
    float zoom;
    enum vertical_align vertical_align;
    struct dimension baseline_shift;
    float border_spacing;
    float outline_width;
    struct color_value_option outline_color;
    float outline_offset;
    enum tint_adjustment tint_adjustment;
    struct dimension hit_slop_top;
    struct dimension hit_slop_right;
    struct dimension hit_slop_bottom;
    struct dimension hit_slop_left;
    struct color_value glass_tint;
    struct timeline_name scroll_timeline_name;
    enum timeline_axis scroll_timeline_axis;
    struct timeline_name view_timeline_name;
    enum timeline_axis view_timeline_axis;
    struct view_timeline_inset view_timeline_inset;
    uint8_t safe_area;
    struct dimension inset_block_start;
    struct dimension inset_block_end;
    struct dimension inset_inline_start;
    struct dimension inset_inline_end;
    enum content_visibility content_visibility;
    struct dimension contain_intrinsic_height;
    struct dimension padding_inline_start;
    struct dimension padding_inline_end;
    struct dimension margin_inline_start;
    struct dimension margin_inline_end;
};

struct box_shadow_list {
    struct box_shadow *at;
    uint32_t count, room;
};

// The row: `none` (the initial value, no shadows) or a list, painted as CSS paints it, the first
// shadow on top.
struct box_shadows {
    struct box_shadow_list value;
};

struct backdrop_op_list {
    struct backdrop_op *at;
    uint32_t count, room;
};

// `none` (empty), or one blur and one saturation in their authored order.
struct backdrop_filter {
    struct backdrop_op_list value;
};

struct filter_fn_list {
    struct filter_fn *at;
    uint32_t count, room;
};

// CSS `filter`: `none` (empty) or a list of `FilterFn`s, applied in order.
struct filter_list {
    struct filter_fn_list value;
};

// A view progress timeline's named ranges (Scroll-driven Animations 1 §3.1), each a stretch of
// scroll offsets where the subject's border box stands so against the scrollport.
enum range_name : uint8_t {
    // From the subject's start edge at the scrollport's end edge to its end edge at the
    // scrollport's start edge: the whole timeline.
    RANGE_NAME_COVER,
    // From fully inside the scrollport to leaving it; or, for a subject larger than the
    // scrollport, from covering it to no longer covering it.
    RANGE_NAME_CONTAIN,
    // From 0% of `cover` to 0% of `contain`: entering.
    RANGE_NAME_ENTRY,
    // From 100% of `contain` to 100% of `cover`: leaving.
    RANGE_NAME_EXIT,
    // The subject's start edge, then its end edge, at the scrollport's end edge.
    RANGE_NAME_ENTRY_CROSSING,
    // The subject's start edge, then its end edge, at the scrollport's start edge.
    RANGE_NAME_EXIT_CROSSING,
};

struct range_name_option {
    bool some;
    enum range_name value;
};

// One end of `animation-range`: a point along the whole timeline (no name), or along one of its
// named ranges.
struct range_edge {
    // The named range, if one is named.
    struct range_name_option name;
    // The point along it.
    struct range_offset offset;
};

struct range_edge_x2 {
    struct range_edge at[2];
};

struct range_edge_x2_option {
    bool some;
    struct range_edge_x2 value;
};

// `animation-range`: where on the timeline the animations run from 0% to 100%; `None` is `normal`
// at both ends.
struct animation_range {
    struct range_edge_x2_option value;
};

// The axis a `rotate` turns about, as authored (not normalised): `z` for a bare angle, CSS's
// initial.
struct rotate_axis {
    struct f32_x3 value;
};

// Ordered attempts, each its flips in order; an empty list is CSS `none`.
struct position_try_fallbacks {
    struct slice_list_list value;
};

// The rows few nodes set (`OrdinaryRows::cold`).
struct cold_rows {
    struct i32_option z_index;
    struct color_value_option border_color_top;
    struct color_value_option border_color_right;
    struct color_value_option border_color_bottom;
    struct color_value_option border_color_left;
    struct box_shadows box_shadow;
    struct backdrop_filter backdrop_filter;
    struct vec2 translate;
    struct vec2 scale;
    float rotate;
    enum object_fit object_fit;
    enum text_overflow text_overflow;
    struct transitions transition;
    enum overscroll_behavior overscroll_behavior_x;
    enum overscroll_behavior overscroll_behavior_y;
    enum scroll_snap_type scroll_snap_type;
    enum scroll_snap_align scroll_snap_align;
    enum generated_touch_action touch_action;
    enum scrollbar_width scrollbar_width;
    struct color_value_option tint_color;
    enum scroll_behavior scroll_behavior;
    struct dimension cx;
    struct dimension cy;
    struct dimension r;
    struct dimension x;
    struct dimension y;
    struct dimension rx;
    struct dimension ry;
    struct transform_list transform;
    struct transform_origin transform_origin;
    enum transform_box transform_box;
    enum vector_effect vector_effect;
    enum mask_type mask_type;
    struct filter_list filter;
    enum mix_blend_mode mix_blend_mode;
    enum isolation isolation;
    struct background_image background_image;
    float press_scale;
    struct animation_range animation_range;
    enum background_clip background_clip;
    struct rotate_axis rotate_axis;
    float translate_z;
    float perspective;
    enum backface_visibility backface_visibility;
    float symbol_value;
    enum symbol_effect symbol_effect;
    enum press_haptic press_haptic;
    enum content_transition content_transition;
    uint16_t scroll_edge_effect;
    enum hover_effect hover_effect;
    enum smart_invert smart_invert;
    enum background_attachment background_attachment;
    enum resize resize;
    enum user_select user_select;
    enum position_area position_area;
    struct vec2 translate_percent;
    float column_rule_width;
    enum column_rule_style column_rule_style;
    struct color_value_option column_rule_color;
    enum control_corner_style control_corner_style;
    float fit;
    struct position_try_fallbacks position_try_fallbacks;
    float press_opacity;
    struct color_value press_background_color;
    struct color_value press_color;
    float press_opacity_to;
    struct vec2 translate_velocity;
    enum scroll_snap_stop scroll_snap_stop;
    enum cursor press_cursor;
    uint8_t scroll_edge_effect_hidden;
    enum writing_mode writing_mode;
};

// A declaration shared independently of the other style rows.
struct animation_declaration {
    struct animations *rows;
};

// Ordinary rows, shared independently of a node's animation declaration.
struct ordinary {
    struct ordinary_rows *value;
};

struct generated_style_id_relative_unit_f32_triple_list {
    struct generated_style_id_relative_unit_f32_triple *at;
    uint32_t count, room;
};

// The rows of one style authored as relative lengths, with the factor written. Empty — no
// allocation — for every style that uses none.
struct relative {
    struct generated_style_id_relative_unit_f32_triple_list value;
};

// Every style row and its provenance; also a masked patch.
struct style_props {
    // Rows explicitly set.
    struct style_mask mask;
    // The declarations the author wrote on this node (@ref LLP 1115.000 D2): an attribute or
    // a class's row, never one the compiler implied or one only inherited. Bits outside
    // `mask` request CSS unset.
    struct style_mask written;
    // The rows authored in `rem`/`em`, which the kernel keeps resolved (LLP 1069.000 D3).
    struct relative relative;
    // Ordinary rows, copied only when written.
    struct ordinary ordinary;
    // Declaration shared independently of ordinary rows.
    struct animation_declaration animation;
};

struct slice_style_props_map {
    struct slice_style_props_map_entry *at;
    uint32_t count, room;
};

// The `decoration` declarations visible to one field, in name order.
struct style_table {
    struct slice_style_props_map value;
};

enum error_decode_error_kind : uint8_t {
    ERROR_DECODE_ERROR_INVALID_RELATIVE_LENGTH,
    ERROR_DECODE_ERROR_INVALID_LINE_HEIGHT,
    ERROR_DECODE_ERROR_TRUNCATED,
    ERROR_DECODE_ERROR_BAD_COLOR_VALUE,
    ERROR_DECODE_ERROR_BAD_AUTO_I32,
    ERROR_DECODE_ERROR_BAD_MAGIC,
    ERROR_DECODE_ERROR_BAD_CLIP_PATH,
    ERROR_DECODE_ERROR_BAD_SHAPE_OUTSIDE,
    ERROR_DECODE_ERROR_BAD_ASPECT_RATIO,
    ERROR_DECODE_ERROR_BAD_BACKGROUND_IMAGE,
    ERROR_DECODE_ERROR_BAD_BOX_SHADOW,
    ERROR_DECODE_ERROR_BAD_BACKDROP_FILTER,
    ERROR_DECODE_ERROR_BAD_ROTATE_AXIS,
    ERROR_DECODE_ERROR_BAD_SYMBOL_PALETTE,
    ERROR_DECODE_ERROR_BAD_TEXT_SHADOW,
    ERROR_DECODE_ERROR_BAD_FONT_VARIATIONS,
    ERROR_DECODE_ERROR_BAD_FONT_FEATURES,
    ERROR_DECODE_ERROR_BAD_MASK_IMAGE,
    ERROR_DECODE_ERROR_BAD_CORNER_SHAPE,
    ERROR_DECODE_ERROR_BAD_DRAG_TIMELINE,
    ERROR_DECODE_ERROR_BAD_ANIMATION_TIMELINE,
    ERROR_DECODE_ERROR_BAD_ANIMATION_RANGE,
    ERROR_DECODE_ERROR_BAD_TIMELINE_SCOPE,
    ERROR_DECODE_ERROR_BAD_TIMELINE_NAME,
    ERROR_DECODE_ERROR_BAD_VIEW_TIMELINE_INSET,
    ERROR_DECODE_ERROR_BAD_POSITION_TRY_FALLBACKS,
    ERROR_DECODE_ERROR_BAD_PAINT,
    ERROR_DECODE_ERROR_BAD_DASH_ARRAY,
    ERROR_DECODE_ERROR_BAD_TRANSFORM,
    ERROR_DECODE_ERROR_BAD_TRANSFORM_ORIGIN,
    ERROR_DECODE_ERROR_BAD_PAINT_ORDER,
    ERROR_DECODE_ERROR_BAD_MARKER,
    ERROR_DECODE_ERROR_BAD_FILTER,
    ERROR_DECODE_ERROR_BAD_ANIMATION,
    ERROR_DECODE_ERROR_INVALID_ANIMATION,
    ERROR_DECODE_ERROR_UNSUPPORTED_REVISION,
    ERROR_DECODE_ERROR_SCHEMA_DIGEST_MISMATCH,
    ERROR_DECODE_ERROR_BAD_HEADER_LENGTH,
    ERROR_DECODE_ERROR_FRAME_LENGTH_MISMATCH,
    ERROR_DECODE_ERROR_FRAME_NOT_ALIGNED,
    ERROR_DECODE_ERROR_RESERVED_FLAGS,
    ERROR_DECODE_ERROR_NON_ZERO_PADDING,
    ERROR_DECODE_ERROR_UNKNOWN_OPCODE,
    ERROR_DECODE_ERROR_UNKNOWN_NODE_TYPE,
    ERROR_DECODE_ERROR_UNKNOWN_PROP,
    ERROR_DECODE_ERROR_UNKNOWN_PROP_KIND,
    ERROR_DECODE_ERROR_PROP_KIND_MISMATCH,
    ERROR_DECODE_ERROR_UNKNOWN_ENUM_VALUE,
    ERROR_DECODE_ERROR_AUTO_NOT_ADMITTED,
    ERROR_DECODE_ERROR_PERCENT_NOT_ADMITTED,
    ERROR_DECODE_ERROR_UNKNOWN_DIMENSION_KIND,
    ERROR_DECODE_ERROR_INVALID_COMPARISON,
    ERROR_DECODE_ERROR_UNKNOWN_TRACK_KIND,
    ERROR_DECODE_ERROR_TOO_MANY_TRACKS,
    ERROR_DECODE_ERROR_INVALID_GRID_TRACK,
    ERROR_DECODE_ERROR_UNKNOWN_PLACEMENT_KIND,
    ERROR_DECODE_ERROR_INVALID_GRID_SPAN,
    ERROR_DECODE_ERROR_TOO_MANY_TRANSITIONS,
    ERROR_DECODE_ERROR_UNKNOWN_TRANSITION_PROPERTY,
    ERROR_DECODE_ERROR_UNKNOWN_EASING,
    ERROR_DECODE_ERROR_UNKNOWN_STEP_POSITION,
    ERROR_DECODE_ERROR_TOO_MANY_EASING_STOPS,
    ERROR_DECODE_ERROR_INVALID_TRANSITION,
    ERROR_DECODE_ERROR_RESERVED_MASK_BITS,
    ERROR_DECODE_ERROR_TOO_MANY_CHILDREN,
    ERROR_DECODE_ERROR_TOO_MANY_LOOKS,
    ERROR_DECODE_ERROR_LOOK_STATE,
    ERROR_DECODE_ERROR_INVALID_UTF8,
    ERROR_DECODE_ERROR_STRING_TOO_LONG,
    ERROR_DECODE_ERROR_TRAILING_PAYLOAD,
    ERROR_DECODE_ERROR_PAYLOAD_OVERRUN,
    ERROR_DECODE_ERROR_NON_FINITE,
    ERROR_DECODE_ERROR_SECTION_OVERRUN,
    ERROR_DECODE_ERROR_CHECKSUM_MISMATCH,
    ERROR_DECODE_ERROR_MISSING_SECTION,
    ERROR_DECODE_ERROR_UNEXPECTED_SECTION_COUNT,
    ERROR_DECODE_ERROR_UNEXPECTED_SECTION,
    ERROR_DECODE_ERROR_INVALID_SECTION_LAYOUT,
    ERROR_DECODE_ERROR_TRAILING_SECTION,
    ERROR_DECODE_ERROR_UNKNOWN_ROW_FLAGS,
    ERROR_DECODE_ERROR_DUPLICATE_NODE,
    ERROR_DECODE_ERROR_NON_FINITE_FRAME,
    ERROR_DECODE_ERROR_INVALID_TOPOLOGY,
    ERROR_DECODE_ERROR_NON_CANONICAL_BOOL,
    ERROR_DECODE_ERROR_DUPLICATE_PROP,
    ERROR_DECODE_ERROR_NON_FINITE_PROP,
};
// A frame or payload could not be decoded. Nothing was applied.
struct error_decode_error {
    enum error_decode_error_kind kind;
    union {
        // Fewer bytes remained than the field needs.
        struct {
            size_t needed;
            size_t available;
        } truncated;
        // A colour row's tag byte named neither a fixed colour nor a `light-dark()` pair
        // (LLP 1034 D1).
        uint8_t bad_color_value;
        // An auto-integer tag was neither auto (0) nor an integer (1).
        uint8_t bad_auto_i32;
        // An `animation` row decoded but failed the sampler's validation.
        struct animation_error invalid_animation;
        // The frame revision is not one this kernel reads.
        uint16_t unsupported_revision;
        // The producer was generated from a different schema than this kernel.
        struct {
            uint64_t expected;
            uint64_t actual;
        } schema_digest_mismatch;
        // The header length is invalid for this format revision.
        uint16_t bad_header_length;
        // The declared frame length disagrees with the bytes supplied.
        struct {
            uint32_t declared;
            size_t actual;
        } frame_length_mismatch;
        // The frame length is not a multiple of 8.
        uint32_t frame_not_aligned;
        // A padding byte was nonzero; `offset` is its position in the envelope.
        struct {
            size_t offset;
        } non_zero_padding;
        // The opcode is not in the closed list.
        uint16_t unknown_opcode;
        // The node type is not in the closed list.
        uint8_t unknown_node_type;
        // The prop id is not in the table.
        uint16_t unknown_prop;
        // The prop value kind byte is not in the closed list.
        uint8_t unknown_prop_kind;
        // The wire carried a value of a kind other than the prop's declared kind.
        struct {
            enum generated_prop_id prop;
            enum prop_kind expected;
            enum prop_kind actual;
        } prop_kind_mismatch;
        // An enum byte is outside its vocabulary.
        struct {
            enum generated_style_id style;
            uint8_t value;
        } unknown_enum_value;
        // `auto` was encoded on a row whose grammar does not admit it.
        struct {
            enum generated_style_id style;
        } auto_not_admitted;
        // A percentage, alone or in a calculation, was encoded on a row CSS gives none.
        struct {
            enum generated_style_id style;
        } percent_not_admitted;
        // A dimension kind byte is not auto/points/percent.
        uint8_t unknown_dimension_kind;
        // A grid track kind byte is outside the closed grammar.
        uint8_t unknown_track_kind;
        // More grid tracks than the closed grammar allows.
        size_t too_many_tracks;
        // A grid placement kind byte is outside the closed grammar.
        uint8_t unknown_placement_kind;
        // A `transition` row carried more declarations than the wire admits.
        uint8_t too_many_transitions;
        // A `transition` row named a property discriminant the table lacks.
        uint8_t unknown_transition_property;
        // A `transition` row named an easing discriminant the table lacks.
        uint8_t unknown_easing;
        // A `steps()` easing named a step-position discriminant the table lacks.
        uint8_t unknown_step_position;
        // A `linear()` easing carried more stops than the wire admits.
        uint8_t too_many_easing_stops;
        // A `transition` row decoded but failed the evaluator's validation.
        struct transition_error invalid_transition;
        // A child list exceeds the bound.
        uint32_t too_many_children;
        // A `SetLooks` carried more than one look a state.
        uint8_t too_many_looks;
        // A look's state is unknown, repeated or out of order.
        uint8_t look_state;
        // A string field exceeds the bound.
        uint32_t string_too_long;
        // An op payload had bytes left over after its fields were read.
        struct {
            enum op_code opcode;
            size_t remaining;
        } trailing_payload;
        // An op's declared payload length runs past the frame.
        struct {
            enum op_code opcode;
            uint32_t declared;
        } payload_overrun;
        // A number that must be finite was not.
        enum generated_style_id non_finite;
        // A section directory or row count claims more than the envelope holds.
        struct {
            uint32_t declared;
        } section_overrun;
        // A section's checksum does not match its bytes.
        struct {
            uint32_t section;
        } checksum_mismatch;
        // A required section is missing from the directory.
        struct {
            uint32_t section;
        } missing_section;
        // An EXNODE envelope did not declare exactly its three sections.
        uint32_t unexpected_section_count;
        // An EXNODE directory entry was not the canonical section for its index.
        struct {
            uint32_t index;
            uint32_t expected;
            uint32_t actual;
        } unexpected_section;
        // An EXNODE section did not immediately follow the directory/previous section.
        struct {
            uint32_t section;
        } invalid_section_layout;
        // A decoded EXNODE section had bytes beyond its canonical zero padding.
        struct {
            uint32_t section;
            size_t remaining;
        } trailing_section;
        // An EXNODE row set flags outside the declared three bits.
        struct {
            uint32_t row;
            uint8_t flags;
        } unknown_row_flags;
        // An EXNODE row repeated a wire id.
        struct {
            uint32_t row;
            uint32_t id;
        } duplicate_node;
        // An EXNODE row carried a non-finite frame coordinate.
        struct {
            uint32_t row;
        } non_finite_frame;
        // An EXNODE row's parent/depth/root relation disagreed with preorder.
        struct {
            uint32_t row;
        } invalid_topology;
        // A wire boolean used a byte other than canonical zero or one.
        uint8_t non_canonical_bool;
        // An EXNODE row repeated one prop id.
        struct {
            uint32_t row;
            enum generated_prop_id prop;
        } duplicate_prop;
        // An EXNODE float prop was infinite or NaN.
        struct {
            uint32_t row;
            enum generated_prop_id prop;
        } non_finite_prop;
    };
};

// Why an `env()` text that names one of the kernel's variables is not a length (LLP 1078 D10):
// refused by name at the bake, never silently zero.
enum env_refusal : uint8_t {
    // `viewport-segment-*` takes exactly two indices, `x` then `y`.
    ENV_REFUSAL_INDEX_COUNT,
    // An index is a non-negative integer.
    ENV_REFUSAL_INDEX_FORM,
    // An index is at most 15.
    ENV_REFUSAL_INDEX_RANGE,
    // Not one of the kernel's variables.
    ENV_REFUSAL_UNKNOWN_VARIABLE,
    // `viewport-segment-*` is linked by use (LLP 1047 D2): this artifact's plan never names a
    // segment, so its grammar was not linked.
    ENV_REFUSAL_UNLINKED,
};

enum style_value_error_kind : uint8_t {
    STYLE_VALUE_ERROR_WRONG_KIND,
    STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE,
    STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED,
    STYLE_VALUE_ERROR_OUT_OF_RANGE,
    STYLE_VALUE_ERROR_BAD_COLOR,
    STYLE_VALUE_ERROR_UNSUPPORTED,
    STYLE_VALUE_ERROR_BAD_GRID_TRACKS,
    STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT,
    STYLE_VALUE_ERROR_BAD_ENV,
    STYLE_VALUE_ERROR_BAD_COMPARISON,
    STYLE_VALUE_ERROR_BAD_TRANSITION,
    STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE,
    STYLE_VALUE_ERROR_BAD_CLIP_PATH,
    STYLE_VALUE_ERROR_BAD_ASPECT_RATIO,
    STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE,
    STYLE_VALUE_ERROR_BAD_TEXT_SHADOW,
    STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS,
    STYLE_VALUE_ERROR_BAD_FONT_FEATURES,
    STYLE_VALUE_ERROR_BAD_MASK_IMAGE,
    STYLE_VALUE_ERROR_BAD_CORNER_SHAPE,
    STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE,
    STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE,
    STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE,
    STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE,
    STYLE_VALUE_ERROR_BAD_TIMELINE_NAME,
    STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET,
    STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS,
    STYLE_VALUE_ERROR_BAD_ROTATE_AXIS,
    STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE,
    STYLE_VALUE_ERROR_BAD_TEXT_STROKE,
    STYLE_VALUE_ERROR_BAD_BOX_SHADOW,
    STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER,
    STYLE_VALUE_ERROR_BAD_PAINT,
    STYLE_VALUE_ERROR_BAD_DASH_ARRAY,
    STYLE_VALUE_ERROR_BAD_TRANSFORM,
    STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN,
    STYLE_VALUE_ERROR_BAD_PAINT_ORDER,
    STYLE_VALUE_ERROR_BAD_MARKER,
    STYLE_VALUE_ERROR_BAD_FILTER,
    STYLE_VALUE_ERROR_BAD_ANIMATION,
};
// A dynamic style write (`StyleProps::set_dynamic`) was refused. Nothing changed.
struct style_value_error {
    enum style_value_error_kind kind;
    union {
        // The value's kind cannot fill this row's codec.
        struct {
            enum generated_style_id style;
            struct slice expected;
        } wrong_kind;
        // The row is an enum and the text is not one of its values.
        struct {
            enum generated_style_id style;
        } unknown_enum_value;
        // `auto` on a row that does not admit it.
        struct {
            enum generated_style_id style;
        } auto_not_admitted;
        // The number does not fit the row's integer codec.
        struct {
            enum generated_style_id style;
        } out_of_range;
        // A color text was not a CSS colour `crate::Color::parse` reads.
        struct {
            enum generated_style_id style;
        } bad_color;
        // The row's codec has no dynamic form.
        struct {
            enum generated_style_id style;
        } unsupported;
        // Not a grid track list in the kernel's closed CSS grammar.
        struct {
            enum generated_style_id style;
        } bad_grid_tracks;
        // Not a grid line placement in the kernel's closed CSS grammar.
        struct {
            enum generated_style_id style;
        } bad_grid_placement;
        // An `env()` text that names one of the kernel's variables wrongly (LLP 1078
        // D10): refused by name, never silently zero.
        struct {
            enum generated_style_id style;
            enum env_refusal refusal;
        } bad_env;
        // A `min()`, `max()` or `clamp()` length the kernel does not hold (LLP 1001 §2);
        // `reason` names what.
        struct {
            enum generated_style_id style;
            struct slice reason;
        } bad_comparison;
        // A `transition` text was not CSS shorthand the evaluator accepts.
        struct {
            enum generated_style_id style;
        } bad_transition;
        struct {
            enum generated_style_id style;
        } bad_shape_outside;
        struct {
            enum generated_style_id style;
        } bad_clip_path;
        // Not CSS `aspect-ratio`: `auto`, a ratio, or both.
        struct {
            enum generated_style_id style;
        } bad_aspect_ratio;
        // Not `none` or one gradient this kernel draws (LLP 1066).
        struct {
            enum generated_style_id style;
        } bad_background_image;
        // Not `none` or one text shadow (LLP 1077 D3).
        struct {
            enum generated_style_id style;
        } bad_text_shadow;
        // Not `normal` or up to eight `"tag" <number>` axes (LLP 1019 D9).
        struct {
            enum generated_style_id style;
        } bad_font_variations;
        // Not `normal` or up to sixteen `"tag" [<integer> | on | off]` features.
        struct {
            enum generated_style_id style;
        } bad_font_features;
        // Not `none` or one gradient mask (LLP 1077 D2).
        struct {
            enum generated_style_id style;
        } bad_mask_image;
        // Not one to four corner shapes (LLP 1077 D1).
        struct {
            enum generated_style_id style;
        } bad_corner_shape;
        // Not `none` or a `<dashed-ident>` with an optional axis.
        struct {
            enum generated_style_id style;
        } bad_drag_timeline;
        // Not `auto` or a `<dashed-ident>`.
        struct {
            enum generated_style_id style;
        } bad_animation_timeline;
        // Invalid `animation-range` endpoint or endpoint count.
        struct {
            enum generated_style_id style;
        } bad_animation_range;
        // Not `none`, `all` or a list of `<dashed-ident>`s.
        struct {
            enum generated_style_id style;
        } bad_timeline_scope;
        // Not `none` or one `<dashed-ident>`.
        struct {
            enum generated_style_id style;
        } bad_timeline_name;
        // Not one or two of `auto` and a length or percentage.
        struct {
            enum generated_style_id style;
        } bad_view_timeline_inset;
        // Not none or a list of flip-block/flip-inline/flip-start combinations.
        struct {
            enum generated_style_id style;
        } bad_position_try_fallbacks;
        // Not a CSS `rotate` (LLP 1077 D8).
        struct {
            enum generated_style_id style;
        } bad_rotate_axis;
        // Not `none` or one to three colours (LLP 1077 D10).
        struct {
            enum generated_style_id style;
        } bad_symbol_palette;
        // Not `-webkit-text-stroke` (LLP 1077 D7); `reason` names what.
        struct {
            enum generated_style_id style;
            struct slice reason;
        } bad_text_stroke;
        // Not `none` or a list of CSS `box-shadow`s exact2 draws (LLP 1077 D4); the
        // compiler names the reason (`BoxShadows::check`).
        struct {
            enum generated_style_id style;
        } bad_box_shadow;
        // Not CSS `backdrop-filter` as exact2 builds it; `reason` names what.
        struct {
            enum generated_style_id style;
            struct slice reason;
        } bad_backdrop_filter;
        // Not SVG paint: `none`, `currentcolor`, or a colour.
        struct {
            enum generated_style_id style;
        } bad_paint;
        // Not SVG `stroke-dasharray`: `none` or non-negative numbers.
        struct {
            enum generated_style_id style;
        } bad_dash_array;
        // Not a CSS or SVG transform list.
        struct {
            enum generated_style_id style;
        } bad_transform;
        // Not CSS `transform-origin`.
        struct {
            enum generated_style_id style;
        } bad_transform_origin;
        // Not SVG `paint-order`.
        struct {
            enum generated_style_id style;
        } bad_paint_order;
        // Not `none` or `url(#id)`.
        struct {
            enum generated_style_id style;
        } bad_marker;
        // Not `none`, `url(#id)` or filter functions.
        struct {
            enum generated_style_id style;
        } bad_filter;
        // Not CSS `animation` shorthand.
        struct {
            enum generated_style_id style;
        } bad_animation;
    };
};

enum gradient_direction_kind : uint8_t {
    GRADIENT_DIRECTION_ANGLE,
    GRADIENT_DIRECTION_CORNER,
};
// A linear gradient's direction.
struct gradient_direction {
    enum gradient_direction_kind kind;
    union {
        // Degrees; `to <side>` is one of 0, 90, 180, 270.
        float angle;
        // `to <corner>`: right (else left), bottom (else top).
        struct {
            // `right`, else `left`.
            bool right;
            // `bottom`, else `top`.
            bool bottom;
        } corner;
    };
};

enum gradient_kind_kind : uint8_t {
    GRADIENT_KIND_LINEAR,
    GRADIENT_KIND_CONIC,
    GRADIENT_KIND_RADIAL,
};
// The gradient's shape.
struct gradient_kind {
    enum gradient_kind_kind kind;
    union {
        // `linear-gradient()`: CSS degrees (0 is up, clockwise), or the magic corner of
        // `to <corner>`, whose angle depends on the box.
        struct gradient_direction linear;
        // `conic-gradient()` (LLP 1077 D5): stops around a centre, from an angle (CSS
        // degrees: 0 is up, clockwise); stop positions are fractions of the turn.
        struct {
            // `from <angle>`, degrees.
            float from;
            // `at <position>`: horizontal, vertical.
            struct gradient_length_x2 at;
        } conic;
        // `radial-gradient()`: a circle or an ellipse sized by an extent keyword or
        // explicit radii, centred at a position in the box.
        struct {
            // `circle`, else `ellipse`.
            bool circle;
            // How far the ending shape reaches.
            struct radial_size size;
            // Its centre: horizontal, vertical.
            struct gradient_length_x2 at;
        } radial;
    };
};

struct gradient_stop_list {
    struct gradient_stop *at;
    uint32_t count, room;
};

// One gradient.
struct gradient {
    // Repeat from the first stop to the last (linear gradients only).
    bool repeating;
    // Linear or radial, and how it is placed in the box.
    struct gradient_kind kind;
    // At least two; percentage-only lists are fixed up, lengths await the box.
    struct gradient_stop_list stops;
    // `in <space> [<method> hue]`, as written (LLP 1100 D2).
    struct interpolation_option interpolation;
};

// A stop position before the box is known.
enum stop_unit : uint8_t {
    // Percent of the gradient line.
    STOP_UNIT_PERCENT,
    // CSS pixels along the gradient line.
    STOP_UNIT_PX,
    // An omitted position, distributed by CSS's fix-up.
    STOP_UNIT_AUTO,
};

// A colour stop, positioned.
struct gradient_stop {
    // The colour, possibly a `light-dark()` pair.
    struct color_value color;
    // Position in `unit`, along the gradient line (linear) or ray (radial).
    float at;
    // The authored unit; omitted stops need the box when mixed with lengths.
    enum stop_unit unit;
};

// Where a value's text goes: the browser, or the wire, which keeps a `-exact-platform-color()` as
// written so the reader interns the same reference (LLP 1095 D1); the browser gets its web
// colour, else its fallback.
enum color_text : uint8_t {
    // CSS a browser reads.
    COLOR_TEXT_CSS,
    // What `parse` reads back as the same value.
    COLOR_TEXT_WIRE,
};

enum gradient_words_kind : uint8_t {
    GRADIENT_WORDS_INLINE,
    GRADIENT_WORDS_HEAP,
};
struct gradient_words {
    enum gradient_words_kind kind;
    union {
        struct {
            struct slice_x12 bytes;
            size_t length;
        } inline_;
        struct slice_list heap;
    };
};

// A try tactic's permutation of physical sides, top/right/bottom/left. It also exchanges the
// sizing axes when a vertical side becomes horizontal (CSS Anchor Positioning §6.1). The host
// composes the ordered flips.
struct block_tactic {
    struct u8_x4 value;
};

enum prop_value_kind : uint8_t {
    PROP_VALUE_STR,
    PROP_VALUE_BOOL,
    PROP_VALUE_INT,
    PROP_VALUE_FLOAT,
};
// A typed prop value.
struct prop_value {
    enum prop_value_kind kind;
    union {
        // Immutable UTF-8 text: short strings inline, longer strings shared.
        struct slice str;
        // A boolean.
        bool bool_;
        // A signed integer.
        int64_t int_;
        // A double.
        double float_;
    };
};

struct generated_prop_id_prop_value_pair_list {
    struct generated_prop_id_prop_value_pair *at;
    uint32_t count, room;
};

// One node's props, sorted by `PropId`.
struct prop_list {
    struct generated_prop_id_prop_value_pair_list entries;
};

struct css_shape {
    struct basic_shape geometry;
    bool position_written;
};

enum style_value_kind : uint8_t {
    STYLE_VALUE_NUMBER,
    STYLE_VALUE_TEXT,
    STYLE_VALUE_PERCENT,
    STYLE_VALUE_AUTO,
    STYLE_VALUE_VEC2,
};
// An untyped style value from a producer that resolves rows by id — a plan runner, a compiler
// lowering a literal, a TypeScript encoder. Exactly one place turns it into a row: the generated
// `StyleProps::set_dynamic`.
struct style_value {
    enum style_value_kind kind;
    union {
        // A number: dimensions in points, raw numeric rows, or colors as `0xRRGGBBAA`.
        double number;
        // CSS text borrowed while parsing; parsed rows own any text they retain.
        struct slice text;
        // A percentage, authored 0–100.
        double percent;
        // Two numbers.
        struct {
            float x;
            float y;
        } vec2;
    };
};

enum row_value_kind : uint8_t {
    ROW_VALUE_LINE_HEIGHT,
    ROW_VALUE_CLIP_PATH,
    ROW_VALUE_SHAPE_OUTSIDE,
    ROW_VALUE_ASPECT_RATIO,
    ROW_VALUE_POSITION_TRY_FALLBACKS,
    ROW_VALUE_DRAG_TIMELINE,
    ROW_VALUE_ANIMATION_TIMELINE,
    ROW_VALUE_ANIMATION_RANGE,
    ROW_VALUE_TIMELINE_SCOPE,
    ROW_VALUE_TIMELINE_NAME,
    ROW_VALUE_VIEW_TIMELINE_INSET,
    ROW_VALUE_PAINT,
    ROW_VALUE_DASH_ARRAY,
    ROW_VALUE_TRANSFORM,
    ROW_VALUE_TRANSFORM_ORIGIN,
    ROW_VALUE_PAINT_ORDER,
    ROW_VALUE_MARKER,
    ROW_VALUE_FILTER,
    ROW_VALUE_BACKGROUND_IMAGE,
    ROW_VALUE_BOX_SHADOW,
    ROW_VALUE_BACKDROP_FILTER,
    ROW_VALUE_TEXT_SHADOW,
    ROW_VALUE_FONT_VARIATIONS,
    ROW_VALUE_FONT_FEATURES,
    ROW_VALUE_MASK_IMAGE,
    ROW_VALUE_CORNER_SHAPE,
    ROW_VALUE_ROTATE_AXIS,
    ROW_VALUE_SYMBOL_PALETTE,
    ROW_VALUE_DIMENSION,
    ROW_VALUE_NUMBER,
    ROW_VALUE_COLOR_VALUE,
    ROW_VALUE_VEC2,
    ROW_VALUE_ENUM,
    ROW_VALUE_TRACKS,
    ROW_VALUE_PLACEMENT,
    ROW_VALUE_TRANSITIONS,
    ROW_VALUE_ANIMATIONS,
};
// One style row's value, read by id — the read-side twin of `StyleValue` for consumers that lower
// rows generically (a web host emitting CSS).
struct row_value {
    enum row_value_kind kind;
    union {
        // CSS line-height, retaining its kind.
        struct line_height line_height;
        // A validated CSS clipping path.
        const struct clip_path *clip_path;
        // CSS shape-outside, resolved after layout (LLP 1043.000 D1).
        const struct shape_outside *shape_outside;
        // CSS `aspect-ratio` as authored (LLP 1053 G1).
        struct aspect_ratio aspect_ratio;
        // Ordered invoker-popover flip attempts (LLP 1021 D2).
        const struct position_try_fallbacks *position_try_fallbacks;
        // `-exact-drag-timeline` (LLP 1057.003).
        const struct drag_timeline *drag_timeline;
        // CSS `animation-timeline` (LLP 1057.003).
        const struct animation_timeline *animation_timeline;
        // CSS `animation-range` (LLP 1057.003).
        const struct animation_range *animation_range;
        // CSS `timeline-scope` (LLP 1057.003 D4).
        const struct timeline_scope *timeline_scope;
        // CSS `scroll-timeline-name` or `view-timeline-name` (LLP 1057.003 D5).
        const struct timeline_name *timeline_name;
        // CSS `view-timeline-inset` (LLP 1057.003 D5).
        const struct view_timeline_inset *view_timeline_inset;
        // SVG paint (LLP 1055 D2).
        const struct paint *paint;
        // SVG `stroke-dasharray` (LLP 1055 D2).
        const struct dash_array *dash_array;
        // CSS `transform` on an SVG element (LLP 1055.000 D5).
        const struct transform_list *transform;
        // CSS `transform-origin` (LLP 1055.000 D5).
        const struct transform_origin *transform_origin;
        // SVG `paint-order` (LLP 1055.000 D7).
        struct paint_order paint_order;
        // SVG `marker-start`, `marker-mid`, `marker-end` (LLP 1055.000 D9).
        const struct marker_ref *marker;
        // CSS `filter` on SVG elements (LLP 1055.000 D14).
        const struct filter_list *filter;
        // CSS `background-image`: `none` or one gradient (LLP 1066).
        const struct background_image *background_image;
        // CSS `box-shadow`: `none` or a list (LLP 1077 D4).
        const struct box_shadows *box_shadow;
        // CSS `backdrop-filter`, in authored order (LLP 1053.000 D1).
        const struct backdrop_filter *backdrop_filter;
        // CSS `text-shadow` (LLP 1077 D3).
        const struct text_shadow *text_shadow;
        // CSS `font-variation-settings` (LLP 1019 D9).
        const struct font_variations *font_variations;
        // CSS `font-feature-settings` (CSS Fonts 4 §6.12).
        const struct font_features *font_features;
        // CSS `mask-image`: `none` or one gradient (LLP 1077 D2).
        const struct background_image *mask_image;
        // CSS `corner-shape` (LLP 1077 D1).
        const struct corner_shape *corner_shape;
        // CSS `rotate`'s axis (LLP 1077 D8).
        struct rotate_axis rotate_axis;
        // A symbol's palette (LLP 1077 D10).
        const struct symbol_palette *symbol_palette;
        // A dimension.
        struct dimension dimension;
        // A number (`f32`, `u8`, `u16`, `u32`, `i32` rows).
        double number;
        // A colour a row holds: fixed, or a `light-dark()` pair a host resolves (LLP 1034
        // D1).
        struct color_value color_value;
        // Two numbers.
        struct vec2 vec2;
        // An enum value, by its declared (CSS) name.
        struct slice enum_;
        // Grid tracks.
        const struct grid_tracks *tracks;
        // A grid placement.
        const struct grid_placement *placement;
        // The `transition` row.
        const struct transitions *transitions;
        // The `animation` row (LLP 1055 D5).
        const struct animations *animations;
    };
};

enum backdrop_op_kind : uint8_t {
    BACKDROP_OP_BLUR,
    BACKDROP_OP_SATURATE,
};
// One admitted CSS backdrop operation, in encoded sRGB.
struct backdrop_op {
    enum backdrop_op_kind kind;
    union {
        // Gaussian standard deviation in pixels.
        float blur;
        // Saturation multiplier; one is unchanged, zero is grayscale.
        float saturate;
    };
};

// CSS query container lengths. Pane content uses horizontal writing.
enum container_unit : uint8_t {
    // Width.
    CONTAINER_UNIT_CQW,
    // Height.
    CONTAINER_UNIT_CQH,
    // Inline size.
    CONTAINER_UNIT_CQI,
    // Block size.
    CONTAINER_UNIT_CQB,
    // Smaller axis.
    CONTAINER_UNIT_CQMIN,
    // Larger axis.
    CONTAINER_UNIT_CQMAX,
};

enum calc_unit_kind : uint8_t {
    CALC_UNIT_NUMBER,
    CALC_UNIT_PERCENT,
    CALC_UNIT_PX,
    CALC_UNIT_VIEWPORT,
    CALC_UNIT_CONTAINER,
    CALC_UNIT_REM,
    CALC_UNIT_LH,
};
// A numeric value's unit: a number, a percentage, a length in px (the canonical unit every
// absolute length converts to when parsed), in a viewport unit, which resolves only with the
// viewport, or in `rem`, which resolves with the root font size (`Env::root_font_size`).
struct calc_unit {
    enum calc_unit_kind kind;
    union {
        // A viewport unit.
        enum viewport_unit viewport;
        // A length relative to the nearest fixed pane on each axis.
        enum container_unit container;
    };
};

// A title-bar area variable (Window Controls Overlay §4.1,
// <https://wicg.github.io/window-controls-overlay/>): one side of the rectangle of the title bar
// an app may draw in, beside the window's controls, which `env(titlebar-area-<var>)` names.
enum title_bar_var : uint8_t {
    // `titlebar-area-x`: the left edge, from the viewport's left.
    TITLE_BAR_VAR_X = 0,
    // `titlebar-area-y`: the top edge, from the viewport's top.
    TITLE_BAR_VAR_Y = 1,
    // `titlebar-area-width`.
    TITLE_BAR_VAR_WIDTH = 2,
    // `titlebar-area-height`.
    TITLE_BAR_VAR_HEIGHT = 3,
};

enum inline_inset_kind : uint8_t {
    INLINE_INSET_SAFE_AREA,
    INLINE_INSET_REGION,
    INLINE_INSET_WINDOW,
};
// Source of an inline inset before the reading box supplies its direction.
struct inline_inset {
    enum inline_inset_kind kind;
    union {
        // A layout region at this box.
        enum region region;
        // Window content or display safe area.
        struct {
            // True for the display.
            bool screen;
        } window;
    };
};

enum env_term_kind : uint8_t {
    ENV_TERM_INSET,
    ENV_TERM_SEGMENT,
    ENV_TERM_REGION,
    ENV_TERM_TITLE_BAR,
    ENV_TERM_TITLE_BAR_OR,
    ENV_TERM_LOCAL,
    ENV_TERM_LOCAL_REGION,
    ENV_TERM_WINDOW_INSET,
    ENV_TERM_KEYBOARD_BOTTOM,
    ENV_TERM_BAR,
    ENV_TERM_INLINE,
    ENV_TERM_INPUT,
};
// An `env()` variable a length reads: a safe-area inset, a viewport segment's variable at its
// indices (CSS Environment Variables 1), a layout region's inset, or a side of the title-bar
// area.
struct env_term {
    enum env_term_kind kind;
    union {
        // `env(safe-area-inset-<edge>)`.
        enum env_edge inset;
        // `env(viewport-segment-<var> <x> <y>)`.
        struct {
            enum segment_var first;
            uint8_t second;
            uint8_t third;
        } segment;
        // `env(-exact-<region>-inset-<edge>)` (LLP 1123 D10).
        struct {
            enum region region;
            enum env_edge edge;
        } region;
        // `env(titlebar-area-<var>)` (Window Controls Overlay). No compact `Dimension`
        // holds it: a length that reads it is always a tree.
        enum title_bar_var title_bar;
        // An owner's `env(titlebar-area-<var>, <fallback>)`: the fallback as the f32 bits
        // of a percentage of its basis and of px, one of them zero.
        struct {
            enum title_bar_var variable;
            uint32_t first;
            uint32_t second;
        } title_bar_or;
        // `var(--exact-safe-area-inset-<edge>)` (LLP 1123 D5, D9): the local inset of the
        // content owner a node is in, which a host sets per owner, so it resolves per
        // node (`Env::local_inset`). A substitution, as `env()` is; always a tree.
        enum env_edge local;
        // The part of a controller layout region that reaches the reading box.
        struct {
            enum region region;
            enum env_edge edge;
        } local_region;
        // Document measurement (screen or window content), edge and fallback in f32 bits.
        struct {
            bool maximum;
            enum env_edge edge;
            struct u32_option floor;
        } window_inset;
        // Adjacent controller navigation. True selects inline end.
        bool bar;
        // Source, inline end and optional fallback in f32 bits. The box resolves
        // direction.
        struct {
            struct inline_inset first;
            bool second;
            struct u32_option third;
        } inline_;
        // The number supplied by a binding in a generated calculation, in its unit.
        struct calc_unit input;
    };
};

struct calc_node_list {
    struct calc_node *at;
    uint32_t count, room;
};

enum calc_node_kind : uint8_t {
    CALC_NODE_VALUE,
    CALC_NODE_ENV,
    CALC_NODE_SUM,
    CALC_NODE_PRODUCT,
    CALC_NODE_NEGATE,
    CALC_NODE_INVERT,
    CALC_NODE_MIN,
    CALC_NODE_MAX,
    CALC_NODE_CLAMP,
};
// A calculation tree as §10.10 builds one and §10.10.1 leaves it: numeric values and `env()` at
// the leaves, the calc-operator nodes and the comparisons above them. A simplified tree's sums
// and products hold their children in §10.13's order, so equal values are equal trees.
struct calc_node {
    enum calc_node_kind kind;
    union {
        // A number, a percentage or a length in one unit.
        struct {
            double value;
            struct calc_unit unit;
        } value;
        // `env()` without a fallback: a substitution of a length, which a tree may hold
        // as a leaf (one with a fallback is held as text, `Entry`).
        struct env_term env;
        // Its children added.
        struct calc_node_list sum;
        // Its children multiplied.
        struct calc_node_list product;
        // Its child negated: what follows a `-`.
        struct calc_node *negate;
        // Its child's reciprocal: what follows a `/`.
        struct calc_node *invert;
        // `min()`.
        struct calc_node_list min;
        // `max()`.
        struct calc_node_list max;
        // `clamp(MIN, VAL, MAX)`; `None` is `none`.
        struct calc_node_option_x3 *clamp;
    };
};

enum style_style_calc_entry_kind : uint8_t {
    STYLE_STYLE_CALC_ENTRY_TREE,
    STYLE_STYLE_CALC_ENTRY_TEXT,
};
// What a handle names: a simplified tree, or a text whose `env()` has a fallback, which CSS
// Environment Variables 1 §3 substitutes before the row's grammar reads it, so it is held as
// written, with its row.
struct style_style_calc_entry {
    enum style_style_calc_entry_kind kind;
    union {
        struct calc_node tree;
        struct {
            struct slice text;
            enum generated_style_id row;
        } text;
    };
};

enum parse_refused_kind : uint8_t {
    PARSE_REFUSED_ENV,
    PARSE_REFUSED_COMPARISON,
};
// Why a length text is refused: an `env()` variable named wrongly, or a math function outside the
// grammar.
struct parse_refused {
    enum parse_refused_kind kind;
    union {
        enum env_refusal env;
        struct slice comparison;
    };
};

enum fail_kind : uint8_t {
    FAIL_ENV,
    FAIL_WHY,
};
// Why parsing stopped.
struct fail {
    enum fail_kind kind;
    union {
        enum env_refusal env;
        struct slice why;
    };
};

// A calculation's type (§10.9), as far as lengths need one: a number, or a length (a percentage
// of one included).
enum parse_ty : uint8_t {
    PARSE_TY_NUMBER,
    PARSE_TY_LENGTH,
};

enum parse_mode : uint8_t {
    PARSE_MODE_LENGTH,
    PARSE_MODE_GRID,
    PARSE_MODE_FONT,
    PARSE_MODE_OWNER,
    PARSE_MODE_WITHOUT_KEYBOARD,
};

// What a parse counts as it goes: the values written, against §10.8's limits when `limited`.
struct calc {
    size_t values;
    bool limited;
    enum parse_mode mode;
    struct size_option pixel;
    bool owner_read;
    // The comparisons open around the token being read: a wrong `env()` inside one says why
    // as the comparison's refusal.
    size_t comparisons;
};

struct substitute_sink {
    struct slice out;
    struct size_size_pair_option prev;
    struct slice scratch;
};

// One viewport segment, in the layout viewport's points.
struct rect {
    // The left edge.
    float x;
    // The top edge.
    float y;
    // The width.
    float width;
    // The height.
    float height;
};

struct rect_list {
    struct rect *at;
    uint32_t count, room;
};

struct rect_option {
    bool some;
    struct rect value;
};

// The page's environment: what CSS's `env()` lengths resolve to, in points, set by the host with
// the viewport. The four safe-area insets (a phone's status bar and home indicator under
// `viewport-fit=cover`; zero everywhere else, as a browser reports them for a page without it),
// and the viewport segments a fold makes (LLP 1078 D3): `cols × rows` rects, row-major, in the
// layout viewport's coordinates — none on a viewport with one segment, where CSS-ENV-1 defines no
// segment variable.
struct env_env {
    // `safe-area-inset-top`.
    float top;
    // `safe-area-inset-right`.
    float right;
    // `safe-area-inset-bottom`.
    float bottom;
    // `safe-area-inset-left`.
    float left;
    // `horizontal-viewport-segments`: columns of segments, from 1.
    uint8_t cols;
    // `vertical-viewport-segments`: rows of segments, from 1.
    uint8_t rows;
    // The segments, row-major, `cols × rows` of them — empty for one segment.
    struct rect_list segments;
    // Layout viewport width in points.
    float viewport_width;
    // Layout viewport height in points.
    float viewport_height;
    // A terminal's border rule (LLP 1101 §4, LLP 1101.001 P13): a drawn side occupies one
    // cell. Set by the terminal host on its own kernel; no other host sees it.
    bool cell_borders;
    // Device pixels per point when borders occupy whole device pixels.
    struct f32_option border_scale;
    // A terminal's space rule (LLP 1101 §4, LLP 1121 stage 11 (c)): a padding, margin or gap
    // in points resolves to whole cells on its axis, rows down and columns across, to the
    // nearest with a tie toward zero. Set by the terminal host on its own kernel; no other
    // host sees it.
    bool cell_spaces;
    // Platform control fonts (LLP 1104 D4). None preserves page inheritance.
    struct control_text_styles_option control_text_styles;
    // Optional per-size button fonts. Separate from `ControlTextStyles` so existing hosts'
    // control-font struct literals remain source compatible.
    struct button_fonts_option button_fonts;
    // The window's own size, whatever is presented in it, on a host that lays the page out in
    // a smaller viewport while a sheet is up (iOS, LLP 1075.003 §9.11): every viewport unit
    // resolves against it everywhere, root and every sheet, as CSS's resolve against the
    // viewport and never a dialog, so no length follows a sheet's size. `None`: the layout
    // viewport.
    struct f32_f32_pair_option screen;
    // The layout regions' insets (LLP 1123 D10), indexed by `Region`, each top right bottom
    // left, from the layout viewport. `None` on a host that reports none: every region is
    // then the safe area.
    struct f32_x4_x5_option regions;
    // The title-bar area beside the window's controls, in the layout viewport's points
    // (Window Controls Overlay): `None` where the window has no such area to give, where
    // every `titlebar-area-*` is undefined and a fallback applies, as in a browser tab; all
    // zero while the area is hidden (a window in full screen, or one whose toolbar fills the
    // title bar).
    struct rect_option titlebar_area;
    // The root font size a `rem` in a calculation multiplies: the kernel's own
    // (`crate::Kernel::set_root_font_size`), which the next commit writes here;
    // `crate::Kernel::set_env` keeps it.
    float root_font_size;
    // The session root's `--exact-safe-area-inset-*` (LLP 1123 D9), top right bottom left:
    // the insets of the area the document covers, set apart from `env()` by a host whose
    // document covers its view while `env()` is 0 (iOS under `viewport-fit=auto` with a
    // native primary container, D1); `crate::Kernel::set_root_local_insets`. `None`: the
    // safe-area insets. `crate::Kernel::set_env` keeps it.
    struct f32_x4_option root_local;
    // What `var(--exact-safe-area-inset-<edge>)` reads at one node, top right bottom left:
    // set only in an environment made for that node (`NodeArena::env_of`,
    // `crate::Kernel::env_of`), since the value differs from box to box (an owner's, an
    // author's override). The document's environment has none, and a local inset resolved
    // against it is a caller's mistake (`Env::local_inset`).
    struct f32_x4_option local;
};

struct dimension_option;
// The variable an `env(...)` term names, with its points added (zero). The segment half of the
// grammar, linked by use (LLP 1047 D2): the `viewport-segment-*` term, a segment length's
// resolution, its CSS text and its wire decode. Until a host links it (`link`), a text naming a
// segment is refused as unlinked, a kind 8–13 on the wire is unknown, and a segment length
// resolves to `auto`; the linker drops what only these reach. The compiler and the native hosts
// link at start; a web artifact links it when its plan names a segment (`Capability::Segments`).
struct hooks {
    bool (*term)(struct slice, struct slice_list, struct dimension *out, enum env_refusal *error);
    struct f64_option (*resolve)(enum segment_var, uint8_t, uint8_t, const struct env_env *);
    void (*css)(enum segment_var, uint8_t, uint8_t, float, struct builder *);
    struct dimension_option (*decode)(uint8_t, float, uint8_t, uint8_t);
};

struct grid_tracks_option;
struct grid_placement_option;
struct codec_reader;
struct codec_writer;
// The grid grammars, once linked (`link`). Only a wasm artifact reads this table; native hosts
// and the compiler call the parsers directly.
struct grid_parsers {
    struct grid_tracks_option (*tracks)(struct slice, bool);
    struct grid_placement_option (*placement)(struct slice);
    bool (*tracks_finite)(const struct grid_tracks *);
    bool (*tracks_valid)(const struct grid_tracks *);
    bool (*placement_valid)(const struct grid_placement *);
    struct slice (*placement_css)(const struct grid_placement *);
    bool (*set_dynamic)(struct style_props *, enum generated_style_id, const struct style_value *, struct style_value_error *error);
    bool (*decode)(struct style_props *, struct style_mask, struct codec_reader *, struct error_decode_error *error);
    void (*encode)(const struct style_props *, struct style_mask, struct codec_writer *);
};

enum grid_track_min_kind : uint8_t {
    GRID_TRACK_MIN_POINTS,
    GRID_TRACK_MIN_PERCENT,
    GRID_TRACK_MIN_CALC,
    GRID_TRACK_MIN_AUTO,
    GRID_TRACK_MIN_MIN_CONTENT,
    GRID_TRACK_MIN_MAX_CONTENT,
};
// A minimum breadth in `minmax()` (CSS does not admit a flexible minimum).
struct grid_track_min {
    enum grid_track_min_kind kind;
    union {
        // Layout points.
        float points;
        // Percent of the grid container, authored as 0–100.
        float percent;
        // A length-percentage calculation, clamped at zero during layout.
        struct calc_comparison calc;
    };
};

enum grid_track_max_kind : uint8_t {
    GRID_TRACK_MAX_FR,
    GRID_TRACK_MAX_POINTS,
    GRID_TRACK_MAX_PERCENT,
    GRID_TRACK_MAX_CALC,
    GRID_TRACK_MAX_AUTO,
    GRID_TRACK_MAX_MIN_CONTENT,
    GRID_TRACK_MAX_MAX_CONTENT,
};
// A maximum breadth in `minmax()`.
struct grid_track_max {
    enum grid_track_max_kind kind;
    union {
        // A flexible fraction of the free space.
        float fr;
        // Layout points.
        float points;
        // Percent of the grid container, authored as 0–100.
        float percent;
        // A length-percentage calculation, clamped at zero during layout.
        struct calc_comparison calc;
    };
};

enum grid_fit_content_kind : uint8_t {
    GRID_FIT_CONTENT_POINTS,
    GRID_FIT_CONTENT_PERCENT,
};
// The limit of `fit-content()`.
struct grid_fit_content {
    enum grid_fit_content_kind kind;
    union {
        // Layout points.
        float points;
        // Percent of the grid container, authored as 0–100.
        float percent;
    };
};

enum grid_track_kind : uint8_t {
    GRID_TRACK_FR,
    GRID_TRACK_POINTS,
    GRID_TRACK_PERCENT,
    GRID_TRACK_CALC,
    GRID_TRACK_AUTO,
    GRID_TRACK_MIN_CONTENT,
    GRID_TRACK_MAX_CONTENT,
    GRID_TRACK_FIT_CONTENT,
    GRID_TRACK_MIN_MAX,
};
// One non-repeated CSS grid track.
struct grid_track {
    enum grid_track_kind kind;
    union {
        // A flexible fraction of the free space.
        float fr;
        // Layout points.
        float points;
        // Percent of the grid container, authored as 0–100.
        float percent;
        // A length-percentage calculation, clamped at zero during layout.
        struct calc_comparison calc;
        // `fit-content(<length-percentage>)`.
        struct grid_fit_content fit_content;
        // Separate minimum and maximum track breadths.
        struct {
            struct grid_track_min minimum;
            struct grid_track_max maximum;
        } min_max;
    };
};

enum grid_repeat_count_kind : uint8_t {
    GRID_REPEAT_COUNT_COUNT,
    GRID_REPEAT_COUNT_AUTO_FILL,
    GRID_REPEAT_COUNT_AUTO_FIT,
};
// A `repeat()` count.
struct grid_repeat_count {
    enum grid_repeat_count_kind kind;
    union {
        // A fixed positive repetition count.
        uint16_t count;
    };
};

struct grid_track_list {
    struct grid_track *at;
    uint32_t count, room;
};

// A preserved `repeat()` component. Automatic repetition cannot be expanded before Taffy knows
// the grid container's available size.
struct grid_repeat {
    // Fixed, auto-fill or auto-fit repetition.
    struct grid_repeat_count count;
    // The non-repeated track list in the function.
    struct grid_track_list tracks;
    // Names on each line in the repeated fragment.
    struct slice_list_list line_names;
};

enum grid_track_component_kind : uint8_t {
    GRID_TRACK_COMPONENT_SINGLE,
    GRID_TRACK_COMPONENT_REPEAT,
};
// One component of a grid template.
struct grid_track_component {
    enum grid_track_component_kind kind;
    union {
        // One track.
        struct grid_track single;
        // A fixed or automatic repetition.
        struct grid_repeat repeat;
    };
};

struct placement_part {
    bool span;
    struct i32_option number;
    struct slice_option ident;
};

struct parsed_tracks {
    struct grid_track_component_list tracks;
    struct slice_list_list line_names;
};

struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map {
    struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_entry *at;
    uint32_t count, room;
};

struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map {
    struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map_entry *at;
    uint32_t count, room;
};

// A growable little-endian byte buffer.
struct codec_writer {
    struct u8_list buf;
};

struct intern_table_u8_list_style_style_calc_entry {
    struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map keys;
    struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map ids;
    size_t next;
    size_t peak;
    struct codec_writer scratch;
};

struct style_intern_value_u8_list_style_style_calc_entry {
    size_t id;
    struct u8_list key;
    struct style_style_calc_entry value;
    struct intern_table_u8_list_style_style_calc_entry *table;
};

// A compiler sheet value, including the fixed part of a section label's padding.
struct sheet_metric {
    // The platform metric.
    const struct metric *row;
    // The distance between the section and the card, in points.
    double inset;
};

enum profiled_source_kind : uint8_t {
    PROFILED_SOURCE_NAMED,
    PROFILED_SOURCE_ICC,
};
// Where the platform finds a profile's space.
struct profiled_source {
    enum profiled_source_kind kind;
    union {
        // Apple's `CGColorSpace` name.
        struct slice named;
        // An app's ICC file and its rendering intent.
        struct {
            // The file, as an asset path.
            struct slice src;
            // CSS Color 5's rendering intent.
            struct slice intent;
        } icc;
    };
};

// One interned colour in a profile's space.
struct profiled_value {
    // The space.
    struct profiled_source source;
    // The components as written, in the profile's own order and range.
    struct f32_list components;
    // Alpha, 0–1.
    float alpha;
    // CSS's serialisation.
    struct slice text;
};

// A parse scope's declarations, restored on return or unwinding. The guard stays on its creating
// thread; interned values retain their resolved source.
struct declaration_scope {
    struct slice_slice_slice_triple_list previous;
};

enum relative_unit_kind : uint8_t {
    RELATIVE_UNIT_REM,
    RELATIVE_UNIT_VIEWPORT,
    RELATIVE_UNIT_EM,
    RELATIVE_UNIT_TEXT_STYLE,
    RELATIVE_UNIT_HAIRLINE,
    RELATIVE_UNIT_SYSTEM,
    RELATIVE_UNIT_CONCENTRIC,
    RELATIVE_UNIT_LINE_GAP,
    RELATIVE_UNIT_RAMP,
    RELATIVE_UNIT_TEXT_STYLE_AT_MOST,
    RELATIVE_UNIT_FONT_MATH,
};
// The basis a relative length multiplies.
struct relative_unit {
    enum relative_unit_kind kind;
    union {
        // One percent of a viewport dimension (CSS Values 4 §6.1.2).
        enum viewport_unit viewport;
        // A platform text style's size at the root font size, by its id in
        // `crate::TEXT_STYLES`; only a `font-size` is one.
        uint8_t text_style;
        // A length ramp's length at the root font size, by its index in
        // `crate::LENGTH_RAMPS` (LLP 1137): a platform metric that grows with the text
        // size as a text style does.
        uint8_t ramp;
        // `min(<text style>, <length>)` on a `font-size`: the style's size at the root
        // font size, at most the row's number of pixels, as UIKit's
        // `UIFontMetrics.scaledFont(for:maximumPointSize:)` caps one (a calendar's day
        // numbers stop growing at AX1, where seven columns of two digits still fit). The
        // one unit whose number is no factor (`Unit::px`).
        uint8_t text_style_at_most;
        // Font sizes may use percentages of the parent. Calculated line heights accept
        // only lengths.
        struct calc_comparison font_math;
    };
};

// The role table's two fallback columns (LLP 1115.000 D3.2): what a role is where no host
// reported the platform's own colour for it.
enum roles_column : uint8_t {
    // Apple's measured pairs: what an Apple host shows before it reports its own, and what
    // every host shows until it says otherwise.
    ROLES_COLUMN_APPLE,
    // The neutral pairs, no platform's palette: a host's that paints its own controls (D17),
    // and the web's for a role its page does not report (the page draws Apple's and reports
    // them, D4).
    ROLES_COLUMN_NEUTRAL,
};

// One `-exact-platform-color()`: a native name per platform, and the fallback.
struct platform_color {
    // `UIColor`'s class property, or `named:<Asset>`.
    struct slice_option ios;
    // `NSColor`'s class property, or `named:<Asset>`.
    struct slice_option macos;
    // A CSS colour for the web.
    struct slice_option web;
    // What every other host shows: a colour or a `light-dark()` pair.
    struct color_value fallback;
    // The function as written, canonical: what the wire carries.
    struct slice text;
};

// What `authored_accent` restores; the thread's, so it stays on it.
struct accent_scope {
    struct color_value_option previous;
};

struct u8_color_value_pair_list {
    struct u8_color_value_pair *at;
    uint32_t count, room;
};

// One holder of ids that change (a kernel), registered while it lives, holding nothing until it
// publishes.
struct holder {
    uint64_t id;
    // The thread that made it, for a kernel's holder (not a keep's).
    struct u64_option thread;
};

struct holder_option {
    bool some;
    struct holder value;
};

// The ids in something that keeps them unchanged for as long as it lives (a queued patch, a role
// override table, a decoded snapshot): marked once, when made. A clone keeps the same; it is no
// part of the value beside it, so any two compare equal.
struct keep {
    struct holder_option _held;
};

// A session's role overrides (LLP 1095 D4): the roles its design replaces, and with what (an
// existing form), with the wide colours they hold kept from the table's sweep while the session
// holds them. Each session has its own (LLP 1121 stage 5): a runner builds one from the plan it
// boots, and a live edit sets it in place (`Roles::set`), so every scope bound to the session
// reads the new one.
struct roles {
    struct u8_color_value_pair_list table;
    // Held for its life, never read.
    struct keep kept;
    uint64_t generation;
};

// One shadow of a `box-shadow` list.
struct box_shadow {
    // The colour, scheme-aware as any colour row.
    struct color_value color;
    // `<offset-x> <offset-y>`, points.
    struct vec2 offset;
    // The blur radius, points (a Gaussian of standard deviation half of it).
    float blur;
    // How far the shape grows (or, negative, shrinks) before it blurs.
    float spread;
    // Inside the padding box rather than outside the border box.
    bool inset;
};

// A token's kind (LLP 1121 D3), as the plan's `theme.kind` numbers it.
enum theme_kind : uint8_t {
    // A colour: read wherever a colour is parsed.
    THEME_KIND_COLOR,
    // A length: px text, one `rem` or `em`, or a named length.
    THEME_KIND_LENGTH,
    // A number.
    THEME_KIND_NUMBER,
    // A `box-shadow` row's value.
    THEME_KIND_BOX_SHADOW,
    // A `text-shadow` row's value.
    THEME_KIND_TEXT_SHADOW,
    // CSS `font` syntax: each `font` longhand reads its part (`typeface::part`).
    THEME_KIND_TYPE,
    // A font stack, `font-family`'s.
    THEME_KIND_FAMILY,
};

// One entry of a `Table`.
struct style_style_theme_entry {
    // Its name, or a role's spelling for an override.
    struct slice name;
    // The text it stands for, in its kind.
    struct slice value;
    // A role's spelling, matched without case.
    bool role;
    // Which rows read it (LLP 1121 D3).
    enum theme_kind kind;
    // It varies by an app axis (D5): no inherited row reads it, since only a colour is chosen
    // again at a mode boundary (D7).
    bool varies;
};

struct style_style_theme_entry_list {
    struct style_style_theme_entry *at;
    uint32_t count, room;
};

struct style_style_theme_entry_list_option {
    bool some;
    struct style_style_theme_entry_list value;
};

// A parse scope's theme, restored on return or unwinding. The scope is the thread's: every style
// of a plan is parsed on the thread that bound it (a parse moved to a worker takes its table with
// it).
struct theme_scope {
    struct style_style_theme_entry_list_option previous;
};

// A type entry's parts, as their rows read them.
struct type_parts {
    // `italic`.
    struct slice_option style;
    // The weight's text, a number.
    struct slice_option weight;
    // The size's text: px, `rem`, `em` or a text style.
    struct slice size;
    // The line height's text.
    struct slice_option leading;
    // The family: a stack's text, or `#<id>` in a bound table.
    struct slice_option family;
};

// One colour, or a `light-dark()` pair with at least one wide half.
struct wide_value {
    // The colour, or the light half.
    struct wide light;
    // The dark half of a `light-dark()` pair.
    struct wide_option dark;
    // CSS's serialisation.
    struct slice text;
    // Whether each authored half uses modern syntax (CSS interpolation).
    struct bool_x2 modern;
};

struct u16_wide_value_shared_pair_list {
    struct u16_wide_value_shared_pair *at;
    uint32_t count, room;
};

// The wide colours some ids named when captured, by value: what a host keeps beside paint it
// retains with ids in it (a gradient, whose ramp needs each stop's exact colour), so it holds no
// slot (LLP 1121 stage 4). After a sweep the ids mean nothing to the table; the paint reads its
// own stops through `get` and nothing else.
struct values {
    struct u16_wide_value_shared_pair_list value;
};

enum parsed_half_kind : uint8_t {
    PARSED_HALF_WIDE,
    PARSED_HALF_LEGACY,
};
struct parsed_half {
    enum parsed_half_kind kind;
    union {
        struct wide wide;
        struct {
            struct rgba8 rgba;
            struct wide wide;
            bool unrounded;
        } legacy;
    };
};

// Hash key sharing the slot's `Arc<WideValue>` so `by_text` keeps no second copy of `text`.
struct text_key {
    struct wide_value *value;
};

struct reclaim_slot {
    struct wide_value *value;
    uint8_t generation;
    // The intern count when it was last interned.
    uint64_t minted;
};

struct reclaim_slot_list {
    struct reclaim_slot *at;
    uint32_t count, room;
};

struct text_key_u16_map {
    struct text_key_u16_map_entry *at;
    uint32_t count, room;
};

struct u64_wide_mark_box_map {
    struct u64_wide_mark_box_map_entry *at;
    uint32_t count, room;
};

struct reclaim_table {
    struct reclaim_slot_list slots;
    struct u16_list free;
    struct text_key_u16_map by_text;
    struct u64_wide_mark_box_map holders;
    uint64_t next_holder;
    // Interns so far (and refusals, so a full table's recent slots age).
    uint64_t interns;
    // Threads that made a live holder, and how many: their batches are tracked.
    struct u64_size_map holder_threads;
    // Each such thread's open batch: the intern count when it began.
    struct u64_u64_map batches;
    // Open `Batch`es, by token: the intern count when each began.
    struct u64_u64_map opened;
    uint64_t next_batch;
    // A mark changed, or interns passed, since the last sweep: it may now free something.
    bool stirred;
    // Colours refused because every slot was held.
    uint64_t refusals;
    // The table has refused since it last admitted a new colour: the journal has been told.
    bool told;
};

struct registry {
    struct reclaim_table slots;
    size_t live;
};

// The slots one holder holds: a bit per slot.
struct wide_mark {
    struct u64_x64 value;
};

enum filter_fn_kind : uint8_t {
    FILTER_FN_URL,
    FILTER_FN_BLUR,
    FILTER_FN_BRIGHTNESS,
    FILTER_FN_CONTRAST,
    FILTER_FN_DROP_SHADOW,
    FILTER_FN_GRAYSCALE,
    FILTER_FN_HUE_ROTATE,
    FILTER_FN_INVERT,
    FILTER_FN_OPACITY,
    FILTER_FN_SATURATE,
    FILTER_FN_SEPIA,
};
// One entry of CSS `filter` on an SVG element (Filter Effects 1 §7, §12): a reference to a
// `filter`, or a filter function.
struct filter_fn {
    enum filter_fn_kind kind;
    union {
        // `url(#id)`.
        struct slice url;
        // `blur(<length>)`, px.
        float blur;
        // `brightness()`, as a number.
        float brightness;
        // `contrast()`.
        float contrast;
        // `drop-shadow([ <color>? && <length>{2,3} ])`: dx, dy, blur (px), colour (`None`
        // for an omitted colour or `currentcolor`), which may be a reference (LLP 1095
        // D1).
        struct {
            float x;
            float y;
            float blur;
            struct color_value_option color;
        } drop_shadow;
        // `grayscale()`.
        float grayscale;
        // `hue-rotate(<angle>)`, degrees.
        float hue_rotate;
        // `invert()`.
        float invert;
        // `opacity()`.
        float opacity;
        // `saturate()`.
        float saturate;
        // `sepia()`.
        float sepia;
    };
};

// The grammar of an SVG length attribute that has no CSS geometry row.
struct attribute_length {
    // Text positioning attributes admit a list of lengths.
    bool list;
    // Marker reference points also admit these SVG keywords.
    struct slice_list keywords;
};

enum length_length_kind : uint8_t {
    LENGTH_LENGTH_UNITS,
    LENGTH_LENGTH_PERCENT,
};
// A length as authored: a number of user units, or a percentage.
struct length_length {
    enum length_length_kind kind;
    union {
        // User units (`px` and the absolute units already converted).
        float units;
        // A percentage, 0–100, of the axis the property measures.
        float percent;
    };
};

// The nearest SVG viewport's size in user units (SVG 2 §8.9): its view box's size when it has
// one, else its own width and height.
struct length_viewport {
    // The window environment for CSS lengths, independent of the SVG view box.
    const struct env_env *env;
    // Width in user units.
    float width;
    // Height in user units.
    float height;
};

struct drag_timeline_option;
struct animation_timeline_option;
struct animation_range_option;
struct timeline_scope_option;
struct timeline_name_option;
struct view_timeline_inset_option;
struct timeline_grammar {
    struct drag_timeline_option (*drag)(struct slice);
    struct animation_timeline_option (*timeline)(struct slice);
    struct animation_range_option (*range)(struct slice);
    struct timeline_scope_option (*scope)(struct slice);
    struct timeline_name_option (*name)(struct slice);
    struct view_timeline_inset_option (*inset)(struct slice);
};

// The scroller `scroll()` names.
enum scroller : uint8_t {
    // The nearest ancestor scroll container (the page's, when none).
    SCROLLER_NEAREST,
    // The page's.
    SCROLLER_ROOT,
    // The consumer itself.
    SCROLLER_ITSELF,
};

enum anonymous_kind : uint8_t {
    ANONYMOUS_SCROLL,
    ANONYMOUS_VIEW,
};
// An anonymous timeline: `scroll()` or `view()` in `animation-timeline`.
struct anonymous {
    enum anonymous_kind kind;
    union {
        // `scroll(<scroller> || <axis>)`: a scroll progress timeline of the scroller
        // named relative to the consumer.
        struct {
            // Which scroller.
            enum scroller scroller;
            // The axis it reads.
            enum timeline_axis axis;
        } scroll;
        // `view(<axis> || <inset>)`: a view progress timeline whose subject is the
        // consumer.
        struct {
            // The axis it reads.
            enum timeline_axis axis;
            // Its insets.
            struct view_timeline_inset inset;
        } view;
    };
};

// A cursor over a byte slice.
struct codec_reader {
    struct u8_list bytes;
    size_t pos;
};

struct f32_style_color_pair_list {
    struct f32_style_color_pair *at;
    uint32_t count, room;
};

struct f32_style_color_pair {
    float first;
    struct style_color second;
};

struct slice_corner_slice_triple {
    struct slice first;
    struct corner second;
    struct slice third;
};

struct slice_corner_slice_triple_x7 {
    struct slice_corner_slice_triple at[7];
};

struct corner_shape_option {
    bool some;
    struct corner_shape value;
};

struct rare_rows_option {
    bool some;
    struct rare_rows value;
};

struct calc_node_option {
    bool some;
    struct calc_node value;
};

struct calc_node_option_x3 {
    struct calc_node_option at[3];
};

struct shape_length_shape_length_pair {
    struct shape_length first;
    struct shape_length second;
};

struct cold_rows_option {
    bool some;
    struct cold_rows value;
};

struct ordinary_rows_option {
    bool some;
    struct ordinary_rows value;
};

struct gradient_kind_bool_pair {
    struct gradient_kind first;
    bool second;
};

struct background_image_option {
    bool some;
    struct background_image value;
};

struct parsed_tracks_option {
    bool some;
    struct parsed_tracks value;
};

struct grid_track_list_slice_list_list_pair {
    struct grid_track_list first;
    struct slice_list_list second;
};

struct grid_track_component_list_slice_list_list_pair {
    struct grid_track_component_list first;
    struct slice_list_list second;
};

struct grid_line_option {
    bool some;
    struct grid_line value;
};

struct grid_line_grid_line_option_pair {
    struct grid_line first;
    struct grid_line_option second;
};

struct grid_line_grid_line_option_pair_option {
    bool some;
    struct grid_line_grid_line_option_pair value;
};

struct generated_style_id_relative_unit_f32_triple {
    enum generated_style_id first;
    struct relative_unit second;
    float third;
};

struct grid_parsers_option {
    bool some;
    struct grid_parsers value;
};

struct grid_tracks_option {
    bool some;
    struct grid_tracks value;
};

struct grid_placement_option {
    bool some;
    struct grid_placement value;
};

struct dimension_option {
    bool some;
    struct dimension value;
};

struct calc_comparison_option {
    bool some;
    struct calc_comparison value;
};

struct env_term_slice_option_pair {
    struct env_term first;
    struct slice_option second;
};

struct f64_calc_unit_pair {
    double first;
    struct calc_unit second;
};

struct f64_calc_unit_pair_option {
    bool some;
    struct f64_calc_unit_pair value;
};

struct calc_node_ref_list {
    const struct calc_node **at;
    uint32_t count, room;
};

struct intern_table_u8_list_style_style_calc_entry_option {
    bool some;
    struct intern_table_u8_list_style_style_calc_entry value;
};

struct hooks_option {
    bool some;
    struct hooks value;
};

struct bool_env_edge_pair {
    bool first;
    enum env_edge second;
};

struct bool_env_edge_pair_option {
    bool some;
    struct bool_env_edge_pair value;
};

struct style_value_option {
    bool some;
    struct style_value value;
};

struct sheet_metric_option {
    bool some;
    struct sheet_metric value;
};

struct style_value_option_option {
    bool some;
    struct style_value_option value;
};

struct profiled_value_shared_list {
    struct profiled_value **at;
    uint32_t count, room;
};

struct relative_unit_option {
    bool some;
    struct relative_unit value;
};

struct relative_unit_f32_pair {
    struct relative_unit first;
    float second;
};

struct relative_unit_f32_pair_option {
    bool some;
    struct relative_unit_f32_pair value;
};

struct relative_unit_f32_pair_option_style_value_option_pair {
    struct relative_unit_f32_pair_option first;
    struct style_value_option second;
};

struct u8_color_value_pair {
    uint8_t first;
    struct color_value second;
};

struct roles_shared_list {
    struct roles **at;
    uint32_t count, room;
};

struct u8_u16_bool_triple_style_color_map {
    struct u8_u16_bool_triple_style_color_map_entry *at;
    uint32_t count, room;
};

struct style_color_option {
    bool some;
    struct style_color value;
};

struct platform_color_shared_list {
    struct platform_color **at;
    uint32_t count, room;
};

struct box_shadows_option;
struct closure_11 {
    struct box_shadows_option (*call)(struct slice);
};

struct text_shadow_option;
struct closure_12 {
    struct text_shadow_option (*call)(struct slice);
};

struct closure_11_closure_12_pair {
    struct closure_11 first;
    struct closure_12 second;
};

struct closure_11_closure_12_pair_option {
    bool some;
    struct closure_11_closure_12_pair value;
};

struct box_shadows_option {
    bool some;
    struct box_shadows value;
};

struct text_shadow_option {
    bool some;
    struct text_shadow value;
};

struct vec2_vec2_f32_triple {
    struct vec2 first;
    struct vec2 second;
    float third;
};

struct vec2_vec2_f32_triple_option {
    bool some;
    struct vec2_vec2_f32_triple value;
};

struct vec2_vec2_pair {
    struct vec2 first;
    struct vec2 second;
};

struct vec2_vec2_pair_option {
    bool some;
    struct vec2_vec2_pair value;
};

struct f32_style_value_error_result {
    bool ok;
    union {
        float value;
        struct style_value_error error;
    };
};

struct f32_style_value_error_result_option {
    bool some;
    struct f32_style_value_error_result value;
};

struct rotate_axis_option;
struct closure_14 {
    struct rotate_axis_option (*call)(struct slice);
};

struct closure_13_closure_14_pair {
    struct closure_13 first;
    struct closure_14 second;
};

struct closure_13_closure_14_pair_option {
    bool some;
    struct closure_13_closure_14_pair value;
};

struct rotate_axis_option {
    bool some;
    struct rotate_axis value;
};

struct f32_color_value_option_pair {
    float first;
    struct color_value_option second;
};

struct symbol_palette_option {
    bool some;
    struct symbol_palette value;
};

struct type_parts_option {
    bool some;
    struct type_parts value;
};

struct style_table_slice_result {
    bool ok;
    union {
        struct style_table value;
        struct slice error;
    };
};

struct style_table_slice_result_slice_list_pair {
    struct style_table_slice_result first;
    struct slice_list second;
};

struct unit_style_value_error_result {
    bool ok;
    union {
        struct style_value_error error;
    };
};

struct unit_style_value_error_result_slice_list_pair {
    struct unit_style_value_error_result first;
    struct slice_list second;
};

struct slice_slice_bool_theme_kind_bool_tuple_list {
    struct slice_slice_bool_theme_kind_bool_tuple *at;
    uint32_t count, room;
};

struct slice_slice_bool_theme_kind_bool_tuple {
    struct slice first;
    struct slice second;
    bool third;
    enum theme_kind fourth;
    bool fifth;
};

struct theme_kind_slice_pair {
    enum theme_kind first;
    struct slice second;
};

struct theme_kind_slice_pair_option {
    bool some;
    struct theme_kind_slice_pair value;
};

struct color_value_option_option {
    bool some;
    struct color_value_option value;
};

struct registry_option {
    bool some;
    struct registry value;
};

struct range_offset_option_option {
    bool some;
    struct range_offset_option value;
};

struct timeline_grammar_option {
    bool some;
    struct timeline_grammar value;
};

struct drag_timeline_option {
    bool some;
    struct drag_timeline value;
};

struct animation_timeline_option {
    bool some;
    struct animation_timeline value;
};

struct animation_range_option {
    bool some;
    struct animation_range value;
};

struct timeline_scope_option {
    bool some;
    struct timeline_scope value;
};

struct timeline_name_option {
    bool some;
    struct timeline_name value;
};

struct view_timeline_inset_option {
    bool some;
    struct view_timeline_inset value;
};

struct anonymous_option {
    bool some;
    struct anonymous value;
};

struct shape_radius_option {
    bool some;
    struct shape_radius value;
};

struct parsed_half_option {
    bool some;
    struct parsed_half value;
};

struct transform_origin_option {
    bool some;
    struct transform_origin value;
};

struct env_edge_x4 {
    enum env_edge at[4];
};

struct env_edge_option {
    bool some;
    enum env_edge value;
};

struct filter_list_option {
    bool some;
    struct filter_list value;
};

struct region_x5 {
    enum region at[5];
};

struct region_env_edge_pair {
    enum region first;
    enum env_edge second;
};

struct region_env_edge_pair_option {
    bool some;
    struct region_env_edge_pair value;
};

struct theme_kind_option {
    bool some;
    enum theme_kind value;
};

struct attribute_length_option {
    bool some;
    struct attribute_length value;
};

struct css_shape_option {
    bool some;
    struct css_shape value;
};

struct clip_path_option {
    bool some;
    struct clip_path value;
};

struct position_try_fallbacks_option {
    bool some;
    struct position_try_fallbacks value;
};

struct shape_outside_option {
    bool some;
    struct shape_outside value;
};

struct paint_order_option {
    bool some;
    struct paint_order value;
};

struct paint_option {
    bool some;
    struct paint value;
};

struct intrinsic_size_x3 {
    enum intrinsic_size at[3];
};

struct intrinsic_size_option {
    bool some;
    enum intrinsic_size value;
};

struct f32_style_color_pair_list_option {
    bool some;
    struct f32_style_color_pair_list value;
};

struct aspect_ratio_option {
    bool some;
    struct aspect_ratio value;
};

struct container_unit_x6 {
    enum container_unit at[6];
};

struct container_unit_option {
    bool some;
    enum container_unit value;
};

struct generated_prop_id_prop_value_pair {
    enum generated_prop_id first;
    struct prop_value second;
};

struct calc_node_parse_ty_pair {
    struct calc_node first;
    enum parse_ty second;
};

struct length_length_option {
    bool some;
    struct length_length value;
};

struct viewport_unit_x10 {
    enum viewport_unit at[10];
};

struct shape_length_option {
    bool some;
    struct shape_length value;
};

struct segment_var_x6 {
    enum segment_var at[6];
};

struct segment_var_option {
    bool some;
    enum segment_var value;
};

struct title_bar_var_x4 {
    enum title_bar_var at[4];
};

struct title_bar_var_option {
    bool some;
    enum title_bar_var value;
};

struct dash_array_option {
    bool some;
    struct dash_array value;
};

struct marker_ref_option {
    bool some;
    struct marker_ref value;
};

struct inline_inset_bool_pair {
    struct inline_inset first;
    bool second;
};

struct inline_inset_bool_pair_option {
    bool some;
    struct inline_inset_bool_pair value;
};

struct slice_range_name_pair {
    struct slice first;
    enum range_name second;
};

struct slice_range_name_pair_x6 {
    struct slice_range_name_pair at[6];
};

struct style_props_option {
    bool some;
    struct style_props value;
};

struct style_style_theme_entry_list_list {
    struct style_style_theme_entry_list *at;
    uint32_t count, room;
};

struct style_style_theme_entry_list_list_option {
    bool some;
    struct style_style_theme_entry_list_list value;
};

struct background_image_x2 {
    struct background_image at[2];
};

struct u16_wide_value_shared_pair {
    uint16_t first;
    struct wide_value *second;
};

struct slice_corner_slice_triple_list {
    struct slice_corner_slice_triple *at;
    uint32_t count, room;
};

struct env_edge_list {
    enum env_edge *at;
    uint32_t count, room;
};

struct region_list {
    enum region *at;
    uint32_t count, room;
};

struct intrinsic_size_list {
    enum intrinsic_size *at;
    uint32_t count, room;
};

struct container_unit_list {
    enum container_unit *at;
    uint32_t count, room;
};

struct viewport_unit_list {
    enum viewport_unit *at;
    uint32_t count, room;
};

struct segment_var_list {
    enum segment_var *at;
    uint32_t count, room;
};

struct title_bar_var_list {
    enum title_bar_var *at;
    uint32_t count, room;
};

struct slice_range_name_pair_list {
    struct slice_range_name_pair *at;
    uint32_t count, room;
};

struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_entry {
    struct u8_list key;
    struct style_intern_value_u8_list_style_style_calc_entry *value;
};

struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map_entry {
    size_t key;
    struct style_intern_value_u8_list_style_style_calc_entry *value;
};

struct u8_u16_bool_triple_style_color_map_entry {
    struct u8_u16_bool_triple key;
    struct style_color value;
};

struct slice_style_props_map_entry {
    struct slice key;
    struct style_props value;
};

struct text_key_u16_map_entry {
    struct text_key key;
    uint16_t value;
};

struct u64_wide_mark_box_map_entry {
    uint64_t key;
    struct wide_mark *value;
};

#include "support.h"

// ---- color/src/ramp.rs -------------------------------------------------------------------------

// The stops of one appearance mixed in `how`, sampled at positions 0–1. `map` takes each position
// with its extended linear sRGB and alpha.
struct f32_style_color_pair_list ramp_sampled_f32_style_color_pair(struct f32_wide_pair_list stops, struct interpolation how, struct f32_style_color_pair (*map)(void *context, float, struct f64_x3, double), void *context);
// ---- exact-kernel-style/out/schema.rs ---

struct rare_rows rare_rows_default(void);
extern thread_local struct rare_rows_option INITIAL_RARE;
// Whether no rare row was ever written here.
bool rare_is_initial(const struct rare *self);
const struct rare_rows *rare_deref(const struct rare *self);
struct rare_rows *rare_deref_mut(struct rare *self);
bool rare_equal(const struct rare *self, const struct rare *other);
struct cold_rows cold_rows_default(void);
extern thread_local struct cold_rows_option INITIAL_COLD;
// Whether no cold row was ever written here.
bool cold_is_initial(const struct cold *self);
const struct cold_rows *cold_deref(const struct cold *self);
struct cold_rows *cold_deref_mut(struct cold *self);
bool cold_equal(const struct cold *self, const struct cold *other);
const struct cold_rows *ordinary_rows_deref(const struct ordinary_rows *self);
struct cold_rows *ordinary_rows_deref_mut(struct ordinary_rows *self);
struct animation_declaration animation_declaration_share(struct animations *rows);
struct animation_declaration animation_declaration_from_animations(struct animations rows);
const struct animations *animation_declaration_deref(const struct animation_declaration *self);
bool animation_declaration_equal(const struct animation_declaration *self, const struct animation_declaration *other);
struct ordinary_rows ordinary_rows_default(void);
extern thread_local struct ordinary_rows_option INITIAL_ORDINARY;
const struct ordinary_rows *ordinary_deref(const struct ordinary *self);
struct ordinary_rows *ordinary_deref_mut(struct ordinary *self);
bool ordinary_equal(const struct ordinary *self, const struct ordinary *other);
const struct ordinary_rows *style_props_deref(const struct style_props *self);
struct ordinary_rows *style_props_deref_mut(struct style_props *self);
// Reset every row in `mask` to its default and mark it unset.
void style_props_clear(struct style_props *self, struct style_mask mask);
// Copy the rows in `mask` from `from` and mark them set here, whatever `from`'s own mask says.
// Which rows are written does not change: a patch says that (`apply_patch`), an inherited value
// never.
void style_props_copy_rows(struct style_props *self, const struct style_props *from, struct style_mask mask);
// Set one row from an untyped value and mark it. The one place a producer that names rows by id
// turns a value into a row; refused typed, nothing changed.
bool style_props_set_dynamic(struct style_props *self, enum generated_style_id id, const struct style_value *value, struct style_value_error *error);
// Read one row by id, untyped. Every codec has a form; nothing is skipped.
struct row_value style_props_get(const struct style_props *self, enum generated_style_id id);
// ---- kernel/style/src/clip.rs ------------------------------------------------------------------

// Parse a CSS clip with the linked effects grammar.
struct clip_path_option clip_path_parse(struct slice css);
// `Self::parse`'s grammar.
struct clip_path_option clip_path_grammar(struct slice css);
// ---- kernel/style/src/corner.rs ----------------------------------------------------------------

#if EXACT_WASM
extern thread_local struct corner_shape_option (*CORNER_LINKED)(struct slice);
#endif
struct corner_shape corner_shape_default(void);
// The keywords, each with its kind (LLP 1081 D8): CSS's, as values of K, and the one Exact adds.
extern const struct slice_corner_slice_triple_list CORNER_KEYWORDS;
// The row's parse, as every codec's: `None` for anything not drawn.
struct corner_shape_option corner_shape_parse(struct slice css);
// One to four corner values, expanded as `border-radius` expands.
bool corner_shape_check(struct slice css, struct corner_shape *out, struct slice *error);
bool corner(struct slice word, struct corner *out, struct slice *error);
// ---- kernel/style/src/decoration_styles.rs -----------------------------------------------------

// Native fields and inline atoms both read the kernel's decoration tables.
#define STYLE_DECORATION_TABLES (KERNEL_STYLE_DECORATION_STYLES || EXACT_FIELD_DECORATIONS || EXACT_INLINE_ATOMS)
#if STYLE_DECORATION_TABLES
// Decode the compiler's ordered pairs of style ID and literal with the node style codecs.
bool style_table_decode(struct slice text, struct style_table *out, struct slice *error);
// A declaration's rows. Only properties in the mask were written.
const struct style_props *style_table_get(const struct style_table *self, struct slice name);
// Visible names in stable order.
struct slice_list style_table_names(const struct style_table *self);
#endif
// ---- kernel/style/src/generated.rs -------------------------------------------------------------

struct u8_option storage_safe_area_bits(struct slice text);
// ---- kernel/style/src/gradient.rs --------------------------------------------------------------

// Most stops one gradient takes: a bound on what crosses to a native host.
enum : size_t { MAX_STOPS = 64 };
// The unit direction, or the signs for a corner whose angle awaits the box.
struct f32_x2_bool_pair gradient_direction_axis(struct gradient_direction self);
#if EXACT_WASM
// The grammar, once linked (`link`). Only a wasm artifact reads it.
extern thread_local struct background_image_option (*GRADIENT_LINKED)(struct slice);
#endif
// The row's parse, as every codec's: `None` for anything not drawn. On the web, once linked
// (`link`).
struct background_image_option background_image_parse(struct slice css);
// The parse with the reason a value is refused, for the compiler to say.
bool background_image_check(struct slice css, struct background_image *out, struct slice *error);
// The parse for `mask-image` (LLP 1077 D2): one layer only.
bool background_image_check_mask(struct slice css, struct background_image *out, struct slice *error);
// Every layer, the first on top.
struct gradient_list background_image_layers(const struct background_image *self);
// Why a value naming one of the `REFUSED` functions anywhere is not painted: what the literal
// text of a computed value already says.
struct slice_option gradient_refused_function(struct slice css);
// The stops under an appearance, positions as fractions 0–1, the first at 0 and the last at 1:
// the end colours repeated where CSS extends them, so no painter has to (Vello's ramp starts its
// first stretch at 0 whatever the first stop's offset).
struct f32_style_color_pair_list gradient_resolved(const struct gradient *self, bool dark);
// `resolved`, each wide stop's colour read through `wide` (a retained gradient's captured values,
// LLP 1121 stage 4); any other colour as ever.
struct f32_style_color_pair_list gradient_resolved_with(const struct gradient *self, bool dark, struct wide_value *(*wide)(void *context, uint16_t), void *context);
// As written; else Oklab when a stop is a modern colour; else sRGB, as legacy colours
// interpolate, sampled here when a stop has a missing component; else `None`, the host's own
// legacy sRGB ramp.
struct interpolation_option gradient_interpolation(const struct gradient *self, bool dark);
// The stops of one appearance and the space that they mix in, when not legacy sRGB: what
// `exact_color::ramp` takes.
struct interpolation_f32_wide_pair_list_pair_option gradient_mixed(const struct gradient *self, bool dark);
struct wide_option gradient_half(struct color_value c, bool dark, struct wide_value *(*lookup)(void *context, uint16_t), void *context);
#define GRADIENT_EXPECTED TEXT("expected none, or linear-gradient(…), radial-gradient(…) or conic-gradient(…) with at least two colour stops")
// The CSS image functions no host paints, by the text a value opens one with, and why: a browser
// would paint each, so every build refuses them where it can see them and the web target drops
// them at run time, as the native hosts do.
extern const struct slice_slice_pair_list REFUSED;
void gradient_hex(struct builder *out, struct style_color c);
// A colour row's canonical CSS: `#rrggbbaa`, or `light-dark()` of two.
void gradient_color_css(struct builder *out, struct color_value color);
// A colour as `color_css` writes it, or for the wire.
void gradient_color_text(struct builder *out, struct color_value color, enum color_text mode);
// The byte index of the `)` closing the `(` at `open`.
struct size_option gradient_matching(struct slice text, size_t open);
struct slice_list gradient_words_as_slice(const struct gradient_words *self);
struct gradient_words gradient_collect_words(struct slice text);
// Split at `sep` outside parentheses, pieces trimmed; whitespace splits drop empty pieces. CSS
// components separated outside parenthesized functions.
struct slice_list gradient_split_top(struct slice text, uint32_t sep);
struct f32_option gradient_pixels(struct slice word);
struct gradient_length_option gradient_length(struct slice word);
struct f32_option gradient_angle(struct slice token);
// A linear gradient's direction, and whether the first argument was one.
bool gradient_linear_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out, struct slice *error);
// A conic gradient's start angle and centre, and whether the first argument was them.
bool gradient_conic_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out, struct slice *error);
// A radial gradient's shape, size and centre, and whether the first argument was them:
// `[<ending-shape> || <radial-size>] [at <position>]` (CSS Images 3 §3.2.1).
bool gradient_radial_prelude_words(struct slice_list words, struct gradient_kind_bool_pair *out, struct slice *error);
// CSS `<position>`'s one- and two-value forms.
bool gradient_position(struct slice_list words, struct gradient_length_x2 *out, struct slice *error);
// Stops with CSS's fix-up (CSS Images 3 §3.5.3): the first defaults to 0%, the last to 100%, a
// position before an earlier one moves up to it, and the rest share their gaps evenly.
bool gradient_stops(struct slice_option first_stop, struct slice_list rest, bool conic, struct gradient_stop_list *out, struct slice *error);
// CSS Images 3 §3.4.3, after every position has the same unit.
void gradient_fix_up(struct gradient_stop_list *stops);
// ---- kernel/style/src/lib.rs -------------------------------------------------------------------

void style_diagnostic(struct slice args);
// ---- kernel/style/src/position_try.rs ----------------------------------------------------------

// Parse the admitted flip-block/flip-inline/flip-start grammar.
struct position_try_fallbacks_option position_try_fallbacks_parse(struct slice css);
// The four reflected/rotated side indices in top, right, bottom, left order.
struct u8_x4 block_tactic_sides(struct block_tactic self);
// ---- kernel/style/src/props.rs -----------------------------------------------------------------

// An empty list.
struct prop_list prop_list_new(void);
// ---- kernel/style/src/ratio.rs -----------------------------------------------------------------

struct aspect_ratio aspect_ratio_default(void);
// CSS's grammar: `auto`, `<ratio>`, or both in either order, where `<ratio>` is `<number [0,∞]> [
// / <number [0,∞]> ]?`. Spaces around the slash are optional.
struct aspect_ratio_option aspect_ratio_parse(struct slice css);
struct f32_option ratio_number(struct slice token);
// ---- kernel/style/src/shape.rs -----------------------------------------------------------------

struct shape_length_option shape_length_parse(struct slice s);
float shape_length_value(struct shape_length self);
struct shape_radius_option shape_radius_parse(struct slice s);
// Parse the supported CSS subset; unsupported syntax and nonfinite numbers fail.
struct css_shape_option css_shape_parse(struct slice input);
// Parse the supported CSS basic shape.
struct shape_outside_option shape_outside_parse(struct slice input);
struct shape_length_x2 shape_center(void);
// ---- kernel/style/src/style.rs -----------------------------------------------------------------

// Largest explicit grid Taffy lays out on one axis.
enum : size_t { MAX_GRID_TRACKS = 10000 };
extern const struct intrinsic_size_list INTRINSIC_SIZE_ALL;
// The CSS sizing keyword.
struct slice intrinsic_size_name(enum intrinsic_size self);
// Read a CSS sizing keyword after trimming CSS whitespace.
struct intrinsic_size_option intrinsic_size_parse(struct slice text);
bool intrinsic_size_admitted(enum generated_style_id style);
// Whether the value is a finite number (or `Auto`).
bool dimension_is_finite(const struct dimension *self);
// Whether it resolves against a percentage basis: a percentage, alone or in a calculation.
bool dimension_has_percent(const struct dimension *self);
// A math function as the dimension it simplifies to (`calc`), or `None`.
struct dimension_option dimension_parse_calc(struct slice text);
// The points an `env()` length resolves to under `env`; any other dimension unchanged. A segment
// length whose segment `env` does not define is `Auto` — the stand-in for the row's initial
// value, which `StyleProps::to_taffy` substitutes exactly before lowering.
struct dimension dimension_resolve(const struct dimension *self, const struct env_env *env);
// Whether this is a segment length `env` does not define (LLP 1078 D3), or a calculation that
// reads one or an undefined title-bar area.
bool dimension_undefined_segment(const struct dimension *self, const struct env_env *env);
// All stored numbers must be finite.
bool line_height_is_finite(struct line_height self);
// CSS refuses negative line heights.
bool line_height_is_valid(struct line_height self);
// Fully transparent black.
extern const struct style_color STYLE_COLOR_TRANSPARENT;
// Opaque black.
extern const struct style_color STYLE_COLOR_BLACK;
// Opaque white.
extern const struct style_color STYLE_COLOR_WHITE;
// From channels.
struct style_color style_color_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
// Red channel.
uint8_t style_color_r(struct style_color self);
// Green channel.
uint8_t style_color_g(struct style_color self);
// Blue channel.
uint8_t style_color_b(struct style_color self);
// Alpha channel.
uint8_t style_color_a(struct style_color self);
// Whether this value leaves row `style` unset — inherited, else initial — which is what clearing
// the row does: an empty string, `unset`, and `inherit` on an inherited row (`color:
// currentcolor` is `inherit`). `inherit` on any other row needs its parent's value, which no row
// holds, so it stays refused. An authored clear keeps its written bit; an absent binding removes
// it.
bool style_value_unsets(const struct style_value *self, enum generated_style_id style);
// `Self::unsets` for borrowed text; dynamic bindings ask it of every changed row.
bool style_value_text_unsets(struct slice t, enum generated_style_id style);
bool style_value_line_height(const struct style_value *self, enum generated_style_id style, struct line_height *out, struct style_value_error *error);
bool style_value_f32(const struct style_value *self, enum generated_style_id style, float *out, struct style_value_error *error);
bool style_value_int(const struct style_value *self, enum generated_style_id style, double min, double max, int64_t *out, struct style_value_error *error);
bool style_value_auto_i32(const struct style_value *self, enum generated_style_id style, struct i32_option *out, struct style_value_error *error);
// A CSS-valued row's text: text as given, a number (`aspect-ratio: 2`), a percentage
// (`transform-origin: 25%`) or `auto` as CSS spells it.
bool style_value_css_text(const struct style_value *self, enum generated_style_id style, struct slice *out, struct style_value_error *error);
bool style_value_text(const struct style_value *self, enum generated_style_id style, struct slice *out, struct style_value_error *error);
bool style_value_dimension(const struct style_value *self, enum generated_style_id style, bool admits_auto, struct dimension *out, struct style_value_error *error);
// A colour as a row holds it. `light-dark(a, b)` is the one text a colour row takes beyond a hex,
// exactly as `env()` is the one text a dimension row takes (LLP 1034 D1).
bool style_value_color_value(const struct style_value *self, enum generated_style_id style, struct color_value *out, struct style_value_error *error);
// A colour keyword remains distinct from transparent paint.
bool style_value_keyword_color(const struct style_value *self, enum generated_style_id style, struct slice keyword, struct color_value_option *out, struct style_value_error *error);
bool style_value_color(const struct style_value *self, enum generated_style_id style, struct style_color *out, struct style_value_error *error);
bool style_value_vec2(const struct style_value *self, enum generated_style_id style, struct vec2 *out, struct style_value_error *error);
// Whether `set_dynamic` reads any text on row `style` besides the CSS-wide keywords
// `StyleValue::unsets` clears a row with. A number row with no text arm (`opacity`, `flex-grow`,
// `font-weight`) refuses every computed string, where a browser applies one (`opacity: 0.5`), so
// the compiler refuses a string-typed binding of such a row as it refuses the literal (LLP 1017
// P1a). The rows listed are those whose conversion has a text arm: `rem`/`em` and `px` lengths
// (`relative`), SVG's stroke lengths, and the CSS forms `StyleValue::f32` reads.
bool style_takes_text(enum generated_style_id style);
// A CSS length in an absolute unit (96 px to the inch), or a percentage written as text, with the
// CSS number grammar `px` lengths use (LLP 1055.000 D4). Unitless text stays refused.
struct dimension_option style_absolute_length(struct slice token);
struct f32_option style_parse_css_f32(struct slice number);
struct f32_option style_parse_pixel_length(struct slice token);
// The colour under an appearance. A host that paints calls this; the web host does not, because
// it hands the pair to the browser.
struct style_color color_value_resolve(struct color_value self, bool dark);
// A moving frame's extended linear sRGB and alpha.
struct f64_x3_f64_pair_option color_value_moving_linear(struct color_value self);
// A role (LLP 1095 D2), a `-exact-platform-color()` (D3), a colour in a profile's or its own
// space (LLP 1100), or `light-dark(<color>, <color>)`. Anything else falls through to the plain
// colour parse.
struct color_value_option color_value_parse_light_dark(struct slice text);
// `light-dark()` of two legacy colours; a reference is not valid inside one (LLP 1095 D1).
struct color_value_option color_value_parse_pair(struct slice text);
struct color_value color_value_from_style_color(struct style_color c);
bool style_set_grid_dynamic(struct style_props *style, enum generated_style_id id, const struct style_value *value, struct style_value_error *error);
// ---- kernel/style/src/style/backdrop.rs --------------------------------------------------------

// The grammar, once linked (`link`).
extern thread_local bool (*BACKDROP_LINKED)(struct slice, struct backdrop_filter *out, struct slice *error);
// The linked grammar, retaining the named refusal.
bool backdrop_filter_check(struct slice text, struct backdrop_filter *out, struct slice *error);
// Link `backdrop-filter`'s grammar and its named refusals: until a host calls this, a text value
// for the row is refused as unlinked. The compiler and the native hosts link it at start; a web
// artifact links it when its plan uses the row (LLP 1047 D2, linked by use; the web core's
// budget, LLP 1053.000 §2).
void backdrop_link(void);
// The admitted CSS grammar, in authored order.
bool backdrop_parse(struct slice text, struct backdrop_filter *out, struct slice *error);
#define BACKDROP_EXPECTED TEXT("`backdrop-filter` is `none` or one `blur(<length>)` and/or `saturate(<number-or-percentage>)` (LLP 1053.000 D1)")
// The CSS filter functions exact2 has not built for a backdrop, each named.
struct slice backdrop_refused(struct slice name);
// ---- kernel/style/src/style/border.rs ----------------------------------------------------------

// CSS effective border widths: none and hidden occupy no border area.
struct f32_x4 style_props_border_widths(const struct style_props *self);
// ---- kernel/style/src/style/calc/mod.rs --------------------------------------------------------

// The values CSS Values 4 §10.8 has a UA support in one calculation, as written, and the levels
// of parentheses and functions: the kernel's limits too.
enum : size_t { CALC_MAX_VALUES = 32 };
// See `MAX_VALUES`.
enum : size_t { STYLE_CALC_MAX_DEPTH = 32 };
extern const struct container_unit_list CONTAINER_UNIT_ALL;
struct slice container_unit_name(enum container_unit self);
// Read a CSS dimension token’s unit, including ASCII case variants.
struct container_unit_option container_unit_parse(struct slice name);
float container_unit_basis(enum container_unit self, const struct env_env *env);
// The unit as CSS writes it after the number.
struct slice calc_unit_name(struct calc_unit self);
// Its points under `env`; `None` for a segment or a title-bar area `env` does not define.
struct f64_option env_term_value(struct env_term self, const struct env_env *env);
// `node` with every leaf that `px` answers replaced by those points.
struct calc_node calc_replace(const struct calc_node *node, struct f64_option (*px)(void *context, const struct calc_node *), void *context);
// Equal bit for bit: a NaN is the NaN it is, and `-0` is not `0`.
bool calc_node_equal(const struct calc_node *self, const struct calc_node *other);
// The children a calculation reads, in order.
struct calc_node_ref_list calc_node_children(const struct calc_node *self);
bool calc_node_font_operands(const struct calc_node *self, enum generated_style_id id);
// Whether a node anywhere in it satisfies `f`.
bool calc_node_any(const struct calc_node *self, bool (*f)(void *context, const struct calc_node *), void *context);
// The value under `env`, a percentage of `basis`, in IEEE-754 `f64` as §10.9.2 has it inside a
// tree (an infinity or a NaN included), and `lh` a terminal's row, since the kernel measures no
// text; `None` where a segment is undefined or a percentage has no basis.
struct f64_option calc_node_value(const struct calc_node *self, const struct env_env *env, struct f64_option basis);
// The smaller or (when `max`) the larger of two numbers, as §10.9.2 has it: a NaN on either side
// is NaN, and `-0` is less than `0`.
double calc_pick(double a, double b, bool max);
// The largest length a calculation's result is censored to, as Chrome's layout holds it (2^25
// px): §10.9.2 leaves the largest value to the context, and one whose sums stay finite keeps a
// frame and a radius sum (two `calc(infinity * 1px)` lengths) finite.
#define LARGEST 33554432.0
// A top-level calculation's result as the `f32` a length holds, censored as §10.9.2 has it: NaN
// is 0, an infinity or a value past `LARGEST` is it, and `-0` is `0`. The arithmetic before it is
// `f64`; this is the final conversion to layout precision.
float calc_narrow(double v);
// Whether `v` is an `f32` exactly, so a compact form loses nothing.
bool calc_exact(double v);
// A simplified tree as the dimension that holds it: a compact form where one holds exactly this
// tree (a lone numeric value, `env()`, a percentage beside px, px beside `env()`), else the tree
// by handle.
struct dimension calc_dimension(struct calc_node tree);
// The compact form of `env()` plus points, where one holds it.
struct dimension_option calc_env_dimension(struct env_term term, float plus);
// A bare `env()` without a fallback as the dimension that holds it.
struct dimension calc_lone_env(struct env_term term);
extern thread_local struct intern_table_u8_list_style_style_calc_entry_option CALC_TABLE;
bool calc_comparison_equal(const struct calc_comparison *self, const struct calc_comparison *other);
// The handle of a simplified tree, interned.
struct calc_comparison calc_comparison_intern(struct calc_node tree);
// The handle of a text whose `env()` has a fallback, for `row`; the text as written, trimmed.
struct calc_comparison calc_comparison_substitution(struct slice text, enum generated_style_id row);
struct bool_option calc_comparison_with_bool_option(const struct calc_comparison *self, struct bool_option (*f)(void *context, const struct style_style_calc_entry *), void *context);
struct f64_option_option calc_comparison_with_f64_option_option(const struct calc_comparison *self, struct f64_option_option (*f)(void *context, const struct style_style_calc_entry *), void *context);
void calc_comparison_with_unit(const struct calc_comparison *self, void (*f)(void *context, const struct style_style_calc_entry *), void *context);
// The points this resolves to under `env`, its percentages of `basis`, censored as a top-level
// calculation is (`narrow`); `None` where it is invalid or a percentage has no basis.
struct f32_option calc_comparison_value(const struct calc_comparison *self, const struct env_env *env, struct f32_option basis);
// `Comparison::value` before it is censored: what a caller that adds to it censors after.
struct f64_option calc_comparison_wide(const struct calc_comparison *self, const struct env_env *env, struct f64_option basis);
// `f` of the tree, or `None` for a text, without copying either.
struct bool_option calc_comparison_tree_bool(const struct calc_comparison *self, bool (*f)(void *context, const struct calc_node *), void *context);
// `f` of the tree, or `None` for a text, without copying either.
struct f64_option_option calc_comparison_tree_f64_option(const struct calc_comparison *self, struct f64_option (*f)(void *context, const struct calc_node *), void *context);
// Borrow the simplified calculation tree when this entry is not a fallback text.
const struct calc_node *calc_comparison_node(const struct calc_comparison *self);
// Bind live operands for Core without changing the authored substitution kept in the kernel's
// persistent dimension trees.
struct calc_node_option calc_comparison_owner_expression(const struct calc_comparison *self);
// Resolve document fallbacks for Core before binding the reading box.
struct dimension_option calc_comparison_resolve_substituted(const struct calc_comparison *self, const struct env_env *env);
// A text's value under `env` as its row reads it with every `env()` substituted (CSS Environment
// Variables 1 §3): a variable `env` defines is its own, an undefined one's fallback stands in its
// place; `None` when the result is no value of the row, invalid at computed-value time. A tree is
// itself.
struct dimension_option calc_comparison_substituted(const struct calc_comparison *self, const struct env_env *env);
struct dimension_option calc_comparison_substitute(const struct calc_comparison *self, const struct env_env *env);
// Whether it is invalid at computed-value time under `env`, the row taking its initial value: a
// segment a tree reads is undefined, whichever argument it is in, or a text substituted is no
// value of its row (CSS Environment Variables 1 §3).
bool calc_comparison_undefined(const struct calc_comparison *self, const struct env_env *env);
// The CSS text: a tree's as §10.13 serializes it, a text as written, for a host whose browser
// resolves it.
void calc_comparison_css(const struct calc_comparison *self, struct builder *out);
bool calc_comparison_is_length_percentage(const struct calc_comparison *self);
// The tree with its local insets as `env` has them, in points, as the dimension that holds it;
// `None` when it reads none. A tree handed to layout, where only the window's environment is
// known, is localized first (LLP 1123 D5).
struct dimension_option calc_comparison_localized(const struct calc_comparison *self, const struct env_env *env);
// The tree with each `lh` a terminal's row, as the dimension that holds it; `None` when it reads
// none.
struct dimension_option calc_comparison_in_rows(const struct calc_comparison *self);
// The tree with the leaves that `px` answers in points; `None` without one.
struct dimension_option calc_comparison_replaced(const struct calc_comparison *self, struct f64_option (*px)(void *context, const struct calc_node *), void *context);
// Whether a percentage stands in it: in a tree, at a leaf, which simplification keeps (a
// percentage combines only with another); a text is checked once substituted, as the row reads
// it.
bool calc_comparison_has_percent(const struct calc_comparison *self);
// ---- kernel/style/src/style/calc/owner.rs ------------------------------------------------------

bool owner_substitutes(struct slice text, bool *out, struct parse_refused *error);
struct calc_node_option owner_expression(struct slice text, bool bind_keyboard);
// ---- kernel/style/src/style/calc/parse.rs ------------------------------------------------------

#define REFUSAL_RELATIVE TEXT("em is not supported inside calc(), min(), max() or clamp(); write rem or px")
#define VAR TEXT("a length reads one custom property, its content owner's safe-area inset: var(--exact-safe-area-inset-top), -right, -bottom or -left")
#define REFUSAL_NONE TEXT("`none` is clamp()'s first or third argument only: clamp(none, 20px, 50px)")
#define REFUSAL_EMPTY TEXT("min() and max() take one or more arguments, separated by commas")
#define SPACING TEXT("`+` and `-` take white space on both sides, as CSS requires: calc(max(15px, env(safe-area-inset-bottom)) + 44px)")
#define PRODUCT TEXT("`*` multiplies by a number and `/` divides by one: a length times or over a length is not supported")
#define REFUSAL_DEPTH TEXT("calc(), min(), max() and clamp() nest at most 32 deep in one length, parentheses included")
#define SIZE TEXT("one length holds at most 32 values")
#define RELATIVE_FALLBACK TEXT("rem and em are not supported in an env() fallback, which is read where no font size is known; write px")
#define TOO_LONG TEXT("a length with an env() fallback is held as written, and the wire carries at most 16 MiB of it; shorten the value")
struct fail fail_from_env_refusal(enum env_refusal e);
// The math functions a length may open with.
extern const struct slice_list PARSE_FUNCTIONS;
// The CSS math function at the start of a length or template prefix.
struct slice_option parse_math_function(struct slice text);
// Whether a length text is a math function or `env()` at its top, so a refusal of it says why.
bool parse_names_math(struct slice text);
// Whether a length text is `env()` at its top, a substitution rather than a math function.
bool parse_is_env(struct slice text);
// Whether `text` is the keyword `word` alone, white space and comments around it, ASCII
// case-insensitively, as CSS reads a keyword.
bool parse_is_keyword(struct slice text, struct slice word);
// Keep a lone container length in the same tree as a mixed expression. Other literals use their
// compact forms in the calling row.
bool parse(struct slice text, struct dimension_option *out, struct parse_refused *error);
struct calc_comparison_option parse_font_length(struct slice text, enum generated_style_id id);
// Grid's length-percentage calculations use the same grammar and limits, without viewport or
// environment dependencies; a `rem` is the root font size's, which the arena's environment
// carries. Canonical CSS can add parentheses, so the wire checks author limits on the simplified
// tree.
struct calc_comparison_option parse_grid(struct slice text, bool canonical);
struct calc_node_option parse_owner_tree(struct slice text, bool bind_keyboard);
// One math function or `env()`, the whole of `text`, as a length's tree.
bool parse_calculation(struct slice text, bool limited, enum parse_mode mode, struct calc_node *out, struct fail *error);
// The reason in a parse error: the grammar's own, or a token out of place.
struct fail parse_fail(struct css_error e);
// A refusal at `p`.
bool parse_why(const struct css_parser *p, struct slice why, struct css_error *error);
bool calc_count(struct calc *self, const struct css_parser *p, struct css_error *error);
// A level deeper: a function or parentheses.
bool calc_deeper(const struct calc *self, const struct css_parser *p, size_t depth, size_t *out, struct css_error *error);
// `<calc-sum>`: products joined by `+` and `-`, which take white space on both sides (§10.8); a
// `-` negates what follows it.
bool calc_sum(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// `<calc-product>`: values joined by `*` and `/`; `/` inverts what follows it. One length at
// most, and a divisor is a number.
bool calc_product(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// `<calc-value>`: a number, a dimension, a percentage, a keyword, a parenthesised sum, a math
// function or `env()`.
bool calc_value(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// A sum that is the whole of a block: `calc()`'s or parentheses'.
bool calc_whole(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// The arguments of `min(`, `max(` or `clamp(`, all of one type; `none` stands for `clamp()`'s
// first or third.
bool calc_function(struct calc *self, struct css_parser *p, struct slice name, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// Only owner expressions accept a typed fallback. A measured zero always wins over the fallback.
// The plain kernel has no keyboard obstruction.
bool calc_var(struct calc *self, struct css_parser *p, struct calc_node_parse_ty_pair *out, struct css_error *error);
// `env(<name> <index>*)`: the variable. One with a fallback makes the whole value a substitution,
// which a row holds as written and reads only once substituted (`substitutes`), never a tree.
bool calc_env(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out, struct css_error *error);
// Whether a length text holds an `env()` with a fallback, so CSS Environment Variables 1 §3
// substitutes it before the property's grammar reads it: the text is held as written, only its
// syntax checked now (each `env()` names a variable, each fallback is a `<declaration-value>`,
// and the whole is one too), nested at most `MAX_DEPTH` deep.
bool parse_substitutes(struct slice text, bool *out, struct parse_refused *error);
// An `env()` block's variable and its fallback's tokens, as written; the block's contents, after
// `env(`.
bool parse_env_parts(struct css_parser *p, size_t depth, struct env_term_slice_option_pair *out, struct fail *error);
// Skip white space, comments among it; whether there was white space, which a comment is not.
bool parse_space(struct css_parser *p);
// One item alone, or the node `many` makes of several.
struct calc_node parse_one_or(struct calc_node_list items, struct calc_node (*many)(void *context, struct calc_node_list), void *context);
// A numeric token's value from its source text, as an `f64`.
double parse_number_of(struct slice text);
// A CSS `<number>` at the start of `text` and where it ends: an optional sign, digits with an
// optional fraction (a `.` needs digits after it) or a fraction alone, and an optional exponent.
// One past what an `f64` holds is the closest it does (CSS Values 4 §5).
struct f64_size_pair_option parse_number(struct slice text);
// Whether CSS gives the row no negative values: a negative number, length or literal there is
// invalid however it is spelled (`-4`, `"-4px"`, `"-1rem"`, `"-1ch"`), and a negative math
// function is clamped to zero (CSS Values 4 §9.1). The one list every reader of a sign takes.
bool parse_nonnegative_row(enum generated_style_id style);
// A dimension's sign checked for its row: a negative literal on a row with no negative values is
// invalid (§5.1); a math function's result is clamped to the row's range instead, never invalid
// (§9.1), at once where it is a number and where it is used otherwise.
bool parse_signed(enum generated_style_id style, struct dimension value, bool math, struct dimension *out, struct style_value_error *error);
// ---- kernel/style/src/style/calc/simplify.rs ---------------------------------------------------

// The tree `root` simplified, every NaN the one NaN: CSS writes a NaN as `NaN`, whatever its sign
// or payload (§10.13), so the tree holds no other.
struct calc_node simplify(struct calc_node root);
struct calc_node simplify_fold(struct calc_node root);
// A numeric value that compares with another of its unit: a percentage does not, since its basis
// might be negative.
struct f64_calc_unit_pair_option simplify_comparable(const struct calc_node *n);
// A Clamp node: its result where its children are values of one comparable unit (`none` taking no
// part), else the node.
struct calc_node simplify_clamp(struct calc_node_option_x3 *c);
// A Sum node: its sums' children taken in, its values of one unit added into one (a zero kept: it
// is never simply removed), one child left the child.
struct calc_node simplify_sum(struct calc_node_list children);
// A Product node: its products' children taken in and its numbers multiplied into one; a number
// times a sum of values spread over it; values alone multiplied out; one child left the child.
struct calc_node simplify_product(struct calc_node_list children);
// §10.13's order: the number, the percentage, the dimensions by unit (ASCII, case-insensitively),
// then every other child as it was.
struct calc_node_list simplify_sort(struct calc_node_list children);
// ---- kernel/style/src/style/calc/substitute.rs -------------------------------------------------

void substitute_sink_push(struct substitute_sink *self, struct slice token);
// `text` with every `env()` whose variable `env` does not define and that has a fallback replaced
// by the fallback's tokens; `None` when one is undefined without a fallback, or the text is
// malformed.
struct slice_option calc_substitute_substitute(struct slice text, const struct env_env *env);
// Each token's text in order, a block's opener and closer each one, a comment none (CSS Syntax 3
// §4.3.2: it is no token); every `env()` substituted under `env`, when there is one.
bool substitute_walk(struct css_parser *p, const struct env_env *env, struct substitute_sink *sink, struct css_error *error);
// Whether `a` then `b`, written together, still read as `a` then `b`: the first token ends where
// `a` does, or both are white space, which reads alike as one. The tokenizer keeps no state
// between tokens, so `b` then reads as itself.
bool substitute_apart(struct slice a, struct slice b, struct builder *scratch);
// The `f64` points a substituted length is under `env`, against `basis`.
struct f64_option substitute_value(struct dimension d, const struct env_env *env, struct f64_option basis);
// ---- kernel/style/src/style/calc/text.rs -------------------------------------------------------

// "Serialize a math function" whose tree is `root`.
void text_math_function(const struct calc_node *root, struct builder *out);
// A function's arguments, each without the parentheses around it, `none` for an absent one.
void text_arguments(struct calc_node_ref_list args, struct builder *out);
// "Serialize a calculation tree", omitting the outer parentheses when `wrap` is false.
void text_tree(const struct calc_node *n, struct builder *out, bool wrap);
// `env()` without a fallback, as CSS writes it, or a local inset's `var()`.
void text_env(struct env_term term, struct builder *out);
// A numeric value as CSS writes it; an infinity or a NaN, which no number token spells, as the
// product §10.13 writes for it.
void text_value(double v, struct calc_unit unit, struct builder *out, bool wrap);
// ---- kernel/style/src/style/calc/wire.rs -------------------------------------------------------

// Nodes and levels a tree on the wire may hold while it is read, bounding the work before it is
// checked: past what any text within §10.8's limits makes, a level's `clamp(none, …, none)` and
// the parentheses the kernel writes included.
enum : size_t { WIRE_MAX_NODES = 2112 };
enum : size_t { MAX_LEVELS = 66 };
// Append an entry: a text whose `env()` has a fallback as tag 9 and the codec's string (a `u32`
// length and UTF-8 bytes); a tree node by node, each a tag (0 a value, 1 `env()`, 2 a sum, 3 a
// product, 4 a negation, 5 an inversion, 6 min, 7 max, 8 clamp), then a value's `f64` and unit (0
// a number, 1 a percentage, 2 px, 3–12 a viewport unit, 13–18 a container unit, 128 rem, 129 lh);
// an `env()`'s tag (0–3 an inset's edge, 8–13 a segment's variable, then its two indices, 16–35 a
// layout region's inset, 36–39 a title-bar area variable); a list's `u8` count; clamp's three
// presence bytes, each before its argument.
void wire_encode(const struct style_style_calc_entry *entry, struct codec_writer *w);
// `rem`'s unit tag, past the viewport units' (3 onward).
enum : uint8_t { REM = 128 };
enum : uint8_t { LH = 129 };
void wire_optional(const struct calc_node *n, struct codec_writer *w);
// Check the simplified tree, excluding parentheses added by serialization.
bool wire_within_author_limits(const struct calc_node *tree);
// The values `n` holds and the levels of parentheses and functions it takes as written; `opened`
// when parentheses open it: the root, which `calc()` opens unless it is a function, and a sum a
// product holds.
struct size_size_pair wire_authored(const struct calc_node *n, bool opened);
// ---- kernel/style/src/style/cells.rs -----------------------------------------------------------

// One column, in layout pixels.
#define CELLS_COLUMN 8.0f
// One row, in layout pixels.
#define CELLS_ROW 16.0f
// Itself with each `lh` a terminal's row.
struct dimension dimension_in_rows(struct dimension self);
// `<number>ch` or `<number>lh` in pixels, or `None` when the text is neither.
struct f32_option cells_parse(struct slice text);
// The length of a terminal's row `id`, where an `lh` is a row of cells, in the row's range.
struct dimension_option cells_terminal_length(enum generated_style_id id, struct dimension length);
// Whether layout resolves an `lh` on the row from the element's line height. The other rows read
// it as a terminal's row.
bool cells_admits_lines(enum generated_style_id id);
// The row's value when `value` is in cells, refused where the row admits no length or no negative
// one: pixels, or an `lh` that layout resolves.
bool cells_of(enum generated_style_id id, const struct style_value *value, struct style_value_option *out, struct style_value_error *error);
// ---- kernel/style/src/style/color_parse.rs -----------------------------------------------------

// A legacy CSS colour: hex, `rgb()`, `hsl()`, `hwb()`, a named colour or `transparent`. Modern
// forms go through `ColorValue::parse_light_dark`.
struct style_color_option style_color_parse(struct slice text);
// Extended linear sRGB and alpha, sRGB-encoded and clipped.
struct style_color style_color_from_linear_srgb(struct f64_x3 c, double a);
// ---- kernel/style/src/style/env.rs -------------------------------------------------------------

// Every edge, in wire order.
extern const struct env_edge_list ENV_EDGE_ALL;
// The CSS name: `top`, `right`, `bottom`, `left`.
struct slice env_edge_name(enum env_edge self);
// The edge by CSS name.
struct env_edge_option env_edge_from_name(struct slice name);
// Every region, in wire order.
extern const struct region_list REGION_ALL;
// The variable's name before its edge: `-exact-layout-margins-inset-`.
struct slice region_prefix(enum region self);
// The region and edge a variable's name names: `-exact-layout-margins-inset-left`.
struct region_env_edge_pair_option region_from_name(struct slice name);
// Every variable, in wire order (kinds 8–13).
extern const struct segment_var_list SEGMENT_VAR_ALL;
// The CSS name's tail: `width`, `height`, `top`, `left`, `bottom`, `right`.
struct slice segment_var_name(enum segment_var self);
// The variable by its name's tail.
struct segment_var_option segment_var_from_name(struct slice name);
// The variable by wire index (0–5).
struct segment_var_option segment_var_from_index(uint8_t i);
// The length of a segment this variable names.
float segment_var_of(enum segment_var self, struct rect rect);
// A rect from its origin and size.
struct rect rect_new(float x, float y, float width, float height);
// Every variable, in wire order.
extern const struct title_bar_var_list TITLE_BAR_VAR_ALL;
// The names' common start.
#define TITLE_BAR_VAR_PREFIX TEXT("titlebar-area-")
// The name's tail: `x`, `y`, `width`, `height`.
struct slice title_bar_var_name(enum title_bar_var self);
// The variable by its whole name, `titlebar-area-x`.
struct title_bar_var_option title_bar_var_from_name(struct slice name);
// The side of the area this variable names.
float title_bar_var_of(enum title_bar_var self, struct rect rect);
struct env_env env_env_default(void);
// The four insets, top right bottom left; one segment.
struct env_env env_env_new(float top, float right, float bottom, float left);
// `var(--exact-safe-area-inset-<edge>)`'s value (LLP 1123 D9): the node's this environment was
// made for. One with none is the document's, whose length reads the session root's inset where a
// route's bar is: a reader that took it is a mistake, which a test stops at and a development
// build reports once (`misread`).
float env_env_local_inset(const struct env_env *self, enum env_edge edge);
// The session root's local inset at `edge` (LLP 1123 D9): the host's, else the safe-area inset.
float env_env_root_inset(const struct env_env *self, enum env_edge edge);
// The inset at an edge.
float env_env_inset(const struct env_env *self, enum env_edge edge);
// A layout region's inset at an edge: the host's, else the safe area's (LLP 1123 D10).
float env_env_region_inset(const struct env_env *self, enum region region, enum env_edge edge);
// The segment at column `x`, row `y` — `None` on a viewport with one segment, or past the grid.
struct rect_option env_env_segment(const struct env_env *self, uint8_t x, uint8_t y);
// A title-bar area variable's points, or `None` where the area is undefined.
struct f32_option env_env_titlebar(const struct env_env *self, enum title_bar_var var);
// The reason, as the bake prints it.
struct slice env_refusal_reason(enum env_refusal self);
extern thread_local struct hooks_option ENV_LINKED;
// Link the viewport segment grammar, its resolution, CSS text and wire decode (LLP 1078 D3).
void env_link(void);
// An inset length's points under `env`: a safe-area inset's, or a layout region's (the safe
// area's on a host that reports none), plus its own.
struct dimension env_resolve_inset(struct dimension d, const struct env_env *env);
// A segment length's points under `env`, or `Auto` when its segment is undefined — or when the
// grammar is not linked (the row then takes its initial value, as it would for an undefined
// segment).
struct dimension env_resolve(enum segment_var var, uint8_t x, uint8_t y, float plus, const struct env_env *env);
// Preserve derived edges through the enclosing calculation.
struct f64_option env_resolve_wide(enum segment_var var, uint8_t x, uint8_t y, const struct env_env *env);
// The custom property a local inset is read through, before its edge:
// `var(--exact-safe-area-inset-<edge>)` (LLP 1123 D9).
#define LOCAL_PREFIX TEXT("--exact-safe-area-inset-")
// The keyboard overlap remaining at the reading box's bottom edge.
#define KEYBOARD_BOTTOM TEXT("--exact-keyboard-inset-bottom")
// Navigation next to a controller, in the reading box's inline direction.
extern const struct slice_list BAR_INSETS;
// Whether an authored value refers to either logical navigation width.
bool env_reads_bar_inset(struct slice text);
// Physical edges of the window content layout rectangle and its display.
#define WINDOW_PREFIX TEXT("--exact-window-content-safe-area-inset-")
// Safe area of the whole display.
#define SCREEN_PREFIX TEXT("--exact-screen-safe-area-inset-")
// Parse a custom property after its two leading dashes. True means end.
struct inline_inset_bool_pair_option inline_inset_parse(struct slice name);
// Custom property prefix without the initial two dashes.
struct slice inline_inset_prefix(struct inline_inset self);
// The source (true for the display) and physical edge of a document inset.
struct bool_env_edge_pair_option env_window_inset(struct slice name);
// Does a style request a window or display inset?
bool env_reads_window_insets(struct slice text);
// A controller region has the document region's name with one extra dash.
bool env_reads_local_region(struct slice text);
bool env_term(struct slice inner, struct dimension *out, enum env_refusal *error);
// A variable by its name, as CSS decodes it, and its indices' text.
bool env_named(struct slice name, struct slice_list indices, struct dimension *out, enum env_refusal *error);
// A bare `env()` length by CSS's grammar: `env(safe-area-inset-<edge>)`,
// `env(viewport-segment-<var> <x> <y>)`, `env(titlebar-area-<var>)` (a calculation, since it may
// be undefined) or a layout region's `env(-exact-<region>-inset-<edge>)` (LLP 1123 D10).
// `Ok(None)` when the text is not one (a math function, or one with a fallback, is
// `super::calc`'s); `Err` when it names one of the kernel's variables wrongly (LLP 1078 D10).
bool env_parse(struct slice text, struct dimension_option *out, enum env_refusal *error);
void env_misread(enum env_edge edge);
// ---- kernel/style/src/style/grid.rs ------------------------------------------------------------

#if EXACT_WASM
extern thread_local struct grid_parsers_option GRID_LINKED;
#endif
struct grid_tracks grid_tracks_default(void);
// Parse the CSS grammar Taffy can lay out. `subgrid`, CSS lengths other than px and `rem`, and
// calculated `fit-content()` limits remain unsupported.
struct grid_tracks_option grid_tracks_parse(struct slice text);
struct grid_tracks_option grid_tracks_parse_with(struct slice text, bool canonical);
struct grid_tracks_option grid_tracks_check(struct slice text, bool canonical);
// The canonical CSS declaration value.
struct slice grid_tracks_css(const struct grid_tracks *self);
struct slice grid_scalar(float value, struct slice suffix);
bool grid_min_finite(struct grid_track_min value);
bool grid_max_finite(struct grid_track_max value);
bool grid_min_nonnegative(struct grid_track_min value);
bool grid_max_nonnegative(struct grid_track_max value);
bool grid_line_is_valid(const struct grid_line *self);
struct grid_placement grid_placement_default(void);
// Parse `<grid-line> [ / <grid-line> ]?`, including named lines.
struct grid_placement_option grid_placement_parse(struct slice text);
struct grid_placement_option grid_placement_check(struct slice text);
bool grid_valid_grid_ident(struct slice name);
bool placement_part_push(struct placement_part *self, struct css_token token);
struct grid_line_option placement_part_finish(struct placement_part self);
bool grid_set_dynamic(struct style_props *style, enum generated_style_id id, const struct style_value *value, struct style_value_error *error);
struct slice_list_option grid_parse_css_idents(struct slice text);
// ---- kernel/style/src/style/grid/parse.rs ------------------------------------------------------

struct parsed_tracks_option parse_tracks(struct slice text, bool canonical);
struct parsed_tracks_option parse_template_false(struct slice text);
struct parsed_tracks_option parse_template_true(struct slice text);
bool parse_calculation_false(struct css_parser *p, struct calc_comparison *out, struct css_error *error);
bool parse_calculation_true(struct css_parser *p, struct calc_comparison *out, struct css_error *error);
// ---- kernel/style/src/style/intern.rs ----------------------------------------------------------

struct intern_table_u8_list_style_style_calc_entry intern_table_u8_list_style_style_calc_entry_new(void);
struct style_intern_value_u8_list_style_style_calc_entry *intern_table_u8_list_style_style_calc_entry_insert_locked(struct intern_table_u8_list_style_style_calc_entry *t, struct intern_table_u8_list_style_style_calc_entry *table, struct u8_list key, struct style_style_calc_entry value);
// Intern by encoding the lookup key into the table's reusable scratch buffer.
struct style_intern_value_u8_list_style_style_calc_entry *intern_table_u8_list_style_style_calc_entry_intern_encoded(struct intern_table_u8_list_style_style_calc_entry *table, struct style_style_calc_entry value, void (*encode)(void *context, const struct style_style_calc_entry *, struct codec_writer *), void *context);
void style_intern_value_u8_list_style_style_calc_entry_drop(struct style_intern_value_u8_list_style_style_calc_entry *self);
// ---- kernel/style/src/style/metrics.rs ---------------------------------------------------------

// Default section label padding on a card with a fixed outer inset. Keep the row metric symbolic
// until the product selects its column.
struct slice metrics_grouped_label(double inset);
// Resolve the sheet in the selected column.
struct metric_value sheet_metric_value(const struct sheet_metric *self, enum metrics_column column);
// Only the compiler's grouped row inset can carry a fixed card margin or follow the readable
// width.
struct sheet_metric_option metrics_sheet(struct slice text);
// The column this process said. One platform a process, so one switch.
extern thread_local uint8_t METRICS_COLUMN;
// The column this process shows: the one it said (`set_column`), and where it said none, the
// neutral look's when its colours are that look's (`roles::set_column`).
enum metrics_column metrics_column(void);
// The CSS text `text` stands for when it names a metric whose value in this process's column is
// text (a keyword, a role, `unset`).
struct slice_option metrics_text(struct slice text);
// What row `id` is given when `value` names a metric: `None` when it names none; `Some(None)`
// when the metric has no row in this process's column (`unset`); else its value there, as a
// producer would have written it.
struct style_value_option_option metrics_of(enum generated_style_id id, const struct style_value *value);
// A `style` metric's value as the value a producer hands a row (the runner's bridge, the
// compiler): `auto` on a dimension row and a lone percentage are their own kinds; `unset` is no
// row.
struct style_value_option metrics_as_written(enum generated_style_id id, struct metric_value value);
// ---- kernel/style/src/style/profiled.rs --------------------------------------------------------

// Bind a compiler/plan's declarations only while its styles are being parsed. Candidate
// preparation and other runners cannot publish into this scope.
struct declaration_scope profiled_declarations(struct slice_slice_slice_triple_list rows);
void declaration_scope_drop(struct declaration_scope *self);
// An interned profiled colour by id.
struct profiled_value *profiled(uint16_t id);
// `color(--name c… [/ alpha])` interned; `None` for an unknown name, a wrong component count, or
// a host that can't show it.
struct color_value_option profiled_parse_profiled(struct slice text);
// ---- kernel/style/src/style/relative.rs --------------------------------------------------------

// CSS's initial root font size: `medium`, 16 px.
#define MEDIUM 16.0f
// The pixels one of this unit is, given the root's and the reference (the parent's or the
// element's) font size, and the pixels one device pixel is (`device_pixel`), and the viewport
// environment.
float relative_unit_basis(const struct relative_unit *self, float root, float reference, float device, const struct env_env *env);
// The pixels `n` of this unit is: `n` times `Unit::basis`, or for a capped text style, the
// style's size held to `n`.
float relative_unit_px(const struct relative_unit *self, float n, float root, float reference, float device, const struct env_env *env);
// A named length's unit by its written name, `-exact-<name>` of the schema's `lengths`, ASCII
// case-insensitively, as CSS matches keywords. @ref LLP 1115.000 D10.3
struct relative_unit_option relative_named_length(struct slice name);
// Whether `text` asks for the distances of SwiftUI's stacks. A product without them says so.
bool relative_is_system(struct slice text);
// A text style's id by its written name: `-exact-<name>` or its WebKit alias, ASCII
// case-insensitively, as CSS matches keywords. An Exact role's trailing number may follow a
// hyphen: `-exact-title-1` is `-exact-title1`. @ref LLP 1115 D3, LLP 1116.007 D3.2
struct u8_option relative_text_style(struct slice name);
// Whether no row is relative.
bool relative_is_empty(const struct relative *self);
// The row's relative length, if it has one.
struct relative_unit_f32_pair_option relative_get(const struct relative *self, enum generated_style_id id);
// Set or remove the row's relative length.
void relative_put(struct relative *self, enum generated_style_id id, struct relative_unit_f32_pair_option value);
// Take `from`'s relative lengths for the rows in `mask`, as the rows themselves are copied.
void relative_copy(struct relative *self, const struct relative *from, struct style_mask mask);
// Whether CSS admits a length on this row: every dimension row, `line-height`, and the pixel rows
// below. Which of them refuse a negative length is `nonnegative_row`'s to say.
bool relative_admits_relative(enum generated_style_id id);
// A length row that takes `px` and no relative unit yet.
bool relative_pixels_only(enum generated_style_id id);
// A font-relative or viewport length, a text style, or a named platform length.
struct relative_unit_f32_pair_option relative_parse(struct slice text);
// `min(<text style>, <px length>)`, in either order: a capped text style.
struct relative_unit_f32_pair_option relative_text_style_at_most(struct slice text);
// The least radius of `-exact-concentric`: zero, or the length of `max(<px length>,
// -exact-concentric)`, in either order.
struct f32_option relative_concentric(struct slice text);
// The px of `-exact-gap(<px length>)`: the room between two lines of a text.
struct f32_option relative_line_gap(struct slice text);
// The row's relative length when `value` is one, refused when the row admits no length or no
// negative one.
bool relative_of(enum generated_style_id id, const struct style_value *value, struct relative_unit_f32_pair_option *out, struct style_value_error *error);
struct f32_option relative_percent(const struct style_value *value);
// Dispatch a length by its final byte, after CSS whitespace. Viewport units share final bytes
// with cell and pixel lengths, so those try both parsers.
bool relative_prepare(enum generated_style_id id, const struct style_value *value, struct relative_unit_f32_pair_option_style_value_option_pair *out, struct style_value_error *error);
// What the row holds until the kernel resolves it: the length at CSS's initial font size and an
// unset viewport, in the form the row's codec reads as pixels.
struct style_value relative_provisional(enum generated_style_id id, const struct relative_unit_f32_pair *arg1);
struct style_value relative_pixels(enum generated_style_id id, float px);
// ---- kernel/style/src/style/roles.rs -----------------------------------------------------------

// The role a keyword names, in any ASCII case: CSS's system colours by their names, Exact's roles
// as `-exact-<role>` (LLP 1081 D2), WebKit's `-apple-system-*` names for those it has, and the
// web form a role is written as (`var(--exact-<role>, …)`), so canonical CSS reads back. An Exact
// role's bare name is not a colour.
struct u8_option roles_role(struct slice text);
// A role by id; `None` past the table. Every id `role`, the wire decoder and the schema give is
// inside it, and a host's report is checked (`is_known_reference`); another id names no role
// (never a wrapped-onto one), and its fallback is transparent.
const struct color_role *roles_role_of(uint8_t id);
// Whether a role is one of CSS's system colours (the web writes it as is).
bool roles_is_css_system(const struct color_role *role);
// The column this process shows (`set_column`).
enum roles_column roles_column(void);
// A role's light and dark values in a column (transparent for no role).
struct color_value roles_role_pair(uint8_t id, enum roles_column column);
// A role's fallback: its light and dark values in this process's column (transparent for no
// role).
struct color_value roles_role_fallback(uint8_t id);
// The colour a host reported for a reference under an appearance.
struct style_color_option roles_reported(struct color_value c, bool dark);
// Whether a role is the tint itself on an Apple platform (`@tint`, at full strength: on iOS
// `AccentColor`, a link and a button's text; on the Mac `AccentColor`), which resolves to the
// nearest `accent-color` a node or an ancestor sets, else the platform's (LLP 1116.001 D2; LLP
// 1115.000 D3.4 for the Mac), as UIKit's inherited `tintColor` does: iOS sets an authored accent
// as the view's tint, and the Mac's presenter reads the nearest one up the view chain. The web's
// own two are `web_accent`.
bool roles_follows_accent(uint8_t id, bool macos);
// Whether an `accent-color` around a role changes what it draws on Apple's platforms: the tint, a
// share of it, or the ink on it.
bool roles_takes_accent(uint8_t id, bool macos);
// Whether the browser draws a role in the accent: CSS's `AccentColor`, and `LinkText` (LLP
// 1115.000 D3.5); and an Exact role that is the tint on iOS (`-exact-link`, and `-exact-symbol`,
// D3.9: the web draws a symbol nobody tinted in its accent). Each reads the page's
// `--exact-accent` (LLP 1116.001 D2), else the browser's accent, or for a link what
// `reference_css` says. CSS's `ButtonText` is the tint on iOS and the browser's own keyword here.
bool roles_web_accent(const struct color_role *r);
// Whether a role is the app's tint (`@tint` on a platform: `AccentColor`, `Highlight`), which a
// host reports app-wide, one tint per process.
bool roles_is_tint_role(uint8_t id);
void roles_write_theme_property(struct builder *out, const struct color_role *role);
extern thread_local bool LIVE_PROPERTIES;
// A role an Apple platform draws in the view's tint (`AccentColor`, `LinkText`, `-exact-link`,
// `-exact-symbol`, `ButtonText`). Of these a theme may replace only `AccentColor`, which is the
// app's tint.
bool roles_tint(uint8_t id);
// The authored `accent-color` around what a painting host paints now (`authored_accent`).
extern thread_local struct color_value_option ROLES_AUTHORED;
// A painting host's scope: the nearest `accent-color` its node or an ancestor authored (the
// inherited row), which the roles the browser draws in the accent (`web_accent`: `AccentColor`,
// `LinkText`, `-exact-link`, `-exact-symbol`) resolve to while it lasts, as the web's
// `var(--exact-accent, AccentColor)` reads the nearest one. Restored when the scope ends.
//
// `accent-color="AccentColor"` keeps the one around, as css.rs leaves `--exact-accent` inherited
// for exactly that and Apple's tint stays the ancestor's; another role (`LinkText`) is the
// platform's colour, read with no scope (`painted_accent`).
//
// The scope holds a copy of a wide colour id, unmarked (LLP 1121 stage 4): it lasts only inside
// one paint call, and the id is the painted node's, which the kernel the host borrows to paint
// marks for that whole time.
struct accent_scope roles_authored_accent(struct color_value_option accent);
void accent_scope_drop(struct accent_scope *self);
// `c` under the scope's authored accent, when it is a role drawn in the accent; the accent itself
// is resolved with none around (the scope never holds such a role, `authored_accent`).
struct style_color_option roles_painted_accent(struct color_value c, bool dark);
// What a painting host resolves for `c` under the theme: a replaced role's colour, and for a tint
// role the theme's `AccentColor` (an authored accent is the host's to apply).
struct color_value_option roles_painted_override(struct color_value c);
// `AccentColor`'s id.
uint8_t roles_accent(void);
// What the theme replaces a role with, if it does.
struct color_value_option roles_overridden(uint8_t id);
// A `-exact-platform-color()` by id.
struct platform_color *roles_platform(uint16_t id);
// Whether a native name has the shape of one a host may look up: a class colour's name
// (`[a-z][A-Za-z0-9]*Color`), or an asset catalogue colour. The Apple host resolves only the
// documented class colours (`SystemColorNames.swift`); any other name shows the fallback there,
// as a name the OS lacks does.
bool roles_native_name_ok(struct slice name);
// `-exact-platform-color(<platform> <name>, …, <fallback>)` (LLP 1095 D3), interned. The fallback
// is a colour or a `light-dark()` pair, never a reference.
struct color_value_option roles_parse_platform(struct slice text);
// A reference's CSS for the browser and for canonical text: a CSS system colour as is; an Exact
// role as `var(--exact-<role>, <fallback>)`, which a page's sheet may define (WebKit's own
// dynamic colour) and which reads back as the role; a `-exact-platform-color()` as its web
// colour, else its fallback, and on the wire as itself. A role the browser draws in the accent
// (`web_accent`) is the page's `--exact-accent` for it, else the browser's, `var(--exact-accent,
// AccentColor)`, and its name on the wire; any other of them is that under its own name,
// `var(--exact-symbol, var(--exact-accent, AccentColor))`, a property no sheet defines, so it
// reads back as itself and not as `AccentColor`, which another platform resolves differently (the
// Mac's `linkColor` is not its accent, nor its symbols' colour). A link's last fallback is the
// neutral pair, because browsers choose their own accents for fills, and as text these can fall
// below WCAG AA's 4.5:1.
void roles_reference_css(struct builder *out, struct color_value c, enum color_text mode);
// What a host without the platform's colour, or with only sRGB, shows: a reference's fallback
// (LLP 1095 D1), a wide colour's sRGB clip.
struct color_value color_value_fallback(struct color_value self);
// ---- kernel/style/src/style/roles/session.rs ---------------------------------------------------

// The overridden role `id`'s colour, read in place.
struct color_value_option roles_find(struct roles *self, uint8_t id);
// Whether it overrides no role.
bool roles_is_empty(struct roles *self);
// The session whose roles resolve now: bound by a host around what it does for one session
// (`bind`), else the one the thread installed last (`install`) that still lives, then the one
// before.
extern thread_local struct roles *BOUND;
// The roles that resolve now (`BOUND`); none when no session is.
//
// Unbound while two sessions live on the thread, which one is meant is a guess: a host path that
// forgot to bind. Said once per call site, and a debug build asserts.
struct roles *session_bound(void);
// ---- kernel/style/src/style/scale.rs -----------------------------------------------------------

// radius.full's length, named once: larger than any box, so every host's corner-overlap clamp
// (CSS Backgrounds 3 §5.5) makes it half the box's smaller side, a pill; never `50%`, which is an
// ellipse.
#define RADIUS_FULL 9999.0
// The nine base names, in the table's order.
struct slice_list scale_names(void);
// The base row `name` names, exactly.
const struct scale_row *scale_row(struct slice name);
// Whether `name` is a base name.
bool scale_is_base(struct slice name);
// A row's cell in a column.
struct scale_cell scale_cell(const struct scale_row *row, enum metrics_column column);
// Base name `name`'s value in a column.
struct scale_value_option scale_of(struct slice name, enum metrics_column column);
// A value as the CSS text a row reads, as a token's length text is: `16px`, the terminal's `1ch`,
// radius.full's `RADIUS_FULL` in px.
struct slice scale_css(struct scale_value value);
// Base name `name`'s CSS text in this process's column.
struct slice_option scale_text(struct slice name);
// Whether `expr` names any base scale token.
bool scale_has_base(struct slice expr);
// The base names `expr` reads, each a whole word of it, in order, each once: a length token's
// expression over base names the design leaves unset (LLP 1121 D11, stage 12 B2), which the
// compiler writes with each operator spaced (`calc(space.md * 2 + 4px)`).
struct slice_list scale_named_in(struct slice expr);
// Each run of a name's or a number's characters in `text`.
struct slice_list scale_words(struct slice text);
// Whether `text` has white space outside any parentheses: a sum, which a product's operand must
// be grouped as.
bool scale_spaced(struct slice text);
// `expr` with each base name in it replaced by `base`'s text for it (one with white space outside
// parentheses grouped in them); `None` when `base` gives none for one.
struct slice_option scale_substitute_with(struct slice expr, struct slice_option (*base)(void *context, struct slice), void *context);
// `expr` with each base name in it replaced by its length in `column` (the terminal's in cells,
// `1ch`, which the kernel's `calc()` reads as px).
struct slice_option scale_substitute(struct slice expr, enum metrics_column column);
// A length's px as the kernel's `calc()` folds it (`calc(16px * 2)` is 32); `None` for a text
// that folds to no px.
struct f32_option scale_fold(struct slice text);
// Expression `expr`'s px in `column`: what that column's host reads.
struct f32_option scale_evaluate(struct slice expr, enum metrics_column column);
// A shadow's text with each length over base names folded to px (LLP 1121 stage 12 B3): split at
// white space and commas outside parentheses, an item naming a base is substituted through `base`
// (`substitute_with`) and folded by the kernel's `calc()` (`fold`) to `<px>px`, when it is a bare
// word or a `calc()`, `min()`, `max()` or `clamp()`; every other item (px, `inset`, any other
// function, a colour's) and every separator is kept byte for byte, so the row's codec reads the
// text as a literal's. `None` when `base` gives none for a base, or an item doesn't fold.
struct slice_option scale_fold_lengths(struct slice text, struct slice_option (*base)(void *context, struct slice), void *context);
// The table's columns, by the name a reader of the table keys it by (stage 10 D's `describe`,
// `resolve` and `explain`). `Column::Web` reads the neutral one (`cell`).
extern const struct slice_metrics_column_pair_list COLUMNS;
// ---- kernel/style/src/style/shadow.rs ----------------------------------------------------------

#if EXACT_WASM
extern thread_local struct closure_11_closure_12_pair_option SHADOW_LINKED;
#endif
// The row's parse, as every codec's: `None` for anything not drawn.
struct box_shadows_option box_shadows_parse(struct slice css);
// `none`, or up to `MAX_SHADOWS` shadows separated by commas, each `inset? <length>{2,4} <color>`
// in any order, lengths in `px` (unitless zero). Refused, by name: a missing colour (CSS's
// default is `currentcolor`, which LLP 1064 D1 refused and this keeps refusing).
bool box_shadows_check(struct slice css, struct box_shadows *out, struct slice *error);
// The shadows, the first painted on top.
struct box_shadow_list box_shadows_shadows(const struct box_shadows *self);
// The row's parse, as every codec's: `None` for anything not drawn.
struct text_shadow_option text_shadow_parse(struct slice css);
// `none`, or `<color>? <length>{2,3} <color>?` with lengths in `px` (unitless zero). Refused, by
// name: a list and a fourth length (text shadows have no spread).
bool text_shadow_check(struct slice css, struct text_shadow *out, struct slice *error);
// The shadow, or `None` for `none`.
const struct glyph_shadow *text_shadow_shadow(const struct text_shadow *self);
// ---- kernel/style/src/style/sides.rs -----------------------------------------------------------

extern const struct generated_style_id_list SIDES_PADDING;
// The shorthands' rows, in top, right, bottom, left order, and `border-radius`'s corners in
// top-left, top-right, bottom-right, bottom-left order, which CSS fills from fewer values the
// same way.
extern const struct generated_style_id_x4_x10 SIDES_FAMILIES;
// A shorthand's values, split where CSS splits them: at white space (CSS Syntax 3 §4.2: space,
// tab and the three newlines, never U+0085 or a no-break space) outside parentheses, so
// `light-dark(#fff, #000)` and `calc(50% - 4px)` are one value.
struct slice_list sides_values(struct slice text);
// Which of `count` values (one to four) row `index` takes. CSS: top; right = top; bottom = top;
// left = right.
size_t sides_pick(size_t count, size_t index);
// Whether `text` has a `/` outside parentheses: `border-radius`'s elliptical form (`10px / 20px`,
// `10px/20px`), which no row holds. One inside a function (`calc(10px / 2)`) is the function's.
bool sides_elliptical(struct slice text);
// ---- kernel/style/src/style/space.rs -----------------------------------------------------------

#if EXACT_WASM
extern thread_local struct closure_13_closure_14_pair_option SPACE_LINKED;
#endif
bool space_velocity(struct slice text, struct vec2 *out, struct style_value_error *error);
struct rotate_axis rotate_axis_default(void);
// CSS rotation as an axis and an angle in degrees. A keyword or numeric axis can appear on either
// side of the angle.
struct f32_x3_f32_pair_option space_rotate(struct slice text);
// The row's parse: the axis of a `rotate` value, or the axis alone (its wire form, `css()`). An
// axis along z is z: a `-z` one turns the angle the other way instead (`f32_row`), so the 2D path
// draws it.
struct rotate_axis_option rotate_axis_parse(struct slice css);
struct rotate_axis_option rotate_axis_grammar(struct slice css);
// `translate`'s x and y as `(lengths, percentages)`.
struct vec2_vec2_pair_option space_translate(struct slice text);
// `translate`'s z: its third length, 0 when it has two or fewer, validating x and y with the same
// reader as `translate`.
struct f32_option space_translate_z(struct slice text);
// `perspective`: `none` (0) or a nonnegative length in px.
struct f32_option space_perspective(struct slice text);
// `font-stretch` (CSS Fonts 4 §2.4) as a percentage of normal width: a nonnegative `<percentage>`
// or one of the nine keywords.
struct f32_option space_font_stretch(struct slice text);
// The `f32` rows that take CSS text or a range of their own (LLP 1077): `rotate`'s angle,
// `translate`'s z and `perspective` (D8), a symbol's value (D11), `-webkit-text-stroke`'s width
// (D7) and `font-stretch` (LLP 1019 D8). `None` for any other row, which the plain number parse
// takes.
struct f32_style_value_error_result_option space_f32_row(const struct style_value *value, enum generated_style_id style);
// ---- kernel/style/src/style/stroke.rs ----------------------------------------------------------

#if EXACT_WASM
extern thread_local bool (*STROKE_LINKED)(struct slice, struct f32_color_value_option_pair *out, struct slice *error);
#endif
// `<length> <color>?` in either order, the length in `px` (unitless zero); no colour is
// `currentcolor` (`None`).
bool stroke_parse(struct slice text, struct f32_color_value_option_pair *out, struct slice *error);
bool stroke_grammar(struct slice text, struct f32_color_value_option_pair *out, struct slice *error);
// ---- kernel/style/src/style/symbols.rs ---------------------------------------------------------

#if EXACT_WASM
extern thread_local struct symbol_palette_option (*SYMBOLS_LINKED)(struct slice);
#endif
// The row's parse: `none` or one to three colours.
struct symbol_palette_option symbol_palette_parse(struct slice css);
struct symbol_palette_option symbol_palette_grammar(struct slice css);
// ---- kernel/style/src/style/theme.rs -----------------------------------------------------------

// The kind the plan's `theme.kind` numbers; `None` for one this build does not know.
struct theme_kind_option theme_kind_of(uint8_t code);
extern thread_local struct style_style_theme_entry_list_option ENTRIES;
// Inside an entry's own parse: what it stands for names no entry.
extern thread_local bool INSIDE;
// The entries parses read since `take_named` last asked, by `name_bit`.
extern thread_local uint64_t THEME_NAMED;
// Inside `recorded`: the entries parses read, by name.
extern thread_local struct slice_list_option RECORD;
// `f`, and the entries its parses read, by name as the table has them (a role's spelling for an
// override read so): what an inspection shows, where `take_named`'s bits may stand for more than
// one name. What `take_named` would answer is left as it was.
struct style_table_slice_result_slice_list_pair theme_recorded_style_table_slice_result(bool (*f)(void *context, struct style_table *out, struct slice *error), void *context);
// `f`, and the entries its parses read, by name as the table has them (a role's spelling for an
// override read so): what an inspection shows, where `take_named`'s bits may stand for more than
// one name. What `take_named` would answer is left as it was.
struct unit_style_value_error_result_slice_list_pair theme_recorded_unit_style_value_error_result(bool (*f)(void *context, struct style_value_error *error), void *context);
// A table of colours from `(name, colour text, a role's spelling)`.
struct style_style_theme_entry_list theme_table(struct slice_slice_bool_triple_list entries);
// A table from `(name, text, a role's spelling, kind, whether it varies)`.
struct style_style_theme_entry_list theme_kinded(struct slice_slice_bool_theme_kind_bool_tuple_list entries);
// Whether a theme is bound, and `text` names one of its entries: a name exactly, a role's
// spelling without case.
bool theme_names(struct slice text);
// Whether a theme with any entry is bound.
bool theme_bound(void);
// Bind a plan's table while its styles are parsed.
struct theme_scope theme_bind(struct style_style_theme_entry_list table);
// `bind` a table built from `entries`, for a caller that binds once.
struct theme_scope theme_declarations(struct slice_slice_bool_triple_list entries);
void theme_scope_drop(struct theme_scope *self);
// Record that a parse read entry `name` (`take_named`, `recorded`).
void theme_note(struct slice name);
// The text entry `text` stands for in the bound theme, of any kind, its read not recorded: what a
// diagnostic quotes.
struct slice_option theme_declared(struct slice text);
// The text a length or number entry `text` names in the bound theme, and its kind (LLP 1121 D3,
// D7): a row's whole value naming one of a kind `takes` admits, exactly; the read recorded as a
// colour's is. A base name no entry defines reads the base scale's length in this process's
// column (`super::scale`), bound theme or none. `None` when it names none.
struct theme_kind_slice_pair_option theme_measure(struct slice text, bool (*takes)(void *context, enum theme_kind, bool), void *context);
// A row's whole value that is `calc()`, `min()`, `max()` or `clamp()` over length tokens
// (`calc(space-2 * -1)`, CSS's `calc(var(--space-2) * -1)`): each token's text in its place, read
// as a row naming it whole reads it (the read recorded), for the kernel's `calc()` to evaluate
// where it draws, so a `rem` token stays `rem`. `None` when it names no token.
struct slice_option theme_math(struct slice text, bool (*takes)(void *context, enum theme_kind, bool), void *context, uint8_t depth);
// `text`, a whole `calc()`, `min()`, `max()` or `clamp()`, with each name in it that `token`
// gives a text for replaced by that text, grouped in parentheses. A unit (`0.5rem`) and a
// function's name are no names. `None` when `text` is no such function or `token` gives nothing:
// the web target's writer of such a row reads it too.
struct slice_option theme_math_with(struct slice text, struct slice_option (*token)(void *context, struct slice), void *context);
// Whether row `id` may name a token of `kind` (LLP 1121 D3): a colour a row that holds a colour;
// a number the rows D3 lists; a length any other row but those that take only a number
// (`line-height` takes both); a shadow its own row. The row's codec still reads the value: a text
// style only as a font size.
bool theme_admits(enum theme_kind kind, enum generated_style_id id);
// Row `id`'s value with a length or number token it names replaced by the token's (LLP 1121 D7):
// a length's text, which the row's codec and the relative side table read as the literal's; a
// number's number. `None` when it names no such token, or one the row does not take (`admits`),
// and the value stands for the codec to read or refuse.
struct style_value_option theme_measured(enum generated_style_id id, const struct style_value *value);
// `parse` of the colour text a theme name stands for, in the bound theme; `None` when `text`
// names no entry. A role's spelling matches as roles do, without case. The entry's own text is
// parsed with the theme unbound, so a plan cannot make a name stand for itself.
struct color_value_option_option theme_resolved(struct slice text, struct color_value_option (*parse)(void *context, struct slice), void *context);
// ---- kernel/style/src/style/theme/typeface.rs --------------------------------------------------

// A type value's parts, as the crate writes it (`Type::css`): the style and the weight before the
// size, the line height after a `/`, the family the rest. `None` for a text that is no type
// value.
struct type_parts_option typeface_parts(struct slice text);
// The rows a type token may write, and a family token's.
bool typeface_admits_type(enum generated_style_id id);
// Row `id`'s part of type entry `value`; `None` when it writes none.
struct style_value_option typeface_part(enum generated_style_id id, struct slice value);
// A bound family's stack id, `#12`, as `font-family` holds it.
struct style_value_option theme_typeface_family(struct slice value);
// A type or family token's value as a bound table holds it: its family's text replaced by the
// stack `stack` gives it (`#12`). `None` when the family names no stack the plan has, or the text
// is no type value.
struct slice_option typeface_entry(enum theme_kind kind, struct slice value, struct u16_option (*stack)(void *context, struct slice), void *context);
// The generic families a plan's stack names as such, not as a family.
extern const struct slice_list GENERICS;
// A family stack's members, split at the commas outside quotes: each a family (`true`) or a
// generic family by its name. A member is generic only unquoted, as the compiler reads it
// (`-apple-system` is `system-ui`); a quoted one, or any other name, is a family.
struct bool_slice_pair_list typeface_family_members(struct slice text);
struct bool_slice_pair_list typeface_members(struct slice text);
// A family stack's text as a key (`family_key`), by its members (`family_members`).
struct slice typeface_family_key_of(struct slice text);
// A family stack's members as a key, each a family (`true`) or a generic family by its name: a
// family's name quoted, each lower-cased (its spaces as written: `"A  B"` is not `"A B"`), joined
// by `,` (a plan's stacks are matched by it).
struct slice typeface_family_key(struct bool_slice_pair_list members);
// ---- kernel/style/src/style/viewport.rs --------------------------------------------------------

// Every supported unit, in wire order (kinds 14–23).
extern const struct viewport_unit_list VIEWPORT_UNIT_ALL;
// The CSS suffix.
struct slice viewport_unit_name(enum viewport_unit self);
// The viewport's length in points. Native windows have no browser chrome.
float viewport_unit_basis(enum viewport_unit self, const struct env_env *env);
struct dimension_option viewport_parse(struct slice text);
// ---- kernel/style/src/style/wide.rs ------------------------------------------------------------

// The half an appearance uses.
struct wide wide_value_half(const struct wide_value *self, bool dark);
// The 8-bit sRGB clip.
struct color_value wide_value_fallback(const struct wide_value *self);
// Whether this host shows only some colours; then it shows no profile's colour either (LLP 1100
// D10).
bool wide_limited(void);
// Bounds colours a data source writes at run time.
enum : size_t { WIDE_CAP = 4096 };
// An interned wide colour by id; `None` for an id whose slot was swept and reused (a stale id).
struct wide_value *wide(uint16_t id);
// A legacy colour that is its bytes, as written.
struct wide wide_bytes(struct rgba8 c);
// Write `#rrggbbaa`, as a legacy half is written back.
void wide_write_hex(struct builder *out, struct rgba8 c);
struct parsed_half_option parsed_half_parse(struct slice text, bool as_written);
struct wide parsed_half_wide(const struct parsed_half *self);
void parsed_half_write_css(const struct parsed_half *self, struct slice raw, struct builder *out);
// A legacy colour, alone or in `light-dark()`, whose bytes are not all a gradient's interpolation
// reads (CSS Color 4 §12): an `rgb()`, `hsl()` or `hwb()` with a `none`, a fraction of a byte, or
// hsl or hwb components (a gray's written hue), interned as written. `None` for any other, which
// its bytes give exactly.
struct color_value_option wide_parse_written(struct slice text);
// A colour whose space or missing components must survive style readback.
struct color_value_option wide_parse_wide(struct slice text);
// What `parse_wide` interns, or with `legacy`, what `parse_written` does.
struct color_value_option wide_intern(struct slice text, bool legacy);
// ---- kernel/style/src/style/wide/reclaim.rs ----------------------------------------------------

struct slice text_key_borrow(const struct text_key *self);
bool text_key_equal(const struct text_key *self, const struct text_key *other);
// A slot interned within this many interns is never swept: an id still in flight to its holder,
// from a thread whose batches are not tracked.
enum : uint64_t { GRACE = 1024 };
// The most interns an open batch protects: three quarters of the table, more distinct colours
// than any one commit parses.
enum : uint64_t { RECLAIM_SPAN = 3072 };
extern thread_local struct registry_option RECLAIM_TABLE;
bool reclaim_table(struct reclaim_table **out);
uint16_t reclaim_id(uint16_t slot, uint8_t generation);
struct wide_value *reclaim_table_get(const struct reclaim_table *self, uint16_t id);
size_t reclaim_table_available(const struct reclaim_table *self);
void reclaim_table_mint(struct reclaim_table *self, uint16_t slot);
void reclaim_table_tick(struct reclaim_table *self);
// Intern by canonical text, allocating `WideValue` only on a miss.
struct u16_option reclaim_table_intern_by(struct reclaim_table *self, struct slice text, struct wide_value (*make)(void *context, struct slice), void *context);
// Free every slot no holder's mark holds, not interned since the oldest open batch began, and not
// within the last `GRACE` interns. With no holder registered (a compiler, a tool), nothing is
// swept: an id there may be in use where nothing marks it.
void reclaim_table_sweep(struct reclaim_table *self);
// A new colour refused, every slot held: counted for the caller to report (a live edit's build
// answers `unsupported`), and journaled once until the table admits a new colour again.
void reclaim_table_refuse(struct reclaim_table *self, struct slice text);
struct wide_mark wide_mark_default(void);
bool wide_mark_has(const struct wide_mark *self, uint16_t slot);
// Add `other`'s slots.
void wide_mark_union(struct wide_mark *self, const struct wide_mark *other);
void holder_drop(struct holder *self);
struct keep keep_clone(const struct keep *self);
bool keep_equal(const struct keep *self, const struct keep *arg1);
// A stale id read: a holder the marker missed.
void reclaim_stale(uint16_t id);
// ---- kernel/style/src/style_tree/index.rs ------------------------------------------------------

enum : uint32_t { INDEX_ABSENT = 4294967295u };
// ---- kernel/style/src/svg/filter.rs ------------------------------------------------------------

// A number or percentage argument; `None` when absent.
struct f32_option_option filter_amount(struct slice arg);
// A length in px (a unitless zero admitted), its unit in any case.
struct f32_option filter_px(struct slice t);
// An angle in degrees (`deg`, `rad`, `grad`, `turn`, in any case; a unitless zero).
struct f32_option filter_angle(struct slice t);
// CSS's grammar: `none`, or functions separated by white space. On the web, once linked
// (`crate::style::link_effects`).
struct filter_list_option filter_list_parse(struct slice css);
// `Self::parse`'s grammar.
struct filter_list_option filter_list_grammar(struct slice css);
// ---- kernel/style/src/svg/length.rs ------------------------------------------------------------

// Attribute-only lengths covered by LLP 1055.000 D4 and D11. CSS geometry, filter primitives,
// `offset` and `orient` have other grammars.
struct attribute_length_option attribute_length_of(enum generated_prop_id prop);
// Zero user units.
extern const struct length_length LENGTH_LENGTH_ZERO;
// Absolute unit spellings and their scales in user units.
extern const struct slice_f64_pair_list LENGTH_LENGTH_ABSOLUTE_UNITS;
// A number with an optional unit: none or `px` (user units), `in`, `cm`, `mm`, `Q`, `pt`, `pc`,
// or `%`. `None` for anything else (`em`, `ex`, the viewport units are refused until a consumer
// needs them).
struct length_length_option length_length_parse(struct slice text);
// As a kernel dimension (percent kept as authored, 0–100).
struct dimension length_length_dimension(struct length_length self);
// The number before a unit or `%`, which follows it with no space between (CSS Values 4 §6,
// dimensions and percentages). `Length::parse` trims the whole text first.
struct f32_option length_number(struct slice t);
// ---- kernel/style/src/svg/mod.rs ---------------------------------------------------------------

// `stop-color`'s and `flood-color`'s initial value, SVG's own. `fill`'s was this too; unsaid it
// is `currentcolor` now (LLP 1115.000 D3.8).
extern const struct paint PAINT_BLACK;
// `lighting-color`'s initial value.
extern const struct paint PAINT_WHITE;
// CSS's grammar for the subset.
struct paint_option paint_parse(struct slice css);
struct paint_option paint_parse_non_url(struct slice t);
struct paint_order paint_order_default(void);
// `normal`, or up to three distinct keywords; the rest follow in their normal order.
struct paint_order_option paint_order_parse(struct slice css);
// `none` or `url(#id)`.
struct marker_ref_option marker_ref_parse(struct slice css);
// Most entries a list may carry.
enum : size_t { DASH_ARRAY_MAX = 64 };
// CSS's grammar: `none`, or numbers (optionally `px`) separated by commas and/or whitespace.
struct dash_array_option dash_array_parse(struct slice css);
// ---- kernel/style/src/svg/transform.rs ---------------------------------------------------------

struct transform_origin transform_origin_default(void);
// The UA's origin for SVG elements.
extern const struct transform_origin TRANSFORM_ORIGIN_SVG;
// `left`/`center`/`right`, `top`/`center`/`bottom`, lengths and percentages; one value sets x (or
// y for `top`/`bottom`), the other centres. Keywords may come in either order.
struct transform_origin_option transform_origin_parse(struct slice css);
// Whether it is the centre, CSS's initial value for a box.
bool transform_origin_centred(const struct transform_origin *self);
// ---- kernel/style/src/timeline.rs --------------------------------------------------------------

extern thread_local struct timeline_grammar_option TIMELINE_LINKED;
// Link the rows' grammar into this artifact.
void timeline_link(void);
struct slice_option timeline_dashed(struct slice token);
// `none`, or a `<dashed-ident>` and an optional axis; `None` also while the grammar is unlinked
// (`link`).
struct drag_timeline_option drag_timeline_parse(struct slice css);
struct drag_timeline_option drag_timeline_parse_text(struct slice css);
// `auto`, a `<dashed-ident>` or `-exact-clock(<ident>)`; `None` also while unlinked.
struct animation_timeline_option animation_timeline_parse(struct slice css);
struct animation_timeline_option animation_timeline_parse_text(struct slice css);
// The named timeline's `<dashed-ident>`, which the lookup resolves.
struct slice_option animation_timeline_name(const struct animation_timeline *self);
// The anonymous timeline, `scroll()` or `view()`.
struct anonymous_option animation_timeline_anonymous(const struct animation_timeline *self);
// The clock timeline's name.
struct slice_option animation_timeline_clock(const struct animation_timeline *self);
// `none`, `all`, or a comma-separated list of `<dashed-ident>`s; `None` also while unlinked.
struct timeline_scope_option timeline_scope_parse(struct slice css);
struct timeline_scope_option timeline_scope_parse_text(struct slice css);
// ---- kernel/style/src/timeline/range.rs --------------------------------------------------------

struct range_offset_option range_offset_parse(struct slice token);
void range_offset_write(struct range_offset self, struct builder *out);
extern const struct slice_range_name_pair_list RANGE_NAME_NAMES;
struct range_name_option range_name_parse(struct slice token);
// `normal` at the start: the timeline's own start.
extern const struct range_edge RANGE_EDGE_START;
// `normal` at the end: the timeline's own end.
extern const struct range_edge RANGE_EDGE_END;
// `normal`, or one or two ends, each `normal`, a `<length-percentage>` or a range name with an
// optional `<length-percentage>` (0% at the start, 100% at the end); a lone named start ends at
// its range's 100%. Equal ends select a step at that offset. Returns `None` while unlinked.
struct animation_range_option animation_range_parse(struct slice css);
struct animation_range_option animation_range_parse_text(struct slice css);
// ---- kernel/style/src/timeline/scroll.rs -------------------------------------------------------

// `none` or a `<dashed-ident>`; `None` also while unlinked.
struct timeline_name_option timeline_name_parse(struct slice css);
struct timeline_name_option timeline_name_parse_text(struct slice css);
// One or two of `auto` and a length or percentage; `None` also while unlinked.
struct view_timeline_inset_option view_timeline_inset_parse(struct slice css);
struct view_timeline_inset_option view_timeline_inset_parse_text(struct slice css);
// The declaration's value: one value when both sides are the same.
struct slice view_timeline_inset_css(const struct view_timeline_inset *self);
// `scroll(…)` or `view(…)`, either argument order, case-insensitive.
struct anonymous_option anonymous_parse(struct slice css);
// The function as CSS serializes it: its arguments in order, the defaults left out.
struct slice anonymous_css(const struct anonymous *self);
// Whether `axis` reads the horizontal offset. Exact lays out in a horizontal writing mode, where
// the inline axis is `x`.
bool scroll_reads_x(enum timeline_axis axis);
// ---- kernel/style/src/wire/codec.rs ------------------------------------------------------------

// Bound on any string field on the wire.
enum : uint32_t { CODEC_MAX_STRING_BYTES = 16777216 };
// CSS `filter`, after a path's `d`.
enum : uint8_t { FILTER = 30 };
// CSS `transform`, after `filter`. A keyframe's value has the same code.
enum : uint8_t { CODEC_TRANSFORM = 31 };
// Start at the first byte.
struct codec_reader codec_reader_new(struct u8_list bytes);
// An empty buffer.
struct codec_writer codec_writer_new(void);
// Bytes written so far.
size_t codec_writer_len(const struct codec_writer *self);
// The bytes.
struct u8_list codec_writer_as_slice(const struct codec_writer *self);
// Forget the bytes, keeping the buffer.
void codec_writer_clear(struct codec_writer *self);
// Append raw bytes.
void codec_writer_bytes(struct codec_writer *self, struct u8_list b);
// Append a byte.
void codec_writer_u8(struct codec_writer *self, uint8_t v);
// Append a `u16`.
void codec_writer_u16(struct codec_writer *self, uint16_t v);
// Append a `u32`.
void codec_writer_u32(struct codec_writer *self, uint32_t v);
// Append a `u64`.
void codec_writer_u64(struct codec_writer *self, uint64_t v);
// Append an `f64`.
void codec_writer_f64(struct codec_writer *self, double v);
// Append a length-prefixed string.
void codec_writer_string(struct codec_writer *self, struct slice s);
#endif
