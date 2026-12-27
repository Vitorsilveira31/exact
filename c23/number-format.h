// Contract's en-US number styles use decimal digits of the shortest
// round-trip value. Rounding the binary input directly would round 1.005
// down when displaying USD and scaling it by 100 can overflow.
#ifdef EX_NUMBER_FORMAT
enum NumberStyle { FMT_DECIMAL, FMT_PERCENT, FMT_COMPACT, FMT_FILE };

typedef struct {
    // Carry, up to 309 integer digits, percent shift, 100 fraction
    // digits and a guard. Compact may instead keep 325 fraction digits.
    char digits[1 + 309 + 2 + 100 + 1];
    int first, point, end, scale;
} NumberParts;

static void number_parts(NumberParts *p, double x, enum NumberStyle style, int minimum, int maximum) {
    char shortest[17] = {'0'};
    bool compact = style == FMT_COMPACT;
    int power = 0, count = x == 0 ? 1 : decimal_digits(x, shortest, &power, compact);
    if (style == FMT_PERCENT) power += 2;
    p->scale = 0;
    if (compact) {
#ifdef EX_LANGUAGE_FORMATS
        // The table can omit a magnitude or use a non-Western scale.
        Phrase entries = lang_field(LF_compact);
        for (int i = 0; i < entries.n && p->scale < power; ++i)
            if (entries.s[i] == 31) ++p->scale;
        Phrase size = lang_part(lang_item(LF_compact,p->scale),0);
        if (size.n) {
            int shown = phrase_number(size);
            if (shown >= 0 && shown <= p->scale + 1) power -= p->scale + 1 - shown;
        }
#else
        p->scale = power < 3 ? 0 : power < 12 ? power / 3 : 4;
        power -= p->scale * 3;
#endif
        maximum = power < 1 ? 1 - power : 0;
    }
    int point = p->point = power >= 0 ? 2 + power : 2;
    int cut = point + maximum;
    for (int i = 0; i <= cut; ++i) p->digits[i] = '0';
    for (int i = 0, j = point - 1 - power; i < count && j <= cut; ++i, ++j)
        p->digits[j] = shortest[i];

    // Half away from zero, including a carry past the decimal point.
    if (!compact && p->digits[cut] >= '5') {
        int i = cut - 1;
        while (p->digits[i] == '9') p->digits[i--] = '0';
        ++p->digits[i];
    }
    p->first = 0;
    while (p->first < point - 1 && p->digits[p->first] == '0') ++p->first;
    while (cut > point + minimum && p->digits[cut - 1] == '0') --cut;
    p->end = cut;
}

#ifdef EX_LANGUAGE_FORMATS
#include "localized-number.h"
#else
[[maybe_unused]] static const char *format_number(char *out, double value, enum NumberStyle style,
                                                 int minimum, int maximum, const char *symbol) {
    if (!(value >= -DBL_MAX && value <= DBL_MAX)) return "";
    bool negative = ((Binary64){.value=value}).bits >> 63;
    double x = negative ? -value : value;
    NumberParts p;
    const char *suffix = "";
    if (style == FMT_FILE) {
        // Promotion to the next decimal unit is decided after rounding.
        static const double sizes[] = {1, 1e3, 1e6, 1e9, 1e12, 1e15};
        static const char *const units[] = {" bytes", " KB", " MB", " GB", " TB", " PB"};
        int i = 0;
        for (;; ++i) {
            number_parts(&p, x / sizes[i], style, 0, i < 2 ? 0 : i == 2 ? 1 : 2);
            if (i == 5 || p.point - p.first <= 3) break;
        }
        suffix = i == 0 && p.point - p.first == 1 && p.digits[p.first] == '1' ? " byte" : units[i];
        if (p.digits[p.first] == '0') negative = false;
    } else {
        if (style == FMT_COMPACT && x == 0) return "0";
        number_parts(&p, x, style, minimum, maximum);
        if (style == FMT_PERCENT) suffix = "%";
        if (style == FMT_COMPACT) {
            static const char *const scales[] = {"", "K", "M", "B", "T"};
            suffix = scales[p.scale];
        }
    }
    // Up to 311 integer digits, 103 separators, sign, currency or suffix,
    // point and 100 fractional digits. Every generated buffer has room.
    static_assert(CAP >= 528);
    char *s = out;
    if (negative) *s++ = '-';
    while (*symbol) *s++ = *symbol++;
    bool group = p.point - p.first >= (style == FMT_COMPACT ? 5 : 4);
    for (int i = p.first; i < p.point; ++i) {
        if (group && i != p.first && (p.point - i) % 3 == 0) *s++ = ',';
        *s++ = p.digits[i];
    }
    if (p.point < p.end) *s++ = '.';
    for (int i = p.point; i < p.end; ++i) *s++ = p.digits[i];
    while (*suffix) *s++ = *suffix++;
    *s = 0;
    return out;
}
#endif
#endif
