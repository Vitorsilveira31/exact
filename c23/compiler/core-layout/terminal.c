// engine/core-layout/src/terminal.rs
#include "core-layout.h"

enum : int32_t { COL_RAW = 8 * 64, ROW_RAW = 16 * 64 };
static const float COL_PX = 8.0f;

// terminal.rs:24-36
static double terminal_round_half_away(double x) {
    double mag = fabs(x);
    if (!isfinite(x) || mag >= 4503599627370496.0)
        return x;
    double trunc = (double)(uint64_t)mag;
    double rounded = trunc + (double)(mag - trunc >= 0.5);
    return signbit(x) ? -rounded : rounded;
}

// terminal.rs:38-64
static struct value_style_value terminal_snap_cell(struct value_style_value value, float cell_px,
                                                   int32_t cell_raw) {
    if (value.kind == VALUE_STYLE_VALUE_LENGTH) {
        if (value.length == 0)
            return (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 0};
        double cells = terminal_round_half_away((double)value.length / (double)cell_raw);
        int64_t snapped = (int64_t)cells * cell_raw;
        int64_t clamped = snapped < INT32_MIN ? INT32_MIN : snapped > INT32_MAX ? INT32_MAX : snapped;
        return (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = (int32_t)clamped};
    }
    if (value.kind == VALUE_STYLE_VALUE_POINTS) {
        float px = bits_float(value.points);
        if (px == 0.0f || !isfinite(px))
            return value;
        float snapped = (float)terminal_round_half_away((double)px / (double)cell_px) * cell_px;
        return (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS, .points = float_bits(snapped)};
    }
    return value;
}

// terminal.rs:71-99
static struct computed_style terminal_quantize_style(const struct computed_style *style) {
    struct computed_style out = computed_style_clone(style);
    out.border_box = true;
    struct f32_x4 painted = computed_style_painted_border(style);
    int32_t uniform = 0;
    struct i32_option length = {};
    struct core_fault fault = {};
    if (value_style_value_length(style->border, 0, &length, &fault) && length.some)
        uniform = length.value > 0 ? length.value : 0;
    // Clear uniform border so per-side quantized widths govern each edge cleanly.
    out.border = (struct value_style_value){.kind = VALUE_STYLE_VALUE_LENGTH, .length = 0};
    for (int side = 0; side < 4; side++) {
        bool row = side == 0 || side == 2;
        float px = row ? ROW_PX : COL_PX;
        int32_t raw = row ? ROW_RAW : COL_RAW;
        if (uniform > 0 || painted.at[side] > 0.0f) {
            if (out.border_style.at[side] == 0)
                out.border_style.at[side] = 1;
            out.border_width.at[side] = float_bits(px);
        } else {
            out.border_width.at[side] = float_bits(0.0f);
        }
        out.padding.at[side] = terminal_snap_cell(out.padding.at[side], px, raw);
        out.margin.at[side] = terminal_snap_cell(out.margin.at[side], px, raw);
    }
    // Gap: [row_gap, column_gap].
    out.gap.at[0] = terminal_snap_cell(out.gap.at[0], ROW_PX, ROW_RAW);
    out.gap.at[1] = terminal_snap_cell(out.gap.at[1], COL_PX, COL_RAW);
    return out;
}

// terminal.rs:103-117
static enum layout_kind terminal_kind(enum layout_kind kind) {
    switch (kind) {
    case LAYOUT_KIND_BUTTON:
    case LAYOUT_KIND_IMAGE:
    case LAYOUT_KIND_DIALOG:
    case LAYOUT_KIND_POPOVER:
    case LAYOUT_KIND_WEB_VIEW:
    case LAYOUT_KIND_VIDEO:
    case LAYOUT_KIND_NATIVE_VIEW:
    case LAYOUT_KIND_CANVAS:
    case LAYOUT_KIND_SVG:
        return LAYOUT_KIND_CONTAINER;
    default:
        return layout_kind_is_form_control(kind) ? LAYOUT_KIND_CONTAINER : kind;
    }
}

