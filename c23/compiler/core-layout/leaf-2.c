// engine/core-layout/src/leaf.rs
#include "core-layout.h"

struct node_meta *leaf_meta(struct core_layout_driver *self, struct slot_id id);

// The host's measurement of a text, as the receipt of the text measurer.
static bool text_receipt(const struct text_source *measurer, struct slice text, struct measure_font font,
                         int32_t offer, struct measurement *out) {
    struct measurement_f32_x3_option_pair receipt;
    struct core_fault fault = {};
    struct text_measurer *host = text_source_deref(measurer);
    if (!host->receipt(host->self, text, font, offer, &receipt, &fault))
        return false;
    *out = receipt.first;
    return true;
}

// leaf.rs:486-505
// Ask the host for the lines that fit while keeping the offered width for the box.
bool leaf_text_at_width(const struct driver_text *text, const struct text_source *measurer,
                        struct measure_font font, int32_t width,
                        bool (*reservation)(void *context, struct i32_i32_pair_option *out,
                                            enum leaf_failure *error),
                        void *context, struct measurement *out, enum leaf_failure *error) {
    int32_t offer = text_line_offer(width);
    struct measurement_core_fault_result_option grid = {};
    if (!font.runs.some)
        grid = driver_text_measure(text, measurer, font, offer);
    struct measurement m = {};
    if (grid.some) {
        if (!grid.value.ok) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        m = grid.value.value;
    } else if (!text_receipt(measurer, driver_text_deref(text), font, offer, &m)) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    struct i32_i32_pair_option extra;
    if (!reservation(context, &extra, error))
        return false;
    if (extra.some && extra.value.second > m.height)
        m.height = extra.value.second;
    return leaf_checked(m, out, error);
}

// leaf.rs:508-511
// Refuse a host's reply with a negative side or a baseline outside the text.
bool leaf_checked(struct measurement m, struct measurement *out, enum leaf_failure *error) {
    bool valid = m.width >= 0 && m.baseline >= 0 && m.baseline <= m.height;
    if (!valid) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    *out = m;
    return true;
}

// leaf.rs:514-516
bool core_leaf_unwrapped_text(struct core_leaf *self, struct layout_unit_x3_option *out,
                              enum leaf_failure *error) {
    return core_leaf_unwrapped_text_with(self, (struct typography_rows_option){},
                                         (struct owned_text_run_list_option){}, out, error);
}

// leaf.rs:518-541
bool core_leaf_text_offer(struct core_leaf *self, struct layout_unit_option width,
                          struct layout_unit_x3_option *out, enum leaf_failure *error) {
    *out = (struct layout_unit_x3_option){};
    if (self->kind != LAYOUT_KIND_TEXT || self->multiple_widths || self->intrinsic.some || self->extras
        || !core_leaf_natural_block_is_final(self))
        return true;
    // At a known width only the natural height and unclamped baseline can
    // vary with the label. They determine the answer at every block cap.
    if (width.some) {
        struct leaf_metrics metrics;
        struct layout_unit_option_x2 known = {.at = {{true, width.value}}};
        if (!core_leaf_measure(self, known, &metrics, error))
            return false;
    }
    if (!self->at_width.some)
        return true;
    struct i32_measurement_pair at = self->at_width.value;
    // The box does not tell how far a wider line reaches.
    int32_t reach = at.first == INT32_MAX ? INT32_MAX : at.first + 1;
    if (at.second.width > reach)
        return true;
    *out =
        (struct layout_unit_x3_option){true, {.at = {{at.first}, {at.second.height}, {at.second.baseline}}}};
    return true;
}

// leaf.rs:543-545
bool core_leaf_text_can_overflow(struct core_leaf *self) {
    return self->kind == LAYOUT_KIND_TEXT || self->kind == LAYOUT_KIND_ABSENT_TEXT;
}

// leaf.rs:547-549
int32_t core_leaf_first_line(struct core_leaf *self) {
    return self->first_line;
}

// leaf.rs:551-555
bool core_leaf_natural_block_is_final(struct core_leaf *self) {
    enum layout_kind kind = self->kind;
    bool replaced = kind == LAYOUT_KIND_IMAGE || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW
                    || kind == LAYOUT_KIND_VIDEO || kind == LAYOUT_KIND_NATIVE_VIEW;
    return !replaced && !text_source_uses_custom_measurer(self->measurer);
}

// leaf.rs:557-559
bool core_leaf_baseline_stays_in_box(struct core_leaf *self) {
    return self->kind != LAYOUT_KIND_TEXT && self->kind != LAYOUT_KIND_ABSENT_TEXT;
}

// leaf.rs:561-563
struct layout_unit_option core_leaf_width_invariant_from(struct core_leaf *self) {
    return core_leaf_width_invariant_floor(self, (struct typography_rows_option){});
}

// leaf.rs:565-569
void core_leaf_reused_at(struct core_leaf *self, struct layout_unit w) {
    if (self->at_width.some && self->at_width.value.first != w.value)
        self->multiple_widths = true;
}

// leaf.rs:571-573
bool core_leaf_measure(struct core_leaf *self, struct layout_unit_option_x2 known, struct leaf_metrics *out,
                       enum leaf_failure *error) {
    return core_leaf_measure_with(self, known, (struct typography_rows_option){},
                                  (struct owned_text_run_list_option){}, out, error);
}

// leaf.rs:577-580
bool node_meta_owns_caption(const struct node_meta *self) {
    return self->kind == LAYOUT_KIND_BUTTON || (EXACT_SELECT_CONTROL && self->kind == LAYOUT_KIND_SELECT);
}

