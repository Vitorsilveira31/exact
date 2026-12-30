// Dates and times of TOML, as toml_datetime (1.1) reads and writes them: `Datetime::from_str` and the
// Display impls of Datetime, Date, Time and Offset. The grammar is RFC 3339 with the TOML forms that drop
// the date or the time or the offset. The first failing check gives the error, so the checks run in the
// order of the crate.
#include "toml-parts.h"

// ---- Tokens ------------------------------------------------------------------------------------------------

enum date_kind : uint8_t {
    DATE_DIGITS,
    DATE_DASH,
    DATE_COLON,
    DATE_DOT,
    DATE_T,
    DATE_SPACE,
    DATE_Z,
    DATE_PLUS,
    DATE_UNKNOWN,
};
struct date_token {
    enum date_kind kind;
    struct slice raw;
};

// The token at the start of `stream`, which it moves past. False at the end. Everything that is not
// one of the marks is one token up to the end, so a text that is not a date ends in it.
static bool lex(struct slice *stream, struct date_token *out) {
    if (!stream->length) return false;
    uint8_t first = (uint8_t)stream->at[0];
    uint32_t end = 1;
    enum date_kind kind = DATE_UNKNOWN;
    if (is_ascii_digit(first)) {
        kind = DATE_DIGITS;
        while (end < stream->length && is_ascii_digit((uint8_t)stream->at[end]))
            end++;
    } else if (first == '-') {
        kind = DATE_DASH;
    } else if (first == ':') {
        kind = DATE_COLON;
    } else if (first == 'T' || first == 't') {
        kind = DATE_T;
    } else if (first == ' ') {
        kind = DATE_SPACE;
    } else if (first == 'Z' || first == 'z') {
        kind = DATE_Z;
    } else if (first == '+') {
        kind = DATE_PLUS;
    } else if (first == '.') {
        kind = DATE_DOT;
    } else {
        end = stream->length;
    }
    *out = (struct date_token){kind, {stream->at, end}};
    stream->at += end;
    stream->length -= end;
    return true;
}

// ---- Reading -----------------------------------------------------------------------------------------------

// The reader keeps the whole text, because a time alone is read again from its start. `what` and
// `expected` give the error: each may be null, as the crate's `DatetimeParseError` leaves them.
struct date_reader {
    struct slice text;
    struct slice stream;
    const char *what, *expected;
};

static bool reject(struct date_reader *r, const char *what, const char *expected) {
    r->what = what;
    r->expected = expected;
    return false;
}

// The next token, which must be of `kind`; otherwise the error names `what` and `expected`.
static bool take(struct date_reader *r, enum date_kind kind, const char *what, const char *expected,
                 struct date_token *token) {
    if (!lex(&r->stream, token) || token->kind != kind) return reject(r, what, expected);
    return true;
}

static bool next_is(const struct date_reader *r, enum date_kind kind) {
    struct slice stream = r->stream;
    struct date_token token;
    return lex(&stream, &token) && token.kind == kind;
}

static void skip_token(struct date_reader *r) {
    struct date_token token;
    lex(&r->stream, &token);
}

// The value of up to nine digits read in full, which the caller has checked for length.
static uint32_t digit_value(struct slice digits) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < digits.length; i++)
        value = value * 10 + (uint8_t)digits.at[i] - '0';
    return value;
}

// A fraction of a second in nanoseconds: its first nine digits, with zeros for the missing places.
static uint32_t nanoseconds_of(struct slice digits) {
    uint32_t value = 0, used = digits.length < 9 ? digits.length : 9;
    for (uint32_t i = 0; i < used; i++)
        value = value * 10 + (uint8_t)digits.at[i] - '0';
    for (uint32_t i = used; i < 9; i++)
        value *= 10;
    return value;
}

// The largest day of the month. `expected` is the text of the error for a day above it.
static uint32_t days_in_month(uint32_t year, uint32_t month, const char **expected) {
    // Gregorian leap years.
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (month == 2) {
        *expected = leap ? "day between 01 and 29" : "day between 01 and 28";
        return leap ? 29 : 28;
    }
    if (month == 4 || month == 6 || month == 9 || month == 11) {
        *expected = "day between 01 and 30";
        return 30;
    }
    *expected = "day between 01 and 31";
    return 31;
}

