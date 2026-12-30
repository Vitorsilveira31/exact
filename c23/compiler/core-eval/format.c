// engine/core-eval/src/format/mod.rs
#include "core-eval.h"

static const struct slice_slice_u32_triple CURRENCIES_1[] = {
    {TEXT("USD"), TEXT("$"), 2},   {TEXT("EUR"), TEXT("€"), 2},   {TEXT("GBP"), TEXT("£"), 2},
    {TEXT("JPY"), TEXT("¥"), 0},   {TEXT("CNY"), TEXT("CN¥"), 2}, {TEXT("INR"), TEXT("₹"), 2},
    {TEXT("CAD"), TEXT("CA$"), 2}, {TEXT("AUD"), TEXT("A$"), 2},  {TEXT("NZD"), TEXT("NZ$"), 2},
    {TEXT("HKD"), TEXT("HK$"), 2}, {TEXT("SGD"), TEXT("SGD"), 2}, {TEXT("CHF"), TEXT("CHF"), 2},
    {TEXT("SEK"), TEXT("SEK"), 2}, {TEXT("NOK"), TEXT("NOK"), 2}, {TEXT("DKK"), TEXT("DKK"), 2},
    {TEXT("PLN"), TEXT("PLN"), 2}, {TEXT("MXN"), TEXT("MX$"), 2}, {TEXT("BRL"), TEXT("R$"), 2},
    {TEXT("KRW"), TEXT("₩"), 0},   {TEXT("ZAR"), TEXT("ZAR"), 2}, {TEXT("TWD"), TEXT("NT$"), 2},
    {TEXT("ILS"), TEXT("₪"), 2},   {TEXT("PHP"), TEXT("₱"), 2},   {TEXT("VND"), TEXT("₫"), 0},
};
const struct slice_slice_u32_triple_list CURRENCIES = {(void *)CURRENCIES_1, 24, 0};

static struct plan_value format_day_label(double then, double now, double offset, enum day_mode mode);

// mod.rs:27-74
struct plan_value_option format_formatting(enum stdlib f, struct plan_value_list args,
                                           const struct plan *plan) {
    if (stdlib_localized(f)) {
        struct slice locale = {};
        size_t last = stdlib_arity(f) - 1;
        if (last < args.count) {
            struct slice_option text = plan_value_as_str(&args.at[last]);
            if (!text.some)
                return (struct plan_value_option){};
            locale = text.value;
        }
        if (locale.length) {
            // A plain clock must not pull the catalog reader into its product.
#if EXACT_CORE_PRODUCT && !EXACT_LOCALIZED
            return (struct plan_value_option){};
#endif
            struct slice_slice_option_pair_option table = plan_format_data(plan, locale);
            if (!table.some)
                return (struct plan_value_option){};
            struct slice data = table.value.first;
            struct slice_option cycle = table.value.second;
            if (f == STDLIB_FORMAT_DATE_RANGE)
                return locale_format_date_range(args, data);
            if (f == STDLIB_FORMAT_DURATION)
                return locale_format_duration(args, data);
            if (f == STDLIB_RELATIVE_TIME)
                return locale_relative_time(args, data);
            return locale_formatting(f, args, data, cycle);
        }
    }
    switch (f) {
    case STDLIB_FORMAT_TIME: {
        struct slice_option style_text = format_style(args, 2);
        if (!style_text.some)
            return (struct plan_value_option){};
        bool two_digit;
        if (slice_is(style_text.value, "short"))
            two_digit = false;
        else if (slice_is(style_text.value, "2-digit"))
            two_digit = true;
        else
            return (struct plan_value_option){};
        struct f64_option epoch = format_num(args, 0);
        if (!epoch.some)
            return (struct plan_value_option){};
        struct f64_option offset = format_num(args, 1);
        if (!offset.some)
            return (struct plan_value_option){};
        struct slice text = time_format_time(epoch.value, offset.value, two_digit);
        return (struct plan_value_option){true, plan_value_str(text)};
    }
    case STDLIB_FORMAT_DATE:
        return core_eval_format_format_date(args);
    case STDLIB_FORMAT_DATE_RANGE:
        return format_date_range(args);
    case STDLIB_FORMAT_DAY:
        return format_day(args);
    case STDLIB_FORMAT_NUMBER:
        return format_number(args);
    case STDLIB_FORMAT_DURATION:
        return format_duration(args, &WORDS_DURATIONS);
    case STDLIB_RELATIVE_TIME:
        return format_relative_time(args, &WORDS_RELATIVE_TIMES);
    case STDLIB_TO_FIXED:
        return format_fixed(args);
    case STDLIB_FORMAT_DECIMAL:
        return core_eval_format_decimal(args);
    default:
        return (struct plan_value_option){};
    }
}

