// engine/core-eval/src/format/units.rs
#include "../core-eval.h"

// Zero, the integer part of a count of zero.
static uint8_t UNIT_ZERO[] = {'0'};

// Each file size unit: its size in bytes and the places of its rounded count.
static const struct file_unit {
    double size;
    size_t places;
} FILE_UNITS[6] = {{1., 0}, {1e3, 0}, {1e6, 1}, {1e9, 2}, {1e12, 2}, {1e15, 2}};

// Each relative time unit: its name, its length in milliseconds and the count at which the next one takes over.
static const struct relative_unit_row {
    struct slice name;
    double length;
    double next;
} RELATIVE_UNITS[6] = {
    {TEXT("seconds"), 1e3, 60.}, {TEXT("minutes"), 6e4, 60.},      {TEXT("hours"), 36e5, 24.},
    {TEXT("days"), 864e5, 30.},  {TEXT("months"), 2629746e3, 12.}, {TEXT("years"), 31556952e3, INFINITY},
};

// The digits of a number that the English words write, grouped from four digits.
static void words_english_digits(void *context, struct u8_list int_, struct u8_list frac,
                                 struct builder *out) {
    (void)context;
    format_grouped_number(out, int_, frac, 4);
}

// units.rs:17-19
const struct words WORDS_FILE_SIZES = {
    TEXT("xo\x1f{#} bytes\x1do{#} byte\x1f{#} KB\x1f{#} MB\x1f{#} GB\x1f{#} TB\x1f{#} PB"),
    TEXT("-{#}"),
    words_english_digits,
    nullptr,
};

// units.rs:23-26
const struct words WORDS_DURATIONS = {
    TEXT("xo\x1f{#} hr\x1f{#} min\x1f{#} sec\x1f \x1f \x1f \x1f{#} hours\x1do{#} hour"
         "\x1f{#} minutes\x1do{#} minute\x1f{#} seconds\x1do{#} second\x1f, \x1f, \x1f, "),
    TEXT("-{#}"),
    words_english_digits,
    nullptr,
};

// units.rs:29-37
const struct words WORDS_RELATIVE_TIMES = {
    TEXT("xo\x1fnow"
         "\x1fin {#} seconds\x1doin {#} second\x1fin {#} minutes\x1doin {#} minute"
         "\x1fin {#} hours\x1doin {#} hour\x1fin {#} days\x1doin {#} day"
         "\x1fin {#} months\x1doin {#} month\x1fin {#} years\x1doin {#} year"
         "\x1f{#} seconds ago\x1do{#} second ago\x1f{#} minutes ago\x1do{#} minute ago"
         "\x1f{#} hours ago\x1do{#} hour ago\x1f{#} days ago\x1do{#} day ago"
         "\x1f{#} months ago\x1do{#} month ago\x1f{#} years ago\x1do{#} year ago"),
    TEXT("-{#}"),
    words_english_digits,
    nullptr,
};

// units.rs:39-45
struct words words_english(struct slice forms) {
    return (struct words){forms, TEXT("-{#}"), words_english_digits, nullptr};
}

// units.rs:48-55
struct slice words_form(const struct words *self, size_t at, struct u8_list int_, struct u8_list frac) {
    struct slice letters = {}, forms = {};
    if (!slice_split_once(self->forms, TEXT("\x1f"), &letters, &forms))
        letters = forms = (struct slice){};
    struct slice_list units = slice_split(forms, TEXT("\x1f"));
    struct slice unit = at < units.count ? units.at[at] : (struct slice){};
    struct slice_list variants = slice_split(unit, TEXT("\x1d"));
    struct slice other = variants.at[0];
    struct slice own = {};
    bool has_own = false;
    char category = (char)locale_whole_category(letters, int_);
    struct slice category_text = {&category, 1};
    for (uint32_t i = 1; i < variants.count && !has_own; i++)
        has_own = slice_strip_prefix(variants.at[i], category_text, &own);
    if (has_own && frac.count == 0)
        return own;
    return other;
}

// units.rs:59-61
struct slice_slice_pair units_around(struct slice template) {
    struct slice before = {}, after = {};
    if (!slice_split_once(template, TEXT("{#}"), &before, &after))
        return (struct slice_slice_pair){template, {}};
    return (struct slice_slice_pair){before, after};
}

// units.rs:65-88
struct slice units_file_size(double bytes, const struct words *words) {
    struct builder out = {};
    if (!isfinite(bytes))
        return (struct slice){};
    for (size_t at = 0; at < 6; at++) {
        struct decimal decimal = DECIMAL_EMPTY;
        struct u8_list_u8_list_pair parts =
            decimal_rounded(&decimal, fabs(bytes) / FILE_UNITS[at].size, 0, 0, FILE_UNITS[at].places);
        struct u8_list int_ = parts.first, frac = parts.second;
        if (int_.count > 3 && at + 1 < 6)
            continue;
        struct slice_slice_pair form = units_around(words_form(words, at, int_, frac));
        bool negative = bytes < 0.0 && !(int_.count == 1 && int_.at[0] == '0');
        struct slice_slice_pair minus = units_around(negative ? words->negative : TEXT("{#}"));
        put(&out, form.first);
        put(&out, minus.first);
        words->digits(words->digits_context, int_, frac, &out);
        put(&out, minus.second);
        put(&out, form.second);
        break;
    }
    return built(&out);
}

