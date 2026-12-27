// Fixed-offset US English Contract formatting, without the host clock, zone
// or locale. Calendar arithmetic also admits year zero. Labels start at 1.
#ifdef EX_DATES
typedef struct { int year, month, day, minutes; } CalendarDate;
enum CalendarUnit { DATE_DAYS, DATE_MONTHS, DATE_YEARS };
enum CalendarStyle {
    DATE_ISO, DATE_MEDIUM, DATE_MONTH_YEAR, DATE_MONTH_DAY, DATE_FULL, DATE_MONTH,
    DATE_MONTH_SHORT, DATE_WEEKDAY, DATE_WEEKDAY_SHORT, DATE_WEEKDAY_NARROW
};
enum CalendarMode { DAY_LABEL, DAY_TIME, DAY_SECTION, DAY_LIST };

static int calendar_month_days(int y, int m) {
    static const unsigned char count[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    if (m < 1 || m > 12) return 0;
    return count[m] + (m == 2 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}
static CalendarDate calendar_parse(const char *key) {
    int n = 0;
    for (int i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) {
            if (key[i] != '-') return (CalendarDate){0};
        } else {
            if (key[i] < '0' || key[i] > '9') return (CalendarDate){0};
            n = n * 10 + key[i] - '0';
        }
    }
    CalendarDate date = {n / 10000, n / 100 % 100, n % 100, 0};
    if (key[10] || !date.day || date.day > calendar_month_days(date.year, date.month))
        return (CalendarDate){0};
    return date;
}

// Use March-based 400-year cycles, shifting forward by one cycle so that
// January and February of year zero work with C's truncating division.
static int calendar_index(CalendarDate date) {
    int year = date.year + 400 - (date.month <= 2);
    int month = date.month > 2 ? date.month - 3 : date.month + 9;
    return year * 365 + year / 4 - year / 100 + year / 400 + (153 * month + 2) / 5 +
           date.day - 1 - 719468 - 146097;
}
static CalendarDate calendar_civil(int days) {
    int n = days + 719468 + 146097;
    int rem = n % 146097;
    int year = (rem - rem / 1460 + rem / 36524 - rem / 146096) / 365;
    int day = rem - (365 * year + year / 4 - year / 100);
    int month = (5 * day + 2) / 153;
    return (CalendarDate){year + 400 * (n / 146097 - 1) + (month > 9),
                          month > 9 ? month - 9 : month + 3,
                          day - (153 * month + 2) / 5 + 1, 0};
}
[[maybe_unused]] static CalendarDate calendar_key(const char *key, double offset) {
    CalendarDate date = calendar_parse(key);
    if (!date.year || !(offset >= -1080 && offset <= 1080)) return (CalendarDate){0};
    return date;
}
[[maybe_unused]] static CalendarDate calendar_wall(double stamp, double offset) {
    // Truncate the input first, then shift by the unrounded offset. Guard
    // both conversions before casting so infinity and NaN cannot trap Wasm.
    if (!(stamp >= -1e15 && stamp <= 1e15 && offset >= -1080 && offset <= 1080))
        return (CalendarDate){0};
    double delta = offset * 60000.;
    double wall = (double)(long long)stamp + delta;
    if (!(wall >= -62135596800000. && wall <= 253402300799999.)) return (CalendarDate){0};
    double days = wall / 86400000.;
    int day = (int)days;
    CalendarDate date = calendar_civil(day - (days < day));
    double rem = wall - ((long long)wall / 86400000) * 86400000.;
    if (rem < 0) rem += 86400000.;
    date.minutes = rem >= 86400000. ? 0 : (int)(rem / 60000.);
    return date;
}

// Only constant English fragments and fields up to four digits are written.
// The longest result (a date range across years) fits in 40 bytes.
static char *calendar_number(char *out, int n, int width) {
    int scale = width == 4 ? 1000 : width == 2 ? 10 : 1;
    while (scale * 10 <= n) scale *= 10;
    for (; scale; scale /= 10) *out++ = '0' + n / scale % 10;
    *out = 0;
    return out;
}
[[maybe_unused]] static char *calendar_word(char *out, const char *text, int limit) {
    while (*text && limit-- > 0) *out++ = *text++;
    *out = 0;
    return out;
}
static char *calendar_iso(char *out, CalendarDate date) {
    out = calendar_number(out, date.year, 4);
    *out++ = '-';
    out = calendar_number(out, date.month, 2);
    *out++ = '-';
    return calendar_number(out, date.day, 2);
}
[[maybe_unused]] static const Json *calendar_add(Json *value, char *out, const char *key, double amount,
                                                 enum CalendarUnit unit) {
    CalendarDate date = calendar_parse(key);
    if (!date.month || !(amount >= -3652424 && amount <= 3652424) || (int)amount != amount)
        return NULL;
    int n = (int)amount;
    if (unit == DATE_DAYS) {
        int days = calendar_index(date) + n;
        if (days < -719528 || days > 2932896) return NULL;
        date = calendar_civil(days);
    } else {
        int m = date.year * 12 + date.month - 1 + (unit == DATE_YEARS ? 12 * n : n);
        if (m < 0 || m >= 120000) return NULL;
        date.year = m / 12;
        date.month = m % 12 + 1;
        int last = calendar_month_days(date.year, date.month);
        if (date.day > last) date.day = last;
    }
    calendar_iso(out, date);
    *value = (Json){.kind=J_STRING, .text=out};
    return value;
}
[[maybe_unused]] static const Json *calendar_diff(Json *value, const char *from, const char *to,
                                                  enum CalendarUnit unit) {
    CalendarDate a = calendar_parse(from), b = calendar_parse(to);
    if (!a.month || !b.month) return NULL;
    int days = calendar_index(b) - calendar_index(a);
    if (days < 0) { CalendarDate tmp = a; a = b; b = tmp; }
    int years = b.year - a.year;
    int n = unit == DATE_DAYS ? days :
            unit == DATE_MONTHS ? years * 12 + b.month - a.month - (b.day < a.day) :
            years - (b.month < a.month || (b.month == a.month && b.day < a.day));
    if (unit != DATE_DAYS && days < 0) n = -n;
    *value = (Json){.kind=J_NUMBER, .number=n};
    return value;
}
#ifdef EX_LANGUAGE_FORMATS
#include "localized-dates.h"
#else
static const char *calendar_month(CalendarDate date) {
    static const char *const months[] = {"January","February","March","April","May","June",
        "July","August","September","October","November","December"};
    return months[date.month - 1];
}
static const char *calendar_weekday(CalendarDate date) {
    static const char *const names[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
    int weekday = (calendar_index(date) + 4) % 7;
    return names[weekday < 0 ? weekday + 7 : weekday];
}
static char *calendar_print(char *out, CalendarDate date, enum CalendarStyle style) {
    const char *month = calendar_month(date);
    switch (style) {
        case DATE_ISO: return calendar_iso(out, date);
        case DATE_MONTH: return calendar_word(out, month, 9);
        case DATE_MONTH_SHORT: return calendar_word(out, month, 3);
        case DATE_WEEKDAY: return calendar_word(out, calendar_weekday(date), 9);
        case DATE_WEEKDAY_SHORT: return calendar_word(out, calendar_weekday(date), 3);
        case DATE_WEEKDAY_NARROW: return calendar_word(out, calendar_weekday(date), 1);
        case DATE_FULL:
            out = calendar_word(out, calendar_weekday(date), 9);
            out = calendar_word(out, ", ", 2);
            break;
        default: break;
    }
    out = calendar_word(out, month, style == DATE_FULL || style == DATE_MONTH_YEAR ? 9 : 3);
    if (style != DATE_MONTH_YEAR) {
        *out++ = ' ';
        out = calendar_number(out, date.day, 1);
        if (style == DATE_MONTH_DAY) return out;
        *out++ = ',';
    }
    *out++ = ' ';
    return calendar_number(out, date.year, 1);
}
[[maybe_unused]] static const char *calendar_date(char *out, CalendarDate date, enum CalendarStyle style) {
    if (!date.month) return "";
    calendar_print(out, date, style);
    return out;
}
[[maybe_unused]] static const char *calendar_range(char *out, const char *from, const char *to,
                                                  enum CalendarStyle style) {
    CalendarDate a = calendar_key(from, 0), b = calendar_key(to, 0);
    if (!a.month || !b.month) return "";
    bool years = a.year != b.year, same_month = !years && a.month == b.month;
    if (same_month && (a.day == b.day || style == DATE_MONTH_YEAR)) return calendar_date(out, b, style);
    if (years && style == DATE_MONTH_DAY) style = DATE_MEDIUM;
    char *tail = calendar_print(out, a, years ? style : style == DATE_MONTH_YEAR ? DATE_MONTH : DATE_MONTH_DAY);
    tail = calendar_word(tail, " – ", 5);
    char last[40];
    calendar_date(last, b, style);
    calendar_word(tail, last + (same_month ? 4 : 0), 39);
    return out;
}
[[maybe_unused]] static const char *calendar_time(char *out, CalendarDate date, bool two_digit) {
    if (!date.month) return "";
    int hour = date.minutes / 60;
    char *p = calendar_number(out, hour % 12 ? hour % 12 : 12, two_digit ? 2 : 1);
    *p++ = ':';
    p = calendar_number(p, date.minutes % 60, 2);
    calendar_word(p, hour >= 12 ? " PM" : " AM", 3);
    return out;
}
[[maybe_unused]] static const char *calendar_day(char *out, double then, double now, double offset,
                                                enum CalendarMode mode) {
    CalendarDate date = calendar_wall(then, offset), today = calendar_wall(now, offset);
    if (!date.month || !today.month) return "";
    int delta = calendar_index(date) - calendar_index(today);
    char *p = out;
    if (mode == DAY_LIST) {
        if (!delta) return calendar_time(out, date, false);
        if (delta == -1) return "Yesterday";
        if (delta >= -6 && delta < -1) return calendar_weekday(date);
        p = calendar_number(p, date.month, 1);
        *p++ = '/';
        p = calendar_number(p, date.day, 1);
        *p++ = '/';
        calendar_number(p, date.year % 100, 2);
        return out;
    }
    if (delta >= -1 && delta <= 1)
        p = calendar_word(p, delta < 0 ? "Yesterday" : delta ? "Tomorrow" : "Today", 9);
    else if (mode == DAY_SECTION) {
        if (delta >= -6 && delta <= 6) return calendar_weekday(date);
        p = calendar_word(p, calendar_weekday(date), 3);
        p = calendar_word(p, ", ", 2);
        calendar_print(p, date, date.year == today.year ? DATE_MONTH_DAY : DATE_MEDIUM);
    } else p = calendar_print(p, date, DATE_MEDIUM);
    if (mode == DAY_TIME) {
        p = calendar_word(p, " at ", 4);
        calendar_time(p, date, false);
    }
    return out;
}
#endif
#endif
