// engine/core-layout/src/leaf.rs
#include "core-layout.h"

static int32_t leaf_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int32_t leaf_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t leaf_sat_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    return sum > INT32_MAX ? INT32_MAX : sum < INT32_MIN ? INT32_MIN : (int32_t)sum;
}

static int32_t leaf_sat_mul(int32_t a, int32_t b) {
    int64_t product = (int64_t)a * b;
    return product > INT32_MAX ? INT32_MAX : product < INT32_MIN ? INT32_MIN : (int32_t)product;
}

// Rust `f64 as i32`: truncates, saturates, and maps NaN to 0.
#if !EXACT_HOST_APPKIT
static int32_t leaf_f64_to_i32(double v) {
    if (v != v)
        return 0;
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)v;
}
#endif

static struct layout_unit leaf_or_unit(struct layout_unit_option o, struct layout_unit fallback) {
    return o.some ? o.value : fallback;
}

static bool leaf_point_geometry(const struct text_source *measurer) {
    struct text_measurer *host = text_source_deref(measurer);
    return host->point_geometry(host->self);
}

// The host's measurement without wrapping, for a text that has no grid answer.
static bool leaf_host_unwrapped(const struct text_source *measurer, const struct driver_text *text,
                                struct measure_font font, int32_t width,
                                struct measurement_f32_x3_option_pair *out) {
    struct text_measurer *host = text_source_deref(measurer);
    struct core_fault fault = {};
    return host->unwrapped(host->self, driver_text_deref(text), font, width, out, &fault);
}

static bool leaf_host_min_content(const struct text_source *measurer, const struct driver_text *text,
                                  struct measure_font font, struct measurement *out) {
    struct text_measurer *host = text_source_deref(measurer);
    struct core_fault fault = {};
    return host->min_content(host->self, driver_text_deref(text), font, out, &fault);
}

static bool leaf_host_field_receipt(const struct text_source *measurer, bool multiline,
                                    struct measure_font font, int32_t width,
                                    struct measurement_f32_x3_option_pair *out) {
    struct text_measurer *host = text_source_deref(measurer);
    struct core_fault fault = {};
    return host->field_receipt(host->self, multiline, font, width, out, &fault);
}

// A size in points as a layout unit, rounding to the nearest and away from zero.
static bool leaf_units(float p, struct layout_unit *out, enum leaf_failure *error) {
    enum unit_diagnostic diagnostic;
    if (!layout_unit_saturating_from_f64((double)p, ROUNDING_NEAREST_AWAY, out, &diagnostic)) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    return true;
}

// A title's size in points, rounded up to the layout grid.
static int32_t leaf_points(float p) {
    struct layout_unit unit;
    enum unit_diagnostic diagnostic;
    if (!layout_unit_from_f64((double)p, ROUNDING_CEIL, &unit, &diagnostic))
        return 0;
    return layout_unit_raw(unit);
}

// The label's box beside the symbol: the symbol's column or its row.
static int32_t leaf_with_symbol(bool column, int32_t beside_symbol, int32_t symbol, int32_t text_h) {
    return column ? leaf_sat_add(text_h, beside_symbol) : leaf_max(text_h, symbol);
}

// Round up to the 1/64 px grid so a fit-content width never forces an extra wrap.
// leaf.rs:69-75
void leaf_round_unwrapped_width(int32_t *width, struct f32_x3_option points) {
    struct layout_unit unit;
    enum unit_diagnostic diagnostic;
    if (points.some && points.value.at[0] >= 0.0f
        && layout_unit_from_f64((double)points.value.at[0], ROUNDING_CEIL, &unit, &diagnostic))
        *width = leaf_max(*width, layout_unit_raw(unit));
}

// leaf.rs:79-110
struct core_leaf core_leaf_with_natural(enum layout_kind kind, struct driver_text text,
                                        struct slice_option reservation, struct font_size font,
                                        struct f32_f32_pair_option natural,
                                        struct button_chrome_option button_chrome,
                                        struct text_source *measurer, struct leaf_asked *asked) {
    struct leaf_extras *extras = nullptr;
    if (reservation.some || natural.some || button_chrome.some)
        extras = BOX((struct leaf_extras){
            .reservation = reservation, .natural = natural, .button_chrome = button_chrome});
    return (struct core_leaf){
        .kind = kind,
        .text = text,
        .extras = extras,
        .font = font,
        .measurer = measurer,
        .asked = asked,
    };
}

