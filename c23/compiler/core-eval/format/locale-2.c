// engine/core-eval/src/format/locale.rs
#include "../core-eval.h"

static struct slice_slice_slice_triple_option locale_take_symbols(struct slice_list *it);
static size_t locale_digits_value(struct u8_list digits);

// The record's digits and symbols, which a `Words` writes its numbers with.
struct locale_words_digits {
    struct slice_x10 digits;
    struct slice_slice_slice_triple symbols;
};

static void locale_words_write_digits(void *context, struct u8_list int_, struct u8_list frac,
                                      struct builder *out) {
    const struct locale_words_digits *d = context;
    struct buf number = {};
    core_eval_locale_record_write_body_in(&d->digits, int_, frac, 1, d->symbols, &number);
    put(out, buf_as_str(&number));
}

// The `Words` of field `field` of `data`; false when the text has no such field.
static bool locale_words_at(struct slice data, size_t field, struct locale_words_digits *digits,
                            struct words *words) {
    struct slice_list fields = slice_split(data, TEXT("\x1e"));
    if (field >= fields.count)
        return false;
    struct core_eval_locale_record r = locale_record(data);
    digits->digits = core_eval_locale_record_digits(&r);
    digits->symbols = core_eval_locale_record_symbols(&r);
    *words = (struct words){
        .forms = fields.at[field],
        .negative =
            core_eval_locale_record_signed(core_eval_locale_record_get(&r, LOCALE_FIELD_DECIMAL_STYLE), true),
        .digits = locale_words_write_digits,
        .digits_context = digits,
    };
    return true;
}

// locale.rs:363-376
struct plan_value_option_option locale_with_words_plan_value_option(
    struct slice data, size_t field, struct plan_value_option (*write)(void *context, const struct words *),
    void *context) {
    struct locale_words_digits digits = {};
    struct words words;
    if (!locale_words_at(data, field, &digits, &words))
        return (struct plan_value_option_option){};
    return (struct plan_value_option_option){true, write(context, &words)};
}

// locale.rs:363-376
struct slice_option locale_with_words_slice(struct slice data, size_t field,
                                            struct slice (*write)(void *context, const struct words *),
                                            void *context) {
    struct locale_words_digits digits = {};
    struct words words;
    if (!locale_words_at(data, field, &digits, &words))
        return (struct slice_option){};
    return (struct slice_option){true, write(context, &words)};
}

// locale.rs:378-380
static struct slice_slice_slice_triple_option locale_take_symbols(struct slice_list *it) {
    struct slice *decimal = POP_FRONT(it);
    struct slice *group = decimal ? POP_FRONT(it) : nullptr;
    struct slice *grouping = group ? POP_FRONT(it) : nullptr;
    if (!grouping)
        return (struct slice_slice_slice_triple_option){};
    return (struct slice_slice_slice_triple_option){true, {*decimal, *group, *grouping}};
}

// The number of `locale_styled`, written through `write_pair`.
struct locale_styled_capture {
    struct slice_x10 digits;
    struct slice_slice_slice_triple symbols;
    struct slice_option symbol;
    struct u8_list int_, frac;
};

static void locale_styled_write(void *context, bool is_sym, struct buf *out) {
    const struct locale_styled_capture *c = context;
    if (is_sym)
        buf_push_str(out, c->symbol.some ? c->symbol.value : TEXT(""));
    else
        core_eval_locale_record_write_body_in(&c->digits, c->int_, c->frac, 1, c->symbols, out);
}

