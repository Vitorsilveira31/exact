// The `format` functions: toFixed, formatDecimal, formatTime, formatDate, formatDateRange, formatDay,
// formatNumber, formatDuration and relativeTime. The empty locale tag is en-US, answered in format.c;
// any other tag goes to locale_format in format-locale.c.
#ifndef ENGINE_FORMAT_H
#define ENGINE_FORMAT_H
#include "calls.h"

// The localized functions, which take the locale as their last argument.
enum format_call : uint8_t {
    FORMAT_CALL_TIME,
    FORMAT_CALL_DATE,
    FORMAT_CALL_DATE_RANGE,
    FORMAT_CALL_DAY,
    FORMAT_CALL_NUMBER,
    FORMAT_CALL_DURATION,
    FORMAT_CALL_RELATIVE,
};

// Answers a call in a locale with the data its table carries, or refuses it with TRAP_TYPE_MISMATCH
// when the table has none or an argument does not fit. Provided by format-locale.c. Returns false
// with the trap set, including when the answer is too long to give.
bool locale_format(struct call *c, enum format_call which, struct slice locale, struct value *out);

// The digits of a number rounded half away from zero, from its shortest decimal form. The
// text lives in the `struct decimal_text` that made it, so that one must outlive the digits.
// `whole` is never empty ("0" for none) and `fraction` has at least `min` digits, at most `max`.
struct decimal_text {
    char bytes[1 + 309 + 2 + 100 + 1];
    uint32_t end;
    uint32_t point; // NONE until the text has a point
};
struct number_digits {
    struct slice whole, fraction;
};
// Rounds |n| after moving its point `shift` places right, keeping `max` fraction digits at most.
struct number_digits decimal_round(struct decimal_text *d, double n, uint32_t shift, uint32_t min,
                                   uint32_t max);
// Writes the whole digits in groups of three, from `minimum` digits on, then the fraction.
void put_grouped(struct builder *b, struct slice whole, struct slice fraction, uint32_t minimum);
// The digits of |n| in its shortest form: `length` integer digits (none below one) and the digits.
struct decimal_span {
    uint32_t length;
    struct slice digits;
};
struct decimal_span decimal_shortest(struct decimal_text *d, double n);
// The fraction without its trailing zeros, but at least `min` digits.
struct slice trim_fraction(struct slice fraction, uint32_t min);

// The largest field in which two days differ, and the modes of `formatDay`.
enum apart_kind : uint8_t { APART_SAME, APART_DAYS, APART_MONTHS, APART_YEARS };
enum apart_kind apart_of(double from, double to);
enum day_mode : uint8_t { DAY_DAY, DAY_DAY_TIME, DAY_LIST, DAY_SECTION };

// Days since 1970-01-01 of a wall time in milliseconds, and the wall time of an instant at an offset
// in minutes. False when the wall time is out of range.
int64_t day_index(double wall);
bool wall_of(double epoch, double offset, double *wall);
// A timestamp's wall time at an offset, or a day key's midnight (no shift). False for neither.
bool date_wall(const struct value *input, double offset, double *wall);
// formatDate's English text for a style, which is `""` without a wall time. False for a style it lacks.
bool put_date_style(struct builder *b, struct slice style, bool has_wall, double wall);

// A whole number from 0 to `max`, as a count or a digits argument. False for any other number.
bool whole_within(double n, uint32_t max, uint32_t *out);
// The index and the digits of a currency code in the en-US roster. False for a code it does not have.
bool currency_position(struct slice code, uint32_t *index, uint32_t *digits);

// The units of relativeTime, with their lengths in milliseconds and the count at which the next
// unit takes over, and the count of a unit in `ms`, rounded half up.
struct relative_unit {
    const char *name;
    double length, carry;
};
extern const struct relative_unit RELATIVE_UNITS[6];
double relative_count(double ms, uint32_t at);

// A locale's number symbols: the digits (`digit[0]` empty for ASCII), the decimal and group
// symbols, and the grouping text (primary size, secondary size, fewest grouped digits).
struct locale_number {
    struct slice digit[10];
    struct slice decimal, group, grouping;
};
// Writes the whole and fraction digits with the locale's grouping, grouping from `least` digits on.
void write_locale_body(struct builder *b, const struct locale_number *n, struct slice whole,
                       struct slice fraction, uint32_t least);
// The plural category letter of a whole number, from the letters of 0 to 199. `x` when there is none.
uint8_t whole_category(struct slice letters, struct slice whole);

// The pieces of a text cut at the bytes `first` and `second` (0 for none). A text without a separator is
// one piece, even when it is empty.
struct pieces {
    struct slice rest;
    bool done;
};
bool next_piece(struct pieces *p, uint8_t first, uint8_t second, struct slice *out);
// The piece at `index`, false when the text has fewer.
bool nth_piece(struct slice text, uint8_t first, uint8_t second, uint32_t index, struct slice *out);

// The units of a locale, from its record: the words of each unit as the record writes them, the sign
// of a negative number and the number symbols. Implemented in format-units.c.
struct unit_words {
    struct slice forms, negative;
    const struct locale_number *number;
};
void units_file_size(double bytes, const struct unit_words *w, struct builder *b);
// False for a style or units the record does not have.
bool units_duration(double ms, struct slice style, struct slice units, const struct unit_words *w,
                    struct builder *b);
// False for a unit the record does not have.
bool units_relative(double ms, struct slice unit, const struct unit_words *w, struct builder *b);
#endif
