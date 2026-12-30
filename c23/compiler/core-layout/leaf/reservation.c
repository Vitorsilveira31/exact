// engine/core-layout/src/leaf/reservation.rs
#include "../core-layout.h"

// The text of a title or reservation in points, rounded up to the layout grid, as `from_f64(.., Ceil)`.
static int32_t reservation_points(float p) {
    struct layout_unit unit;
    enum unit_diagnostic diagnostic;
    return layout_unit_from_f64((double)p, ROUNDING_CEIL, &unit, &diagnostic) ? layout_unit_raw(unit) : 0;
}

static int32_t reservation_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int32_t reservation_sat_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    return sum > INT32_MAX ? INT32_MAX : sum < INT32_MIN ? INT32_MIN : (int32_t)sum;
}

// `measurer.unwrapped`: a measurement without wrapping, by the host.
static bool reservation_unwrapped(const struct text_source *measurer, struct slice text,
                                  struct measure_font font, int32_t width,
                                  struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    struct text_measurer *host = text_source_deref(measurer);
    return host->unwrapped(host->self, text, font, width, out, error);
}

// `measurer.receipt`: a text measurement with its point receipt, by the host.
static bool reservation_receipt(const struct text_source *measurer, struct slice text,
                                struct measure_font font, int32_t width,
                                struct measurement_f32_x3_option_pair *out, struct core_fault *error) {
    struct text_measurer *host = text_source_deref(measurer);
    return host->receipt(host->self, text, font, width, out, error);
}

// The widest a title is with its symbol, as `fit_face` measures one title.
static int32_t reservation_fit_width(const struct text_source *measurer, struct slice title,
                                     struct measure_font font) {
    struct measurement_f32_x3_option_pair measured = {};
    struct core_fault fault = {};
    if (!reservation_unwrapped(measurer, title, font, INT32_MAX, &measured, &fault))
        return 0;
    int32_t exact = measured.second.some ? reservation_points(measured.second.value.at[0]) : 0;
    return reservation_max(measured.first.width, exact);
}

static bool reservation_room_equal(struct f32_i32_pair_option a, struct f32_i32_pair_option b) {
    return a.some == b.some
           && (!a.some || (a.value.first == b.value.first && a.value.second == b.value.second));
}

// Whether two rooms differ by less than a point.
static bool reservation_near(int32_t a, int32_t b) {
    int64_t gap = (int64_t)a - b;
    return (gap < 0 ? -gap : gap) < 64;
}

// reservation.rs:18-27
struct f32_x2_option reservation_auto_ratio(enum layout_kind kind, const struct computed_style *style) {
    struct bool_f32_x2_option_pair aspect = computed_style_aspect_ratio(style);
    if (!aspect.first || !aspect.second.some)
        return (struct f32_x2_option){};
    bool replaced = kind == LAYOUT_KIND_IMAGE || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW
                    || kind == LAYOUT_KIND_VIDEO || kind == LAYOUT_KIND_NATIVE_VIEW;
    if (!replaced || !style_ir_valid_aspect_ratio(aspect.second.value))
        return (struct f32_x2_option){};
    return aspect.second;
}

// reservation.rs:48-50
struct slice_option core_leaf_reservation(struct core_leaf *self) {
    return self->extras ? self->extras->reservation : (struct slice_option){};
}

// reservation.rs:52-54
struct f32_f32_pair_option core_leaf_natural(struct core_leaf *self) {
    return self->extras ? self->extras->natural : (struct f32_f32_pair_option){};
}

// reservation.rs:57-64
struct f32_option core_leaf_rows(struct core_leaf *self) {
    struct f32_f32_pair_option natural = core_leaf_natural(self);
    if (!natural.some)
        return (struct f32_option){};
    float rows = natural.value.first;
    bool counted = self->kind == LAYOUT_KIND_TEXT_AREA && isfinite(rows) && rows >= 1.0f
                   && fabsf(rows - 2.0f) > FLT_EPSILON;
    return counted ? (struct f32_option){true, rows} : (struct f32_option){};
}

// reservation.rs:67-69
struct button_chrome_option core_leaf_button_chrome(struct core_leaf *self) {
    return self->extras ? self->extras->button_chrome : (struct button_chrome_option){};
}

// reservation.rs:74-79
struct f64_option core_leaf_ratio(struct core_leaf *self) {
    struct f32_f32_pair_option natural = core_leaf_natural(self);
    if (natural.some && natural.value.first > 0.0f && natural.value.second > 0.0f
        && self->kind != LAYOUT_KIND_WEB_VIEW)
        return (struct f64_option){true, (double)natural.value.first / (double)natural.value.second};
    return self->extras ? self->extras->authored_ratio : (struct f64_option){};
}

