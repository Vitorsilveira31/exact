#include "base.h"
#include "../../engine/number.h"

bool character_is_escaped(uint32_t code);

static void put_escaped(struct builder *b, uint32_t code, char quote) {
    switch (code) {
    case 0: put(b, TEXT("\\0")); return;
    case '\t': put(b, TEXT("\\t")); return;
    case '\n': put(b, TEXT("\\n")); return;
    case '\r': put(b, TEXT("\\r")); return;
    case '\\': put(b, TEXT("\\\\")); return;
    default: break;
    }
    if (code == (unsigned char)quote) {
        put_byte(b, '\\');
        put_byte(b, quote);
    } else if (code < 0x20 || code == 0x7f || (code >= 0x80 && character_is_escaped(code))) {
        put_format(b, "\\u{{{:x}}}", code);
    } else {
        put_code_point(b, code);
    }
}
void put_text_debug(struct builder *b, struct slice text) {
    put_byte(b, '"');
    for (uint32_t at = 0; at < text.length;) put_escaped(b, next_code_point(text, &at), '"');
    put_byte(b, '"');
}
void put_character_debug(struct builder *b, uint32_t code) {
    put_byte(b, '\'');
    put_escaped(b, code, '\'');
    put_byte(b, '\'');
}

// The digits of a positive number, 0.digits x 10^point.
struct decimal {
    char digits[24];
    int length, point;
};
static struct decimal decimal_of(uint64_t digits, int point) {
    struct decimal d = {.point = point};
    char backward[24];
    do backward[d.length++] = (char)('0' + digits % 10);
    while (digits /= 10);
    for (int i = 0; i < d.length; i++) d.digits[i] = backward[d.length - 1 - i];
    return d;
}
static void put_plain(struct builder *b, const struct decimal *d, bool fraction) {
    if (d->point <= 0) {
        put(b, TEXT("0."));
        put_bytes(b, '0', (uint32_t)-d->point);
        put(b, (struct slice){d->digits, (uint32_t)d->length});
    } else if (d->point >= d->length) {
        put(b, (struct slice){d->digits, (uint32_t)d->length});
        put_bytes(b, '0', (uint32_t)(d->point - d->length));
        if (fraction) put(b, TEXT(".0"));
    } else {
        put(b, (struct slice){d->digits, (uint32_t)d->point});
        put_byte(b, '.');
        put(b, (struct slice){d->digits + d->point, (uint32_t)(d->length - d->point)});
    }
}
static void put_scientific(struct builder *b, const struct decimal *d) {
    put_byte(b, d->digits[0]);
    if (d->length > 1) {
        put_byte(b, '.');
        put(b, (struct slice){d->digits + 1, (uint32_t)(d->length - 1)});
    }
    put_byte(b, 'e');
    put_integer(b, d->point - 1);
}
// False when the text is complete: a number that is not finite, or zero.
static bool begin_number(struct builder *b, double n, bool fraction) {
    if (n != n) {
        put(b, TEXT("NaN"));
        return false;
    }
    if (is_negative(n)) put_byte(b, '-');
    if (!is_finite(n)) {
        put(b, TEXT("inf"));
        return false;
    }
    if (n == 0) {
        put(b, fraction ? TEXT("0.0") : TEXT("0"));
        return false;
    }
    return true;
}
void put_f64(struct builder *b, double n) {
    if (!begin_number(b, n, false)) return;
    int point;
    uint64_t digits = shortest_digits(fabs(n), false, &point);
    put_plain(b, &(struct decimal[]){decimal_of(digits, point)}[0], false);
}
void put_f64_debug(struct builder *b, double n) {
    if (!begin_number(b, n, true)) return;
    int point;
    uint64_t digits = shortest_digits(fabs(n), false, &point);
    struct decimal d = decimal_of(digits, point);
    if (fabs(n) >= 1e16 || fabs(n) < 1e-4)
        put_scientific(b, &d);
    else
        put_plain(b, &d, true);
}
void put_f32(struct builder *b, float n) {
    if (!begin_number(b, n, false)) return;
    int point;
    uint64_t digits = shortest_digits_single(fabsf(n), false, &point);
    put_plain(b, &(struct decimal[]){decimal_of(digits, point)}[0], false);
}
void put_f32_debug(struct builder *b, float n) {
    if (!begin_number(b, n, true)) return;
    int point;
    uint64_t digits = shortest_digits_single(fabsf(n), false, &point);
    struct decimal d = decimal_of(digits, point);
    if (fabsf(n) >= 1e16f || fabsf(n) < 1e-4f)
        put_scientific(b, &d);
    else
        put_plain(b, &d, true);
}

