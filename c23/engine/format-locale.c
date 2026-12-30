// Formatting in locales other than en-US, from the record that the compiler writes for each strings
// table (contract/lower/src/formats.rs). The record is one string of fields separated by U+001E; a
// list's items are separated by U+001F and an item's parts by U+001D. A template's `{#}` is a
// number's digits, `{¤}` its currency symbol, `{D}` and `{T}` a date and a time; `{y}`, `{M}`, `{d}`
// and the other date and time letters are the fields of the wall time, and other text is literal.
#include "format.h"
#include "../compiler/stdlib/stdlib.h"

// The record's fields, in the order the compiler writes them.
enum field : uint8_t {
    F_DIGITS,
    F_DECIMAL,
    F_GROUP,
    F_GROUPING,
    F_DECIMAL_STYLE,
    F_PERCENT,
    F_CURRENCY_TEMPLATES,
    F_CURRENCIES,
    F_COMPACT,
    F_PLURALS,
    F_MEDIUM,
    F_MEDIUM_NAMES,
    F_MONTH_YEAR,
    F_MONTH_YEAR_NAMES,
    F_SHORT,
    F_SHORT_NAMES,
    F_WEEKDAYS,
    F_TIME,
    F_TIME_PERIODS,
    F_TIME12,
    F_TIME12_PERIODS,
    F_TIME23,
    F_TIME23_PERIODS,
    F_DATE_TIME,
    F_DAYS,
    F_WEEKDAY_DATE,
    F_WEEKDAY_DATE_NAMES,
    F_WEEKDAY_YEAR,
    F_WEEKDAY_YEAR_NAMES,
    F_WEEKDAY_LABELS,
    F_MONTH_DAY,
    F_MONTH_DAY_NAMES,
    F_TIME2_DIGIT,
    F_TIME2_DIGIT_PERIODS,
    F_TIME2_DIGIT12,
    F_TIME2_DIGIT12_PERIODS,
    F_TIME2_DIGIT23,
    F_TIME2_DIGIT23_PERIODS,
    F_WEEKDAYS_NARROW,
    F_MONTHS,
    F_MONTHS_SHORT,
    F_WEEKDAYS_SHORT,
    F_RANGES,
    F_FULL,
    F_FILE_SIZES,
    F_DURATIONS,
    F_RELATIVE_TIMES,
};

// The hour cycle a table name or a tag forces.
enum cycle : uint8_t { CYCLE_NONE, CYCLE_H12, CYCLE_H23 };

// A table's record, its number symbols and its hour cycle.
struct locale_text {
    struct slice data;
    struct locale_number number;
    enum cycle cycle;
};

// The arguments of a template fill: a number's parts, a symbol, a template to fill again.
struct body_context {
    const struct locale_number *number;
    struct slice whole, fraction, symbol, template;
    uint32_t least;
};

// What `formatDay` needs of its instant.
struct day_context {
    const struct locale_text *t;
    double wall;
    int64_t apart;
    uint32_t weekday;
};

typedef void fill_fn(struct builder *b, bool second, void *context);

static uint32_t find_byte(struct slice text, char c, uint32_t from) {
    for (uint32_t i = from; i < text.length; ++i) {
        if (text.at[i] == c) return i;
    }
    return NONE;
}