static struct core_layout_driver *terminal_core(void *self) {
    return &((struct terminal_layout_driver *)self)->value;
}

// terminal.rs:151-202, the methods of `impl LayoutDriver for TerminalLayoutDriver`, with the
// forwarded ones calling the same method of the wrapped `CoreLayoutDriver`.

#if EXACT_LAYOUT_DIAGNOSTICS
static struct slot_id_size_i32_i32_tuple_list terminal_inset_changes(void *self) {
    (void)self;
    return (struct slot_id_size_i32_i32_tuple_list){};
}
#endif

static struct slot_id_core_fault_slice_triple_option terminal_refused(void *self) {
    (void)self;
    return (struct slot_id_core_fault_slice_triple_option){};
}

static struct pending_step terminal_retire(void *self) {
    return core_layout_driver_layout_driver_retire(terminal_core(self));
}

static void terminal_set_text_source(void *self, const struct text_source *source) {
    core_layout_driver_set_text_source(terminal_core(self), source);
}

static void terminal_settle(void *self) {
    core_layout_driver_settle(terminal_core(self));
}

static void terminal_begin(void *self) {
    core_layout_driver_begin(terminal_core(self));
}

static bool terminal_commit(void *self) {
    return core_layout_driver_commit(terminal_core(self));
}

static struct u64_option terminal_rollback(void *self) {
    return core_layout_driver_rollback(terminal_core(self));
}

static bool terminal_mount(void *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind,
                           const struct computed_style *style, struct slice text,
                           struct constraints_option root_space, bool *out, struct core_fault *error) {
    struct computed_style quantized = terminal_quantize_style(style);
    return core_layout_driver_mount(terminal_core(self), id, parent, terminal_kind(kind), &quantized, text,
                                    root_space, out, error);
}

static bool terminal_unmount(void *self, struct slot_id id, bool *out, struct core_fault *error) {
    return core_layout_driver_unmount(terminal_core(self), id, out, error);
}

static bool terminal_place_before(void *self, struct slot_id id, struct slot_id parent,
                                  struct slot_id_option before, struct core_fault *error) {
    return core_layout_driver_place_before(terminal_core(self), id, parent, before, error);
}

static bool terminal_set_style(void *self, struct slot_id id, const struct computed_style *style,
                               struct core_fault *error) {
    struct computed_style quantized = terminal_quantize_style(style);
    return core_layout_driver_set_style(terminal_core(self), id, &quantized, error);
}

// The trait's default: `set_style` (quantized here), and nothing retained.
static bool terminal_set_and_retain_style(void *self, struct slot_id id, const struct computed_style *style,
                                          struct computed_style **out, struct core_fault *error) {
    if (!terminal_set_style(self, id, style, error))
        return false;
    *out = nullptr;
    return true;
}

static bool terminal_set_text(void *self, struct slot_id id, struct slice text, bool *out,
                              struct core_fault *error) {
    return core_layout_driver_set_text(terminal_core(self), id, text, out, error);
}

// The trait's default: `Ok(false)`.
static bool terminal_set_markdown(void *self, struct slot_id id, bool enabled, bool *out,
                                  struct core_fault *error) {
    (void)self;
    (void)id;
    (void)enabled;
    (void)error;
    *out = false;
    return true;
}

static bool terminal_set_text_runs(void *self, struct slot_id id, struct owned_text_run_list_option runs,
                                   struct core_fault *error) {
    return core_layout_driver_set_text_runs(terminal_core(self), id, runs, error);
}

static bool terminal_set_kind(void *self, struct slot_id id, enum layout_kind kind,
                              struct core_fault *error) {
    return core_layout_driver_set_kind(terminal_core(self), id, terminal_kind(kind), error);
}

// The trait's default: `Ok(false)`.
static bool terminal_set_button_symbol(void *self, struct slot_id id, struct slice source, bool *out,
                                       struct core_fault *error) {
    (void)self;
    (void)id;
    (void)source;
    (void)error;
    *out = false;
    return true;
}