// leaf.rs:112-121
bool core_leaf_unwrapped(struct core_leaf *self, const struct text_source *measurer, struct measure_font font,
                         struct measurement *out, enum leaf_failure *error) {
    if (self->intrinsic.some) {
        *out = self->intrinsic.value.first;
        return true;
    }
    return core_leaf_words(self, measurer, font, out, error);
}

// leaf.rs:124-140
bool core_leaf_words(struct core_leaf *self, const struct text_source *measurer, struct measure_font font,
                     struct measurement *out, enum leaf_failure *error) {
    self->asked->host += 1;
    struct measurement nat = {};
    struct f32_x3_option pts = {};
    struct measurement_core_fault_result_option grid = {};
    if (!font.runs.some)
        grid = driver_text_measure(&self->text, measurer, font, INT32_MAX);
    if (grid.some) {
        if (!grid.value.ok) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        nat = grid.value.value;
    } else {
        struct measurement_f32_x3_option_pair reply = {};
        if (!leaf_host_unwrapped(measurer, &self->text, font, INT32_MAX, &reply)) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        nat = reply.first;
        pts = reply.second;
    }
    leaf_round_unwrapped_width(&nat.width, pts);
    *out = nat;
    return true;
}

// leaf.rs:143-169
bool core_leaf_unwrapped_text_with(struct core_leaf *self, struct typography_rows_option typography,
                                   struct owned_text_run_list_option runs, struct layout_unit_x3_option *out,
                                   enum leaf_failure *error) {
    *out = (struct layout_unit_x3_option){};
    if (self->kind != LAYOUT_KIND_TEXT || self->extras || text_source_uses_custom_measurer(self->measurer)
        || !leaf_point_geometry(self->measurer))
        return true;
    struct measure_font font = {.size = self->font, .typography = typography, .runs = runs};
    struct measurement raw = {};
    if (!core_leaf_unwrapped(self, self->measurer, font, &raw, error))
        return false;
    struct measurement m = {};
    if (!leaf_checked(raw, &m, error))
        return false;
    if (!self->intrinsic.some)
        self->intrinsic = (struct measurement_i32_option_pair_option){true, {m, {}}};
    self->first_line = m.baseline;
    *out =
        (struct layout_unit_x3_option){true,
                                       {.at = {layout_unit_from_raw(m.width), layout_unit_from_raw(m.height),
                                               layout_unit_from_raw(m.baseline)}}};
    return true;
}

// The metrics of a leaf offered `known`: its size is the offer where there is one, else `w` by `h`.
static struct leaf_metrics leaf_constrained(struct layout_unit_option_x2 known, struct layout_unit w,
                                            struct layout_unit h) {
    struct leaf_metrics m = leaf_metrics_fixed((struct layout_unit_x2){{w, h}});
    m.size = (struct layout_unit_x2){{leaf_or_unit(known.at[0], w), leaf_or_unit(known.at[1], h)}};
    return m;
}

static struct leaf_metrics leaf_with_baseline(struct core_leaf *self, struct layout_unit_option_x2 known,
                                              struct layout_unit w, struct layout_unit h,
                                              struct layout_unit baseline) {
    struct leaf_metrics m = leaf_constrained(known, w, h);
    struct layout_unit at = core_leaf_baseline_stays_in_box(self)
                                ? MIN_OF(layout_unit_compare, baseline, m.size.at[1])
                                : baseline;
    m.baseline = (struct layout_unit_option){true, at};
    return m;
}

// A control whose baseline is its height.
static struct leaf_metrics leaf_control(struct core_leaf *self, struct layout_unit_option_x2 known, int32_t w,
                                        int32_t h) {
    return leaf_with_baseline(self, known, layout_unit_from_raw(w), layout_unit_from_raw(h),
                              layout_unit_from_raw(h));
}

// The width of the text's lines that the box may show: a text that can overflow shows all of it.
static struct layout_unit leaf_text_line(struct core_leaf *self, int32_t width) {
    return layout_unit_from_raw(core_leaf_text_can_overflow(self) ? width : 0);
}

// The size of a native button's title and the distances around it, measured in `room` when given.
struct leaf_title_size {
    int32_t text_w, text_h;
    struct i32_x3 chrome;
    bool exact;
};