// mod.rs:76-78
struct f64_option format_num(struct plan_value_list args, size_t i) {
    if (i >= args.count)
        return (struct f64_option){};
    return plan_value_as_number(&args.at[i]);
}

// mod.rs:80-82
struct slice_option format_style(struct plan_value_list args, size_t i) {
    if (i >= args.count)
        return (struct slice_option){};
    return plan_value_as_str(&args.at[i]);
}

// The styles of `formatDate` that name a weekday or a month: the month or weekday name in full, or
// its first `width` letters when `width` is not zero.
static bool format_name_style(struct slice style, bool *month, size_t *width) {
    static const struct {
        const char *name;
        bool month;
        size_t width;
    } NAMED[] = {
        {"weekday", false, 0}, {"weekday-narrow", false, 1}, {"weekday-short", false, 3},
        {"month", true, 0},    {"month-short", true, 3},
    };
    for (size_t i = 0; i < sizeof NAMED / sizeof NAMED[0]; i++) {
        if (slice_is(style, NAMED[i].name)) {
            *month = NAMED[i].month;
            *width = NAMED[i].width;
            return true;
        }
    }
    return false;
}

// mod.rs:86-125
struct plan_value_option core_eval_format_format_date(struct plan_value_list args) {
    struct slice_option style_text = format_style(args, 2);
    if (!style_text.some)
        return (struct plan_value_option){};
    if (!args.count)
        return (struct plan_value_option){};
    struct f64_option offset = format_num(args, 1);
    if (!offset.some)
        return (struct plan_value_option){};
    struct f64_option wall = format_date_wall(&args.at[0], offset.value);
    bool month;
    size_t width;
    if (format_name_style(style_text.value, &month, &width)) {
        struct slice text = {};
        if (wall.some) {
            size_t i = format_name_index(wall.value, month);
            struct slice name = month ? MONTHS.at[i] : WEEKDAYS.at[i];
            text = width == 0 ? name : slice_to(name, width);
        }
        return (struct plan_value_option){true, plan_value_str(text)};
    }
    if (slice_is(style_text.value, "full") && PLAN_FULL_DATES) {
        if (!wall.some)
            return (struct plan_value_option){true, plan_value_str((struct slice){})};
        struct i64_u32_u32_triple civil = date_civil(format_day_index(wall.value));
        struct slice month_name = MONTHS.at[civil.second - 1];
        struct slice weekday = WEEKDAYS.at[format_name_index(wall.value, false)];
        struct slice text = format("{}, {} {}, {}", weekday, month_name, civil.third, civil.first);
        return (struct plan_value_option){true, plan_value_str(text)};
    }
    enum format_style style;
    if (slice_is(style_text.value, "medium"))
        style = FORMAT_STYLE_MEDIUM;
    else if (slice_is(style_text.value, "month-year"))
        style = FORMAT_STYLE_MONTH_YEAR;
    else if (slice_is(style_text.value, "month-day"))
        style = FORMAT_STYLE_MONTH_DAY;
    else if (slice_is(style_text.value, "iso"))
        style = FORMAT_STYLE_ISO;
    else
        return (struct plan_value_option){};
    struct slice text = wall.some ? core_eval_format_date(wall.value, style) : (struct slice){};
    return (struct plan_value_option){true, plan_value_str(text)};
}

// mod.rs:127-134
size_t format_name_index(double wall, bool month) {
    int64_t days = format_day_index(wall);
    if (month)
        return date_civil(days).second - 1;
    int64_t weekday = (days + 4) % 7;
    if (weekday < 0)
        weekday += 7;
    return (size_t)weekday;
}