// locale.rs:382-427
bool locale_styled(struct core_eval_locale_record *r, double n, struct slice style, struct slice code,
                   struct size_option exact_digits, struct buf *out) {
    struct slice pair;
    struct slice_option symbol = {};
    struct slice_slice_slice_triple symbols;
    size_t min, max, shift;
    if (slice_is(style, "decimal")) {
        min = exact_digits.some ? exact_digits.value : 0;
        max = exact_digits.some ? exact_digits.value : 3;
        symbols = core_eval_locale_record_symbols(r);
        pair = core_eval_locale_record_get(r, LOCALE_FIELD_DECIMAL_STYLE);
        shift = 0;
    } else if (slice_is(style, "percent")) {
        pair = core_eval_locale_record_get(r, LOCALE_FIELD_PERCENT);
        struct slice_list parts = slice_split(pair, TEXT("\x1f"));
        (void)POP_FRONT(&parts);
        (void)POP_FRONT(&parts);
        struct slice_slice_slice_triple_option take = locale_take_symbols(&parts);
        if (!take.some)
            return false;
        symbols = take.value;
        min = exact_digits.some ? exact_digits.value : 0;
        max = min;
        symbol = (struct slice_option){true, TEXT("")};
        shift = 2;
    } else if (slice_is(style, "currency")) {
        size_t i = 0;
        while (i < CURRENCIES.count && !slice_equal(CURRENCIES.at[i].first, code))
            i++;
        if (i == CURRENCIES.count)
            return false;
        struct slice_list item =
            slice_split(core_eval_locale_record_item(r, LOCALE_FIELD_CURRENCIES, i), TEXT("\x1d"));
        struct slice *template_ = POP_FRONT(&item);
        if (!template_)
            return false;
        struct slice *currency_symbol = POP_FRONT(&item);
        if (!currency_symbol)
            return false;
        struct slice_slice_slice_triple_option take = locale_take_symbols(&item);
        if (!take.some)
            return false;
        size_t template_index;
        if (!slice_size(*template_, &template_index))
            return false;
        pair = core_eval_locale_record_item(r, LOCALE_FIELD_CURRENCY_TEMPLATES, template_index);
        symbol = (struct slice_option){true, *currency_symbol};
        symbols = take.value;
        min = CURRENCIES.at[i].third;
        max = min;
        shift = 0;
    } else {
        return false;
    }
    if (!isfinite(n))
        return true;
    struct slice_x10 digit_map = core_eval_locale_record_digits(r);
    struct slice tpl = core_eval_locale_record_signed(pair, signbit(n) != 0);
    struct slice sym_tag = symbol.some ? TEXT("{¤}") : TEXT("");
    struct decimal decimal = DECIMAL_EMPTY;
    struct u8_list_u8_list_pair rounded = decimal_rounded(&decimal, n, shift, min, max);
    struct locale_styled_capture c = {digit_map, symbols, symbol, rounded.first, rounded.second};
    locale_write_pair(tpl, TEXT("{#}"), sym_tag, out, locale_styled_write, &c);
    return true;
}

// The body of `locale_compact`: the number, written with the template of its magnitude.
struct locale_compact_capture {
    struct slice template;
    struct slice_x10 digits;
    struct slice_slice_slice_triple symbols;
    struct u8_list int_, kept;
};

static void locale_compact_body(void *context, bool unused, struct buf *out) {
    (void)unused;
    const struct locale_compact_capture *c = context;
    core_eval_locale_record_write_body_in(&c->digits, c->int_, c->kept, 2, c->symbols, out);
}

static void locale_compact_template(void *context, bool unused, struct buf *out) {
    (void)unused;
    const struct locale_compact_capture *c = context;
    locale_write_pair(c->template, TEXT("{#}"), TEXT(""), out, locale_compact_body, (void *)c);
}

// The plural category letter of a number, as `category`.
// locale.rs:468-476
uint32_t locale_category(struct core_eval_locale_record *r, struct u8_list int_, struct u8_list kept);
// locale.rs:485-493
uint32_t locale_whole_category(struct slice letters, struct u8_list int_);