// reservation.rs:80-85
void core_leaf_set_authored_ratio(struct core_leaf *self, const struct computed_style *style) {
    struct f32_x2_option ratio = reservation_auto_ratio(self->kind, style);
    if (!ratio.some)
        return;
    if (!self->extras)
        self->extras = NEW(struct leaf_extras);
    self->extras->authored_ratio =
        (struct f64_option){true, (double)ratio.value.at[0] / (double)ratio.value.at[1]};
}

// reservation.rs:88-90
struct slice_list core_leaf_sizing_titles(struct core_leaf *self) {
    struct slice_option reservation = core_leaf_reservation(self);
    return reservation_titles(reservation.some ? reservation.value : (struct slice){});
}

// reservation.rs:93-103
bool core_leaf_title_text(const struct text_source *measurer, struct slice text, struct measure_font font,
                          struct i32_option room, struct measurement_f32_x3_option_pair *out,
                          struct core_fault *error) {
    if (!room.some)
        return reservation_unwrapped(measurer, text, font, INT32_MAX, out, error);
    return reservation_receipt(measurer, text, font, text_line_offer(room.value), out, error);
}

// reservation.rs:106-122
void core_leaf_fit_sizing_titles(struct core_leaf *self, const struct text_source *measurer,
                                 struct measure_font font, struct i32_option room, struct i32_mut_x2 arg4) {
    int32_t *width = arg4.at[0], *height = arg4.at[1];
    EACH (title, core_leaf_sizing_titles(self)) {
        struct measurement_f32_x3_option_pair measured = {};
        struct core_fault fault = {};
        if (!core_leaf_title_text(measurer, *title, font, room, &measured, &fault))
            continue;
        int32_t w = 0, h = 0;
        if (measured.second.some) {
            w = reservation_points(measured.second.value.at[0]);
            h = reservation_points(measured.second.value.at[1]);
        }
        *width = reservation_max(reservation_max(measured.first.width, w), *width);
        *height = reservation_max(reservation_max(measured.first.height, h), *height);
    }
}

// reservation.rs:124-146
bool core_leaf_reservation_bounds(struct core_leaf *self, const struct text_source *measurer,
                                  struct measure_font font, struct i32_i32_pair_option *out,
                                  enum leaf_failure *error) {
    struct slice_option reservation = core_leaf_reservation(self);
    if (!reservation.some) {
        *out = (struct i32_i32_pair_option){};
        return true;
    }
    int32_t max_w = 0, max_h = 0;
    EACH (line, slice_lines(reservation.value)) {
        struct measurement_f32_x3_option_pair measured = {};
        struct core_fault fault = {};
        if (!reservation_unwrapped(measurer, *line, font, INT32_MAX, &measured, &fault)) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        leaf_round_unwrapped_width(&measured.first.width, measured.second);
        if (measured.first.width < 0 || measured.first.height < 0) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        max_w = reservation_max(max_w, measured.first.width);
        max_h = reservation_max(max_h, measured.first.height);
    }
    *out = (struct i32_i32_pair_option){true, {max_w, max_h}};
    return true;
}

#if EXACT_BUTTON_METRICS
// reservation.rs:149-154
bool reservation_uncaptured(struct slice reservation) {
    return slice_starts(reservation, TEXT("\n"));
}
#endif

// reservation.rs:156-160
struct slice_list reservation_titles(struct slice reservation) {
    struct slice_list out = {};
    EACH (line, slice_lines(reservation)) {
        struct slice title = slice_trim(*line);
        if (title.length)
            PUSH(&out, title);
    }
    return out;
}

