// Copies, equality and order of the types of stdlib.h.
#include "stdlib.h"

struct unicode_form_option unicode_form_option_clone(struct unicode_form_option x) {
    return x;
}
bool unicode_form_option_equal(struct unicode_form_option a, struct unicode_form_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int unicode_form_option_compare(struct unicode_form_option a, struct unicode_form_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