// locale.rs:429-466
void locale_compact(struct core_eval_locale_record *r, double n, struct buf *out) {
    if (!isfinite(n))
        return;
    struct decimal decimal = DECIMAL_EMPTY;
    struct size_u8_list_pair shortest = decimal_shortest(&decimal, n);
    size_t int_len = shortest.first;
    struct u8_list digits = shortest.second;
    // Magnitudes above the table use the last entry.
    struct slice_list compact_entries =
        slice_split(core_eval_locale_record_get(r, LOCALE_FIELD_COMPACT), TEXT("\x1f"));
    size_t taken = compact_entries.count < int_len ? compact_entries.count : int_len;
    size_t magnitude = 0;
    struct slice entry = {};
    if (taken) {
        magnitude = taken - 1;
        entry = compact_entries.at[taken - 1];
    }
    struct slice_list parts = slice_split(entry, TEXT("\x1d"));
    struct slice *first_part = POP_FRONT(&parts);
    size_t shown_value = 0;
    bool shown = first_part && slice_size(*first_part, &shown_value);
    size_t moved = 0;
    if (shown && magnitude + 1 > shown_value)
        moved = magnitude + 1 - shown_value;
    size_t cut = int_len - moved;
    struct u8_list_u8_list_pair cut_parts = format_compact_parts(digits, cut);
    struct u8_list int_ = cut_parts.first;
    struct u8_list kept = cut_parts.second;
    struct slice template = TEXT("{#}");
    if (shown) {
        struct slice *other_part = POP_FRONT(&parts);
        struct slice other = other_part ? *other_part : TEXT("{#}");
        uint32_t cat = locale_category(r, int_, kept);
        struct builder cat_builder = {};
        put_code_point(&cat_builder, cat);
        struct slice cat_text = built(&cat_builder);
        template = other;
        for (struct slice *p = POP_FRONT(&parts); p; p = POP_FRONT(&parts)) {
            struct slice rest;
            if (slice_strip_prefix(*p, cat_text, &rest)) {
                template = rest;
                break;
            }
        }
    }
    struct slice_x10 digit_map = core_eval_locale_record_digits(r);
    struct slice_slice_slice_triple symbols = core_eval_locale_record_symbols(r);
    struct slice outer = TEXT("{#}");
    if (n < 0.0)
        outer =
            core_eval_locale_record_signed(core_eval_locale_record_get(r, LOCALE_FIELD_DECIMAL_STYLE), true);
    struct locale_compact_capture c = {template, digit_map, symbols, int_, kept};
    locale_write_pair(outer, TEXT("{#}"), TEXT(""), out, locale_compact_template, &c);
}

// locale.rs:468-476
uint32_t locale_category(struct core_eval_locale_record *r, struct u8_list int_, struct u8_list kept) {
    struct slice_list tables =
        slice_split(core_eval_locale_record_get(r, LOCALE_FIELD_PLURALS), TEXT("\x1f"));
    struct slice whole = tables.count ? tables.at[0] : TEXT("");
    struct slice tenths = tables.count > 1 ? tables.at[1] : TEXT("");
    if (!kept.count)
        return locale_whole_category(whole, int_);
    size_t from = int_.count > 0 ? int_.count - 1 : 0;
    size_t digit = (uint8_t)(kept.at[0] - '0');
    size_t i = locale_digits_value(SUBLIST(int_, from, int_.count)) * 10 + digit - 10;
    return i < tenths.length ? (uint8_t)tenths.at[i] : 'x';
}

// locale.rs:478-482
static size_t locale_digits_value(struct u8_list digits) {
    size_t v = 0;
    EACH (d, digits)
        v = v * 10 + (uint8_t)(*d - '0');
    return v;
}

// locale.rs:485-493
uint32_t locale_whole_category(struct slice letters, struct u8_list int_) {
    size_t from = int_.count > 3 ? int_.count - 3 : 0;
    size_t last = locale_digits_value(SUBLIST(int_, from, int_.count));
    size_t i = int_.count <= 3 && last < 200 ? last : 100 + last % 100;
    return i < letters.length ? (uint8_t)letters.at[i] : 'x';
}

// The `rem_euclid` of two integers.
static int64_t locale_rem_euclid(int64_t value, int64_t by) {
    int64_t r = value % by;
    return r < 0 ? r + by : r;
}

// The `index`th piece of `text` split at unit separators, or empty.
static struct slice locale_piece(struct slice text, size_t index) {
    struct slice_list pieces = slice_split(text, TEXT("\x1f"));
    return index < pieces.count ? pieces.at[index] : TEXT("");
}