static bool terminal_set_intrinsic_size(void *self, struct slot_id id, struct f32_f32_pair_option size,
                                        struct core_fault *error) {
    return core_layout_driver_set_intrinsic_size(terminal_core(self), id, size, error);
}

static bool terminal_set_native_baseline(void *self, struct slot_id id, struct f32_option baseline,
                                         struct core_fault *error) {
    return core_layout_driver_set_native_baseline(terminal_core(self), id, baseline, error);
}

static bool terminal_set_text_reservation(void *self, struct slot_id id, struct slice_option reservation,
                                          struct core_fault *error) {
    return core_layout_driver_set_text_reservation(terminal_core(self), id, reservation, error);
}

static bool terminal_set_table_span(void *self, struct slot_id id, bool row, struct u32_option span,
                                    struct core_fault *error) {
    return core_layout_driver_set_table_span(terminal_core(self), id, row, span, error);
}

// The trait's default: `None`.
static struct slot_id_view_regions_map_option terminal_view_regions(void *self) {
    (void)self;
    return (struct slot_id_view_regions_map_option){};
}

// The trait's default: nothing.
static void terminal_set_view_regions(void *self, struct slot_id id, struct view_report report) {
    (void)self;
    (void)id;
    (void)report;
}

// The trait's default: no padding and no matching limit.
static struct i32_x4_i32_option_x4_pair terminal_scroll_padding(void *self, struct slot_id id) {
    (void)self;
    (void)id;
    return (struct i32_x4_i32_option_x4_pair){};
}

static bool terminal_set_root_font(void *self, struct body_font body, bool *out, struct core_fault *error) {
    return core_layout_driver_set_root_font(terminal_core(self), body, out, error);
}

static bool terminal_set_insets(void *self, struct i32_x4 values, struct core_fault *error) {
    return core_layout_driver_set_insets(terminal_core(self), values, error);
}

static bool terminal_set_env(void *self, const struct env_layout_env *env, struct core_fault *error) {
    return core_layout_driver_set_env(terminal_core(self), env, error);
}

static void terminal_set_owner(void *self, struct slot_id id, struct owner_block_option owner,
                               struct i32_i32_option_pair_option container) {
    core_layout_driver_set_owner(terminal_core(self), id, owner, container);
}

static bool terminal_set_covered(void *self, struct slot_id id, bool covered, struct core_fault *error) {
    return core_layout_driver_set_covered(terminal_core(self), id, covered, error);
}

static bool terminal_set_aside(void *self, struct slot_id page, bool aside, struct core_fault *error) {
    return core_layout_driver_set_aside(terminal_core(self), page, aside, error);
}

// The trait's default: nothing.
static void terminal_set_native_button_sizing(void *self, bool enabled) {
    (void)self;
    (void)enabled;
}

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
// The trait's default: nothing.
static void terminal_remeasure_text(void *self) {
    (void)self;
}
#endif

static bool terminal_constrain_root(void *self, struct slot_id id, struct constraints space,
                                    struct core_fault *error) {
    return core_layout_driver_constrain_root(terminal_core(self), id, space, error);
}

static bool terminal_flush(void *self, const struct text_source *text,
                           bool (*emit)(void *context, struct layout_delta, struct core_fault *error),
                           void *emit_context, struct driver_stats *out, struct core_fault *error) {
    return core_layout_driver_flush(terminal_core(self), text, emit, emit_context, out, error);
}

static bool terminal_flush_sync(void *self, const struct text_source *text,
                                bool (*emit)(void *context, struct layout_delta, struct core_fault *error),
                                void *emit_context, struct driver_stats *out, struct core_fault *error) {
    return core_layout_driver_flush_sync(terminal_core(self), text, emit, emit_context, out, error);
}

// The trait's default: `None`.
static struct slice_option terminal_glyph_lines(void *self, struct slot_id id) {
    (void)self;
    (void)id;
    return (struct slice_option){};
}

static struct slice_option terminal_glyph_lines_styled(void *self, struct slot_id id,
                                                       uint8_t default_decorations) {
    (void)default_decorations;
    return terminal_glyph_lines(self, id);
}

