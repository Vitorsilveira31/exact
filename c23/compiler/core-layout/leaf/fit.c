// engine/core-layout/src/leaf/fit.rs
#include "../core-layout.h"

enum : size_t { GUESSES = 3 };
enum : int32_t { ANY = 2147483647 };

static int32_t fit_grid_size(double points);
static bool typographic_leaf_line_width(struct typographic_leaf *self, int32_t *out,
                                        enum leaf_failure *error);
static bool fit_lines_at(struct typographic_leaf *text, int32_t width, int32_t *out,
                         enum leaf_failure *error);
static bool sized_text_words_fit(struct sized_text *self, int32_t width, bool *out, enum leaf_failure *error);
static bool sized_text_lines_fit(struct sized_text *self, int32_t width, struct i32_x2 room, bool *out,
                                 enum leaf_failure *error);
static bool fitting_leaf_shrunk_lines(struct fitting_leaf *self, int32_t own, struct i32_x2 room,
                                      struct sized_text **out, enum leaf_failure *error);
static bool fitting_leaf_shrunk_line(struct fitting_leaf *self, int32_t own, int32_t width,
                                     struct sized_text **out, enum leaf_failure *error);

// `x as i32` of a double: it saturates, and NaN is 0.
static int32_t fit_f64_to_i32(double v) {
    if (v != v)
        return 0;
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)v;
}

static int64_t fit_clamp64(int64_t x, int64_t low, int64_t high) {
    return x < low ? low : x > high ? high : x;
}

// `measurer.borrow().point_geometry()`
static bool fit_point_geometry(const struct text_source *measurer) {
    struct text_measurer *host = text_source_deref(measurer);
    return host->point_geometry(host->self);
}

// `self.job.tree()` and `self.job.arena()` reach the layout job of the driver's session.
static struct layout_job *fit_job(struct core_layout_driver *driver) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&driver->job));
}

// Whether a text that wraps at `inside` keeps its words on one line, as `words_fit` says.
static bool fit_shrunk_fits(struct sized_text *text, bool words, int32_t inside, struct i32_x2 room,
                            bool *out, enum leaf_failure *error) {
    bool fits = words;
    if (!fits)
        TRY(sized_text_words_fit(text, inside, &fits, error));
    if (!fits) {
        *out = false;
        return true;
    }
    TRY(sized_text_lines_fit(text, inside, room, out, error));
    return true;
}

// fit.rs:21-23
// The smallest size on the grid of 1/64 px that is not below this one. A hundredth of a step is
// ignored: a percentage in 32 bits is that inexact.
static int32_t fit_grid_size(double points) {
    return fit_f64_to_i32(points * 64. + 0.99);
}

// fit.rs:55-57
int32_t typographic_leaf_units(struct typographic_leaf *self) {
    return self->base.font.units;
}

// fit.rs:60-75
// The width of the line where nothing limits it.
static bool typographic_leaf_line_width(struct typographic_leaf *self, int32_t *out,
                                        enum leaf_failure *error) {
    struct measure_font font = {self->base.font, self->typography, self->runs};
    if (core_leaf_reservation(&self->base).some) {
        struct measurement words;
        TRY(core_leaf_words(&self->base, self->base.measurer, font, &words, error));
        *out = words.width;
        return true;
    }
    struct measurement line;
    TRY(core_leaf_unwrapped(&self->base, self->base.measurer, font, &line, error));
    if (!self->base.intrinsic.some)
        self->base.intrinsic = (struct measurement_i32_option_pair_option){true, {line, {}}};
    *out = line.width;
    return true;
}

// fit.rs:79-83
// The height of all the lines at a width.
static bool fit_lines_at(struct typographic_leaf *text, int32_t width, int32_t *out,
                         enum leaf_failure *error) {
    struct leaf_metrics lines;
    struct layout_unit_option_x2 known = {{{true, layout_unit_from_raw(width)}}};
    TRY(typographic_leaf_measure(text, known, &lines, error));
    *out = layout_unit_raw(lines.contributions.at[1].max_content);
    return true;
}

// fit.rs:86-100
struct sized_text sized_text_new(struct core_leaf base, struct typography_rows_option typography,
                                 struct owned_text_run_list_option runs) {
    struct typographic_leaf_option whole = {};
    if (typography.some && typography.value.clamp > 0) {
        struct typography_rows rows = typography.value;
        rows.clamp = 0;
        whole = (struct typographic_leaf_option){
            true,
            {core_leaf_at(&base, base.font), {true, rows}, runs},
        };
    }
    return (struct sized_text){
        .drawn = {base, typography, runs},
        .whole = whole,
    };
}