// locale.rs:495-560
void locale_fill_into(const struct slice_x10 *digits, struct slice rest, double wall, struct slice names,
                      struct slice periods, struct buf *out) {
    int64_t days = format_day_index(wall);
    struct i64_u32_u32_triple date = date_civil(days);
    int64_t year = date.first;
    uint32_t month = date.second, day = date.third;
    double rem = fmod(wall, 86400000.0);
    if (rem < 0.0)
        rem += 86400000.0;
    double minutes_f = rem / 60000.0;
    uint32_t minutes = rem >= 86400000.0 || !(minutes_f >= 0.0) ? 0 : (uint32_t)minutes_f;
    uint32_t hour = minutes / 60, minute = minutes % 60;
    for (;;) {
        uint32_t open = slice_find(rest, TEXT("{"), 0);
        if (open == NONE)
            break;
        uint32_t close = slice_find(slice_from(rest, open), TEXT("}"), 0);
        if (close == NONE)
            break;
        buf_push_str(out, slice_to(rest, open));
        struct slice field = slice_range(rest, open + 1, open + close);
        rest = slice_from(rest, open + close + 1);
        if (slice_is(field, "y")) {
            locale_push_u32(digits, (uint32_t)year, 1, out);
        } else if (slice_is(field, "yy")) {
            locale_push_u32(digits, (uint32_t)locale_rem_euclid(year, 100), 2, out);
        } else if (slice_in(field, "M", "MM")) {
            locale_push_u32(digits, month, field.length, out);
        } else if (slice_in(field, "d", "dd")) {
            locale_push_u32(digits, day, field.length, out);
        } else if (slice_in(field, "h", "hh")) {
            locale_push_u32(digits, (hour + 11) % 12 + 1, field.length, out);
        } else if (slice_in(field, "H", "HH")) {
            locale_push_u32(digits, hour, field.length, out);
        } else if (slice_in(field, "K", "KK")) {
            locale_push_u32(digits, hour % 12, field.length, out);
        } else if (slice_in(field, "k", "kk")) {
            locale_push_u32(digits, (hour + 23) % 24 + 1, field.length, out);
        } else if (slice_in(field, "m", "mm")) {
            locale_push_u32(digits, minute, field.length, out);
        } else if (slice_in(field, "N", "R")) {
            buf_push_str(out, locale_piece(names, (size_t)month - 1));
        } else if (slice_is(field, "E")) {
            size_t idx = 12 + (size_t)locale_rem_euclid(days + 4, 7);
            buf_push_str(out, locale_piece(names, idx));
        } else if (slice_is(field, "a")) {
            struct slice name_found = {};
            struct slice_list pieces = slice_split(periods, TEXT("\x1f"));
            EACH (piece, pieces) {
                struct slice from_text, name;
                if (!slice_split_once(*piece, TEXT("\x1d"), &from_text, &name))
                    continue;
                uint32_t from_value;
                if (!slice_u32(from_text, &from_value) || from_value > minutes)
                    break;
                name_found = name;
            }
            buf_push_str(out, name_found);
        } else {
            buf_push_str(out, TEXT("{"));
            buf_push_str(out, field);
            buf_push_str(out, TEXT("}"));
        }
    }
    buf_push_str(out, rest);
}

// locale.rs:562-565
void locale_write_date(struct core_eval_locale_record *r, double wall,
                       struct locale_field_locale_field_pair arg2, struct buf *out) {
    struct slice_x10 digits = core_eval_locale_record_digits(r);
    struct slice tpl = core_eval_locale_record_get(r, arg2.first);
    struct slice names = core_eval_locale_record_get(r, arg2.second);
    locale_fill_into(&digits, tpl, wall, names, TEXT(""), out);
}

// locale.rs:567-579
void locale_write_time(struct core_eval_locale_record *r, double wall, struct slice_option cycle, bool two,
                       struct buf *out) {
    bool h12 = cycle.some && slice_is(cycle.value, "h12");
    bool h23 = cycle.some && slice_is(cycle.value, "h23");
    enum locale_field t, p;
    if (!two) {
        t = h12 ? LOCALE_FIELD_TIME12 : h23 ? LOCALE_FIELD_TIME23 : LOCALE_FIELD_TIME;
        p = h12 ? LOCALE_FIELD_TIME12_PERIODS : h23 ? LOCALE_FIELD_TIME23_PERIODS : LOCALE_FIELD_TIME_PERIODS;
    } else {
        t = h12 ? LOCALE_FIELD_TIME2_DIGIT12 : h23 ? LOCALE_FIELD_TIME2_DIGIT23 : LOCALE_FIELD_TIME2_DIGIT;
        p = h12   ? LOCALE_FIELD_TIME2_DIGIT12_PERIODS
            : h23 ? LOCALE_FIELD_TIME2_DIGIT23_PERIODS
                  : LOCALE_FIELD_TIME2_DIGIT_PERIODS;
    }
    struct slice_x10 digits = core_eval_locale_record_digits(r);
    struct slice tpl = core_eval_locale_record_get(r, t);
    struct slice periods = core_eval_locale_record_get(r, p);
    locale_fill_into(&digits, tpl, wall, TEXT(""), periods, out);
}