void slice_list_debug(struct builder *b, struct slice_list x) {
    put_byte(b, '[');
    EACH (text, x) {
        if (text != x.at)
            put(b, TEXT(", "));
        put_text_debug(b, *text);
    }
    put_byte(b, ']');
}

// One placeholder: `[[fill]align][+][#][0][width][.precision][?xXeb]`.
struct placeholder {
    uint32_t fill;
    char align; // '<', '^', '>' or 0
    bool plus, alternate, zeros;
    uint32_t width, precision; // NONE without a precision
    char form;                 // 0, '?', 'x', 'X', 'e' or 'b'
};
static struct placeholder read_placeholder(struct slice s) {
    struct placeholder p = {.fill = ' ', .precision = NONE};
    uint32_t at = 0, second = 0, first = s.length ? next_code_point(s, &second) : 0;
    if (second < s.length && (s.at[second] == '<' || s.at[second] == '^' || s.at[second] == '>')) {
        p.fill = first;
        p.align = s.at[second];
        at = second + 1;
    } else if (s.length && (s.at[0] == '<' || s.at[0] == '^' || s.at[0] == '>')) {
        p.align = s.at[at++];
    }
    if (at < s.length && s.at[at] == '+') p.plus = true, at++;
    if (at < s.length && s.at[at] == '#') p.alternate = true, at++;
    if (at < s.length && s.at[at] == '0') p.zeros = true, at++;
    for (; at < s.length && is_ascii_digit((unsigned char)s.at[at]); at++) p.width = p.width * 10 + (uint32_t)(s.at[at] - '0');
    if (at < s.length && s.at[at] == '.')
        for (p.precision = 0, at++; at < s.length && is_ascii_digit((unsigned char)s.at[at]); at++)
            p.precision = p.precision * 10 + (uint32_t)(s.at[at] - '0');
    if (at < s.length) p.form = s.at[at++];
    if (at != s.length) panic(TEXT("a template has an unknown placeholder"));
    return p;
}
static void put_digits(struct builder *b, uint64_t n, uint32_t radix, bool upper) {
    char digits[64];
    uint32_t count = 0;
    do digits[count++] = (upper ? "0123456789ABCDEF" : "0123456789abcdef")[n % radix];
    while (n /= radix);
    while (count) put_byte(b, digits[--count]);
}
static void put_argument(struct builder *b, const struct argument *a, struct placeholder p) {
    struct builder text = {};
    bool number = a->kind != ARGUMENT_TEXT && a->kind != ARGUMENT_CHARACTER && a->kind != ARGUMENT_TRUTH;
    switch (a->kind) {
    case ARGUMENT_TEXT:
        if (p.form == '?') {
            put_text_debug(&text, a->text);
        } else {
            struct slice shown = a->text;
            if (p.precision != NONE) {
                uint32_t end = 0;
                for (uint32_t i = 0; i < p.precision && end < shown.length; i++) next_code_point(shown, &end);
                shown.length = end;
            }
            put(&text, shown);
        }
        break;
    case ARGUMENT_CHARACTER:
        if (p.form == '?')
            put_character_debug(&text, a->code);
        else
            put_code_point(&text, a->code);
        break;
    case ARGUMENT_TRUTH: put(&text, a->truth ? TEXT("true") : TEXT("false")); break;
    case ARGUMENT_INTEGER:
    case ARGUMENT_NATURAL: {
        bool minus = a->kind == ARGUMENT_INTEGER && a->integer < 0;
        uint64_t n = a->natural;
        if (p.form == 'x' || p.form == 'X' || p.form == 'b') {
            if (minus) panic(TEXT("a negative number is not written in hexadecimal"));
            if (p.alternate) put(&text, p.form == 'b' ? TEXT("0b") : TEXT("0x"));
            put_digits(&text, n, p.form == 'b' ? 2 : 16, p.form == 'X');
        } else {
            if (minus) put_byte(&text, '-');
            put_unsigned(&text, minus ? 0 - n : n);
        }
        break;
    }
    case ARGUMENT_NUMBER:
    case ARGUMENT_SINGLE: {
        double n = a->kind == ARGUMENT_NUMBER ? a->number : (double)a->single;
        if (p.form == 'e') {
            if (begin_number(&text, n, false)) {
                int point;
                uint64_t digits = a->kind == ARGUMENT_NUMBER ? shortest_digits(fabs(n), false, &point)
                                                             : shortest_digits_single(fabsf(a->single), false, &point);
                put_scientific(&text, &(struct decimal[]){decimal_of(digits, point)}[0]);
            } else if (n == 0) {
                put(&text, TEXT("e0"));
            }
        } else if (p.precision != NONE && is_finite(n)) {
            put_fixed(&text, n, p.precision, HALF_TO_EVEN);
        } else if (a->kind == ARGUMENT_SINGLE) {
            (p.form == '?' ? put_f32_debug : put_f32)(&text, a->single);
        } else {
            (p.form == '?' ? put_f64_debug : put_f64)(&text, n);
        }
        break;
    }
    }
    struct slice shown = built(&text);
    if (p.plus && number && shown.at[0] != '-' && shown.at[0] != 'N') {
        struct builder signed_text = {};
        put_byte(&signed_text, '+');
        put(&signed_text, shown);
        shown = built(&signed_text);
    }
    uint32_t length = slice_characters(shown), space = p.width > length ? p.width - length : 0;
    if (p.zeros && number && space) {
        // Zeros go after the sign and the `0x`.
        uint32_t head = shown.at[0] == '-' || shown.at[0] == '+';
        if (p.alternate && p.form && p.form != '?') head += 2;
        put(b, slice_to(shown, head));
        put_bytes(b, '0', space);
        put(b, slice_from(shown, head));
        return;
    }
    char align = p.align ? p.align : number ? '>' : '<';
    uint32_t before = align == '>' ? space : align == '^' ? space / 2 : 0;
    for (uint32_t i = 0; i < before; i++) put_code_point(b, p.fill);
    put(b, shown);
    for (uint32_t i = before; i < space; i++) put_code_point(b, p.fill);
}

