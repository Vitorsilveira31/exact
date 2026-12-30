// Copies, equality and order of the types of observe.h.
#include "observe.h"

struct observe_observed observe_observed_clone(const struct observe_observed *x) {
    return *x;
}
bool observe_observed_equal(const struct observe_observed *a, const struct observe_observed *b) {
    return slice_equal(a->text, b->text) && a->remaining == b->remaining;
}
int observe_observed_compare(const struct observe_observed *a, const struct observe_observed *b) {
    int order = slice_compare(a->text, b->text);
    return order ? order : (a->remaining > b->remaining) - (a->remaining < b->remaining);
}
struct observe_observed_option observe_observed_option_clone(struct observe_observed_option x) {
    return x;
}
bool observe_observed_option_equal(struct observe_observed_option a, struct observe_observed_option b) {
    return a.some == b.some && (!a.some || observe_observed_equal(&a.value, &b.value));
}
int observe_observed_option_compare(struct observe_observed_option a, struct observe_observed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return observe_observed_compare(&a.value, &b.value);
}
struct observe_reader observe_reader_clone(const struct observe_reader *x) {
    struct observe_reader copy = *x;
    copy.b = u8_list_clone(copy.b);
    return copy;
}
bool observe_reader_equal(const struct observe_reader *a, const struct observe_reader *b) {
    return u8_list_equal(a->b, b->b) && a->at == b->at && observe_observed_option_equal(a->observed, b->observed);
}
int observe_reader_compare(const struct observe_reader *a, const struct observe_reader *b) {
    int order = u8_list_compare(a->b, b->b);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    return order ? order : observe_observed_option_compare(a->observed, b->observed);
}