// fit.rs:103-115
// Whether every word stays on one line. `overflow-wrap` can allow a break inside a word.
static bool sized_text_words_fit(struct sized_text *self, int32_t width, bool *out,
                                 enum leaf_failure *error) {
    struct typographic_leaf *all = self->whole.some ? &self->whole.value : &self->drawn;
    if (all->typography.some && all->typography.value.overflow_wrap != 0) {
        *out = true;
        return true;
    }
    struct leaf_metrics metrics;
    TRY(typographic_leaf_measure(all, (struct layout_unit_option_x2){}, &metrics, error));
    struct min_max_sizes widths = metrics.contributions.at[0];
    // `pre` breaks no line at a space.
    struct layout_unit widest =
        font_size_white_space(all->base.font) == 2 ? widths.max_content : widths.min_content;
    *out = layout_unit_raw(widest) <= text_line_offer(width);
    return true;
}

// fit.rs:119-124
// Whether the lines, broken at `width`, fit the line count and the room. The box is as high as
// the lines that its whole width shows.
static bool sized_text_lines_fit(struct sized_text *self, int32_t width, struct i32_x2 room, bool *out,
                                 enum leaf_failure *error) {
    struct typographic_leaf *all = self->whole.some ? &self->whole.value : &self->drawn;
    int32_t lines;
    TRY(fit_lines_at(all, width, &lines, error));
    if (lines > text_line_offer(room.at[1])) {
        *out = false;
        return true;
    }
    if (!self->whole.some) {
        *out = true;
        return true;
    }
    int32_t drawn_lines;
    TRY(fit_lines_at(&self->drawn, room.at[0], &drawn_lines, error));
    *out = lines <= drawn_lines;
    return true;
}

// fit.rs:129-140
struct core_leaf core_leaf_at(struct core_leaf *self, struct font_size font) {
    return core_leaf_with_natural(self->kind, driver_text_clone(&self->text), core_leaf_reservation(self),
                                  font, (struct f32_f32_pair_option){}, (struct button_chrome_option){},
                                  SHARE(self->measurer), SHARE(self->asked));
}

// fit.rs:144-151
struct sized_text *fitting_leaf_resized(struct fitting_leaf *self, int32_t units) {
    struct typographic_leaf *own = &self->own.drawn;
    struct font_size font = font_size_resized(own->base.font, units, self->start);
    int32_t from = own->base.font.units;
    struct owned_text_run_list_option runs = {};
    if (own->runs.some) {
        runs.some = true;
        EACH (run, own->runs.value)
            PUSH(&runs.value, owned_text_run_shrunk(run, units, from));
    }
    return BOX(sized_text_new(core_leaf_at(&own->base, font), own->typography, runs));
}

// fit.rs:153-176
bool fitting_leaf_shrunk(struct fitting_leaf *self, struct i32_x2 room, struct sized_text **out,
                         enum leaf_failure *error) {
    const struct core_leaf *own = &self->own.drawn.base;
    bool wraps = font_size_white_space(own->font) != 1;
    struct i32_x2 fitted = {{room.at[0], wraps ? room.at[1] : ANY}};
    size_t kept = fitted.at[1] != ANY;
    struct i32_x2_sized_text_shared_pair_option *slot = &self->shrunk.at[kept];
    if (slot->some && slot->value.first.at[0] == fitted.at[0] && slot->value.first.at[1] == fitted.at[1]) {
        struct sized_text *text = slot->value.second;
        *out = text ? SHARE(text) : nullptr;
        return true;
    }
    // A terminal cell has one size.
    if (!fit_point_geometry(own->measurer)) {
        *out = nullptr;
        return true;
    }
    // An authored size between two steps of the grid is too large, and the step below may fit.
    int32_t size = fit_grid_size((double)font_size_points(own->font));
    struct sized_text *text = nullptr;
    if (wraps)
        TRY(fitting_leaf_shrunk_lines(self, size, fitted, &text, error));
    else
        TRY(fitting_leaf_shrunk_line(self, size, fitted.at[0], &text, error));
    self->shrunk.at[kept] = (struct i32_x2_sized_text_shared_pair_option){
        true,
        {fitted, text ? SHARE(text) : nullptr},
    };
    *out = text;
    return true;
}

