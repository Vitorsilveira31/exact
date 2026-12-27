// parseNumber accepts decimal text with optional signs, point, and exponent.
// Keep enough digits to place the result on either side of any binary64
// midpoint. A midpoint uses at most 54 mantissa bits times 5^1075, or 768
// decimal digits. Further nonzero digits only matter if the prefix ties.
static const char *skip_number_spaces(const char *s) {
    while (*s) {
        const char *start = s;
        if (!whitespace(next_character(&s))) return start;
    }
    return s;
}
static int decimal_bits(const DecimalInt *n) {
    int size = 32 * (n->size - 1);
    for (uint32_t word = n->limb[n->size - 1]; word; word >>= 1) ++size;
    return size;
}
static bool parse_decimal(const char *s, double *out) {
    s = skip_number_spaces(s);
    bool negative = *s == '-';
    if (negative || *s == '+') ++s;
    bool any = false, point = false, sticky = false;
    int significant = 0, fraction = 0, kept = 0;
    DecimalInt n = decimal_int(0);
    while (json_digit(*s) || (*s == '.' && !point)) {
        if (*s == '.') {
            point = true;
            ++s;
            continue;
        }
        any = true;
        int digit = *s++ - '0';
        if (point) ++fraction;
        if (!digit && !significant) continue;
        ++significant;
        if (kept < 768) {
            decimal_multiply_add(&n, 10, digit);
            ++kept;
        } else if (digit) sticky = true;
    }
    if (!any) return false;
    int exponent = 0;
    if (*s == 'e' || *s == 'E') {
        ++s;
        bool minus = *s == '-';
        if (minus || *s == '+') ++s;
        if (!json_digit(*s)) return false;
        while (json_digit(*s)) {
            if (exponent < 10000000) exponent = exponent * 10 + (*s - '0');
            ++s;
        }
        if (minus) exponent = -exponent;
    }
    if (*skip_number_spaces(s)) return false;
    if (!significant) {
        *out = negative ? -0.0 : 0.0;
        return true;
    }
    int order = exponent + significant - fraction - 1;
    if (order < -324 || order > 308) return false;
    int scale = order + 1 - kept;
    if (!scale && kept <= 15) {
        double value = (double)(((uint64_t)n.limb[1] << 32) | n.limb[0]);
        *out = negative ? -value : value;
        return true;
    }
    DecimalInt den = decimal_int(1);
    DecimalInt *scaled = scale < 0 ? &den : &n;
    int places = scale < 0 ? -scale : scale;
    while (places >= 9) {
        decimal_scale(scaled, 1000000000);
        places -= 9;
    }
    while (places--) decimal_scale(scaled, 10);

    // Normalize n/den into [1, 2) and retain up to 53 bits. A subnormal
    // loses one bit of precision for each exponent below -1022.
    int power = decimal_bits(&n) - decimal_bits(&den);
    if (power > 0) decimal_shift(&den, power);
    if (power < 0) decimal_shift(&n, -power);
    if (decimal_compare(&n, &den) < 0) {
        --power;
        decimal_scale(&n, 2);
    }
    if (power > 1023 || power < -1075) return false;
    uint64_t mantissa = 0;
    int bits = power < -1022 ? power + 1075 : 53;
    for (int i = 0; i < bits; ++i) {
        mantissa <<= 1;
        if (decimal_compare(&n, &den) >= 0) {
            decimal_subtract(&n, &den);
            ++mantissa;
        }
        decimal_scale(&n, 2);
    }
    int half = decimal_compare(&n, &den);
    if (half > 0 || (!half && (sticky || (mantissa & 1)))) ++mantissa;
    if (!mantissa) return false;
    // Adding the implicit high bit of a normal also handles a rounding
    // carry into the next exponent, including overflow to infinity.
    uint64_t raw = mantissa;
    if (power >= -1022) raw += (uint64_t)(power + 1022) << 52;
    if (raw >= (0x7ffull << 52)) return false;
    double value = (Binary64){.bits = raw}.value;
    *out = negative ? -value : value;
    return true;
}

[[maybe_unused]] static const Json *parse_numeric_into(Json *slot, const char *text) {
    double value;
    if (!parse_decimal(text, &value)) return NULL;
    *slot = (Json){.kind = J_NUMBER, .number = value};
    return slot;
}
