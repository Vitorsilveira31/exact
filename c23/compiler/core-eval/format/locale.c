// engine/core-eval/src/format/locale.rs
#include "../core-eval.h"

enum : size_t { FIELD_COUNT = 38 };
enum : size_t { RANGES = 42 };

static void locale_push_digits(const struct slice_x10 *table, struct u8_list slice, struct buf *out);

// The text after the `n`th separator (either `a` or `b`), or none when there are fewer.
static struct slice_option after_separators(struct slice text, uint8_t a, uint8_t b, size_t n) {
    if (n == 0)
        return (struct slice_option){true, text};
    size_t seen = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t c = (uint8_t)text.at[i];
        if (c == a || c == b) {
            if (++seen == n)
                return (struct slice_option){true, slice_from(text, i + 1)};
        }
    }
    return (struct slice_option){};
}

// Piece `n` of `text` split at either separator, as `str::split(...).nth(n)`.
static struct slice_option split_nth(struct slice text, uint8_t a, uint8_t b, size_t n) {
    struct slice_option rest = after_separators(text, a, b, n);
    if (!rest.some)
        return rest;
    for (uint32_t i = 0; i < rest.value.length; i++) {
        uint8_t c = (uint8_t)rest.value.at[i];
        if (c == a || c == b)
            return (struct slice_option){true, slice_to(rest.value, i)};
    }
    return rest;
}

static size_t grouping_size(struct slice grouping, size_t i) {
    return i < grouping.length ? (size_t)(uint8_t)((uint8_t)grouping.at[i] - '0') : 3;
}

static bool multiple_of(size_t n, size_t by) {
    return by == 0 ? n == 0 : n % by == 0;
}

struct locale_bytes {
    double bytes;
};

struct locale_arguments {
    struct plan_value_list args;
};

// locale.rs:18-22
struct slice buf_as_str(const struct buf *self) {
    struct slice text = self->third.some
                            ? self->third.value
                            : (struct slice){(const char *)self->first.at, (uint32_t)self->second};
    struct builder b = {};
    put(&b, text);
    return built(&b);
}

// locale.rs:25-40
void buf_push_str(struct buf *self, struct slice s) {
    if (self->third.some) {
        struct builder b = {};
        put(&b, self->third.value);
        put(&b, s);
        self->third.value = built(&b);
        return;
    }
    size_t end = self->second + s.length;
    if (end <= 64) {
        for (uint32_t i = 0; i < s.length; i++)
            self->first.at[self->second + i] = (uint8_t)s.at[i];
        self->second = end;
    } else {
        struct builder b = {};
        put(&b, (struct slice){(const char *)self->first.at, (uint32_t)self->second});
        put(&b, s);
        self->third = (struct slice_option){true, built(&b)};
    }
}

// locale.rs:96-104
static void locale_push_digits(const struct slice_x10 *table, struct u8_list slice, struct buf *out) {
    if (table->at[0].length == 0) {
        buf_push_str(out, (struct slice){(const char *)slice.at, slice.count});
    } else {
        for (uint32_t i = 0; i < slice.count; i++)
            buf_push_str(out, table->at[(size_t)(slice.at[i] - '0')]);
    }
}