// The date after its first token: YYYY-MM-DD, with the year token already read.
static bool read_date(struct date_reader *r, struct date_token year, struct toml_date *date) {
    struct date_token month, day, dash;
    TRY(take(r, DATE_DIGITS, "date", "month", &month));
    TRY(take(r, DATE_DASH, "date", "`-` (MM-DD)", &dash));
    TRY(take(r, DATE_DIGITS, "date", "day", &day));
    if (year.raw.length != 4) return reject(r, "date", "a four-digit year (YYYY)");
    if (month.raw.length != 2) return reject(r, "date", "a two-digit month (MM)");
    if (day.raw.length != 2) return reject(r, "date", "a two-digit day (DD)");
    uint32_t month_value = digit_value(month.raw), day_value = digit_value(day.raw);
    if (month_value < 1 || month_value > 12) return reject(r, "date", "month between 01 and 12");
    const char *expected = nullptr;
    uint32_t last_day = days_in_month(digit_value(year.raw), month_value, &expected);
    if (day_value < 1 || day_value > last_day) return reject(r, "date", expected);
    date->has_date = true;
    date->year = (uint16_t)digit_value(year.raw);
    date->month = (uint8_t)month_value;
    date->day = (uint8_t)day_value;
    return true;
}

// The time: HH:MM, then :SS and .fraction when they are there.
static bool read_time(struct date_reader *r, struct toml_date *date) {
    struct date_token hour, colon, minute, second = {}, fraction = {};
    bool has_second = false, has_fraction = false;
    TRY(take(r, DATE_DIGITS, "time", "hour", &hour));
    TRY(take(r, DATE_COLON, "time", "`:` (HH:MM)", &colon));
    TRY(take(r, DATE_DIGITS, "time", "minute", &minute));
    if (next_is(r, DATE_COLON)) {
        skip_token(r);
        TRY(take(r, DATE_DIGITS, "time", "second", &second));
        has_second = true;
    }
    if (has_second && next_is(r, DATE_DOT)) {
        skip_token(r);
        TRY(take(r, DATE_DIGITS, "time", "nanosecond", &fraction));
        has_fraction = true;
    }
    if (hour.raw.length != 2) return reject(r, "time", "a two-digit hour (HH)");
    if (minute.raw.length != 2) return reject(r, "time", "a two-digit minute (MM)");
    if (has_second && second.raw.length != 2) return reject(r, "time", "a two-digit second (SS)");
    uint32_t hour_value = digit_value(hour.raw), minute_value = digit_value(minute.raw);
    uint32_t second_value = has_second ? digit_value(second.raw) : 0;
    if (hour_value > 23) return reject(r, "time", "hour between 00 and 23");
    if (minute_value > 59) return reject(r, "time", "minute between 00 and 59");
    // 00-58, 00-59, 00-60 based on leap second rules
    if (second_value > 60) return reject(r, "time", "second between 00 and 60");
    date->has_time = true;
    date->hour = (uint8_t)hour_value;
    date->minute = (uint8_t)minute_value;
    date->has_seconds = has_second;
    date->second = (uint8_t)second_value;
    date->has_nanoseconds = has_fraction;
    date->nanosecond = has_fraction ? nanoseconds_of(fraction.raw) : 0;
    return true;
}

// The offset that follows a date and a time: Z, or a sign with HH:MM. Nothing left is no offset.
static bool read_offset(struct date_reader *r, struct toml_date *date) {
    struct date_token sign, hours, colon, minutes;
    if (!lex(&r->stream, &sign)) return true;
    if (sign.kind == DATE_Z) {
        date->has_offset = true;
        date->zulu = true;
        return true;
    }
    if (sign.kind != DATE_PLUS && sign.kind != DATE_DASH) return reject(r, "offset", "`Z`, +OFFSET, -OFFSET");
    TRY(take(r, DATE_DIGITS, "offset", "hour", &hours));
    TRY(take(r, DATE_COLON, "offset", "`:` (HH:MM)", &colon));
    TRY(take(r, DATE_DIGITS, "offset", "minute", &minutes));
    if (hours.raw.length != 2) return reject(r, "offset", "a two-digit hour (HH)");
    if (minutes.raw.length != 2) return reject(r, "offset", "a two-digit minute (MM)");
    uint32_t hour_value = digit_value(hours.raw), minute_value = digit_value(minutes.raw);
    if (hour_value > 23) return reject(r, "offset", "hours between 00 and 23");
    if (minute_value > 59) return reject(r, "offset", "minutes between 00 and 59");
    int total = (sign.kind == DATE_PLUS ? 1 : -1) * (int)(hour_value * 60 + minute_value);
    if (total < -24 * 60 || total > 24 * 60) return reject(r, "offset", nullptr);
    date->has_offset = true;
    date->zulu = false;
    date->offset_minutes = (int16_t)total;
    return true;
}