// units.rs:92-144
struct slice_option units_duration(double ms, struct slice style, struct slice units,
                                   const struct words *words) {
    size_t first;
    if (slice_is(style, "short"))
        first = 0;
    else if (slice_is(style, "long"))
        first = 6;
    else
        return (struct slice_option){};
    bool hours;
    size_t last;
    if (slice_in(units, "", "hours-minutes")) {
        hours = true;
        last = 1;
    } else if (slice_is(units, "hours-minutes-seconds")) {
        hours = true;
        last = 2;
    } else if (slice_is(units, "minutes")) {
        hours = false;
        last = 1;
    } else {
        return (struct slice_option){};
    }
    struct builder out = {};
    if (!isfinite(ms))
        return (struct slice_option){true, built(&out)};
    double seconds = floor(floor(fabs(ms)) / 1000.);
    double hour_count = hours ? floor(seconds / 3600.) : 0.;
    double minute_count = floor((seconds - hour_count * 3600.) / 60.);
    double counts[3] = {hour_count, minute_count, seconds - floor(seconds / 60.) * 60.};
    size_t shown[3];
    size_t shown_count = 0;
    for (size_t i = 0; i <= last; i++) {
        if (counts[i] > 0.)
            shown[shown_count++] = i;
    }
    if (shown_count == 0)
        shown[shown_count++] = seconds > 0. ? 2 : last;
    bool negative = ms < 0. && seconds > 0.;
    struct slice_slice_pair minus = units_around(negative ? words->negative : TEXT("{#}"));
    put(&out, minus.first);
    for (size_t i = 0; i < shown_count; i++) {
        size_t part = shown[i];
        struct decimal decimal = DECIMAL_EMPTY;
        struct u8_list_u8_list_pair parts = decimal_rounded(&decimal, counts[part], 0, 0, 0);
        struct slice form = words_form(words, first + part, parts.first, parts.second);
        if (i > 0) {
            size_t join_at = first + 3 + (shown_count == 2 ? 0 : i);
            struct slice join =
                words_form(words, join_at, (struct u8_list){UNIT_ZERO, 1}, (struct u8_list){});
            // Hebrew sets its `and` apart with a hyphen only from a digit.
            bool has_digits = slice_contains(form, TEXT("{#}"));
            put(&out, has_digits ? join : slice_trim_end_of(join, TEXT("-")));
        }
        struct slice_slice_pair around = units_around(form);
        put(&out, around.first);
        if (slice_contains(form, TEXT("{#}")))
            words->digits(words->digits_context, parts.first, parts.second, &out);
        put(&out, around.second);
    }
    put(&out, minus.second);
    return (struct slice_option){true, built(&out)};
}

// The rounded count of `ms` in unit `at`: a fraction of one half or more rounds up.
static double relative_count(double ms, size_t at) {
    double count = fabs(ms) / RELATIVE_UNITS[at].length;
    double whole = floor(count);
    return whole + (count - whole >= 0.5 ? 1. : 0.);
}

// units.rs:149-189
struct slice_option units_relative(double ms, struct slice unit, const struct words *words) {
    bool asked = false;
    size_t at = 0;
    for (size_t i = 0; i < 6 && !asked; i++) {
        if (slice_equal(RELATIVE_UNITS[i].name, unit)) {
            asked = true;
            at = i;
        }
    }
    if (!asked && unit.length)
        return (struct slice_option){};
    struct builder out = {};
    if (!isfinite(ms))
        return (struct slice_option){true, built(&out)};
    if (!(asked && relative_count(ms, at) > 0.)) {
        bool found = false;
        for (size_t i = 0; i < 6 && !found; i++) {
            if (relative_count(ms, i) < RELATIVE_UNITS[i].next) {
                found = true;
                at = i;
            }
        }
        if (!found)
            return (struct slice_option){};
    }
    struct decimal decimal = DECIMAL_EMPTY;
    double count = relative_count(ms, at);
    struct u8_list_u8_list_pair parts = decimal_rounded(&decimal, count, 0, 0, 0);
    size_t form_at = count == 0. ? 0 : 1 + at + (ms < 0. ? 6 : 0);
    struct slice form = words_form(words, form_at, parts.first, parts.second);
    struct slice_slice_pair around = units_around(form);
    put(&out, around.first);
    if (slice_contains(form, TEXT("{#}")))
        words->digits(words->digits_context, parts.first, parts.second, &out);
    put(&out, around.second);
    return (struct slice_option){true, built(&out)};
}