// mod.rs:137-165
struct plan_value_option format_date_range(struct plan_value_list args) {
    struct slice_option style_text = format_style(args, 2);
    if (!style_text.some)
        return (struct plan_value_option){};
    enum format_style style, years;
    if (slice_is(style_text.value, "medium")) {
        style = FORMAT_STYLE_MEDIUM;
        years = FORMAT_STYLE_MEDIUM;
    } else if (slice_is(style_text.value, "month-year")) {
        style = FORMAT_STYLE_MONTH_YEAR;
        years = FORMAT_STYLE_MONTH_YEAR;
    } else if (slice_is(style_text.value, "month-day")) {
        style = FORMAT_STYLE_MONTH_DAY;
        years = FORMAT_STYLE_MEDIUM;
    } else {
        return (struct plan_value_option){};
    }
    struct f64_f64_apart_triple_option span = format_range(args);
    if (!span.some)
        return (struct plan_value_option){true, plan_value_str((struct slice){})};
    double from = span.value.first, to = span.value.second;
    enum apart apart = span.value.third;
    if (apart == APART_SAME || (apart == APART_DAYS && style == FORMAT_STYLE_MONTH_YEAR))
        return (struct plan_value_option){true, plan_value_str(core_eval_format_date(to, style))};
    struct slice head;
    if (apart == APART_MONTHS && style == FORMAT_STYLE_MONTH_YEAR)
        head = MONTHS.at[date_civil(format_day_index(from)).second - 1];
    else if (apart == APART_YEARS)
        head = core_eval_format_date(from, years);
    else
        head = core_eval_format_date(from, FORMAT_STYLE_MONTH_DAY);
    struct builder out = {};
    put(&out, head);
    put(&out, TEXT(" – "));
    if (apart == APART_DAYS) {
        // Without the month's three letters and a space.
        put(&out, slice_from(core_eval_format_date(to, style), 4));
    } else if (apart == APART_YEARS) {
        put(&out, core_eval_format_date(to, years));
    } else {
        put(&out, core_eval_format_date(to, style));
    }
    return (struct plan_value_option){true, plan_value_str(built(&out))};
}

// mod.rs:168-177
struct plan_value_option format_day(struct plan_value_list args) {
    struct slice_option style_text = format_style(args, 3);
    if (!style_text.some)
        return (struct plan_value_option){};
    enum day_mode mode;
    if (slice_is(style_text.value, "day"))
        mode = DAY_MODE_DAY;
    else if (slice_is(style_text.value, "day-time"))
        mode = DAY_MODE_DAY_TIME;
    else if (slice_is(style_text.value, "list"))
        mode = DAY_MODE_LIST;
    else if (slice_is(style_text.value, "section"))
        mode = DAY_MODE_SECTION;
    else
        return (struct plan_value_option){};
    struct f64_option then = format_num(args, 0);
    if (!then.some)
        return (struct plan_value_option){};
    struct f64_option now = format_num(args, 1);
    if (!now.some)
        return (struct plan_value_option){};
    struct f64_option offset = format_num(args, 2);
    if (!offset.some)
        return (struct plan_value_option){};
    struct plan_value label = format_day_label(then.value, now.value, offset.value, mode);
    return (struct plan_value_option){true, label};
}

// mod.rs:180-190
struct plan_value_option format_number(struct plan_value_list args) {
    struct f64_option n = format_num(args, 0);
    if (!n.some)
        return (struct plan_value_option){};
    struct slice_option kind = format_style(args, 1);
    if (!kind.some)
        return (struct plan_value_option){};
    struct f64_option digits = format_num(args, 2);
    if (slice_is(kind.value, "compact"))
        return (struct plan_value_option){true, format_compact(n.value)};
    if (PLAN_FILE_SIZES && slice_is(kind.value, "file")) {
        struct slice text = units_file_size(n.value, &WORDS_FILE_SIZES);
        return (struct plan_value_option){true, plan_value_str(text)};
    }
    if ((slice_is(kind.value, "decimal") || slice_is(kind.value, "percent")) && digits.some) {
        struct u32_option places = format_digits(digits.value, 100);
        if (!places.some)
            return (struct plan_value_option){};
        return format_styled(n.value, kind.value, (struct slice){}, (struct size_option){true, places.value});
    }
    struct slice_option code = format_style(args, 2);
    struct slice code_text = code.some ? code.value : (struct slice){};
    return format_styled(n.value, kind.value, code_text, (struct size_option){});
}

