// Copies, equality and order of the types of num.h.
#include "num.h"

struct parse_float_error parse_float_error_clone(const struct parse_float_error *x) {
    return *x;
}
bool parse_float_error_equal(const struct parse_float_error *a, const struct parse_float_error *b) {
    return a->kind == b->kind;
}
int parse_float_error_compare(const struct parse_float_error *a, const struct parse_float_error *b) {
    return (a->kind > b->kind) - (a->kind < b->kind);
}
struct format format_clone(const struct format *x) {
    return *x;
}
bool format_equal(const struct format *a, const struct format *b) {
    return a->p == b->p && a->min_e2 == b->min_e2 && a->max_e2 == b->max_e2 && a->min_k == b->min_k && a->max_k == b->max_k && a->sign == b->sign && a->inf == b->inf && a->nan == b->nan && a->fast_mantissa == b->fast_mantissa && a->fast_exp == b->fast_exp;
}
int format_compare(const struct format *a, const struct format *b) {
    int order = (a->p > b->p) - (a->p < b->p);
    if (!order) order = (a->min_e2 > b->min_e2) - (a->min_e2 < b->min_e2);
    if (!order) order = (a->max_e2 > b->max_e2) - (a->max_e2 < b->max_e2);
    if (!order) order = (a->min_k > b->min_k) - (a->min_k < b->min_k);
    if (!order) order = (a->max_k > b->max_k) - (a->max_k < b->max_k);
    if (!order) order = (a->sign > b->sign) - (a->sign < b->sign);
    if (!order) order = (a->inf > b->inf) - (a->inf < b->inf);
    if (!order) order = (a->nan > b->nan) - (a->nan < b->nan);
    if (!order) order = (a->fast_mantissa > b->fast_mantissa) - (a->fast_mantissa < b->fast_mantissa);
    return order ? order : (a->fast_exp > b->fast_exp) - (a->fast_exp < b->fast_exp);
}
struct big_storage big_storage_clone(const struct big_storage *x) {
    struct big_storage copy = *x;
    switch (copy.kind) {
    case BIG_STORAGE_HEAP:
        copy.heap = u32_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool big_storage_equal(const struct big_storage *a, const struct big_storage *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BIG_STORAGE_INLINE:
        return u32_x40_equal(&a->inline_.limbs, &b->inline_.limbs) && a->inline_.len == b->inline_.len;
    case BIG_STORAGE_HEAP:
        return u32_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int big_storage_compare(const struct big_storage *a, const struct big_storage *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BIG_STORAGE_INLINE: {
        int order = u32_x40_compare(&a->inline_.limbs, &b->inline_.limbs);
        return order ? order : (a->inline_.len > b->inline_.len) - (a->inline_.len < b->inline_.len);
    }
    case BIG_STORAGE_HEAP: {
        return u32_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct big big_clone(const struct big *x) {
    struct big copy = *x;
    copy.value = big_storage_clone(&copy.value);
    return copy;
}
bool big_equal(const struct big *a, const struct big *b) {
    return big_storage_equal(&a->value, &b->value);
}
int big_compare(const struct big *a, const struct big *b) {
    return big_storage_compare(&a->value, &b->value);
}
struct shortest shortest_clone(struct shortest x) {
    return x;
}
bool shortest_equal(struct shortest a, struct shortest b) {
    return a.value == b.value;
}
int shortest_compare(struct shortest a, struct shortest b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct shortest32 shortest32_clone(struct shortest32 x) {
    return x;
}
bool shortest32_equal(struct shortest32 a, struct shortest32 b) {
    return a.value == b.value;
}
int shortest32_compare(struct shortest32 a, struct shortest32 b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct fixed fixed_clone(struct fixed x) {
    return x;
}
bool fixed_equal(struct fixed a, struct fixed b) {
    return a.value == b.value && a.places == b.places;
}
int fixed_compare(struct fixed a, struct fixed b) {
    int order = (a.value > b.value) - (a.value < b.value);
    return order ? order : (a.places > b.places) - (a.places < b.places);
}
struct decoded decoded_clone(const struct decoded *x) {
    return *x;
}
bool decoded_equal(const struct decoded *a, const struct decoded *b) {
    return a->mant == b->mant && a->exp == b->exp && a->subnormal == b->subnormal;
}
int decoded_compare(const struct decoded *a, const struct decoded *b) {
    int order = (a->mant > b->mant) - (a->mant < b->mant);
    if (!order) order = (a->exp > b->exp) - (a->exp < b->exp);
    return order ? order : (a->subnormal > b->subnormal) - (a->subnormal < b->subnormal);
}
struct decoded_option decoded_option_clone(struct decoded_option x) {
    return x;
}
bool decoded_option_equal(struct decoded_option a, struct decoded_option b) {
    return a.some == b.some && (!a.some || decoded_equal(&a.value, &b.value));
}
int decoded_option_compare(struct decoded_option a, struct decoded_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return decoded_compare(&a.value, &b.value);
}
struct decoded_option_option decoded_option_option_clone(struct decoded_option_option x) {
    return x;
}
bool decoded_option_option_equal(struct decoded_option_option a, struct decoded_option_option b) {
    return a.some == b.some && (!a.some || decoded_option_equal(a.value, b.value));
}
int decoded_option_option_compare(struct decoded_option_option a, struct decoded_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return decoded_option_compare(a.value, b.value);
}
