// The roster's function bodies that need no plan value: one body for each, which the current
// engine, the core's evaluator and the kernel's case link all call (`rules/RULES.md` P11). A
// function over plan values is in `runner/src/lists.rs`, `runner/src/strings.rs` or
// `runner/src/format`, each one source both engines compile.
#ifndef COMPILER_STDLIB_H
#define COMPILER_STDLIB_H
#include "../num/num.h"

enum calendar_unit : uint8_t {
    CALENDAR_UNIT_YEARS,
    CALENDAR_UNIT_MONTHS,
    CALENDAR_UNIT_DAYS,
};

// A normalization form of UAX #15.
enum unicode_form : uint8_t {
    UNICODE_FORM_NFC,
    UNICODE_FORM_NFD,
    UNICODE_FORM_NFKC,
    UNICODE_FORM_NFKD,
};

struct unicode_form_option {
    bool some;
    enum unicode_form value;
};

#include "support.h"

// ---- engine/stdlib/src/locale.rs ---------------------------------------------------------------

// `tag` in the order and case of RFC 5646 section 4.5, or `None` when it is no language tag. It
// is what `Intl.getCanonicalLocales` answers, except that an outdated code keeps its spelling:
// replacing one needs the alias table of CLDR.
struct slice_option locale_canonical(struct slice tag);
void locale_append(struct builder *out, struct slice_list parts);
// `parts` cut before each one that `starts`. What precedes the first is left out.
struct slice_list_list locale_runs(struct slice_list parts, bool (*starts)(void *context, struct slice), void *context);
bool locale_letters(struct slice part);
struct slice_list_size_option_size_option_triple_option locale_language(struct slice_list parts);
// The body of `u`: attributes, then keywords by key. A second keyword of the same key says
// nothing, and the value `true` is left out.
struct slice_list_option locale_unicode(struct slice_list body);
// The body of `t`: a language, then fields by key, each with a value.
struct slice_list_option locale_transformed(struct slice_list body);
// ---- engine/stdlib/src/number.rs ---------------------------------------------------------------

// `Math.round` (ECMA-262): the integer nearest `x`, a tie toward +∞, and -0 for a negative `x`
// that rounds to zero; NaN and the infinities are their own. `x - floor(x)` is exact for a finite
// double (below 2^52 the two share the grid; above it `x` is already an integer), so the tie test
// is too. Not `f64::round`, which breaks a tie away from zero. @ref LLP 1102 §3.2
double number_js_round(double x);
// `Math.max` of two numbers (ECMA-262 §21.3.2.24): NaN when either is NaN, and +0 above -0. Not
// `f64::max`, which returns the other operand of a NaN.
double number_js_max(double a, double b);
// `Math.min` of two numbers (ECMA-262 §21.3.2.25): NaN when either is NaN, and -0 below +0. Not
// `f64::min`, which returns the other operand of a NaN.
double number_js_min(double a, double b);
// `parseNumber(text)` (LLP 1102 §3.1): `trim`'s whitespace around an optional sign, digits with
// an optional fraction or a fraction alone, and an optional decimal exponent; the correctly
// rounded double (`exact_num`, as `Number()` reads it), or `None` for any other text, for a
// result past the largest finite, and for a nonzero numeral that rounds to zero.
struct f64_option number_parse_number(struct slice text);
// `Array.prototype.at`'s index into `len` items (LLP 1006 §3): the index as ToIntegerOrInfinity
// makes it (NaN is 0, fractions truncate toward zero), a negative one counted from the end, and
// `None` where JavaScript answers undefined.
struct size_option number_at_index(size_t len, double index);
// `range(n)`'s count (LLP 1017.003): `n` a whole number at least 0, or `Err` saying whether `n`
// is not finite.
bool number_range_count(double n, size_t *out, bool *error);
// ---- engine/stdlib/src/shortcut.rs -------------------------------------------------------------

// The web publisher leaves the command key to the reader's platform.
struct slice_option shortcut_modifier(struct slice_option host);
// Parse one shortcut, resolving `Mod` only in modifier position. The plus key may be written as
// `Plus`, `+` or the second plus of `Control++`.
bool shortcut_split_chord(struct slice chord, struct slice command, struct slice_list_slice_pair *out, struct slice *error);
// Whether two chords are one: the same modifiers in any order and the key compared without case.
// `Mod` is Control.
bool shortcut_same_chord(struct slice a, struct slice b);
// The buttons of a game controller that a shortcut can name, in the order of the standard
// gamepad.
extern const struct slice_list GAMEPAD;
// Key labels in Apple, Windows and other menus, shared with the web publisher.
extern const struct slice_slice_x3_pair_list KEYS;
// The empty platform leaves the label blank during web publication.
struct slice shortcut_label(struct slice chord, struct slice platform);
// ---- engine/stdlib/src/text.rs -----------------------------------------------------------------