// mod.rs:193-196
struct plan_value_option format_duration(struct plan_value_list args, const struct words *words) {
    struct f64_option ms = format_num(args, 0);
    if (!ms.some)
        return (struct plan_value_option){};
    struct slice_option style_text = format_style(args, 1);
    if (!style_text.some)
        return (struct plan_value_option){};
    struct slice_option units = format_style(args, 2);
    if (!units.some)
        return (struct plan_value_option){};
    struct slice_option text = units_duration(ms.value, style_text.value, units.value, words);
    if (!text.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_str(text.value)};
}

// mod.rs:199-202
struct plan_value_option format_relative_time(struct plan_value_list args, const struct words *words) {
    struct f64_option ms = format_num(args, 0);
    if (!ms.some)
        return (struct plan_value_option){};
    struct slice_option unit = format_style(args, 1);
    if (!unit.some)
        return (struct plan_value_option){};
    struct slice_option text = units_relative(ms.value, unit.value, words);
    if (!text.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_str(text.value)};
}

// mod.rs:205-207
struct plan_value_option format_fixed(struct plan_value_list args) {
    struct f64_option x = format_num(args, 0);
    if (!x.some)
        return (struct plan_value_option){};
    struct f64_option places = format_num(args, 1);
    if (!places.some)
        return (struct plan_value_option){};
    struct u32_option digits = format_digits(places.value, 100);
    if (!digits.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, format_to_fixed(x.value, digits.value)};
}

// mod.rs:210-212
struct plan_value_option core_eval_format_decimal(struct plan_value_list args) {
    struct f64_option units = format_num(args, 0);
    if (!units.some)
        return (struct plan_value_option){};
    struct f64_option places = format_num(args, 1);
    if (!places.some)
        return (struct plan_value_option){};
    struct u32_option digits = format_digits(places.value, 20);
    if (!digits.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, core_eval_format_format_decimal(units.value, digits.value)};
}

// mod.rs:216-223
struct f64_option format_date_wall(const struct plan_value *input, double offset) {
    struct f64_option epoch = plan_value_as_number(input);
    if (epoch.some)
        return time_wall_ms(epoch.value, offset);
    if (!time_wall_ms(0.0, offset).some)
        return (struct f64_option){};
    struct slice_option text = plan_value_as_str(input);
    if (!text.some)
        return (struct f64_option){};
    struct i64_option days = time_iso_day(text.value);
    if (!days.some)
        return (struct f64_option){};
    return (struct f64_option){true, (double)days.value * 86400000.0};
}

// mod.rs:235-249
struct f64_f64_apart_triple_option format_range(struct plan_value_list args) {
    if (args.count < 2)
        return (struct f64_f64_apart_triple_option){};
    struct f64_option from = format_date_wall(&args.at[0], 0.0);
    if (!from.some)
        return (struct f64_f64_apart_triple_option){};
    struct f64_option to = format_date_wall(&args.at[1], 0.0);
    if (!to.some)
        return (struct f64_f64_apart_triple_option){};
    struct i64_u32_u32_triple a = date_civil(format_day_index(from.value));
    struct i64_u32_u32_triple b = date_civil(format_day_index(to.value));
    enum apart apart = APART_SAME;
    if (a.first != b.first)
        apart = APART_YEARS;
    else if (a.second != b.second)
        apart = APART_MONTHS;
    else if (a.third != b.third)
        apart = APART_DAYS;
    struct f64_f64_apart_triple span = {from.value, to.value, apart};
    return (struct f64_f64_apart_triple_option){true, span};
}