// reservation.rs:164-191
static bool baseline_units(float b, struct layout_unit *out, struct core_fault *error) {
    enum unit_diagnostic diagnostic;
    if (b >= 0.0f && layout_unit_from_f64((double)b, ROUNDING_NEAREST_AWAY, out, &diagnostic))
        return true;
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
    return false;
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
bool core_layout_driver_set_leaf_baseline(struct core_layout_driver *self, struct slot_id id,
                                          struct f32_option baseline, struct core_fault *error) {
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta)
        return true;
    if (meta->kind != LAYOUT_KIND_NATIVE_VIEW) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    struct layout_unit_option units = {};
    if (baseline.some) {
        struct layout_unit unit;
        if (!baseline_units(baseline.value, &unit, error))
            return false;
        units = (struct layout_unit_option){true, unit};
    }
    if (meta->native_baseline.some == units.some
        && (!units.some || meta->native_baseline.value.value == units.value.value))
        return true;
    if (!meta->key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct node_key key = meta->key.value;
    core_layout_driver_save_meta(self, id);
    meta = layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    meta->native_baseline = units;
    core_layout_driver_refresh_leaf(self, id, key);
    return true;
}
#endif

// reservation.rs:195-197
bool core_layout_driver_looks_for_titles(struct core_layout_driver *self) {
    return SIZING_TITLES && self->names_titles;
}

// reservation.rs:200-211
void core_layout_driver_set_face_room(struct core_layout_driver *self, struct slot_id symbol,
                                      struct f32_i32_pair_option room) {
    struct slot_id_f32_i32_pair_map *rooms = &self->face_rooms.at[0];
    struct f32_i32_pair_option old = {};
    if (room.some) {
        struct f32_i32_pair *previous = slot_id_f32_i32_pair_map_get(*rooms, symbol);
        if (previous)
            old = (struct f32_i32_pair_option){true, *previous};
        slot_id_f32_i32_pair_map_put(rooms, symbol, room.value);
    } else {
        struct f32_i32_pair removed = {};
        if (slot_id_f32_i32_pair_map_remove(rooms, symbol, &removed))
            old = (struct f32_i32_pair_option){true, removed};
    }
    if (self->txn_active && !reservation_room_equal(old, room))
        undo_log_push(&self->undo,
                      (struct driver_undo){.kind = DRIVER_UNDO_FACE_ROOM, .face_room = {symbol, old}});
}

// reservation.rs:219-260
struct f32_i32_pair_option core_layout_driver_fit_face(struct core_layout_driver *self, float face,
                                                       struct f32_i32_pair_option old, struct slice_x2 arg3,
                                                       struct font_size size,
                                                       const struct computed_style *style) {
    // In a column, the title and the symbol each have the whole width.
    struct button_chrome chrome = button_chrome_for_title(style, 0, 0);
    if (face <= 0.0f || chrome.column)
        return (struct f32_i32_pair_option){};
    const struct text_source *measurer = self->measurer;
    struct typography_rows_option typography = {};
    if (self->typography)
        typography = computed_style_measurement_typography(style);
    struct measure_font font = {.size = size, .typography = typography};
    struct slice shown = arg3.at[0];
    int32_t title = reservation_fit_width(measurer, shown, font);
    int32_t largest = title;
    EACH (named, reservation_titles(arg3.at[1]))
        largest = reservation_max(largest, reservation_fit_width(measurer, *named, font));
    bool blank = shown.length == 0;
    int32_t reported = reservation_points(face) - title + (blank ? chrome.gap : 0);
    int32_t room = reported;
    if (old.some && old.value.first == face)
        // The button shows another title than the one its host measured.
        room = old.value.second;
    else if (old.some
             && ((blank && reported < old.value.second) || reservation_near(old.value.second, reported)))
        // A symbol alone does not tell the platform's own distance from a title.
        room = old.value.second;
    int32_t needed = reservation_sat_add(room, largest);
    return (struct f32_i32_pair_option){true,
                                        {(float)layout_unit_to_f64(layout_unit_from_raw(needed)), room}};
}

// reservation.rs:262-296
bool core_layout_driver_set_leaf_reservation(struct core_layout_driver *self, struct slot_id id,
                                             struct slice_option reservation, struct core_fault *error) {
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta)
        return true;
    enum layout_kind kind = meta->kind;
    bool editor = (kind == LAYOUT_KIND_TEXT_AREA || kind == LAYOUT_KIND_FIELD)
                  && computed_style_content_sized_field(meta->style);
    if (!editor && !(kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT))
        return true;
    struct slice *current = slot_id_slice_map_get(self->reservations, id);
    bool same = current ? (reservation.some && slice_equal(*current, reservation.value)) : !reservation.some;
    if (same)
        return true;
    struct node_key_option key = {};
    if (!node_meta_leaf_key(meta, &key, error))
        return false;
    struct slice_option old = current ? (struct slice_option){true, *current} : (struct slice_option){};
    if (reservation.some)
        slot_id_slice_map_put(&self->reservations, id, reservation.value);
    else
        slot_id_slice_map_remove(&self->reservations, id, nullptr);
    if (self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){.kind = DRIVER_UNDO_RESERVATION, .reservation = {id, old}});
    if ((SIZING_TITLES || EXACT_SELECT_CONTROL) && meta->is_caption) {
        self->names_titles |= SIZING_TITLES;
        core_layout_driver_mark_button_dirty(self, id);
    } else if (key.some) {
        if (!core_layout_driver_is_tier2_text(self, kind, meta->style))
            core_layout_driver_refresh_leaf(self, id, key.value);
    }
    return true;
}