static bool leaf_title_size_in(struct core_leaf *self, const struct text_source *measurer, struct slice label,
                               struct measure_font font, struct button_chrome chrome, int32_t default_h,
                               struct i32_option room, struct leaf_title_size *out) {
    struct measurement_f32_x3_option_pair measured = {};
    struct core_fault fault = {};
    if (!core_leaf_title_text(measurer, label, font, room, &measured, &fault))
        return false;
    int32_t text_w = leaf_max(measured.first.width, 0);
    int32_t text_h = leaf_max(measured.first.height, 0);
    if (measured.second.some) {
        text_w = leaf_max(text_w, leaf_points(measured.second.value.at[0]));
        text_h = leaf_max(text_h, leaf_points(measured.second.value.at[1]));
    }
    if (SIZING_TITLES)
        core_leaf_fit_sizing_titles(self, measurer, font, room, (struct i32_mut_x2){{&text_w, &text_h}});
    struct i32_x3 chrome_size = button_chrome_dimensions(chrome, default_h);
    if (BUTTON_SUBTITLES)
        core_leaf_add_subtitle(self, measurer, room, (struct i32_mut_x2){{&text_w, &text_h}}, &chrome_size);
    *out = (struct leaf_title_size){text_w, text_h, chrome_size, measured.second.some};
    return true;
}

// The host's answer for a field's sample at the width `w`, which must be valid.
static bool leaf_field_ask(struct core_leaf *self, bool multiline, struct measure_font font, int32_t w,
                           struct measurement *out, enum leaf_failure *error) {
    self->asked->host += 1;
    struct measurement_f32_x3_option_pair reply = {};
    if (!leaf_host_field_receipt(self->measurer, multiline, font, w, &reply)) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    return leaf_checked(reply.first, out, error);
}

#if EXACT_HOST_APPKIT
struct leaf_field_context {
    struct core_leaf *self;
    int32_t width;
};

static bool leaf_field_ask_callback(void *context, bool multiline, struct measure_font font,
                                    struct measurement *out, enum leaf_failure *error) {
    struct leaf_field_context *c = context;
    return leaf_field_ask(c->self, multiline, font, c->width, out, error);
}
#endif

struct leaf_reservation_context {
    struct core_leaf *self;
    const struct text_source *measurer;
    struct measure_font font;
};

static bool leaf_reservation_callback(void *context, struct i32_i32_pair_option *out,
                                      enum leaf_failure *error) {
    struct leaf_reservation_context *c = context;
    return core_leaf_reservation_bounds(c->self, c->measurer, c->font, out, error);
}