// ASCII letters compare without case.
static bool ascii_equal(struct slice text, const char *lower) {
    uint32_t i = 0;
    for (; lower[i]; ++i) {
        if (i >= text.length) return false;
        char c = text.at[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
        if (c != lower[i]) return false;
    }
    return i == text.length;
}

bool next_piece(struct pieces *p, uint8_t first, uint8_t second, struct slice *out) {
    if (p->done) return false;
    for (uint32_t i = 0; i < p->rest.length; ++i) {
        uint8_t c = (uint8_t)p->rest.at[i];
        if (c == first || (second && c == second)) {
            *out = (struct slice){p->rest.at, i};
            p->rest = slice_from(p->rest, i + 1);
            return true;
        }
    }
    *out = p->rest;
    p->done = true;
    return true;
}

bool nth_piece(struct slice text, uint8_t first, uint8_t second, uint32_t index, struct slice *out) {
    struct pieces p = {text, false};
    for (uint32_t i = 0;; ++i) {
        if (!next_piece(&p, first, second, out)) return false;
        if (i == index) return true;
    }
}

// A field of the record, `""` when the record has no such field.
static struct slice record_field(struct slice data, enum field f) {
    struct slice text;
    return nth_piece(data, 0x1e, 0, f, &text) ? text : TEXT("");
}

static bool has_field(struct slice data, enum field f) {
    struct slice text;
    return nth_piece(data, 0x1e, 0, f, &text);
}

// An item of a list field, `""` past its end.
static struct slice item(struct slice list, uint32_t index) {
    struct slice text;
    return nth_piece(list, 0x1f, 0, index, &text) ? text : TEXT("");
}

// The rest of a text after its first `count` separators, or false when it has fewer.
static bool after_separators(struct slice text, char sep, uint32_t count, struct slice *out) {
    uint32_t at = 0;
    for (uint32_t k = 0; k < count; ++k) {
        uint32_t found = find_byte(text, sep, at);
        if (found == NONE) return false;
        at = found + 1;
    }
    *out = slice_from(text, at);
    return true;
}

// An unsigned integer: an optional `+` and digits, no more than `max`.
static bool parse_unsigned(struct slice text, uint64_t max, uint64_t *out) {
    uint32_t at = text.length && text.at[0] == '+' ? 1 : 0;
    if (at == text.length) return false;
    uint64_t value = 0;
    for (; at < text.length; ++at) {
        if (!is_digit(text.at[at])) return false;
        uint64_t digit = (uint64_t)(text.at[at] - '0');
        if (value > (max - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

static uint64_t digits_value(struct slice digits) {
    uint64_t value = 0;
    for (uint32_t i = 0; i < digits.length; ++i)
        value = value * 10 + (uint64_t)(digits.at[i] - '0');
    return value;
}

// The hour cycle that a name after a space gives: `h12` or `h23`, exactly.
static enum cycle named_cycle(struct slice name, bool exact) {
    bool h12 = exact ? slice_is(name, "h12") : ascii_equal(name, "h12");
    bool h23 = exact ? slice_is(name, "h23") : ascii_equal(name, "h23");
    return h12 ? CYCLE_H12 : h23 ? CYCLE_H23 : CYCLE_NONE;
}

// The hour cycle a tag forces with its `hc` key, in its `-u-` extension.
static enum cycle tag_cycle(struct slice tag) {
    uint32_t at = slice_find(tag, TEXT("-u-"), 0);
    if (at == NONE) return CYCLE_NONE;
    struct pieces subtags = {slice_from(tag, at + 3), false};
    struct slice key, value;
    while (next_piece(&subtags, '-', 0, &key)) {
        if (!ascii_equal(key, "hc")) continue;
        if (!next_piece(&subtags, '-', 0, &value)) return CYCLE_NONE;
        return named_cycle(value, false);
    }
    return CYCLE_NONE;
}

// The record and the hour cycle of a format locale: the table's whole name, then after a space the
// cycle the viewer forces, or the table's own name with the cycle of its tag. False when the plan
// has no table of that name or the table has no data.
static bool locale_table(const struct plan *p, struct slice locale, struct slice *data, enum cycle *cycle) {
    struct slice table = locale;
    uint32_t space = find_byte(locale, ' ', 0);
    if (space != NONE) {
        table = (struct slice){locale.at, space};
        *cycle = named_cycle(slice_from(locale, space + 1), true);
    } else {
        *cycle = tag_cycle(locale);
    }
    for (uint32_t i = 0; i < p->count[TABLE_LOCALES]; ++i) {
        if (!slice_equal(plan_string(p, locales_name(p, i)), table)) continue;
        *data = plan_string(p, locales_format(p, i));
        return data->length != 0;
    }
    return false;
}

// The number symbols of a record: its ten digits (the ones of the code points in its digits field)
// and the decimal and group symbols with the grouping.
static struct locale_number number_of(struct slice data) {
    struct locale_number n;
    for (uint32_t k = 0; k < 10; ++k)
        n.digit[k] = TEXT("");
    struct slice digits = record_field(data, F_DIGITS);
    uint32_t at = 0;
    for (uint32_t k = 0; k < 10 && at < digits.length; ++k) {
        uint32_t start = at;
        next_code_point(digits, &at);
        n.digit[k] = (struct slice){digits.at + start, at - start};
    }
    n.decimal = record_field(data, F_DECIMAL);
    n.group = record_field(data, F_GROUP);
    n.grouping = record_field(data, F_GROUPING);
    return n;
}

static void put_digit_run(struct builder *b, const struct locale_number *n, struct slice digits) {
    if (n->digit[0].length == 0) {
        put(b, digits);
        return;
    }
    for (uint32_t i = 0; i < digits.length; ++i)
        put(b, n->digit[(uint8_t)digits.at[i] - '0']);
}

// The size of a group in the grouping text, 3 when the text has none.
static uint32_t group_size(struct slice grouping, uint32_t i) {
    return i < grouping.length ? (uint32_t)((uint8_t)grouping.at[i] - '0') : 3;
}

// Zero is a multiple of zero only.
static bool multiple_of(uint32_t n, uint32_t m) {
    return m == 0 ? n == 0 : n % m == 0;
}

void write_locale_body(struct builder *b, const struct locale_number *n, struct slice whole,
                       struct slice fraction, uint32_t least) {
    uint32_t primary = group_size(n->grouping, 0), secondary = group_size(n->grouping, 1);
    uint32_t fewest = max_u32(least, group_size(n->grouping, 2));
    bool grouped = whole.length >= primary + fewest;
    if (n->digit[0].length == 0 && !grouped) {
        put(b, whole);
    } else {
        for (uint32_t i = 0; i < whole.length; ++i) {
            uint32_t left = whole.length - i;
            if (i > 0 && grouped && left >= primary && multiple_of(left - primary, secondary))
                put(b, n->group);
            put_digit_run(b, n, (struct slice){whole.at + i, 1});
        }
    }
    if (fraction.length) {
        put(b, n->decimal);
        put_digit_run(b, n, fraction);
    }
}

// A number in at least `width` digits, with the locale's digits.
static void put_count(struct builder *b, const struct locale_number *n, uint32_t value, uint32_t width) {
    char buf[10];
    for (uint32_t i = 0; i < 10; ++i)
        buf[i] = '0';
    uint32_t at = 10;
    do {
        buf[--at] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    uint32_t from = min_u32(at, 10 - width);
    put_digit_run(b, n, (struct slice){buf + from, 10 - from});
}

uint8_t whole_category(struct slice letters, struct slice whole) {
    uint32_t start = whole.length > 3 ? whole.length - 3 : 0;
    uint64_t last = digits_value(slice_from(whole, start));
    uint64_t at = whole.length <= 3 && last < 200 ? last : 100 + last % 100;
    return at < letters.length ? (uint8_t)letters.at[at] : 'x';
}

// The plural category of a compact number. With fraction digits shown, it is that of the last
// integer digit and the first fraction digit, from the tenths table.
static uint8_t compact_category(struct slice data, struct slice whole, struct slice fraction) {
    struct pieces tables = {record_field(data, F_PLURALS), false};
    struct slice letters, tenths;
    if (!next_piece(&tables, 0x1f, 0, &letters)) letters = TEXT("");
    if (!next_piece(&tables, 0x1f, 0, &tenths)) tenths = TEXT("");
    if (fraction.length == 0) return whole_category(letters, whole);
    uint32_t last = whole.length ? whole.length - 1 : 0;
    // Unsigned wrap-around is what the index does when the tens digit is zero: no tenth is named.
    uint64_t at = digits_value(slice_from(whole, last)) * 10 + (uint64_t)(fraction.at[0] - '0') - 10;
    return at < tenths.length ? (uint8_t)tenths.at[at] : 'x';
}

// The template of a number's sign: the positive one, or the negative one, of a pair of templates.
static struct slice signed_template(struct slice pair, bool negative) {
    struct slice text;
    return nth_piece(pair, 0x1f, 0x1d, negative ? 1 : 0, &text) ? text : TEXT("{#}");
}

// Writes a template, handing each placeholder of `first` or `second` to `fill`.
static void write_pair(struct builder *b, struct slice tpl, struct slice first, struct slice second,
                       fill_fn *fill, void *context) {
    for (;;) {
        uint32_t open = find_byte(tpl, '{', 0);
        if (open == NONE) {
            put(b, tpl);
            return;
        }
        put(b, (struct slice){tpl.at, open});
        struct slice rest = slice_from(tpl, open);
        if (slice_starts(rest, first)) {
            fill(b, false, context);
            tpl = slice_from(rest, first.length);
        } else if (second.length && slice_starts(rest, second)) {
            fill(b, true, context);
            tpl = slice_from(rest, second.length);
        } else {
            put(b, TEXT("{"));
            tpl = slice_from(rest, 1);
        }
    }
}

// The name of a day period at `minutes` past midnight: the last of the periods that began by then.
static struct slice day_period(struct slice periods, uint32_t minutes) {
    struct slice name = TEXT("");
    struct pieces entries = {periods, false};
    struct slice entry;
    while (next_piece(&entries, 0x1f, 0, &entry)) {
        uint32_t split = find_byte(entry, 0x1d, 0);
        if (split == NONE) continue;
        uint64_t from;
        if (!parse_unsigned((struct slice){entry.at, split}, UINT32_MAX, &from) || from > minutes) break;
        name = slice_from(entry, split + 1);
    }
    return name;
}

// Fills a date or time template from the letters of its wall time. `names` are the month names, then
// the weekday names, and `periods` the day periods.
static void fill_into(struct builder *b, const struct locale_number *n, struct slice rest, double wall,
                      struct slice names, struct slice periods) {
    int64_t days = day_index(wall);
    struct i64_u32_u32_triple date = date_civil(days);
    double rem = __builtin_fmod(wall, 86400000.0);
    if (rem < 0.0) rem += 86400000.0;
    uint32_t minutes = rem >= 86400000.0 ? 0 : (uint32_t)(rem / 60000.0);
    uint32_t hour = minutes / 60, minute = minutes % 60;
    uint32_t weekday = (uint32_t)(((days + 4) % 7 + 7) % 7);
    for (;;) {
        uint32_t open = find_byte(rest, '{', 0);
        if (open == NONE) break;
        uint32_t close = find_byte(rest, '}', open);
        if (close == NONE) break;
        put(b, (struct slice){rest.at, open});
        struct slice name = {rest.at + open + 1, close - open - 1};
        rest = slice_from(rest, close + 1);
        uint32_t width = name.length;
        if (slice_is(name, "y")) {
            put_count(b, n, (uint32_t)date.first, 1);
        } else if (slice_is(name, "yy")) {
            put_count(b, n, (uint32_t)(((date.first % 100) + 100) % 100), 2);
        } else if (slice_is(name, "M") || slice_is(name, "MM")) {
            put_count(b, n, date.second, width);
        } else if (slice_is(name, "d") || slice_is(name, "dd")) {
            put_count(b, n, date.third, width);
        } else if (slice_is(name, "h") || slice_is(name, "hh")) {
            put_count(b, n, (hour + 11) % 12 + 1, width);
        } else if (slice_is(name, "H") || slice_is(name, "HH")) {
            put_count(b, n, hour, width);
        } else if (slice_is(name, "K") || slice_is(name, "KK")) {
            put_count(b, n, hour % 12, width);
        } else if (slice_is(name, "k") || slice_is(name, "kk")) {
            put_count(b, n, (hour + 23) % 24 + 1, width);
        } else if (slice_is(name, "m") || slice_is(name, "mm")) {
            put_count(b, n, minute, width);
        } else if (slice_is(name, "N") || slice_is(name, "R")) {
            put(b, item(names, date.second - 1));
        } else if (slice_is(name, "E")) {
            put(b, item(names, 12 + weekday));
        } else if (slice_is(name, "a")) {
            put(b, day_period(periods, minutes));
        } else {
            put(b, TEXT("{"));
            put(b, name);
            put(b, TEXT("}"));
        }
    }
    put(b, rest);
}

static void write_date(struct builder *b, const struct locale_text *t, double wall, enum field tpl,
                       enum field names) {
    fill_into(b, &t->number, record_field(t->data, tpl), wall, record_field(t->data, names), TEXT(""));
}

// A time in the table's hour cycle, or the two-digit form of it.
static void write_time(struct builder *b, const struct locale_text *t, double wall, bool two_digit) {
    enum field tpl, periods;
    if (!two_digit) {
        if (t->cycle == CYCLE_H12) {
            tpl = F_TIME12;
            periods = F_TIME12_PERIODS;
        } else if (t->cycle == CYCLE_H23) {
            tpl = F_TIME23;
            periods = F_TIME23_PERIODS;
        } else {
            tpl = F_TIME;
            periods = F_TIME_PERIODS;
        }
    } else if (t->cycle == CYCLE_H12) {
        tpl = F_TIME2_DIGIT12;
        periods = F_TIME2_DIGIT12_PERIODS;
    } else if (t->cycle == CYCLE_H23) {
        tpl = F_TIME2_DIGIT23;
        periods = F_TIME2_DIGIT23_PERIODS;
    } else {
        tpl = F_TIME2_DIGIT;
        periods = F_TIME2_DIGIT_PERIODS;
    }
    fill_into(b, &t->number, record_field(t->data, tpl), wall, TEXT(""), record_field(t->data, periods));
}

// Writes the digits of a number, or the symbol for the second placeholder of a template.
static void fill_body(struct builder *b, bool second, void *context) {
    struct body_context *c = context;
    if (second) {
        put(b, c->symbol);
    } else {
        write_locale_body(b, c->number, c->whole, c->fraction, c->least);
    }
}

// The template of a compact number, which holds the digits.
static void fill_compact_template(struct builder *b, bool second, void *context) {
    struct body_context *c = context;
    (void)second;
    write_pair(b, c->template, TEXT("{#}"), TEXT(""), fill_body, c);
}

// The text of a number's compact notation. `1.2K`, `10K`, `0.29`: the magnitude is the last entry for
// the integer digits the number has, and the entry's first part says how many of them are shown.
static void write_compact(struct builder *b, const struct locale_text *t, double n) {
    if (!is_finite(n)) return;
    struct decimal_text text;
    struct decimal_span span = decimal_shortest(&text, n);
    uint32_t int_len = span.length;
    struct pieces entries = {record_field(t->data, F_COMPACT), false};
    uint32_t magnitude = 0;
    struct slice entry = TEXT("");
    for (uint32_t i = 0; i < int_len; ++i) {
        struct slice candidate;
        if (!next_piece(&entries, 0x1f, 0, &candidate)) break;
        magnitude = i;
        entry = candidate;
    }
    struct pieces parts = {entry, false};
    struct slice head;
    next_piece(&parts, 0x1d, 0, &head);
    uint64_t shown_count;
    bool shown = parse_unsigned(head, UINT64_MAX, &shown_count);
    uint64_t moved = 0;
    if (shown && (uint64_t)magnitude + 1 > shown_count) moved = (uint64_t)magnitude + 1 - shown_count;
    uint32_t cut = int_len - (uint32_t)moved;
    struct slice whole = TEXT("0"), fraction = TEXT("");
    uint32_t places = 0;
    struct slice int_part = {span.digits.at, cut};
    struct slice frac = slice_from(span.digits, cut);
    if (int_part.length == 0) {
        uint32_t zeros = 0;
        while (zeros < frac.length && frac.at[zeros] == '0')
            ++zeros;
        places = zeros + 2;
    } else if (int_part.length == 1) {
        places = 1;
    }
    fraction = trim_fraction((struct slice){frac.at, min_u32(places, frac.length)}, 0);
    if (int_part.length) whole = int_part;
    struct slice template = TEXT("{#}");
    if (shown) {
        struct slice other;
        if (!next_piece(&parts, 0x1d, 0, &other)) other = TEXT("{#}");
        uint8_t category = compact_category(t->data, whole, fraction);
        template = other;
        struct slice part;
        while (next_piece(&parts, 0x1d, 0, &part)) {
            if (part.length && (uint8_t)part.at[0] == category) {
                template = slice_from(part, 1);
                break;
            }
        }
    }
    struct slice outer =
        n < 0.0 ? signed_template(record_field(t->data, F_DECIMAL_STYLE), true) : TEXT("{#}");
    struct body_context body = {&t->number, whole, fraction, TEXT(""), template, 2};
    write_pair(b, outer, TEXT("{#}"), TEXT(""), fill_compact_template, &body);
}

// A number's text in a locale style: `decimal` or `percent` with `digits` places when `exact`, or
// `currency` in the currency `code`. False for a style, code or record that does not fit.
static bool write_styled(struct builder *b, const struct locale_text *t, double n, struct slice style,
                         struct slice code, bool exact, uint32_t digits) {
    struct locale_number number = t->number;
    struct slice pair, symbol = TEXT("");
    bool has_symbol = false;
    uint32_t min, max, shift = 0;
    if (slice_is(style, "decimal")) {
        pair = record_field(t->data, F_DECIMAL_STYLE);
        min = exact ? digits : 0;
        max = exact ? digits : 3;
    } else if (slice_is(style, "percent")) {
        struct slice percent = record_field(t->data, F_PERCENT);
        if (!nth_piece(percent, 0x1f, 0, 2, &number.decimal) || !nth_piece(percent, 0x1f, 0, 3, &number.group)
            || !nth_piece(percent, 0x1f, 0, 4, &number.grouping))
            return false;
        pair = percent;
        has_symbol = true;
        min = exact ? digits : 0;
        max = min;
        shift = 2;
    } else if (slice_is(style, "currency")) {
        uint32_t index, places;
        if (!currency_position(code, &index, &places)) return false;
        struct pieces parts = {item(record_field(t->data, F_CURRENCIES), index), false};
        struct slice template_index, sign;
        if (!next_piece(&parts, 0x1d, 0, &template_index) || !next_piece(&parts, 0x1d, 0, &sign)
            || !next_piece(&parts, 0x1d, 0, &number.decimal) || !next_piece(&parts, 0x1d, 0, &number.group)
            || !next_piece(&parts, 0x1d, 0, &number.grouping))
            return false;
        uint64_t template_at;
        if (!parse_unsigned(template_index, UINT64_MAX, &template_at)) return false;
        pair = template_at <= UINT32_MAX
                   ? item(record_field(t->data, F_CURRENCY_TEMPLATES), (uint32_t)template_at)
                   : TEXT("");
        symbol = sign;
        has_symbol = true;
        min = places;
        max = places;
    } else {
        return false;
    }
    if (!is_finite(n)) return true;
    struct decimal_text text;
    struct number_digits r = decimal_round(&text, n, shift, min, max);
    struct body_context body = {&number, r.whole, r.fraction, symbol, TEXT(""), 1};
    struct slice symbol_tag = has_symbol ? TEXT("{\xc2\xa4}") : TEXT("");
    write_pair(b, signed_template(pair, is_negative(n)), TEXT("{#}"), symbol_tag, fill_body, &body);
    return true;
}

// The unit words of the record's field `f`, with its sign and number symbols. False when it has none.
static bool unit_words_of(const struct locale_text *t, enum field f, struct unit_words *w) {
    if (!has_field(t->data, f)) return false;
    w->forms = record_field(t->data, f);
    w->negative = signed_template(record_field(t->data, F_DECIMAL_STYLE), true);
    w->number = &t->number;
    return true;
}

// The day of an instant as `formatDay` names it, relative to `now`.
static void write_day_name(struct builder *b, const struct day_context *d) {
    if (d->apart == 0) {
        put(b, item(record_field(d->t->data, F_DAYS), 0));
    } else if (d->apart == -1) {
        put(b, item(record_field(d->t->data, F_DAYS), 1));
    } else if (d->apart == 1) {
        put(b, item(record_field(d->t->data, F_DAYS), 2));
    } else {
        write_date(b, d->t, d->wall, F_MEDIUM, F_MEDIUM_NAMES);
    }
}

static void fill_day_time(struct builder *b, bool second, void *context) {
    const struct day_context *d = context;
    if (second) {
        write_day_name(b, d);
    } else {
        write_time(b, d->t, d->wall, false);
    }
}

// `formatDay`'s text for an instant `then` counted from `now` in calendar days, in a mode.
static void write_day(struct builder *b, const struct locale_text *t, double then, double now, double offset,
                      enum day_mode mode) {
    double wall, today;
    if (!wall_of(then, offset, &wall) || !wall_of(now, offset, &today)) return;
    int64_t days = day_index(wall), today_days = day_index(today);
    int64_t apart = days - today_days;
    uint32_t weekday = (uint32_t)(((days + 4) % 7 + 7) % 7);
    struct day_context d = {t, wall, apart, weekday};
    if (mode == DAY_SECTION) {
        if (apart == 0) {
            put(b, item(record_field(t->data, F_DAYS), 0));
        } else if (apart == -1) {
            put(b, item(record_field(t->data, F_DAYS), 1));
        } else if (apart == 1) {
            put(b, item(record_field(t->data, F_DAYS), 2));
        } else if (apart >= -6 && apart <= 6) {
            put(b, item(record_field(t->data, F_WEEKDAY_LABELS), weekday));
        } else if (date_civil(days).first == date_civil(today_days).first) {
            write_date(b, t, wall, F_WEEKDAY_DATE, F_WEEKDAY_DATE_NAMES);
        } else {
            write_date(b, t, wall, F_WEEKDAY_YEAR, F_WEEKDAY_YEAR_NAMES);
        }
    } else if (mode == DAY_LIST) {
        if (apart == 0) {
            write_time(b, t, wall, false);
        } else if (apart == -1) {
            put(b, item(record_field(t->data, F_DAYS), 1));
        } else if (apart >= -6 && apart <= -2) {
            put(b, item(record_field(t->data, F_WEEKDAYS), weekday));
        } else {
            write_date(b, t, wall, F_SHORT, F_SHORT_NAMES);
        }
    } else if (mode == DAY_DAY) {
        write_day_name(b, &d);
    } else {
        write_pair(b, record_field(t->data, F_DATE_TIME), TEXT("{T}"), TEXT("{D}"), fill_day_time, &d);
    }
}

// The name of a standalone date style: a field of the record, and whether it names months.
static bool date_name_field(struct slice style, enum field *f, bool *month) {
    *month = slice_starts(style, TEXT("month"));
    if (slice_is(style, "weekday")) {
        *f = F_WEEKDAYS;
    } else if (slice_is(style, "weekday-narrow")) {
        *f = F_WEEKDAYS_NARROW;
    } else if (slice_is(style, "month")) {
        *f = F_MONTHS;
    } else if (slice_is(style, "month-short")) {
        *f = F_MONTHS_SHORT;
    } else if (slice_is(style, "weekday-short")) {
        *f = F_WEEKDAYS_SHORT;
    } else {
        return false;
    }
    return true;
}

static bool call_time(struct call *c, const struct locale_text *t, struct value *out) {
    struct slice style;
    if (!text_argument(c, 2, &style)) return false;
    bool two_digit;
    if (slice_is(style, "short"))
        two_digit = false;
    else if (slice_is(style, "2-digit"))
        two_digit = true;
    else
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    double epoch, offset;
    if (!number_argument(c, 0, &epoch) || !number_argument(c, 1, &offset)) return false;
    struct builder b = {};
    double wall;
    if (wall_of(epoch, offset, &wall)) write_time(&b, t, wall, two_digit);
    return give_text(c, built(&b), out);
}

static bool call_date(struct call *c, const struct locale_text *t, struct value *out) {
    struct slice style;
    double offset;
    if (!text_argument(c, 2, &style) || !number_argument(c, 1, &offset)) return false;
    double wall = 0.0;
    bool has_wall = date_wall(&c->arguments[0], offset, &wall);
    struct builder b = {};
    enum field names;
    bool month;
    if (slice_is(style, "iso")) {
        put_date_style(&b, style, has_wall, wall);
    } else if (date_name_field(style, &names, &month) && has_field(t->data, names)) {
        if (has_wall) {
            uint32_t index = month ? (uint32_t)(date_civil(day_index(wall)).second - 1)
                                   : (uint32_t)(((day_index(wall) + 4) % 7 + 7) % 7);
            put(&b, item(record_field(t->data, names), index));
        }
    } else if (slice_is(style, "full")) {
        if (has_wall) {
            if (!has_field(t->data, F_FULL)) return refuse_call(c, TRAP_TYPE_MISMATCH);
            struct slice form = record_field(t->data, F_FULL);
            uint32_t split = find_byte(form, 0x1f, 0);
            struct slice template = split == NONE ? form : (struct slice){form.at, split};
            struct slice template_names = split == NONE ? TEXT("") : slice_from(form, split + 1);
            fill_into(&b, &t->number, template, wall, template_names, TEXT(""));
        }
    } else {
        enum field pair, pair_names;
        if (slice_is(style, "medium")) {
            pair = F_MEDIUM;
            pair_names = F_MEDIUM_NAMES;
        } else if (slice_is(style, "month-year")) {
            pair = F_MONTH_YEAR;
            pair_names = F_MONTH_YEAR_NAMES;
        } else if (slice_is(style, "month-day")) {
            pair = F_MONTH_DAY;
            pair_names = F_MONTH_DAY_NAMES;
        } else {
            return refuse_call(c, TRAP_TYPE_MISMATCH);
        }
        if (has_wall) write_date(&b, t, wall, pair, pair_names);
    }
    return give_text(c, built(&b), out);
}

static bool call_date_range(struct call *c, const struct locale_text *t, struct value *out) {
    struct slice style;
    if (!text_argument(c, 2, &style)) return false;
    uint32_t first;
    enum field pair, pair_names;
    if (slice_is(style, "medium")) {
        first = 0;
        pair = F_MEDIUM;
        pair_names = F_MEDIUM_NAMES;
    } else if (slice_is(style, "month-year")) {
        first = 3;
        pair = F_MONTH_YEAR;
        pair_names = F_MONTH_YEAR_NAMES;
    } else if (slice_is(style, "month-day")) {
        first = 6;
        pair = F_MONTH_DAY;
        pair_names = F_MONTH_DAY_NAMES;
    } else {
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
    struct builder b = {};
    double from, to;
    bool has_from = date_wall(&c->arguments[0], 0.0, &from);
    bool has_to = date_wall(&c->arguments[1], 0.0, &to);
    if (has_from && has_to) {
        enum apart_kind apart = apart_of(from, to);
        if (!has_field(t->data, F_RANGES)) return refuse_call(c, TRAP_TYPE_MISMATCH);
        struct slice forms = record_field(t->data, F_RANGES);
        struct slice form = TEXT("");
        if (apart != APART_SAME && !nth_piece(forms, 0x1f, 0, first + (uint32_t)apart - 1, &form))
            return refuse_call(c, TRAP_TYPE_MISMATCH);
        if (form.length == 0) {
            write_date(&b, t, to, pair, pair_names);
        } else {
            struct pieces templates = {form, false};
            struct slice template;
            double walls[2] = {from, to};
            for (uint32_t i = 0; i < 2 && next_piece(&templates, 0x1d, 0, &template); ++i) {
                struct slice names = record_field(t->data, pair_names);
                // The months that a range names otherwise than a date follow the nine forms.
                if (slice_find(template, TEXT("{R}"), 0) != NONE && !after_separators(forms, 0x1f, 9, &names))
                    return refuse_call(c, TRAP_TYPE_MISMATCH);
                fill_into(&b, &t->number, template, walls[i], names, TEXT(""));
            }
        }
    }
    return give_text(c, built(&b), out);
}

static bool call_day(struct call *c, const struct locale_text *t, struct value *out) {
    struct slice style;
    if (!text_argument(c, 3, &style)) return false;
    enum day_mode mode;
    if (slice_is(style, "day"))
        mode = DAY_DAY;
    else if (slice_is(style, "day-time"))
        mode = DAY_DAY_TIME;
    else if (slice_is(style, "list"))
        mode = DAY_LIST;
    else if (slice_is(style, "section"))
        mode = DAY_SECTION;
    else
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    double then, now, offset;
    if (!number_argument(c, 0, &then) || !number_argument(c, 1, &now) || !number_argument(c, 2, &offset))
        return false;
    struct builder b = {};
    write_day(&b, t, then, now, offset, mode);
    return give_text(c, built(&b), out);
}

static bool call_number(struct call *c, const struct locale_text *t, struct value *out) {
    double n;
    struct slice style;
    if (!number_argument(c, 0, &n) || !text_argument(c, 1, &style)) return false;
    const struct value *third = &c->arguments[2];
    struct builder b = {};
    if (slice_is(style, "compact")) {
        write_compact(&b, t, n);
    } else if (slice_is(style, "file")) {
        struct unit_words words;
        if (!unit_words_of(t, F_FILE_SIZES, &words)) return refuse_call(c, TRAP_TYPE_MISMATCH);
        units_file_size(n, &words, &b);
    } else if ((slice_is(style, "decimal") || slice_is(style, "percent")) && third->kind == NUMBER) {
        uint32_t digits;
        if (!whole_within(third->number, 100, &digits)
            || !write_styled(&b, t, n, style, TEXT(""), true, digits))
            return refuse_call(c, TRAP_TYPE_MISMATCH);
    } else {
        struct slice code = third->kind == STRING ? text_of(third) : TEXT("");
        if (!write_styled(&b, t, n, style, code, false, 0)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
    return give_text(c, built(&b), out);
}

static bool call_duration(struct call *c, const struct locale_text *t, struct value *out) {
    double ms;
    struct slice style, units;
    if (!number_argument(c, 0, &ms) || !text_argument(c, 1, &style) || !text_argument(c, 2, &units))
        return false;
    struct unit_words words;
    struct builder b = {};
    if (!unit_words_of(t, F_DURATIONS, &words) || !units_duration(ms, style, units, &words, &b))
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    return give_text(c, built(&b), out);
}

static bool call_relative(struct call *c, const struct locale_text *t, struct value *out) {
    double ms;
    struct slice unit;
    if (!number_argument(c, 0, &ms) || !text_argument(c, 1, &unit)) return false;
    struct unit_words words;
    struct builder b = {};
    if (!unit_words_of(t, F_RELATIVE_TIMES, &words) || !units_relative(ms, unit, &words, &b))
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    return give_text(c, built(&b), out);
}

bool locale_format(struct call *c, enum format_call which, struct slice locale, struct value *out) {
    struct slice data;
    enum cycle cycle;
    if (!locale_table(c->plan, locale, &data, &cycle)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    struct locale_text t = {data, number_of(data), cycle};
    switch (which) {
    case FORMAT_CALL_TIME: return call_time(c, &t, out);
    case FORMAT_CALL_DATE: return call_date(c, &t, out);
    case FORMAT_CALL_DATE_RANGE: return call_date_range(c, &t, out);
    case FORMAT_CALL_DAY: return call_day(c, &t, out);
    case FORMAT_CALL_NUMBER: return call_number(c, &t, out);
    case FORMAT_CALL_DURATION: return call_duration(c, &t, out);
    case FORMAT_CALL_RELATIVE: return call_relative(c, &t, out);
    }
    return refuse_call(c, TRAP_TYPE_MISMATCH);
}
