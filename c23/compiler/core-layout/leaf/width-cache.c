// engine/core-layout/src/leaf/width_cache.rs
#include "../core-layout.h"

static struct i32_option core_leaf_one_line_width(struct core_leaf *self, struct typography_rows_option typo);

static bool width_cache_is_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((unsigned char)text.at[i] >= 0x80)
            return false;
    return true;
}

// The rows of a text that wrap as plain text do: none of those that change its lines or letters.
static bool width_cache_plain(struct typography_rows rows) {
    rows.decoration = 0;
    rows.overflow_wrap = 0;
    rows.hyphens = 0;
    rows.text_transform = 0;
    return typography_rows_equal(rows, (struct typography_rows){});
}

// No line is lower than a line height that is set, whatever its fonts. Without one, the text
// keeps to letters that the platform's fonts have. Families from 8 up are an app's own.
static bool width_cache_expected(uint32_t c, bool leading) {
    if (c <= 0x1f || (c >= 0x7f && c <= 0xa0) || c == 0xad)
        return false;
    if (c == 0x2013 || c == 0x2014 || (c >= 0x2018 && c <= 0x201d) || c == 0x2026)
        return true;
    return c <= 0x17f || (leading && (c == ' ' || !is_whitespace(c)));
}

// width_cache.rs:10-42
struct layout_unit_option core_leaf_width_invariant_floor(struct core_leaf *self,
                                                          struct typography_rows_option typo) {
    const struct text_source *measurer = self->measurer;
    if (!(self->kind == LAYOUT_KIND_TEXT || self->kind == LAYOUT_KIND_ABSENT_TEXT)
        || font_size_field(self->font) || font_size_is_markdown(self->font)
        || core_leaf_reservation(self).some || text_source_uses_custom_measurer(measurer))
        return (struct layout_unit_option){};
    // Android wraps pre at a finite offer. Only the grid and AppKit
    // guarantee unwrapped pre here, even below the intrinsic width.
    bool invariant = false;
    if (text_source_uses_default_grid(measurer)) {
        invariant = typo.some && (typo.value.whitespace == 2 || typo.value.whitespace == 4);
    } else {
        uint8_t ws = font_size_white_space(self->font);
        invariant = ws == 1 || (EXACT_HOST_APPKIT && ws == 2);
    }
    if (invariant)
        return (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    if (typo.some && typo.value.clamp == 1 && !width_cache_is_ascii(driver_text_deref(&self->text)))
        return (struct layout_unit_option){};
    struct i32_option width = {};
    if (self->intrinsic.some)
        width = (struct i32_option){true, self->intrinsic.value.first.width};
    else
        width = core_leaf_one_line_width(self, typo);
    if (!width.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_from_raw(width.value)};
}

// The width of the text if its last answer at a width had one whole line. Every host rounds that
// width up, or within the unit that `line_offer` adds, so the line fits from there up.
static struct i32_option core_leaf_one_line_width(struct core_leaf *self,
                                                  struct typography_rows_option typo) {
    struct i32_measurement_pair_option at = self->at_width;
    if (!at.some || at.value.second.width > at.value.first)
        return (struct i32_option){};
    const struct measurement *m = &at.value.second;
    struct f32_option leading = font_size_leading(self->font);
    if (leading.some && !(leading.value >= 0.f))
        leading = (struct f32_option){};
    // One font's lines are equally high, and none ends above its baseline, so two are at least
    // twice the first baseline. A host may round the height and the baseline by 1 px each.
    // A baseline can lie below a line lower than its font. Two such lines are two leadings
    // high, less a rounding that four pixels outweigh.
    bool one = m->height + 2 * 64 <= 2 * m->baseline
               && (!leading.some || (leading.value >= 4.f && (float)m->height < 1.5f * 64.f * leading.value));
    struct slice text = driver_text_deref(&self->text);
    if (!(one && (leading.some || self->font.face.family < 8)
          && font_size_white_space(self->font) + font_size_text_overflow(self->font) == 0
          && (!typo.some || width_cache_plain(typo.value)) && slice_equal(slice_trim(text), text)))
        return (struct i32_option){};
    for (uint32_t i = 0; i < text.length;)
        if (!width_cache_expected(next_code_point(text, &i), leading.some))
            return (struct i32_option){};
    return (struct i32_option){true, m->width};
}

// width_cache.rs:75-97
struct measurement_option core_leaf_cached_at_width(struct core_leaf *self, struct layout_unit w,
                                                    struct typography_rows_option typo, bool runs_empty) {
    struct i32_measurement_pair_option cached = self->at_width;
    if (cached.some && cached.value.first == layout_unit_raw(w))
        return (struct measurement_option){true, cached.value.second};
    if (!cached.some && !self->intrinsic.some)
        return (struct measurement_option){};
    if (!runs_empty)
        return (struct measurement_option){};
    struct layout_unit_option floor = core_leaf_width_invariant_floor(self, typo);
    if (!floor.some)
        return (struct measurement_option){};
    if (cached.some && layout_unit_compare(w, floor.value) >= 0
        && cached.value.first >= layout_unit_raw(floor.value)) {
        self->multiple_widths = true;
        return (struct measurement_option){true, cached.value.second};
    }
    if (!self->intrinsic.some)
        return (struct measurement_option){};
    struct measurement natural = self->intrinsic.value.first;
    if (layout_unit_raw(w) >= natural.width)
        return (struct measurement_option){true, natural};
    return (struct measurement_option){};
}

// width_cache.rs:107-109
bool typographic_leaf_text_can_overflow(struct typographic_leaf *self) {
    return core_leaf_text_can_overflow(&self->base);
}

// width_cache.rs:110-112
int32_t typographic_leaf_first_line(struct typographic_leaf *self) {
    return core_leaf_first_line(&self->base);
}

// width_cache.rs:113-115
bool typographic_leaf_natural_block_is_final(struct typographic_leaf *self) {
    return core_leaf_natural_block_is_final(&self->base);
}

// width_cache.rs:116-118
bool typographic_leaf_baseline_stays_in_box(struct typographic_leaf *self) {
    return core_leaf_baseline_stays_in_box(&self->base);
}

// width_cache.rs:119-124
struct layout_unit_option typographic_leaf_width_invariant_from(struct typographic_leaf *self) {
    if (self->runs.some)
        return (struct layout_unit_option){};
    return core_leaf_width_invariant_floor(&self->base, self->typography);
}

// width_cache.rs:125-127
bool typographic_leaf_unwrapped_text(struct typographic_leaf *self, struct layout_unit_x3_option *out,
                                     enum leaf_failure *error) {
    return core_leaf_unwrapped_text_with(&self->base, self->typography, self->runs, out, error);
}

// width_cache.rs:128-130
void typographic_leaf_reused_at(struct typographic_leaf *self, struct layout_unit w) {
    core_leaf_reused_at(&self->base, w);
}

// width_cache.rs:131-134
bool typographic_leaf_measure(struct typographic_leaf *self, struct layout_unit_option_x2 known,
                              struct leaf_metrics *out, enum leaf_failure *error) {
    return core_leaf_measure_with(&self->base, known, self->typography, self->runs, out, error);
}
