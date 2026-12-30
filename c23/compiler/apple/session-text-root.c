// engine/core-layout/src/text_root.rs. A literal root occupies the viewport width.
// Its one measured label is the whole layout.
#include "session-product.h"

#if EXACT_TEXT_ROOT
struct root_label {
    struct slot_id id;
    struct driver_text text;
    struct font_size font;
    int32_t width;
    bool dirty, published;
    struct layout_delta last;
};

struct literal_root {
    struct root_label *label, *before;
    struct text_edit_option edit;
    bool grid;
};

static void set_source(void *self, const struct text_source *source) {
    struct literal_root *root = self;
    root->grid = text_source_uses_default_grid(source);
}

static void begin(void *self) {
    struct literal_root *root = self;
    root->before = root->label ? BOX(*root->label) : nullptr;
}

static bool commit(void *self) {
    struct literal_root *root = self;
    root->before = nullptr;
    return true;
}

static struct u64_option rollback(void *self) {
    struct literal_root *root = self;
    root->edit = (struct text_edit_option){};
    root->label = TAKE(&root->before);
    return (struct u64_option){true, 1};
}

static bool invalid(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

static bool mount(void *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind,
                  const struct computed_style *style, struct slice text, struct constraints_option space,
                  bool *out, struct core_fault *error) {
    struct literal_root *root = self;
    if (parent.some || kind != LAYOUT_KIND_TEXT || root->label)
        return invalid(error);
    struct driver_text_option_option value = {};
    TRY(text_edit_poll(&root->edit, TEXT("mount"), id, text, nullptr, root->grid, &value, error));
    if (!value.some) {
        *out = false;
        return true;
    }
    if (!value.value.some || !space.some)
        return invalid(error);
    root->label = BOX((struct root_label){
        .id = id,
        .text = value.value.value,
        .font = points_font_size(kind, style),
        .width = space.value.width,
        .dirty = true,
    });
    *out = true;
    return true;
}

static bool current(struct literal_root *root, struct slot_id id, struct core_fault *error) {
    if (root->label && slot_id_equal(root->label->id, id))
        return true;
    *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
    return false;
}

static bool unmount(void *self, struct slot_id id, bool *out, struct core_fault *error) {
    struct literal_root *root = self;
    TRY(current(root, id, error));
    root->label = nullptr;
    *out = true;
    return true;
}

static bool place_before(void *, struct slot_id, struct slot_id, struct slot_id_option,
                         struct core_fault *error) {
    return invalid(error);
}

static bool set_kind(void *, struct slot_id, enum layout_kind, struct core_fault *error) {
    return invalid(error);
}

static bool set_text(void *, struct slot_id, struct slice, bool *, struct core_fault *error) {
    return invalid(error);
}

static bool set_style(void *self, struct slot_id id, const struct computed_style *style,
                      struct core_fault *error) {
    struct literal_root *root = self;
    TRY(current(root, id, error));
    struct font_size next = points_font_size(LAYOUT_KIND_TEXT, style);
    root->label->dirty |= !font_size_equal(root->label->font, next);
    root->label->font = next;
    return true;
}

static bool set_and_retain_style(void *self, struct slot_id id, const struct computed_style *style,
                                 struct computed_style **retained, struct core_fault *error) {
    TRY(set_style(self, id, style, error));
    *retained = nullptr;
    return true;
}

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
static void remeasure(void *self) {
    struct literal_root *root = self;
    if (root->label)
        root->label->dirty = true;
}
#endif

static bool constrain_root(void *self, struct slot_id id, struct constraints space, struct core_fault *error) {
    struct literal_root *root = self;
    TRY(current(root, id, error));
    root->label->dirty |= root->label->width != space.width;
    root->label->width = space.width;
    return true;
}

static bool no_reservation(void *, struct i32_i32_pair_option *out, enum leaf_failure *) {
    *out = (struct i32_i32_pair_option){};
    return true;
}

static bool flush(void *self, const struct text_source *source,
                  bool (*emit)(void *, struct layout_delta, struct core_fault *), void *context,
                  struct driver_stats *out, struct core_fault *error) {
    struct literal_root *root = self;
    struct root_label *label = root->label;
    if (!label || !label->dirty) {
        *out = (struct driver_stats){};
        return true;
    }
    struct measure_font font = {.size = label->font};
    struct measurement m = {};
    enum leaf_failure failure;
    if (!leaf_text_at_width(&label->text, source, font, label->width, no_reservation, nullptr,
                            &m, &failure)) {
        *error = (struct core_fault){.kind = CORE_FAULT_LAYOUT_REFUSED,
                                     .layout_refused = LAYOUT_REFUSAL_KEY_LEAF};
        return false;
    }
    struct layout_delta delta = {
        .id = label->id,
        .rect = {.width = label->width, .height = m.height},
        .baseline = m.baseline,
        .first_line = m.baseline,
        .participates = true,
    };
    if (!label->published || !layout_delta_equal(&label->last, &delta)) {
        TRY(emit(context, delta, error));
        label->last = delta;
        label->published = true;
    }
    label->dirty = false;
    *out = (struct driver_stats){.solver_work = 1, .nodes_revalidated = 1, .host_measurements = 1};
    return true;
}

// LayoutDriver defaults from engine/core/src/layout_seam/driver.rs. A literal
// root inherits its font through set_style and has no rem lengths or children.
static bool retired(void *) {
    return true;
}

static struct pending_step retire(void *) {
    return (struct pending_step){retired, nullptr};
}

#if EXACT_LAYOUT_DIAGNOSTICS
static struct slot_id_size_i32_i32_tuple_list inset_changes(void *) {
    return (struct slot_id_size_i32_i32_tuple_list){};
}
#endif

static struct slot_id_core_fault_slice_triple_option refused(void *) {
    return (struct slot_id_core_fault_slice_triple_option){};
}

static void settle(void *) {
}

static bool set_markdown(void *, struct slot_id, bool, bool *out, struct core_fault *) {
    *out = false;
    return true;
}

static bool set_runs(void *, struct slot_id, struct owned_text_run_list_option, struct core_fault *) {
    return true;
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
static bool set_button_symbol(void *, struct slot_id, struct slice, bool *out, struct core_fault *) {
    *out = false;
    return true;
}
#endif

#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
static bool button_symbol_missing(void *, struct slot_id) {
    return false;
}
#endif

static bool intrinsic_size(void *, struct slot_id, struct f32_f32_pair_option, struct core_fault *) {
    return true;
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
static bool native_baseline(void *, struct slot_id, struct f32_option, struct core_fault *) {
    return true;
}
#endif

static bool text_reservation(void *, struct slot_id, struct slice_option, struct core_fault *) {
    return true;
}

static bool table_span(void *, struct slot_id, bool, struct u32_option, struct core_fault *) {
    return true;
}

static struct slot_id_view_regions_map_option view_regions(void *) {
    return (struct slot_id_view_regions_map_option){};
}

static void set_regions(void *, struct slot_id, struct view_report) {
}

static struct i32_x4_i32_option_x4_pair padding(void *, struct slot_id) {
    return (struct i32_x4_i32_option_x4_pair){};
}

static bool set_root_font(void *, struct body_font, bool *out, struct core_fault *) {
    *out = false;
    return true;
}

static bool set_insets(void *, struct i32_x4, struct core_fault *) {
    return true;
}

static bool set_env(void *, const struct env_layout_env *, struct core_fault *) {
    return true;
}

static void set_owner(void *, struct slot_id, struct owner_block_option, struct i32_i32_option_pair_option) {
}

static bool set_hidden(void *, struct slot_id, bool, struct core_fault *) {
    return true;
}

static void set_sizing(void *, bool) {
}

static struct slice_option glyph_lines(void *, struct slot_id) {
    return (struct slice_option){};
}

static struct slice_option glyph_lines_styled(void *, struct slot_id, uint8_t) {
    return (struct slice_option){};
}

static void set_revision(void *, uint64_t) {
}

static struct i32_option tight_width(void *, struct slot_id, int32_t, int32_t) {
    return (struct i32_option){};
}

struct layout_driver *session_text_root(void) {
    return BOX((struct layout_driver){
        .self = NEW(struct literal_root),
#if EXACT_LAYOUT_DIAGNOSTICS
        .inset_changes = inset_changes,
#endif
        .refused = refused,
        .retire = retire,
        .set_text_source = set_source,
        .settle = settle,
        .begin = begin,
        .commit = commit,
        .rollback = rollback,
        .mount = mount,
        .unmount = unmount,
        .place_before = place_before,
        .set_style = set_style,
        .set_and_retain_style = set_and_retain_style,
        .set_text = set_text,
        .set_markdown = set_markdown,
        .set_text_runs = set_runs,
        .set_kind = set_kind,
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
        .set_button_symbol = set_button_symbol,
#endif
        .set_intrinsic_size = intrinsic_size,
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
        .set_native_baseline = native_baseline,
#endif
        .set_text_reservation = text_reservation,
        .set_table_span = table_span,
        .view_regions = view_regions,
        .set_view_regions = set_regions,
        .scroll_padding = padding,
        .set_root_font = set_root_font,
        .set_insets = set_insets,
        .set_env = set_env,
        .set_owner = set_owner,
        .set_covered = set_hidden,
        .set_aside = set_hidden,
        .set_native_button_sizing = set_sizing,
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
        .remeasure_text = remeasure,
#endif
        .constrain_root = constrain_root,
        .flush = flush,
        .flush_sync = flush,
        .glyph_lines = glyph_lines,
        .glyph_lines_styled = glyph_lines_styled,
        .set_env_revision = set_revision,
        .tight_text_width = tight_width,
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
        .button_symbol_missing = button_symbol_missing,
#endif
    });
}
#endif