// fit.rs:181-216
// Halving finds a size that fits while the next one does not. For a limit of half of 32 px, that
// is 11 sizes. Each takes one measurement of the text and another with its `line-clamp`, and one
// more where the longest word is too wide at the authored size.
static bool fitting_leaf_shrunk_lines(struct fitting_leaf *self, int32_t own, struct i32_x2 room,
                                      struct sized_text **out, enum leaf_failure *error) {
    int32_t width = room.at[0];
    // A line at its own size may use the extra unit of `line_offer`. One at a smaller size
    // stays inside the box, so a host never breaks it again where it draws the text.
    int32_t inside = width - 1 > 0 ? width - 1 : 0;
    // The width alone gives a size that the height can only make smaller.
    struct sized_text *wide = nullptr;
    if (room.at[1] != ANY)
        TRY(fitting_leaf_shrunk(self, (struct i32_x2){{width, ANY}}, &wide, error));
    bool words;
    TRY(sized_text_words_fit(&self->own, width, &words, error));
    int32_t over;
    if (wide) {
        bool fits;
        TRY(sized_text_lines_fit(wide, inside, room, &fits, error));
        if (fits) {
            *out = wide;
            return true;
        }
        over = typographic_leaf_units(&wide->drawn);
    } else {
        bool fits = false;
        if (words)
            TRY(sized_text_lines_fit(&self->own, width, room, &fits, error));
        if (fits) {
            *out = nullptr;
            return true;
        }
        over = own;
    }
    if (self->least >= over) {
        *out = wide;
        return true;
    }
    struct sized_text *best = fitting_leaf_resized(self, self->least);
    bool fits;
    TRY(fit_shrunk_fits(best, words, inside, room, &fits, error));
    if (fits) {
        while (over - typographic_leaf_units(&best->drawn) > 1) {
            struct sized_text *guess =
                fitting_leaf_resized(self, (over + typographic_leaf_units(&best->drawn)) / 2);
            TRY(fit_shrunk_fits(guess, words, inside, room, &fits, error));
            if (fits)
                best = guess;
            else
                over = typographic_leaf_units(&guess->drawn);
        }
    }
    *out = best;
    return true;
}

// fit.rs:218-248
static bool fitting_leaf_shrunk_line(struct fitting_leaf *self, int32_t own, int32_t width,
                                     struct sized_text **out, enum leaf_failure *error) {
    int32_t over_size = own;
    int32_t over_line;
    TRY(typographic_leaf_line_width(&self->own.drawn, &over_line, error));
    if (over_line <= text_line_offer(width) || self->least >= over_size) {
        *out = nullptr;
        return true;
    }
    // The extra unit of `line_offer` is for a line at its own size. A smaller one stays inside
    // the box, so a host that draws in whole pixels never cuts it off.
    struct sized_text *best = fitting_leaf_resized(self, self->least);
    int32_t line;
    TRY(typographic_leaf_line_width(&best->drawn, &line, error));
    for (size_t turn = 0;; turn++) {
        int32_t size = typographic_leaf_units(&best->drawn);
        int64_t steps = (int64_t)over_size - (int64_t)size;
        if (line > width || steps < 2)
            break;
        int64_t step;
        if (turn < GUESSES) {
            int64_t room = (int64_t)width - (int64_t)line;
            step = fit_clamp64(room * steps / ((int64_t)over_line - (int64_t)line), 1, steps - 1);
        } else {
            step = steps / 2;
        }
        struct sized_text *guess = fitting_leaf_resized(self, size + (int32_t)step);
        int32_t guessed;
        TRY(typographic_leaf_line_width(&guess->drawn, &guessed, error));
        if (guessed <= width) {
            best = guess;
            line = guessed;
        } else {
            over_size = typographic_leaf_units(&guess->drawn);
            over_line = guessed;
        }
    }
    *out = best;
    return true;
}

// fit.rs:252-254
bool fitting_leaf_text_can_overflow(struct fitting_leaf *self) {
    return typographic_leaf_text_can_overflow(&self->own.drawn);
}

// fit.rs:255-257
int32_t fitting_leaf_first_line(struct fitting_leaf *self) {
    return typographic_leaf_first_line(&self->own.drawn);
}

// fit.rs:258-260
bool fitting_leaf_natural_block_is_final(struct fitting_leaf *self) {
    return typographic_leaf_natural_block_is_final(&self->own.drawn);
}

// fit.rs:261-263
bool fitting_leaf_baseline_stays_in_box(struct fitting_leaf *self) {
    return typographic_leaf_baseline_stays_in_box(&self->own.drawn);
}