// mod.rs:265-289
struct slice core_eval_format_date(double wall, enum format_style style) {
    int64_t days = format_day_index(wall);
    struct i64_u32_u32_triple civil = date_civil(days);
    int64_t year = civil.first;
    uint32_t month = civil.second, day = civil.third;
    // `wall_ms` admits years 1–9999 only (D7), so four digits always.
    if (style == FORMAT_STYLE_ISO)
        return format("{:04}-{:02}-{:02}", year, month, day);
    struct slice name = MONTHS.at[month - 1];
    struct builder out = {};
    if (style == FORMAT_STYLE_MONTH_YEAR) {
        put(&out, name);
    } else {
        put(&out, slice_to(name, 3));
        put_byte(&out, ' ');
        put_format(&out, "{}", day);
        if (style == FORMAT_STYLE_MONTH_DAY)
            return built(&out);
        put_byte(&out, ',');
    }
    put_byte(&out, ' ');
    put_format(&out, "{}", year);
    return built(&out);
}

// mod.rs:316-369
// `formatDay(thenMs, nowMs, utcOffset, mode)` (LLP 1116.020 D8): `then`'s day counted from
// `now`'s in the offset's calendar days, as Foundation's relative date formatting
// (`doesRelativeDateFormatting`) and Mail's list name them in `en-US`:
//
// - `Day`: `Today`, `Yesterday`, `Tomorrow`, else the medium date;
// - `DayTime`: that, ` at `, and the short time (`Oct 11, 2026 at 4:42 PM`);
// - `List`: the short time today, `Yesterday`, the weekday two to six days
//   back (seven back is today's weekday, so a date), else `M/D/YY`, as
//   `{ dateStyle: "short" }` prints it, a later day's too;
// - `Section`: a chat's day separator: `Today`,
//   `Yesterday`, `Tomorrow`, the weekday two to six days either side, else
//   the weekday, month and day (`Thu, Oct 15`), with the year when it is
//   not `now`'s (`Sun, May 4, 2025`).
//
// `""` when either instant is invalid (D7).
static struct plan_value format_day_label(double then, double now, double offset, enum day_mode mode) {
    struct f64_option wall = time_wall_ms(then, offset);
    struct f64_option today = time_wall_ms(now, offset);
    if (!wall.some || !today.some)
        return plan_value_str((struct slice){});
    int64_t days = format_day_index(wall.value), today_days = format_day_index(today.value);
    int64_t apart = days - today_days;
    if (mode == DAY_MODE_LIST) {
        if (apart == 0)
            return plan_value_str(time_format_time(then, offset, false));
        if (apart == -1)
            return plan_value_str(TEXT("Yesterday"));
        if (apart >= -6 && apart <= -2)
            return plan_value_str(WEEKDAYS.at[format_name_index(wall.value, false)]);
        struct i64_u32_u32_triple civil = date_civil(days);
        struct builder out = {};
        put_format(&out, "{}/{}/", civil.second, civil.third);
        int64_t yy = civil.first % 100;
        if (yy < 0)
            yy += 100;
        put_byte(&out, (char)('0' + yy / 10));
        put_byte(&out, (char)('0' + yy % 10));
        return plan_value_str(built(&out));
    }
    struct builder out = {};
    if (apart == 0) {
        put(&out, TEXT("Today"));
    } else if (apart == -1) {
        put(&out, TEXT("Yesterday"));
    } else if (apart == 1) {
        put(&out, TEXT("Tomorrow"));
    } else if (mode == DAY_MODE_SECTION && apart >= -6 && apart <= 6) {
        return plan_value_str(WEEKDAYS.at[format_name_index(wall.value, false)]);
    } else if (mode == DAY_MODE_SECTION) {
        struct i64_u32_u32_triple civil = date_civil(days);
        put(&out, slice_to(WEEKDAYS.at[format_name_index(wall.value, false)], 3));
        put(&out, TEXT(", "));
        put(&out, slice_to(MONTHS.at[civil.second - 1], 3));
        put_byte(&out, ' ');
        put_format(&out, "{}", civil.third);
        if (civil.first != date_civil(today_days).first) {
            put(&out, TEXT(", "));
            put_format(&out, "{}", civil.first);
        }
    } else {
        put(&out, core_eval_format_date(wall.value, FORMAT_STYLE_MEDIUM));
    }
    if (mode == DAY_MODE_DAY_TIME) {
        put(&out, TEXT(" at "));
        put(&out, time_format_time(then, offset, false));
    }
    return plan_value_str(built(&out));
}
