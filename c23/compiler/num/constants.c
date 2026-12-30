// Constants of files that have no other C of their own.
#include "num.h"

// num/src/date.rs
static const struct slice MONTHS_1[] = {
    TEXT("January"), TEXT("February"), TEXT("March"), TEXT("April"), TEXT("May"), TEXT("June"), TEXT("July"),
    TEXT("August"), TEXT("September"), TEXT("October"), TEXT("November"), TEXT("December"),
};
const struct slice_list MONTHS = {(void *)MONTHS_1, 12, 0};

// num/src/date.rs
static const struct slice WEEKDAYS_1[] = {
    TEXT("Sunday"), TEXT("Monday"), TEXT("Tuesday"), TEXT("Wednesday"), TEXT("Thursday"), TEXT("Friday"),
    TEXT("Saturday"),
};
const struct slice_list WEEKDAYS = {(void *)WEEKDAYS_1, 7, 0};