void put_arguments(struct builder *b, const char *template, const struct argument *arguments, uint32_t count) {
    struct slice text = slice_of(template);
    uint32_t next = 0, start = 0;
    for (uint32_t at = 0; at < text.length;) {
        char c = text.at[at];
        if (c != '{' && c != '}') {
            at++;
            continue;
        }
        put(b, slice_range(text, start, at));
        if (at + 1 < text.length && text.at[at + 1] == c) {
            put_byte(b, c);
            start = at += 2;
            continue;
        }
        uint32_t end = slice_find(text, TEXT("}"), at);
        if (c == '}' || end == NONE || next == count) panic(slice_join(TEXTS(TEXT("a template does not fit its arguments: "), text), TEXT("")));
        struct slice inside = slice_range(text, at + 1, end);
        if (inside.length && inside.at[0] != ':') panic(slice_join(TEXTS(TEXT("a template names an argument: "), text), TEXT("")));
        put_argument(b, &arguments[next++], read_placeholder(inside.length ? slice_from(inside, 1) : inside));
        start = at = end + 1;
    }
    put(b, slice_from(text, start));
    if (next != count) panic(slice_join(TEXTS(TEXT("a template leaves arguments out: "), text), TEXT("")));
}
struct slice format_arguments(const char *template, const struct argument *arguments, uint32_t count) {
    struct builder b = {};
    put_arguments(&b, template, arguments, count);
    return built(&b);
}

bool slice_f64(struct slice a, double *out) { return read_number(a, out); }
bool slice_f32(struct slice a, float *out) { return read_single(a, out); }