// The web's `String.length` (and `maxlength`): UTF-16 code units.
size_t text_length(struct slice text);
// `String.prototype.trim`: `text` without its leading and trailing `is_js_space`.
struct slice text_trim(struct slice text);
// The first `count` extended grapheme clusters of `text`, spelled as they are in it (LLP 1088). A
// fraction truncates, and NaN or a negative count takes none.
struct slice text_first_graphemes(struct slice text, double count);
// The extended grapheme clusters of `text` in order (LLP 1088).
struct slice_list text_graphemes(struct slice text);
// JavaScript's `toLowerCase` (Unicode's default mapping with final sigma, no language tailoring),
// or `None` when the result would pass `max_bytes` of UTF-8 (LLP 1088 D2). A preflight counts the
// result first without allocating — each character's mapping, expansion included (`"İ"` grows
// from 2 bytes to 3); final sigma never changes a length, as `ς` and `σ` are both 2 bytes — and
// only a result that fits is mapped, whole, so `"ΟΣ"` is `"ος"`: no allocation passes the bound,
// and the result is always `str::to_lowercase`'s.
struct slice_option text_lowercase_bounded(struct slice text, size_t max_bytes);
// JavaScript's `toUpperCase` (Unicode's default full mapping, no language tailoring: `"ß"` is
// `"SS"`), or `None` when the result would pass `max_bytes` of UTF-8, counted first as
// `lowercase_bounded` counts. Uppercasing has no context rule, so each character's count is
// exact.
struct slice_option text_uppercase_bounded(struct slice text, size_t max_bytes);
// ---- engine/stdlib/src/time.rs -----------------------------------------------------------------

// A `YYYY-MM-DD` date (years 0 through 9999, a real day of the month).
struct i64_i64_i64_triple_option time_iso_date(struct slice s);
// Whole days since 1970-01-01 for a calendar date in years 1 through 9999.
struct i64_option time_iso_day(struct slice input);
// Whole calendar periods between Gregorian dates, including year zero (LLP 1102 §3.4).
struct i64_option time_calendar_diff(struct slice from, struct slice to, enum calendar_unit unit);
// Shift a day key, constraining a missing day to the end of the target month.
struct slice_option time_calendar_add(struct slice key, double n, enum calendar_unit unit);
// The Unix second at which the clocks of a zone show `day` at `time`, an `HH:MM` text. `None` for
// a local time that they skip or show twice. `offset` gives the seconds east of UTC at an
// instant.
struct i64_option time_timestamp_at(struct slice day, struct slice time, struct i64_option (*offset)(void *context, int64_t), void *context);
// The wall time of `epoch_ms` at `utc_offset` minutes east, in the one order LLP 1054.000.003 D7
// names: 1. a non-finite argument, or an offset past ±18 h, is invalid; 2. the instant is clipped
// first, as ECMA-262's TimeClip does (truncated toward zero, so `-0.5` is the epoch), as `new
// Date(epochMs)` is; 3. then shifted by `utc_offset × 60,000` ms, as a fixed-offset `timeZone`
// shifts it; 4. and the shifted wall time must fall in years 1–9999.
//
// There is no zero sentinel: `0` is 1970-01-01T00:00Z, as it is to `Intl`. `None` is invalid,
// which every entry prints as `""`.
struct f64_option time_wall_ms(double epoch_ms, double utc_offset);
// `formatTime(epochMs, utcOffset, style)` in `en-US`: `h:mm AM` for `"short"`, as
// `Intl.DateTimeFormat("en-US", { timeStyle: "short" })` prints it in a fixed-offset zone with
// U+0020 before the day period, and `hh:mm AM` for `"2-digit"`, as `{ hour: "2-digit", minute:
// "2-digit" }` prints it; `""` for a wall time out of range (@ref LLP 1054.000.003 D1, D7).
struct slice time_format_time(double epoch_ms, double utc_offset, bool two_digit);
// ---- engine/stdlib/src/unicode.rs --------------------------------------------------------------

struct unicode_form_option unicode_form_from_name(struct slice name);
// JavaScript's `normalize(form)`, or `None` when the result would pass `max_bytes` of UTF-8 (LLP
// 1088 D2).
struct slice_option unicode_normalize(struct slice text, enum unicode_form form, size_t max_bytes);
// `foldAccents(text)`: `text` in NFD with every nonspacing mark (`Mn`) removed and Hangul
// syllables left as written, or `None` when that would pass `max_bytes` of UTF-8 (LLP 1088).
struct slice_option unicode_fold_accents(struct slice text, size_t max_bytes);
// Whether a scalar of `text` has Unicode's `Ideographic` property (LLP 1088).
bool unicode_is_ideographic(struct slice text);
struct slice_option unicode_collect_bounded(struct scalar_list chars, size_t max_bytes);
#endif