// locale.rs:106-118
void locale_push_u32(const struct slice_x10 *table, uint32_t v, size_t width, struct buf *out) {
    uint8_t buf[10];
    for (size_t i = 0; i < 10; i++)
        buf[i] = '0';
    size_t pos = 10;
    do {
        pos--;
        buf[pos] = (uint8_t)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    size_t start = pos < 10 - width ? pos : 10 - width;
    locale_push_digits(table, (struct u8_list){.at = buf + start, .count = (uint32_t)(10 - start)}, out);
}

// locale.rs:127-134
struct slice core_eval_locale_record_get(struct core_eval_locale_record *self, enum locale_field f) {
    size_t target = f;
    while (self->parsed <= target) {
        struct slice *next = POP_FRONT(&self->rest);
        self->fields.at[self->parsed] = next ? *next : (struct slice){};
        self->parsed++;
    }
    return self->fields.at[target];
}

// locale.rs:136-138
struct slice core_eval_locale_record_item(struct core_eval_locale_record *self, enum locale_field f,
                                          size_t i) {
    struct slice_option part = split_nth(core_eval_locale_record_get(self, f), '\x1f', '\x1f', i);
    return part.some ? part.value : (struct slice){};
}

// locale.rs:140-146
struct slice_slice_slice_triple core_eval_locale_record_symbols(struct core_eval_locale_record *self) {
    struct slice decimal = core_eval_locale_record_get(self, LOCALE_FIELD_DECIMAL);
    struct slice group = core_eval_locale_record_get(self, LOCALE_FIELD_GROUP);
    struct slice grouping = core_eval_locale_record_get(self, LOCALE_FIELD_GROUPING);
    return (struct slice_slice_slice_triple){decimal, group, grouping};
}

// locale.rs:148-156
struct slice_x10 core_eval_locale_record_digits(struct core_eval_locale_record *self) {
    struct slice_x10 table = {};
    struct slice digits = core_eval_locale_record_get(self, LOCALE_FIELD_DIGITS);
    size_t k = 0;
    for (uint32_t i = 0; i < digits.length && k < 10;) {
        uint32_t at = i;
        next_code_point(digits, &i);
        table.at[k++] = (struct slice){digits.at + at, i - at};
    }
    return table;
}

// locale.rs:160-188
void core_eval_locale_record_write_body_in(const struct slice_x10 *digits, struct u8_list int_,
                                           struct u8_list frac, size_t least,
                                           struct slice_slice_slice_triple arg4, struct buf *out) {
    struct slice decimal = arg4.first, group = arg4.second, grouping = arg4.third;
    size_t primary = grouping_size(grouping, 0), secondary = grouping_size(grouping, 1);
    size_t tail = grouping_size(grouping, 2);
    if (least > tail)
        tail = least;
    bool grouped = int_.count >= primary + tail;
    if (digits->at[0].length == 0 && !grouped) {
        buf_push_str(out, (struct slice){(const char *)int_.at, int_.count});
    } else {
        for (uint32_t i = 0; i < int_.count; i++) {
            size_t left = int_.count - i;
            if (i > 0 && grouped && left >= primary && multiple_of(left - primary, secondary))
                buf_push_str(out, group);
            locale_push_digits(digits, (struct u8_list){.at = &int_.at[i], .count = 1}, out);
        }
    }
    if (frac.count) {
        buf_push_str(out, decimal);
        locale_push_digits(digits, frac, out);
    }
}

// locale.rs:190-194
struct slice core_eval_locale_record_signed(struct slice pair, bool negative) {
    struct slice_option part = split_nth(pair, '\x1f', '\x1d', negative ? 1 : 0);
    return part.some ? part.value : TEXT("{#}");
}

// locale.rs:197-213
void locale_write_pair(struct slice tpl, struct slice a, struct slice b, struct buf *out,
                       void (*f)(void *context, bool, struct buf *), void *context) {
    for (;;) {
        uint32_t pos = slice_find(tpl, TEXT("{"), 0);
        if (pos == NONE)
            break;
        buf_push_str(out, slice_to(tpl, pos));
        struct slice rest = slice_from(tpl, pos);
        struct slice after;
        if (slice_strip_prefix(rest, a, &after)) {
            f(context, false, out);
            tpl = after;
        } else if (b.length && slice_starts(rest, b)) {
            f(context, true, out);
            tpl = slice_from(rest, b.length);
        } else {
            buf_push_str(out, TEXT("{"));
            tpl = slice_from(rest, 1);
        }
    }
    buf_push_str(out, tpl);
}

// locale.rs:216-224
struct slice_option locale_date_names(struct slice data, struct slice style) {
    size_t field;
    if (slice_is(style, "full"))
        return (struct slice_option){};
    if (slice_is(style, "weekday")) {
        field = LOCALE_FIELD_WEEKDAYS;
    } else if (slice_is(style, "weekday-narrow")) {
        field = FIELD_COUNT;
    } else {
        bool found = false;
        size_t position = 0;
        for (uint32_t i = 0; i < GENERATED_DATE_STYLES.count && !found; i++) {
            if (slice_equal(style, GENERATED_DATE_STYLES.at[i])) {
                found = true;
                position = i;
            }
        }
        if (!found)
            return (struct slice_option){};
        field = FIELD_COUNT + 1 + position;
    }
    return split_nth(data, '\x1e', '\x1e', field);
}

// locale.rs:226-232
struct core_eval_locale_record locale_record(struct slice data) {
    return (struct core_eval_locale_record){
        .rest = slice_split(data, TEXT("\x1e")), .parsed = 0, .fields = {}};
}

// locale.rs:235-266
struct plan_value_option locale_format_date_range(struct plan_value_list args, struct slice data) {
    if (args.count < 3)
        return (struct plan_value_option){};
    struct slice_option style = plan_value_as_str(&args.at[2]);
    if (!style.some)
        return (struct plan_value_option){};
    size_t first;
    struct locale_field_locale_field_pair own;
    if (slice_is(style.value, "medium")) {
        first = 0;
        own = (struct locale_field_locale_field_pair){LOCALE_FIELD_MEDIUM, LOCALE_FIELD_MEDIUM_NAMES};
    } else if (slice_is(style.value, "month-year")) {
        first = 3;
        own = (struct locale_field_locale_field_pair){LOCALE_FIELD_MONTH_YEAR, LOCALE_FIELD_MONTH_YEAR_NAMES};
    } else if (slice_is(style.value, "month-day")) {
        first = 6;
        own = (struct locale_field_locale_field_pair){LOCALE_FIELD_MONTH_DAY, LOCALE_FIELD_MONTH_DAY_NAMES};
    } else {
        return (struct plan_value_option){};
    }
    struct core_eval_locale_record r = locale_record(data);
    struct buf out = {};
    struct f64_f64_apart_triple_option range = format_range(args);
    if (range.some) {
        double from = range.value.first, to = range.value.second;
        enum apart apart = range.value.third;
        struct slice_option forms_opt = split_nth(data, '\x1e', '\x1e', RANGES);
        if (!forms_opt.some)
            return (struct plan_value_option){};
        struct slice forms = forms_opt.value;
        struct slice form = {};
        if (apart != APART_SAME) {
            struct slice_option piece = split_nth(forms, '\x1f', '\x1f', first + apart - 1);
            if (!piece.some)
                return (struct plan_value_option){};
            form = piece.value;
        }
        if (form.length == 0) {
            locale_write_date(&r, to, own, &out);
        } else {
            struct slice_x10 digits = core_eval_locale_record_digits(&r);
            struct slice names = core_eval_locale_record_get(&r, own.second);
            for (size_t k = 0; k < 2; k++) {
                struct slice_option piece = split_nth(form, '\x1d', '\x1d', k);
                if (!piece.some)
                    break;
                struct slice template = piece.value;
                double wall = k == 0 ? from : to;
                struct slice names_here = names;
                if (slice_contains(template, TEXT("{R}"))) {
                    struct slice_option nine = after_separators(forms, '\x1f', '\x1f', 9);
                    if (!nine.some)
                        return (struct plan_value_option){};
                    names_here = nine.value;
                }
                locale_fill_into(&digits, template, wall, names_here, TEXT(""), &out);
            }
        }
    }
    return (struct plan_value_option){true, plan_value_str(buf_as_str(&out))};
}

static struct slice_option arg_style(struct plan_value_list args, uint32_t i) {
    return i < args.count ? plan_value_as_str(&args.at[i]) : (struct slice_option){};
}

static struct f64_option arg_number(struct plan_value_list args, uint32_t i) {
    return i < args.count ? plan_value_as_number(&args.at[i]) : (struct f64_option){};
}

static struct slice locale_write_file_size(void *context, const struct words *words) {
    return units_file_size(((struct locale_bytes *)context)->bytes, words);
}

static struct plan_value_option locale_write_duration(void *context, const struct words *words) {
    return format_duration(((struct locale_arguments *)context)->args, words);
}

static struct plan_value_option locale_write_relative_time(void *context, const struct words *words) {
    return format_relative_time(((struct locale_arguments *)context)->args, words);
}

// locale.rs:270-348
struct plan_value_option locale_formatting(enum stdlib f, struct plan_value_list args, struct slice data,
                                           struct slice_option cycle) {
    struct core_eval_locale_record r = locale_record(data);
    struct buf out = {};
    switch (f) {
    case STDLIB_FORMAT_TIME: {
        struct slice_option style2 = arg_style(args, 2);
        if (!style2.some)
            return (struct plan_value_option){};
        bool two_digit;
        if (slice_is(style2.value, "short"))
            two_digit = false;
        else if (slice_is(style2.value, "2-digit"))
            two_digit = true;
        else
            return (struct plan_value_option){};
        struct f64_option epoch = arg_number(args, 0);
        if (!epoch.some)
            return (struct plan_value_option){};
        struct f64_option offset = arg_number(args, 1);
        if (!offset.some)
            return (struct plan_value_option){};
        struct f64_option wall = time_wall_ms(epoch.value, offset.value);
        if (wall.some)
            locale_write_time(&r, wall.value, cycle, two_digit, &out);
        break;
    }
    case STDLIB_FORMAT_DATE: {
        struct slice_option style = arg_style(args, 2);
        if (!style.some)
            return (struct plan_value_option){};
        if (slice_is(style.value, "iso"))
            return core_eval_format_format_date(args);
        if (args.count == 0)
            return (struct plan_value_option){};
        struct f64_option offset = arg_number(args, 1);
        if (!offset.some)
            return (struct plan_value_option){};
        struct f64_option wall = format_date_wall(&args.at[0], offset.value);
        struct slice_option names = locale_date_names(data, style.value);
        if (names.some) {
            struct slice name = {};
            if (wall.some) {
                size_t i = format_name_index(wall.value, slice_starts(style.value, TEXT("month")));
                struct slice_option part = split_nth(names.value, '\x1f', '\x1f', i);
                name = part.some ? part.value : (struct slice){};
            }
            return (struct plan_value_option){true, plan_value_str(name)};
        }
        if (PLAN_FULL_DATES && slice_is(style.value, "full")) {
            if (wall.some) {
                struct slice_option form = split_nth(data, '\x1e', '\x1e', FULL);
                if (!form.some)
                    return (struct plan_value_option){};
                struct slice template = form.value, form_names = {};
                struct slice before, after;
                if (slice_split_once(form.value, TEXT("\x1f"), &before, &after)) {
                    template = before;
                    form_names = after;
                }
                struct slice_x10 digits = core_eval_locale_record_digits(&r);
                locale_fill_into(&digits, template, wall.value, form_names, TEXT(""), &out);
            }
            return (struct plan_value_option){true, plan_value_str(buf_as_str(&out))};
        }
        struct locale_field_locale_field_pair pair;
        if (slice_is(style.value, "medium")) {
            pair = (struct locale_field_locale_field_pair){LOCALE_FIELD_MEDIUM, LOCALE_FIELD_MEDIUM_NAMES};
        } else if (slice_is(style.value, "month-year")) {
            pair = (struct locale_field_locale_field_pair){LOCALE_FIELD_MONTH_YEAR,
                                                           LOCALE_FIELD_MONTH_YEAR_NAMES};
        } else if (slice_is(style.value, "month-day")) {
            pair =
                (struct locale_field_locale_field_pair){LOCALE_FIELD_MONTH_DAY, LOCALE_FIELD_MONTH_DAY_NAMES};
        } else {
            return (struct plan_value_option){};
        }
        if (wall.some)
            locale_write_date(&r, wall.value, pair, &out);
        break;
    }
    case STDLIB_FORMAT_DAY: {
        struct slice_option mode = arg_style(args, 3);
        if (!mode.some)
            return (struct plan_value_option){};
        if (!slice_in(mode.value, "day", "day-time", "list", "section"))
            return (struct plan_value_option){};
        struct f64_option then = arg_number(args, 0);
        if (!then.some)
            return (struct plan_value_option){};
        struct f64_option now = arg_number(args, 1);
        if (!now.some)
            return (struct plan_value_option){};
        struct f64_option offset = arg_number(args, 2);
        if (!offset.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){
            true, locale_day(&r, then.value, now.value, offset.value, mode.value, cycle)};
    }
    case STDLIB_FORMAT_NUMBER: {
        struct f64_option n = arg_number(args, 0);
        if (!n.some)
            return (struct plan_value_option){};
        struct slice_option s = arg_style(args, 1);
        if (!s.some)
            return (struct plan_value_option){};
        struct f64_option third = arg_number(args, 2);
        if (slice_is(s.value, "compact")) {
            locale_compact(&r, n.value, &out);
        } else if (PLAN_FILE_SIZES && slice_is(s.value, "file")) {
            struct locale_bytes ctx = {n.value};
            struct slice_option text =
                locale_with_words_slice(data, LOCALE_FILE_SIZES, locale_write_file_size, &ctx);
            if (!text.some)
                return (struct plan_value_option){};
            return (struct plan_value_option){true, plan_value_str(text.value)};
        } else if (third.some && (slice_is(s.value, "decimal") || slice_is(s.value, "percent"))) {
            struct u32_option digits = format_digits(third.value, 100);
            if (!digits.some)
                return (struct plan_value_option){};
            if (!locale_styled(&r, n.value, s.value, TEXT(""), (struct size_option){true, digits.value},
                               &out))
                return (struct plan_value_option){};
        } else {
            struct slice code = arg_style(args, 2).value;
            if (!locale_styled(&r, n.value, s.value, code, (struct size_option){}, &out))
                return (struct plan_value_option){};
        }
        break;
    }
    default:
        return (struct plan_value_option){};
    }
    return (struct plan_value_option){true, plan_value_str(buf_as_str(&out))};
}

// locale.rs:351-353
struct plan_value_option locale_format_duration(struct plan_value_list args, struct slice data) {
    struct locale_arguments ctx = {args};
    struct plan_value_option_option r =
        locale_with_words_plan_value_option(data, DURATIONS, locale_write_duration, &ctx);
    if (!r.some)
        return (struct plan_value_option){};
    return r.value;
}

// locale.rs:356-360
struct plan_value_option locale_relative_time(struct plan_value_list args, struct slice data) {
    struct locale_arguments ctx = {args};
    struct plan_value_option_option r =
        locale_with_words_plan_value_option(data, RELATIVE_TIMES, locale_write_relative_time, &ctx);
    if (!r.some)
        return (struct plan_value_option){};
    return r.value;
}