// The whole text: a date, a time, or both joined by T or a space, and an offset after a date and time.
static bool read_date_time(struct date_reader *r, struct toml_date *date) {
    const char *sign_expected = "`-` (YYYY-MM) or `:` (HH:MM)";
    struct date_token first, separator;
    TRY(take(r, DATE_DIGITS, nullptr, "year or hour", &first));
    if (!lex(&r->stream, &separator)) return reject(r, nullptr, sign_expected);
    if (separator.kind == DATE_COLON) {
        r->stream = r->text;
    } else if (separator.kind == DATE_DASH) {
        TRY(read_date(r, first, date));
    } else {
        return reject(r, nullptr, sign_expected);
    }
    bool partial_time = true;
    if (date->has_date) {
        struct date_token joiner;
        partial_time = lex(&r->stream, &joiner);
        if (partial_time && joiner.kind != DATE_T && joiner.kind != DATE_SPACE)
            return reject(r, "date-time", "`T` between date and time");
    }
    if (partial_time) TRY(read_time(r, date));
    if (date->has_date && date->has_time) TRY(read_offset(r, date));
    if (r->stream.length) return reject(r, nullptr, nullptr);
    return true;
}

// The text of the error, as the crate's Display writes it.
static struct slice error_text(const char *what, const char *expected) {
    struct builder b = {};
    if (what) {
        put_text(&b, "invalid ");
        put_text(&b, what);
    } else {
        put_text(&b, "invalid datetime");
    }
    if (expected) {
        put_text(&b, ", expected ");
        put_text(&b, expected);
    }
    return built(&b);
}

bool toml_date_read(struct slice text, struct toml_date *out, struct slice *error) {
    struct date_reader r = {.text = text, .stream = text};
    struct toml_date date = {};
    if (!read_date_time(&r, &date)) {
        *error = error_text(r.what, r.expected);
        return false;
    }
    *out = date;
    return true;
}

// ---- Writing -----------------------------------------------------------------------------------------------

// The decimal digits of `value`, with zeros in front up to `width`, in reading order. Returns their count.
static uint32_t decimal_digits(uint32_t value, uint32_t width, char *out) {
    char reversed[12];
    uint32_t count = 0;
    do {
        reversed[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    while (count < width)
        reversed[count++] = '0';
    for (uint32_t i = 0; i < count; i++)
        out[i] = reversed[count - 1 - i];
    return count;
}

static void put_padded(struct builder *b, uint32_t value, uint32_t width) {
    char digits[12];
    put(b, (struct slice){digits, decimal_digits(value, width, digits)});
}

// The date as YYYY-MM-DD; the year has at least four digits.
static void put_date(struct builder *b, const struct toml_date *date) {
    put_padded(b, date->year, 4);
    put_byte(b, '-');
    put_padded(b, date->month, 2);
    put_byte(b, '-');
    put_padded(b, date->day, 2);
}

// The time as HH:MM, then :SS when there are seconds or a fraction, then .FRACTION without the zeros at its
// end, where all zeros give one zero.
static void put_time(struct builder *b, const struct toml_date *date) {
    put_padded(b, date->hour, 2);
    put_byte(b, ':');
    put_padded(b, date->minute, 2);
    if (date->has_seconds || date->has_nanoseconds) {
        put_byte(b, ':');
        put_padded(b, date->has_seconds ? date->second : 0, 2);
    }
    if (!date->has_nanoseconds) return;
    char digits[12];
    uint32_t count = decimal_digits(date->nanosecond, 9, digits);
    while (count && digits[count - 1] == '0')
        count--;
    put_byte(b, '.');
    if (count)
        put(b, (struct slice){digits, count});
    else
        put_byte(b, '0');
}

// The offset as Z, or the sign and HH:MM of the minutes from UTC.
static void put_offset(struct builder *b, const struct toml_date *date) {
    if (date->zulu) {
        put_byte(b, 'Z');
        return;
    }
    int minutes = date->offset_minutes;
    put_byte(b, minutes < 0 ? '-' : '+');
    if (minutes < 0) minutes = -minutes;
    put_padded(b, (uint32_t)(minutes / 60), 2);
    put_byte(b, ':');
    put_padded(b, (uint32_t)(minutes % 60), 2);
}

// The Display of a date and time: the date, a T when both are there, the time, the offset. Any of them
// may be missing, so the same function writes a Date, a Time or an Offset.
void toml_date_put(struct builder *b, const struct toml_date *date) {
    if (date->has_date) put_date(b, date);
    if (date->has_time) {
        if (date->has_date) put_byte(b, 'T');
        put_time(b, date);
    }
    if (date->has_offset) put_offset(b, date);
}
