// Counts with their units in a locale: formatNumber's "file", formatDuration and relativeTime. The
// words of each unit come from the locale's record (format.h), and the digits from its symbols.
#include "format.h"

// The text before the first `{#}` of a template and the text after it; a template without one is
// all before.
static void around(struct slice template, struct slice *before, struct slice *after) {
    uint32_t at = slice_find(template, TEXT("{#}"), 0);
    if (at == NONE) {
        *before = template;
        *after = TEXT("");
        return;
    }
    *before = (struct slice){template.at, at};
    *after = slice_from(template, at + 3);
}

static bool has_digits(struct slice template) {
    return slice_find(template, TEXT("{#}"), 0) != NONE;
}

// The form of the unit at `at` for a number with these digits. The record gives each unit its first
// form, then the forms of the plural categories that differ from it, after their letters. A number
// with a fraction takes the first form.
static struct slice unit_form(const struct unit_words *w, uint32_t at, struct slice whole,
                              struct slice fraction) {
    struct slice letters, forms, unit, other, form;
    uint32_t split = slice_find(w->forms, TEXT("\x1f"), 0);
    if (split == NONE) return TEXT("");
    letters = (struct slice){w->forms.at, split};
    forms = slice_from(w->forms, split + 1);
    if (!nth_piece(forms, 0x1f, 0, at, &unit)) unit = TEXT("");
    struct pieces p = {unit, false};
    next_piece(&p, 0x1d, 0, &other);
    uint8_t category = whole_category(letters, whole);
    struct slice own = TEXT("");
    bool found = false;
    while (!found && next_piece(&p, 0x1d, 0, &form)) {
        if (form.length && (uint8_t)form.at[0] == category) {
            own = slice_from(form, 1);
            found = true;
        }
    }
    return found && fraction.length == 0 ? own : other;
}

// A count of bytes in decimal units, as file managers show it. The unit is that of the rounded
// number, so 999,999 bytes are `1 MB`.
void units_file_size(double bytes, const struct unit_words *w, struct builder *b) {
    static const double sizes[6] = {1.0, 1e3, 1e6, 1e9, 1e12, 1e15};
    static const uint32_t places[6] = {0, 0, 1, 2, 2, 2};
    if (!is_finite(bytes)) return;
    for (uint32_t at = 0; at < 6; ++at) {
        struct decimal_text d;
        struct number_digits r = decimal_round(&d, bytes / sizes[at], 0, 0, places[at]);
        if (r.whole.length > 3 && at + 1 < 6) continue;
        struct slice before, after, minus, end;
        around(unit_form(w, at, r.whole, r.fraction), &before, &after);
        bool signed_count = bytes < 0.0 && !slice_is(r.whole, "0");
        around(signed_count ? w->negative : TEXT("{#}"), &minus, &end);
        put(b, before);
        put(b, minus);
        write_locale_body(b, w->number, r.whole, r.fraction, 1);
        put(b, end);
        put(b, after);
        return;
    }
}

// The join without its trailing hyphens, which a join with no digits does not keep.
static struct slice without_hyphens(struct slice text) {
    uint32_t length = text.length;
    while (length && text.at[length - 1] == '-')
        --length;
    return (struct slice){text.at, length};
}

// Milliseconds as whole hours, minutes and seconds, without the parts that are zero. A length shorter
// than the smallest unit asked for is shown in seconds.
bool units_duration(double ms, struct slice style, struct slice units, const struct unit_words *w,
                    struct builder *b) {
    uint32_t first;
    if (slice_is(style, "short"))
        first = 0;
    else if (slice_is(style, "long"))
        first = 6;
    else
        return false;
    bool hours;
    uint32_t last;
    if (units.length == 0 || slice_is(units, "hours-minutes")) {
        hours = true;
        last = 1;
    } else if (slice_is(units, "hours-minutes-seconds")) {
        hours = true;
        last = 2;
    } else if (slice_is(units, "minutes")) {
        hours = false;
        last = 1;
    } else {
        return false;
    }
    if (!is_finite(ms)) return true;
    double seconds = __builtin_floor(__builtin_floor(__builtin_fabs(ms)) / 1000.0);
    double counts[3];
    counts[0] = hours ? __builtin_floor(seconds / 3600.0) : 0.0;
    counts[1] = __builtin_floor((seconds - counts[0] * 3600.0) / 60.0);
    counts[2] = seconds - __builtin_floor(seconds / 60.0) * 60.0;
    uint32_t shown[3], count = 0;
    for (uint32_t i = 0; i <= last; ++i) {
        if (counts[i] > 0.0) shown[count++] = i;
    }
    if (count == 0) shown[count++] = seconds > 0.0 ? 2 : last;
    bool signed_count = ms < 0.0 && seconds > 0.0;
    struct slice before, after, minus, end;
    around(signed_count ? w->negative : TEXT("{#}"), &minus, &end);
    put(b, minus);
    for (uint32_t i = 0; i < count; ++i) {
        struct decimal_text d;
        struct number_digits r = decimal_round(&d, counts[shown[i]], 0, 0, 0);
        struct slice form = unit_form(w, first + shown[i], r.whole, r.fraction);
        if (i > 0) {
            // The join before part i: the word after the first part of two, or after the first or the
            // second of three.
            uint32_t join_at = first + 3 + (count == 2 ? 0 : i);
            struct slice join = unit_form(w, join_at, TEXT("0"), TEXT(""));
            // A join after a number keeps its hyphen; one after a word does not (Hebrew).
            put(b, has_digits(form) ? join : without_hyphens(join));
        }
        around(form, &before, &after);
        put(b, before);
        if (has_digits(form)) write_locale_body(b, w->number, r.whole, r.fraction, 1);
        put(b, after);
    }
    put(b, end);
    return true;
}

// Milliseconds from now as a rounded count of one unit: the one asked for, or the largest that fits.
// A time that rounds to zero in the unit asked for takes a smaller one.
bool units_relative(double ms, struct slice unit, const struct unit_words *w, struct builder *b) {
    int asked = -1;
    for (uint32_t i = 0; i < 6; ++i) {
        if (slice_is(unit, RELATIVE_UNITS[i].name)) asked = (int)i;
    }
    if (asked < 0 && unit.length != 0) return false;
    if (!is_finite(ms)) return true;
    int at = asked >= 0 && relative_count(ms, (uint32_t)asked) > 0.0 ? asked : -1;
    for (uint32_t i = 0; i < 6 && at < 0; ++i) {
        if (relative_count(ms, i) < RELATIVE_UNITS[i].carry) at = (int)i;
    }
    if (at < 0) return false;
    double count = relative_count(ms, (uint32_t)at);
    struct decimal_text d;
    struct number_digits r = decimal_round(&d, count, 0, 0, 0);
    uint32_t index = count == 0.0 ? 0 : 1 + (uint32_t)at + (ms < 0.0 ? 6 : 0);
    struct slice form = unit_form(w, index, r.whole, r.fraction);
    struct slice before, after;
    around(form, &before, &after);
    put(b, before);
    if (has_digits(form)) write_locale_body(b, w->number, r.whole, r.fraction, 1);
    put(b, after);
    return true;
}