// leaf.rs:171-482
bool core_leaf_measure_with(struct core_leaf *self, struct layout_unit_option_x2 known,
                            struct typography_rows_option typography, struct owned_text_run_list_option runs,
                            struct leaf_metrics *out, enum leaf_failure *error) {
    struct measure_font font = {.size = self->font, .typography = typography, .runs = runs};
    // Offers constrain the returned size. Contributions still describe the natural box.
    if (self->kind == LAYOUT_KIND_BUTTON) {
        struct i32_x2 def = kind_native_button_size();
        int32_t def_w = def.at[0], def_h = def.at[1];
        // A symbol caption has no independent box. The platform measures
        // the whole face, including spacing between the symbol and title.
        struct f32_f32_pair_option natural = core_leaf_natural(self);
        int32_t face_w = natural.some ? leaf_points(natural.value.first) : 0;
        int32_t face_h = natural.some ? leaf_points(natural.value.second) : 0;
        int32_t w = (face_w > 0 || face_h > 0) ? face_w : def_w;
        int32_t h = (face_w > 0 || face_h > 0) ? face_h : def_h;
        struct button_chrome_option chrome_option = core_leaf_button_chrome(self);
        if (chrome_option.some) {
            struct button_chrome chrome = chrome_option.value;
            struct slice label = slice_trim(driver_text_deref(&self->text));
            if (SIZING_TITLES && label.length == 0) {
                struct slice_list titles = core_leaf_sizing_titles(self);
                label = titles.count ? titles.at[0] : (struct slice){};
            }
            if (label.length != 0) {
                const struct text_source *measurer = self->measurer;
                struct leaf_title_size first = {};
                if (leaf_title_size_in(self, measurer, label, font, chrome, def_h, (struct i32_option){},
                                       &first)) {
                    int32_t text_w = first.text_w, text_h = first.text_h;
                    int32_t chrome_x = first.chrome.at[0], chrome_y = first.chrome.at[1],
                            floor_h = first.chrome.at[2];
                    int32_t exact_w = text_w;
                    // Native titles round outward. A fractional button can round
                    // inward on the pixel grid and wrap even a single short word.
                    if (chrome.standard && first.exact)
                        text_w = leaf_sat_add(text_w, 63) / 64 * 64;
                    int32_t symbol = chrome.symbol_extent;
                    int32_t gap = symbol > 0 ? chrome.gap : 0;
                    int32_t beside_symbol = leaf_sat_add(symbol, gap);
                    int32_t content_w, content_h;
                    if (face_w > 0 || face_h > 0) {
                        content_w = text_w;
                        content_h = text_h;
                    } else if (chrome.column) {
                        content_w = leaf_max(text_w, symbol);
                        content_h = leaf_with_symbol(chrome.column, beside_symbol, symbol, text_h);
                    } else {
                        content_w = leaf_sat_add(text_w, beside_symbol);
                        content_h = leaf_with_symbol(chrome.column, beside_symbol, symbol, text_h);
                    }
                    int32_t min_h = face_h > 0 ? face_h : floor_h;
                    w = leaf_max(leaf_sat_add(content_w, chrome_x), face_w);
                    h = leaf_max(leaf_sat_add(content_h, chrome_y), min_h);
                    int32_t beside;
                    if (!chrome.column && w == face_w) {
                        // The host's face holds the title without the rounding above.
                        beside = w - exact_w;
                    } else {
                        int32_t own = chrome.column ? chrome_x : w - text_w;
                        // The box has already taken the side that the author padded.
                        beside = own - (chrome.one_side ? chrome_x / 2 : 0);
                    }
                    struct i32_option room = {};
                    if (known.at[0].some && chrome.wraps && layout_unit_raw(known.at[0].value) < w)
                        room = (struct i32_option){true, layout_unit_raw(known.at[0].value) - beside};
                    // UIKit measures one line where nothing is left for the title.
                    if (room.some && room.value > 0) {
                        struct leaf_title_size second = {};
                        int32_t lines = text_h;
                        if (leaf_title_size_in(self, measurer, label, font, chrome, def_h, room, &second))
                            lines = second.text_h;
                        if (lines > text_h) {
                            // The host's face tells its own distance above and below.
                            int32_t around = leaf_max(
                                chrome_y,
                                face_h - leaf_with_symbol(chrome.column, beside_symbol, symbol, text_h));
                            h = leaf_max(
                                leaf_sat_add(leaf_with_symbol(chrome.column, beside_symbol, symbol, lines),
                                             around),
                                min_h);
                        }
                    }
                }
            } else if (face_w == 0 && face_h == 0 && chrome.symbol_extent > 0) {
                struct i32_x3 d = button_chrome_dimensions(chrome, def_h);
                int32_t symbol = chrome.symbol_extent;
                w = leaf_sat_add(symbol, d.at[0]);
                h = leaf_max(leaf_sat_add(symbol, d.at[1]), d.at[2]);
            }
        }
        struct leaf_metrics m = leaf_control(self, known, w, h);
        m.contributions.at[0].min_content = layout_unit_from_raw(leaf_min(w, def_w));
        *out = m;
        return true;
    }
    if (layout_kind_is_form_control(self->kind)) {
        enum layout_kind kind = self->kind;
        struct i32_x2_option form = kind_form_control_size(kind);
        int32_t w = form.some ? form.value.at[0] : 0;
        int32_t h = form.some ? form.value.at[1] : 0;
        // Material 3 gives the switch track 52 by 32 dp and the checkbox 18 dp
        // (m3.material.io/components/switch/specs, m3.material.io/components/checkbox/specs).
#if EXACT_ANDROID_TOGGLES
        if (kind == LAYOUT_KIND_SWITCH) {
            w = 52 * 64;
            h = 32 * 64;
        } else if (kind == LAYOUT_KIND_CHECKBOX) {
            w = 18 * 64;
            h = 18 * 64;
        }
#endif
        // The handle is 44 dp high (m3.material.io/components/sliders/specs), in a touch target of 48.
#if EXACT_ANDROID_SLIDER
        if (kind == LAYOUT_KIND_RANGE)
            h = 48 * 64;
#endif
        // The sizes of a regular `NSButton` checkbox, `NSStepper` and `NSColorWell`.
#if EXACT_HOST_APPKIT
        if (kind == LAYOUT_KIND_CHECKBOX) {
            w = 16 * 64;
            h = 16 * 64;
        } else if (kind == LAYOUT_KIND_STEPPER) {
            w = 20 * 64;
            h = 24 * 64;
        } else if (kind == LAYOUT_KIND_COLOR) {
            w = 48 * 64;
            h = 24 * 64;
        }
#endif
#if EXACT_SWITCH_CONTROL
        struct i32_x2 switch_size = self->measurer->switch_size;
        if (kind == LAYOUT_KIND_SWITCH && (switch_size.at[0] != 0 || switch_size.at[1] != 0)) {
            w = switch_size.at[0];
            h = switch_size.at[1];
        }
#endif
#if EXACT_SELECT_CONTROL
        struct i32_x2 selected;
        if (!core_leaf_select_size(self, (struct i32_x2){{w, h}}, font, &selected, error))
            return false;
        w = selected.at[0];
        h = selected.at[1];
#endif
        struct leaf_metrics m = leaf_control(self, known, w, h);
        m.compresses = kind == LAYOUT_KIND_RANGE || kind == LAYOUT_KIND_SELECT || kind == LAYOUT_KIND_FILE;
        *out = m;
        return true;
    }
    // The indicator is 20 points square. The bar is 10em wide and 1em tall.
    if (self->kind == LAYOUT_KIND_PROGRESS) {
        *out = leaf_control(self, known, 20 * 64, 20 * 64);
        return true;
    }
    if (self->kind == LAYOUT_KIND_PROGRESS_BAR) {
        int32_t h = leaf_max(self->font.units, 0);
        *out = leaf_control(self, known, leaf_sat_mul(h, 10), h);
        return true;
    }
    if (self->kind == LAYOUT_KIND_SVG || self->kind == LAYOUT_KIND_VIDEO || self->kind == LAYOUT_KIND_WEB_VIEW
        || self->kind == LAYOUT_KIND_NATIVE_VIEW) {
        bool native = self->kind == LAYOUT_KIND_NATIVE_VIEW;
        // An `svg`'s `viewBox` gives it a ratio and no size.
        struct f32_f32_pair_option natural = {};
        if (self->kind != LAYOUT_KIND_SVG)
            natural = core_leaf_natural(self);
        float w = 300.0f, h = 150.0f;
        if (native) {
            w = 0.0f;
            h = 0.0f;
        }
        if (natural.some) {
            w = natural.value.first;
            h = natural.value.second;
        }
        struct layout_unit uw, uh;
        if (!leaf_units(w, &uw, error) || !leaf_units(h, &uh, error))
            return false;
        struct leaf_metrics m = leaf_constrained(known, uw, uh);
        m.has_natural_size = natural.some;
        if (native) {
            m.contributions.at[0].min_content = LAYOUT_UNIT_ZERO;
            struct layout_unit_option reported =
                self->extras ? self->extras->native_baseline : (struct layout_unit_option){};
            if (reported.some)
                m.baseline = (struct layout_unit_option){
                    true, MIN_OF(layout_unit_compare, reported.value, m.size.at[1])};
        }
        m.ratio = core_leaf_ratio(self);
        *out = m;
        return true;
    }
    if (self->kind == LAYOUT_KIND_IMAGE) {
        struct f32_f32_pair_option natural = core_leaf_natural(self);
        struct f64_option ratio = core_leaf_ratio(self);
        if (!natural.some && !ratio.some) {
            struct leaf_metrics m = leaf_constrained(known, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO);
            m.has_natural_size = false;
            *out = m;
            return true;
        }
        float w = natural.some ? natural.value.first : 0.0f;
        float h = natural.some ? natural.value.second : 0.0f;
        struct layout_unit uw, uh;
        if (!leaf_units(w, &uw, error) || !leaf_units(h, &uh, error))
            return false;
        struct leaf_metrics m = leaf_metrics_fixed((struct layout_unit_x2){{uw, uh}});
        m.ratio = ratio;
        return leaf_metrics_measure(&m, known, out, error);
    }
    if (self->kind == LAYOUT_KIND_ABSENT_TEXT && !runs.some && leaf_point_geometry(self->measurer)) {
        struct leaf_metrics m = leaf_constrained(known, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO);
        m.baseline = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
        *out = m;
        return true;
    }
    if (self->kind == LAYOUT_KIND_FIELD || self->kind == LAYOUT_KIND_TEXT_AREA) {
        // The sample is measured at the width offered, and its answer kept
        // under that width: unoffered in the intrinsic slot, offered in the other.
        bool multiline = self->kind == LAYOUT_KIND_TEXT_AREA;
        int32_t w = known.at[0].some ? layout_unit_raw(known.at[0].value) : INT32_MAX;
        struct measurement nat = {};
        bool kept = false;
        if (!known.at[0].some) {
            if (self->intrinsic.some) {
                kept = true;
                nat = self->intrinsic.value.first;
            }
        } else if (self->at_width.some && self->at_width.value.first == w) {
            kept = true;
            nat = self->at_width.value.second;
        }
        if (!kept) {
            struct measurement m = {};
            if (!leaf_field_ask(self, multiline, font, w, &m, error))
                return false;
#if EXACT_HOST_APPKIT
            struct leaf_field_context ask = {self, w};
            struct measurement bordered = {};
            if (!core_leaf_field_in_border(self, m, font, leaf_field_ask_callback, &ask, &bordered, error))
                return false;
            m = bordered;
#endif
            if (!known.at[0].some)
                self->intrinsic = (struct measurement_i32_option_pair_option){true, {m, {}}};
            else
                self->at_width = (struct i32_measurement_pair_option){true, {w, m}};
            nat = m;
        }
        int32_t nat_h = nat.height;
#if !EXACT_HOST_APPKIT
        struct f32_option rows = core_leaf_rows(self);
        if (rows.some)
            nat_h = leaf_f64_to_i32(((double)nat.height * (double)rows.value / 2.0) + 0.5);
#endif
        self->first_line = nat.baseline;
        struct leaf_metrics m =
            leaf_with_baseline(self, known, layout_unit_from_raw(nat.width), layout_unit_from_raw(nat_h),
                               layout_unit_from_raw(nat.baseline));
        m.compresses = true;
        *out = m;
        return true;
    }

    // Plain Text (or hostless AbsentText): fast path when inline width is already known.
    if (known.at[0].some) {
        struct layout_unit offer = known.at[0].value;
        struct measurement m = {};
        struct measurement_option cached = core_leaf_cached_at_width(self, offer, typography, !runs.some);
        if (cached.some) {
            m = cached.value;
        } else {
            self->asked->host += 1;
            struct leaf_reservation_context context = {self, self->measurer, font};
            if (!leaf_text_at_width(&self->text, self->measurer, font, offer.value, leaf_reservation_callback,
                                    &context, &m, error))
                return false;
            bool replaced = self->at_width.some;
            self->at_width = (struct i32_measurement_pair_option){true, {offer.value, m}};
            if (replaced)
                self->multiple_widths = true;
        }
        self->first_line = m.baseline;
        struct leaf_metrics result = leaf_with_baseline(self, known, offer, layout_unit_from_raw(m.height),
                                                        layout_unit_from_raw(m.baseline));
        result.widest_line = leaf_text_line(self, m.width);
        *out = result;
        return true;
    }

    struct measurement nat = {};
    int32_t min_w = 0;
    if (self->intrinsic.some && self->intrinsic.value.second.some) {
        nat = self->intrinsic.value.first;
        min_w = self->intrinsic.value.second.value;
    } else {
        if (!core_leaf_unwrapped(self, self->measurer, font, &nat, error))
            return false;
        self->asked->host += 1;
        struct measurement min = {};
        struct measurement_core_fault_result_option grid = {};
        if (!runs.some)
            grid = driver_text_measure(&self->text, self->measurer, font, 0);
        if (grid.some) {
            if (!grid.value.ok) {
                *error = LEAF_FAILURE_INVALID_REPLY;
                return false;
            }
            min = grid.value.value;
        } else if (!leaf_host_min_content(self->measurer, &self->text, font, &min)) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        struct i32_i32_pair_option reservation = {};
        if (!core_leaf_reservation_bounds(self, self->measurer, font, &reservation, error))
            return false;
        if (reservation.some) {
            nat.width = leaf_max(nat.width, reservation.value.first);
            nat.height = leaf_max(nat.height, reservation.value.second);
            min.width = leaf_max(min.width, reservation.value.first);
            min.height = leaf_max(min.height, reservation.value.second);
        }
        struct measurement checked_nat = {};
        if (!leaf_checked(nat, &checked_nat, error))
            return false;
        if (min.width < 0 || min.height < 0) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        min_w = leaf_min(min.width, nat.width);
        self->intrinsic = (struct measurement_i32_option_pair_option){true, {nat, {true, min_w}}};
    }
    self->first_line = nat.baseline;
    struct leaf_metrics result =
        leaf_with_baseline(self, known, layout_unit_from_raw(nat.width), layout_unit_from_raw(nat.height),
                           layout_unit_from_raw(nat.baseline));
    result.contributions.at[0].min_content = layout_unit_from_raw(min_w);
    result.widest_line = leaf_text_line(self, nat.width);
    *out = result;
    return true;
}