// leaf.rs:582-587
bool node_meta_leaf_key(const struct node_meta *self, struct node_key_option *out, struct core_fault *error) {
    if (self->is_caption) {
        *out = (struct node_key_option){};
        return true;
    }
    if (!self->key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    *out = (struct node_key_option){true, self->key.value};
    return true;
}

// leaf.rs:591-595
bool core_layout_driver_keeps_line_lengths(struct core_layout_driver *self, enum layout_kind kind,
                                           const struct computed_style *style) {
    return !core_layout_driver_is_tier2_text(self, kind, style)
           && (kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT)
           && text_source_uses_default_grid(self->measurer);
}

// leaf.rs:597-605
bool core_layout_driver_is_measured_leaf(enum layout_kind kind) {
    return layout_kind_is_text(kind) || layout_kind_is_form_control(kind) || kind == LAYOUT_KIND_BUTTON
           || kind == LAYOUT_KIND_PROGRESS || kind == LAYOUT_KIND_PROGRESS_BAR || kind == LAYOUT_KIND_IMAGE
           || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW || kind == LAYOUT_KIND_VIDEO
           || kind == LAYOUT_KIND_NATIVE_VIEW;
}

static bool has_line_break(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == '\n' || text.at[i] == '\r')
            return true;
    }
    return false;
}

// The text without its line breaks, which Rust's `replace` of `\n` and `\r` removes.
static struct slice without_line_breaks(struct slice text) {
    struct builder b = {};
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] != '\n' && text.at[i] != '\r')
            put_byte(&b, text.at[i]);
    }
    return built(&b);
}

// leaf.rs:607-709
struct measure_leaf *core_layout_driver_make_leaf(struct core_layout_driver *self, struct slot_id id,
                                                  enum layout_kind kind, const struct computed_style *style,
                                                  const struct driver_text *text, bool markdown) {
    struct f32_f32_pair *intrinsic = slot_id_f32_f32_pair_map_get(self->intrinsic, id);
    struct f32_f32_pair_option natural = {};
    // A fully sized image keeps the flex minimum it had before the decode.
    if (intrinsic
        && (!ANDROID_IMAGE_SIZES || kind != LAYOUT_KIND_IMAGE || computed_style_needs_image_size(style)))
        natural = (struct f32_f32_pair_option){true, *intrinsic};
    struct slice *kept = slot_id_slice_map_get(self->reservations, id);
    struct slice_option reservation = {};
    if (kept)
        reservation = (struct slice_option){true, *kept};
#if EXACT_SELECT_CONTROL
    struct slice_option labels = core_layout_driver_option_labels(self, id, kind);
    if (labels.some)
        reservation = labels;
#endif
    bool label = kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT;
    uint8_t transform = computed_style_text_transform(style);
    struct driver_text current =
        label && transform != 0
            ? driver_text_from_owned(typography_apply_text_transform(driver_text_deref(text), transform))
            : driver_text_clone(text);
    struct font_size font = font_size_with_markdown(points_font_size(kind, style), markdown);
    // Android reports no size for a symbol, whose natural size is one em square.
    if (!natural.some && ANDROID_IMAGE_SIZES && kind == LAYOUT_KIND_IMAGE
        && computed_style_needs_image_size(style)
        && slice_starts(driver_text_deref(&current), TEXT("symbol:"))) {
        float em = (float)font.units / 64.0f;
        natural = (struct f32_f32_pair_option){true, {em, em}};
    }

    enum layout_kind measured_kind = kind;
    struct driver_text measured = current;
    if ((kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA)
        && computed_style_content_sized_field(style)) {
        // HTML drops the line breaks of an `input`'s value.
        if (kind == LAYOUT_KIND_FIELD && has_line_break(driver_text_deref(&current)))
            current = driver_text_from_owned(without_line_breaks(driver_text_deref(&current)));
        struct slice value = driver_text_deref(&current);
        if (value.length == 0)
            value = reservation.some ? reservation.value : (struct slice){};
        // Keep a caret line in an empty editor and after a final hard break.
        if (value.length == 0 || slice_ends(value, TEXT("\n")))
            measured = driver_text_from_owned(format("{}\xe2\x80\x8b", value));
        else if (driver_text_deref(&current).length == 0)
            measured = driver_text_from_owned(value);
        else
            measured = current;
        measured_kind = LAYOUT_KIND_TEXT;
        reservation = (struct slice_option){};
    }

    struct core_leaf leaf =
        core_leaf_with_natural(measured_kind, measured, reservation, font, natural,
                               (struct button_chrome_option){}, SHARE(self->measurer), SHARE(self->asked));
    core_leaf_set_authored_ratio(&leaf, style);
#if EXACT_HOST_APPKIT
    core_leaf_set_field_padding(&leaf, style);
#endif
    if ((!EXACT_CORE_PRODUCT || EXACT_NATIVE) && kind == LAYOUT_KIND_NATIVE_VIEW && leaf.extras) {
        struct node_meta *meta = leaf_meta(self, id);
        leaf.extras->native_baseline = meta ? meta->native_baseline : (struct layout_unit_option){};
    }

    struct owned_text_run_list *runs = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    if (label && runs) {
        struct typography_rows_option typography = self->typography
                                                       ? computed_style_measurement_typography(style)
                                                       : (struct typography_rows_option){};
        struct measure_leaf *shrinking;
        struct core_leaf rejected;
        if (fit_shrinking(leaf, typography,
                          (struct owned_text_run_list_option){true, owned_text_run_list_clone(*runs)}, style,
                          &shrinking, &rejected))
            return shrinking;
        leaf = rejected;
        struct typographic_leaf typographic = {leaf, typography, {true, owned_text_run_list_clone(*runs)}};
        return BOX(typographic_leaf_as_measure_leaf(BOX(typographic)));
    }
    if (self->typography)
        return self->typography(leaf, style);
    return BOX(core_leaf_as_measure_leaf(BOX(leaf)));
}