// The `write_day` of `locale_day`: the day's name, or its date.
static void locale_day_write_day(struct core_eval_locale_record *r, int64_t apart, double wall,
                                 struct buf *out) {
    if (apart == 0)
        buf_push_str(out, core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 0));
    else if (apart == -1)
        buf_push_str(out, core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 1));
    else if (apart == 1)
        buf_push_str(out, core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 2));
    else
        locale_write_date(
            r, wall, (struct locale_field_locale_field_pair){LOCALE_FIELD_MEDIUM, LOCALE_FIELD_MEDIUM_NAMES},
            out);
}

struct locale_day_capture {
    struct core_eval_locale_record *r;
    int64_t apart;
    double wall;
    struct slice_option cycle;
};

static void locale_day_pair(void *context, bool is_day, struct buf *out) {
    const struct locale_day_capture *c = context;
    if (is_day)
        locale_day_write_day(c->r, c->apart, c->wall, out);
    else
        locale_write_time(c->r, c->wall, c->cycle, false, out);
}

// locale.rs:581-636
struct plan_value locale_day(struct core_eval_locale_record *r, double then, double now, double offset,
                             struct slice mode, struct slice_option cycle) {
    struct f64_option wall_option = time_wall_ms(then, offset);
    struct f64_option today_option = time_wall_ms(now, offset);
    if (!wall_option.some || !today_option.some)
        return plan_value_str(TEXT(""));
    double wall = wall_option.value, today = today_option.value;
    int64_t days = format_day_index(wall), today_days = format_day_index(today);
    int64_t apart = days - today_days;
    size_t wd = (size_t)locale_rem_euclid(days + 4, 7);
    struct buf out = {};
    if (slice_is(mode, "section")) {
        if (apart == 0)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 0));
        if (apart == -1)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 1));
        if (apart == 1)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 2));
        if (apart >= -6 && apart <= 6)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_WEEKDAY_LABELS, wd));
        if (date_civil(days).first == date_civil(today_days).first)
            locale_write_date(r, wall,
                              (struct locale_field_locale_field_pair){LOCALE_FIELD_WEEKDAY_DATE,
                                                                      LOCALE_FIELD_WEEKDAY_DATE_NAMES},
                              &out);
        else
            locale_write_date(r, wall,
                              (struct locale_field_locale_field_pair){LOCALE_FIELD_WEEKDAY_YEAR,
                                                                      LOCALE_FIELD_WEEKDAY_YEAR_NAMES},
                              &out);
        return plan_value_str(slice_copy(buf_as_str(&out)));
    }
    if (slice_is(mode, "list")) {
        if (apart == 0)
            locale_write_time(r, wall, cycle, false, &out);
        else if (apart == -1)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_DAYS, 1));
        else if (apart >= -6 && apart <= -2)
            return plan_value_str(core_eval_locale_record_item(r, LOCALE_FIELD_WEEKDAYS, wd));
        else
            locale_write_date(
                r, wall,
                (struct locale_field_locale_field_pair){LOCALE_FIELD_SHORT, LOCALE_FIELD_SHORT_NAMES}, &out);
        return plan_value_str(slice_copy(buf_as_str(&out)));
    }
    if (slice_is(mode, "day")) {
        locale_day_write_day(r, apart, wall, &out);
    } else {
        struct locale_day_capture c = {r, apart, wall, cycle};
        locale_write_pair(core_eval_locale_record_get(r, LOCALE_FIELD_DATE_TIME), TEXT("{T}"), TEXT("{D}"),
                          &out, locale_day_pair, &c);
    }
    return plan_value_str(slice_copy(buf_as_str(&out)));
}
