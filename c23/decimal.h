// Contract uses the shortest decimal that rounds back to the same binary64.
// Formatting and parsing use integer arithmetic over a common denominator.
// Parsing needs at most 10^1091 (768 significant digits at exponent -324)
// with two extra bits for normalization and rounding. 116 limbs suffice.
#include <float.h>
#include <stdint.h>
static_assert(sizeof(double) == 8 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024);

static char *integer_text(char *dst, int n) {
    char digits[10];
    unsigned u = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    int i = 0, j = 0;
    do {
        digits[i++] = '0' + u % 10;
        u /= 10;
    } while (u);
    if (n < 0) dst[j++] = '-';
    while (i)
        dst[j++] = digits[--i];
    dst[j] = 0;
    return dst;
}

typedef union { double value; uint64_t bits; } Binary64;
typedef struct {
    uint32_t limb[116];
    int size;
} DecimalInt;

static DecimalInt decimal_int(uint64_t n) {
    return (DecimalInt){{(uint32_t)n, (uint32_t)(n >> 32)}, n >> 32 ? 2 : 1};
}
static void decimal_multiply_add(DecimalInt *a, uint32_t factor, uint64_t carry) {
    for (int i = 0; i < a->size; ++i) {
        uint64_t v = (uint64_t)a->limb[i] * factor + carry;
        a->limb[i] = (uint32_t)v;
        carry = v >> 32;
    }
    if (carry) a->limb[a->size++] = (uint32_t)carry;
}
static void decimal_scale(DecimalInt *a, uint32_t factor) {
    decimal_multiply_add(a, factor, 0);
}
static void decimal_shift(DecimalInt *a, int bits) {
    while (bits >= 31) {
        decimal_scale(a, 1u << 31);
        bits -= 31;
    }
    decimal_scale(a, 1u << bits);
}
static int decimal_compare(const DecimalInt *a, const DecimalInt *b) {
    if (a->size != b->size) return a->size - b->size;
    for (int i = a->size - 1; i >= 0; --i)
        if (a->limb[i] != b->limb[i]) return a->limb[i] < b->limb[i] ? -1 : 1;
    return 0;
}
static void decimal_subtract(DecimalInt *a, const DecimalInt *b) {
    uint64_t borrow = 0;
    for (int i = 0; i < a->size; ++i) {
        uint64_t v = (uint64_t)a->limb[i] - (i < b->size ? b->limb[i] : 0) - borrow;
        a->limb[i] = (uint32_t)v;
        borrow = v >> 63;
    }
    while (a->size > 1 && !a->limb[a->size - 1]) --a->size;
}

// Extract a single decimal digit, leaving the exact remainder.
static int decimal_digit(DecimalInt *n, const DecimalInt *den) {
    int digit = 0;
    while (decimal_compare(n, den) >= 0) {
        decimal_subtract(n, den);
        ++digit;
    }
    return digit;
}

// Emit the significant digits of a finite positive value and return their
// count. At a power of two the preceding float can be twice as close.
static int decimal_digits(double x, char digits[17], int *power, bool ties_up) {
    Binary64 raw = {.value = x};
    int exponent = (int)(raw.bits >> 52);
    uint64_t mantissa = raw.bits & ((1ull << 52) - 1);
    bool asymmetric = !mantissa && exponent > 1;
    bool even = !(mantissa & 1);
    if (exponent) mantissa |= 1ull << 52;
    int shift = (exponent ? exponent : 1) - 1023 - 52 - 2;
    DecimalInt n = decimal_int(4 * mantissa), den = decimal_int(1);
    DecimalInt low = decimal_int(asymmetric ? 1 : 2), high = decimal_int(2);
    if (shift < 0) decimal_shift(&den, -shift);
    else {
        decimal_shift(&n, shift);
        decimal_shift(&low, shift);
        decimal_shift(&high, shift);
    }
    int k = 0;
    while (decimal_compare(&n, &den) >= 0) {
        decimal_scale(&den, 10);
        ++k;
    }
    int count = 0;
    for (;;) {
        decimal_scale(&n, 10);
        decimal_scale(&low, 10);
        decimal_scale(&high, 10);
        if (!count) {
            --k;
            if (decimal_compare(&n, &den) < 0) continue;
        }
        int digit = decimal_digit(&n, &den);
        digits[count++] = (char)('0' + digit);

        // The lower and upper candidates differ by one in this position.
        // A tie on a boundary belongs to the float with even mantissa.
        DecimalInt complement = den;
        decimal_subtract(&complement, &n);
        bool down = decimal_compare(&n, &low) < (even ? 1 : 0);
        bool up = decimal_compare(&complement, &high) < (even ? 1 : 0);
        if (!down && !up) continue;
        int nearer = decimal_compare(&n, &complement);
        if (up && (!down || nearer > 0 || (!nearer && (ties_up || (digit & 1))))) {
            while (count && digits[count - 1] == '9') --count;
            if (count) ++digits[count - 1];
            else {
                digits[count++] = '1';
                ++k;
            }
        }
        *power = k;
        return count;
    }
}