// The trait's default: nothing.
static void terminal_set_env_revision(void *self, uint64_t rev) {
    (void)self;
    (void)rev;
}

// The trait's default: `None`.
static struct i32_option terminal_tight_text_width(void *self, struct slot_id id, int32_t max_width,
                                                   int32_t precision) {
    (void)self;
    (void)id;
    (void)max_width;
    (void)precision;
    return (struct i32_option){};
}

// terminal.rs:123-127
struct layout_driver *terminal_driver_terminal(void) {
    struct core_layout_driver value = drivers_measured(layout_flex_measured_flex_factory);
    value.terminal_tables = true;
    struct terminal_layout_driver *terminal = BOX(((struct terminal_layout_driver){value}));
    struct layout_driver driver = {
        .self = terminal,
        .kind = ANY_TERMINAL_LAYOUT_DRIVER,
#if EXACT_LAYOUT_DIAGNOSTICS
        .inset_changes = terminal_inset_changes,
#endif
        .refused = terminal_refused,
        .retire = terminal_retire,
        .set_text_source = terminal_set_text_source,
        .settle = terminal_settle,
        .begin = terminal_begin,
        .commit = terminal_commit,
        .rollback = terminal_rollback,
        .mount = terminal_mount,
        .unmount = terminal_unmount,
        .place_before = terminal_place_before,
        .set_style = terminal_set_style,
        .set_and_retain_style = terminal_set_and_retain_style,
        .set_text = terminal_set_text,
        .set_markdown = terminal_set_markdown,
        .set_text_runs = terminal_set_text_runs,
        .set_kind = terminal_set_kind,
        .set_button_symbol = terminal_set_button_symbol,
        .set_intrinsic_size = terminal_set_intrinsic_size,
        .set_native_baseline = terminal_set_native_baseline,
        .set_text_reservation = terminal_set_text_reservation,
        .set_table_span = terminal_set_table_span,
        .view_regions = terminal_view_regions,
        .set_view_regions = terminal_set_view_regions,
        .scroll_padding = terminal_scroll_padding,
        .set_root_font = terminal_set_root_font,
        .set_insets = terminal_set_insets,
        .set_env = terminal_set_env,
        .set_owner = terminal_set_owner,
        .set_covered = terminal_set_covered,
        .set_aside = terminal_set_aside,
        .set_native_button_sizing = terminal_set_native_button_sizing,
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
        .remeasure_text = terminal_remeasure_text,
#endif
        .constrain_root = terminal_constrain_root,
        .flush = terminal_flush,
        .flush_sync = terminal_flush_sync,
        .glyph_lines = terminal_glyph_lines,
        .glyph_lines_styled = terminal_glyph_lines_styled,
        .set_env_revision = terminal_set_env_revision,
        .tight_text_width = terminal_tight_text_width,
    };
    return BOX(driver);
}

// terminal.rs:130-136
bool terminal_with_typography(struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    if (driver->kind != ANY_TERMINAL_LAYOUT_DRIVER) {
        *error = TEXT("terminal typography requires the terminal layout driver");
        return false;
    }
    struct terminal_layout_driver *terminal = driver->self;
    // leaf.rs enable_typography, applied in place: the driver is the same box after it.
    terminal->value.typography = leaf_typographic;
    *out = driver;
    return true;
}

// terminal.rs:139-149
bool terminal_install_grid_templates(struct layout_driver *driver,
                                     struct u32_templates_track_list_map templates,
                                     struct layout_driver **out, struct slice *error) {
    if (driver->kind != ANY_TERMINAL_LAYOUT_DRIVER) {
        *error = TEXT("terminal grid templates require the terminal layout driver");
        return false;
    }
    struct terminal_layout_driver *terminal = driver->self;
    // The driver is consumed by with_tracks, so its value is replaced in place.
    terminal->value = core_layout_driver_with_tracks(terminal->value, templates);
    *out = driver;
    return true;
}