// fit.rs:264-280
bool fitting_leaf_measure(struct fitting_leaf *self, struct layout_unit_option_x2 known,
                          struct leaf_metrics *out, enum leaf_failure *error) {
    struct leaf_asked *asked = self->own.drawn.base.asked;
    // The solver decides the height from the width alone. The settled box has both.
    struct i32_option taken = TAKE(&asked->height);
    int32_t height = taken.some ? taken.value : ANY;
    struct sized_text *shrunk = nullptr;
    if (known.at[0].some)
        TRY(fitting_leaf_shrunk(self, (struct i32_x2){{layout_unit_raw(known.at[0].value), height}}, &shrunk,
                                error));
    if (!shrunk)
        return typographic_leaf_measure(&self->own.drawn, known, out, error);
    TRY(typographic_leaf_measure(&shrunk->drawn, known, out, error));
    asked->shrunk = (struct i32_x2){
        {typographic_leaf_units(&shrunk->drawn), typographic_leaf_first_line(&shrunk->drawn)}};
    return true;
}

// fit.rs:284-308
struct i32_x2_option fit_settled(struct core_layout_driver *driver, const struct node_meta *meta) {
    if (!computed_style_text_fit(meta->style).some || !meta->key.some)
        return (struct i32_x2_option){};
    struct layout_job *job = fit_job(driver);
    struct fragment_id_option fragment = layout_job_accepted_fragment(job, meta->key.value);
    if (!fragment.some)
        return (struct i32_x2_option){};
    const struct fragment *f = fragment_arena_get(layout_job_arena(job), fragment.value);
    const struct layout_sides *p = &f->padding, *b = &f->border;
    struct layout_unit width = layout_unit_sub_sub(
        layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(f->size.width, p->left), p->right),
                            b->left),
        b->right);
    struct layout_unit height = layout_unit_sub_sub(
        layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(f->size.height, p->top), p->bottom),
                            b->top),
        b->bottom);
    width = MAX_OF(layout_unit_compare, width, LAYOUT_UNIT_ZERO);
    height = MAX_OF(layout_unit_compare, height, LAYOUT_UNIT_ZERO);
    struct measure_leaf *leaf = simple_tree_measured_leaf(layout_job_tree(job), meta->key.value);
    if (!leaf)
        return (struct i32_x2_option){};
    driver->asked->shrunk = (struct i32_x2){};
    driver->asked->height = (struct i32_option){true, layout_unit_raw(height)};
    struct leaf_metrics metrics;
    enum leaf_failure failure;
    bool measured =
        leaf->measure(leaf->self, (struct layout_unit_option_x2){{{true, width}}}, &metrics, &failure);
    driver->asked->height = (struct i32_option){};
    if (!measured)
        return (struct i32_x2_option){};
    struct i32_x2 shrunk = TAKE(&driver->asked->shrunk);
    struct i32_x2 line = shrunk.at[0] == 0 ? (struct i32_x2){{0, leaf->first_line(leaf->self)}} : shrunk;
    return (struct i32_x2_option){true, line};
}

// fit.rs:310-313
struct measure_leaf *fit_attach(struct core_leaf base, const struct computed_style *style) {
    struct measure_leaf *out = nullptr;
    struct core_leaf error = {};
    if (fit_shrinking(base, computed_style_measurement_typography(style),
                      (struct owned_text_run_list_option){}, style, &out, &error))
        return out;
    return leaf_typographic(error, style);
}

// fit.rs:316-335
bool fit_shrinking(struct core_leaf base, struct typography_rows_option typography,
                   struct owned_text_run_list_option runs, const struct computed_style *style,
                   struct measure_leaf **out, struct core_leaf *error) {
    struct f32_option limit = computed_style_text_fit(style);
    bool text = base.kind == LAYOUT_KIND_TEXT || base.kind == LAYOUT_KIND_ABSENT_TEXT;
    if (!limit.some || !text || font_size_is_markdown(base.font)) {
        *error = base;
        return false;
    }
    double least = (double)font_size_points(base.font) * (double)limit.value / 100.;
    struct fitting_leaf leaf = {
        .own = sized_text_new(base, typography, runs),
        .start = style->text.start,
        .least = fit_grid_size(least),
    };
    *out = BOX(fitting_leaf_as_measure_leaf(BOX(leaf)));
    return true;
}

// fit.rs:338-340
bool fit_with_text_fit(struct layout_driver *driver, struct layout_driver **out, struct slice *error) {
    return leaf_with(driver, fit_attach, out, error);
}