[[maybe_unused]] static char *decimal(char *dst, double value) {
    if (value >= -2147483648. && value <= 2147483647. && (int)value == value)
        return integer_text(dst, (int)value);
    int n = 0;
    if (value < 0) {
        dst[n++] = '-';
        value = -value;
    }
    if (!(value <= DBL_MAX)) {
        const char *name = value != value ? "NaN" : "Infinity";
        while (*name) dst[n++] = *name++;
        dst[n] = 0;
        return dst;
    }
    // Common timestamps and integer identifiers fit exactly in a double.
    if (value <= 9007199254740991. && (uint64_t)value == value) {
        char digits[16];
        int count = 0;
        for (uint64_t v = (uint64_t)value; v; v /= 10) digits[count++] = (char)('0' + v % 10);
        while (count) dst[n++] = digits[--count];
        dst[n] = 0;
        return dst;
    }
    char digits[17];
    int k;
    int count = decimal_digits(value, digits, &k, false);
    if (k < -6 || k >= 21) {
        dst[n++] = digits[0];
        if (count > 1) dst[n++] = '.';
        for (int i = 1; i < count; ++i) dst[n++] = digits[i];
        dst[n++] = 'e';
        if (k >= 0) dst[n++] = '+';
        integer_text(dst + n, k);
        return dst;
    }
    if (k < 0) {
        dst[n++] = '0';
        dst[n++] = '.';
        for (int i = -1; i > k; --i) dst[n++] = '0';
    }
    for (int i = 0; i < count || i <= k; ++i) {
        if (i && i == k + 1) dst[n++] = '.';
        dst[n++] = i < count ? digits[i] : '0';
    }
    dst[n] = 0;
    return dst;
}

// toFixed rounds the exact binary value to a fixed number of fractional
// digits. formatDecimal moves the point in an integer count of units.
// Both use at most 309 integer digits (DBL_MAX) and 100 decimal places.
[[maybe_unused]] static char *decimal_fixed(char *dst, double value, int places, bool units) {
    dst[0] = 0;
    if (!(value >= -DBL_MAX && value <= DBL_MAX)) return dst;
    bool negative = value < 0;
    double x = negative ? -value : value;
    if (!units && x >= 1e21) return decimal(dst, value);

    Binary64 raw = {.value = x};
    int exponent = (int)((raw.bits >> 52) & 0x7ff);
    uint64_t mantissa = raw.bits & ((1ull << 52) - 1);
    if (exponent) mantissa |= 1ull << 52;
    int shift = (exponent ? exponent : 1) - 1023 - 52;
    DecimalInt n = decimal_int(mantissa), den = decimal_int(1);
    if (shift < 0) decimal_shift(&den, -shift);
    else decimal_shift(&n, shift);

    int whole = 0;
    while (decimal_compare(&n, &den) >= 0) {
        decimal_scale(&den, 10);
        ++whole;
    }
    // Reserve one digit for a carry. toFixed stops below 1e21 so its
    // fractional digits fit comfortably in the same array.
    char digits[310] = {'0'};
    int count = 1, limit = whole + (units ? 0 : places);
    for (int i = 0; i < limit; ++i) {
        decimal_scale(&n, 10);
        digits[count++] = (char)('0' + decimal_digit(&n, &den));
    }
    if (units) {
        if (n.size > 1 || n.limb[0]) return dst;
    } else {
        // Ties round away from zero on the original binary64 value.
        decimal_scale(&n, 2);
        if (decimal_compare(&n, &den) >= 0) {
            int i = count - 1;
            while (digits[i] == '9') digits[i--] = '0';
            ++digits[i];
        }
    }
    int len = 0;
    if (negative) dst[len++] = '-';
    int start = digits[0] == '0';
    if (start >= count - places) start = count - places - 1;
    for (int i = start; i < count; ++i) {
        if (i == count - places) dst[len++] = '.';
        dst[len++] = i < 0 ? '0' : digits[i];
    }
    dst[len] = 0;
    return dst;
}
