// Copies, equality and order of the types of common.h.
#include "common.h"

struct u32_list u32_list_clone(struct u32_list x) {
    struct u32_list copy = COPY(x);
    return copy;
}
bool u32_list_equal(struct u32_list a, struct u32_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u32_list_compare(struct u32_list a, struct u32_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option u32_option_clone(struct u32_option x) {
    return x;
}
bool u32_option_equal(struct u32_option a, struct u32_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int u32_option_compare(struct u32_option a, struct u32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u8_list u8_list_clone(struct u8_list x) {
    struct u8_list copy = COPY(x);
    return copy;
}
bool u8_list_equal(struct u8_list a, struct u8_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u8_list_compare(struct u8_list a, struct u8_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_set u32_set_clone(struct u32_set x) {
    struct u32_set copy = COPY(x);
    return copy;
}
bool u32_set_equal(struct u32_set a, struct u32_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u32_set_compare(struct u32_set a, struct u32_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option slice_option_clone(struct slice_option x) {
    return x;
}
bool slice_option_equal(struct slice_option a, struct slice_option b) {
    return a.some == b.some && (!a.some || slice_equal(a.value, b.value));
}
int slice_option_compare(struct slice_option a, struct slice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_compare(a.value, b.value);
}
struct slice_option_x5 slice_option_x5_clone(const struct slice_option_x5 *x) {
    return *x;
}
bool slice_option_x5_equal(const struct slice_option_x5 *a, const struct slice_option_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x5_compare(const struct slice_option_x5 *a, const struct slice_option_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_set size_set_clone(struct size_set x) {
    struct size_set copy = COPY(x);
    return copy;
}
bool size_set_equal(struct size_set a, struct size_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int size_set_compare(struct size_set a, struct size_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option size_option_clone(struct size_option x) {
    return x;
}
bool size_option_equal(struct size_option a, struct size_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int size_option_compare(struct size_option a, struct size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct slice_list_option slice_list_option_clone(struct slice_list_option x) {
    struct slice_list_option copy = x;
    if (copy.some) copy.value = slice_list_clone(copy.value);
    return copy;
}
bool slice_list_option_equal(struct slice_list_option a, struct slice_list_option b) {
    return a.some == b.some && (!a.some || slice_list_equal(a.value, b.value));
}
int slice_list_option_compare(struct slice_list_option a, struct slice_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_compare(a.value, b.value);
}
struct slice_u32_pair_list slice_u32_pair_list_clone(struct slice_u32_pair_list x) {
    struct slice_u32_pair_list copy = COPY(x);
    return copy;
}
bool slice_u32_pair_list_equal(struct slice_u32_pair_list a, struct slice_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u32_pair_list_compare(struct slice_u32_pair_list a, struct slice_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_pair slice_u32_pair_clone(struct slice_u32_pair x) {
    return x;
}
bool slice_u32_pair_equal(struct slice_u32_pair a, struct slice_u32_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_u32_pair_compare(struct slice_u32_pair a, struct slice_u32_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_slice_list_pair_list u32_slice_list_pair_list_clone(struct u32_slice_list_pair_list x) {
    struct u32_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_slice_list_pair_clone(item);
    return copy;
}
bool u32_slice_list_pair_list_equal(struct u32_slice_list_pair_list a, struct u32_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_slice_list_pair_list_compare(struct u32_slice_list_pair_list a, struct u32_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_list_pair u32_slice_list_pair_clone(const struct u32_slice_list_pair *x) {
    struct u32_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool u32_slice_list_pair_equal(const struct u32_slice_list_pair *a, const struct u32_slice_list_pair *b) {
    return a->first == b->first && slice_list_equal(a->second, b->second);
}
int u32_slice_list_pair_compare(const struct u32_slice_list_pair *a, const struct u32_slice_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct size_list size_list_clone(struct size_list x) {
    struct size_list copy = COPY(x);
    return copy;
}
bool size_list_equal(struct size_list a, struct size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int size_list_compare(struct size_list a, struct size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_list slice_slice_pair_list_clone(struct slice_slice_pair_list x) {
    struct slice_slice_pair_list copy = COPY(x);
    return copy;
}
bool slice_slice_pair_list_equal(struct slice_slice_pair_list a, struct slice_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_slice_pair_list_compare(struct slice_slice_pair_list a, struct slice_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair slice_slice_pair_clone(struct slice_slice_pair x) {
    return x;
}
bool slice_slice_pair_equal(struct slice_slice_pair a, struct slice_slice_pair b) {
    return slice_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int slice_slice_pair_compare(struct slice_slice_pair a, struct slice_slice_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct u32_u32_pair_list u32_u32_pair_list_clone(struct u32_u32_pair_list x) {
    struct u32_u32_pair_list copy = COPY(x);
    return copy;
}
bool u32_u32_pair_list_equal(struct u32_u32_pair_list a, struct u32_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_pair_list_compare(struct u32_u32_pair_list a, struct u32_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair u32_u32_pair_clone(struct u32_u32_pair x) {
    return x;
}
bool u32_u32_pair_equal(struct u32_u32_pair a, struct u32_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_u32_pair_compare(struct u32_u32_pair a, struct u32_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bool_list bool_list_clone(struct bool_list x) {
    struct bool_list copy = COPY(x);
    return copy;
}
bool bool_list_equal(struct bool_list a, struct bool_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int bool_list_compare(struct bool_list a, struct bool_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_option slice_option_option_clone(struct slice_option_option x) {
    return x;
}
bool slice_option_option_equal(struct slice_option_option a, struct slice_option_option b) {
    return a.some == b.some && (!a.some || slice_option_equal(a.value, b.value));
}
int slice_option_option_compare(struct slice_option_option a, struct slice_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_option_compare(a.value, b.value);
}
struct f64_option f64_option_clone(struct f64_option x) {
    return x;
}
bool f64_option_equal(struct f64_option a, struct f64_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int f64_option_compare(struct f64_option a, struct f64_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bool_option_list bool_option_list_clone(struct bool_option_list x) {
    struct bool_option_list copy = COPY(x);
    return copy;
}
bool bool_option_list_equal(struct bool_option_list a, struct bool_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bool_option_list_compare(struct bool_option_list a, struct bool_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_option bool_option_clone(struct bool_option x) {
    return x;
}
bool bool_option_equal(struct bool_option a, struct bool_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int bool_option_compare(struct bool_option a, struct bool_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u16_option u16_option_clone(struct u16_option x) {
    return x;
}
bool u16_option_equal(struct u16_option a, struct u16_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int u16_option_compare(struct u16_option a, struct u16_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct size_size_size_triple size_size_size_triple_clone(struct size_size_size_triple x) {
    return x;
}
bool size_size_size_triple_equal(struct size_size_size_triple a, struct size_size_size_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_size_size_triple_compare(struct size_size_size_triple a, struct size_size_size_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_list_size_set_pair slice_list_size_set_pair_clone(const struct slice_list_size_set_pair *x) {
    struct slice_list_size_set_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool slice_list_size_set_pair_equal(const struct slice_list_size_set_pair *a, const struct slice_list_size_set_pair *b) {
    return slice_list_equal(a->first, b->first) && size_set_equal(a->second, b->second);
}
int slice_list_size_set_pair_compare(const struct slice_list_size_set_pair *a, const struct slice_list_size_set_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct size_set_option size_set_option_clone(struct size_set_option x) {
    struct size_set_option copy = x;
    if (copy.some) copy.value = size_set_clone(copy.value);
    return copy;
}
bool size_set_option_equal(struct size_set_option a, struct size_set_option b) {
    return a.some == b.some && (!a.some || size_set_equal(a.value, b.value));
}
int size_set_option_compare(struct size_set_option a, struct size_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_set_compare(a.value, b.value);
}
struct u32_x2 u32_x2_clone(const struct u32_x2 *x) {
    return *x;
}
bool u32_x2_equal(const struct u32_x2 *a, const struct u32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x2_compare(const struct u32_x2 *a, const struct u32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_x4 u16_x4_clone(const struct u16_x4 *x) {
    return *x;
}
bool u16_x4_equal(const struct u16_x4 *a, const struct u16_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x4_compare(const struct u16_x4 *a, const struct u16_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i16_x4 i16_x4_clone(const struct i16_x4 *x) {
    return *x;
}
bool i16_x4_equal(const struct i16_x4 *a, const struct i16_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i16_x4_compare(const struct i16_x4 *a, const struct i16_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x8 u8_x8_clone(const struct u8_x8 *x) {
    return *x;
}
bool u8_x8_equal(const struct u8_x8 *a, const struct u8_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x8_compare(const struct u8_x8 *a, const struct u8_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x11 u8_x11_clone(const struct u8_x11 *x) {
    return *x;
}
bool u8_x11_equal(const struct u8_x11 *a, const struct u8_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x11_compare(const struct u8_x11 *a, const struct u8_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_x2 u16_x2_clone(const struct u16_x2 *x) {
    return *x;
}
bool u16_x2_equal(const struct u16_x2 *a, const struct u16_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x2_compare(const struct u16_x2 *a, const struct u16_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x4 u8_x4_clone(const struct u8_x4 *x) {
    return *x;
}
bool u8_x4_equal(const struct u8_x4 *a, const struct u8_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x4_compare(const struct u8_x4 *a, const struct u8_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x4 u32_x4_clone(const struct u32_x4 *x) {
    return *x;
}
bool u32_x4_equal(const struct u32_x4 *a, const struct u32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x4_compare(const struct u32_x4 *a, const struct u32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_pair_x4 u32_u32_pair_x4_clone(const struct u32_u32_pair_x4 *x) {
    return *x;
}
bool u32_u32_pair_x4_equal(const struct u32_u32_pair_x4 *a, const struct u32_u32_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_u32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_u32_pair_x4_compare(const struct u32_u32_pair_x4 *a, const struct u32_u32_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_u32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_list_option u8_list_option_clone(struct u8_list_option x) {
    struct u8_list_option copy = x;
    if (copy.some) copy.value = u8_list_clone(copy.value);
    return copy;
}
bool u8_list_option_equal(struct u8_list_option a, struct u8_list_option b) {
    return a.some == b.some && (!a.some || u8_list_equal(a.value, b.value));
}
int u8_list_option_compare(struct u8_list_option a, struct u8_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_list_compare(a.value, b.value);
}
struct u128_list u128_list_clone(struct u128_list x) {
    struct u128_list copy = COPY(x);
    return copy;
}
bool u128_list_equal(struct u128_list a, struct u128_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u128_list_compare(struct u128_list a, struct u128_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_list_list u32_option_list_list_clone(struct u32_option_list_list x) {
    struct u32_option_list_list copy = COPY(x);
    EACH (item, copy) *item = u32_option_list_clone((*item));
    return copy;
}
bool u32_option_list_list_equal(struct u32_option_list_list a, struct u32_option_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_option_list_list_compare(struct u32_option_list_list a, struct u32_option_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_list u32_option_list_clone(struct u32_option_list x) {
    struct u32_option_list copy = COPY(x);
    return copy;
}
bool u32_option_list_equal(struct u32_option_list a, struct u32_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_option_list_compare(struct u32_option_list a, struct u32_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pending_step pending_step_clone(struct pending_step x) {
    return x;
}
bool pending_step_equal(struct pending_step a, struct pending_step b) {
    return a.call == b.call;
}
int pending_step_compare(struct pending_step a, struct pending_step b) {
    return 0;
}
struct f32_option f32_option_clone(struct f32_option x) {
    return x;
}
bool f32_option_equal(struct f32_option a, struct f32_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int f32_option_compare(struct f32_option a, struct f32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct f32_x3 f32_x3_clone(const struct f32_x3 *x) {
    return *x;
}
bool f32_x3_equal(const struct f32_x3 *a, const struct f32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x3_compare(const struct f32_x3 *a, const struct f32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x2 f32_x2_clone(const struct f32_x2 *x) {
    return *x;
}
bool f32_x2_equal(const struct f32_x2 *a, const struct f32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x2_compare(const struct f32_x2 *a, const struct f32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x3_option f32_x3_option_clone(struct f32_x3_option x) {
    return x;
}
bool f32_x3_option_equal(struct f32_x3_option a, struct f32_x3_option b) {
    return a.some == b.some && (!a.some || f32_x3_equal(&a.value, &b.value));
}
int f32_x3_option_compare(struct f32_x3_option a, struct f32_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x3_compare(&a.value, &b.value);
}
struct f32_f32_pair f32_f32_pair_clone(struct f32_f32_pair x) {
    return x;
}
bool f32_f32_pair_equal(struct f32_f32_pair a, struct f32_f32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f32_f32_pair_compare(struct f32_f32_pair a, struct f32_f32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f32_f32_pair_option f32_f32_pair_option_clone(struct f32_f32_pair_option x) {
    return x;
}
bool f32_f32_pair_option_equal(struct f32_f32_pair_option a, struct f32_f32_pair_option b) {
    return a.some == b.some && (!a.some || f32_f32_pair_equal(a.value, b.value));
}
int f32_f32_pair_option_compare(struct f32_f32_pair_option a, struct f32_f32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_pair_compare(a.value, b.value);
}
struct i32_x2 i32_x2_clone(const struct i32_x2 *x) {
    return *x;
}
bool i32_x2_equal(const struct i32_x2 *a, const struct i32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i32_x2_compare(const struct i32_x2 *a, const struct i32_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_option i32_option_clone(struct i32_option x) {
    return x;
}
bool i32_option_equal(struct i32_option a, struct i32_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int i32_option_compare(struct i32_option a, struct i32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u32_x11 u32_x11_clone(const struct u32_x11 *x) {
    return *x;
}
bool u32_x11_equal(const struct u32_x11 *a, const struct u32_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x11_compare(const struct u32_x11 *a, const struct u32_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x11_option u32_x11_option_clone(struct u32_x11_option x) {
    return x;
}
bool u32_x11_option_equal(struct u32_x11_option a, struct u32_x11_option b) {
    return a.some == b.some && (!a.some || u32_x11_equal(&a.value, &b.value));
}
int u32_x11_option_compare(struct u32_x11_option a, struct u32_x11_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x11_compare(&a.value, &b.value);
}
struct u64_option u64_option_clone(struct u64_option x) {
    return x;
}
bool u64_option_equal(struct u64_option a, struct u64_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int u64_option_compare(struct u64_option a, struct u64_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct i32_x4 i32_x4_clone(const struct i32_x4 *x) {
    return *x;
}
bool i32_x4_equal(const struct i32_x4 *a, const struct i32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i32_x4_compare(const struct i32_x4 *a, const struct i32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x4_x4 i32_x4_x4_clone(const struct i32_x4_x4 *x) {
    return *x;
}
bool i32_x4_x4_equal(const struct i32_x4_x4 *a, const struct i32_x4_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i32_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int i32_x4_x4_compare(const struct i32_x4_x4 *a, const struct i32_x4_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i32_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x4_option i32_x4_option_clone(struct i32_x4_option x) {
    return x;
}
bool i32_x4_option_equal(struct i32_x4_option a, struct i32_x4_option b) {
    return a.some == b.some && (!a.some || i32_x4_equal(&a.value, &b.value));
}
int i32_x4_option_compare(struct i32_x4_option a, struct i32_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x4_compare(&a.value, &b.value);
}
struct i32_x4_x4_option i32_x4_x4_option_clone(struct i32_x4_x4_option x) {
    return x;
}
bool i32_x4_x4_option_equal(struct i32_x4_x4_option a, struct i32_x4_x4_option b) {
    return a.some == b.some && (!a.some || i32_x4_x4_equal(&a.value, &b.value));
}
int i32_x4_x4_option_compare(struct i32_x4_x4_option a, struct i32_x4_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x4_x4_compare(&a.value, &b.value);
}
struct i32_option_x4 i32_option_x4_clone(const struct i32_option_x4 *x) {
    return *x;
}
bool i32_option_x4_equal(const struct i32_option_x4 *a, const struct i32_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i32_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i32_option_x4_compare(const struct i32_option_x4 *a, const struct i32_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i32_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x4_i32_option_x4_pair i32_x4_i32_option_x4_pair_clone(const struct i32_x4_i32_option_x4_pair *x) {
    return *x;
}
bool i32_x4_i32_option_x4_pair_equal(const struct i32_x4_i32_option_x4_pair *a, const struct i32_x4_i32_option_x4_pair *b) {
    return i32_x4_equal(&a->first, &b->first) && i32_option_x4_equal(&a->second, &b->second);
}
int i32_x4_i32_option_x4_pair_compare(const struct i32_x4_i32_option_x4_pair *a, const struct i32_x4_i32_option_x4_pair *b) {
    int order = i32_x4_compare(&a->first, &b->first);
    return order ? order : i32_option_x4_compare(&a->second, &b->second);
}
struct f32_x4 f32_x4_clone(const struct f32_x4 *x) {
    return *x;
}
bool f32_x4_equal(const struct f32_x4 *a, const struct f32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x4_compare(const struct f32_x4 *a, const struct f32_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x4_x5 f32_x4_x5_clone(const struct f32_x4_x5 *x) {
    return *x;
}
bool f32_x4_x5_equal(const struct f32_x4_x5 *a, const struct f32_x4_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f32_x4_x5_compare(const struct f32_x4_x5 *a, const struct f32_x4_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x4_option f32_x4_option_clone(struct f32_x4_option x) {
    return x;
}
bool f32_x4_option_equal(struct f32_x4_option a, struct f32_x4_option b) {
    return a.some == b.some && (!a.some || f32_x4_equal(&a.value, &b.value));
}
int f32_x4_option_compare(struct f32_x4_option a, struct f32_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x4_compare(&a.value, &b.value);
}
struct i32_x2_option i32_x2_option_clone(struct i32_x2_option x) {
    return x;
}
bool i32_x2_option_equal(struct i32_x2_option a, struct i32_x2_option b) {
    return a.some == b.some && (!a.some || i32_x2_equal(&a.value, &b.value));
}
int i32_x2_option_compare(struct i32_x2_option a, struct i32_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x2_compare(&a.value, &b.value);
}
struct i32_x4_x5 i32_x4_x5_clone(const struct i32_x4_x5 *x) {
    return *x;
}
bool i32_x4_x5_equal(const struct i32_x4_x5 *a, const struct i32_x4_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i32_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int i32_x4_x5_compare(const struct i32_x4_x5 *a, const struct i32_x4_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i32_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x4_x5_option i32_x4_x5_option_clone(struct i32_x4_x5_option x) {
    return x;
}
bool i32_x4_x5_option_equal(struct i32_x4_x5_option a, struct i32_x4_x5_option b) {
    return a.some == b.some && (!a.some || i32_x4_x5_equal(&a.value, &b.value));
}
int i32_x4_x5_option_compare(struct i32_x4_x5_option a, struct i32_x4_x5_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x4_x5_compare(&a.value, &b.value);
}
struct i32_i32_option_pair i32_i32_option_pair_clone(struct i32_i32_option_pair x) {
    return x;
}
bool i32_i32_option_pair_equal(struct i32_i32_option_pair a, struct i32_i32_option_pair b) {
    return a.first == b.first && i32_option_equal(a.second, b.second);
}
int i32_i32_option_pair_compare(struct i32_i32_option_pair a, struct i32_i32_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : i32_option_compare(a.second, b.second);
}
struct i32_i32_option_pair_option i32_i32_option_pair_option_clone(struct i32_i32_option_pair_option x) {
    return x;
}
bool i32_i32_option_pair_option_equal(struct i32_i32_option_pair_option a, struct i32_i32_option_pair_option b) {
    return a.some == b.some && (!a.some || i32_i32_option_pair_equal(a.value, b.value));
}
int i32_i32_option_pair_option_compare(struct i32_i32_option_pair_option a, struct i32_i32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_i32_option_pair_compare(a.value, b.value);
}
struct u32_bool_map u32_bool_map_clone(struct u32_bool_map x) {
    struct u32_bool_map copy = COPY(x);
    return copy;
}
bool u32_bool_map_equal(struct u32_bool_map a, struct u32_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_bool_map_compare(struct u32_bool_map a, struct u32_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x3_list u32_x3_list_clone(struct u32_x3_list x) {
    struct u32_x3_list copy = COPY(x);
    return copy;
}
bool u32_x3_list_equal(struct u32_x3_list a, struct u32_x3_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_x3_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_x3_list_compare(struct u32_x3_list a, struct u32_x3_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_x3_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x3 u32_x3_clone(const struct u32_x3 *x) {
    return *x;
}
bool u32_x3_equal(const struct u32_x3 *a, const struct u32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x3_compare(const struct u32_x3 *a, const struct u32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x2_list u32_x2_list_clone(struct u32_x2_list x) {
    struct u32_x2_list copy = COPY(x);
    return copy;
}
bool u32_x2_list_equal(struct u32_x2_list a, struct u32_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_x2_list_compare(struct u32_x2_list a, struct u32_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x2_list_x2 u32_x2_list_x2_clone(const struct u32_x2_list_x2 *x) {
    struct u32_x2_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u32_x2_list_clone(copy.at[i]);
    return copy;
}
bool u32_x2_list_x2_equal(const struct u32_x2_list_x2 *a, const struct u32_x2_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_x2_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_x2_list_x2_compare(const struct u32_x2_list_x2 *a, const struct u32_x2_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_x2_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x5 u8_x5_clone(const struct u8_x5 *x) {
    return *x;
}
bool u8_x5_equal(const struct u8_x5 *a, const struct u8_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x5_compare(const struct u8_x5 *a, const struct u8_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x2_option u32_x2_option_clone(struct u32_x2_option x) {
    return x;
}
bool u32_x2_option_equal(struct u32_x2_option a, struct u32_x2_option b) {
    return a.some == b.some && (!a.some || u32_x2_equal(&a.value, &b.value));
}
int u32_x2_option_compare(struct u32_x2_option a, struct u32_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x2_compare(&a.value, &b.value);
}
struct u32_x2_option_x4 u32_x2_option_x4_clone(const struct u32_x2_option_x4 *x) {
    return *x;
}
bool u32_x2_option_x4_equal(const struct u32_x2_option_x4 *a, const struct u32_x2_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_x2_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_x2_option_x4_compare(const struct u32_x2_option_x4 *a, const struct u32_x2_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_x2_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x3_list_option u32_x3_list_option_clone(struct u32_x3_list_option x) {
    struct u32_x3_list_option copy = x;
    if (copy.some) copy.value = u32_x3_list_clone(copy.value);
    return copy;
}
bool u32_x3_list_option_equal(struct u32_x3_list_option a, struct u32_x3_list_option b) {
    return a.some == b.some && (!a.some || u32_x3_list_equal(a.value, b.value));
}
int u32_x3_list_option_compare(struct u32_x3_list_option a, struct u32_x3_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x3_list_compare(a.value, b.value);
}
struct f32_x2_x4 f32_x2_x4_clone(const struct f32_x2_x4 *x) {
    return *x;
}
bool f32_x2_x4_equal(const struct f32_x2_x4 *a, const struct f32_x2_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f32_x2_x4_compare(const struct f32_x2_x4 *a, const struct f32_x2_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_map slice_size_map_clone(struct slice_size_map x) {
    struct slice_size_map copy = COPY(x);
    return copy;
}
bool slice_size_map_equal(struct slice_size_map a, struct slice_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_size_map_compare(struct slice_size_map a, struct slice_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_list f64_list_clone(struct f64_list x) {
    struct f64_list copy = COPY(x);
    return copy;
}
bool f64_list_equal(struct f64_list a, struct f64_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int f64_list_compare(struct f64_list a, struct f64_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_x2 f64_x2_clone(const struct f64_x2 *x) {
    return *x;
}
bool f64_x2_equal(const struct f64_x2 *a, const struct f64_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x2_compare(const struct f64_x2 *a, const struct f64_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_u64_f64_x2_triple u64_u64_f64_x2_triple_clone(const struct u64_u64_f64_x2_triple *x) {
    return *x;
}
bool u64_u64_f64_x2_triple_equal(const struct u64_u64_f64_x2_triple *a, const struct u64_u64_f64_x2_triple *b) {
    return a->first == b->first && a->second == b->second && f64_x2_equal(&a->third, &b->third);
}
int u64_u64_f64_x2_triple_compare(const struct u64_u64_f64_x2_triple *a, const struct u64_u64_f64_x2_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : f64_x2_compare(&a->third, &b->third);
}
struct u64_u64_f64_x2_triple_option u64_u64_f64_x2_triple_option_clone(struct u64_u64_f64_x2_triple_option x) {
    return x;
}
bool u64_u64_f64_x2_triple_option_equal(struct u64_u64_f64_x2_triple_option a, struct u64_u64_f64_x2_triple_option b) {
    return a.some == b.some && (!a.some || u64_u64_f64_x2_triple_equal(&a.value, &b.value));
}
int u64_u64_f64_x2_triple_option_compare(struct u64_u64_f64_x2_triple_option a, struct u64_u64_f64_x2_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_u64_f64_x2_triple_compare(&a.value, &b.value);
}
struct size_range size_range_clone(struct size_range x) {
    return x;
}
bool size_range_equal(struct size_range a, struct size_range b) {
    return a.start == b.start && a.end == b.end;
}
int size_range_compare(struct size_range a, struct size_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct slice_bool_pair_list slice_bool_pair_list_clone(struct slice_bool_pair_list x) {
    struct slice_bool_pair_list copy = COPY(x);
    return copy;
}
bool slice_bool_pair_list_equal(struct slice_bool_pair_list a, struct slice_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_bool_pair_list_compare(struct slice_bool_pair_list a, struct slice_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bool_pair_list_option slice_bool_pair_list_option_clone(struct slice_bool_pair_list_option x) {
    struct slice_bool_pair_list_option copy = x;
    if (copy.some) copy.value = slice_bool_pair_list_clone(copy.value);
    return copy;
}
bool slice_bool_pair_list_option_equal(struct slice_bool_pair_list_option a, struct slice_bool_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_bool_pair_list_equal(a.value, b.value));
}
int slice_bool_pair_list_option_compare(struct slice_bool_pair_list_option a, struct slice_bool_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_bool_pair_list_compare(a.value, b.value);
}
struct slice_bool_pair slice_bool_pair_clone(struct slice_bool_pair x) {
    return x;
}
bool slice_bool_pair_equal(struct slice_bool_pair a, struct slice_bool_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_bool_pair_compare(struct slice_bool_pair a, struct slice_bool_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_x4 f64_x4_clone(const struct f64_x4 *x) {
    return *x;
}
bool f64_x4_equal(const struct f64_x4 *a, const struct f64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x4_compare(const struct f64_x4 *a, const struct f64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_u32_triple u32_u32_u32_triple_clone(struct u32_u32_u32_triple x) {
    return x;
}
bool u32_u32_u32_triple_equal(struct u32_u32_u32_triple a, struct u32_u32_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_u32_u32_triple_compare(struct u32_u32_u32_triple a, struct u32_u32_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_f64_bool_triple_list slice_f64_bool_triple_list_clone(struct slice_f64_bool_triple_list x) {
    struct slice_f64_bool_triple_list copy = COPY(x);
    return copy;
}
bool slice_f64_bool_triple_list_equal(struct slice_f64_bool_triple_list a, struct slice_f64_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_f64_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_f64_bool_triple_list_compare(struct slice_f64_bool_triple_list a, struct slice_f64_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_f64_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_f64_bool_triple_list_option slice_f64_bool_triple_list_option_clone(struct slice_f64_bool_triple_list_option x) {
    struct slice_f64_bool_triple_list_option copy = x;
    if (copy.some) copy.value = slice_f64_bool_triple_list_clone(copy.value);
    return copy;
}
bool slice_f64_bool_triple_list_option_equal(struct slice_f64_bool_triple_list_option a, struct slice_f64_bool_triple_list_option b) {
    return a.some == b.some && (!a.some || slice_f64_bool_triple_list_equal(a.value, b.value));
}
int slice_f64_bool_triple_list_option_compare(struct slice_f64_bool_triple_list_option a, struct slice_f64_bool_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f64_bool_triple_list_compare(a.value, b.value);
}
struct slice_f64_bool_triple slice_f64_bool_triple_clone(struct slice_f64_bool_triple x) {
    return x;
}
bool slice_f64_bool_triple_equal(struct slice_f64_bool_triple a, struct slice_f64_bool_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slice_f64_bool_triple_compare(struct slice_f64_bool_triple a, struct slice_f64_bool_triple b) {
    int order = slice_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_option_option u32_option_option_clone(struct u32_option_option x) {
    return x;
}
bool u32_option_option_equal(struct u32_option_option a, struct u32_option_option b) {
    return a.some == b.some && (!a.some || u32_option_equal(a.value, b.value));
}
int u32_option_option_compare(struct u32_option_option a, struct u32_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_option_compare(a.value, b.value);
}
struct slice_set_option slice_set_option_clone(struct slice_set_option x) {
    struct slice_set_option copy = x;
    if (copy.some) copy.value = slice_set_clone(copy.value);
    return copy;
}
bool slice_set_option_equal(struct slice_set_option a, struct slice_set_option b) {
    return a.some == b.some && (!a.some || slice_set_equal(a.value, b.value));
}
int slice_set_option_compare(struct slice_set_option a, struct slice_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_set_compare(a.value, b.value);
}
struct u8_option u8_option_clone(struct u8_option x) {
    return x;
}
bool u8_option_equal(struct u8_option a, struct u8_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int u8_option_compare(struct u8_option a, struct u8_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u16_u16_pair u16_u16_pair_clone(struct u16_u16_pair x) {
    return x;
}
bool u16_u16_pair_equal(struct u16_u16_pair a, struct u16_u16_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_u16_pair_compare(struct u16_u16_pair a, struct u16_u16_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u16_u16_pair_option u16_u16_pair_option_clone(struct u16_u16_pair_option x) {
    return x;
}
bool u16_u16_pair_option_equal(struct u16_u16_pair_option a, struct u16_u16_pair_option b) {
    return a.some == b.some && (!a.some || u16_u16_pair_equal(a.value, b.value));
}
int u16_u16_pair_option_compare(struct u16_u16_pair_option a, struct u16_u16_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_u16_pair_compare(a.value, b.value);
}
struct u16_f32_pair u16_f32_pair_clone(struct u16_f32_pair x) {
    return x;
}
bool u16_f32_pair_equal(struct u16_f32_pair a, struct u16_f32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_f32_pair_compare(struct u16_f32_pair a, struct u16_f32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_list u64_list_clone(struct u64_list x) {
    struct u64_list copy = COPY(x);
    return copy;
}
bool u64_list_equal(struct u64_list a, struct u64_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u64_list_compare(struct u64_list a, struct u64_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x5 u32_x5_clone(const struct u32_x5 *x) {
    return *x;
}
bool u32_x5_equal(const struct u32_x5 *a, const struct u32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x5_compare(const struct u32_x5 *a, const struct u32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_u16_pair_list u16_u16_pair_list_clone(struct u16_u16_pair_list x) {
    struct u16_u16_pair_list copy = COPY(x);
    return copy;
}
bool u16_u16_pair_list_equal(struct u16_u16_pair_list a, struct u16_u16_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u16_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_u16_pair_list_compare(struct u16_u16_pair_list a, struct u16_u16_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u16_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u16_pair_list_x1 u16_u16_pair_list_x1_clone(const struct u16_u16_pair_list_x1 *x) {
    struct u16_u16_pair_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u16_u16_pair_list_clone(copy.at[i]);
    return copy;
}
bool u16_u16_pair_list_x1_equal(const struct u16_u16_pair_list_x1 *a, const struct u16_u16_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u16_u16_pair_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u16_u16_pair_list_x1_compare(const struct u16_u16_pair_list_x1 *a, const struct u16_u16_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u16_u16_pair_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u8_pair u32_u8_pair_clone(struct u32_u8_pair x) {
    return x;
}
bool u32_u8_pair_equal(struct u32_u8_pair a, struct u32_u8_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_u8_pair_compare(struct u32_u8_pair a, struct u32_u8_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u8_pair_option u32_u8_pair_option_clone(struct u32_u8_pair_option x) {
    return x;
}
bool u32_u8_pair_option_equal(struct u32_u8_pair_option a, struct u32_u8_pair_option b) {
    return a.some == b.some && (!a.some || u32_u8_pair_equal(a.value, b.value));
}
int u32_u8_pair_option_compare(struct u32_u8_pair_option a, struct u32_u8_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u8_pair_compare(a.value, b.value);
}
struct u64_x8_list u64_x8_list_clone(struct u64_x8_list x) {
    struct u64_x8_list copy = COPY(x);
    return copy;
}
bool u64_x8_list_equal(struct u64_x8_list a, struct u64_x8_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_x8_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_x8_list_compare(struct u64_x8_list a, struct u64_x8_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_x8_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x8 u64_x8_clone(const struct u64_x8 *x) {
    return *x;
}
bool u64_x8_equal(const struct u64_x8 *a, const struct u64_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x8_compare(const struct u64_x8 *a, const struct u64_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct pending_step_list pending_step_list_clone(struct pending_step_list x) {
    struct pending_step_list copy = COPY(x);
    return copy;
}
bool pending_step_list_equal(struct pending_step_list a, struct pending_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(pending_step_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int pending_step_list_compare(struct pending_step_list a, struct pending_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = pending_step_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x16 u64_x16_clone(const struct u64_x16 *x) {
    return *x;
}
bool u64_x16_equal(const struct u64_x16 *a, const struct u64_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x16_compare(const struct u64_x16 *a, const struct u64_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x2_list f32_x2_list_clone(struct f32_x2_list x) {
    struct f32_x2_list copy = COPY(x);
    return copy;
}
bool f32_x2_list_equal(struct f32_x2_list a, struct f32_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int f32_x2_list_compare(struct f32_x2_list a, struct f32_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x64 u64_x64_clone(const struct u64_x64 *x) {
    return *x;
}
bool u64_x64_equal(const struct u64_x64 *a, const struct u64_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x64_compare(const struct u64_x64 *a, const struct u64_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_size_pair_option_x64_box_list u32_size_pair_option_x64_box_list_clone(struct u32_size_pair_option_x64_box_list x) {
    struct u32_size_pair_option_x64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool u32_size_pair_option_x64_box_list_equal(struct u32_size_pair_option_x64_box_list a, struct u32_size_pair_option_x64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_size_pair_option_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_size_pair_option_x64_box_list_compare(struct u32_size_pair_option_x64_box_list a, struct u32_size_pair_option_x64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_size_pair_option_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_pair u32_size_pair_clone(struct u32_size_pair x) {
    return x;
}
bool u32_size_pair_equal(struct u32_size_pair a, struct u32_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_size_pair_compare(struct u32_size_pair a, struct u32_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_size_pair_option u32_size_pair_option_clone(struct u32_size_pair_option x) {
    return x;
}
bool u32_size_pair_option_equal(struct u32_size_pair_option a, struct u32_size_pair_option b) {
    return a.some == b.some && (!a.some || u32_size_pair_equal(a.value, b.value));
}
int u32_size_pair_option_compare(struct u32_size_pair_option a, struct u32_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_size_pair_compare(a.value, b.value);
}
struct u32_size_pair_option_x64 u32_size_pair_option_x64_clone(const struct u32_size_pair_option_x64 *x) {
    return *x;
}
bool u32_size_pair_option_x64_equal(const struct u32_size_pair_option_x64 *a, const struct u32_size_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_size_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_size_pair_option_x64_compare(const struct u32_size_pair_option_x64 *a, const struct u32_size_pair_option_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_size_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x4_option u32_x4_option_clone(struct u32_x4_option x) {
    return x;
}
bool u32_x4_option_equal(struct u32_x4_option a, struct u32_x4_option b) {
    return a.some == b.some && (!a.some || u32_x4_equal(&a.value, &b.value));
}
int u32_x4_option_compare(struct u32_x4_option a, struct u32_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x4_compare(&a.value, &b.value);
}
struct f64_x3 f64_x3_clone(const struct f64_x3 *x) {
    return *x;
}
bool f64_x3_equal(const struct f64_x3 *a, const struct f64_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x3_compare(const struct f64_x3 *a, const struct f64_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_x4 bool_x4_clone(const struct bool_x4 *x) {
    return *x;
}
bool bool_x4_equal(const struct bool_x4 *a, const struct bool_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bool_x4_compare(const struct bool_x4 *a, const struct bool_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_u32_map slice_u32_map_clone(struct slice_u32_map x) {
    struct slice_u32_map copy = COPY(x);
    return copy;
}
bool slice_u32_map_equal(struct slice_u32_map a, struct slice_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_u32_map_compare(struct slice_u32_map a, struct slice_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x256_box_list u64_x256_box_list_clone(struct u64_x256_box_list x) {
    struct u64_x256_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool u64_x256_box_list_equal(struct u64_x256_box_list a, struct u64_x256_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u64_x256_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u64_x256_box_list_compare(struct u64_x256_box_list a, struct u64_x256_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u64_x256_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x256 u64_x256_clone(const struct u64_x256 *x) {
    return *x;
}
bool u64_x256_equal(const struct u64_x256 *a, const struct u64_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x256_compare(const struct u64_x256 *a, const struct u64_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_bool_u32_u32_tuple u16_bool_u32_u32_tuple_clone(struct u16_bool_u32_u32_tuple x) {
    return x;
}
bool u16_bool_u32_u32_tuple_equal(struct u16_bool_u32_u32_tuple a, struct u16_bool_u32_u32_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int u16_bool_u32_u32_tuple_compare(struct u16_bool_u32_u32_tuple a, struct u16_bool_u32_u32_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct u32_range u32_range_clone(struct u32_range x) {
    return x;
}
bool u32_range_equal(struct u32_range a, struct u32_range b) {
    return a.start == b.start && a.end == b.end;
}
int u32_range_compare(struct u32_range a, struct u32_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct u64_u32_pair_list u64_u32_pair_list_clone(struct u64_u32_pair_list x) {
    struct u64_u32_pair_list copy = COPY(x);
    return copy;
}
bool u64_u32_pair_list_equal(struct u64_u32_pair_list a, struct u64_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u32_pair_list_compare(struct u64_u32_pair_list a, struct u64_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_pair u64_u32_pair_clone(struct u64_u32_pair x) {
    return x;
}
bool u64_u32_pair_equal(struct u64_u32_pair a, struct u64_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_u32_pair_compare(struct u64_u32_pair a, struct u64_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u16_pair u32_u16_pair_clone(struct u32_u16_pair x) {
    return x;
}
bool u32_u16_pair_equal(struct u32_u16_pair a, struct u32_u16_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_u16_pair_compare(struct u32_u16_pair a, struct u32_u16_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u16_bool_u64_option_triple_u32_map u16_bool_u64_option_triple_u32_map_clone(struct u16_bool_u64_option_triple_u32_map x) {
    struct u16_bool_u64_option_triple_u32_map copy = COPY(x);
    return copy;
}
bool u16_bool_u64_option_triple_u32_map_equal(struct u16_bool_u64_option_triple_u32_map a, struct u16_bool_u64_option_triple_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_bool_u64_option_triple_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u16_bool_u64_option_triple_u32_map_compare(struct u16_bool_u64_option_triple_u32_map a, struct u16_bool_u64_option_triple_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_bool_u64_option_triple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_bool_u64_option_triple u16_bool_u64_option_triple_clone(struct u16_bool_u64_option_triple x) {
    return x;
}
bool u16_bool_u64_option_triple_equal(struct u16_bool_u64_option_triple a, struct u16_bool_u64_option_triple b) {
    return a.first == b.first && a.second == b.second && u64_option_equal(a.third, b.third);
}
int u16_bool_u64_option_triple_compare(struct u16_bool_u64_option_triple a, struct u16_bool_u64_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : u64_option_compare(a.third, b.third);
}
struct u16_bool_pair_slice_u32_map_map u16_bool_pair_slice_u32_map_map_clone(struct u16_bool_pair_slice_u32_map_map x) {
    struct u16_bool_pair_slice_u32_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_u32_map_clone(item->value);
    }
    return copy;
}
bool u16_bool_pair_slice_u32_map_map_equal(struct u16_bool_pair_slice_u32_map_map a, struct u16_bool_pair_slice_u32_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_bool_pair_equal(a.at[i].key, b.at[i].key) && slice_u32_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u16_bool_pair_slice_u32_map_map_compare(struct u16_bool_pair_slice_u32_map_map a, struct u16_bool_pair_slice_u32_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_u32_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_bool_pair u16_bool_pair_clone(struct u16_bool_pair x) {
    return x;
}
bool u16_bool_pair_equal(struct u16_bool_pair a, struct u16_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_bool_pair_compare(struct u16_bool_pair a, struct u16_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u16_bool_u32_u32_tuple_bool_option_map u16_bool_u32_u32_tuple_bool_option_map_clone(struct u16_bool_u32_u32_tuple_bool_option_map x) {
    struct u16_bool_u32_u32_tuple_bool_option_map copy = COPY(x);
    return copy;
}
bool u16_bool_u32_u32_tuple_bool_option_map_equal(struct u16_bool_u32_u32_tuple_bool_option_map a, struct u16_bool_u32_u32_tuple_bool_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_bool_u32_u32_tuple_equal(a.at[i].key, b.at[i].key) && bool_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u16_bool_u32_u32_tuple_bool_option_map_compare(struct u16_bool_u32_u32_tuple_bool_option_map a, struct u16_bool_u32_u32_tuple_bool_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_bool_u32_u32_tuple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = bool_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_x2_x4_option f32_x2_x4_option_clone(struct f32_x2_x4_option x) {
    return x;
}
bool f32_x2_x4_option_equal(struct f32_x2_x4_option a, struct f32_x2_x4_option b) {
    return a.some == b.some && (!a.some || f32_x2_x4_equal(&a.value, &b.value));
}
int f32_x2_x4_option_compare(struct f32_x2_x4_option a, struct f32_x2_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x2_x4_compare(&a.value, &b.value);
}
struct f32_x10 f32_x10_clone(const struct f32_x10 *x) {
    return *x;
}
bool f32_x10_equal(const struct f32_x10 *a, const struct f32_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x10_compare(const struct f32_x10 *a, const struct f32_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x2_option f32_x2_option_clone(struct f32_x2_option x) {
    return x;
}
bool f32_x2_option_equal(struct f32_x2_option a, struct f32_x2_option b) {
    return a.some == b.some && (!a.some || f32_x2_equal(&a.value, &b.value));
}
int f32_x2_option_compare(struct f32_x2_option a, struct f32_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x2_compare(&a.value, &b.value);
}
struct bool_x2 bool_x2_clone(const struct bool_x2 *x) {
    return *x;
}
bool bool_x2_equal(const struct bool_x2 *a, const struct bool_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bool_x2_compare(const struct bool_x2 *a, const struct bool_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x2_u8_pair f32_x2_u8_pair_clone(const struct f32_x2_u8_pair *x) {
    return *x;
}
bool f32_x2_u8_pair_equal(const struct f32_x2_u8_pair *a, const struct f32_x2_u8_pair *b) {
    return f32_x2_equal(&a->first, &b->first) && a->second == b->second;
}
int f32_x2_u8_pair_compare(const struct f32_x2_u8_pair *a, const struct f32_x2_u8_pair *b) {
    int order = f32_x2_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f32_x2_u8_pair_option f32_x2_u8_pair_option_clone(struct f32_x2_u8_pair_option x) {
    return x;
}
bool f32_x2_u8_pair_option_equal(struct f32_x2_u8_pair_option a, struct f32_x2_u8_pair_option b) {
    return a.some == b.some && (!a.some || f32_x2_u8_pair_equal(&a.value, &b.value));
}
int f32_x2_u8_pair_option_compare(struct f32_x2_u8_pair_option a, struct f32_x2_u8_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x2_u8_pair_compare(&a.value, &b.value);
}
struct u16_list u16_list_clone(struct u16_list x) {
    struct u16_list copy = COPY(x);
    return copy;
}
bool u16_list_equal(struct u16_list a, struct u16_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u16_list_compare(struct u16_list a, struct u16_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u8_map u32_u8_map_clone(struct u32_u8_map x) {
    struct u32_u8_map copy = COPY(x);
    return copy;
}
bool u32_u8_map_equal(struct u32_u8_map a, struct u32_u8_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u8_map_compare(struct u32_u8_map a, struct u32_u8_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_x4_x2 f32_x4_x2_clone(const struct f32_x4_x2 *x) {
    return *x;
}
bool f32_x4_x2_equal(const struct f32_x4_x2 *a, const struct f32_x4_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f32_x4_x2_compare(const struct f32_x4_x2 *a, const struct f32_x4_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f64_x4_option f64_x4_option_clone(struct f64_x4_option x) {
    return x;
}
bool f64_x4_option_equal(struct f64_x4_option a, struct f64_x4_option b) {
    return a.some == b.some && (!a.some || f64_x4_equal(&a.value, &b.value));
}
int f64_x4_option_compare(struct f64_x4_option a, struct f64_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x4_compare(&a.value, &b.value);
}
struct u8_x2 u8_x2_clone(const struct u8_x2 *x) {
    return *x;
}
bool u8_x2_equal(const struct u8_x2 *a, const struct u8_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x2_compare(const struct u8_x2 *a, const struct u8_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x2_option u8_x2_option_clone(struct u8_x2_option x) {
    return x;
}
bool u8_x2_option_equal(struct u8_x2_option a, struct u8_x2_option b) {
    return a.some == b.some && (!a.some || u8_x2_equal(&a.value, &b.value));
}
int u8_x2_option_compare(struct u8_x2_option a, struct u8_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_x2_compare(&a.value, &b.value);
}
struct f32_x4_x3 f32_x4_x3_clone(const struct f32_x4_x3 *x) {
    return *x;
}
bool f32_x4_x3_equal(const struct f32_x4_x3 *a, const struct f32_x4_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_x4_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f32_x4_x3_compare(const struct f32_x4_x3 *a, const struct f32_x4_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_x4_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x4_x3_option f32_x4_x3_option_clone(struct f32_x4_x3_option x) {
    return x;
}
bool f32_x4_x3_option_equal(struct f32_x4_x3_option a, struct f32_x4_x3_option b) {
    return a.some == b.some && (!a.some || f32_x4_x3_equal(&a.value, &b.value));
}
int f32_x4_x3_option_compare(struct f32_x4_x3_option a, struct f32_x4_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x4_x3_compare(&a.value, &b.value);
}
struct f64_f64_pair f64_f64_pair_clone(struct f64_f64_pair x) {
    return x;
}
bool f64_f64_pair_equal(struct f64_f64_pair a, struct f64_f64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f64_f64_pair_compare(struct f64_f64_pair a, struct f64_f64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_f64_pair_option f64_f64_pair_option_clone(struct f64_f64_pair_option x) {
    return x;
}
bool f64_f64_pair_option_equal(struct f64_f64_pair_option a, struct f64_f64_pair_option b) {
    return a.some == b.some && (!a.some || f64_f64_pair_equal(a.value, b.value));
}
int f64_f64_pair_option_compare(struct f64_f64_pair_option a, struct f64_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_pair_compare(a.value, b.value);
}
struct u64_size_pair u64_size_pair_clone(struct u64_size_pair x) {
    return x;
}
bool u64_size_pair_equal(struct u64_size_pair a, struct u64_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_size_pair_compare(struct u64_size_pair a, struct u64_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_slice_pair_list size_slice_pair_list_clone(struct size_slice_pair_list x) {
    struct size_slice_pair_list copy = COPY(x);
    return copy;
}
bool size_slice_pair_list_equal(struct size_slice_pair_list a, struct size_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_slice_pair_list_compare(struct size_slice_pair_list a, struct size_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_pair size_slice_pair_clone(struct size_slice_pair x) {
    return x;
}
bool size_slice_pair_equal(struct size_slice_pair a, struct size_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int size_slice_pair_compare(struct size_slice_pair a, struct size_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_slice_map slice_slice_map_clone(struct slice_slice_map x) {
    struct slice_slice_map copy = COPY(x);
    return copy;
}
bool slice_slice_map_equal(struct slice_slice_map a, struct slice_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_map_compare(struct slice_slice_map a, struct slice_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_slice_option_pair u8_list_slice_option_pair_clone(const struct u8_list_slice_option_pair *x) {
    struct u8_list_slice_option_pair copy = *x;
    copy.first = u8_list_clone(copy.first);
    return copy;
}
bool u8_list_slice_option_pair_equal(const struct u8_list_slice_option_pair *a, const struct u8_list_slice_option_pair *b) {
    return u8_list_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int u8_list_slice_option_pair_compare(const struct u8_list_slice_option_pair *a, const struct u8_list_slice_option_pair *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct u8_list_slice_option_pair_option u8_list_slice_option_pair_option_clone(struct u8_list_slice_option_pair_option x) {
    struct u8_list_slice_option_pair_option copy = x;
    if (copy.some) copy.value = u8_list_slice_option_pair_clone(&copy.value);
    return copy;
}
bool u8_list_slice_option_pair_option_equal(struct u8_list_slice_option_pair_option a, struct u8_list_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || u8_list_slice_option_pair_equal(&a.value, &b.value));
}
int u8_list_slice_option_pair_option_compare(struct u8_list_slice_option_pair_option a, struct u8_list_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_list_slice_option_pair_compare(&a.value, &b.value);
}
struct unit_slice_option_result unit_slice_option_result_clone(const struct unit_slice_option_result *x) {
    return *x;
}
bool unit_slice_option_result_equal(const struct unit_slice_option_result *a, const struct unit_slice_option_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : slice_option_equal(a->error, b->error);
}
int unit_slice_option_result_compare(const struct unit_slice_option_result *a, const struct unit_slice_option_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : slice_option_compare(a->error, b->error);
}
struct size_size_pair size_size_pair_clone(struct size_size_pair x) {
    return x;
}
bool size_size_pair_equal(struct size_size_pair a, struct size_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_size_pair_compare(struct size_size_pair a, struct size_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_size_pair_option size_size_pair_option_clone(struct size_size_pair_option x) {
    return x;
}
bool size_size_pair_option_equal(struct size_size_pair_option a, struct size_size_pair_option b) {
    return a.some == b.some && (!a.some || size_size_pair_equal(a.value, b.value));
}
int size_size_pair_option_compare(struct size_size_pair_option a, struct size_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_pair_compare(a.value, b.value);
}
struct u64_u64_map u64_u64_map_clone(struct u64_u64_map x) {
    struct u64_u64_map copy = COPY(x);
    return copy;
}
bool u64_u64_map_equal(struct u64_u64_map a, struct u64_u64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u64_u64_map_compare(struct u64_u64_map a, struct u64_u64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_u32_pair_map u64_u32_u32_pair_map_clone(struct u64_u32_u32_pair_map x) {
    struct u64_u32_u32_pair_map copy = COPY(x);
    return copy;
}
bool u64_u32_u32_pair_map_equal(struct u64_u32_u32_pair_map a, struct u64_u32_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_u32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_u32_u32_pair_map_compare(struct u64_u32_u32_pair_map a, struct u64_u32_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_u32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_u64_pair_list u32_u32_pair_u64_pair_list_clone(struct u32_u32_pair_u64_pair_list x) {
    struct u32_u32_pair_u64_pair_list copy = COPY(x);
    return copy;
}
bool u32_u32_pair_u64_pair_list_equal(struct u32_u32_pair_u64_pair_list a, struct u32_u32_pair_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_pair_u64_pair_list_compare(struct u32_u32_pair_u64_pair_list a, struct u32_u32_pair_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_u64_pair u32_u32_pair_u64_pair_clone(struct u32_u32_pair_u64_pair x) {
    return x;
}
bool u32_u32_pair_u64_pair_equal(struct u32_u32_pair_u64_pair a, struct u32_u32_pair_u64_pair b) {
    return u32_u32_pair_equal(a.first, b.first) && a.second == b.second;
}
int u32_u32_pair_u64_pair_compare(struct u32_u32_pair_u64_pair a, struct u32_u32_pair_u64_pair b) {
    int order = u32_u32_pair_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct any_list any_list_clone(struct any_list x) {
    struct any_list copy = COPY(x);
    return copy;
}
bool any_list_equal(struct any_list a, struct any_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(any_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int any_list_compare(struct any_list a, struct any_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = any_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct any_list_option any_list_option_clone(struct any_list_option x) {
    struct any_list_option copy = x;
    if (copy.some) copy.value = any_list_clone(copy.value);
    return copy;
}
bool any_list_option_equal(struct any_list_option a, struct any_list_option b) {
    return a.some == b.some && (!a.some || any_list_equal(a.value, b.value));
}
int any_list_option_compare(struct any_list_option a, struct any_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return any_list_compare(a.value, b.value);
}
struct u32_u32_pair_u32_map u32_u32_pair_u32_map_clone(struct u32_u32_pair_u32_map x) {
    struct u32_u32_pair_u32_map copy = COPY(x);
    return copy;
}
bool u32_u32_pair_u32_map_equal(struct u32_u32_pair_u32_map a, struct u32_u32_pair_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u32_pair_u32_map_compare(struct u32_u32_pair_u32_map a, struct u32_u32_pair_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_map u64_u32_map_clone(struct u64_u32_map x) {
    struct u64_u32_map copy = COPY(x);
    return copy;
}
bool u64_u32_map_equal(struct u64_u32_map a, struct u64_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u64_u32_map_compare(struct u64_u32_map a, struct u64_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x256_box_list u32_x256_box_list_clone(struct u32_x256_box_list x) {
    struct u32_x256_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool u32_x256_box_list_equal(struct u32_x256_box_list a, struct u32_x256_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_x256_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_x256_box_list_compare(struct u32_x256_box_list a, struct u32_x256_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_x256_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x256 u32_x256_clone(const struct u32_x256 *x) {
    return *x;
}
bool u32_x256_equal(const struct u32_x256 *a, const struct u32_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x256_compare(const struct u32_x256 *a, const struct u32_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_size_pair_bool_map_box_option u32_size_pair_bool_map_box_option_clone(struct u32_size_pair_bool_map_box_option x) {
    struct u32_size_pair_bool_map_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(u32_size_pair_bool_map_clone(*copy.value)) : nullptr;
    return copy;
}
bool u32_size_pair_bool_map_box_option_equal(struct u32_size_pair_bool_map_box_option a, struct u32_size_pair_bool_map_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && u32_size_pair_bool_map_equal((*a.value), (*b.value)))));
}
int u32_size_pair_bool_map_box_option_compare(struct u32_size_pair_bool_map_box_option a, struct u32_size_pair_bool_map_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : u32_size_pair_bool_map_compare((*a.value), (*b.value)));
}
struct u32_size_pair_bool_map u32_size_pair_bool_map_clone(struct u32_size_pair_bool_map x) {
    struct u32_size_pair_bool_map copy = COPY(x);
    return copy;
}
bool u32_size_pair_bool_map_equal(struct u32_size_pair_bool_map a, struct u32_size_pair_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_size_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_size_pair_bool_map_compare(struct u32_size_pair_bool_map a, struct u32_size_pair_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_size_triple_list size_size_size_triple_list_clone(struct size_size_size_triple_list x) {
    struct size_size_size_triple_list copy = COPY(x);
    return copy;
}
bool size_size_size_triple_list_equal(struct size_size_size_triple_list a, struct size_size_size_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_size_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_size_triple_list_compare(struct size_size_size_triple_list a, struct size_size_size_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_size_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_size_triple_list_option size_size_size_triple_list_option_clone(struct size_size_size_triple_list_option x) {
    struct size_size_size_triple_list_option copy = x;
    if (copy.some) copy.value = size_size_size_triple_list_clone(copy.value);
    return copy;
}
bool size_size_size_triple_list_option_equal(struct size_size_size_triple_list_option a, struct size_size_size_triple_list_option b) {
    return a.some == b.some && (!a.some || size_size_size_triple_list_equal(a.value, b.value));
}
int size_size_size_triple_list_option_compare(struct size_size_size_triple_list_option a, struct size_size_size_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_size_triple_list_compare(a.value, b.value);
}
struct u64_u64_pair u64_u64_pair_clone(struct u64_u64_pair x) {
    return x;
}
bool u64_u64_pair_equal(struct u64_u64_pair a, struct u64_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_u64_pair_compare(struct u64_u64_pair a, struct u64_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_x5_option u32_x5_option_clone(struct u32_x5_option x) {
    return x;
}
bool u32_x5_option_equal(struct u32_x5_option a, struct u32_x5_option b) {
    return a.some == b.some && (!a.some || u32_x5_equal(&a.value, &b.value));
}
int u32_x5_option_compare(struct u32_x5_option a, struct u32_x5_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x5_compare(&a.value, &b.value);
}
struct u32_i32_i32_pair_map u32_i32_i32_pair_map_clone(struct u32_i32_i32_pair_map x) {
    struct u32_i32_i32_pair_map copy = COPY(x);
    return copy;
}
bool u32_i32_i32_pair_map_equal(struct u32_i32_i32_pair_map a, struct u32_i32_i32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && i32_i32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_i32_i32_pair_map_compare(struct u32_i32_i32_pair_map a, struct u32_i32_i32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = i32_i32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i32_i32_pair i32_i32_pair_clone(struct i32_i32_pair x) {
    return x;
}
bool i32_i32_pair_equal(struct i32_i32_pair a, struct i32_i32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i32_i32_pair_compare(struct i32_i32_pair a, struct i32_i32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_x32 u8_x32_clone(const struct u8_x32 *x) {
    return *x;
}
bool u8_x32_equal(const struct u8_x32 *a, const struct u8_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x32_compare(const struct u8_x32 *a, const struct u8_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_list_option u32_list_option_clone(struct u32_list_option x) {
    struct u32_list_option copy = x;
    if (copy.some) copy.value = u32_list_clone(copy.value);
    return copy;
}
bool u32_list_option_equal(struct u32_list_option a, struct u32_list_option b) {
    return a.some == b.some && (!a.some || u32_list_equal(a.value, b.value));
}
int u32_list_option_compare(struct u32_list_option a, struct u32_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_list_compare(a.value, b.value);
}
struct slice_f64_x4_map slice_f64_x4_map_clone(struct slice_f64_x4_map x) {
    struct slice_f64_x4_map copy = COPY(x);
    return copy;
}
bool slice_f64_x4_map_equal(struct slice_f64_x4_map a, struct slice_f64_x4_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && f64_x4_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_f64_x4_map_compare(struct slice_f64_x4_map a, struct slice_f64_x4_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f64_x4_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_option_pair_list slice_slice_option_pair_list_clone(struct slice_slice_option_pair_list x) {
    struct slice_slice_option_pair_list copy = COPY(x);
    return copy;
}
bool slice_slice_option_pair_list_equal(struct slice_slice_option_pair_list a, struct slice_slice_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_option_pair_list_compare(struct slice_slice_option_pair_list a, struct slice_slice_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_option_pair slice_slice_option_pair_clone(const struct slice_slice_option_pair *x) {
    return *x;
}
bool slice_slice_option_pair_equal(const struct slice_slice_option_pair *a, const struct slice_slice_option_pair *b) {
    return slice_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int slice_slice_option_pair_compare(const struct slice_slice_option_pair *a, const struct slice_slice_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct slice_f64_x6_map slice_f64_x6_map_clone(struct slice_f64_x6_map x) {
    struct slice_f64_x6_map copy = COPY(x);
    return copy;
}
bool slice_f64_x6_map_equal(struct slice_f64_x6_map a, struct slice_f64_x6_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && f64_x6_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_f64_x6_map_compare(struct slice_f64_x6_map a, struct slice_f64_x6_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f64_x6_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_x6 f64_x6_clone(const struct f64_x6 *x) {
    return *x;
}
bool f64_x6_equal(const struct f64_x6 *a, const struct f64_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x6_compare(const struct f64_x6 *a, const struct f64_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_u32_x2_map slice_u32_x2_map_clone(struct slice_u32_x2_map x) {
    struct slice_u32_x2_map copy = COPY(x);
    return copy;
}
bool slice_u32_x2_map_equal(struct slice_u32_x2_map a, struct slice_u32_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_u32_x2_map_compare(struct slice_u32_x2_map a, struct slice_u32_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u64_pair_list u32_u64_pair_list_clone(struct u32_u64_pair_list x) {
    struct u32_u64_pair_list copy = COPY(x);
    return copy;
}
bool u32_u64_pair_list_equal(struct u32_u64_pair_list a, struct u32_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u64_pair_list_compare(struct u32_u64_pair_list a, struct u32_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u64_pair u32_u64_pair_clone(struct u32_u64_pair x) {
    return x;
}
bool u32_u64_pair_equal(struct u32_u64_pair a, struct u32_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_u64_pair_compare(struct u32_u64_pair a, struct u32_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_u64_pair_set u64_u64_pair_set_clone(struct u64_u64_pair_set x) {
    struct u64_u64_pair_set copy = COPY(x);
    return copy;
}
bool u64_u64_pair_set_equal(struct u64_u64_pair_set a, struct u64_u64_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u64_pair_set_compare(struct u64_u64_pair_set a, struct u64_u64_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_u32_triple u32_slice_u32_triple_clone(struct u32_slice_u32_triple x) {
    return x;
}
bool u32_slice_u32_triple_equal(struct u32_slice_u32_triple a, struct u32_slice_u32_triple b) {
    return a.first == b.first && slice_equal(a.second, b.second) && a.third == b.third;
}
int u32_slice_u32_triple_compare(struct u32_slice_u32_triple a, struct u32_slice_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_option_bool_pair u32_option_bool_pair_clone(struct u32_option_bool_pair x) {
    return x;
}
bool u32_option_bool_pair_equal(struct u32_option_bool_pair a, struct u32_option_bool_pair b) {
    return u32_option_equal(a.first, b.first) && a.second == b.second;
}
int u32_option_bool_pair_compare(struct u32_option_bool_pair a, struct u32_option_bool_pair b) {
    int order = u32_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u8_bool_f32_x2_tuple u32_u8_bool_f32_x2_tuple_clone(const struct u32_u8_bool_f32_x2_tuple *x) {
    return *x;
}
bool u32_u8_bool_f32_x2_tuple_equal(const struct u32_u8_bool_f32_x2_tuple *a, const struct u32_u8_bool_f32_x2_tuple *b) {
    return a->first == b->first && a->second == b->second && a->third == b->third && f32_x2_equal(&a->fourth, &b->fourth);
}
int u32_u8_bool_f32_x2_tuple_compare(const struct u32_u8_bool_f32_x2_tuple *a, const struct u32_u8_bool_f32_x2_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : f32_x2_compare(&a->fourth, &b->fourth);
}
struct u32_u8_bool_f32_x2_tuple_option u32_u8_bool_f32_x2_tuple_option_clone(struct u32_u8_bool_f32_x2_tuple_option x) {
    return x;
}
bool u32_u8_bool_f32_x2_tuple_option_equal(struct u32_u8_bool_f32_x2_tuple_option a, struct u32_u8_bool_f32_x2_tuple_option b) {
    return a.some == b.some && (!a.some || u32_u8_bool_f32_x2_tuple_equal(&a.value, &b.value));
}
int u32_u8_bool_f32_x2_tuple_option_compare(struct u32_u8_bool_f32_x2_tuple_option a, struct u32_u8_bool_f32_x2_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u8_bool_f32_x2_tuple_compare(&a.value, &b.value);
}
struct u32_u32_pair_option u32_u32_pair_option_clone(struct u32_u32_pair_option x) {
    return x;
}
bool u32_u32_pair_option_equal(struct u32_u32_pair_option a, struct u32_u32_pair_option b) {
    return a.some == b.some && (!a.some || u32_u32_pair_equal(a.value, b.value));
}
int u32_u32_pair_option_compare(struct u32_u32_pair_option a, struct u32_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_pair_compare(a.value, b.value);
}
struct bool_list_option bool_list_option_clone(struct bool_list_option x) {
    struct bool_list_option copy = x;
    if (copy.some) copy.value = bool_list_clone(copy.value);
    return copy;
}
bool bool_list_option_equal(struct bool_list_option a, struct bool_list_option b) {
    return a.some == b.some && (!a.some || bool_list_equal(a.value, b.value));
}
int bool_list_option_compare(struct bool_list_option a, struct bool_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_list_compare(a.value, b.value);
}
struct u32_u32_pair_bool_map u32_u32_pair_bool_map_clone(struct u32_u32_pair_bool_map x) {
    struct u32_u32_pair_bool_map copy = COPY(x);
    return copy;
}
bool u32_u32_pair_bool_map_equal(struct u32_u32_pair_bool_map a, struct u32_u32_pair_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u32_pair_bool_map_compare(struct u32_u32_pair_bool_map a, struct u32_u32_pair_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_bool_pair_bool_map u32_bool_pair_bool_map_clone(struct u32_bool_pair_bool_map x) {
    struct u32_bool_pair_bool_map copy = COPY(x);
    return copy;
}
bool u32_bool_pair_bool_map_equal(struct u32_bool_pair_bool_map a, struct u32_bool_pair_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bool_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_bool_pair_bool_map_compare(struct u32_bool_pair_bool_map a, struct u32_bool_pair_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_bool_pair u32_bool_pair_clone(struct u32_bool_pair x) {
    return x;
}
bool u32_bool_pair_equal(struct u32_bool_pair a, struct u32_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_bool_pair_compare(struct u32_bool_pair a, struct u32_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u8_pair_list u32_u8_pair_list_clone(struct u32_u8_pair_list x) {
    struct u32_u8_pair_list copy = COPY(x);
    return copy;
}
bool u32_u8_pair_list_equal(struct u32_u8_pair_list a, struct u32_u8_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u8_pair_list_compare(struct u32_u8_pair_list a, struct u32_u8_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_i16_i16_triple_list u32_i16_i16_triple_list_clone(struct u32_i16_i16_triple_list x) {
    struct u32_i16_i16_triple_list copy = COPY(x);
    return copy;
}
bool u32_i16_i16_triple_list_equal(struct u32_i16_i16_triple_list a, struct u32_i16_i16_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_i16_i16_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_i16_i16_triple_list_compare(struct u32_i16_i16_triple_list a, struct u32_i16_i16_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_i16_i16_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_i16_i16_triple u32_i16_i16_triple_clone(struct u32_i16_i16_triple x) {
    return x;
}
bool u32_i16_i16_triple_equal(struct u32_i16_i16_triple a, struct u32_i16_i16_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_i16_i16_triple_compare(struct u32_i16_i16_triple a, struct u32_i16_i16_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_i16_i16_triple_list_option u32_i16_i16_triple_list_option_clone(struct u32_i16_i16_triple_list_option x) {
    struct u32_i16_i16_triple_list_option copy = x;
    if (copy.some) copy.value = u32_i16_i16_triple_list_clone(copy.value);
    return copy;
}
bool u32_i16_i16_triple_list_option_equal(struct u32_i16_i16_triple_list_option a, struct u32_i16_i16_triple_list_option b) {
    return a.some == b.some && (!a.some || u32_i16_i16_triple_list_equal(a.value, b.value));
}
int u32_i16_i16_triple_list_option_compare(struct u32_i16_i16_triple_list_option a, struct u32_i16_i16_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_i16_i16_triple_list_compare(a.value, b.value);
}
struct size_size_pair_list size_size_pair_list_clone(struct size_size_pair_list x) {
    struct size_size_pair_list copy = COPY(x);
    return copy;
}
bool size_size_pair_list_equal(struct size_size_pair_list a, struct size_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_pair_list_compare(struct size_size_pair_list a, struct size_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_x14 u8_x14_clone(const struct u8_x14 *x) {
    return *x;
}
bool u8_x14_equal(const struct u8_x14 *a, const struct u8_x14 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x14_compare(const struct u8_x14 *a, const struct u8_x14 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_size_map u32_size_map_clone(struct u32_size_map x) {
    struct u32_size_map copy = COPY(x);
    return copy;
}
bool u32_size_map_equal(struct u32_size_map a, struct u32_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_size_map_compare(struct u32_size_map a, struct u32_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_any_pair_list size_any_pair_list_clone(struct size_any_pair_list x) {
    struct size_any_pair_list copy = COPY(x);
    return copy;
}
bool size_any_pair_list_equal(struct size_any_pair_list a, struct size_any_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_any_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_any_pair_list_compare(struct size_any_pair_list a, struct size_any_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_any_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_any_pair size_any_pair_clone(struct size_any_pair x) {
    return x;
}
bool size_any_pair_equal(struct size_any_pair a, struct size_any_pair b) {
    return a.first == b.first && any_equal(a.second, b.second);
}
int size_any_pair_compare(struct size_any_pair a, struct size_any_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : any_compare(a.second, b.second);
}
struct size_size_map size_size_map_clone(struct size_size_map x) {
    struct size_size_map copy = COPY(x);
    return copy;
}
bool size_size_map_equal(struct size_size_map a, struct size_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int size_size_map_compare(struct size_size_map a, struct size_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_size_pair_option u64_size_pair_option_clone(struct u64_size_pair_option x) {
    return x;
}
bool u64_size_pair_option_equal(struct u64_size_pair_option a, struct u64_size_pair_option b) {
    return a.some == b.some && (!a.some || u64_size_pair_equal(a.value, b.value));
}
int u64_size_pair_option_compare(struct u64_size_pair_option a, struct u64_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_size_pair_compare(a.value, b.value);
}
struct size_list_option size_list_option_clone(struct size_list_option x) {
    struct size_list_option copy = x;
    if (copy.some) copy.value = size_list_clone(copy.value);
    return copy;
}
bool size_list_option_equal(struct size_list_option a, struct size_list_option b) {
    return a.some == b.some && (!a.some || size_list_equal(a.value, b.value));
}
int size_list_option_compare(struct size_list_option a, struct size_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_list_compare(a.value, b.value);
}
struct u8_option_list u8_option_list_clone(struct u8_option_list x) {
    struct u8_option_list copy = COPY(x);
    return copy;
}
bool u8_option_list_equal(struct u8_option_list a, struct u8_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_option_list_compare(struct u8_option_list a, struct u8_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_list size_option_list_clone(struct size_option_list x) {
    struct size_option_list copy = COPY(x);
    return copy;
}
bool size_option_list_equal(struct size_option_list a, struct size_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_option_list_compare(struct size_option_list a, struct size_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x4 u64_x4_clone(const struct u64_x4 *x) {
    return *x;
}
bool u64_x4_equal(const struct u64_x4 *a, const struct u64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x4_compare(const struct u64_x4 *a, const struct u64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_x2_option bool_x2_option_clone(struct bool_x2_option x) {
    return x;
}
bool bool_x2_option_equal(struct bool_x2_option a, struct bool_x2_option b) {
    return a.some == b.some && (!a.some || bool_x2_equal(&a.value, &b.value));
}
int bool_x2_option_compare(struct bool_x2_option a, struct bool_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_x2_compare(&a.value, &b.value);
}
struct u64_u8_list_size_triple_option_list u64_u8_list_size_triple_option_list_clone(struct u64_u8_list_size_triple_option_list x) {
    struct u64_u8_list_size_triple_option_list copy = COPY(x);
    EACH (item, copy) *item = u64_u8_list_size_triple_option_clone((*item));
    return copy;
}
bool u64_u8_list_size_triple_option_list_equal(struct u64_u8_list_size_triple_option_list a, struct u64_u8_list_size_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u8_list_size_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u8_list_size_triple_option_list_compare(struct u64_u8_list_size_triple_option_list a, struct u64_u8_list_size_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u8_list_size_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u8_list_size_triple u64_u8_list_size_triple_clone(const struct u64_u8_list_size_triple *x) {
    struct u64_u8_list_size_triple copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool u64_u8_list_size_triple_equal(const struct u64_u8_list_size_triple *a, const struct u64_u8_list_size_triple *b) {
    return a->first == b->first && u8_list_equal(a->second, b->second) && a->third == b->third;
}
int u64_u8_list_size_triple_compare(const struct u64_u8_list_size_triple *a, const struct u64_u8_list_size_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u8_list_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u64_u8_list_size_triple_option u64_u8_list_size_triple_option_clone(struct u64_u8_list_size_triple_option x) {
    struct u64_u8_list_size_triple_option copy = x;
    if (copy.some) copy.value = u64_u8_list_size_triple_clone(&copy.value);
    return copy;
}
bool u64_u8_list_size_triple_option_equal(struct u64_u8_list_size_triple_option a, struct u64_u8_list_size_triple_option b) {
    return a.some == b.some && (!a.some || u64_u8_list_size_triple_equal(&a.value, &b.value));
}
int u64_u8_list_size_triple_option_compare(struct u64_u8_list_size_triple_option a, struct u64_u8_list_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_u8_list_size_triple_compare(&a.value, &b.value);
}
struct i64_list i64_list_clone(struct i64_list x) {
    struct i64_list copy = COPY(x);
    return copy;
}
bool i64_list_equal(struct i64_list a, struct i64_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int i64_list_compare(struct i64_list a, struct i64_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_pair_option_list u64_u32_pair_option_list_clone(struct u64_u32_pair_option_list x) {
    struct u64_u32_pair_option_list copy = COPY(x);
    return copy;
}
bool u64_u32_pair_option_list_equal(struct u64_u32_pair_option_list a, struct u64_u32_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u32_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u32_pair_option_list_compare(struct u64_u32_pair_option_list a, struct u64_u32_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u32_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_pair_option u64_u32_pair_option_clone(struct u64_u32_pair_option x) {
    return x;
}
bool u64_u32_pair_option_equal(struct u64_u32_pair_option a, struct u64_u32_pair_option b) {
    return a.some == b.some && (!a.some || u64_u32_pair_equal(a.value, b.value));
}
int u64_u32_pair_option_compare(struct u64_u32_pair_option a, struct u64_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_u32_pair_compare(a.value, b.value);
}
struct size_range_list size_range_list_clone(struct size_range_list x) {
    struct size_range_list copy = COPY(x);
    return copy;
}
bool size_range_list_equal(struct size_range_list a, struct size_range_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_list_compare(struct size_range_list a, struct size_range_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_f64_pair_list f64_f64_pair_list_clone(struct f64_f64_pair_list x) {
    struct f64_f64_pair_list copy = COPY(x);
    return copy;
}
bool f64_f64_pair_list_equal(struct f64_f64_pair_list a, struct f64_f64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_f64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f64_f64_pair_list_compare(struct f64_f64_pair_list a, struct f64_f64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_f64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_x2 size_x2_clone(const struct size_x2 *x) {
    return *x;
}
bool size_x2_equal(const struct size_x2 *a, const struct size_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x2_compare(const struct size_x2 *a, const struct size_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_option_list u64_option_list_clone(struct u64_option_list x) {
    struct u64_option_list copy = COPY(x);
    return copy;
}
bool u64_option_list_equal(struct u64_option_list a, struct u64_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_option_list_compare(struct u64_option_list a, struct u64_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_x4 i64_x4_clone(const struct i64_x4 *x) {
    return *x;
}
bool i64_x4_equal(const struct i64_x4 *a, const struct i64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i64_x4_compare(const struct i64_x4 *a, const struct i64_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x3 u8_x3_clone(const struct u8_x3 *x) {
    return *x;
}
bool u8_x3_equal(const struct u8_x3 *a, const struct u8_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x3_compare(const struct u8_x3 *a, const struct u8_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_i32_pair f32_i32_pair_clone(struct f32_i32_pair x) {
    return x;
}
bool f32_i32_pair_equal(struct f32_i32_pair a, struct f32_i32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f32_i32_pair_compare(struct f32_i32_pair a, struct f32_i32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f32_i32_pair_option f32_i32_pair_option_clone(struct f32_i32_pair_option x) {
    return x;
}
bool f32_i32_pair_option_equal(struct f32_i32_pair_option a, struct f32_i32_pair_option b) {
    return a.some == b.some && (!a.some || f32_i32_pair_equal(a.value, b.value));
}
int f32_i32_pair_option_compare(struct f32_i32_pair_option a, struct f32_i32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_i32_pair_compare(a.value, b.value);
}
struct i32_x5 i32_x5_clone(const struct i32_x5 *x) {
    return *x;
}
bool i32_x5_equal(const struct i32_x5 *a, const struct i32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i32_x5_compare(const struct i32_x5 *a, const struct i32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_option_x2 i32_option_x2_clone(const struct i32_option_x2 *x) {
    return *x;
}
bool i32_option_x2_equal(const struct i32_option_x2 *a, const struct i32_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i32_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i32_option_x2_compare(const struct i32_option_x2 *a, const struct i32_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i32_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x3 i32_x3_clone(const struct i32_x3 *x) {
    return *x;
}
bool i32_x3_equal(const struct i32_x3 *a, const struct i32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i32_x3_compare(const struct i32_x3 *a, const struct i32_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x3_option i32_x3_option_clone(struct i32_x3_option x) {
    return x;
}
bool i32_x3_option_equal(struct i32_x3_option a, struct i32_x3_option b) {
    return a.some == b.some && (!a.some || i32_x3_equal(&a.value, &b.value));
}
int i32_x3_option_compare(struct i32_x3_option a, struct i32_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x3_compare(&a.value, &b.value);
}
struct u32_option_u32_option_pair u32_option_u32_option_pair_clone(struct u32_option_u32_option_pair x) {
    return x;
}
bool u32_option_u32_option_pair_equal(struct u32_option_u32_option_pair a, struct u32_option_u32_option_pair b) {
    return u32_option_equal(a.first, b.first) && u32_option_equal(a.second, b.second);
}
int u32_option_u32_option_pair_compare(struct u32_option_u32_option_pair a, struct u32_option_u32_option_pair b) {
    int order = u32_option_compare(a.first, b.first);
    return order ? order : u32_option_compare(a.second, b.second);
}
struct slice_x12 slice_x12_clone(const struct slice_x12 *x) {
    return *x;
}
bool slice_x12_equal(const struct slice_x12 *a, const struct slice_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x12_compare(const struct slice_x12 *a, const struct slice_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x7 slice_x7_clone(const struct slice_x7 *x) {
    return *x;
}
bool slice_x7_equal(const struct slice_x7 *a, const struct slice_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x7_compare(const struct slice_x7 *a, const struct slice_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i64_u32_u32_triple i64_u32_u32_triple_clone(struct i64_u32_u32_triple x) {
    return x;
}
bool i64_u32_u32_triple_equal(struct i64_u32_u32_triple a, struct i64_u32_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int i64_u32_u32_triple_compare(struct i64_u32_u32_triple a, struct i64_u32_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u64_i32_pair u64_i32_pair_clone(struct u64_i32_pair x) {
    return x;
}
bool u64_i32_pair_equal(struct u64_i32_pair a, struct u64_i32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_i32_pair_compare(struct u64_i32_pair a, struct u64_i32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_x20 u8_x20_clone(const struct u8_x20 *x) {
    return *x;
}
bool u8_x20_equal(const struct u8_x20 *a, const struct u8_x20 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x20_compare(const struct u8_x20 *a, const struct u8_x20 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_u64_u64_i32_tuple u64_u64_u64_i32_tuple_clone(struct u64_u64_u64_i32_tuple x) {
    return x;
}
bool u64_u64_u64_i32_tuple_equal(struct u64_u64_u64_i32_tuple a, struct u64_u64_u64_i32_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int u64_u64_u64_i32_tuple_compare(struct u64_u64_u64_i32_tuple a, struct u64_u64_u64_i32_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct u64_i32_pair_option u64_i32_pair_option_clone(struct u64_i32_pair_option x) {
    return x;
}
bool u64_i32_pair_option_equal(struct u64_i32_pair_option a, struct u64_i32_pair_option b) {
    return a.some == b.some && (!a.some || u64_i32_pair_equal(a.value, b.value));
}
int u64_i32_pair_option_compare(struct u64_i32_pair_option a, struct u64_i32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_i32_pair_compare(a.value, b.value);
}
struct u128_option u128_option_clone(struct u128_option x) {
    return x;
}
bool u128_option_equal(struct u128_option a, struct u128_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int u128_option_compare(struct u128_option a, struct u128_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct f64_size_pair f64_size_pair_clone(struct f64_size_pair x) {
    return x;
}
bool f64_size_pair_equal(struct f64_size_pair a, struct f64_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f64_size_pair_compare(struct f64_size_pair a, struct f64_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_size_pair_option f64_size_pair_option_clone(struct f64_size_pair_option x) {
    return x;
}
bool f64_size_pair_option_equal(struct f64_size_pair_option a, struct f64_size_pair_option b) {
    return a.some == b.some && (!a.some || f64_size_pair_equal(a.value, b.value));
}
int f64_size_pair_option_compare(struct f64_size_pair_option a, struct f64_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_size_pair_compare(a.value, b.value);
}
struct u8_list_u8_list_i64_triple u8_list_u8_list_i64_triple_clone(const struct u8_list_u8_list_i64_triple *x) {
    struct u8_list_u8_list_i64_triple copy = *x;
    copy.first = u8_list_clone(copy.first);
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool u8_list_u8_list_i64_triple_equal(const struct u8_list_u8_list_i64_triple *a, const struct u8_list_u8_list_i64_triple *b) {
    return u8_list_equal(a->first, b->first) && u8_list_equal(a->second, b->second) && a->third == b->third;
}
int u8_list_u8_list_i64_triple_compare(const struct u8_list_u8_list_i64_triple *a, const struct u8_list_u8_list_i64_triple *b) {
    int order = u8_list_compare(a->first, b->first);
    if (!order) order = u8_list_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u8_list_u8_list_i64_triple_option u8_list_u8_list_i64_triple_option_clone(struct u8_list_u8_list_i64_triple_option x) {
    struct u8_list_u8_list_i64_triple_option copy = x;
    if (copy.some) copy.value = u8_list_u8_list_i64_triple_clone(&copy.value);
    return copy;
}
bool u8_list_u8_list_i64_triple_option_equal(struct u8_list_u8_list_i64_triple_option a, struct u8_list_u8_list_i64_triple_option b) {
    return a.some == b.some && (!a.some || u8_list_u8_list_i64_triple_equal(&a.value, &b.value));
}
int u8_list_u8_list_i64_triple_option_compare(struct u8_list_u8_list_i64_triple_option a, struct u8_list_u8_list_i64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_list_u8_list_i64_triple_compare(&a.value, &b.value);
}
struct u32_x40 u32_x40_clone(const struct u32_x40 *x) {
    return *x;
}
bool u32_x40_equal(const struct u32_x40 *a, const struct u32_x40 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x40_compare(const struct u32_x40 *a, const struct u32_x40 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_u8_x3_pair slice_u8_x3_pair_clone(const struct slice_u8_x3_pair *x) {
    return *x;
}
bool slice_u8_x3_pair_equal(const struct slice_u8_x3_pair *a, const struct slice_u8_x3_pair *b) {
    return slice_equal(a->first, b->first) && u8_x3_equal(&a->second, &b->second);
}
int slice_u8_x3_pair_compare(const struct slice_u8_x3_pair *a, const struct slice_u8_x3_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : u8_x3_compare(&a->second, &b->second);
}
struct slice_u8_x3_pair_x148 slice_u8_x3_pair_x148_clone(const struct slice_u8_x3_pair_x148 *x) {
    return *x;
}
bool slice_u8_x3_pair_x148_equal(const struct slice_u8_x3_pair_x148 *a, const struct slice_u8_x3_pair_x148 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_u8_x3_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_u8_x3_pair_x148_compare(const struct slice_u8_x3_pair_x148 *a, const struct slice_u8_x3_pair_x148 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_u8_x3_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_u8_pair u8_u8_pair_clone(struct u8_u8_pair x) {
    return x;
}
bool u8_u8_pair_equal(struct u8_u8_pair a, struct u8_u8_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_u8_pair_compare(struct u8_u8_pair a, struct u8_u8_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_u8_pair_x26 u8_u8_pair_x26_clone(const struct u8_u8_pair_x26 *x) {
    return *x;
}
bool u8_u8_pair_x26_equal(const struct u8_u8_pair_x26 *a, const struct u8_u8_pair_x26 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u8_u8_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u8_u8_pair_x26_compare(const struct u8_u8_pair_x26 *a, const struct u8_u8_pair_x26 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u8_u8_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x3_option u8_x3_option_clone(struct u8_x3_option x) {
    return x;
}
bool u8_x3_option_equal(struct u8_x3_option a, struct u8_x3_option b) {
    return a.some == b.some && (!a.some || u8_x3_equal(&a.value, &b.value));
}
int u8_x3_option_compare(struct u8_x3_option a, struct u8_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_x3_compare(&a.value, &b.value);
}
struct u8_x256 u8_x256_clone(const struct u8_x256 *x) {
    return *x;
}
bool u8_x256_equal(const struct u8_x256 *a, const struct u8_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x256_compare(const struct u8_x256 *a, const struct u8_x256 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f64_x16 f64_x16_clone(const struct f64_x16 *x) {
    return *x;
}
bool f64_x16_equal(const struct f64_x16 *a, const struct f64_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x16_compare(const struct f64_x16 *a, const struct f64_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f64_pair slice_f64_pair_clone(struct slice_f64_pair x) {
    return x;
}
bool slice_f64_pair_equal(struct slice_f64_pair a, struct slice_f64_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_f64_pair_compare(struct slice_f64_pair a, struct slice_f64_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_f64_pair_option slice_f64_pair_option_clone(struct slice_f64_pair_option x) {
    return x;
}
bool slice_f64_pair_option_equal(struct slice_f64_pair_option a, struct slice_f64_pair_option b) {
    return a.some == b.some && (!a.some || slice_f64_pair_equal(a.value, b.value));
}
int slice_f64_pair_option_compare(struct slice_f64_pair_option a, struct slice_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f64_pair_compare(a.value, b.value);
}
struct scalar_x5 scalar_x5_clone(const struct scalar_x5 *x) {
    return *x;
}
bool scalar_x5_equal(const struct scalar_x5 *a, const struct scalar_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scalar_x5_compare(const struct scalar_x5 *a, const struct scalar_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x3 slice_x3_clone(const struct slice_x3 *x) {
    return *x;
}
bool slice_x3_equal(const struct slice_x3 *a, const struct slice_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x3_compare(const struct slice_x3 *a, const struct slice_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x3_slice_option_bool_triple slice_x3_slice_option_bool_triple_clone(const struct slice_x3_slice_option_bool_triple *x) {
    return *x;
}
bool slice_x3_slice_option_bool_triple_equal(const struct slice_x3_slice_option_bool_triple *a, const struct slice_x3_slice_option_bool_triple *b) {
    return slice_x3_equal(&a->first, &b->first) && slice_option_equal(a->second, b->second) && a->third == b->third;
}
int slice_x3_slice_option_bool_triple_compare(const struct slice_x3_slice_option_bool_triple *a, const struct slice_x3_slice_option_bool_triple *b) {
    int order = slice_x3_compare(&a->first, &b->first);
    if (!order) order = slice_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_x3_slice_option_bool_triple_option slice_x3_slice_option_bool_triple_option_clone(struct slice_x3_slice_option_bool_triple_option x) {
    return x;
}
bool slice_x3_slice_option_bool_triple_option_equal(struct slice_x3_slice_option_bool_triple_option a, struct slice_x3_slice_option_bool_triple_option b) {
    return a.some == b.some && (!a.some || slice_x3_slice_option_bool_triple_equal(&a.value, &b.value));
}
int slice_x3_slice_option_bool_triple_option_compare(struct slice_x3_slice_option_bool_triple_option a, struct slice_x3_slice_option_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_x3_slice_option_bool_triple_compare(&a.value, &b.value);
}
struct slice_x3_slice_option_pair slice_x3_slice_option_pair_clone(const struct slice_x3_slice_option_pair *x) {
    return *x;
}
bool slice_x3_slice_option_pair_equal(const struct slice_x3_slice_option_pair *a, const struct slice_x3_slice_option_pair *b) {
    return slice_x3_equal(&a->first, &b->first) && slice_option_equal(a->second, b->second);
}
int slice_x3_slice_option_pair_compare(const struct slice_x3_slice_option_pair *a, const struct slice_x3_slice_option_pair *b) {
    int order = slice_x3_compare(&a->first, &b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct slice_x3_slice_option_pair_option slice_x3_slice_option_pair_option_clone(struct slice_x3_slice_option_pair_option x) {
    return x;
}
bool slice_x3_slice_option_pair_option_equal(struct slice_x3_slice_option_pair_option a, struct slice_x3_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_x3_slice_option_pair_equal(&a.value, &b.value));
}
int slice_x3_slice_option_pair_option_compare(struct slice_x3_slice_option_pair_option a, struct slice_x3_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_x3_slice_option_pair_compare(&a.value, &b.value);
}
struct f64_bool_pair f64_bool_pair_clone(struct f64_bool_pair x) {
    return x;
}
bool f64_bool_pair_equal(struct f64_bool_pair a, struct f64_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f64_bool_pair_compare(struct f64_bool_pair a, struct f64_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_bool_pair_option f64_bool_pair_option_clone(struct f64_bool_pair_option x) {
    return x;
}
bool f64_bool_pair_option_equal(struct f64_bool_pair_option a, struct f64_bool_pair_option b) {
    return a.some == b.some && (!a.some || f64_bool_pair_equal(a.value, b.value));
}
int f64_bool_pair_option_compare(struct f64_bool_pair_option a, struct f64_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_bool_pair_compare(a.value, b.value);
}
struct f64_f64_f64_triple f64_f64_f64_triple_clone(struct f64_f64_f64_triple x) {
    return x;
}
bool f64_f64_f64_triple_equal(struct f64_f64_f64_triple a, struct f64_f64_f64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int f64_f64_f64_triple_compare(struct f64_f64_f64_triple a, struct f64_f64_f64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct f64_f64_f64_f64_tuple f64_f64_f64_f64_tuple_clone(struct f64_f64_f64_f64_tuple x) {
    return x;
}
bool f64_f64_f64_f64_tuple_equal(struct f64_f64_f64_f64_tuple a, struct f64_f64_f64_f64_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int f64_f64_f64_f64_tuple_compare(struct f64_f64_f64_f64_tuple a, struct f64_f64_f64_f64_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct f64_x3_f64_pair f64_x3_f64_pair_clone(const struct f64_x3_f64_pair *x) {
    return *x;
}
bool f64_x3_f64_pair_equal(const struct f64_x3_f64_pair *a, const struct f64_x3_f64_pair *b) {
    return f64_x3_equal(&a->first, &b->first) && a->second == b->second;
}
int f64_x3_f64_pair_compare(const struct f64_x3_f64_pair *a, const struct f64_x3_f64_pair *b) {
    int order = f64_x3_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f32_u32_pair_list f32_u32_pair_list_clone(struct f32_u32_pair_list x) {
    struct f32_u32_pair_list copy = COPY(x);
    return copy;
}
bool f32_u32_pair_list_equal(struct f32_u32_pair_list a, struct f32_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f32_u32_pair_list_compare(struct f32_u32_pair_list a, struct f32_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_u32_pair f32_u32_pair_clone(struct f32_u32_pair x) {
    return x;
}
bool f32_u32_pair_equal(struct f32_u32_pair a, struct f32_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int f32_u32_pair_compare(struct f32_u32_pair a, struct f32_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_x2_list_option u32_x2_list_option_clone(struct u32_x2_list_option x) {
    struct u32_x2_list_option copy = x;
    if (copy.some) copy.value = u32_x2_list_clone(copy.value);
    return copy;
}
bool u32_x2_list_option_equal(struct u32_x2_list_option a, struct u32_x2_list_option b) {
    return a.some == b.some && (!a.some || u32_x2_list_equal(a.value, b.value));
}
int u32_x2_list_option_compare(struct u32_x2_list_option a, struct u32_x2_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x2_list_compare(a.value, b.value);
}
struct f32_list f32_list_clone(struct f32_list x) {
    struct f32_list copy = COPY(x);
    return copy;
}
bool f32_list_equal(struct f32_list a, struct f32_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int f32_list_compare(struct f32_list a, struct f32_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_x255 f64_x255_clone(const struct f64_x255 *x) {
    return *x;
}
bool f64_x255_equal(const struct f64_x255 *a, const struct f64_x255 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x255_compare(const struct f64_x255 *a, const struct f64_x255 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f64_x3_x3 f64_x3_x3_clone(const struct f64_x3_x3 *x) {
    return *x;
}
bool f64_x3_x3_equal(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f64_x3_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f64_x3_x3_compare(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f64_x3_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f64_x3_option f64_x3_option_clone(struct f64_x3_option x) {
    return x;
}
bool f64_x3_option_equal(struct f64_x3_option a, struct f64_x3_option b) {
    return a.some == b.some && (!a.some || f64_x3_equal(&a.value, &b.value));
}
int f64_x3_option_compare(struct f64_x3_option a, struct f64_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x3_compare(&a.value, &b.value);
}
struct slice_slice_size_triple slice_slice_size_triple_clone(const struct slice_slice_size_triple *x) {
    return *x;
}
bool slice_slice_size_triple_equal(const struct slice_slice_size_triple *a, const struct slice_slice_size_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third;
}
int slice_slice_size_triple_compare(const struct slice_slice_size_triple *a, const struct slice_slice_size_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_slice_size_triple_x12 slice_slice_size_triple_x12_clone(const struct slice_slice_size_triple_x12 *x) {
    return *x;
}
bool slice_slice_size_triple_x12_equal(const struct slice_slice_size_triple_x12 *a, const struct slice_slice_size_triple_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_slice_size_triple_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_slice_size_triple_x12_compare(const struct slice_slice_size_triple_x12 *a, const struct slice_slice_size_triple_x12 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_slice_size_triple_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f64_list_f64_triple slice_f64_list_f64_triple_clone(const struct slice_f64_list_f64_triple *x) {
    struct slice_f64_list_f64_triple copy = *x;
    copy.second = f64_list_clone(copy.second);
    return copy;
}
bool slice_f64_list_f64_triple_equal(const struct slice_f64_list_f64_triple *a, const struct slice_f64_list_f64_triple *b) {
    return slice_equal(a->first, b->first) && f64_list_equal(a->second, b->second) && a->third == b->third;
}
int slice_f64_list_f64_triple_compare(const struct slice_f64_list_f64_triple *a, const struct slice_f64_list_f64_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = f64_list_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_f64_list_f64_triple_option slice_f64_list_f64_triple_option_clone(struct slice_f64_list_f64_triple_option x) {
    struct slice_f64_list_f64_triple_option copy = x;
    if (copy.some) copy.value = slice_f64_list_f64_triple_clone(&copy.value);
    return copy;
}
bool slice_f64_list_f64_triple_option_equal(struct slice_f64_list_f64_triple_option a, struct slice_f64_list_f64_triple_option b) {
    return a.some == b.some && (!a.some || slice_f64_list_f64_triple_equal(&a.value, &b.value));
}
int slice_f64_list_f64_triple_option_compare(struct slice_f64_list_f64_triple_option a, struct slice_f64_list_f64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f64_list_f64_triple_compare(&a.value, &b.value);
}
struct slice_slice_pair_option slice_slice_pair_option_clone(struct slice_slice_pair_option x) {
    return x;
}
bool slice_slice_pair_option_equal(struct slice_slice_pair_option a, struct slice_slice_pair_option b) {
    return a.some == b.some && (!a.some || slice_slice_pair_equal(a.value, b.value));
}
int slice_slice_pair_option_compare(struct slice_slice_pair_option a, struct slice_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_pair_compare(a.value, b.value);
}
struct f64_x7 f64_x7_clone(const struct f64_x7 *x) {
    return *x;
}
bool f64_x7_equal(const struct f64_x7 *a, const struct f64_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x7_compare(const struct f64_x7 *a, const struct f64_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_f32_pair_list f32_f32_pair_list_clone(struct f32_f32_pair_list x) {
    struct f32_f32_pair_list copy = COPY(x);
    return copy;
}
bool f32_f32_pair_list_equal(struct f32_f32_pair_list a, struct f32_f32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_f32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f32_f32_pair_list_compare(struct f32_f32_pair_list a, struct f32_f32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_f32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_x6 f32_x6_clone(const struct f32_x6 *x) {
    return *x;
}
bool f32_x6_equal(const struct f32_x6 *a, const struct f32_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x6_compare(const struct f32_x6 *a, const struct f32_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_option_x6 slice_option_x6_clone(const struct slice_option_x6 *x) {
    return *x;
}
bool slice_option_x6_equal(const struct slice_option_x6 *a, const struct slice_option_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x6_compare(const struct slice_option_x6 *a, const struct slice_option_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f64_pair_list slice_f64_pair_list_clone(struct slice_f64_pair_list x) {
    struct slice_f64_pair_list copy = COPY(x);
    return copy;
}
bool slice_f64_pair_list_equal(struct slice_f64_pair_list a, struct slice_f64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_f64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_f64_pair_list_compare(struct slice_f64_pair_list a, struct slice_f64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_f64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x8 slice_x8_clone(const struct slice_x8 *x) {
    return *x;
}
bool slice_x8_equal(const struct slice_x8 *a, const struct slice_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x8_compare(const struct slice_x8 *a, const struct slice_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_f64_pair_list u32_f64_pair_list_clone(struct u32_f64_pair_list x) {
    struct u32_f64_pair_list copy = COPY(x);
    return copy;
}
bool u32_f64_pair_list_equal(struct u32_f64_pair_list a, struct u32_f64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_f64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_f64_pair_list_compare(struct u32_f64_pair_list a, struct u32_f64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_f64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f64_pair u32_f64_pair_clone(struct u32_f64_pair x) {
    return x;
}
bool u32_f64_pair_equal(struct u32_f64_pair a, struct u32_f64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_f64_pair_compare(struct u32_f64_pair a, struct u32_f64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_f64_option_f64_option_triple f64_f64_option_f64_option_triple_clone(const struct f64_f64_option_f64_option_triple *x) {
    return *x;
}
bool f64_f64_option_f64_option_triple_equal(const struct f64_f64_option_f64_option_triple *a, const struct f64_f64_option_f64_option_triple *b) {
    return a->first == b->first && f64_option_equal(a->second, b->second) && f64_option_equal(a->third, b->third);
}
int f64_f64_option_f64_option_triple_compare(const struct f64_f64_option_f64_option_triple *a, const struct f64_f64_option_f64_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = f64_option_compare(a->second, b->second);
    return order ? order : f64_option_compare(a->third, b->third);
}
struct f64_x2_option f64_x2_option_clone(struct f64_x2_option x) {
    return x;
}
bool f64_x2_option_equal(struct f64_x2_option a, struct f64_x2_option b) {
    return a.some == b.some && (!a.some || f64_x2_equal(&a.value, &b.value));
}
int f64_x2_option_compare(struct f64_x2_option a, struct f64_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x2_compare(&a.value, &b.value);
}
struct f64_f64_f64_triple_list f64_f64_f64_triple_list_clone(struct f64_f64_f64_triple_list x) {
    struct f64_f64_f64_triple_list copy = COPY(x);
    return copy;
}
bool f64_f64_f64_triple_list_equal(struct f64_f64_f64_triple_list a, struct f64_f64_f64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_f64_f64_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f64_f64_f64_triple_list_compare(struct f64_f64_f64_triple_list a, struct f64_f64_f64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_f64_f64_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_f64_x2_pair f64_f64_x2_pair_clone(const struct f64_f64_x2_pair *x) {
    return *x;
}
bool f64_f64_x2_pair_equal(const struct f64_f64_x2_pair *a, const struct f64_f64_x2_pair *b) {
    return a->first == b->first && f64_x2_equal(&a->second, &b->second);
}
int f64_f64_x2_pair_compare(const struct f64_f64_x2_pair *a, const struct f64_f64_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f64_x2_compare(&a->second, &b->second);
}
struct f64_f64_x2_pair_option f64_f64_x2_pair_option_clone(struct f64_f64_x2_pair_option x) {
    return x;
}
bool f64_f64_x2_pair_option_equal(struct f64_f64_x2_pair_option a, struct f64_f64_x2_pair_option b) {
    return a.some == b.some && (!a.some || f64_f64_x2_pair_equal(&a.value, &b.value));
}
int f64_f64_x2_pair_option_compare(struct f64_f64_x2_pair_option a, struct f64_f64_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_x2_pair_compare(&a.value, &b.value);
}
struct f64_x2_f64_pair f64_x2_f64_pair_clone(const struct f64_x2_f64_pair *x) {
    return *x;
}
bool f64_x2_f64_pair_equal(const struct f64_x2_f64_pair *a, const struct f64_x2_f64_pair *b) {
    return f64_x2_equal(&a->first, &b->first) && a->second == b->second;
}
int f64_x2_f64_pair_compare(const struct f64_x2_f64_pair *a, const struct f64_x2_f64_pair *b) {
    int order = f64_x2_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f64_x2_f64_pair_option f64_x2_f64_pair_option_clone(struct f64_x2_f64_pair_option x) {
    return x;
}
bool f64_x2_f64_pair_option_equal(struct f64_x2_f64_pair_option a, struct f64_x2_f64_pair_option b) {
    return a.some == b.some && (!a.some || f64_x2_f64_pair_equal(&a.value, &b.value));
}
int f64_x2_f64_pair_option_compare(struct f64_x2_f64_pair_option a, struct f64_x2_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x2_f64_pair_compare(&a.value, &b.value);
}
struct f64_x2_f64_f64_triple f64_x2_f64_f64_triple_clone(const struct f64_x2_f64_f64_triple *x) {
    return *x;
}
bool f64_x2_f64_f64_triple_equal(const struct f64_x2_f64_f64_triple *a, const struct f64_x2_f64_f64_triple *b) {
    return f64_x2_equal(&a->first, &b->first) && a->second == b->second && a->third == b->third;
}
int f64_x2_f64_f64_triple_compare(const struct f64_x2_f64_f64_triple *a, const struct f64_x2_f64_f64_triple *b) {
    int order = f64_x2_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct f64_x2_f64_f64_triple_option f64_x2_f64_f64_triple_option_clone(struct f64_x2_f64_f64_triple_option x) {
    return x;
}
bool f64_x2_f64_f64_triple_option_equal(struct f64_x2_f64_f64_triple_option a, struct f64_x2_f64_f64_triple_option b) {
    return a.some == b.some && (!a.some || f64_x2_f64_f64_triple_equal(&a.value, &b.value));
}
int f64_x2_f64_f64_triple_option_compare(struct f64_x2_f64_f64_triple_option a, struct f64_x2_f64_f64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x2_f64_f64_triple_compare(&a.value, &b.value);
}
struct u64_set u64_set_clone(struct u64_set x) {
    struct u64_set copy = COPY(x);
    return copy;
}
bool u64_set_equal(struct u64_set a, struct u64_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u64_set_compare(struct u64_set a, struct u64_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_x29 bool_x29_clone(const struct bool_x29 *x) {
    return *x;
}
bool bool_x29_equal(const struct bool_x29 *a, const struct bool_x29 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bool_x29_compare(const struct bool_x29 *a, const struct bool_x29 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_f64_f64_pair_map u64_f64_f64_pair_map_clone(struct u64_f64_f64_pair_map x) {
    struct u64_f64_f64_pair_map copy = COPY(x);
    return copy;
}
bool u64_f64_f64_pair_map_equal(struct u64_f64_f64_pair_map a, struct u64_f64_f64_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && f64_f64_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_f64_f64_pair_map_compare(struct u64_f64_f64_pair_map a, struct u64_f64_f64_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = f64_f64_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_bool_map u64_bool_map_clone(struct u64_bool_map x) {
    struct u64_bool_map copy = COPY(x);
    return copy;
}
bool u64_bool_map_equal(struct u64_bool_map a, struct u64_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u64_bool_map_compare(struct u64_bool_map a, struct u64_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_bool_pair_list u64_bool_pair_list_clone(struct u64_bool_pair_list x) {
    struct u64_bool_pair_list copy = COPY(x);
    return copy;
}
bool u64_bool_pair_list_equal(struct u64_bool_pair_list a, struct u64_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_bool_pair_list_compare(struct u64_bool_pair_list a, struct u64_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_bool_pair u64_bool_pair_clone(struct u64_bool_pair x) {
    return x;
}
bool u64_bool_pair_equal(struct u64_bool_pair a, struct u64_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_bool_pair_compare(struct u64_bool_pair a, struct u64_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_f64_x2_pair_list u64_f64_x2_pair_list_clone(struct u64_f64_x2_pair_list x) {
    struct u64_f64_x2_pair_list copy = COPY(x);
    return copy;
}
bool u64_f64_x2_pair_list_equal(struct u64_f64_x2_pair_list a, struct u64_f64_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_f64_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_f64_x2_pair_list_compare(struct u64_f64_x2_pair_list a, struct u64_f64_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_f64_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_f64_x2_pair u64_f64_x2_pair_clone(const struct u64_f64_x2_pair *x) {
    return *x;
}
bool u64_f64_x2_pair_equal(const struct u64_f64_x2_pair *a, const struct u64_f64_x2_pair *b) {
    return a->first == b->first && f64_x2_equal(&a->second, &b->second);
}
int u64_f64_x2_pair_compare(const struct u64_f64_x2_pair *a, const struct u64_f64_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f64_x2_compare(&a->second, &b->second);
}
struct u64_slice_map u64_slice_map_clone(struct u64_slice_map x) {
    struct u64_slice_map copy = COPY(x);
    return copy;
}
bool u64_slice_map_equal(struct u64_slice_map a, struct u64_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_slice_map_compare(struct u64_slice_map a, struct u64_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_f64_map slice_f64_map_clone(struct slice_f64_map x) {
    struct slice_f64_map copy = COPY(x);
    return copy;
}
bool slice_f64_map_equal(struct slice_f64_map a, struct slice_f64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_f64_map_compare(struct slice_f64_map a, struct slice_f64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_range_list u32_range_list_clone(struct u32_range_list x) {
    struct u32_range_list copy = COPY(x);
    return copy;
}
bool u32_range_list_equal(struct u32_range_list a, struct u32_range_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_range_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_range_list_compare(struct u32_range_list a, struct u32_range_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_range_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_f64_option_pair f64_f64_option_pair_clone(struct f64_f64_option_pair x) {
    return x;
}
bool f64_f64_option_pair_equal(struct f64_f64_option_pair a, struct f64_f64_option_pair b) {
    return a.first == b.first && f64_option_equal(a.second, b.second);
}
int f64_f64_option_pair_compare(struct f64_f64_option_pair a, struct f64_f64_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : f64_option_compare(a.second, b.second);
}
struct f64_option_f64_option_pair f64_option_f64_option_pair_clone(struct f64_option_f64_option_pair x) {
    return x;
}
bool f64_option_f64_option_pair_equal(struct f64_option_f64_option_pair a, struct f64_option_f64_option_pair b) {
    return f64_option_equal(a.first, b.first) && f64_option_equal(a.second, b.second);
}
int f64_option_f64_option_pair_compare(struct f64_option_f64_option_pair a, struct f64_option_f64_option_pair b) {
    int order = f64_option_compare(a.first, b.first);
    return order ? order : f64_option_compare(a.second, b.second);
}
struct f64_x2_list f64_x2_list_clone(struct f64_x2_list x) {
    struct f64_x2_list copy = COPY(x);
    return copy;
}
bool f64_x2_list_equal(struct f64_x2_list a, struct f64_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int f64_x2_list_compare(struct f64_x2_list a, struct f64_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_f64_f64_triple_x7 f64_f64_f64_triple_x7_clone(const struct f64_f64_f64_triple_x7 *x) {
    return *x;
}
bool f64_f64_f64_triple_x7_equal(const struct f64_f64_f64_triple_x7 *a, const struct f64_f64_f64_triple_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f64_f64_f64_triple_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int f64_f64_f64_triple_x7_compare(const struct f64_f64_f64_triple_x7 *a, const struct f64_f64_f64_triple_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f64_f64_f64_triple_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_f64_x2_pair_list u32_f64_x2_pair_list_clone(struct u32_f64_x2_pair_list x) {
    struct u32_f64_x2_pair_list copy = COPY(x);
    return copy;
}
bool u32_f64_x2_pair_list_equal(struct u32_f64_x2_pair_list a, struct u32_f64_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_f64_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_f64_x2_pair_list_compare(struct u32_f64_x2_pair_list a, struct u32_f64_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_f64_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f64_x2_pair u32_f64_x2_pair_clone(const struct u32_f64_x2_pair *x) {
    return *x;
}
bool u32_f64_x2_pair_equal(const struct u32_f64_x2_pair *a, const struct u32_f64_x2_pair *b) {
    return a->first == b->first && f64_x2_equal(&a->second, &b->second);
}
int u32_f64_x2_pair_compare(const struct u32_f64_x2_pair *a, const struct u32_f64_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f64_x2_compare(&a->second, &b->second);
}
struct u64_set_option u64_set_option_clone(struct u64_set_option x) {
    struct u64_set_option copy = x;
    if (copy.some) copy.value = u64_set_clone(copy.value);
    return copy;
}
bool u64_set_option_equal(struct u64_set_option a, struct u64_set_option b) {
    return a.some == b.some && (!a.some || u64_set_equal(a.value, b.value));
}
int u64_set_option_compare(struct u64_set_option a, struct u64_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_set_compare(a.value, b.value);
}
struct f64_x4_f64_x4_pair f64_x4_f64_x4_pair_clone(const struct f64_x4_f64_x4_pair *x) {
    return *x;
}
bool f64_x4_f64_x4_pair_equal(const struct f64_x4_f64_x4_pair *a, const struct f64_x4_f64_x4_pair *b) {
    return f64_x4_equal(&a->first, &b->first) && f64_x4_equal(&a->second, &b->second);
}
int f64_x4_f64_x4_pair_compare(const struct f64_x4_f64_x4_pair *a, const struct f64_x4_f64_x4_pair *b) {
    int order = f64_x4_compare(&a->first, &b->first);
    return order ? order : f64_x4_compare(&a->second, &b->second);
}
struct u64_u64_option_f64_triple_list u64_u64_option_f64_triple_list_clone(struct u64_u64_option_f64_triple_list x) {
    struct u64_u64_option_f64_triple_list copy = COPY(x);
    return copy;
}
bool u64_u64_option_f64_triple_list_equal(struct u64_u64_option_f64_triple_list a, struct u64_u64_option_f64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u64_option_f64_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u64_option_f64_triple_list_compare(struct u64_u64_option_f64_triple_list a, struct u64_u64_option_f64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u64_option_f64_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u64_option_f64_triple u64_u64_option_f64_triple_clone(struct u64_u64_option_f64_triple x) {
    return x;
}
bool u64_u64_option_f64_triple_equal(struct u64_u64_option_f64_triple a, struct u64_u64_option_f64_triple b) {
    return a.first == b.first && u64_option_equal(a.second, b.second) && a.third == b.third;
}
int u64_u64_option_f64_triple_compare(struct u64_u64_option_f64_triple a, struct u64_u64_option_f64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = u64_option_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u64_slice_pair_list u64_slice_pair_list_clone(struct u64_slice_pair_list x) {
    struct u64_slice_pair_list copy = COPY(x);
    return copy;
}
bool u64_slice_pair_list_equal(struct u64_slice_pair_list a, struct u64_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_slice_pair_list_compare(struct u64_slice_pair_list a, struct u64_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_slice_pair u64_slice_pair_clone(struct u64_slice_pair x) {
    return x;
}
bool u64_slice_pair_equal(struct u64_slice_pair a, struct u64_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int u64_slice_pair_compare(struct u64_slice_pair a, struct u64_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct size_bool_pair size_bool_pair_clone(struct size_bool_pair x) {
    return x;
}
bool size_bool_pair_equal(struct size_bool_pair a, struct size_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_bool_pair_compare(struct size_bool_pair a, struct size_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_option_slice_list_pair slice_option_slice_list_pair_clone(const struct slice_option_slice_list_pair *x) {
    struct slice_option_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool slice_option_slice_list_pair_equal(const struct slice_option_slice_list_pair *a, const struct slice_option_slice_list_pair *b) {
    return slice_option_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int slice_option_slice_list_pair_compare(const struct slice_option_slice_list_pair *a, const struct slice_option_slice_list_pair *b) {
    int order = slice_option_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct slice_option_list slice_option_list_clone(struct slice_option_list x) {
    struct slice_option_list copy = COPY(x);
    return copy;
}
bool slice_option_list_equal(struct slice_option_list a, struct slice_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_option_list_compare(struct slice_option_list a, struct slice_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_u32_map slice_slice_pair_u32_map_clone(struct slice_slice_pair_u32_map x) {
    struct slice_slice_pair_u32_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_u32_map_equal(struct slice_slice_pair_u32_map a, struct slice_slice_pair_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_slice_pair_u32_map_compare(struct slice_slice_pair_u32_map a, struct slice_slice_pair_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_slice_map slice_slice_pair_slice_map_clone(struct slice_slice_pair_slice_map x) {
    struct slice_slice_pair_slice_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_slice_map_equal(struct slice_slice_pair_slice_map a, struct slice_slice_pair_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_slice_map_compare(struct slice_slice_pair_slice_map a, struct slice_slice_pair_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_list_map slice_slice_list_map_clone(struct slice_slice_list_map x) {
    struct slice_slice_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_list_clone(item->value);
    }
    return copy;
}
bool slice_slice_list_map_equal(struct slice_slice_list_map a, struct slice_slice_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_list_map_compare(struct slice_slice_list_map a, struct slice_slice_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_x2_option u16_x2_option_clone(struct u16_x2_option x) {
    return x;
}
bool u16_x2_option_equal(struct u16_x2_option a, struct u16_x2_option b) {
    return a.some == b.some && (!a.some || u16_x2_equal(&a.value, &b.value));
}
int u16_x2_option_compare(struct u16_x2_option a, struct u16_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_x2_compare(&a.value, &b.value);
}
struct u32_slice_slice_pair_list_map u32_slice_slice_pair_list_map_clone(struct u32_slice_slice_pair_list_map x) {
    struct u32_slice_slice_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_pair_list_clone(item->value);
    }
    return copy;
}
bool u32_slice_slice_pair_list_map_equal(struct u32_slice_slice_pair_list_map a, struct u32_slice_slice_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_slice_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_slice_slice_pair_list_map_compare(struct u32_slice_slice_pair_list_map a, struct u32_slice_slice_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_slice_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_list_map_shared_map slice_slice_slice_list_map_shared_map_clone(struct slice_slice_slice_list_map_shared_map x) {
    struct slice_slice_slice_list_map_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool slice_slice_slice_list_map_shared_map_equal(struct slice_slice_slice_list_map_shared_map a, struct slice_slice_slice_list_map_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && slice_slice_list_map_equal((*a.at[i].value), (*b.at[i].value)))))) return false;
    return true;
}
int slice_slice_slice_list_map_shared_map_compare(struct slice_slice_slice_list_map_shared_map a, struct slice_slice_slice_list_map_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : slice_slice_list_map_compare((*a.at[i].value), (*b.at[i].value)));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_f64_f64_pair_option_pair slice_f64_f64_pair_option_pair_clone(const struct slice_f64_f64_pair_option_pair *x) {
    return *x;
}
bool slice_f64_f64_pair_option_pair_equal(const struct slice_f64_f64_pair_option_pair *a, const struct slice_f64_f64_pair_option_pair *b) {
    return slice_equal(a->first, b->first) && f64_f64_pair_option_equal(a->second, b->second);
}
int slice_f64_f64_pair_option_pair_compare(const struct slice_f64_f64_pair_option_pair *a, const struct slice_f64_f64_pair_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : f64_f64_pair_option_compare(a->second, b->second);
}
struct slice_f64_f64_pair_option_pair_option slice_f64_f64_pair_option_pair_option_clone(struct slice_f64_f64_pair_option_pair_option x) {
    return x;
}
bool slice_f64_f64_pair_option_pair_option_equal(struct slice_f64_f64_pair_option_pair_option a, struct slice_f64_f64_pair_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_f64_f64_pair_option_pair_equal(&a.value, &b.value));
}
int slice_f64_f64_pair_option_pair_option_compare(struct slice_f64_f64_pair_option_pair_option a, struct slice_f64_f64_pair_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f64_f64_pair_option_pair_compare(&a.value, &b.value);
}
struct size_list_list size_list_list_clone(struct size_list_list x) {
    struct size_list_list copy = COPY(x);
    EACH (item, copy) *item = size_list_clone((*item));
    return copy;
}
bool size_list_list_equal(struct size_list_list a, struct size_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_list_list_compare(struct size_list_list a, struct size_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x20 slice_x20_clone(const struct slice_x20 *x) {
    return *x;
}
bool slice_x20_equal(const struct slice_x20 *a, const struct slice_x20 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x20_compare(const struct slice_x20 *a, const struct slice_x20 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_map u32_u32_map_clone(struct u32_u32_map x) {
    struct u32_u32_map copy = COPY(x);
    return copy;
}
bool u32_u32_map_equal(struct u32_u32_map a, struct u32_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u32_map_compare(struct u32_u32_map a, struct u32_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_set_pair size_size_set_pair_clone(const struct size_size_set_pair *x) {
    struct size_size_set_pair copy = *x;
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool size_size_set_pair_equal(const struct size_size_set_pair *a, const struct size_size_set_pair *b) {
    return a->first == b->first && size_set_equal(a->second, b->second);
}
int size_size_set_pair_compare(const struct size_size_set_pair *a, const struct size_size_set_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct size_set_list size_set_list_clone(struct size_set_list x) {
    struct size_set_list copy = COPY(x);
    EACH (item, copy) *item = size_set_clone((*item));
    return copy;
}
bool size_set_list_equal(struct size_set_list a, struct size_set_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_set_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_set_list_compare(struct size_set_list a, struct size_set_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_set_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_bool_triple_list size_size_bool_triple_list_clone(struct size_size_bool_triple_list x) {
    struct size_size_bool_triple_list copy = COPY(x);
    return copy;
}
bool size_size_bool_triple_list_equal(struct size_size_bool_triple_list a, struct size_size_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_bool_triple_list_compare(struct size_size_bool_triple_list a, struct size_size_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_bool_triple size_size_bool_triple_clone(struct size_size_bool_triple x) {
    return x;
}
bool size_size_bool_triple_equal(struct size_size_bool_triple a, struct size_size_bool_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_size_bool_triple_compare(struct size_size_bool_triple a, struct size_size_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_bool_pair_option u32_bool_pair_option_clone(struct u32_bool_pair_option x) {
    return x;
}
bool u32_bool_pair_option_equal(struct u32_bool_pair_option a, struct u32_bool_pair_option b) {
    return a.some == b.some && (!a.some || u32_bool_pair_equal(a.value, b.value));
}
int u32_bool_pair_option_compare(struct u32_bool_pair_option a, struct u32_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_bool_pair_compare(a.value, b.value);
}
struct u32_u32_set_map u32_u32_set_map_clone(struct u32_u32_set_map x) {
    struct u32_u32_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_set_clone(item->value);
    }
    return copy;
}
bool u32_u32_set_map_equal(struct u32_u32_set_map a, struct u32_u32_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_set_map_compare(struct u32_u32_set_map a, struct u32_u32_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_map_option slice_slice_map_option_clone(struct slice_slice_map_option x) {
    struct slice_slice_map_option copy = x;
    if (copy.some) copy.value = slice_slice_map_clone(copy.value);
    return copy;
}
bool slice_slice_map_option_equal(struct slice_slice_map_option a, struct slice_slice_map_option b) {
    return a.some == b.some && (!a.some || slice_slice_map_equal(a.value, b.value));
}
int slice_slice_map_option_compare(struct slice_slice_map_option a, struct slice_slice_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_map_compare(a.value, b.value);
}
struct scalar_size_pair scalar_size_pair_clone(struct scalar_size_pair x) {
    return x;
}
bool scalar_size_pair_equal(struct scalar_size_pair a, struct scalar_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int scalar_size_pair_compare(struct scalar_size_pair a, struct scalar_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_size_slice_triple_list size_size_slice_triple_list_clone(struct size_size_slice_triple_list x) {
    struct size_size_slice_triple_list copy = COPY(x);
    return copy;
}
bool size_size_slice_triple_list_equal(struct size_size_slice_triple_list a, struct size_size_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_slice_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_slice_triple_list_compare(struct size_size_slice_triple_list a, struct size_size_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_slice_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_slice_triple size_size_slice_triple_clone(struct size_size_slice_triple x) {
    return x;
}
bool size_size_slice_triple_equal(struct size_size_slice_triple a, struct size_size_slice_triple b) {
    return a.first == b.first && a.second == b.second && slice_equal(a.third, b.third);
}
int size_size_slice_triple_compare(struct size_size_slice_triple a, struct size_size_slice_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_compare(a.third, b.third);
}
struct slice_slice_slice_option_triple slice_slice_slice_option_triple_clone(const struct slice_slice_slice_option_triple *x) {
    return *x;
}
bool slice_slice_slice_option_triple_equal(const struct slice_slice_slice_option_triple *a, const struct slice_slice_slice_option_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_option_equal(a->third, b->third);
}
int slice_slice_slice_option_triple_compare(const struct slice_slice_slice_option_triple *a, const struct slice_slice_slice_option_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct slice_bool_bool_pair_map slice_bool_bool_pair_map_clone(struct slice_bool_bool_pair_map x) {
    struct slice_bool_bool_pair_map copy = COPY(x);
    return copy;
}
bool slice_bool_bool_pair_map_equal(struct slice_bool_bool_pair_map a, struct slice_bool_bool_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && bool_bool_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_bool_bool_pair_map_compare(struct slice_bool_bool_pair_map a, struct slice_bool_bool_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = bool_bool_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_bool_pair bool_bool_pair_clone(struct bool_bool_pair x) {
    return x;
}
bool bool_bool_pair_equal(struct bool_bool_pair a, struct bool_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_bool_pair_compare(struct bool_bool_pair a, struct bool_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_bool_pair_x13 slice_bool_pair_x13_clone(const struct slice_bool_pair_x13 *x) {
    return *x;
}
bool slice_bool_pair_x13_equal(const struct slice_bool_pair_x13 *a, const struct slice_bool_pair_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_bool_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_bool_pair_x13_compare(const struct slice_bool_pair_x13 *a, const struct slice_bool_pair_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_bool_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_set_slice_set_pair slice_set_slice_set_pair_clone(const struct slice_set_slice_set_pair *x) {
    struct slice_set_slice_set_pair copy = *x;
    copy.first = slice_set_clone(copy.first);
    copy.second = slice_set_clone(copy.second);
    return copy;
}
bool slice_set_slice_set_pair_equal(const struct slice_set_slice_set_pair *a, const struct slice_set_slice_set_pair *b) {
    return slice_set_equal(a->first, b->first) && slice_set_equal(a->second, b->second);
}
int slice_set_slice_set_pair_compare(const struct slice_set_slice_set_pair *a, const struct slice_set_slice_set_pair *b) {
    int order = slice_set_compare(a->first, b->first);
    return order ? order : slice_set_compare(a->second, b->second);
}
struct slice_option_bool_pair_list slice_option_bool_pair_list_clone(struct slice_option_bool_pair_list x) {
    struct slice_option_bool_pair_list copy = COPY(x);
    return copy;
}
bool slice_option_bool_pair_list_equal(struct slice_option_bool_pair_list a, struct slice_option_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_option_bool_pair_list_compare(struct slice_option_bool_pair_list a, struct slice_option_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_bool_pair slice_option_bool_pair_clone(struct slice_option_bool_pair x) {
    return x;
}
bool slice_option_bool_pair_equal(struct slice_option_bool_pair a, struct slice_option_bool_pair b) {
    return slice_option_equal(a.first, b.first) && a.second == b.second;
}
int slice_option_bool_pair_compare(struct slice_option_bool_pair a, struct slice_option_bool_pair b) {
    int order = slice_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_x6 slice_x6_clone(const struct slice_x6 *x) {
    return *x;
}
bool slice_x6_equal(const struct slice_x6 *a, const struct slice_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x6_compare(const struct slice_x6 *a, const struct slice_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x5 slice_x5_clone(const struct slice_x5 *x) {
    return *x;
}
bool slice_x5_equal(const struct slice_x5 *a, const struct slice_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x5_compare(const struct slice_x5 *a, const struct slice_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x16 slice_x16_clone(const struct slice_x16 *x) {
    return *x;
}
bool slice_x16_equal(const struct slice_x16 *a, const struct slice_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x16_compare(const struct slice_x16 *a, const struct slice_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x13 slice_x13_clone(const struct slice_x13 *x) {
    return *x;
}
bool slice_x13_equal(const struct slice_x13 *a, const struct slice_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x13_compare(const struct slice_x13 *a, const struct slice_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_set_map slice_size_set_map_clone(struct slice_size_set_map x) {
    struct slice_size_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_set_clone(item->value);
    }
    return copy;
}
bool slice_size_set_map_equal(struct slice_size_set_map a, struct slice_size_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_set_map_compare(struct slice_size_set_map a, struct slice_size_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_u8_map_map slice_slice_u8_map_map_clone(struct slice_slice_u8_map_map x) {
    struct slice_slice_u8_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_u8_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_u8_map_map_equal(struct slice_slice_u8_map_map a, struct slice_slice_u8_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_u8_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_u8_map_map_compare(struct slice_slice_u8_map_map a, struct slice_slice_u8_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_u8_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u8_map slice_u8_map_clone(struct slice_u8_map x) {
    struct slice_u8_map copy = COPY(x);
    return copy;
}
bool slice_u8_map_equal(struct slice_u8_map a, struct slice_u8_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_u8_map_compare(struct slice_u8_map a, struct slice_u8_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_bool_pair_list bool_bool_pair_list_clone(struct bool_bool_pair_list x) {
    struct bool_bool_pair_list copy = COPY(x);
    return copy;
}
bool bool_bool_pair_list_equal(struct bool_bool_pair_list a, struct bool_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bool_bool_pair_list_compare(struct bool_bool_pair_list a, struct bool_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_u8_map slice_slice_pair_u8_map_clone(struct slice_slice_pair_u8_map x) {
    struct slice_slice_pair_u8_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_u8_map_equal(struct slice_slice_pair_u8_map a, struct slice_slice_pair_u8_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_slice_pair_u8_map_compare(struct slice_slice_pair_u8_map a, struct slice_slice_pair_u8_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_set slice_slice_pair_set_clone(struct slice_slice_pair_set x) {
    struct slice_slice_pair_set copy = COPY(x);
    return copy;
}
bool slice_slice_pair_set_equal(struct slice_slice_pair_set a, struct slice_slice_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_slice_pair_set_compare(struct slice_slice_pair_set a, struct slice_slice_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_slice_pair_list_map slice_size_slice_pair_list_map_clone(struct slice_size_slice_pair_list_map x) {
    struct slice_size_slice_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_slice_pair_list_clone(item->value);
    }
    return copy;
}
bool slice_size_slice_pair_list_map_equal(struct slice_size_slice_pair_list_map a, struct slice_size_slice_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_slice_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_slice_pair_list_map_compare(struct slice_size_slice_pair_list_map a, struct slice_size_slice_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_slice_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x4 slice_x4_clone(const struct slice_x4 *x) {
    return *x;
}
bool slice_x4_equal(const struct slice_x4 *a, const struct slice_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x4_compare(const struct slice_x4 *a, const struct slice_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_size_pair_map slice_size_size_pair_map_clone(struct slice_size_size_pair_map x) {
    struct slice_size_size_pair_map copy = COPY(x);
    return copy;
}
bool slice_size_size_pair_map_equal(struct slice_size_size_pair_map a, struct slice_size_size_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_size_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_size_pair_map_compare(struct slice_size_size_pair_map a, struct slice_size_size_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_size_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_option_slice_triple slice_slice_option_slice_triple_clone(const struct slice_slice_option_slice_triple *x) {
    return *x;
}
bool slice_slice_option_slice_triple_equal(const struct slice_slice_option_slice_triple *a, const struct slice_slice_option_slice_triple *b) {
    return slice_equal(a->first, b->first) && slice_option_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slice_slice_option_slice_triple_compare(const struct slice_slice_option_slice_triple *a, const struct slice_slice_option_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_option_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_slice_option_slice_triple_option slice_slice_option_slice_triple_option_clone(struct slice_slice_option_slice_triple_option x) {
    return x;
}
bool slice_slice_option_slice_triple_option_equal(struct slice_slice_option_slice_triple_option a, struct slice_slice_option_slice_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_option_slice_triple_equal(&a.value, &b.value));
}
int slice_slice_option_slice_triple_option_compare(struct slice_slice_option_slice_triple_option a, struct slice_slice_option_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_option_slice_triple_compare(&a.value, &b.value);
}
struct slice_x11 slice_x11_clone(const struct slice_x11 *x) {
    return *x;
}
bool slice_x11_equal(const struct slice_x11 *a, const struct slice_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x11_compare(const struct slice_x11 *a, const struct slice_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_pair slice_size_pair_clone(struct slice_size_pair x) {
    return x;
}
bool slice_size_pair_equal(struct slice_size_pair a, struct slice_size_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_size_pair_compare(struct slice_size_pair a, struct slice_size_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_slice_option_pair_option slice_slice_option_pair_option_clone(struct slice_slice_option_pair_option x) {
    return x;
}
bool slice_slice_option_pair_option_equal(struct slice_slice_option_pair_option a, struct slice_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_slice_option_pair_equal(&a.value, &b.value));
}
int slice_slice_option_pair_option_compare(struct slice_slice_option_pair_option a, struct slice_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_option_pair_compare(&a.value, &b.value);
}
struct u32_u32_u32_u32_tuple u32_u32_u32_u32_tuple_clone(struct u32_u32_u32_u32_tuple x) {
    return x;
}
bool u32_u32_u32_u32_tuple_equal(struct u32_u32_u32_u32_tuple a, struct u32_u32_u32_u32_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int u32_u32_u32_u32_tuple_compare(struct u32_u32_u32_u32_tuple a, struct u32_u32_u32_u32_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct scalar_scalar_pair scalar_scalar_pair_clone(struct scalar_scalar_pair x) {
    return x;
}
bool scalar_scalar_pair_equal(struct scalar_scalar_pair a, struct scalar_scalar_pair b) {
    return a.first == b.first && a.second == b.second;
}
int scalar_scalar_pair_compare(struct scalar_scalar_pair a, struct scalar_scalar_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_size_pair_option slice_size_pair_option_clone(struct slice_size_pair_option x) {
    return x;
}
bool slice_size_pair_option_equal(struct slice_size_pair_option a, struct slice_size_pair_option b) {
    return a.some == b.some && (!a.some || slice_size_pair_equal(a.value, b.value));
}
int slice_size_pair_option_compare(struct slice_size_pair_option a, struct slice_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_size_pair_compare(a.value, b.value);
}
struct u8_x24 u8_x24_clone(const struct u8_x24 *x) {
    return *x;
}
bool u8_x24_equal(const struct u8_x24 *a, const struct u8_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x24_compare(const struct u8_x24 *a, const struct u8_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_slice_slice_map_pair slice_slice_slice_map_pair_clone(const struct slice_slice_slice_map_pair *x) {
    struct slice_slice_slice_map_pair copy = *x;
    copy.second = slice_slice_map_clone(copy.second);
    return copy;
}
bool slice_slice_slice_map_pair_equal(const struct slice_slice_slice_map_pair *a, const struct slice_slice_slice_map_pair *b) {
    return slice_equal(a->first, b->first) && slice_slice_map_equal(a->second, b->second);
}
int slice_slice_slice_map_pair_compare(const struct slice_slice_slice_map_pair *a, const struct slice_slice_slice_map_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_slice_map_compare(a->second, b->second);
}
struct slice_list_list slice_list_list_clone(struct slice_list_list x) {
    struct slice_list_list copy = COPY(x);
    EACH (item, copy) *item = slice_list_clone((*item));
    return copy;
}
bool slice_list_list_equal(struct slice_list_list a, struct slice_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_list_list_compare(struct slice_list_list a, struct slice_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_set slice_list_set_clone(struct slice_list_set x) {
    struct slice_list_set copy = COPY(x);
    EACH (item, copy) *item = slice_list_clone((*item));
    return copy;
}
bool slice_list_set_equal(struct slice_list_set a, struct slice_list_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_list_set_compare(struct slice_list_set a, struct slice_list_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u16_option_pair slice_u16_option_pair_clone(struct slice_u16_option_pair x) {
    return x;
}
bool slice_u16_option_pair_equal(struct slice_u16_option_pair a, struct slice_u16_option_pair b) {
    return slice_equal(a.first, b.first) && u16_option_equal(a.second, b.second);
}
int slice_u16_option_pair_compare(struct slice_u16_option_pair a, struct slice_u16_option_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : u16_option_compare(a.second, b.second);
}
struct size_x16 size_x16_clone(const struct size_x16 *x) {
    return *x;
}
bool size_x16_equal(const struct size_x16 *a, const struct size_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x16_compare(const struct size_x16 *a, const struct size_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_list_size_option_size_option_triple slice_list_size_option_size_option_triple_clone(const struct slice_list_size_option_size_option_triple *x) {
    struct slice_list_size_option_size_option_triple copy = *x;
    copy.first = slice_list_clone(copy.first);
    return copy;
}
bool slice_list_size_option_size_option_triple_equal(const struct slice_list_size_option_size_option_triple *a, const struct slice_list_size_option_size_option_triple *b) {
    return slice_list_equal(a->first, b->first) && size_option_equal(a->second, b->second) && size_option_equal(a->third, b->third);
}
int slice_list_size_option_size_option_triple_compare(const struct slice_list_size_option_size_option_triple *a, const struct slice_list_size_option_size_option_triple *b) {
    int order = slice_list_compare(a->first, b->first);
    if (!order) order = size_option_compare(a->second, b->second);
    return order ? order : size_option_compare(a->third, b->third);
}
struct slice_list_size_option_size_option_triple_option slice_list_size_option_size_option_triple_option_clone(struct slice_list_size_option_size_option_triple_option x) {
    struct slice_list_size_option_size_option_triple_option copy = x;
    if (copy.some) copy.value = slice_list_size_option_size_option_triple_clone(&copy.value);
    return copy;
}
bool slice_list_size_option_size_option_triple_option_equal(struct slice_list_size_option_size_option_triple_option a, struct slice_list_size_option_size_option_triple_option b) {
    return a.some == b.some && (!a.some || slice_list_size_option_size_option_triple_equal(&a.value, &b.value));
}
int slice_list_size_option_size_option_triple_option_compare(struct slice_list_size_option_size_option_triple_option a, struct slice_list_size_option_size_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_size_option_size_option_triple_compare(&a.value, &b.value);
}
struct slice_list_slice_pair slice_list_slice_pair_clone(const struct slice_list_slice_pair *x) {
    struct slice_list_slice_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    return copy;
}
bool slice_list_slice_pair_equal(const struct slice_list_slice_pair *a, const struct slice_list_slice_pair *b) {
    return slice_list_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int slice_list_slice_pair_compare(const struct slice_list_slice_pair *a, const struct slice_list_slice_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct slice_slice_x3_pair_list slice_slice_x3_pair_list_clone(struct slice_slice_x3_pair_list x) {
    struct slice_slice_x3_pair_list copy = COPY(x);
    return copy;
}
bool slice_slice_x3_pair_list_equal(struct slice_slice_x3_pair_list a, struct slice_slice_x3_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_x3_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_x3_pair_list_compare(struct slice_slice_x3_pair_list a, struct slice_slice_x3_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_x3_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_x3_pair slice_slice_x3_pair_clone(const struct slice_slice_x3_pair *x) {
    return *x;
}
bool slice_slice_x3_pair_equal(const struct slice_slice_x3_pair *a, const struct slice_slice_x3_pair *b) {
    return slice_equal(a->first, b->first) && slice_x3_equal(&a->second, &b->second);
}
int slice_slice_x3_pair_compare(const struct slice_slice_x3_pair *a, const struct slice_slice_x3_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_x3_compare(&a->second, &b->second);
}
struct i64_i64_i64_triple i64_i64_i64_triple_clone(struct i64_i64_i64_triple x) {
    return x;
}
bool i64_i64_i64_triple_equal(struct i64_i64_i64_triple a, struct i64_i64_i64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int i64_i64_i64_triple_compare(struct i64_i64_i64_triple a, struct i64_i64_i64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct i64_i64_i64_triple_option i64_i64_i64_triple_option_clone(struct i64_i64_i64_triple_option x) {
    return x;
}
bool i64_i64_i64_triple_option_equal(struct i64_i64_i64_triple_option a, struct i64_i64_i64_triple_option b) {
    return a.some == b.some && (!a.some || i64_i64_i64_triple_equal(a.value, b.value));
}
int i64_i64_i64_triple_option_compare(struct i64_i64_i64_triple_option a, struct i64_i64_i64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i64_i64_i64_triple_compare(a.value, b.value);
}
struct i64_option i64_option_clone(struct i64_option x) {
    return x;
}
bool i64_option_equal(struct i64_option a, struct i64_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int i64_option_compare(struct i64_option a, struct i64_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scalar_list scalar_list_clone(struct scalar_list x) {
    struct scalar_list copy = COPY(x);
    return copy;
}
bool scalar_list_equal(struct scalar_list a, struct scalar_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int scalar_list_compare(struct scalar_list a, struct scalar_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_x3 u64_x3_clone(const struct u64_x3 *x) {
    return *x;
}
bool u64_x3_equal(const struct u64_x3 *a, const struct u64_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x3_compare(const struct u64_x3 *a, const struct u64_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u16_pair_option u32_u16_pair_option_clone(struct u32_u16_pair_option x) {
    return x;
}
bool u32_u16_pair_option_equal(struct u32_u16_pair_option a, struct u32_u16_pair_option b) {
    return a.some == b.some && (!a.some || u32_u16_pair_equal(a.value, b.value));
}
int u32_u16_pair_option_compare(struct u32_u16_pair_option a, struct u32_u16_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u16_pair_compare(a.value, b.value);
}
struct slice_x10 slice_x10_clone(const struct slice_x10 *x) {
    return *x;
}
bool slice_x10_equal(const struct slice_x10 *a, const struct slice_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x10_compare(const struct slice_x10 *a, const struct slice_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scalar_option scalar_option_clone(struct scalar_option x) {
    return x;
}
bool scalar_option_equal(struct scalar_option a, struct scalar_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scalar_option_compare(struct scalar_option a, struct scalar_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct size_x79 size_x79_clone(const struct size_x79 *x) {
    return *x;
}
bool size_x79_equal(const struct size_x79 *a, const struct size_x79 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x79_compare(const struct size_x79 *a, const struct size_x79 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_bool_pair_option size_bool_pair_option_clone(struct size_bool_pair_option x) {
    return x;
}
bool size_bool_pair_option_equal(struct size_bool_pair_option a, struct size_bool_pair_option b) {
    return a.some == b.some && (!a.some || size_bool_pair_equal(a.value, b.value));
}
int size_bool_pair_option_compare(struct size_bool_pair_option a, struct size_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_bool_pair_compare(a.value, b.value);
}
struct u32_x8 u32_x8_clone(const struct u32_x8 *x) {
    return *x;
}
bool u32_x8_equal(const struct u32_x8 *a, const struct u32_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x8_compare(const struct u32_x8 *a, const struct u32_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_pair_list slice_size_pair_list_clone(struct slice_size_pair_list x) {
    struct slice_size_pair_list copy = COPY(x);
    return copy;
}
bool slice_size_pair_list_equal(struct slice_size_pair_list a, struct slice_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_size_pair_list_compare(struct slice_size_pair_list a, struct slice_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_pair_list size_u32_pair_list_clone(struct size_u32_pair_list x) {
    struct size_u32_pair_list copy = COPY(x);
    return copy;
}
bool size_u32_pair_list_equal(struct size_u32_pair_list a, struct size_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_u32_pair_list_compare(struct size_u32_pair_list a, struct size_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_pair size_u32_pair_clone(struct size_u32_pair x) {
    return x;
}
bool size_u32_pair_equal(struct size_u32_pair a, struct size_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_u32_pair_compare(struct size_u32_pair a, struct size_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_bool_f64_option_triple_list u32_bool_f64_option_triple_list_clone(struct u32_bool_f64_option_triple_list x) {
    struct u32_bool_f64_option_triple_list copy = COPY(x);
    return copy;
}
bool u32_bool_f64_option_triple_list_equal(struct u32_bool_f64_option_triple_list a, struct u32_bool_f64_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bool_f64_option_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_bool_f64_option_triple_list_compare(struct u32_bool_f64_option_triple_list a, struct u32_bool_f64_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bool_f64_option_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_bool_f64_option_triple u32_bool_f64_option_triple_clone(struct u32_bool_f64_option_triple x) {
    return x;
}
bool u32_bool_f64_option_triple_equal(struct u32_bool_f64_option_triple a, struct u32_bool_f64_option_triple b) {
    return a.first == b.first && a.second == b.second && f64_option_equal(a.third, b.third);
}
int u32_bool_f64_option_triple_compare(struct u32_bool_f64_option_triple a, struct u32_bool_f64_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : f64_option_compare(a.third, b.third);
}
struct slice_u8_list_pair_list slice_u8_list_pair_list_clone(struct slice_u8_list_pair_list x) {
    struct slice_u8_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_u8_list_pair_clone(item);
    return copy;
}
bool slice_u8_list_pair_list_equal(struct slice_u8_list_pair_list a, struct slice_u8_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_u8_list_pair_list_compare(struct slice_u8_list_pair_list a, struct slice_u8_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u8_list_pair slice_u8_list_pair_clone(const struct slice_u8_list_pair *x) {
    struct slice_u8_list_pair copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool slice_u8_list_pair_equal(const struct slice_u8_list_pair *a, const struct slice_u8_list_pair *b) {
    return slice_equal(a->first, b->first) && u8_list_equal(a->second, b->second);
}
int slice_u8_list_pair_compare(const struct slice_u8_list_pair *a, const struct slice_u8_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct u32_u32_option_u32_option_pair_map u32_u32_option_u32_option_pair_map_clone(struct u32_u32_option_u32_option_pair_map x) {
    struct u32_u32_option_u32_option_pair_map copy = COPY(x);
    return copy;
}
bool u32_u32_option_u32_option_pair_map_equal(struct u32_u32_option_u32_option_pair_map a, struct u32_u32_option_u32_option_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_option_u32_option_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_option_u32_option_pair_map_compare(struct u32_u32_option_u32_option_pair_map a, struct u32_u32_option_u32_option_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_option_u32_option_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_x79 u8_list_x79_clone(const struct u8_list_x79 *x) {
    struct u8_list_x79 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u8_list_clone(copy.at[i]);
    return copy;
}
bool u8_list_x79_equal(const struct u8_list_x79 *a, const struct u8_list_x79 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u8_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u8_list_x79_compare(const struct u8_list_x79 *a, const struct u8_list_x79 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u8_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_x3 bool_x3_clone(const struct bool_x3 *x) {
    return *x;
}
bool bool_x3_equal(const struct bool_x3 *a, const struct bool_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bool_x3_compare(const struct bool_x3 *a, const struct bool_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_option_x3 u32_option_x3_clone(const struct u32_option_x3 *x) {
    return *x;
}
bool u32_option_x3_equal(const struct u32_option_x3 *a, const struct u32_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_option_x3_compare(const struct u32_option_x3 *a, const struct u32_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_list_pair u32_u32_list_pair_clone(const struct u32_u32_list_pair *x) {
    struct u32_u32_list_pair copy = *x;
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool u32_u32_list_pair_equal(const struct u32_u32_list_pair *a, const struct u32_u32_list_pair *b) {
    return a->first == b->first && u32_list_equal(a->second, b->second);
}
int u32_u32_list_pair_compare(const struct u32_u32_list_pair *a, const struct u32_u32_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct slice_size_pair_x82 slice_size_pair_x82_clone(const struct slice_size_pair_x82 *x) {
    return *x;
}
bool slice_size_pair_x82_equal(const struct slice_size_pair_x82 *a, const struct slice_size_pair_x82 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_size_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_size_pair_x82_compare(const struct slice_size_pair_x82 *a, const struct slice_size_pair_x82 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_size_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_x512 u64_x512_clone(const struct u64_x512 *x) {
    return *x;
}
bool u64_x512_equal(const struct u64_x512 *a, const struct u64_x512 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x512_compare(const struct u64_x512 *a, const struct u64_x512 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_list_u32_option_option_pair u8_list_u32_option_option_pair_clone(const struct u8_list_u32_option_option_pair *x) {
    struct u8_list_u32_option_option_pair copy = *x;
    copy.first = u8_list_clone(copy.first);
    return copy;
}
bool u8_list_u32_option_option_pair_equal(const struct u8_list_u32_option_option_pair *a, const struct u8_list_u32_option_option_pair *b) {
    return u8_list_equal(a->first, b->first) && u32_option_option_equal(a->second, b->second);
}
int u8_list_u32_option_option_pair_compare(const struct u8_list_u32_option_option_pair *a, const struct u8_list_u32_option_option_pair *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : u32_option_option_compare(a->second, b->second);
}
struct slice_size_list_map slice_size_list_map_clone(struct slice_size_list_map x) {
    struct slice_size_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_list_clone(item->value);
    }
    return copy;
}
bool slice_size_list_map_equal(struct slice_size_list_map a, struct slice_size_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_list_map_compare(struct slice_size_list_map a, struct slice_size_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_pair u32_slice_pair_clone(struct u32_slice_pair x) {
    return x;
}
bool u32_slice_pair_equal(struct u32_slice_pair a, struct u32_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int u32_slice_pair_compare(struct u32_slice_pair a, struct u32_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_size_slice_size_map_shared_pair_map slice_size_slice_size_map_shared_pair_map_clone(struct slice_size_slice_size_map_shared_pair_map x) {
    struct slice_size_slice_size_map_shared_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_slice_size_map_shared_pair_clone(item->value);
    }
    return copy;
}
bool slice_size_slice_size_map_shared_pair_map_equal(struct slice_size_slice_size_map_shared_pair_map a, struct slice_size_slice_size_map_shared_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_slice_size_map_shared_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_slice_size_map_shared_pair_map_compare(struct slice_size_slice_size_map_shared_pair_map a, struct slice_size_slice_size_map_shared_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_slice_size_map_shared_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_size_map_shared_pair size_slice_size_map_shared_pair_clone(struct size_slice_size_map_shared_pair x) {
    struct size_slice_size_map_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool size_slice_size_map_shared_pair_equal(struct size_slice_size_map_shared_pair a, struct size_slice_size_map_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && slice_size_map_equal((*a.second), (*b.second))));
}
int size_slice_size_map_shared_pair_compare(struct size_slice_size_map_shared_pair a, struct size_slice_size_map_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : slice_size_map_compare((*a.second), (*b.second)));
}
struct slice_slice_slice_map_map slice_slice_slice_map_map_clone(struct slice_slice_slice_map_map x) {
    struct slice_slice_slice_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_slice_map_map_equal(struct slice_slice_slice_map_map a, struct slice_slice_slice_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_slice_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_slice_map_map_compare(struct slice_slice_slice_map_map a, struct slice_slice_slice_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_slice_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x2 slice_x2_clone(const struct slice_x2 *x) {
    return *x;
}
bool slice_x2_equal(const struct slice_x2 *a, const struct slice_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x2_compare(const struct slice_x2 *a, const struct slice_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_map_bool_pair slice_size_map_bool_pair_clone(const struct slice_size_map_bool_pair *x) {
    struct slice_size_map_bool_pair copy = *x;
    copy.first = slice_size_map_clone(copy.first);
    return copy;
}
bool slice_size_map_bool_pair_equal(const struct slice_size_map_bool_pair *a, const struct slice_size_map_bool_pair *b) {
    return slice_size_map_equal(a->first, b->first) && a->second == b->second;
}
int slice_size_map_bool_pair_compare(const struct slice_size_map_bool_pair *a, const struct slice_size_map_bool_pair *b) {
    int order = slice_size_map_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct slice_slice_option_list_map slice_slice_option_list_map_clone(struct slice_slice_option_list_map x) {
    struct slice_slice_option_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_option_list_clone(item->value);
    }
    return copy;
}
bool slice_slice_option_list_map_equal(struct slice_slice_option_list_map a, struct slice_slice_option_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_option_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_option_list_map_compare(struct slice_slice_option_list_map a, struct slice_slice_option_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_option_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_list_slice_list_pair slice_slice_pair_list_slice_list_pair_clone(const struct slice_slice_pair_list_slice_list_pair *x) {
    struct slice_slice_pair_list_slice_list_pair copy = *x;
    copy.first = slice_slice_pair_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool slice_slice_pair_list_slice_list_pair_equal(const struct slice_slice_pair_list_slice_list_pair *a, const struct slice_slice_pair_list_slice_list_pair *b) {
    return slice_slice_pair_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int slice_slice_pair_list_slice_list_pair_compare(const struct slice_slice_pair_list_slice_list_pair *a, const struct slice_slice_pair_list_slice_list_pair *b) {
    int order = slice_slice_pair_list_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct size_u64_pair_u32_size_pair_map size_u64_pair_u32_size_pair_map_clone(struct size_u64_pair_u32_size_pair_map x) {
    struct size_u64_pair_u32_size_pair_map copy = COPY(x);
    return copy;
}
bool size_u64_pair_u32_size_pair_map_equal(struct size_u64_pair_u32_size_pair_map a, struct size_u64_pair_u32_size_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u64_pair_equal(a.at[i].key, b.at[i].key) && u32_size_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_u64_pair_u32_size_pair_map_compare(struct size_u64_pair_u32_size_pair_map a, struct size_u64_pair_u32_size_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u64_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_size_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u64_pair size_u64_pair_clone(struct size_u64_pair x) {
    return x;
}
bool size_u64_pair_equal(struct size_u64_pair a, struct size_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_u64_pair_compare(struct size_u64_pair a, struct size_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_x99 slice_x99_clone(const struct slice_x99 *x) {
    return *x;
}
bool slice_x99_equal(const struct slice_x99 *a, const struct slice_x99 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x99_compare(const struct slice_x99 *a, const struct slice_x99 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_range_option size_range_option_clone(struct size_range_option x) {
    return x;
}
bool size_range_option_equal(struct size_range_option a, struct size_range_option b) {
    return a.some == b.some && (!a.some || size_range_equal(a.value, b.value));
}
int size_range_option_compare(struct size_range_option a, struct size_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_range_compare(a.value, b.value);
}
struct slice_slice_slice_triple_list slice_slice_slice_triple_list_clone(struct slice_slice_slice_triple_list x) {
    struct slice_slice_slice_triple_list copy = COPY(x);
    return copy;
}
bool slice_slice_slice_triple_list_equal(struct slice_slice_slice_triple_list a, struct slice_slice_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_slice_triple_list_compare(struct slice_slice_slice_triple_list a, struct slice_slice_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_triple slice_slice_slice_triple_clone(const struct slice_slice_slice_triple *x) {
    return *x;
}
bool slice_slice_slice_triple_equal(const struct slice_slice_slice_triple *a, const struct slice_slice_slice_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slice_slice_slice_triple_compare(const struct slice_slice_slice_triple *a, const struct slice_slice_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_bool_pair_option slice_bool_pair_option_clone(struct slice_bool_pair_option x) {
    return x;
}
bool slice_bool_pair_option_equal(struct slice_bool_pair_option a, struct slice_bool_pair_option b) {
    return a.some == b.some && (!a.some || slice_bool_pair_equal(a.value, b.value));
}
int slice_bool_pair_option_compare(struct slice_bool_pair_option a, struct slice_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_bool_pair_compare(a.value, b.value);
}
struct size_slice_pair_list_list size_slice_pair_list_list_clone(struct size_slice_pair_list_list x) {
    struct size_slice_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = size_slice_pair_list_clone((*item));
    return copy;
}
bool size_slice_pair_list_list_equal(struct size_slice_pair_list_list a, struct size_slice_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_slice_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_slice_pair_list_list_compare(struct size_slice_pair_list_list a, struct size_slice_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_slice_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_bool_bool_triple bool_bool_bool_triple_clone(struct bool_bool_bool_triple x) {
    return x;
}
bool bool_bool_bool_triple_equal(struct bool_bool_bool_triple a, struct bool_bool_bool_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int bool_bool_bool_triple_compare(struct bool_bool_bool_triple a, struct bool_bool_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_set_list slice_set_list_clone(struct slice_set_list x) {
    struct slice_set_list copy = COPY(x);
    EACH (item, copy) *item = slice_set_clone((*item));
    return copy;
}
bool slice_set_list_equal(struct slice_set_list a, struct slice_set_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_set_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_set_list_compare(struct slice_set_list a, struct slice_set_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_set_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bool_pair_bool_map slice_bool_pair_bool_map_clone(struct slice_bool_pair_bool_map x) {
    struct slice_bool_pair_bool_map copy = COPY(x);
    return copy;
}
bool slice_bool_pair_bool_map_equal(struct slice_bool_pair_bool_map a, struct slice_bool_pair_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_bool_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_bool_pair_bool_map_compare(struct slice_bool_pair_bool_map a, struct slice_bool_pair_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_set_map slice_slice_set_map_clone(struct slice_slice_set_map x) {
    struct slice_slice_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_set_clone(item->value);
    }
    return copy;
}
bool slice_slice_set_map_equal(struct slice_slice_set_map a, struct slice_slice_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_set_map_compare(struct slice_slice_set_map a, struct slice_slice_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_slice_list_pair slice_list_slice_list_pair_clone(const struct slice_list_slice_list_pair *x) {
    struct slice_list_slice_list_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool slice_list_slice_list_pair_equal(const struct slice_list_slice_list_pair *a, const struct slice_list_slice_list_pair *b) {
    return slice_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int slice_list_slice_list_pair_compare(const struct slice_list_slice_list_pair *a, const struct slice_list_slice_list_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct slice_slice_slice_list_map_map slice_slice_slice_list_map_map_clone(struct slice_slice_slice_list_map_map x) {
    struct slice_slice_slice_list_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_list_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_slice_list_map_map_equal(struct slice_slice_slice_list_map_map a, struct slice_slice_slice_list_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_slice_list_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_slice_list_map_map_compare(struct slice_slice_slice_list_map_map a, struct slice_slice_slice_list_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_slice_list_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_list_list size_option_list_list_clone(struct size_option_list_list x) {
    struct size_option_list_list copy = COPY(x);
    EACH (item, copy) *item = size_option_list_clone((*item));
    return copy;
}
bool size_option_list_list_equal(struct size_option_list_list a, struct size_option_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_option_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_option_list_list_compare(struct size_option_list_list a, struct size_option_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_option_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_map_list slice_size_map_list_clone(struct slice_size_map_list x) {
    struct slice_size_map_list copy = COPY(x);
    EACH (item, copy) *item = slice_size_map_clone((*item));
    return copy;
}
bool slice_size_map_list_equal(struct slice_size_map_list a, struct slice_size_map_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_map_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_size_map_list_compare(struct slice_size_map_list a, struct slice_size_map_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_map_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_bool_triple slice_slice_bool_triple_clone(const struct slice_slice_bool_triple *x) {
    return *x;
}
bool slice_slice_bool_triple_equal(const struct slice_slice_bool_triple *a, const struct slice_slice_bool_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third;
}
int slice_slice_bool_triple_compare(const struct slice_slice_bool_triple *a, const struct slice_slice_bool_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_slice_bool_triple_option slice_slice_bool_triple_option_clone(struct slice_slice_bool_triple_option x) {
    return x;
}
bool slice_slice_bool_triple_option_equal(struct slice_slice_bool_triple_option a, struct slice_slice_bool_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_bool_triple_equal(&a.value, &b.value));
}
int slice_slice_bool_triple_option_compare(struct slice_slice_bool_triple_option a, struct slice_slice_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_bool_triple_compare(&a.value, &b.value);
}
struct f32_option_x4 f32_option_x4_clone(const struct f32_option_x4 *x) {
    return *x;
}
bool f32_option_x4_equal(const struct f32_option_x4 *a, const struct f32_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int f32_option_x4_compare(const struct f32_option_x4 *a, const struct f32_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f32_list_pair_list slice_f32_list_pair_list_clone(struct slice_f32_list_pair_list x) {
    struct slice_f32_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_f32_list_pair_clone(item);
    return copy;
}
bool slice_f32_list_pair_list_equal(struct slice_f32_list_pair_list a, struct slice_f32_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_f32_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_f32_list_pair_list_compare(struct slice_f32_list_pair_list a, struct slice_f32_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_f32_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_f32_list_pair slice_f32_list_pair_clone(const struct slice_f32_list_pair *x) {
    struct slice_f32_list_pair copy = *x;
    copy.second = f32_list_clone(copy.second);
    return copy;
}
bool slice_f32_list_pair_equal(const struct slice_f32_list_pair *a, const struct slice_f32_list_pair *b) {
    return slice_equal(a->first, b->first) && f32_list_equal(a->second, b->second);
}
int slice_f32_list_pair_compare(const struct slice_f32_list_pair *a, const struct slice_f32_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : f32_list_compare(a->second, b->second);
}
struct f32_f32_pair_x2 f32_f32_pair_x2_clone(const struct f32_f32_pair_x2 *x) {
    return *x;
}
bool f32_f32_pair_x2_equal(const struct f32_f32_pair_x2 *a, const struct f32_f32_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_f32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int f32_f32_pair_x2_compare(const struct f32_f32_pair_x2 *a, const struct f32_f32_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_f32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_f32_pair_x2_option f32_f32_pair_x2_option_clone(struct f32_f32_pair_x2_option x) {
    return x;
}
bool f32_f32_pair_x2_option_equal(struct f32_f32_pair_x2_option a, struct f32_f32_pair_x2_option b) {
    return a.some == b.some && (!a.some || f32_f32_pair_x2_equal(&a.value, &b.value));
}
int f32_f32_pair_x2_option_compare(struct f32_f32_pair_x2_option a, struct f32_f32_pair_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_pair_x2_compare(&a.value, &b.value);
}
struct u64_x5 u64_x5_clone(const struct u64_x5 *x) {
    return *x;
}
bool u64_x5_equal(const struct u64_x5 *a, const struct u64_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u64_x5_compare(const struct u64_x5 *a, const struct u64_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_option_slice_option_pair slice_option_slice_option_pair_clone(const struct slice_option_slice_option_pair *x) {
    return *x;
}
bool slice_option_slice_option_pair_equal(const struct slice_option_slice_option_pair *a, const struct slice_option_slice_option_pair *b) {
    return slice_option_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int slice_option_slice_option_pair_compare(const struct slice_option_slice_option_pair *a, const struct slice_option_slice_option_pair *b) {
    int order = slice_option_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct u32_slice_pair_option u32_slice_pair_option_clone(struct u32_slice_pair_option x) {
    return x;
}
bool u32_slice_pair_option_equal(struct u32_slice_pair_option a, struct u32_slice_pair_option b) {
    return a.some == b.some && (!a.some || u32_slice_pair_equal(a.value, b.value));
}
int u32_slice_pair_option_compare(struct u32_slice_pair_option a, struct u32_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_slice_pair_compare(a.value, b.value);
}
struct u16_x64 u16_x64_clone(const struct u16_x64 *x) {
    return *x;
}
bool u16_x64_equal(const struct u16_x64 *a, const struct u16_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x64_compare(const struct u16_x64 *a, const struct u16_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_x248 u16_x248_clone(const struct u16_x248 *x) {
    return *x;
}
bool u16_x248_equal(const struct u16_x248 *a, const struct u16_x248 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x248_compare(const struct u16_x248 *a, const struct u16_x248 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x3_f32_pair f32_x3_f32_pair_clone(const struct f32_x3_f32_pair *x) {
    return *x;
}
bool f32_x3_f32_pair_equal(const struct f32_x3_f32_pair *a, const struct f32_x3_f32_pair *b) {
    return f32_x3_equal(&a->first, &b->first) && a->second == b->second;
}
int f32_x3_f32_pair_compare(const struct f32_x3_f32_pair *a, const struct f32_x3_f32_pair *b) {
    int order = f32_x3_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f32_x3_f32_pair_option f32_x3_f32_pair_option_clone(struct f32_x3_f32_pair_option x) {
    return x;
}
bool f32_x3_f32_pair_option_equal(struct f32_x3_f32_pair_option a, struct f32_x3_f32_pair_option b) {
    return a.some == b.some && (!a.some || f32_x3_f32_pair_equal(&a.value, &b.value));
}
int f32_x3_f32_pair_option_compare(struct f32_x3_f32_pair_option a, struct f32_x3_f32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x3_f32_pair_compare(&a.value, &b.value);
}
struct i16_x4_option i16_x4_option_clone(struct i16_x4_option x) {
    return x;
}
bool i16_x4_option_equal(struct i16_x4_option a, struct i16_x4_option b) {
    return a.some == b.some && (!a.some || i16_x4_equal(&a.value, &b.value));
}
int i16_x4_option_compare(struct i16_x4_option a, struct i16_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i16_x4_compare(&a.value, &b.value);
}
struct u16_x4_option u16_x4_option_clone(struct u16_x4_option x) {
    return x;
}
bool u16_x4_option_equal(struct u16_x4_option a, struct u16_x4_option b) {
    return a.some == b.some && (!a.some || u16_x4_equal(&a.value, &b.value));
}
int u16_x4_option_compare(struct u16_x4_option a, struct u16_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_x4_compare(&a.value, &b.value);
}
struct slice_list_slice_pair_option slice_list_slice_pair_option_clone(struct slice_list_slice_pair_option x) {
    struct slice_list_slice_pair_option copy = x;
    if (copy.some) copy.value = slice_list_slice_pair_clone(&copy.value);
    return copy;
}
bool slice_list_slice_pair_option_equal(struct slice_list_slice_pair_option a, struct slice_list_slice_pair_option b) {
    return a.some == b.some && (!a.some || slice_list_slice_pair_equal(&a.value, &b.value));
}
int slice_list_slice_pair_option_compare(struct slice_list_slice_pair_option a, struct slice_list_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_slice_pair_compare(&a.value, &b.value);
}
struct u32_u32_pair_x16 u32_u32_pair_x16_clone(const struct u32_u32_pair_x16 *x) {
    return *x;
}
bool u32_u32_pair_x16_equal(const struct u32_u32_pair_x16 *a, const struct u32_u32_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_u32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_u32_pair_x16_compare(const struct u32_u32_pair_x16 *a, const struct u32_u32_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_u32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_f32_pair u32_f32_pair_clone(struct u32_f32_pair x) {
    return x;
}
bool u32_f32_pair_equal(struct u32_f32_pair a, struct u32_f32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_f32_pair_compare(struct u32_f32_pair a, struct u32_f32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_f32_pair_x8 u32_f32_pair_x8_clone(const struct u32_f32_pair_x8 *x) {
    return *x;
}
bool u32_f32_pair_x8_equal(const struct u32_f32_pair_x8 *a, const struct u32_f32_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_f32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_f32_pair_x8_compare(const struct u32_f32_pair_x8 *a, const struct u32_f32_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_f32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_f32_pair_list u32_f32_pair_list_clone(struct u32_f32_pair_list x) {
    struct u32_f32_pair_list copy = COPY(x);
    return copy;
}
bool u32_f32_pair_list_equal(struct u32_f32_pair_list a, struct u32_f32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_f32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_f32_pair_list_compare(struct u32_f32_pair_list a, struct u32_f32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_f32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_slice_list_pair bool_slice_list_pair_clone(const struct bool_slice_list_pair *x) {
    struct bool_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool bool_slice_list_pair_equal(const struct bool_slice_list_pair *a, const struct bool_slice_list_pair *b) {
    return a->first == b->first && slice_list_equal(a->second, b->second);
}
int bool_slice_list_pair_compare(const struct bool_slice_list_pair *a, const struct bool_slice_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct bool_slice_list_pair_option bool_slice_list_pair_option_clone(struct bool_slice_list_pair_option x) {
    struct bool_slice_list_pair_option copy = x;
    if (copy.some) copy.value = bool_slice_list_pair_clone(&copy.value);
    return copy;
}
bool bool_slice_list_pair_option_equal(struct bool_slice_list_pair_option a, struct bool_slice_list_pair_option b) {
    return a.some == b.some && (!a.some || bool_slice_list_pair_equal(&a.value, &b.value));
}
int bool_slice_list_pair_option_compare(struct bool_slice_list_pair_option a, struct bool_slice_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_slice_list_pair_compare(&a.value, &b.value);
}
struct scalar_f32_list_pair_list scalar_f32_list_pair_list_clone(struct scalar_f32_list_pair_list x) {
    struct scalar_f32_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = scalar_f32_list_pair_clone(item);
    return copy;
}
bool scalar_f32_list_pair_list_equal(struct scalar_f32_list_pair_list a, struct scalar_f32_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_f32_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scalar_f32_list_pair_list_compare(struct scalar_f32_list_pair_list a, struct scalar_f32_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_f32_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_f32_list_pair scalar_f32_list_pair_clone(const struct scalar_f32_list_pair *x) {
    struct scalar_f32_list_pair copy = *x;
    copy.second = f32_list_clone(copy.second);
    return copy;
}
bool scalar_f32_list_pair_equal(const struct scalar_f32_list_pair *a, const struct scalar_f32_list_pair *b) {
    return a->first == b->first && f32_list_equal(a->second, b->second);
}
int scalar_f32_list_pair_compare(const struct scalar_f32_list_pair *a, const struct scalar_f32_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f32_list_compare(a->second, b->second);
}
struct i16_x3 i16_x3_clone(const struct i16_x3 *x) {
    return *x;
}
bool i16_x3_equal(const struct i16_x3 *a, const struct i16_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i16_x3_compare(const struct i16_x3 *a, const struct i16_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_slice_pair_x5 slice_slice_pair_x5_clone(const struct slice_slice_pair_x5 *x) {
    return *x;
}
bool slice_slice_pair_x5_equal(const struct slice_slice_pair_x5 *a, const struct slice_slice_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_slice_pair_x5_compare(const struct slice_slice_pair_x5 *a, const struct slice_slice_pair_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x4_x5_option f32_x4_x5_option_clone(struct f32_x4_x5_option x) {
    return x;
}
bool f32_x4_x5_option_equal(struct f32_x4_x5_option a, struct f32_x4_x5_option b) {
    return a.some == b.some && (!a.some || f32_x4_x5_equal(&a.value, &b.value));
}
int f32_x4_x5_option_compare(struct f32_x4_x5_option a, struct f32_x4_x5_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x4_x5_compare(&a.value, &b.value);
}
struct slice_slice_pair_x8 slice_slice_pair_x8_clone(const struct slice_slice_pair_x8 *x) {
    return *x;
}
bool slice_slice_pair_x8_equal(const struct slice_slice_pair_x8 *a, const struct slice_slice_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_slice_pair_x8_compare(const struct slice_slice_pair_x8 *a, const struct slice_slice_pair_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_u16_bool_triple u8_u16_bool_triple_clone(struct u8_u16_bool_triple x) {
    return x;
}
bool u8_u16_bool_triple_equal(struct u8_u16_bool_triple a, struct u8_u16_bool_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u8_u16_bool_triple_compare(struct u8_u16_bool_triple a, struct u8_u16_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u8_u16_pair u8_u16_pair_clone(struct u8_u16_pair x) {
    return x;
}
bool u8_u16_pair_equal(struct u8_u16_pair a, struct u8_u16_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_u16_pair_compare(struct u8_u16_pair a, struct u8_u16_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_u16_pair_option u8_u16_pair_option_clone(struct u8_u16_pair_option x) {
    return x;
}
bool u8_u16_pair_option_equal(struct u8_u16_pair_option a, struct u8_u16_pair_option b) {
    return a.some == b.some && (!a.some || u8_u16_pair_equal(a.value, b.value));
}
int u8_u16_pair_option_compare(struct u8_u16_pair_option a, struct u8_u16_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_u16_pair_compare(a.value, b.value);
}
struct closure_13 closure_13_clone(struct closure_13 x) {
    return x;
}
bool closure_13_equal(struct closure_13 a, struct closure_13 b) {
    return a.call == b.call;
}
int closure_13_compare(struct closure_13 a, struct closure_13 b) {
    return 0;
}
struct bool_slice_pair_list bool_slice_pair_list_clone(struct bool_slice_pair_list x) {
    struct bool_slice_pair_list copy = COPY(x);
    return copy;
}
bool bool_slice_pair_list_equal(struct bool_slice_pair_list a, struct bool_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bool_slice_pair_list_compare(struct bool_slice_pair_list a, struct bool_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_slice_pair bool_slice_pair_clone(struct bool_slice_pair x) {
    return x;
}
bool bool_slice_pair_equal(struct bool_slice_pair a, struct bool_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int bool_slice_pair_compare(struct bool_slice_pair a, struct bool_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_slice_bool_triple_list slice_slice_bool_triple_list_clone(struct slice_slice_bool_triple_list x) {
    struct slice_slice_bool_triple_list copy = COPY(x);
    return copy;
}
bool slice_slice_bool_triple_list_equal(struct slice_slice_bool_triple_list a, struct slice_slice_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_bool_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_bool_triple_list_compare(struct slice_slice_bool_triple_list a, struct slice_slice_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_bool_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_size_map u64_size_map_clone(struct u64_size_map x) {
    struct u64_size_map copy = COPY(x);
    return copy;
}
bool u64_size_map_equal(struct u64_size_map a, struct u64_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u64_size_map_compare(struct u64_size_map a, struct u64_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_option_option f32_option_option_clone(struct f32_option_option x) {
    return x;
}
bool f32_option_option_equal(struct f32_option_option a, struct f32_option_option b) {
    return a.some == b.some && (!a.some || f32_option_equal(a.value, b.value));
}
int f32_option_option_compare(struct f32_option_option a, struct f32_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_option_compare(a.value, b.value);
}
struct f32_x2_bool_pair f32_x2_bool_pair_clone(const struct f32_x2_bool_pair *x) {
    return *x;
}
bool f32_x2_bool_pair_equal(const struct f32_x2_bool_pair *a, const struct f32_x2_bool_pair *b) {
    return f32_x2_equal(&a->first, &b->first) && a->second == b->second;
}
int f32_x2_bool_pair_compare(const struct f32_x2_bool_pair *a, const struct f32_x2_bool_pair *b) {
    int order = f32_x2_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f64_x3_f64_pair_option f64_x3_f64_pair_option_clone(struct f64_x3_f64_pair_option x) {
    return x;
}
bool f64_x3_f64_pair_option_equal(struct f64_x3_f64_pair_option a, struct f64_x3_f64_pair_option b) {
    return a.some == b.some && (!a.some || f64_x3_f64_pair_equal(&a.value, &b.value));
}
int f64_x3_f64_pair_option_compare(struct f64_x3_f64_pair_option a, struct f64_x3_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x3_f64_pair_compare(&a.value, &b.value);
}
struct f64_option_option f64_option_option_clone(struct f64_option_option x) {
    return x;
}
bool f64_option_option_equal(struct f64_option_option a, struct f64_option_option b) {
    return a.some == b.some && (!a.some || f64_option_equal(a.value, b.value));
}
int f64_option_option_compare(struct f64_option_option a, struct f64_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_option_compare(a.value, b.value);
}
struct bool_slice_pair_list_list bool_slice_pair_list_list_clone(struct bool_slice_pair_list_list x) {
    struct bool_slice_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = bool_slice_pair_list_clone((*item));
    return copy;
}
bool bool_slice_pair_list_list_equal(struct bool_slice_pair_list_list a, struct bool_slice_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_slice_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bool_slice_pair_list_list_compare(struct bool_slice_pair_list_list a, struct bool_slice_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_slice_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_slice_pair_list_option bool_slice_pair_list_option_clone(struct bool_slice_pair_list_option x) {
    struct bool_slice_pair_list_option copy = x;
    if (copy.some) copy.value = bool_slice_pair_list_clone(copy.value);
    return copy;
}
bool bool_slice_pair_list_option_equal(struct bool_slice_pair_list_option a, struct bool_slice_pair_list_option b) {
    return a.some == b.some && (!a.some || bool_slice_pair_list_equal(a.value, b.value));
}
int bool_slice_pair_list_option_compare(struct bool_slice_pair_list_option a, struct bool_slice_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_slice_pair_list_compare(a.value, b.value);
}
struct bool_slice_pair_list_u16_map bool_slice_pair_list_u16_map_clone(struct bool_slice_pair_list_u16_map x) {
    struct bool_slice_pair_list_u16_map copy = COPY(x);
    EACH (item, copy) {
        item->key = bool_slice_pair_list_clone(item->key);
    }
    return copy;
}
bool bool_slice_pair_list_u16_map_equal(struct bool_slice_pair_list_u16_map a, struct bool_slice_pair_list_u16_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_slice_pair_list_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int bool_slice_pair_list_u16_map_compare(struct bool_slice_pair_list_u16_map a, struct bool_slice_pair_list_u16_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_slice_pair_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_map u32_slice_map_clone(struct u32_slice_map x) {
    struct u32_slice_map copy = COPY(x);
    return copy;
}
bool u32_slice_map_equal(struct u32_slice_map a, struct u32_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_slice_map_compare(struct u32_slice_map a, struct u32_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_pair_map slice_slice_slice_pair_map_clone(struct slice_slice_slice_pair_map x) {
    struct slice_slice_slice_pair_map copy = COPY(x);
    return copy;
}
bool slice_slice_slice_pair_map_equal(struct slice_slice_slice_pair_map a, struct slice_slice_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_slice_pair_map_compare(struct slice_slice_slice_pair_map a, struct slice_slice_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_x2_list size_option_x2_list_clone(struct size_option_x2_list x) {
    struct size_option_x2_list copy = COPY(x);
    return copy;
}
bool size_option_x2_list_equal(struct size_option_x2_list a, struct size_option_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_option_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_option_x2_list_compare(struct size_option_x2_list a, struct size_option_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_option_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_x2 size_option_x2_clone(const struct size_option_x2 *x) {
    return *x;
}
bool size_option_x2_equal(const struct size_option_x2 *a, const struct size_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_option_x2_compare(const struct size_option_x2 *a, const struct size_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_list_slice_list_pair_list u32_list_slice_list_pair_list_clone(struct u32_list_slice_list_pair_list x) {
    struct u32_list_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_list_slice_list_pair_clone(item);
    return copy;
}
bool u32_list_slice_list_pair_list_equal(struct u32_list_slice_list_pair_list a, struct u32_list_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_list_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_list_slice_list_pair_list_compare(struct u32_list_slice_list_pair_list a, struct u32_list_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_list_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_list_slice_list_pair u32_list_slice_list_pair_clone(const struct u32_list_slice_list_pair *x) {
    struct u32_list_slice_list_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool u32_list_slice_list_pair_equal(const struct u32_list_slice_list_pair *a, const struct u32_list_slice_list_pair *b) {
    return u32_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int u32_list_slice_list_pair_compare(const struct u32_list_slice_list_pair *a, const struct u32_list_slice_list_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct slice_x2_option_list slice_x2_option_list_clone(struct slice_x2_option_list x) {
    struct slice_x2_option_list copy = COPY(x);
    return copy;
}
bool slice_x2_option_list_equal(struct slice_x2_option_list a, struct slice_x2_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_x2_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_x2_option_list_compare(struct slice_x2_option_list a, struct slice_x2_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_x2_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x2_option slice_x2_option_clone(struct slice_x2_option x) {
    return x;
}
bool slice_x2_option_equal(struct slice_x2_option a, struct slice_x2_option b) {
    return a.some == b.some && (!a.some || slice_x2_equal(&a.value, &b.value));
}
int slice_x2_option_compare(struct slice_x2_option a, struct slice_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_x2_compare(&a.value, &b.value);
}
struct f64_f64_f64_u8_tuple f64_f64_f64_u8_tuple_clone(struct f64_f64_f64_u8_tuple x) {
    return x;
}
bool f64_f64_f64_u8_tuple_equal(struct f64_f64_f64_u8_tuple a, struct f64_f64_f64_u8_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int f64_f64_f64_u8_tuple_compare(struct f64_f64_f64_u8_tuple a, struct f64_f64_f64_u8_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct f64_list_f64_pair f64_list_f64_pair_clone(const struct f64_list_f64_pair *x) {
    struct f64_list_f64_pair copy = *x;
    copy.first = f64_list_clone(copy.first);
    return copy;
}
bool f64_list_f64_pair_equal(const struct f64_list_f64_pair *a, const struct f64_list_f64_pair *b) {
    return f64_list_equal(a->first, b->first) && a->second == b->second;
}
int f64_list_f64_pair_compare(const struct f64_list_f64_pair *a, const struct f64_list_f64_pair *b) {
    int order = f64_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct f64_option_list f64_option_list_clone(struct f64_option_list x) {
    struct f64_option_list copy = COPY(x);
    return copy;
}
bool f64_option_list_equal(struct f64_option_list a, struct f64_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f64_option_list_compare(struct f64_option_list a, struct f64_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_x3 slice_option_x3_clone(const struct slice_option_x3 *x) {
    return *x;
}
bool slice_option_x3_equal(const struct slice_option_x3 *a, const struct slice_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x3_compare(const struct slice_option_x3 *a, const struct slice_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_size_slice_size_map_pair_map slice_size_slice_size_map_pair_map_clone(struct slice_size_slice_size_map_pair_map x) {
    struct slice_size_slice_size_map_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_slice_size_map_pair_clone(&item->value);
    }
    return copy;
}
bool slice_size_slice_size_map_pair_map_equal(struct slice_size_slice_size_map_pair_map a, struct slice_size_slice_size_map_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_slice_size_map_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_size_slice_size_map_pair_map_compare(struct slice_size_slice_size_map_pair_map a, struct slice_size_slice_size_map_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_slice_size_map_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_size_map_pair size_slice_size_map_pair_clone(const struct size_slice_size_map_pair *x) {
    struct size_slice_size_map_pair copy = *x;
    copy.second = slice_size_map_clone(copy.second);
    return copy;
}
bool size_slice_size_map_pair_equal(const struct size_slice_size_map_pair *a, const struct size_slice_size_map_pair *b) {
    return a->first == b->first && slice_size_map_equal(a->second, b->second);
}
int size_slice_size_map_pair_compare(const struct size_slice_size_map_pair *a, const struct size_slice_size_map_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_size_map_compare(a->second, b->second);
}
struct size_size_pair_u32_list_slice_list_pair_map size_size_pair_u32_list_slice_list_pair_map_clone(struct size_size_pair_u32_list_slice_list_pair_map x) {
    struct size_size_pair_u32_list_slice_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_list_slice_list_pair_clone(&item->value);
    }
    return copy;
}
bool size_size_pair_u32_list_slice_list_pair_map_equal(struct size_size_pair_u32_list_slice_list_pair_map a, struct size_size_pair_u32_list_slice_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i].key, b.at[i].key) && u32_list_slice_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_size_pair_u32_list_slice_list_pair_map_compare(struct size_size_pair_u32_list_slice_list_pair_map a, struct size_size_pair_u32_list_slice_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_list_slice_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_set_list size_option_set_list_clone(struct size_option_set_list x) {
    struct size_option_set_list copy = COPY(x);
    EACH (item, copy) *item = size_option_set_clone((*item));
    return copy;
}
bool size_option_set_list_equal(struct size_option_set_list a, struct size_option_set_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_option_set_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_option_set_list_compare(struct size_option_set_list a, struct size_option_set_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_option_set_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_set size_option_set_clone(struct size_option_set x) {
    struct size_option_set copy = COPY(x);
    return copy;
}
bool size_option_set_equal(struct size_option_set a, struct size_option_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_option_set_compare(struct size_option_set a, struct size_option_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_pair_size_option_x2_map size_size_pair_size_option_x2_map_clone(struct size_size_pair_size_option_x2_map x) {
    struct size_size_pair_size_option_x2_map copy = COPY(x);
    return copy;
}
bool size_size_pair_size_option_x2_map_equal(struct size_size_pair_size_option_x2_map a, struct size_size_pair_size_option_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i].key, b.at[i].key) && size_option_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_size_pair_size_option_x2_map_compare(struct size_size_pair_size_option_x2_map a, struct size_size_pair_size_option_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_option_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f64_f64_f64_u8_tuple_option f64_f64_f64_u8_tuple_option_clone(struct f64_f64_f64_u8_tuple_option x) {
    return x;
}
bool f64_f64_f64_u8_tuple_option_equal(struct f64_f64_f64_u8_tuple_option a, struct f64_f64_f64_u8_tuple_option b) {
    return a.some == b.some && (!a.some || f64_f64_f64_u8_tuple_equal(a.value, b.value));
}
int f64_f64_f64_u8_tuple_option_compare(struct f64_f64_f64_u8_tuple_option a, struct f64_f64_f64_u8_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_f64_u8_tuple_compare(a.value, b.value);
}
struct u8_x16 u8_x16_clone(const struct u8_x16 *x) {
    return *x;
}
bool u8_x16_equal(const struct u8_x16 *a, const struct u8_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x16_compare(const struct u8_x16 *a, const struct u8_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x64 u8_x64_clone(const struct u8_x64 *x) {
    return *x;
}
bool u8_x64_equal(const struct u8_x64 *a, const struct u8_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x64_compare(const struct u8_x64 *a, const struct u8_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x64 u32_x64_clone(const struct u32_x64 *x) {
    return *x;
}
bool u32_x64_equal(const struct u32_x64 *a, const struct u32_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x64_compare(const struct u32_x64 *a, const struct u32_x64 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_slice_option_map slice_slice_option_map_clone(struct slice_slice_option_map x) {
    struct slice_slice_option_map copy = COPY(x);
    return copy;
}
bool slice_slice_option_map_equal(struct slice_slice_option_map a, struct slice_slice_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_option_map_compare(struct slice_slice_option_map a, struct slice_slice_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_option_map_option slice_slice_option_map_option_clone(struct slice_slice_option_map_option x) {
    struct slice_slice_option_map_option copy = x;
    if (copy.some) copy.value = slice_slice_option_map_clone(copy.value);
    return copy;
}
bool slice_slice_option_map_option_equal(struct slice_slice_option_map_option a, struct slice_slice_option_map_option b) {
    return a.some == b.some && (!a.some || slice_slice_option_map_equal(a.value, b.value));
}
int slice_slice_option_map_option_compare(struct slice_slice_option_map_option a, struct slice_slice_option_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_option_map_compare(a.value, b.value);
}
struct u32_u64_u64_triple u32_u64_u64_triple_clone(struct u32_u64_u64_triple x) {
    return x;
}
bool u32_u64_u64_triple_equal(struct u32_u64_u64_triple a, struct u32_u64_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_u64_u64_triple_compare(struct u32_u64_u64_triple a, struct u32_u64_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_u64_u64_triple_option u32_u64_u64_triple_option_clone(struct u32_u64_u64_triple_option x) {
    return x;
}
bool u32_u64_u64_triple_option_equal(struct u32_u64_u64_triple_option a, struct u32_u64_u64_triple_option b) {
    return a.some == b.some && (!a.some || u32_u64_u64_triple_equal(a.value, b.value));
}
int u32_u64_u64_triple_option_compare(struct u32_u64_u64_triple_option a, struct u32_u64_u64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u64_u64_triple_compare(a.value, b.value);
}
struct slice_slice_list_pair_list slice_slice_list_pair_list_clone(struct slice_slice_list_pair_list x) {
    struct slice_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_list_pair_clone(item);
    return copy;
}
bool slice_slice_list_pair_list_equal(struct slice_slice_list_pair_list a, struct slice_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_list_pair_list_compare(struct slice_slice_list_pair_list a, struct slice_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_list_pair slice_slice_list_pair_clone(const struct slice_slice_list_pair *x) {
    struct slice_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool slice_slice_list_pair_equal(const struct slice_slice_list_pair *a, const struct slice_slice_list_pair *b) {
    return slice_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int slice_slice_list_pair_compare(const struct slice_slice_list_pair *a, const struct slice_slice_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct slice_slice_json_map_map slice_slice_json_map_map_clone(struct slice_slice_json_map_map x) {
    struct slice_slice_json_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_json_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_json_map_map_equal(struct slice_slice_json_map_map a, struct slice_slice_json_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_json_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_json_map_map_compare(struct slice_slice_json_map_map a, struct slice_slice_json_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_json_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x26 slice_x26_clone(const struct slice_x26 *x) {
    return *x;
}
bool slice_x26_equal(const struct slice_x26 *a, const struct slice_x26 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x26_compare(const struct slice_x26 *a, const struct slice_x26 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct json_option json_option_clone(struct json_option x) {
    return x;
}
bool json_option_equal(struct json_option a, struct json_option b) {
    return a.some == b.some && (!a.some || json_equal(a.value, b.value));
}
int json_option_compare(struct json_option a, struct json_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return json_compare(a.value, b.value);
}
struct slice_json_mut_pair_list slice_json_mut_pair_list_clone(struct slice_json_mut_pair_list x) {
    struct slice_json_mut_pair_list copy = COPY(x);
    return copy;
}
bool slice_json_mut_pair_list_equal(struct slice_json_mut_pair_list a, struct slice_json_mut_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_json_mut_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_json_mut_pair_list_compare(struct slice_json_mut_pair_list a, struct slice_json_mut_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_json_mut_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_json_mut_pair slice_json_mut_pair_clone(struct slice_json_mut_pair x) {
    return x;
}
bool slice_json_mut_pair_equal(struct slice_json_mut_pair a, struct slice_json_mut_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && json_equal((*a.second), (*b.second))));
}
int slice_json_mut_pair_compare(struct slice_json_mut_pair a, struct slice_json_mut_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : json_compare((*a.second), (*b.second)));
}
struct slice_json_pair slice_json_pair_clone(const struct slice_json_pair *x) {
    return *x;
}
bool slice_json_pair_equal(const struct slice_json_pair *a, const struct slice_json_pair *b) {
    return slice_equal(a->first, b->first) && json_equal(a->second, b->second);
}
int slice_json_pair_compare(const struct slice_json_pair *a, const struct slice_json_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : json_compare(a->second, b->second);
}
struct slice_json_pair_option slice_json_pair_option_clone(struct slice_json_pair_option x) {
    return x;
}
bool slice_json_pair_option_equal(struct slice_json_pair_option a, struct slice_json_pair_option b) {
    return a.some == b.some && (!a.some || slice_json_pair_equal(&a.value, &b.value));
}
int slice_json_pair_option_compare(struct slice_json_pair_option a, struct slice_json_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_json_pair_compare(&a.value, &b.value);
}
struct slice_bool_map slice_bool_map_clone(struct slice_bool_map x) {
    struct slice_bool_map copy = COPY(x);
    return copy;
}
bool slice_bool_map_equal(struct slice_bool_map a, struct slice_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_bool_map_compare(struct slice_bool_map a, struct slice_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_mut_list u32_mut_list_clone(struct u32_mut_list x) {
    struct u32_mut_list copy = COPY(x);
    return copy;
}
bool u32_mut_list_equal(struct u32_mut_list a, struct u32_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && (*a.at[i]) == (*b.at[i]))))) return false;
    return true;
}
int u32_mut_list_compare(struct u32_mut_list a, struct u32_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ((*a.at[i]) > (*b.at[i])) - ((*a.at[i]) < (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x21 slice_x21_clone(const struct slice_x21 *x) {
    return *x;
}
bool slice_x21_equal(const struct slice_x21 *a, const struct slice_x21 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x21_compare(const struct slice_x21 *a, const struct slice_x21 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x32_option u8_x32_option_clone(struct u8_x32_option x) {
    return x;
}
bool u8_x32_option_equal(struct u8_x32_option a, struct u8_x32_option b) {
    return a.some == b.some && (!a.some || u8_x32_equal(&a.value, &b.value));
}
int u8_x32_option_compare(struct u8_x32_option a, struct u8_x32_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_x32_compare(&a.value, &b.value);
}
struct u16_bool_pair_list u16_bool_pair_list_clone(struct u16_bool_pair_list x) {
    struct u16_bool_pair_list copy = COPY(x);
    return copy;
}
bool u16_bool_pair_list_equal(struct u16_bool_pair_list a, struct u16_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_bool_pair_list_compare(struct u16_bool_pair_list a, struct u16_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_u64_i64_option_tuple_list slice_slice_u64_i64_option_tuple_list_clone(struct slice_slice_u64_i64_option_tuple_list x) {
    struct slice_slice_u64_i64_option_tuple_list copy = COPY(x);
    return copy;
}
bool slice_slice_u64_i64_option_tuple_list_equal(struct slice_slice_u64_i64_option_tuple_list a, struct slice_slice_u64_i64_option_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_u64_i64_option_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_u64_i64_option_tuple_list_compare(struct slice_slice_u64_i64_option_tuple_list a, struct slice_slice_u64_i64_option_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_u64_i64_option_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_u64_i64_option_tuple slice_slice_u64_i64_option_tuple_clone(const struct slice_slice_u64_i64_option_tuple *x) {
    return *x;
}
bool slice_slice_u64_i64_option_tuple_equal(const struct slice_slice_u64_i64_option_tuple *a, const struct slice_slice_u64_i64_option_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third && i64_option_equal(a->fourth, b->fourth);
}
int slice_slice_u64_i64_option_tuple_compare(const struct slice_slice_u64_i64_option_tuple *a, const struct slice_slice_u64_i64_option_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : i64_option_compare(a->fourth, b->fourth);
}
struct bool_bool_pair_option bool_bool_pair_option_clone(struct bool_bool_pair_option x) {
    return x;
}
bool bool_bool_pair_option_equal(struct bool_bool_pair_option a, struct bool_bool_pair_option b) {
    return a.some == b.some && (!a.some || bool_bool_pair_equal(a.value, b.value));
}
int bool_bool_pair_option_compare(struct bool_bool_pair_option a, struct bool_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_bool_pair_compare(a.value, b.value);
}
struct slice_bool_bool_triple_list slice_bool_bool_triple_list_clone(struct slice_bool_bool_triple_list x) {
    struct slice_bool_bool_triple_list copy = COPY(x);
    return copy;
}
bool slice_bool_bool_triple_list_equal(struct slice_bool_bool_triple_list a, struct slice_bool_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_bool_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_bool_bool_triple_list_compare(struct slice_bool_bool_triple_list a, struct slice_bool_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_bool_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bool_bool_triple slice_bool_bool_triple_clone(struct slice_bool_bool_triple x) {
    return x;
}
bool slice_bool_bool_triple_equal(struct slice_bool_bool_triple a, struct slice_bool_bool_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slice_bool_bool_triple_compare(struct slice_bool_bool_triple a, struct slice_bool_bool_triple b) {
    int order = slice_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_scalar_option_pair slice_scalar_option_pair_clone(struct slice_scalar_option_pair x) {
    return x;
}
bool slice_scalar_option_pair_equal(struct slice_scalar_option_pair a, struct slice_scalar_option_pair b) {
    return slice_equal(a.first, b.first) && scalar_option_equal(a.second, b.second);
}
int slice_scalar_option_pair_compare(struct slice_scalar_option_pair a, struct slice_scalar_option_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : scalar_option_compare(a.second, b.second);
}
struct slice_list_slice_size_pair_list_pair slice_list_slice_size_pair_list_pair_clone(const struct slice_list_slice_size_pair_list_pair *x) {
    struct slice_list_slice_size_pair_list_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    copy.second = slice_size_pair_list_clone(copy.second);
    return copy;
}
bool slice_list_slice_size_pair_list_pair_equal(const struct slice_list_slice_size_pair_list_pair *a, const struct slice_list_slice_size_pair_list_pair *b) {
    return slice_list_equal(a->first, b->first) && slice_size_pair_list_equal(a->second, b->second);
}
int slice_list_slice_size_pair_list_pair_compare(const struct slice_list_slice_size_pair_list_pair *a, const struct slice_list_slice_size_pair_list_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : slice_size_pair_list_compare(a->second, b->second);
}
struct slice_list_slice_size_pair_list_pair_list slice_list_slice_size_pair_list_pair_list_clone(struct slice_list_slice_size_pair_list_pair_list x) {
    struct slice_list_slice_size_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_list_slice_size_pair_list_pair_clone(item);
    return copy;
}
bool slice_list_slice_size_pair_list_pair_list_equal(struct slice_list_slice_size_pair_list_pair_list a, struct slice_list_slice_size_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_list_slice_size_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_list_slice_size_pair_list_pair_list_compare(struct slice_list_slice_size_pair_list_pair_list a, struct slice_list_slice_size_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_list_slice_size_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_u32_triple_option u32_u32_u32_triple_option_clone(struct u32_u32_u32_triple_option x) {
    return x;
}
bool u32_u32_u32_triple_option_equal(struct u32_u32_u32_triple_option a, struct u32_u32_u32_triple_option b) {
    return a.some == b.some && (!a.some || u32_u32_u32_triple_equal(a.value, b.value));
}
int u32_u32_u32_triple_option_compare(struct u32_u32_u32_triple_option a, struct u32_u32_u32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_u32_triple_compare(a.value, b.value);
}
struct u32_u32_u32_option_triple u32_u32_u32_option_triple_clone(struct u32_u32_u32_option_triple x) {
    return x;
}
bool u32_u32_u32_option_triple_equal(struct u32_u32_u32_option_triple a, struct u32_u32_u32_option_triple b) {
    return a.first == b.first && a.second == b.second && u32_option_equal(a.third, b.third);
}
int u32_u32_u32_option_triple_compare(struct u32_u32_u32_option_triple a, struct u32_u32_u32_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : u32_option_compare(a.third, b.third);
}
struct u32_u32_u32_option_triple_option u32_u32_u32_option_triple_option_clone(struct u32_u32_u32_option_triple_option x) {
    return x;
}
bool u32_u32_u32_option_triple_option_equal(struct u32_u32_u32_option_triple_option a, struct u32_u32_u32_option_triple_option b) {
    return a.some == b.some && (!a.some || u32_u32_u32_option_triple_equal(a.value, b.value));
}
int u32_u32_u32_option_triple_option_compare(struct u32_u32_u32_option_triple_option a, struct u32_u32_u32_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_u32_option_triple_compare(a.value, b.value);
}
struct u32_list_u32_map u32_list_u32_map_clone(struct u32_list_u32_map x) {
    struct u32_list_u32_map copy = COPY(x);
    EACH (item, copy) {
        item->key = u32_list_clone(item->key);
    }
    return copy;
}
bool u32_list_u32_map_equal(struct u32_list_u32_map a, struct u32_list_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_list_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_list_u32_map_compare(struct u32_list_u32_map a, struct u32_list_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_size_result_map slice_size_size_result_map_clone(struct slice_size_size_result_map x) {
    struct slice_size_size_result_map copy = COPY(x);
    return copy;
}
bool slice_size_size_result_map_equal(struct slice_size_size_result_map a, struct slice_size_size_result_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_size_result_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_size_size_result_map_compare(struct slice_size_size_result_map a, struct slice_size_size_result_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_size_result_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_result size_size_result_clone(const struct size_size_result *x) {
    return *x;
}
bool size_size_result_equal(const struct size_size_result *a, const struct size_size_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : a->error == b->error;
}
int size_size_result_compare(const struct size_size_result *a, const struct size_size_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : (a->error > b->error) - (a->error < b->error);
}
struct slice_json_list_pair_list slice_json_list_pair_list_clone(struct slice_json_list_pair_list x) {
    struct slice_json_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_json_list_pair_clone(item);
    return copy;
}
bool slice_json_list_pair_list_equal(struct slice_json_list_pair_list a, struct slice_json_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_json_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_json_list_pair_list_compare(struct slice_json_list_pair_list a, struct slice_json_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_json_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_json_list_pair slice_json_list_pair_clone(const struct slice_json_list_pair *x) {
    struct slice_json_list_pair copy = *x;
    copy.second = json_list_clone(copy.second);
    return copy;
}
bool slice_json_list_pair_equal(const struct slice_json_list_pair *a, const struct slice_json_list_pair *b) {
    return slice_equal(a->first, b->first) && json_list_equal(a->second, b->second);
}
int slice_json_list_pair_compare(const struct slice_json_list_pair *a, const struct slice_json_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : json_list_compare(a->second, b->second);
}
struct u32_u8_pair_set u32_u8_pair_set_clone(struct u32_u8_pair_set x) {
    struct u32_u8_pair_set copy = COPY(x);
    return copy;
}
bool u32_u8_pair_set_equal(struct u32_u8_pair_set a, struct u32_u8_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u8_pair_set_compare(struct u32_u8_pair_set a, struct u32_u8_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_u32_pair_map slice_u32_u32_pair_map_clone(struct slice_u32_u32_pair_map x) {
    struct slice_u32_u32_pair_map copy = COPY(x);
    return copy;
}
bool slice_u32_u32_pair_map_equal(struct slice_u32_u32_pair_map a, struct slice_u32_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_u32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_u32_pair_map_compare(struct slice_u32_u32_pair_map a, struct slice_u32_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_u32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_u32_pair_option_map slice_u32_u32_pair_option_map_clone(struct slice_u32_u32_pair_option_map x) {
    struct slice_u32_u32_pair_option_map copy = COPY(x);
    return copy;
}
bool slice_u32_u32_pair_option_map_equal(struct slice_u32_u32_pair_option_map a, struct slice_u32_u32_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_u32_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_u32_pair_option_map_compare(struct slice_u32_u32_pair_option_map a, struct slice_u32_u32_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_u32_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_u32_pair u32_option_u32_pair_clone(struct u32_option_u32_pair x) {
    return x;
}
bool u32_option_u32_pair_equal(struct u32_option_u32_pair a, struct u32_option_u32_pair b) {
    return u32_option_equal(a.first, b.first) && a.second == b.second;
}
int u32_option_u32_pair_compare(struct u32_option_u32_pair a, struct u32_option_u32_pair b) {
    int order = u32_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u32_option_u32_option_pair_pair_list u32_u32_option_u32_option_pair_pair_list_clone(struct u32_u32_option_u32_option_pair_pair_list x) {
    struct u32_u32_option_u32_option_pair_pair_list copy = COPY(x);
    return copy;
}
bool u32_u32_option_u32_option_pair_pair_list_equal(struct u32_u32_option_u32_option_pair_pair_list a, struct u32_u32_option_u32_option_pair_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_option_u32_option_pair_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_option_u32_option_pair_pair_list_compare(struct u32_u32_option_u32_option_pair_pair_list a, struct u32_u32_option_u32_option_pair_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_option_u32_option_pair_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_option_u32_option_pair_pair u32_u32_option_u32_option_pair_pair_clone(struct u32_u32_option_u32_option_pair_pair x) {
    return x;
}
bool u32_u32_option_u32_option_pair_pair_equal(struct u32_u32_option_u32_option_pair_pair a, struct u32_u32_option_u32_option_pair_pair b) {
    return a.first == b.first && u32_option_u32_option_pair_equal(a.second, b.second);
}
int u32_u32_option_u32_option_pair_pair_compare(struct u32_u32_option_u32_option_pair_pair a, struct u32_u32_option_u32_option_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_option_u32_option_pair_compare(a.second, b.second);
}
struct size_u32_option_list_u32_option_triple size_u32_option_list_u32_option_triple_clone(const struct size_u32_option_list_u32_option_triple *x) {
    struct size_u32_option_list_u32_option_triple copy = *x;
    copy.second = u32_option_list_clone(copy.second);
    return copy;
}
bool size_u32_option_list_u32_option_triple_equal(const struct size_u32_option_list_u32_option_triple *a, const struct size_u32_option_list_u32_option_triple *b) {
    return a->first == b->first && u32_option_list_equal(a->second, b->second) && u32_option_equal(a->third, b->third);
}
int size_u32_option_list_u32_option_triple_compare(const struct size_u32_option_list_u32_option_triple *a, const struct size_u32_option_list_u32_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u32_option_list_compare(a->second, b->second);
    return order ? order : u32_option_compare(a->third, b->third);
}
struct slice_u32_bool_triple_list slice_u32_bool_triple_list_clone(struct slice_u32_bool_triple_list x) {
    struct slice_u32_bool_triple_list copy = COPY(x);
    return copy;
}
bool slice_u32_bool_triple_list_equal(struct slice_u32_bool_triple_list a, struct slice_u32_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u32_bool_triple_list_compare(struct slice_u32_bool_triple_list a, struct slice_u32_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_bool_triple slice_u32_bool_triple_clone(struct slice_u32_bool_triple x) {
    return x;
}
bool slice_u32_bool_triple_equal(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slice_u32_bool_triple_compare(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b) {
    int order = slice_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u16_set u16_set_clone(struct u16_set x) {
    struct u16_set copy = COPY(x);
    return copy;
}
bool u16_set_equal(struct u16_set a, struct u16_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int u16_set_compare(struct u16_set a, struct u16_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_set_size_list_pair slice_set_size_list_pair_clone(const struct slice_set_size_list_pair *x) {
    struct slice_set_size_list_pair copy = *x;
    copy.first = slice_set_clone(copy.first);
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool slice_set_size_list_pair_equal(const struct slice_set_size_list_pair *a, const struct slice_set_size_list_pair *b) {
    return slice_set_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int slice_set_size_list_pair_compare(const struct slice_set_size_list_pair *a, const struct slice_set_size_list_pair *b) {
    int order = slice_set_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct bool_slice_set_option_bool_triple bool_slice_set_option_bool_triple_clone(const struct bool_slice_set_option_bool_triple *x) {
    struct bool_slice_set_option_bool_triple copy = *x;
    copy.second = slice_set_option_clone(copy.second);
    return copy;
}
bool bool_slice_set_option_bool_triple_equal(const struct bool_slice_set_option_bool_triple *a, const struct bool_slice_set_option_bool_triple *b) {
    return a->first == b->first && slice_set_option_equal(a->second, b->second) && a->third == b->third;
}
int bool_slice_set_option_bool_triple_compare(const struct bool_slice_set_option_bool_triple *a, const struct bool_slice_set_option_bool_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_set_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_size_map_slice_set_pair slice_size_map_slice_set_pair_clone(const struct slice_size_map_slice_set_pair *x) {
    struct slice_size_map_slice_set_pair copy = *x;
    copy.first = slice_size_map_clone(copy.first);
    copy.second = slice_set_clone(copy.second);
    return copy;
}
bool slice_size_map_slice_set_pair_equal(const struct slice_size_map_slice_set_pair *a, const struct slice_size_map_slice_set_pair *b) {
    return slice_size_map_equal(a->first, b->first) && slice_set_equal(a->second, b->second);
}
int slice_size_map_slice_set_pair_compare(const struct slice_size_map_slice_set_pair *a, const struct slice_size_map_slice_set_pair *b) {
    int order = slice_size_map_compare(a->first, b->first);
    return order ? order : slice_set_compare(a->second, b->second);
}
struct slice_slice_list_pair_x3 slice_slice_list_pair_x3_clone(const struct slice_slice_list_pair_x3 *x) {
    struct slice_slice_list_pair_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slice_slice_list_pair_clone(&copy.at[i]);
    return copy;
}
bool slice_slice_list_pair_x3_equal(const struct slice_slice_list_pair_x3 *a, const struct slice_slice_list_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_slice_list_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_slice_list_pair_x3_compare(const struct slice_slice_list_pair_x3 *a, const struct slice_slice_list_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_slice_list_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_u8_pair_list u8_u8_pair_list_clone(struct u8_u8_pair_list x) {
    struct u8_u8_pair_list copy = COPY(x);
    return copy;
}
bool u8_u8_pair_list_equal(struct u8_u8_pair_list a, struct u8_u8_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_u8_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_u8_pair_list_compare(struct u8_u8_pair_list a, struct u8_u8_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_u8_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x126 slice_x126_clone(const struct slice_x126 *x) {
    return *x;
}
bool slice_x126_equal(const struct slice_x126 *a, const struct slice_x126 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x126_compare(const struct slice_x126 *a, const struct slice_x126 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_option_json_ref_pair slice_option_json_ref_pair_clone(struct slice_option_json_ref_pair x) {
    return x;
}
bool slice_option_json_ref_pair_equal(struct slice_option_json_ref_pair a, struct slice_option_json_ref_pair b) {
    return slice_option_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && json_equal((*a.second), (*b.second))));
}
int slice_option_json_ref_pair_compare(struct slice_option_json_ref_pair a, struct slice_option_json_ref_pair b) {
    int order = slice_option_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : json_compare((*a.second), (*b.second)));
}
struct slice_x47 slice_x47_clone(const struct slice_x47 *x) {
    return *x;
}
bool slice_x47_equal(const struct slice_x47 *a, const struct slice_x47 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x47_compare(const struct slice_x47 *a, const struct slice_x47 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_bool_map_option slice_bool_map_option_clone(struct slice_bool_map_option x) {
    struct slice_bool_map_option copy = x;
    if (copy.some) copy.value = slice_bool_map_clone(copy.value);
    return copy;
}
bool slice_bool_map_option_equal(struct slice_bool_map_option a, struct slice_bool_map_option b) {
    return a.some == b.some && (!a.some || slice_bool_map_equal(a.value, b.value));
}
int slice_bool_map_option_compare(struct slice_bool_map_option a, struct slice_bool_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_bool_map_compare(a.value, b.value);
}
struct slice_slice_list_pair_option slice_slice_list_pair_option_clone(struct slice_slice_list_pair_option x) {
    struct slice_slice_list_pair_option copy = x;
    if (copy.some) copy.value = slice_slice_list_pair_clone(&copy.value);
    return copy;
}
bool slice_slice_list_pair_option_equal(struct slice_slice_list_pair_option a, struct slice_slice_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_slice_list_pair_equal(&a.value, &b.value));
}
int slice_slice_list_pair_option_compare(struct slice_slice_list_pair_option a, struct slice_slice_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_list_pair_compare(&a.value, &b.value);
}
struct slice_x9 slice_x9_clone(const struct slice_x9 *x) {
    return *x;
}
bool slice_x9_equal(const struct slice_x9 *a, const struct slice_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x9_compare(const struct slice_x9 *a, const struct slice_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x27 slice_x27_clone(const struct slice_x27 *x) {
    return *x;
}
bool slice_x27_equal(const struct slice_x27 *a, const struct slice_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x27_compare(const struct slice_x27 *a, const struct slice_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_option_list_option slice_option_list_option_clone(struct slice_option_list_option x) {
    struct slice_option_list_option copy = x;
    if (copy.some) copy.value = slice_option_list_clone(copy.value);
    return copy;
}
bool slice_option_list_option_equal(struct slice_option_list_option a, struct slice_option_list_option b) {
    return a.some == b.some && (!a.some || slice_option_list_equal(a.value, b.value));
}
int slice_option_list_option_compare(struct slice_option_list_option a, struct slice_option_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_option_list_compare(a.value, b.value);
}
struct size_size_slice_triple_list_scalar_option_pair size_size_slice_triple_list_scalar_option_pair_clone(const struct size_size_slice_triple_list_scalar_option_pair *x) {
    struct size_size_slice_triple_list_scalar_option_pair copy = *x;
    copy.first = size_size_slice_triple_list_clone(copy.first);
    return copy;
}
bool size_size_slice_triple_list_scalar_option_pair_equal(const struct size_size_slice_triple_list_scalar_option_pair *a, const struct size_size_slice_triple_list_scalar_option_pair *b) {
    return size_size_slice_triple_list_equal(a->first, b->first) && scalar_option_equal(a->second, b->second);
}
int size_size_slice_triple_list_scalar_option_pair_compare(const struct size_size_slice_triple_list_scalar_option_pair *a, const struct size_size_slice_triple_list_scalar_option_pair *b) {
    int order = size_size_slice_triple_list_compare(a->first, b->first);
    return order ? order : scalar_option_compare(a->second, b->second);
}
struct slice_size_list_pair_list slice_size_list_pair_list_clone(struct slice_size_list_pair_list x) {
    struct slice_size_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_size_list_pair_clone(item);
    return copy;
}
bool slice_size_list_pair_list_equal(struct slice_size_list_pair_list a, struct slice_size_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_size_list_pair_list_compare(struct slice_size_list_pair_list a, struct slice_size_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_list_pair slice_size_list_pair_clone(const struct slice_size_list_pair *x) {
    struct slice_size_list_pair copy = *x;
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool slice_size_list_pair_equal(const struct slice_size_list_pair *a, const struct slice_size_list_pair *b) {
    return slice_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int slice_size_list_pair_compare(const struct slice_size_list_pair *a, const struct slice_size_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct f64_f64_pair_slice_result f64_f64_pair_slice_result_clone(const struct f64_f64_pair_slice_result *x) {
    return *x;
}
bool f64_f64_pair_slice_result_equal(const struct f64_f64_pair_slice_result *a, const struct f64_f64_pair_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? f64_f64_pair_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int f64_f64_pair_slice_result_compare(const struct f64_f64_pair_slice_result *a, const struct f64_f64_pair_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? f64_f64_pair_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct f64_f64_pair_slice_result_option f64_f64_pair_slice_result_option_clone(struct f64_f64_pair_slice_result_option x) {
    return x;
}
bool f64_f64_pair_slice_result_option_equal(struct f64_f64_pair_slice_result_option a, struct f64_f64_pair_slice_result_option b) {
    return a.some == b.some && (!a.some || f64_f64_pair_slice_result_equal(&a.value, &b.value));
}
int f64_f64_pair_slice_result_option_compare(struct f64_f64_pair_slice_result_option a, struct f64_f64_pair_slice_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_pair_slice_result_compare(&a.value, &b.value);
}
struct slice_slice_slice_pair_list_pair_list slice_slice_slice_pair_list_pair_list_clone(struct slice_slice_slice_pair_list_pair_list x) {
    struct slice_slice_slice_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_slice_pair_list_pair_clone(item);
    return copy;
}
bool slice_slice_slice_pair_list_pair_list_equal(struct slice_slice_slice_pair_list_pair_list a, struct slice_slice_slice_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_slice_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_slice_pair_list_pair_list_compare(struct slice_slice_slice_pair_list_pair_list a, struct slice_slice_slice_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_slice_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_pair_list_pair slice_slice_slice_pair_list_pair_clone(const struct slice_slice_slice_pair_list_pair *x) {
    struct slice_slice_slice_pair_list_pair copy = *x;
    copy.second = slice_slice_pair_list_clone(copy.second);
    return copy;
}
bool slice_slice_slice_pair_list_pair_equal(const struct slice_slice_slice_pair_list_pair *a, const struct slice_slice_slice_pair_list_pair *b) {
    return slice_equal(a->first, b->first) && slice_slice_pair_list_equal(a->second, b->second);
}
int slice_slice_slice_pair_list_pair_compare(const struct slice_slice_slice_pair_list_pair *a, const struct slice_slice_slice_pair_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_slice_pair_list_compare(a->second, b->second);
}
struct slice_x58 slice_x58_clone(const struct slice_x58 *x) {
    return *x;
}
bool slice_x58_equal(const struct slice_x58 *a, const struct slice_x58 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x58_compare(const struct slice_x58 *a, const struct slice_x58 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f32_pair_list slice_f32_pair_list_clone(struct slice_f32_pair_list x) {
    struct slice_f32_pair_list copy = COPY(x);
    return copy;
}
bool slice_f32_pair_list_equal(struct slice_f32_pair_list a, struct slice_f32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_f32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_f32_pair_list_compare(struct slice_f32_pair_list a, struct slice_f32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_f32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_f32_pair_list_option slice_f32_pair_list_option_clone(struct slice_f32_pair_list_option x) {
    struct slice_f32_pair_list_option copy = x;
    if (copy.some) copy.value = slice_f32_pair_list_clone(copy.value);
    return copy;
}
bool slice_f32_pair_list_option_equal(struct slice_f32_pair_list_option a, struct slice_f32_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_f32_pair_list_equal(a.value, b.value));
}
int slice_f32_pair_list_option_compare(struct slice_f32_pair_list_option a, struct slice_f32_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f32_pair_list_compare(a.value, b.value);
}
struct slice_f32_pair slice_f32_pair_clone(struct slice_f32_pair x) {
    return x;
}
bool slice_f32_pair_equal(struct slice_f32_pair a, struct slice_f32_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_f32_pair_compare(struct slice_f32_pair a, struct slice_f32_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_slice_option_pair_list_option slice_slice_option_pair_list_option_clone(struct slice_slice_option_pair_list_option x) {
    struct slice_slice_option_pair_list_option copy = x;
    if (copy.some) copy.value = slice_slice_option_pair_list_clone(copy.value);
    return copy;
}
bool slice_slice_option_pair_list_option_equal(struct slice_slice_option_pair_list_option a, struct slice_slice_option_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_slice_option_pair_list_equal(a.value, b.value));
}
int slice_slice_option_pair_list_option_compare(struct slice_slice_option_pair_list_option a, struct slice_slice_option_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_option_pair_list_compare(a.value, b.value);
}
struct slice_slice_pair_list_option slice_slice_pair_list_option_clone(struct slice_slice_pair_list_option x) {
    struct slice_slice_pair_list_option copy = x;
    if (copy.some) copy.value = slice_slice_pair_list_clone(copy.value);
    return copy;
}
bool slice_slice_pair_list_option_equal(struct slice_slice_pair_list_option a, struct slice_slice_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_slice_pair_list_equal(a.value, b.value));
}
int slice_slice_pair_list_option_compare(struct slice_slice_pair_list_option a, struct slice_slice_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_pair_list_compare(a.value, b.value);
}
struct u16_x299 u16_x299_clone(const struct u16_x299 *x) {
    return *x;
}
bool u16_x299_equal(const struct u16_x299 *a, const struct u16_x299 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x299_compare(const struct u16_x299 *a, const struct u16_x299 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x24 slice_x24_clone(const struct slice_x24 *x) {
    return *x;
}
bool slice_x24_equal(const struct slice_x24 *a, const struct slice_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x24_compare(const struct slice_x24 *a, const struct slice_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_x48 slice_x48_clone(const struct slice_x48 *x) {
    return *x;
}
bool slice_x48_equal(const struct slice_x48 *a, const struct slice_x48 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x48_compare(const struct slice_x48 *a, const struct slice_x48 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_list_bool_pair slice_list_bool_pair_clone(const struct slice_list_bool_pair *x) {
    struct slice_list_bool_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    return copy;
}
bool slice_list_bool_pair_equal(const struct slice_list_bool_pair *a, const struct slice_list_bool_pair *b) {
    return slice_list_equal(a->first, b->first) && a->second == b->second;
}
int slice_list_bool_pair_compare(const struct slice_list_bool_pair *a, const struct slice_list_bool_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct slice_list_bool_pair_option slice_list_bool_pair_option_clone(struct slice_list_bool_pair_option x) {
    struct slice_list_bool_pair_option copy = x;
    if (copy.some) copy.value = slice_list_bool_pair_clone(&copy.value);
    return copy;
}
bool slice_list_bool_pair_option_equal(struct slice_list_bool_pair_option a, struct slice_list_bool_pair_option b) {
    return a.some == b.some && (!a.some || slice_list_bool_pair_equal(&a.value, &b.value));
}
int slice_list_bool_pair_option_compare(struct slice_list_bool_pair_option a, struct slice_list_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_bool_pair_compare(&a.value, &b.value);
}
struct u32_u32_u32_triple_set u32_u32_u32_triple_set_clone(struct u32_u32_u32_triple_set x) {
    struct u32_u32_u32_triple_set copy = COPY(x);
    return copy;
}
bool u32_u32_u32_triple_set_equal(struct u32_u32_u32_triple_set a, struct u32_u32_u32_triple_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_u32_triple_set_compare(struct u32_u32_u32_triple_set a, struct u32_u32_u32_triple_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_option_list_list u64_option_list_list_clone(struct u64_option_list_list x) {
    struct u64_option_list_list copy = COPY(x);
    EACH (item, copy) *item = u64_option_list_clone((*item));
    return copy;
}
bool u64_option_list_list_equal(struct u64_option_list_list a, struct u64_option_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_option_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_option_list_list_compare(struct u64_option_list_list a, struct u64_option_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_option_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u64_map u32_u64_map_clone(struct u32_u64_map x) {
    struct u32_u64_map copy = COPY(x);
    return copy;
}
bool u32_u64_map_equal(struct u32_u64_map a, struct u32_u64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u64_map_compare(struct u32_u64_map a, struct u32_u64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_slice_pair u8_slice_pair_clone(struct u8_slice_pair x) {
    return x;
}
bool u8_slice_pair_equal(struct u8_slice_pair a, struct u8_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int u8_slice_pair_compare(struct u8_slice_pair a, struct u8_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct u8_slice_pair_option u8_slice_pair_option_clone(struct u8_slice_pair_option x) {
    return x;
}
bool u8_slice_pair_option_equal(struct u8_slice_pair_option a, struct u8_slice_pair_option b) {
    return a.some == b.some && (!a.some || u8_slice_pair_equal(a.value, b.value));
}
int u8_slice_pair_option_compare(struct u8_slice_pair_option a, struct u8_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_slice_pair_compare(a.value, b.value);
}
struct size_u32_pair_option size_u32_pair_option_clone(struct size_u32_pair_option x) {
    return x;
}
bool size_u32_pair_option_equal(struct size_u32_pair_option a, struct size_u32_pair_option b) {
    return a.some == b.some && (!a.some || size_u32_pair_equal(a.value, b.value));
}
int size_u32_pair_option_compare(struct size_u32_pair_option a, struct size_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_u32_pair_compare(a.value, b.value);
}
struct f64_f64_slice_triple f64_f64_slice_triple_clone(struct f64_f64_slice_triple x) {
    return x;
}
bool f64_f64_slice_triple_equal(struct f64_f64_slice_triple a, struct f64_f64_slice_triple b) {
    return a.first == b.first && a.second == b.second && slice_equal(a.third, b.third);
}
int f64_f64_slice_triple_compare(struct f64_f64_slice_triple a, struct f64_f64_slice_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_compare(a.third, b.third);
}
struct f64_f64_slice_triple_option f64_f64_slice_triple_option_clone(struct f64_f64_slice_triple_option x) {
    return x;
}
bool f64_f64_slice_triple_option_equal(struct f64_f64_slice_triple_option a, struct f64_f64_slice_triple_option b) {
    return a.some == b.some && (!a.some || f64_f64_slice_triple_equal(a.value, b.value));
}
int f64_f64_slice_triple_option_compare(struct f64_f64_slice_triple_option a, struct f64_f64_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_slice_triple_compare(a.value, b.value);
}
struct slice_u16_pair_list slice_u16_pair_list_clone(struct slice_u16_pair_list x) {
    struct slice_u16_pair_list copy = COPY(x);
    return copy;
}
bool slice_u16_pair_list_equal(struct slice_u16_pair_list a, struct slice_u16_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u16_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u16_pair_list_compare(struct slice_u16_pair_list a, struct slice_u16_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u16_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u16_pair slice_u16_pair_clone(struct slice_u16_pair x) {
    return x;
}
bool slice_u16_pair_equal(struct slice_u16_pair a, struct slice_u16_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_u16_pair_compare(struct slice_u16_pair a, struct slice_u16_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_slice_slice_bool_slice_tuple_list slice_slice_slice_bool_slice_tuple_list_clone(struct slice_slice_slice_bool_slice_tuple_list x) {
    struct slice_slice_slice_bool_slice_tuple_list copy = COPY(x);
    return copy;
}
bool slice_slice_slice_bool_slice_tuple_list_equal(struct slice_slice_slice_bool_slice_tuple_list a, struct slice_slice_slice_bool_slice_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_slice_bool_slice_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_slice_bool_slice_tuple_list_compare(struct slice_slice_slice_bool_slice_tuple_list a, struct slice_slice_slice_bool_slice_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_slice_bool_slice_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_bool_slice_tuple slice_slice_slice_bool_slice_tuple_clone(const struct slice_slice_slice_bool_slice_tuple *x) {
    return *x;
}
bool slice_slice_slice_bool_slice_tuple_equal(const struct slice_slice_slice_bool_slice_tuple *a, const struct slice_slice_slice_bool_slice_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_equal(a->third, b->third) && a->fourth == b->fourth && slice_equal(a->fifth, b->fifth);
}
int slice_slice_slice_bool_slice_tuple_compare(const struct slice_slice_slice_bool_slice_tuple *a, const struct slice_slice_slice_bool_slice_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = slice_compare(a->third, b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : slice_compare(a->fifth, b->fifth);
}
struct slice_f64_f64_pair_map slice_f64_f64_pair_map_clone(struct slice_f64_f64_pair_map x) {
    struct slice_f64_f64_pair_map copy = COPY(x);
    return copy;
}
bool slice_f64_f64_pair_map_equal(struct slice_f64_f64_pair_map a, struct slice_f64_f64_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && f64_f64_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_f64_f64_pair_map_compare(struct slice_f64_f64_pair_map a, struct slice_f64_f64_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = f64_f64_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_f64_f64_pair_map_pair_list slice_slice_f64_f64_pair_map_pair_list_clone(struct slice_slice_f64_f64_pair_map_pair_list x) {
    struct slice_slice_f64_f64_pair_map_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_f64_f64_pair_map_pair_clone(item);
    return copy;
}
bool slice_slice_f64_f64_pair_map_pair_list_equal(struct slice_slice_f64_f64_pair_map_pair_list a, struct slice_slice_f64_f64_pair_map_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_f64_f64_pair_map_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_f64_f64_pair_map_pair_list_compare(struct slice_slice_f64_f64_pair_map_pair_list a, struct slice_slice_f64_f64_pair_map_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_f64_f64_pair_map_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_f64_f64_pair_map_pair slice_slice_f64_f64_pair_map_pair_clone(const struct slice_slice_f64_f64_pair_map_pair *x) {
    struct slice_slice_f64_f64_pair_map_pair copy = *x;
    copy.second = slice_f64_f64_pair_map_clone(copy.second);
    return copy;
}
bool slice_slice_f64_f64_pair_map_pair_equal(const struct slice_slice_f64_f64_pair_map_pair *a, const struct slice_slice_f64_f64_pair_map_pair *b) {
    return slice_equal(a->first, b->first) && slice_f64_f64_pair_map_equal(a->second, b->second);
}
int slice_slice_f64_f64_pair_map_pair_compare(const struct slice_slice_f64_f64_pair_map_pair *a, const struct slice_slice_f64_f64_pair_map_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_f64_f64_pair_map_compare(a->second, b->second);
}
struct slice_u8_pair_list slice_u8_pair_list_clone(struct slice_u8_pair_list x) {
    struct slice_u8_pair_list copy = COPY(x);
    return copy;
}
bool slice_u8_pair_list_equal(struct slice_u8_pair_list a, struct slice_u8_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u8_pair_list_compare(struct slice_u8_pair_list a, struct slice_u8_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u8_pair slice_u8_pair_clone(struct slice_u8_pair x) {
    return x;
}
bool slice_u8_pair_equal(struct slice_u8_pair a, struct slice_u8_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_u8_pair_compare(struct slice_u8_pair a, struct slice_u8_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u32_u32_u32_tuple_set u32_u32_u32_u32_tuple_set_clone(struct u32_u32_u32_u32_tuple_set x) {
    struct u32_u32_u32_u32_tuple_set copy = COPY(x);
    return copy;
}
bool u32_u32_u32_u32_tuple_set_equal(struct u32_u32_u32_u32_tuple_set a, struct u32_u32_u32_u32_tuple_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_u32_tuple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_u32_u32_tuple_set_compare(struct u32_u32_u32_u32_tuple_set a, struct u32_u32_u32_u32_tuple_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_u32_tuple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_f32_f32_triple f32_f32_f32_triple_clone(struct f32_f32_f32_triple x) {
    return x;
}
bool f32_f32_f32_triple_equal(struct f32_f32_f32_triple a, struct f32_f32_f32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int f32_f32_f32_triple_compare(struct f32_f32_f32_triple a, struct f32_f32_f32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct f32_f32_f32_triple_option f32_f32_f32_triple_option_clone(struct f32_f32_f32_triple_option x) {
    return x;
}
bool f32_f32_f32_triple_option_equal(struct f32_f32_f32_triple_option a, struct f32_f32_f32_triple_option b) {
    return a.some == b.some && (!a.some || f32_f32_f32_triple_equal(a.value, b.value));
}
int f32_f32_f32_triple_option_compare(struct f32_f32_f32_triple_option a, struct f32_f32_f32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_f32_triple_compare(a.value, b.value);
}
struct u8_x4_option u8_x4_option_clone(struct u8_x4_option x) {
    return x;
}
bool u8_x4_option_equal(struct u8_x4_option a, struct u8_x4_option b) {
    return a.some == b.some && (!a.some || u8_x4_equal(&a.value, &b.value));
}
int u8_x4_option_compare(struct u8_x4_option a, struct u8_x4_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_x4_compare(&a.value, &b.value);
}
struct slice_u32_pair_set slice_u32_pair_set_clone(struct slice_u32_pair_set x) {
    struct slice_u32_pair_set copy = COPY(x);
    return copy;
}
bool slice_u32_pair_set_equal(struct slice_u32_pair_set a, struct slice_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u32_pair_set_compare(struct slice_u32_pair_set a, struct slice_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_u32_triple slice_u32_u32_triple_clone(struct slice_u32_u32_triple x) {
    return x;
}
bool slice_u32_u32_triple_equal(struct slice_u32_u32_triple a, struct slice_u32_u32_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slice_u32_u32_triple_compare(struct slice_u32_u32_triple a, struct slice_u32_u32_triple b) {
    int order = slice_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_u32_u32_triple_option slice_u32_u32_triple_option_clone(struct slice_u32_u32_triple_option x) {
    return x;
}
bool slice_u32_u32_triple_option_equal(struct slice_u32_u32_triple_option a, struct slice_u32_u32_triple_option b) {
    return a.some == b.some && (!a.some || slice_u32_u32_triple_equal(a.value, b.value));
}
int slice_u32_u32_triple_option_compare(struct slice_u32_u32_triple_option a, struct slice_u32_u32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u32_u32_triple_compare(a.value, b.value);
}
struct slice_option_x2 slice_option_x2_clone(const struct slice_option_x2 *x) {
    return *x;
}
bool slice_option_x2_equal(const struct slice_option_x2 *a, const struct slice_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x2_compare(const struct slice_option_x2 *a, const struct slice_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_set_pair_list u32_u32_set_pair_list_clone(struct u32_u32_set_pair_list x) {
    struct u32_u32_set_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_u32_set_pair_clone(item);
    return copy;
}
bool u32_u32_set_pair_list_equal(struct u32_u32_set_pair_list a, struct u32_u32_set_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_set_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_u32_set_pair_list_compare(struct u32_u32_set_pair_list a, struct u32_u32_set_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_set_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_set_pair u32_u32_set_pair_clone(const struct u32_u32_set_pair *x) {
    struct u32_u32_set_pair copy = *x;
    copy.second = u32_set_clone(copy.second);
    return copy;
}
bool u32_u32_set_pair_equal(const struct u32_u32_set_pair *a, const struct u32_u32_set_pair *b) {
    return a->first == b->first && u32_set_equal(a->second, b->second);
}
int u32_u32_set_pair_compare(const struct u32_u32_set_pair *a, const struct u32_u32_set_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_set_compare(a->second, b->second);
}
struct size_slice_bool_pair_map size_slice_bool_pair_map_clone(struct size_slice_bool_pair_map x) {
    struct size_slice_bool_pair_map copy = COPY(x);
    return copy;
}
bool size_slice_bool_pair_map_equal(struct size_slice_bool_pair_map a, struct size_slice_bool_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_bool_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_slice_bool_pair_map_compare(struct size_slice_bool_pair_map a, struct size_slice_bool_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_bool_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_slice_option_pair_list slice_option_slice_option_pair_list_clone(struct slice_option_slice_option_pair_list x) {
    struct slice_option_slice_option_pair_list copy = COPY(x);
    return copy;
}
bool slice_option_slice_option_pair_list_equal(struct slice_option_slice_option_pair_list a, struct slice_option_slice_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_slice_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_option_slice_option_pair_list_compare(struct slice_option_slice_option_pair_list a, struct slice_option_slice_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_slice_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_list_list u32_list_list_clone(struct u32_list_list x) {
    struct u32_list_list copy = COPY(x);
    EACH (item, copy) *item = u32_list_clone((*item));
    return copy;
}
bool u32_list_list_equal(struct u32_list_list a, struct u32_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_list_list_compare(struct u32_list_list a, struct u32_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_set_option u32_set_option_clone(struct u32_set_option x) {
    struct u32_set_option copy = x;
    if (copy.some) copy.value = u32_set_clone(copy.value);
    return copy;
}
bool u32_set_option_equal(struct u32_set_option a, struct u32_set_option b) {
    return a.some == b.some && (!a.some || u32_set_equal(a.value, b.value));
}
int u32_set_option_compare(struct u32_set_option a, struct u32_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_set_compare(a.value, b.value);
}
struct size_size_pair_size_list_map size_size_pair_size_list_map_clone(struct size_size_pair_size_list_map x) {
    struct size_size_pair_size_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_list_clone(item->value);
    }
    return copy;
}
bool size_size_pair_size_list_map_equal(struct size_size_pair_size_list_map a, struct size_size_pair_size_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i].key, b.at[i].key) && size_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_pair_size_list_map_compare(struct size_size_pair_size_list_map a, struct size_size_pair_size_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_x16_size_triple slice_size_x16_size_triple_clone(const struct slice_size_x16_size_triple *x) {
    return *x;
}
bool slice_size_x16_size_triple_equal(const struct slice_size_x16_size_triple *a, const struct slice_size_x16_size_triple *b) {
    return slice_equal(a->first, b->first) && size_x16_equal(&a->second, &b->second) && a->third == b->third;
}
int slice_size_x16_size_triple_compare(const struct slice_size_x16_size_triple *a, const struct slice_size_x16_size_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = size_x16_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_size_x16_size_triple_option slice_size_x16_size_triple_option_clone(struct slice_size_x16_size_triple_option x) {
    return x;
}
bool slice_size_x16_size_triple_option_equal(struct slice_size_x16_size_triple_option a, struct slice_size_x16_size_triple_option b) {
    return a.some == b.some && (!a.some || slice_size_x16_size_triple_equal(&a.value, &b.value));
}
int slice_size_x16_size_triple_option_compare(struct slice_size_x16_size_triple_option a, struct slice_size_x16_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_size_x16_size_triple_compare(&a.value, &b.value);
}
struct u64_slice_pair_option u64_slice_pair_option_clone(struct u64_slice_pair_option x) {
    return x;
}
bool u64_slice_pair_option_equal(struct u64_slice_pair_option a, struct u64_slice_pair_option b) {
    return a.some == b.some && (!a.some || u64_slice_pair_equal(a.value, b.value));
}
int u64_slice_pair_option_compare(struct u64_slice_pair_option a, struct u64_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_slice_pair_compare(a.value, b.value);
}
struct size_x2_u64_pair_list size_x2_u64_pair_list_clone(struct size_x2_u64_pair_list x) {
    struct size_x2_u64_pair_list copy = COPY(x);
    return copy;
}
bool size_x2_u64_pair_list_equal(struct size_x2_u64_pair_list a, struct size_x2_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_x2_u64_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_x2_u64_pair_list_compare(struct size_x2_u64_pair_list a, struct size_x2_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_x2_u64_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_x2_u64_pair size_x2_u64_pair_clone(const struct size_x2_u64_pair *x) {
    return *x;
}
bool size_x2_u64_pair_equal(const struct size_x2_u64_pair *a, const struct size_x2_u64_pair *b) {
    return size_x2_equal(&a->first, &b->first) && a->second == b->second;
}
int size_x2_u64_pair_compare(const struct size_x2_u64_pair *a, const struct size_x2_u64_pair *b) {
    int order = size_x2_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct i64_i64_pair_list i64_i64_pair_list_clone(struct i64_i64_pair_list x) {
    struct i64_i64_pair_list copy = COPY(x);
    return copy;
}
bool i64_i64_pair_list_equal(struct i64_i64_pair_list a, struct i64_i64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_i64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int i64_i64_pair_list_compare(struct i64_i64_pair_list a, struct i64_i64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_i64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_i64_pair i64_i64_pair_clone(struct i64_i64_pair x) {
    return x;
}
bool i64_i64_pair_equal(struct i64_i64_pair a, struct i64_i64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i64_i64_pair_compare(struct i64_i64_pair a, struct i64_i64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct i32_size_pair i32_size_pair_clone(struct i32_size_pair x) {
    return x;
}
bool i32_size_pair_equal(struct i32_size_pair a, struct i32_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i32_size_pair_compare(struct i32_size_pair a, struct i32_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct i64_option_x2 i64_option_x2_clone(const struct i64_option_x2 *x) {
    return *x;
}
bool i64_option_x2_equal(const struct i64_option_x2 *a, const struct i64_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i64_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i64_option_x2_compare(const struct i64_option_x2 *a, const struct i64_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i64_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i64_x2 i64_x2_clone(const struct i64_x2 *x) {
    return *x;
}
bool i64_x2_equal(const struct i64_x2 *a, const struct i64_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i64_x2_compare(const struct i64_x2 *a, const struct i64_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i64_option_i64_x2_pair_i64_x2_pair_list i64_option_i64_x2_pair_i64_x2_pair_list_clone(struct i64_option_i64_x2_pair_i64_x2_pair_list x) {
    struct i64_option_i64_x2_pair_i64_x2_pair_list copy = COPY(x);
    return copy;
}
bool i64_option_i64_x2_pair_i64_x2_pair_list_equal(struct i64_option_i64_x2_pair_i64_x2_pair_list a, struct i64_option_i64_x2_pair_i64_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_option_i64_x2_pair_i64_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int i64_option_i64_x2_pair_i64_x2_pair_list_compare(struct i64_option_i64_x2_pair_i64_x2_pair_list a, struct i64_option_i64_x2_pair_i64_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_option_i64_x2_pair_i64_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_option_i64_x2_pair i64_option_i64_x2_pair_clone(const struct i64_option_i64_x2_pair *x) {
    return *x;
}
bool i64_option_i64_x2_pair_equal(const struct i64_option_i64_x2_pair *a, const struct i64_option_i64_x2_pair *b) {
    return i64_option_equal(a->first, b->first) && i64_x2_equal(&a->second, &b->second);
}
int i64_option_i64_x2_pair_compare(const struct i64_option_i64_x2_pair *a, const struct i64_option_i64_x2_pair *b) {
    int order = i64_option_compare(a->first, b->first);
    return order ? order : i64_x2_compare(&a->second, &b->second);
}
struct i64_option_i64_x2_pair_i64_x2_pair i64_option_i64_x2_pair_i64_x2_pair_clone(const struct i64_option_i64_x2_pair_i64_x2_pair *x) {
    return *x;
}
bool i64_option_i64_x2_pair_i64_x2_pair_equal(const struct i64_option_i64_x2_pair_i64_x2_pair *a, const struct i64_option_i64_x2_pair_i64_x2_pair *b) {
    return i64_option_i64_x2_pair_equal(&a->first, &b->first) && i64_x2_equal(&a->second, &b->second);
}
int i64_option_i64_x2_pair_i64_x2_pair_compare(const struct i64_option_i64_x2_pair_i64_x2_pair *a, const struct i64_option_i64_x2_pair_i64_x2_pair *b) {
    int order = i64_option_i64_x2_pair_compare(&a->first, &b->first);
    return order ? order : i64_x2_compare(&a->second, &b->second);
}
struct u128_size_u64_triple u128_size_u64_triple_clone(struct u128_size_u64_triple x) {
    return x;
}
bool u128_size_u64_triple_equal(struct u128_size_u64_triple a, struct u128_size_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u128_size_u64_triple_compare(struct u128_size_u64_triple a, struct u128_size_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u128_size_u64_triple_option u128_size_u64_triple_option_clone(struct u128_size_u64_triple_option x) {
    return x;
}
bool u128_size_u64_triple_option_equal(struct u128_size_u64_triple_option a, struct u128_size_u64_triple_option b) {
    return a.some == b.some && (!a.some || u128_size_u64_triple_equal(a.value, b.value));
}
int u128_size_u64_triple_option_compare(struct u128_size_u64_triple_option a, struct u128_size_u64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u128_size_u64_triple_compare(a.value, b.value);
}
struct i128_i32_pair i128_i32_pair_clone(struct i128_i32_pair x) {
    return x;
}
bool i128_i32_pair_equal(struct i128_i32_pair a, struct i128_i32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i128_i32_pair_compare(struct i128_i32_pair a, struct i128_i32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_bool_pair u8_bool_pair_clone(struct u8_bool_pair x) {
    return x;
}
bool u8_bool_pair_equal(struct u8_bool_pair a, struct u8_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_bool_pair_compare(struct u8_bool_pair a, struct u8_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_bool_pair_option u8_bool_pair_option_clone(struct u8_bool_pair_option x) {
    return x;
}
bool u8_bool_pair_option_equal(struct u8_bool_pair_option a, struct u8_bool_pair_option b) {
    return a.some == b.some && (!a.some || u8_bool_pair_equal(a.value, b.value));
}
int u8_bool_pair_option_compare(struct u8_bool_pair_option a, struct u8_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_bool_pair_compare(a.value, b.value);
}
struct u16_bool_pair_option u16_bool_pair_option_clone(struct u16_bool_pair_option x) {
    return x;
}
bool u16_bool_pair_option_equal(struct u16_bool_pair_option a, struct u16_bool_pair_option b) {
    return a.some == b.some && (!a.some || u16_bool_pair_equal(a.value, b.value));
}
int u16_bool_pair_option_compare(struct u16_bool_pair_option a, struct u16_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_bool_pair_compare(a.value, b.value);
}
struct size_size_size_size_tuple size_size_size_size_tuple_clone(struct size_size_size_size_tuple x) {
    return x;
}
bool size_size_size_size_tuple_equal(struct size_size_size_size_tuple a, struct size_size_size_size_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int size_size_size_size_tuple_compare(struct size_size_size_size_tuple a, struct size_size_size_size_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct size_size_pair_set size_size_pair_set_clone(struct size_size_pair_set x) {
    struct size_size_pair_set copy = COPY(x);
    return copy;
}
bool size_size_pair_set_equal(struct size_size_pair_set a, struct size_size_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_pair_set_compare(struct size_size_pair_set a, struct size_size_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u64_u64_triple size_u64_u64_triple_clone(struct size_u64_u64_triple x) {
    return x;
}
bool size_u64_u64_triple_equal(struct size_u64_u64_triple a, struct size_u64_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_u64_u64_triple_compare(struct size_u64_u64_triple a, struct size_u64_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_u128_u32_triple u32_u128_u32_triple_clone(struct u32_u128_u32_triple x) {
    return x;
}
bool u32_u128_u32_triple_equal(struct u32_u128_u32_triple a, struct u32_u128_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_u128_u32_triple_compare(struct u32_u128_u32_triple a, struct u32_u128_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u64_u64_pair_option u64_u64_pair_option_clone(struct u64_u64_pair_option x) {
    return x;
}
bool u64_u64_pair_option_equal(struct u64_u64_pair_option a, struct u64_u64_pair_option b) {
    return a.some == b.some && (!a.some || u64_u64_pair_equal(a.value, b.value));
}
int u64_u64_pair_option_compare(struct u64_u64_pair_option a, struct u64_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_u64_pair_compare(a.value, b.value);
}
struct u32_x6 u32_x6_clone(const struct u32_x6 *x) {
    return *x;
}
bool u32_x6_equal(const struct u32_x6 *a, const struct u32_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x6_compare(const struct u32_x6 *a, const struct u32_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x816 u8_x816_clone(const struct u8_x816 *x) {
    return *x;
}
bool u8_x816_equal(const struct u8_x816 *a, const struct u8_x816 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x816_compare(const struct u8_x816 *a, const struct u8_x816 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x3240 u8_x3240_clone(const struct u8_x3240 *x) {
    return *x;
}
bool u8_x3240_equal(const struct u8_x3240 *a, const struct u8_x3240 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x3240_compare(const struct u8_x3240 *a, const struct u8_x3240 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x303 u32_x303_clone(const struct u32_x303 *x) {
    return *x;
}
bool u32_x303_equal(const struct u32_x303 *a, const struct u32_x303 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x303_compare(const struct u32_x303 *a, const struct u32_x303 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x694 u8_x694_clone(const struct u8_x694 *x) {
    return *x;
}
bool u8_x694_equal(const struct u8_x694 *a, const struct u8_x694 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x694_compare(const struct u8_x694 *a, const struct u8_x694 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x544 u8_x544_clone(const struct u8_x544 *x) {
    return *x;
}
bool u8_x544_equal(const struct u8_x544 *a, const struct u8_x544 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x544_compare(const struct u8_x544 *a, const struct u8_x544 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x528 u8_x528_clone(const struct u8_x528 *x) {
    return *x;
}
bool u8_x528_equal(const struct u8_x528 *a, const struct u8_x528 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x528_compare(const struct u8_x528 *a, const struct u8_x528 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x62 u32_x62_clone(const struct u32_x62 *x) {
    return *x;
}
bool u32_x62_equal(const struct u32_x62 *a, const struct u32_x62 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x62_compare(const struct u32_x62 *a, const struct u32_x62 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x366 u8_x366_clone(const struct u8_x366 *x) {
    return *x;
}
bool u8_x366_equal(const struct u8_x366 *a, const struct u8_x366 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x366_compare(const struct u8_x366 *a, const struct u8_x366 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_x46 i32_x46_clone(const struct i32_x46 *x) {
    return *x;
}
bool i32_x46_equal(const struct i32_x46 *a, const struct i32_x46 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int i32_x46_compare(const struct i32_x46 *a, const struct i32_x46 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x102 u8_x102_clone(const struct u8_x102 *x) {
    return *x;
}
bool u8_x102_equal(const struct u8_x102 *a, const struct u8_x102 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x102_compare(const struct u8_x102 *a, const struct u8_x102 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x240 u8_x240_clone(const struct u8_x240 *x) {
    return *x;
}
bool u8_x240_equal(const struct u8_x240 *a, const struct u8_x240 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x240_compare(const struct u8_x240 *a, const struct u8_x240 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x400 u8_x400_clone(const struct u8_x400 *x) {
    return *x;
}
bool u8_x400_equal(const struct u8_x400 *a, const struct u8_x400 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x400_compare(const struct u8_x400 *a, const struct u8_x400 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1904 u8_x1904_clone(const struct u8_x1904 *x) {
    return *x;
}
bool u8_x1904_equal(const struct u8_x1904 *a, const struct u8_x1904 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1904_compare(const struct u8_x1904 *a, const struct u8_x1904 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x3708 u8_x3708_clone(const struct u8_x3708 *x) {
    return *x;
}
bool u8_x3708_equal(const struct u8_x3708 *a, const struct u8_x3708 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x3708_compare(const struct u8_x3708 *a, const struct u8_x3708 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x448 u32_x448_clone(const struct u32_x448 *x) {
    return *x;
}
bool u32_x448_equal(const struct u32_x448 *a, const struct u32_x448 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x448_compare(const struct u32_x448 *a, const struct u32_x448 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1887 u8_x1887_clone(const struct u8_x1887 *x) {
    return *x;
}
bool u8_x1887_equal(const struct u8_x1887 *a, const struct u8_x1887 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1887_compare(const struct u8_x1887 *a, const struct u8_x1887 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x4280 u8_x4280_clone(const struct u8_x4280 *x) {
    return *x;
}
bool u8_x4280_equal(const struct u8_x4280 *a, const struct u8_x4280 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x4280_compare(const struct u8_x4280 *a, const struct u8_x4280 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x632 u32_x632_clone(const struct u32_x632 *x) {
    return *x;
}
bool u32_x632_equal(const struct u32_x632 *a, const struct u32_x632 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x632_compare(const struct u32_x632 *a, const struct u32_x632 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1989 u8_x1989_clone(const struct u8_x1989 *x) {
    return *x;
}
bool u8_x1989_equal(const struct u8_x1989 *a, const struct u8_x1989 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1989_compare(const struct u8_x1989 *a, const struct u8_x1989 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x680 u8_x680_clone(const struct u8_x680 *x) {
    return *x;
}
bool u8_x680_equal(const struct u8_x680 *a, const struct u8_x680 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x680_compare(const struct u8_x680 *a, const struct u8_x680 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x896 u8_x896_clone(const struct u8_x896 *x) {
    return *x;
}
bool u8_x896_equal(const struct u8_x896 *a, const struct u8_x896 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x896_compare(const struct u8_x896 *a, const struct u8_x896 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1692 u8_x1692_clone(const struct u8_x1692 *x) {
    return *x;
}
bool u8_x1692_equal(const struct u8_x1692 *a, const struct u8_x1692 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1692_compare(const struct u8_x1692 *a, const struct u8_x1692 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x4440 u8_x4440_clone(const struct u8_x4440 *x) {
    return *x;
}
bool u8_x4440_equal(const struct u8_x4440 *a, const struct u8_x4440 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x4440_compare(const struct u8_x4440 *a, const struct u8_x4440 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x714 u32_x714_clone(const struct u32_x714 *x) {
    return *x;
}
bool u32_x714_equal(const struct u32_x714 *a, const struct u32_x714 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x714_compare(const struct u32_x714 *a, const struct u32_x714 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1877 u8_x1877_clone(const struct u8_x1877 *x) {
    return *x;
}
bool u8_x1877_equal(const struct u8_x1877 *a, const struct u8_x1877 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1877_compare(const struct u8_x1877 *a, const struct u8_x1877 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x1288 u8_x1288_clone(const struct u8_x1288 *x) {
    return *x;
}
bool u8_x1288_equal(const struct u8_x1288 *a, const struct u8_x1288 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x1288_compare(const struct u8_x1288 *a, const struct u8_x1288 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x91 u32_x91_clone(const struct u32_x91 *x) {
    return *x;
}
bool u32_x91_equal(const struct u32_x91 *a, const struct u32_x91 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x91_compare(const struct u32_x91 *a, const struct u32_x91 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x285 u8_x285_clone(const struct u8_x285 *x) {
    return *x;
}
bool u8_x285_equal(const struct u8_x285 *a, const struct u8_x285 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x285_compare(const struct u8_x285 *a, const struct u8_x285 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_x121 u16_x121_clone(const struct u16_x121 *x) {
    return *x;
}
bool u16_x121_equal(const struct u16_x121 *a, const struct u16_x121 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x121_compare(const struct u16_x121 *a, const struct u16_x121 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scalar_x63 scalar_x63_clone(const struct scalar_x63 *x) {
    return *x;
}
bool scalar_x63_equal(const struct scalar_x63 *a, const struct scalar_x63 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int scalar_x63_compare(const struct scalar_x63 *a, const struct scalar_x63 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x63 u8_x63_clone(const struct u8_x63 *x) {
    return *x;
}
bool u8_x63_equal(const struct u8_x63 *a, const struct u8_x63 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x63_compare(const struct u8_x63 *a, const struct u8_x63 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_x5 bool_x5_clone(const struct bool_x5 *x) {
    return *x;
}
bool bool_x5_equal(const struct bool_x5 *a, const struct bool_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bool_x5_compare(const struct bool_x5 *a, const struct bool_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_size_range_pair size_size_range_pair_clone(struct size_size_range_pair x) {
    return x;
}
bool size_size_range_pair_equal(struct size_size_range_pair a, struct size_size_range_pair b) {
    return a.first == b.first && size_range_equal(a.second, b.second);
}
int size_size_range_pair_compare(struct size_size_range_pair a, struct size_size_range_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : size_range_compare(a.second, b.second);
}
struct size_range_f64_pair size_range_f64_pair_clone(struct size_range_f64_pair x) {
    return x;
}
bool size_range_f64_pair_equal(struct size_range_f64_pair a, struct size_range_f64_pair b) {
    return size_range_equal(a.first, b.first) && a.second == b.second;
}
int size_range_f64_pair_compare(struct size_range_f64_pair a, struct size_range_f64_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_range_f64_pair_option size_range_f64_pair_option_clone(struct size_range_f64_pair_option x) {
    return x;
}
bool size_range_f64_pair_option_equal(struct size_range_f64_pair_option a, struct size_range_f64_pair_option b) {
    return a.some == b.some && (!a.some || size_range_f64_pair_equal(a.value, b.value));
}
int size_range_f64_pair_option_compare(struct size_range_f64_pair_option a, struct size_range_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_range_f64_pair_compare(a.value, b.value);
}
struct size_size_pair_list_option size_size_pair_list_option_clone(struct size_size_pair_list_option x) {
    struct size_size_pair_list_option copy = x;
    if (copy.some) copy.value = size_size_pair_list_clone(copy.value);
    return copy;
}
bool size_size_pair_list_option_equal(struct size_size_pair_list_option a, struct size_size_pair_list_option b) {
    return a.some == b.some && (!a.some || size_size_pair_list_equal(a.value, b.value));
}
int size_size_pair_list_option_compare(struct size_size_pair_list_option a, struct size_size_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_pair_list_compare(a.value, b.value);
}
struct bool_list_option_x2 bool_list_option_x2_clone(const struct bool_list_option_x2 *x) {
    struct bool_list_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = bool_list_option_clone(copy.at[i]);
    return copy;
}
bool bool_list_option_x2_equal(const struct bool_list_option_x2 *a, const struct bool_list_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(bool_list_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int bool_list_option_x2_compare(const struct bool_list_option_x2 *a, const struct bool_list_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = bool_list_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_list_x2 bool_list_x2_clone(const struct bool_list_x2 *x) {
    struct bool_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = bool_list_clone(copy.at[i]);
    return copy;
}
bool bool_list_x2_equal(const struct bool_list_x2 *a, const struct bool_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(bool_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int bool_list_x2_compare(const struct bool_list_x2 *a, const struct bool_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = bool_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_u8_pair size_u8_pair_clone(struct size_u8_pair x) {
    return x;
}
bool size_u8_pair_equal(struct size_u8_pair a, struct size_u8_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_u8_pair_compare(struct size_u8_pair a, struct size_u8_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_u8_pair_option size_u8_pair_option_clone(struct size_u8_pair_option x) {
    return x;
}
bool size_u8_pair_option_equal(struct size_u8_pair_option a, struct size_u8_pair_option b) {
    return a.some == b.some && (!a.some || size_u8_pair_equal(a.value, b.value));
}
int size_u8_pair_option_compare(struct size_u8_pair_option a, struct size_u8_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_u8_pair_compare(a.value, b.value);
}
struct size_x8 size_x8_clone(const struct size_x8 *x) {
    return *x;
}
bool size_x8_equal(const struct size_x8 *a, const struct size_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x8_compare(const struct size_x8 *a, const struct size_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scalar_size_size_option_triple_list_list scalar_size_size_option_triple_list_list_clone(struct scalar_size_size_option_triple_list_list x) {
    struct scalar_size_size_option_triple_list_list copy = COPY(x);
    EACH (item, copy) *item = scalar_size_size_option_triple_list_clone((*item));
    return copy;
}
bool scalar_size_size_option_triple_list_list_equal(struct scalar_size_size_option_triple_list_list a, struct scalar_size_size_option_triple_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_size_size_option_triple_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scalar_size_size_option_triple_list_list_compare(struct scalar_size_size_option_triple_list_list a, struct scalar_size_size_option_triple_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_size_size_option_triple_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_size_size_option_triple_list scalar_size_size_option_triple_list_clone(struct scalar_size_size_option_triple_list x) {
    struct scalar_size_size_option_triple_list copy = COPY(x);
    return copy;
}
bool scalar_size_size_option_triple_list_equal(struct scalar_size_size_option_triple_list a, struct scalar_size_size_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_size_size_option_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scalar_size_size_option_triple_list_compare(struct scalar_size_size_option_triple_list a, struct scalar_size_size_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_size_size_option_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_size_size_option_triple scalar_size_size_option_triple_clone(struct scalar_size_size_option_triple x) {
    return x;
}
bool scalar_size_size_option_triple_equal(struct scalar_size_size_option_triple a, struct scalar_size_size_option_triple b) {
    return a.first == b.first && a.second == b.second && size_option_equal(a.third, b.third);
}
int scalar_size_size_option_triple_compare(struct scalar_size_size_option_triple a, struct scalar_size_size_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : size_option_compare(a.third, b.third);
}
struct scalar_size_map scalar_size_map_clone(struct scalar_size_map x) {
    struct scalar_size_map copy = COPY(x);
    return copy;
}
bool scalar_size_map_equal(struct scalar_size_map a, struct scalar_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int scalar_size_map_compare(struct scalar_size_map a, struct scalar_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_pair_list_list size_size_pair_list_list_clone(struct size_size_pair_list_list x) {
    struct size_size_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = size_size_pair_list_clone((*item));
    return copy;
}
bool size_size_pair_list_list_equal(struct size_size_pair_list_list a, struct size_size_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_pair_list_list_compare(struct size_size_pair_list_list a, struct size_size_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_size_size_option_triple_option scalar_size_size_option_triple_option_clone(struct scalar_size_size_option_triple_option x) {
    return x;
}
bool scalar_size_size_option_triple_option_equal(struct scalar_size_size_option_triple_option a, struct scalar_size_size_option_triple_option b) {
    return a.some == b.some && (!a.some || scalar_size_size_option_triple_equal(a.value, b.value));
}
int scalar_size_size_option_triple_option_compare(struct scalar_size_size_option_triple_option a, struct scalar_size_size_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scalar_size_size_option_triple_compare(a.value, b.value);
}
struct i32_list i32_list_clone(struct i32_list x) {
    struct i32_list copy = COPY(x);
    return copy;
}
bool i32_list_equal(struct i32_list a, struct i32_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int i32_list_compare(struct i32_list a, struct i32_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_x2_x2 size_x2_x2_clone(const struct size_x2_x2 *x) {
    return *x;
}
bool size_x2_x2_equal(const struct size_x2_x2 *a, const struct size_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int size_x2_x2_compare(const struct size_x2_x2 *a, const struct size_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i64_option_i64_pair i64_option_i64_pair_clone(struct i64_option_i64_pair x) {
    return x;
}
bool i64_option_i64_pair_equal(struct i64_option_i64_pair a, struct i64_option_i64_pair b) {
    return i64_option_equal(a.first, b.first) && a.second == b.second;
}
int i64_option_i64_pair_compare(struct i64_option_i64_pair a, struct i64_option_i64_pair b) {
    int order = i64_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_x2_u64_map size_x2_u64_map_clone(struct size_x2_u64_map x) {
    struct size_x2_u64_map copy = COPY(x);
    return copy;
}
bool size_x2_u64_map_equal(struct size_x2_u64_map a, struct size_x2_u64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_x2_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int size_x2_u64_map_compare(struct size_x2_u64_map a, struct size_x2_u64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_x2_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_i64_map i64_i64_map_clone(struct i64_i64_map x) {
    struct i64_i64_map copy = COPY(x);
    return copy;
}
bool i64_i64_map_equal(struct i64_i64_map a, struct i64_i64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int i64_i64_map_compare(struct i64_i64_map a, struct i64_i64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_option_i64_x2_pair_i64_x2_map i64_option_i64_x2_pair_i64_x2_map_clone(struct i64_option_i64_x2_pair_i64_x2_map x) {
    struct i64_option_i64_x2_pair_i64_x2_map copy = COPY(x);
    return copy;
}
bool i64_option_i64_x2_pair_i64_x2_map_equal(struct i64_option_i64_x2_pair_i64_x2_map a, struct i64_option_i64_x2_pair_i64_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_option_i64_x2_pair_equal(&a.at[i].key, &b.at[i].key) && i64_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int i64_option_i64_x2_pair_i64_x2_map_compare(struct i64_option_i64_x2_pair_i64_x2_map a, struct i64_option_i64_x2_pair_i64_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_option_i64_x2_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = i64_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_option_x32 size_option_x32_clone(const struct size_option_x32 *x) {
    return *x;
}
bool size_option_x32_equal(const struct size_option_x32 *a, const struct size_option_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_option_x32_compare(const struct size_option_x32 *a, const struct size_option_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_size_option_x32_pair size_size_option_x32_pair_clone(const struct size_size_option_x32_pair *x) {
    return *x;
}
bool size_size_option_x32_pair_equal(const struct size_size_option_x32_pair *a, const struct size_size_option_x32_pair *b) {
    return a->first == b->first && size_option_x32_equal(&a->second, &b->second);
}
int size_size_option_x32_pair_compare(const struct size_size_option_x32_pair *a, const struct size_size_option_x32_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : size_option_x32_compare(&a->second, &b->second);
}
struct size_size_option_x32_pair_option size_size_option_x32_pair_option_clone(struct size_size_option_x32_pair_option x) {
    return x;
}
bool size_size_option_x32_pair_option_equal(struct size_size_option_x32_pair_option a, struct size_size_option_x32_pair_option b) {
    return a.some == b.some && (!a.some || size_size_option_x32_pair_equal(&a.value, &b.value));
}
int size_size_option_x32_pair_option_compare(struct size_size_option_x32_pair_option a, struct size_size_option_x32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_option_x32_pair_compare(&a.value, &b.value);
}
struct i64_i64_map_option i64_i64_map_option_clone(struct i64_i64_map_option x) {
    struct i64_i64_map_option copy = x;
    if (copy.some) copy.value = i64_i64_map_clone(copy.value);
    return copy;
}
bool i64_i64_map_option_equal(struct i64_i64_map_option a, struct i64_i64_map_option b) {
    return a.some == b.some && (!a.some || i64_i64_map_equal(a.value, b.value));
}
int i64_i64_map_option_compare(struct i64_i64_map_option a, struct i64_i64_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i64_i64_map_compare(a.value, b.value);
}
struct i64_i64_map_option_x2 i64_i64_map_option_x2_clone(const struct i64_i64_map_option_x2 *x) {
    struct i64_i64_map_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = i64_i64_map_option_clone(copy.at[i]);
    return copy;
}
bool i64_i64_map_option_x2_equal(const struct i64_i64_map_option_x2 *a, const struct i64_i64_map_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i64_i64_map_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i64_i64_map_option_x2_compare(const struct i64_i64_map_option_x2 *a, const struct i64_i64_map_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i64_i64_map_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct bool_size_pair bool_size_pair_clone(struct bool_size_pair x) {
    return x;
}
bool bool_size_pair_equal(struct bool_size_pair a, struct bool_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_size_pair_compare(struct bool_size_pair a, struct bool_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bool_x2_list bool_x2_list_clone(struct bool_x2_list x) {
    struct bool_x2_list copy = COPY(x);
    return copy;
}
bool bool_x2_list_equal(struct bool_x2_list a, struct bool_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bool_x2_list_compare(struct bool_x2_list a, struct bool_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_x2_list_option bool_x2_list_option_clone(struct bool_x2_list_option x) {
    struct bool_x2_list_option copy = x;
    if (copy.some) copy.value = bool_x2_list_clone(copy.value);
    return copy;
}
bool bool_x2_list_option_equal(struct bool_x2_list_option a, struct bool_x2_list_option b) {
    return a.some == b.some && (!a.some || bool_x2_list_equal(a.value, b.value));
}
int bool_x2_list_option_compare(struct bool_x2_list_option a, struct bool_x2_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_x2_list_compare(a.value, b.value);
}
struct i64_range i64_range_clone(struct i64_range x) {
    return x;
}
bool i64_range_equal(struct i64_range a, struct i64_range b) {
    return a.start == b.start && a.end == b.end;
}
int i64_range_compare(struct i64_range a, struct i64_range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct i64_range_option i64_range_option_clone(struct i64_range_option x) {
    return x;
}
bool i64_range_option_equal(struct i64_range_option a, struct i64_range_option b) {
    return a.some == b.some && (!a.some || i64_range_equal(a.value, b.value));
}
int i64_range_option_compare(struct i64_range_option a, struct i64_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i64_range_compare(a.value, b.value);
}
struct size_range_i64_pair_list size_range_i64_pair_list_clone(struct size_range_i64_pair_list x) {
    struct size_range_i64_pair_list copy = COPY(x);
    return copy;
}
bool size_range_i64_pair_list_equal(struct size_range_i64_pair_list a, struct size_range_i64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_i64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_i64_pair_list_compare(struct size_range_i64_pair_list a, struct size_range_i64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_i64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_i64_pair size_range_i64_pair_clone(struct size_range_i64_pair x) {
    return x;
}
bool size_range_i64_pair_equal(struct size_range_i64_pair a, struct size_range_i64_pair b) {
    return size_range_equal(a.first, b.first) && a.second == b.second;
}
int size_range_i64_pair_compare(struct size_range_i64_pair a, struct size_range_i64_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_i64_map size_i64_map_clone(struct size_i64_map x) {
    struct size_i64_map copy = COPY(x);
    return copy;
}
bool size_i64_map_equal(struct size_i64_map a, struct size_i64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int size_i64_map_compare(struct size_i64_map a, struct size_i64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_i64_map_x2 size_i64_map_x2_clone(const struct size_i64_map_x2 *x) {
    struct size_i64_map_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_i64_map_clone(copy.at[i]);
    return copy;
}
bool size_i64_map_x2_equal(const struct size_i64_map_x2 *a, const struct size_i64_map_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_i64_map_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_i64_map_x2_compare(const struct size_i64_map_x2 *a, const struct size_i64_map_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_i64_map_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_i64_map_x2_x2 size_i64_map_x2_x2_clone(const struct size_i64_map_x2_x2 *x) {
    struct size_i64_map_x2_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_i64_map_x2_clone(&copy.at[i]);
    return copy;
}
bool size_i64_map_x2_x2_equal(const struct size_i64_map_x2_x2 *a, const struct size_i64_map_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_i64_map_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int size_i64_map_x2_x2_compare(const struct size_i64_map_x2_x2 *a, const struct size_i64_map_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_i64_map_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct index_test_list index_test_list_clone(struct index_test_list x) {
    struct index_test_list copy = COPY(x);
    return copy;
}
bool index_test_list_equal(struct index_test_list a, struct index_test_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(index_test_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int index_test_list_compare(struct index_test_list a, struct index_test_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = index_test_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct index_test index_test_clone(struct index_test x) {
    return x;
}
bool index_test_equal(struct index_test a, struct index_test b) {
    return a.call == b.call;
}
int index_test_compare(struct index_test a, struct index_test b) {
    return 0;
}
struct size_option_size_pair size_option_size_pair_clone(struct size_option_size_pair x) {
    return x;
}
bool size_option_size_pair_equal(struct size_option_size_pair a, struct size_option_size_pair b) {
    return size_option_equal(a.first, b.first) && a.second == b.second;
}
int size_option_size_pair_compare(struct size_option_size_pair a, struct size_option_size_pair b) {
    int order = size_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_option_size_pair_option size_option_size_pair_option_clone(struct size_option_size_pair_option x) {
    return x;
}
bool size_option_size_pair_option_equal(struct size_option_size_pair_option a, struct size_option_size_pair_option b) {
    return a.some == b.some && (!a.some || size_option_size_pair_equal(a.value, b.value));
}
int size_option_size_pair_option_compare(struct size_option_size_pair_option a, struct size_option_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_option_size_pair_compare(a.value, b.value);
}
struct size_i64_pair size_i64_pair_clone(struct size_i64_pair x) {
    return x;
}
bool size_i64_pair_equal(struct size_i64_pair a, struct size_i64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_i64_pair_compare(struct size_i64_pair a, struct size_i64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_i64_pair_option size_i64_pair_option_clone(struct size_i64_pair_option x) {
    return x;
}
bool size_i64_pair_option_equal(struct size_i64_pair_option a, struct size_i64_pair_option b) {
    return a.some == b.some && (!a.some || size_i64_pair_equal(a.value, b.value));
}
int size_i64_pair_option_compare(struct size_i64_pair_option a, struct size_i64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_i64_pair_compare(a.value, b.value);
}
struct size_size_size_triple_option size_size_size_triple_option_clone(struct size_size_size_triple_option x) {
    return x;
}
bool size_size_size_triple_option_equal(struct size_size_size_triple_option a, struct size_size_size_triple_option b) {
    return a.some == b.some && (!a.some || size_size_size_triple_equal(a.value, b.value));
}
int size_size_size_triple_option_compare(struct size_size_size_triple_option a, struct size_size_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_size_triple_compare(a.value, b.value);
}
struct u32_list_u32_list_pair u32_list_u32_list_pair_clone(const struct u32_list_u32_list_pair *x) {
    struct u32_list_u32_list_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool u32_list_u32_list_pair_equal(const struct u32_list_u32_list_pair *a, const struct u32_list_u32_list_pair *b) {
    return u32_list_equal(a->first, b->first) && u32_list_equal(a->second, b->second);
}
int u32_list_u32_list_pair_compare(const struct u32_list_u32_list_pair *a, const struct u32_list_u32_list_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct size_x3 size_x3_clone(const struct size_x3 *x) {
    return *x;
}
bool size_x3_equal(const struct size_x3 *a, const struct size_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x3_compare(const struct size_x3 *a, const struct size_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_size_pair_list u32_size_pair_list_clone(struct u32_size_pair_list x) {
    struct u32_size_pair_list copy = COPY(x);
    return copy;
}
bool u32_size_pair_list_equal(struct u32_size_pair_list a, struct u32_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_size_pair_list_compare(struct u32_size_pair_list a, struct u32_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_pair_list_option u32_size_pair_list_option_clone(struct u32_size_pair_list_option x) {
    struct u32_size_pair_list_option copy = x;
    if (copy.some) copy.value = u32_size_pair_list_clone(copy.value);
    return copy;
}
bool u32_size_pair_list_option_equal(struct u32_size_pair_list_option a, struct u32_size_pair_list_option b) {
    return a.some == b.some && (!a.some || u32_size_pair_list_equal(a.value, b.value));
}
int u32_size_pair_list_option_compare(struct u32_size_pair_list_option a, struct u32_size_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_size_pair_list_compare(a.value, b.value);
}
struct u32_u32_u32_triple_list u32_u32_u32_triple_list_clone(struct u32_u32_u32_triple_list x) {
    struct u32_u32_u32_triple_list copy = COPY(x);
    return copy;
}
bool u32_u32_u32_triple_list_equal(struct u32_u32_u32_triple_list a, struct u32_u32_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_u32_triple_list_compare(struct u32_u32_u32_triple_list a, struct u32_u32_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f64_x2_map u32_f64_x2_map_clone(struct u32_f64_x2_map x) {
    struct u32_f64_x2_map copy = COPY(x);
    return copy;
}
bool u32_f64_x2_map_equal(struct u32_f64_x2_map a, struct u32_f64_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && f64_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_f64_x2_map_compare(struct u32_f64_x2_map a, struct u32_f64_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = f64_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_x1 u32_u32_pair_x1_clone(const struct u32_u32_pair_x1 *x) {
    return *x;
}
bool u32_u32_pair_x1_equal(const struct u32_u32_pair_x1 *a, const struct u32_u32_pair_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_u32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_u32_pair_x1_compare(const struct u32_u32_pair_x1 *a, const struct u32_u32_pair_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_u32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_option_map u32_u32_option_map_clone(struct u32_u32_option_map x) {
    struct u32_u32_option_map copy = COPY(x);
    return copy;
}
bool u32_u32_option_map_equal(struct u32_u32_option_map a, struct u32_u32_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_option_map_compare(struct u32_u32_option_map a, struct u32_u32_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_clone(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple x) {
    return x;
}
bool u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_equal(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple a, struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth && a.fifth == b.fifth && a.sixth == b.sixth && a.seventh == b.seventh && a.eighth == b.eighth && a.ninth == b.ninth;
}
int u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_compare(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple a, struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    if (!order) order = (a.fourth > b.fourth) - (a.fourth < b.fourth);
    if (!order) order = (a.fifth > b.fifth) - (a.fifth < b.fifth);
    if (!order) order = (a.sixth > b.sixth) - (a.sixth < b.sixth);
    if (!order) order = (a.seventh > b.seventh) - (a.seventh < b.seventh);
    if (!order) order = (a.eighth > b.eighth) - (a.eighth < b.eighth);
    return order ? order : (a.ninth > b.ninth) - (a.ninth < b.ninth);
}
struct unit_slice_result unit_slice_result_clone(const struct unit_slice_result *x) {
    return *x;
}
bool unit_slice_result_equal(const struct unit_slice_result *a, const struct unit_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : slice_equal(a->error, b->error);
}
int unit_slice_result_compare(const struct unit_slice_result *a, const struct unit_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : slice_compare(a->error, b->error);
}
struct slice_option_x2_option slice_option_x2_option_clone(struct slice_option_x2_option x) {
    return x;
}
bool slice_option_x2_option_equal(struct slice_option_x2_option a, struct slice_option_x2_option b) {
    return a.some == b.some && (!a.some || slice_option_x2_equal(&a.value, &b.value));
}
int slice_option_x2_option_compare(struct slice_option_x2_option a, struct slice_option_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_option_x2_compare(&a.value, &b.value);
}
struct size_u32_u64_triple_list size_u32_u64_triple_list_clone(struct size_u32_u64_triple_list x) {
    struct size_u32_u64_triple_list copy = COPY(x);
    return copy;
}
bool size_u32_u64_triple_list_equal(struct size_u32_u64_triple_list a, struct size_u32_u64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u32_u64_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_u32_u64_triple_list_compare(struct size_u32_u64_triple_list a, struct size_u32_u64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u32_u64_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_u64_triple size_u32_u64_triple_clone(struct size_u32_u64_triple x) {
    return x;
}
bool size_u32_u64_triple_equal(struct size_u32_u64_triple a, struct size_u32_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_u32_u64_triple_compare(struct size_u32_u64_triple a, struct size_u32_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_u64_u32_pair_option_map u32_u64_u32_pair_option_map_clone(struct u32_u64_u32_pair_option_map x) {
    struct u32_u64_u32_pair_option_map copy = COPY(x);
    return copy;
}
bool u32_u64_u32_pair_option_map_equal(struct u32_u64_u32_pair_option_map a, struct u32_u64_u32_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_u32_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u64_u32_pair_option_map_compare(struct u32_u64_u32_pair_option_map a, struct u32_u64_u32_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_u32_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_bool_pair_list u32_bool_pair_list_clone(struct u32_bool_pair_list x) {
    struct u32_bool_pair_list copy = COPY(x);
    return copy;
}
bool u32_bool_pair_list_equal(struct u32_bool_pair_list a, struct u32_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_bool_pair_list_compare(struct u32_bool_pair_list a, struct u32_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_size_size_tuple_list size_size_size_size_tuple_list_clone(struct size_size_size_size_tuple_list x) {
    struct size_size_size_size_tuple_list copy = COPY(x);
    return copy;
}
bool size_size_size_size_tuple_list_equal(struct size_size_size_size_tuple_list a, struct size_size_size_size_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_size_size_tuple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_size_size_tuple_list_compare(struct size_size_size_size_tuple_list a, struct size_size_size_size_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_size_size_tuple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_size_pair_x16 u64_size_pair_x16_clone(const struct u64_size_pair_x16 *x) {
    return *x;
}
bool u64_size_pair_x16_equal(const struct u64_size_pair_x16 *a, const struct u64_size_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_size_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_size_pair_x16_compare(const struct u64_size_pair_x16 *a, const struct u64_size_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_size_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_ref_size_pair u8_ref_size_pair_clone(struct u8_ref_size_pair x) {
    return x;
}
bool u8_ref_size_pair_equal(struct u8_ref_size_pair a, struct u8_ref_size_pair b) {
    return (a.first == b.first || (a.first && b.first && (*a.first) == (*b.first))) && a.second == b.second;
}
int u8_ref_size_pair_compare(struct u8_ref_size_pair a, struct u8_ref_size_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ((*a.first) > (*b.first)) - ((*a.first) < (*b.first)));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_u64_pair_option u32_u64_pair_option_clone(struct u32_u64_pair_option x) {
    return x;
}
bool u32_u64_pair_option_equal(struct u32_u64_pair_option a, struct u32_u64_pair_option b) {
    return a.some == b.some && (!a.some || u32_u64_pair_equal(a.value, b.value));
}
int u32_u64_pair_option_compare(struct u32_u64_pair_option a, struct u32_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u64_pair_compare(a.value, b.value);
}
struct bool_bool_u32_u64_pair_option_triple bool_bool_u32_u64_pair_option_triple_clone(struct bool_bool_u32_u64_pair_option_triple x) {
    return x;
}
bool bool_bool_u32_u64_pair_option_triple_equal(struct bool_bool_u32_u64_pair_option_triple a, struct bool_bool_u32_u64_pair_option_triple b) {
    return a.first == b.first && a.second == b.second && u32_u64_pair_option_equal(a.third, b.third);
}
int bool_bool_u32_u64_pair_option_triple_compare(struct bool_bool_u32_u64_pair_option_triple a, struct bool_bool_u32_u64_pair_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : u32_u64_pair_option_compare(a.third, b.third);
}
struct u32_x32 u32_x32_clone(const struct u32_x32 *x) {
    return *x;
}
bool u32_x32_equal(const struct u32_x32 *a, const struct u32_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x32_compare(const struct u32_x32 *a, const struct u32_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_f64_x4_map_slice_f64_x4_map_pair slice_f64_x4_map_slice_f64_x4_map_pair_clone(const struct slice_f64_x4_map_slice_f64_x4_map_pair *x) {
    struct slice_f64_x4_map_slice_f64_x4_map_pair copy = *x;
    copy.first = slice_f64_x4_map_clone(copy.first);
    copy.second = slice_f64_x4_map_clone(copy.second);
    return copy;
}
bool slice_f64_x4_map_slice_f64_x4_map_pair_equal(const struct slice_f64_x4_map_slice_f64_x4_map_pair *a, const struct slice_f64_x4_map_slice_f64_x4_map_pair *b) {
    return slice_f64_x4_map_equal(a->first, b->first) && slice_f64_x4_map_equal(a->second, b->second);
}
int slice_f64_x4_map_slice_f64_x4_map_pair_compare(const struct slice_f64_x4_map_slice_f64_x4_map_pair *a, const struct slice_f64_x4_map_slice_f64_x4_map_pair *b) {
    int order = slice_f64_x4_map_compare(a->first, b->first);
    return order ? order : slice_f64_x4_map_compare(a->second, b->second);
}
struct f32_f32_f32_f32_tuple f32_f32_f32_f32_tuple_clone(struct f32_f32_f32_f32_tuple x) {
    return x;
}
bool f32_f32_f32_f32_tuple_equal(struct f32_f32_f32_f32_tuple a, struct f32_f32_f32_f32_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int f32_f32_f32_f32_tuple_compare(struct f32_f32_f32_f32_tuple a, struct f32_f32_f32_f32_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct f32_f32_f32_f32_tuple_option f32_f32_f32_f32_tuple_option_clone(struct f32_f32_f32_f32_tuple_option x) {
    return x;
}
bool f32_f32_f32_f32_tuple_option_equal(struct f32_f32_f32_f32_tuple_option a, struct f32_f32_f32_f32_tuple_option b) {
    return a.some == b.some && (!a.some || f32_f32_f32_f32_tuple_equal(a.value, b.value));
}
int f32_f32_f32_f32_tuple_option_compare(struct f32_f32_f32_f32_tuple_option a, struct f32_f32_f32_f32_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_f32_f32_tuple_compare(a.value, b.value);
}
struct i64_u32_pair_list i64_u32_pair_list_clone(struct i64_u32_pair_list x) {
    struct i64_u32_pair_list copy = COPY(x);
    return copy;
}
bool i64_u32_pair_list_equal(struct i64_u32_pair_list a, struct i64_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int i64_u32_pair_list_compare(struct i64_u32_pair_list a, struct i64_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_u32_pair_list_option i64_u32_pair_list_option_clone(struct i64_u32_pair_list_option x) {
    struct i64_u32_pair_list_option copy = x;
    if (copy.some) copy.value = i64_u32_pair_list_clone(copy.value);
    return copy;
}
bool i64_u32_pair_list_option_equal(struct i64_u32_pair_list_option a, struct i64_u32_pair_list_option b) {
    return a.some == b.some && (!a.some || i64_u32_pair_list_equal(a.value, b.value));
}
int i64_u32_pair_list_option_compare(struct i64_u32_pair_list_option a, struct i64_u32_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i64_u32_pair_list_compare(a.value, b.value);
}
struct i64_u32_pair i64_u32_pair_clone(struct i64_u32_pair x) {
    return x;
}
bool i64_u32_pair_equal(struct i64_u32_pair a, struct i64_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i64_u32_pair_compare(struct i64_u32_pair a, struct i64_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct i64_u32_pair_x16 i64_u32_pair_x16_clone(const struct i64_u32_pair_x16 *x) {
    return *x;
}
bool i64_u32_pair_x16_equal(const struct i64_u32_pair_x16 *a, const struct i64_u32_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i64_u32_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i64_u32_pair_x16_compare(const struct i64_u32_pair_x16 *a, const struct i64_u32_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i64_u32_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_set_u32_set_pair u32_set_u32_set_pair_clone(const struct u32_set_u32_set_pair *x) {
    struct u32_set_u32_set_pair copy = *x;
    copy.first = u32_set_clone(copy.first);
    copy.second = u32_set_clone(copy.second);
    return copy;
}
bool u32_set_u32_set_pair_equal(const struct u32_set_u32_set_pair *a, const struct u32_set_u32_set_pair *b) {
    return u32_set_equal(a->first, b->first) && u32_set_equal(a->second, b->second);
}
int u32_set_u32_set_pair_compare(const struct u32_set_u32_set_pair *a, const struct u32_set_u32_set_pair *b) {
    int order = u32_set_compare(a->first, b->first);
    return order ? order : u32_set_compare(a->second, b->second);
}
struct u32_list_u32_size_pair_option_pair u32_list_u32_size_pair_option_pair_clone(const struct u32_list_u32_size_pair_option_pair *x) {
    struct u32_list_u32_size_pair_option_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    return copy;
}
bool u32_list_u32_size_pair_option_pair_equal(const struct u32_list_u32_size_pair_option_pair *a, const struct u32_list_u32_size_pair_option_pair *b) {
    return u32_list_equal(a->first, b->first) && u32_size_pair_option_equal(a->second, b->second);
}
int u32_list_u32_size_pair_option_pair_compare(const struct u32_list_u32_size_pair_option_pair *a, const struct u32_list_u32_size_pair_option_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : u32_size_pair_option_compare(a->second, b->second);
}
struct u32_u32_option_u32_triple_list u32_u32_option_u32_triple_list_clone(struct u32_u32_option_u32_triple_list x) {
    struct u32_u32_option_u32_triple_list copy = COPY(x);
    return copy;
}
bool u32_u32_option_u32_triple_list_equal(struct u32_u32_option_u32_triple_list a, struct u32_u32_option_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_option_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_option_u32_triple_list_compare(struct u32_u32_option_u32_triple_list a, struct u32_u32_option_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_option_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_option_u32_triple u32_u32_option_u32_triple_clone(struct u32_u32_option_u32_triple x) {
    return x;
}
bool u32_u32_option_u32_triple_equal(struct u32_u32_option_u32_triple a, struct u32_u32_option_u32_triple b) {
    return a.first == b.first && u32_option_equal(a.second, b.second) && a.third == b.third;
}
int u32_u32_option_u32_triple_compare(struct u32_u32_option_u32_triple a, struct u32_u32_option_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = u32_option_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct size_size_size_pair_map size_size_size_pair_map_clone(struct size_size_size_pair_map x) {
    struct size_size_size_pair_map copy = COPY(x);
    return copy;
}
bool size_size_size_pair_map_equal(struct size_size_size_pair_map a, struct size_size_size_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_size_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_size_pair_map_compare(struct size_size_size_pair_map a, struct size_size_size_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_size_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_size_pair_pair_list size_size_size_pair_pair_list_clone(struct size_size_size_pair_pair_list x) {
    struct size_size_size_pair_pair_list copy = COPY(x);
    return copy;
}
bool size_size_size_pair_pair_list_equal(struct size_size_size_pair_pair_list a, struct size_size_size_pair_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_size_pair_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_size_pair_pair_list_compare(struct size_size_size_pair_pair_list a, struct size_size_size_pair_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_size_pair_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_size_pair_pair size_size_size_pair_pair_clone(struct size_size_size_pair_pair x) {
    return x;
}
bool size_size_size_pair_pair_equal(struct size_size_size_pair_pair a, struct size_size_size_pair_pair b) {
    return a.first == b.first && size_size_pair_equal(a.second, b.second);
}
int size_size_size_pair_pair_compare(struct size_size_size_pair_pair a, struct size_size_size_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : size_size_pair_compare(a.second, b.second);
}
struct u16_u32_x2_pair_list u16_u32_x2_pair_list_clone(struct u16_u32_x2_pair_list x) {
    struct u16_u32_x2_pair_list copy = COPY(x);
    return copy;
}
bool u16_u32_x2_pair_list_equal(struct u16_u32_x2_pair_list a, struct u16_u32_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u32_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u16_u32_x2_pair_list_compare(struct u16_u32_x2_pair_list a, struct u16_u32_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u32_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u32_x2_pair u16_u32_x2_pair_clone(const struct u16_u32_x2_pair *x) {
    return *x;
}
bool u16_u32_x2_pair_equal(const struct u16_u32_x2_pair *a, const struct u16_u32_x2_pair *b) {
    return a->first == b->first && u32_x2_equal(&a->second, &b->second);
}
int u16_u32_x2_pair_compare(const struct u16_u32_x2_pair *a, const struct u16_u32_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_x2_compare(&a->second, &b->second);
}
struct u16_u32_x2_pair_option u16_u32_x2_pair_option_clone(struct u16_u32_x2_pair_option x) {
    return x;
}
bool u16_u32_x2_pair_option_equal(struct u16_u32_x2_pair_option a, struct u16_u32_x2_pair_option b) {
    return a.some == b.some && (!a.some || u16_u32_x2_pair_equal(&a.value, &b.value));
}
int u16_u32_x2_pair_option_compare(struct u16_u32_x2_pair_option a, struct u16_u32_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_u32_x2_pair_compare(&a.value, &b.value);
}
struct u16_u32_pair_list u16_u32_pair_list_clone(struct u16_u32_pair_list x) {
    struct u16_u32_pair_list copy = COPY(x);
    return copy;
}
bool u16_u32_pair_list_equal(struct u16_u32_pair_list a, struct u16_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_u32_pair_list_compare(struct u16_u32_pair_list a, struct u16_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u32_pair u16_u32_pair_clone(struct u16_u32_pair x) {
    return x;
}
bool u16_u32_pair_equal(struct u16_u32_pair a, struct u16_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_u32_pair_compare(struct u16_u32_pair a, struct u16_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u16_u32_pair_option u16_u32_pair_option_clone(struct u16_u32_pair_option x) {
    return x;
}
bool u16_u32_pair_option_equal(struct u16_u32_pair_option a, struct u16_u32_pair_option b) {
    return a.some == b.some && (!a.some || u16_u32_pair_equal(a.value, b.value));
}
int u16_u32_pair_option_compare(struct u16_u32_pair_option a, struct u16_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_u32_pair_compare(a.value, b.value);
}
struct u32_x64_shared_list u32_x64_shared_list_clone(struct u32_x64_shared_list x) {
    struct u32_x64_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool u32_x64_shared_list_equal(struct u32_x64_shared_list a, struct u32_x64_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && u32_x64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int u32_x64_shared_list_compare(struct u32_x64_shared_list a, struct u32_x64_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : u32_x64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_u8_pair_x16 u8_u8_pair_x16_clone(const struct u8_u8_pair_x16 *x) {
    return *x;
}
bool u8_u8_pair_x16_equal(const struct u8_u8_pair_x16 *a, const struct u8_u8_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u8_u8_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u8_u8_pair_x16_compare(const struct u8_u8_pair_x16 *a, const struct u8_u8_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u8_u8_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x13 f32_x13_clone(const struct f32_x13 *x) {
    return *x;
}
bool f32_x13_equal(const struct f32_x13 *a, const struct f32_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x13_compare(const struct f32_x13 *a, const struct f32_x13 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x13_list f32_x13_list_clone(struct f32_x13_list x) {
    struct f32_x13_list copy = COPY(x);
    return copy;
}
bool f32_x13_list_equal(struct f32_x13_list a, struct f32_x13_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_x13_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int f32_x13_list_compare(struct f32_x13_list a, struct f32_x13_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_x13_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_option_f32_pair f32_option_f32_pair_clone(struct f32_option_f32_pair x) {
    return x;
}
bool f32_option_f32_pair_equal(struct f32_option_f32_pair a, struct f32_option_f32_pair b) {
    return f32_option_equal(a.first, b.first) && a.second == b.second;
}
int f32_option_f32_pair_compare(struct f32_option_f32_pair a, struct f32_option_f32_pair b) {
    int order = f32_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f32_x5 f32_x5_clone(const struct f32_x5 *x) {
    return *x;
}
bool f32_x5_equal(const struct f32_x5 *a, const struct f32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x5_compare(const struct f32_x5 *a, const struct f32_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x22 u8_x22_clone(const struct u8_x22 *x) {
    return *x;
}
bool u8_x22_equal(const struct u8_x22 *a, const struct u8_x22 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x22_compare(const struct u8_x22 *a, const struct u8_x22 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_x9 size_x9_clone(const struct size_x9 *x) {
    return *x;
}
bool size_x9_equal(const struct size_x9 *a, const struct size_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x9_compare(const struct size_x9 *a, const struct size_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x9 u8_x9_clone(const struct u8_x9 *x) {
    return *x;
}
bool u8_x9_equal(const struct u8_x9 *a, const struct u8_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x9_compare(const struct u8_x9 *a, const struct u8_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_size_set_map size_size_set_map_clone(struct size_size_set_map x) {
    struct size_size_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_set_clone(item->value);
    }
    return copy;
}
bool size_size_set_map_equal(struct size_size_set_map a, struct size_size_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_set_map_compare(struct size_size_set_map a, struct size_size_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f32_u32_triple u32_f32_u32_triple_clone(struct u32_f32_u32_triple x) {
    return x;
}
bool u32_f32_u32_triple_equal(struct u32_f32_u32_triple a, struct u32_f32_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_f32_u32_triple_compare(struct u32_f32_u32_triple a, struct u32_f32_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_f32_u32_triple_option u32_f32_u32_triple_option_clone(struct u32_f32_u32_triple_option x) {
    return x;
}
bool u32_f32_u32_triple_option_equal(struct u32_f32_u32_triple_option a, struct u32_f32_u32_triple_option b) {
    return a.some == b.some && (!a.some || u32_f32_u32_triple_equal(a.value, b.value));
}
int u32_f32_u32_triple_option_compare(struct u32_f32_u32_triple_option a, struct u32_f32_u32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_f32_u32_triple_compare(a.value, b.value);
}
struct size_x2_option size_x2_option_clone(struct size_x2_option x) {
    return x;
}
bool size_x2_option_equal(struct size_x2_option a, struct size_x2_option b) {
    return a.some == b.some && (!a.some || size_x2_equal(&a.value, &b.value));
}
int size_x2_option_compare(struct size_x2_option a, struct size_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_x2_compare(&a.value, &b.value);
}
struct size_size_option_pair size_size_option_pair_clone(struct size_size_option_pair x) {
    return x;
}
bool size_size_option_pair_equal(struct size_size_option_pair a, struct size_size_option_pair b) {
    return a.first == b.first && size_option_equal(a.second, b.second);
}
int size_size_option_pair_compare(struct size_size_option_pair a, struct size_size_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : size_option_compare(a.second, b.second);
}
struct bool_option_option bool_option_option_clone(struct bool_option_option x) {
    return x;
}
bool bool_option_option_equal(struct bool_option_option a, struct bool_option_option b) {
    return a.some == b.some && (!a.some || bool_option_equal(a.value, b.value));
}
int bool_option_option_compare(struct bool_option_option a, struct bool_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_option_compare(a.value, b.value);
}
struct offset_option offset_option_clone(struct offset_option x) {
    return x;
}
bool offset_option_equal(struct offset_option a, struct offset_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int offset_option_compare(struct offset_option a, struct offset_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bool_slice_option_pair bool_slice_option_pair_clone(struct bool_slice_option_pair x) {
    return x;
}
bool bool_slice_option_pair_equal(struct bool_slice_option_pair a, struct bool_slice_option_pair b) {
    return a.first == b.first && slice_option_equal(a.second, b.second);
}
int bool_slice_option_pair_compare(struct bool_slice_option_pair a, struct bool_slice_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_option_compare(a.second, b.second);
}
struct bool_slice_option_pair_option bool_slice_option_pair_option_clone(struct bool_slice_option_pair_option x) {
    return x;
}
bool bool_slice_option_pair_option_equal(struct bool_slice_option_pair_option a, struct bool_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || bool_slice_option_pair_equal(a.value, b.value));
}
int bool_slice_option_pair_option_compare(struct bool_slice_option_pair_option a, struct bool_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_slice_option_pair_compare(a.value, b.value);
}
struct u64_option_option u64_option_option_clone(struct u64_option_option x) {
    return x;
}
bool u64_option_option_equal(struct u64_option_option a, struct u64_option_option b) {
    return a.some == b.some && (!a.some || u64_option_equal(a.value, b.value));
}
int u64_option_option_compare(struct u64_option_option a, struct u64_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_option_compare(a.value, b.value);
}
struct u64_unit_result u64_unit_result_clone(const struct u64_unit_result *x) {
    return *x;
}
bool u64_unit_result_equal(const struct u64_unit_result *a, const struct u64_unit_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : true;
}
int u64_unit_result_compare(const struct u64_unit_result *a, const struct u64_unit_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : 0;
}
struct u64_unit_result_option u64_unit_result_option_clone(struct u64_unit_result_option x) {
    return x;
}
bool u64_unit_result_option_equal(struct u64_unit_result_option a, struct u64_unit_result_option b) {
    return a.some == b.some && (!a.some || u64_unit_result_equal(&a.value, &b.value));
}
int u64_unit_result_option_compare(struct u64_unit_result_option a, struct u64_unit_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_unit_result_compare(&a.value, &b.value);
}
struct u32_x2_x2 u32_x2_x2_clone(const struct u32_x2_x2 *x) {
    return *x;
}
bool u32_x2_x2_equal(const struct u32_x2_x2 *a, const struct u32_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int u32_x2_x2_compare(const struct u32_x2_x2 *a, const struct u32_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x2_x2_option u32_x2_x2_option_clone(struct u32_x2_x2_option x) {
    return x;
}
bool u32_x2_x2_option_equal(struct u32_x2_x2_option a, struct u32_x2_x2_option b) {
    return a.some == b.some && (!a.some || u32_x2_x2_equal(&a.value, &b.value));
}
int u32_x2_x2_option_compare(struct u32_x2_x2_option a, struct u32_x2_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x2_x2_compare(&a.value, &b.value);
}
struct bool_u64_pair bool_u64_pair_clone(struct bool_u64_pair x) {
    return x;
}
bool bool_u64_pair_equal(struct bool_u64_pair a, struct bool_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_u64_pair_compare(struct bool_u64_pair a, struct bool_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_option_list_option u32_option_list_option_clone(struct u32_option_list_option x) {
    struct u32_option_list_option copy = x;
    if (copy.some) copy.value = u32_option_list_clone(copy.value);
    return copy;
}
bool u32_option_list_option_equal(struct u32_option_list_option a, struct u32_option_list_option b) {
    return a.some == b.some && (!a.some || u32_option_list_equal(a.value, b.value));
}
int u32_option_list_option_compare(struct u32_option_list_option a, struct u32_option_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_option_list_compare(a.value, b.value);
}
struct u32_u32_size_triple_list u32_u32_size_triple_list_clone(struct u32_u32_size_triple_list x) {
    struct u32_u32_size_triple_list copy = COPY(x);
    return copy;
}
bool u32_u32_size_triple_list_equal(struct u32_u32_size_triple_list a, struct u32_u32_size_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_size_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_size_triple_list_compare(struct u32_u32_size_triple_list a, struct u32_u32_size_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_size_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_size_triple u32_u32_size_triple_clone(struct u32_u32_size_triple x) {
    return x;
}
bool u32_u32_size_triple_equal(struct u32_u32_size_triple a, struct u32_u32_size_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_u32_size_triple_compare(struct u32_u32_size_triple a, struct u32_u32_size_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u16_u16_x4_option_i16_x4_triple u16_u16_x4_option_i16_x4_triple_clone(const struct u16_u16_x4_option_i16_x4_triple *x) {
    return *x;
}
bool u16_u16_x4_option_i16_x4_triple_equal(const struct u16_u16_x4_option_i16_x4_triple *a, const struct u16_u16_x4_option_i16_x4_triple *b) {
    return a->first == b->first && u16_x4_option_equal(a->second, b->second) && i16_x4_equal(&a->third, &b->third);
}
int u16_u16_x4_option_i16_x4_triple_compare(const struct u16_u16_x4_option_i16_x4_triple *a, const struct u16_u16_x4_option_i16_x4_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u16_x4_option_compare(a->second, b->second);
    return order ? order : i16_x4_compare(&a->third, &b->third);
}
struct u32_size_pair_option_option u32_size_pair_option_option_clone(struct u32_size_pair_option_option x) {
    return x;
}
bool u32_size_pair_option_option_equal(struct u32_size_pair_option_option a, struct u32_size_pair_option_option b) {
    return a.some == b.some && (!a.some || u32_size_pair_option_equal(a.value, b.value));
}
int u32_size_pair_option_option_compare(struct u32_size_pair_option_option a, struct u32_size_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_size_pair_option_compare(a.value, b.value);
}
struct u32_f64_pair_option u32_f64_pair_option_clone(struct u32_f64_pair_option x) {
    return x;
}
bool u32_f64_pair_option_equal(struct u32_f64_pair_option a, struct u32_f64_pair_option b) {
    return a.some == b.some && (!a.some || u32_f64_pair_equal(a.value, b.value));
}
int u32_f64_pair_option_compare(struct u32_f64_pair_option a, struct u32_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_f64_pair_compare(a.value, b.value);
}
struct i32_x4_i32_x4_i64_i32_option_tuple i32_x4_i32_x4_i64_i32_option_tuple_clone(const struct i32_x4_i32_x4_i64_i32_option_tuple *x) {
    return *x;
}
bool i32_x4_i32_x4_i64_i32_option_tuple_equal(const struct i32_x4_i32_x4_i64_i32_option_tuple *a, const struct i32_x4_i32_x4_i64_i32_option_tuple *b) {
    return i32_x4_equal(&a->first, &b->first) && i32_x4_equal(&a->second, &b->second) && a->third == b->third && i32_option_equal(a->fourth, b->fourth);
}
int i32_x4_i32_x4_i64_i32_option_tuple_compare(const struct i32_x4_i32_x4_i64_i32_option_tuple *a, const struct i32_x4_i32_x4_i64_i32_option_tuple *b) {
    int order = i32_x4_compare(&a->first, &b->first);
    if (!order) order = i32_x4_compare(&a->second, &b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : i32_option_compare(a->fourth, b->fourth);
}
struct u32_option_u32_pair_list u32_option_u32_pair_list_clone(struct u32_option_u32_pair_list x) {
    struct u32_option_u32_pair_list copy = COPY(x);
    return copy;
}
bool u32_option_u32_pair_list_equal(struct u32_option_u32_pair_list a, struct u32_option_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_option_u32_pair_list_compare(struct u32_option_u32_pair_list a, struct u32_option_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_f32_x2_option_pair bool_f32_x2_option_pair_clone(const struct bool_f32_x2_option_pair *x) {
    return *x;
}
bool bool_f32_x2_option_pair_equal(const struct bool_f32_x2_option_pair *a, const struct bool_f32_x2_option_pair *b) {
    return a->first == b->first && f32_x2_option_equal(a->second, b->second);
}
int bool_f32_x2_option_pair_compare(const struct bool_f32_x2_option_pair *a, const struct bool_f32_x2_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f32_x2_option_compare(a->second, b->second);
}
struct u64_size_pair_x9 u64_size_pair_x9_clone(const struct u64_size_pair_x9 *x) {
    return *x;
}
bool u64_size_pair_x9_equal(const struct u64_size_pair_x9 *a, const struct u64_size_pair_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_size_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_size_pair_x9_compare(const struct u64_size_pair_x9 *a, const struct u64_size_pair_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_size_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_f32_pair_option u16_f32_pair_option_clone(struct u16_f32_pair_option x) {
    return x;
}
bool u16_f32_pair_option_equal(struct u16_f32_pair_option a, struct u16_f32_pair_option b) {
    return a.some == b.some && (!a.some || u16_f32_pair_equal(a.value, b.value));
}
int u16_f32_pair_option_compare(struct u16_f32_pair_option a, struct u16_f32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_f32_pair_compare(a.value, b.value);
}
struct f32_x4_option_option f32_x4_option_option_clone(struct f32_x4_option_option x) {
    return x;
}
bool f32_x4_option_option_equal(struct f32_x4_option_option a, struct f32_x4_option_option b) {
    return a.some == b.some && (!a.some || f32_x4_option_equal(a.value, b.value));
}
int f32_x4_option_option_compare(struct f32_x4_option_option a, struct f32_x4_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x4_option_compare(a.value, b.value);
}
struct f32_option_x2 f32_option_x2_clone(const struct f32_option_x2 *x) {
    return *x;
}
bool f32_option_x2_equal(const struct f32_option_x2 *a, const struct f32_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int f32_option_x2_compare(const struct f32_option_x2 *a, const struct f32_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_size_pair_list u64_size_pair_list_clone(struct u64_size_pair_list x) {
    struct u64_size_pair_list copy = COPY(x);
    return copy;
}
bool u64_size_pair_list_equal(struct u64_size_pair_list a, struct u64_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_size_pair_list_compare(struct u64_size_pair_list a, struct u64_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_x11 f32_x11_clone(const struct f32_x11 *x) {
    return *x;
}
bool f32_x11_equal(const struct f32_x11 *a, const struct f32_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f32_x11_compare(const struct f32_x11 *a, const struct f32_x11 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_slice_option_pair_list u64_slice_option_pair_list_clone(struct u64_slice_option_pair_list x) {
    struct u64_slice_option_pair_list copy = COPY(x);
    return copy;
}
bool u64_slice_option_pair_list_equal(struct u64_slice_option_pair_list a, struct u64_slice_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_slice_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_slice_option_pair_list_compare(struct u64_slice_option_pair_list a, struct u64_slice_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_slice_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_slice_option_pair u64_slice_option_pair_clone(struct u64_slice_option_pair x) {
    return x;
}
bool u64_slice_option_pair_equal(struct u64_slice_option_pair a, struct u64_slice_option_pair b) {
    return a.first == b.first && slice_option_equal(a.second, b.second);
}
int u64_slice_option_pair_compare(struct u64_slice_option_pair a, struct u64_slice_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_option_compare(a.second, b.second);
}
struct f64_x23 f64_x23_clone(const struct f64_x23 *x) {
    return *x;
}
bool f64_x23_equal(const struct f64_x23 *a, const struct f64_x23 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int f64_x23_compare(const struct f64_x23 *a, const struct f64_x23 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_size_pair_x16 u32_size_pair_x16_clone(const struct u32_size_pair_x16 *x) {
    return *x;
}
bool u32_size_pair_x16_equal(const struct u32_size_pair_x16 *a, const struct u32_size_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_size_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_size_pair_x16_compare(const struct u32_size_pair_x16 *a, const struct u32_size_pair_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_size_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_x65 u32_x65_clone(const struct u32_x65 *x) {
    return *x;
}
bool u32_x65_equal(const struct u32_x65 *a, const struct u32_x65 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x65_compare(const struct u32_x65 *a, const struct u32_x65 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_list_list u8_list_list_clone(struct u8_list_list x) {
    struct u8_list_list copy = COPY(x);
    EACH (item, copy) *item = u8_list_clone((*item));
    return copy;
}
bool u8_list_list_equal(struct u8_list_list a, struct u8_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_list_list_compare(struct u8_list_list a, struct u8_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_x38 slice_x38_clone(const struct slice_x38 *x) {
    return *x;
}
bool slice_x38_equal(const struct slice_x38 *a, const struct slice_x38 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x38_compare(const struct slice_x38 *a, const struct slice_x38 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_slice_slice_triple_option slice_slice_slice_triple_option_clone(struct slice_slice_slice_triple_option x) {
    return x;
}
bool slice_slice_slice_triple_option_equal(struct slice_slice_slice_triple_option a, struct slice_slice_slice_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_slice_triple_equal(&a.value, &b.value));
}
int slice_slice_slice_triple_option_compare(struct slice_slice_slice_triple_option a, struct slice_slice_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_slice_triple_compare(&a.value, &b.value);
}
struct u8_list_u8_list_pair u8_list_u8_list_pair_clone(const struct u8_list_u8_list_pair *x) {
    struct u8_list_u8_list_pair copy = *x;
    copy.first = u8_list_clone(copy.first);
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool u8_list_u8_list_pair_equal(const struct u8_list_u8_list_pair *a, const struct u8_list_u8_list_pair *b) {
    return u8_list_equal(a->first, b->first) && u8_list_equal(a->second, b->second);
}
int u8_list_u8_list_pair_compare(const struct u8_list_u8_list_pair *a, const struct u8_list_u8_list_pair *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct slice_slice_u32_triple slice_slice_u32_triple_clone(const struct slice_slice_u32_triple *x) {
    return *x;
}
bool slice_slice_u32_triple_equal(const struct slice_slice_u32_triple *a, const struct slice_slice_u32_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third;
}
int slice_slice_u32_triple_compare(const struct slice_slice_u32_triple *a, const struct slice_slice_u32_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_slice_u32_triple_x24 slice_slice_u32_triple_x24_clone(const struct slice_slice_u32_triple_x24 *x) {
    return *x;
}
bool slice_slice_u32_triple_x24_equal(const struct slice_slice_u32_triple_x24 *a, const struct slice_slice_u32_triple_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_slice_u32_triple_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_slice_u32_triple_x24_compare(const struct slice_slice_u32_triple_x24 *a, const struct slice_slice_u32_triple_x24 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_slice_u32_triple_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_x413 u8_x413_clone(const struct u8_x413 *x) {
    return *x;
}
bool u8_x413_equal(const struct u8_x413 *a, const struct u8_x413 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x413_compare(const struct u8_x413 *a, const struct u8_x413 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_u8_list_pair size_u8_list_pair_clone(const struct size_u8_list_pair *x) {
    struct size_u8_list_pair copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool size_u8_list_pair_equal(const struct size_u8_list_pair *a, const struct size_u8_list_pair *b) {
    return a->first == b->first && u8_list_equal(a->second, b->second);
}
int size_u8_list_pair_compare(const struct size_u8_list_pair *a, const struct size_u8_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct size_slice_list_map size_slice_list_map_clone(struct size_slice_list_map x) {
    struct size_slice_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_list_clone(item->value);
    }
    return copy;
}
bool size_slice_list_map_equal(struct size_slice_list_map a, struct size_slice_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_slice_list_map_compare(struct size_slice_list_map a, struct size_slice_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_slice_list_map_x1 size_slice_list_map_x1_clone(const struct size_slice_list_map_x1 *x) {
    struct size_slice_list_map_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_slice_list_map_clone(copy.at[i]);
    return copy;
}
bool size_slice_list_map_x1_equal(const struct size_slice_list_map_x1 *a, const struct size_slice_list_map_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_slice_list_map_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_slice_list_map_x1_compare(const struct size_slice_list_map_x1 *a, const struct size_slice_list_map_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_slice_list_map_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_slice_pair_list_x1 size_slice_pair_list_x1_clone(const struct size_slice_pair_list_x1 *x) {
    struct size_slice_pair_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_slice_pair_list_clone(copy.at[i]);
    return copy;
}
bool size_slice_pair_list_x1_equal(const struct size_slice_pair_list_x1 *a, const struct size_slice_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_slice_pair_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_slice_pair_list_x1_compare(const struct size_slice_pair_list_x1 *a, const struct size_slice_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_slice_pair_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_u32_option_pair_list size_u32_option_pair_list_clone(struct size_u32_option_pair_list x) {
    struct size_u32_option_pair_list copy = COPY(x);
    return copy;
}
bool size_u32_option_pair_list_equal(struct size_u32_option_pair_list a, struct size_u32_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u32_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_u32_option_pair_list_compare(struct size_u32_option_pair_list a, struct size_u32_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u32_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_option_pair_list_x1 size_u32_option_pair_list_x1_clone(const struct size_u32_option_pair_list_x1 *x) {
    struct size_u32_option_pair_list_x1 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_u32_option_pair_list_clone(copy.at[i]);
    return copy;
}
bool size_u32_option_pair_list_x1_equal(const struct size_u32_option_pair_list_x1 *a, const struct size_u32_option_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_u32_option_pair_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_u32_option_pair_list_x1_compare(const struct size_u32_option_pair_list_x1 *a, const struct size_u32_option_pair_list_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_u32_option_pair_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_u32_option_pair size_u32_option_pair_clone(struct size_u32_option_pair x) {
    return x;
}
bool size_u32_option_pair_equal(struct size_u32_option_pair a, struct size_u32_option_pair b) {
    return a.first == b.first && u32_option_equal(a.second, b.second);
}
int size_u32_option_pair_compare(struct size_u32_option_pair a, struct size_u32_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_option_compare(a.second, b.second);
}
struct size_size_size_pair_map_option size_size_size_pair_map_option_clone(struct size_size_size_pair_map_option x) {
    struct size_size_size_pair_map_option copy = x;
    if (copy.some) copy.value = size_size_size_pair_map_clone(copy.value);
    return copy;
}
bool size_size_size_pair_map_option_equal(struct size_size_size_pair_map_option a, struct size_size_size_pair_map_option b) {
    return a.some == b.some && (!a.some || size_size_size_pair_map_equal(a.value, b.value));
}
int size_size_size_pair_map_option_compare(struct size_size_size_pair_map_option a, struct size_size_size_pair_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_size_pair_map_compare(a.value, b.value);
}
struct u32_u64_pair_option_list u32_u64_pair_option_list_clone(struct u32_u64_pair_option_list x) {
    struct u32_u64_pair_option_list copy = COPY(x);
    return copy;
}
bool u32_u64_pair_option_list_equal(struct u32_u64_pair_option_list a, struct u32_u64_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u64_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u64_pair_option_list_compare(struct u32_u64_pair_option_list a, struct u32_u64_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u64_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_option_pair_option size_u32_option_pair_option_clone(struct size_u32_option_pair_option x) {
    return x;
}
bool size_u32_option_pair_option_equal(struct size_u32_option_pair_option a, struct size_u32_option_pair_option b) {
    return a.some == b.some && (!a.some || size_u32_option_pair_equal(a.value, b.value));
}
int size_u32_option_pair_option_compare(struct size_u32_option_pair_option a, struct size_u32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_u32_option_pair_compare(a.value, b.value);
}
struct size_slice_u8_triple size_slice_u8_triple_clone(struct size_slice_u8_triple x) {
    return x;
}
bool size_slice_u8_triple_equal(struct size_slice_u8_triple a, struct size_slice_u8_triple b) {
    return a.first == b.first && slice_equal(a.second, b.second) && a.third == b.third;
}
int size_slice_u8_triple_compare(struct size_slice_u8_triple a, struct size_slice_u8_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct size_slice_u8_triple_option size_slice_u8_triple_option_clone(struct size_slice_u8_triple_option x) {
    return x;
}
bool size_slice_u8_triple_option_equal(struct size_slice_u8_triple_option a, struct size_slice_u8_triple_option b) {
    return a.some == b.some && (!a.some || size_slice_u8_triple_equal(a.value, b.value));
}
int size_slice_u8_triple_option_compare(struct size_slice_u8_triple_option a, struct size_slice_u8_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_slice_u8_triple_compare(a.value, b.value);
}
struct slice_json_ref_pair_list slice_json_ref_pair_list_clone(struct slice_json_ref_pair_list x) {
    struct slice_json_ref_pair_list copy = COPY(x);
    return copy;
}
bool slice_json_ref_pair_list_equal(struct slice_json_ref_pair_list a, struct slice_json_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_json_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_json_ref_pair_list_compare(struct slice_json_ref_pair_list a, struct slice_json_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_json_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_json_ref_pair slice_json_ref_pair_clone(struct slice_json_ref_pair x) {
    return x;
}
bool slice_json_ref_pair_equal(struct slice_json_ref_pair a, struct slice_json_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && json_equal((*a.second), (*b.second))));
}
int slice_json_ref_pair_compare(struct slice_json_ref_pair a, struct slice_json_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : json_compare((*a.second), (*b.second)));
}
struct slice_x1 slice_x1_clone(const struct slice_x1 *x) {
    return *x;
}
bool slice_x1_equal(const struct slice_x1 *a, const struct slice_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x1_compare(const struct slice_x1 *a, const struct slice_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_f64_pair size_f64_pair_clone(struct size_f64_pair x) {
    return x;
}
bool size_f64_pair_equal(struct size_f64_pair a, struct size_f64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_f64_pair_compare(struct size_f64_pair a, struct size_f64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_f64_pair_option size_f64_pair_option_clone(struct size_f64_pair_option x) {
    return x;
}
bool size_f64_pair_option_equal(struct size_f64_pair_option a, struct size_f64_pair_option b) {
    return a.some == b.some && (!a.some || size_f64_pair_equal(a.value, b.value));
}
int size_f64_pair_option_compare(struct size_f64_pair_option a, struct size_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_f64_pair_compare(a.value, b.value);
}
struct size_range_x4 size_range_x4_clone(const struct size_range_x4 *x) {
    return *x;
}
bool size_range_x4_equal(const struct size_range_x4 *a, const struct size_range_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_range_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_range_x4_compare(const struct size_range_x4 *a, const struct size_range_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_range_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_list_size_list_pair_map u32_u32_list_size_list_pair_map_clone(struct u32_u32_list_size_list_pair_map x) {
    struct u32_u32_list_size_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_list_size_list_pair_clone(&item->value);
    }
    return copy;
}
bool u32_u32_list_size_list_pair_map_equal(struct u32_u32_list_size_list_pair_map a, struct u32_u32_list_size_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_list_size_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u32_list_size_list_pair_map_compare(struct u32_u32_list_size_list_pair_map a, struct u32_u32_list_size_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_list_size_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_list_size_list_pair u32_list_size_list_pair_clone(const struct u32_list_size_list_pair *x) {
    struct u32_list_size_list_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool u32_list_size_list_pair_equal(const struct u32_list_size_list_pair *a, const struct u32_list_size_list_pair *b) {
    return u32_list_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int u32_list_size_list_pair_compare(const struct u32_list_size_list_pair *a, const struct u32_list_size_list_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct size_u32_list_map size_u32_list_map_clone(struct size_u32_list_map x) {
    struct size_u32_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_list_clone(item->value);
    }
    return copy;
}
bool size_u32_list_map_equal(struct size_u32_list_map a, struct size_u32_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_u32_list_map_compare(struct size_u32_list_map a, struct size_u32_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_u64_triple_list u32_u32_u64_triple_list_clone(struct u32_u32_u64_triple_list x) {
    struct u32_u32_u64_triple_list copy = COPY(x);
    return copy;
}
bool u32_u32_u64_triple_list_equal(struct u32_u32_u64_triple_list a, struct u32_u32_u64_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u64_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_u64_triple_list_compare(struct u32_u32_u64_triple_list a, struct u32_u32_u64_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u64_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_u64_triple u32_u32_u64_triple_clone(struct u32_u32_u64_triple x) {
    return x;
}
bool u32_u32_u64_triple_equal(struct u32_u32_u64_triple a, struct u32_u32_u64_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int u32_u32_u64_triple_compare(struct u32_u32_u64_triple a, struct u32_u32_u64_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_list_mut_slice_list_mut_pair slice_list_mut_slice_list_mut_pair_clone(struct slice_list_mut_slice_list_mut_pair x) {
    return x;
}
bool slice_list_mut_slice_list_mut_pair_equal(struct slice_list_mut_slice_list_mut_pair a, struct slice_list_mut_slice_list_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && slice_list_equal((*a.first), (*b.first)))) && (a.second == b.second || (a.second && b.second && slice_list_equal((*a.second), (*b.second))));
}
int slice_list_mut_slice_list_mut_pair_compare(struct slice_list_mut_slice_list_mut_pair a, struct slice_list_mut_slice_list_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : slice_list_compare((*a.first), (*b.first)));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : slice_list_compare((*a.second), (*b.second)));
}
struct slice_list_mut_slice_list_mut_pair_option slice_list_mut_slice_list_mut_pair_option_clone(struct slice_list_mut_slice_list_mut_pair_option x) {
    return x;
}
bool slice_list_mut_slice_list_mut_pair_option_equal(struct slice_list_mut_slice_list_mut_pair_option a, struct slice_list_mut_slice_list_mut_pair_option b) {
    return a.some == b.some && (!a.some || slice_list_mut_slice_list_mut_pair_equal(a.value, b.value));
}
int slice_list_mut_slice_list_mut_pair_option_compare(struct slice_list_mut_slice_list_mut_pair_option a, struct slice_list_mut_slice_list_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_mut_slice_list_mut_pair_compare(a.value, b.value);
}
struct u8_x21 u8_x21_clone(const struct u8_x21 *x) {
    return *x;
}
bool u8_x21_equal(const struct u8_x21 *a, const struct u8_x21 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x21_compare(const struct u8_x21 *a, const struct u8_x21 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_slice_bool_triple u32_slice_bool_triple_clone(struct u32_slice_bool_triple x) {
    return x;
}
bool u32_slice_bool_triple_equal(struct u32_slice_bool_triple a, struct u32_slice_bool_triple b) {
    return a.first == b.first && slice_equal(a.second, b.second) && a.third == b.third;
}
int u32_slice_bool_triple_compare(struct u32_slice_bool_triple a, struct u32_slice_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u16_option_option u16_option_option_clone(struct u16_option_option x) {
    return x;
}
bool u16_option_option_equal(struct u16_option_option a, struct u16_option_option b) {
    return a.some == b.some && (!a.some || u16_option_equal(a.value, b.value));
}
int u16_option_option_compare(struct u16_option_option a, struct u16_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_option_compare(a.value, b.value);
}
struct slice_slice_u32_size_tuple slice_slice_u32_size_tuple_clone(const struct slice_slice_u32_size_tuple *x) {
    return *x;
}
bool slice_slice_u32_size_tuple_equal(const struct slice_slice_u32_size_tuple *a, const struct slice_slice_u32_size_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third && a->fourth == b->fourth;
}
int slice_slice_u32_size_tuple_compare(const struct slice_slice_u32_size_tuple *a, const struct slice_slice_u32_size_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct u16_slice_pair_list u16_slice_pair_list_clone(struct u16_slice_pair_list x) {
    struct u16_slice_pair_list copy = COPY(x);
    return copy;
}
bool u16_slice_pair_list_equal(struct u16_slice_pair_list a, struct u16_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_slice_pair_list_compare(struct u16_slice_pair_list a, struct u16_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_slice_pair u16_slice_pair_clone(struct u16_slice_pair x) {
    return x;
}
bool u16_slice_pair_equal(struct u16_slice_pair a, struct u16_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int u16_slice_pair_compare(struct u16_slice_pair a, struct u16_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct u16_u32_slice_triple_list u16_u32_slice_triple_list_clone(struct u16_u32_slice_triple_list x) {
    struct u16_u32_slice_triple_list copy = COPY(x);
    return copy;
}
bool u16_u32_slice_triple_list_equal(struct u16_u32_slice_triple_list a, struct u16_u32_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u32_slice_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_u32_slice_triple_list_compare(struct u16_u32_slice_triple_list a, struct u16_u32_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u32_slice_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u32_slice_triple u16_u32_slice_triple_clone(struct u16_u32_slice_triple x) {
    return x;
}
bool u16_u32_slice_triple_equal(struct u16_u32_slice_triple a, struct u16_u32_slice_triple b) {
    return a.first == b.first && a.second == b.second && slice_equal(a.third, b.third);
}
int u16_u32_slice_triple_compare(struct u16_u32_slice_triple a, struct u16_u32_slice_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_compare(a.third, b.third);
}
struct u16_x3 u16_x3_clone(const struct u16_x3 *x) {
    return *x;
}
bool u16_x3_equal(const struct u16_x3 *a, const struct u16_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x3_compare(const struct u16_x3 *a, const struct u16_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_size_pair_set u64_size_pair_set_clone(struct u64_size_pair_set x) {
    struct u64_size_pair_set copy = COPY(x);
    return copy;
}
bool u64_size_pair_set_equal(struct u64_size_pair_set a, struct u64_size_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_size_pair_set_compare(struct u64_size_pair_set a, struct u64_size_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_list_size_list_pair size_list_size_list_pair_clone(const struct size_list_size_list_pair *x) {
    struct size_list_size_list_pair copy = *x;
    copy.first = size_list_clone(copy.first);
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool size_list_size_list_pair_equal(const struct size_list_size_list_pair *a, const struct size_list_size_list_pair *b) {
    return size_list_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int size_list_size_list_pair_compare(const struct size_list_size_list_pair *a, const struct size_list_size_list_pair *b) {
    int order = size_list_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct u32_slice_pair_x2 u32_slice_pair_x2_clone(const struct u32_slice_pair_x2 *x) {
    return *x;
}
bool u32_slice_pair_x2_equal(const struct u32_slice_pair_x2 *a, const struct u32_slice_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u32_slice_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u32_slice_pair_x2_compare(const struct u32_slice_pair_x2 *a, const struct u32_slice_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u32_slice_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_option_u32_slice_pair_x2_pair u32_option_u32_slice_pair_x2_pair_clone(const struct u32_option_u32_slice_pair_x2_pair *x) {
    return *x;
}
bool u32_option_u32_slice_pair_x2_pair_equal(const struct u32_option_u32_slice_pair_x2_pair *a, const struct u32_option_u32_slice_pair_x2_pair *b) {
    return u32_option_equal(a->first, b->first) && u32_slice_pair_x2_equal(&a->second, &b->second);
}
int u32_option_u32_slice_pair_x2_pair_compare(const struct u32_option_u32_slice_pair_x2_pair *a, const struct u32_option_u32_slice_pair_x2_pair *b) {
    int order = u32_option_compare(a->first, b->first);
    return order ? order : u32_slice_pair_x2_compare(&a->second, &b->second);
}
struct u32_option_u32_slice_pair_x2_pair_option u32_option_u32_slice_pair_x2_pair_option_clone(struct u32_option_u32_slice_pair_x2_pair_option x) {
    return x;
}
bool u32_option_u32_slice_pair_x2_pair_option_equal(struct u32_option_u32_slice_pair_x2_pair_option a, struct u32_option_u32_slice_pair_x2_pair_option b) {
    return a.some == b.some && (!a.some || u32_option_u32_slice_pair_x2_pair_equal(&a.value, &b.value));
}
int u32_option_u32_slice_pair_x2_pair_option_compare(struct u32_option_u32_slice_pair_x2_pair_option a, struct u32_option_u32_slice_pair_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_option_u32_slice_pair_x2_pair_compare(&a.value, &b.value);
}
struct f32_x2_f32_x2_f32_triple f32_x2_f32_x2_f32_triple_clone(const struct f32_x2_f32_x2_f32_triple *x) {
    return *x;
}
bool f32_x2_f32_x2_f32_triple_equal(const struct f32_x2_f32_x2_f32_triple *a, const struct f32_x2_f32_x2_f32_triple *b) {
    return f32_x2_equal(&a->first, &b->first) && f32_x2_equal(&a->second, &b->second) && a->third == b->third;
}
int f32_x2_f32_x2_f32_triple_compare(const struct f32_x2_f32_x2_f32_triple *a, const struct f32_x2_f32_x2_f32_triple *b) {
    int order = f32_x2_compare(&a->first, &b->first);
    if (!order) order = f32_x2_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct f32_x2_f32_x2_f32_triple_option f32_x2_f32_x2_f32_triple_option_clone(struct f32_x2_f32_x2_f32_triple_option x) {
    return x;
}
bool f32_x2_f32_x2_f32_triple_option_equal(struct f32_x2_f32_x2_f32_triple_option a, struct f32_x2_f32_x2_f32_triple_option b) {
    return a.some == b.some && (!a.some || f32_x2_f32_x2_f32_triple_equal(&a.value, &b.value));
}
int f32_x2_f32_x2_f32_triple_option_compare(struct f32_x2_f32_x2_f32_triple_option a, struct f32_x2_f32_x2_f32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x2_f32_x2_f32_triple_compare(&a.value, &b.value);
}
struct u32_u32_list_map u32_u32_list_map_clone(struct u32_u32_list_map x) {
    struct u32_u32_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_list_clone(item->value);
    }
    return copy;
}
bool u32_u32_list_map_equal(struct u32_u32_list_map a, struct u32_u32_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_list_map_compare(struct u32_u32_list_map a, struct u32_u32_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dial_reader dial_reader_clone(struct dial_reader x) {
    return x;
}
bool dial_reader_equal(struct dial_reader a, struct dial_reader b) {
    return a.call == b.call;
}
int dial_reader_compare(struct dial_reader a, struct dial_reader b) {
    return 0;
}
struct i64_slice_pair i64_slice_pair_clone(struct i64_slice_pair x) {
    return x;
}
bool i64_slice_pair_equal(struct i64_slice_pair a, struct i64_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int i64_slice_pair_compare(struct i64_slice_pair a, struct i64_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct slice_f64_x2_pair slice_f64_x2_pair_clone(const struct slice_f64_x2_pair *x) {
    return *x;
}
bool slice_f64_x2_pair_equal(const struct slice_f64_x2_pair *a, const struct slice_f64_x2_pair *b) {
    return slice_equal(a->first, b->first) && f64_x2_equal(&a->second, &b->second);
}
int slice_f64_x2_pair_compare(const struct slice_f64_x2_pair *a, const struct slice_f64_x2_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : f64_x2_compare(&a->second, &b->second);
}
struct slice_f64_x2_pair_option slice_f64_x2_pair_option_clone(struct slice_f64_x2_pair_option x) {
    return x;
}
bool slice_f64_x2_pair_option_equal(struct slice_f64_x2_pair_option a, struct slice_f64_x2_pair_option b) {
    return a.some == b.some && (!a.some || slice_f64_x2_pair_equal(&a.value, &b.value));
}
int slice_f64_x2_pair_option_compare(struct slice_f64_x2_pair_option a, struct slice_f64_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_f64_x2_pair_compare(&a.value, &b.value);
}
struct i16_option i16_option_clone(struct i16_option x) {
    return x;
}
bool i16_option_equal(struct i16_option a, struct i16_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int i16_option_compare(struct i16_option a, struct i16_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bool_size_set_pair bool_size_set_pair_clone(const struct bool_size_set_pair *x) {
    struct bool_size_set_pair copy = *x;
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool bool_size_set_pair_equal(const struct bool_size_set_pair *a, const struct bool_size_set_pair *b) {
    return a->first == b->first && size_set_equal(a->second, b->second);
}
int bool_size_set_pair_compare(const struct bool_size_set_pair *a, const struct bool_size_set_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct size_option_size_set_pair size_option_size_set_pair_clone(const struct size_option_size_set_pair *x) {
    struct size_option_size_set_pair copy = *x;
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool size_option_size_set_pair_equal(const struct size_option_size_set_pair *a, const struct size_option_size_set_pair *b) {
    return size_option_equal(a->first, b->first) && size_set_equal(a->second, b->second);
}
int size_option_size_set_pair_compare(const struct size_option_size_set_pair *a, const struct size_option_size_set_pair *b) {
    int order = size_option_compare(a->first, b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct size_slice_option_pair size_slice_option_pair_clone(struct size_slice_option_pair x) {
    return x;
}
bool size_slice_option_pair_equal(struct size_slice_option_pair a, struct size_slice_option_pair b) {
    return a.first == b.first && slice_option_equal(a.second, b.second);
}
int size_slice_option_pair_compare(struct size_slice_option_pair a, struct size_slice_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_option_compare(a.second, b.second);
}
struct slice_x14 slice_x14_clone(const struct slice_x14 *x) {
    return *x;
}
bool slice_x14_equal(const struct slice_x14 *a, const struct slice_x14 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_x14_compare(const struct slice_x14 *a, const struct slice_x14 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_list_option i32_list_option_clone(struct i32_list_option x) {
    struct i32_list_option copy = x;
    if (copy.some) copy.value = i32_list_clone(copy.value);
    return copy;
}
bool i32_list_option_equal(struct i32_list_option a, struct i32_list_option b) {
    return a.some == b.some && (!a.some || i32_list_equal(a.value, b.value));
}
int i32_list_option_compare(struct i32_list_option a, struct i32_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_list_compare(a.value, b.value);
}
struct u16_u8_pair_list u16_u8_pair_list_clone(struct u16_u8_pair_list x) {
    struct u16_u8_pair_list copy = COPY(x);
    return copy;
}
bool u16_u8_pair_list_equal(struct u16_u8_pair_list a, struct u16_u8_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u8_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_u8_pair_list_compare(struct u16_u8_pair_list a, struct u16_u8_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u8_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u8_pair u16_u8_pair_clone(struct u16_u8_pair x) {
    return x;
}
bool u16_u8_pair_equal(struct u16_u8_pair a, struct u16_u8_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_u8_pair_compare(struct u16_u8_pair a, struct u16_u8_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_u16_u32_triple_list slice_u16_u32_triple_list_clone(struct slice_u16_u32_triple_list x) {
    struct slice_u16_u32_triple_list copy = COPY(x);
    return copy;
}
bool slice_u16_u32_triple_list_equal(struct slice_u16_u32_triple_list a, struct slice_u16_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u16_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_u16_u32_triple_list_compare(struct slice_u16_u32_triple_list a, struct slice_u16_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u16_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u16_u32_triple slice_u16_u32_triple_clone(struct slice_u16_u32_triple x) {
    return x;
}
bool slice_u16_u32_triple_equal(struct slice_u16_u32_triple a, struct slice_u16_u32_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int slice_u16_u32_triple_compare(struct slice_u16_u32_triple a, struct slice_u16_u32_triple b) {
    int order = slice_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u16_u64_pair_list u16_u64_pair_list_clone(struct u16_u64_pair_list x) {
    struct u16_u64_pair_list copy = COPY(x);
    return copy;
}
bool u16_u64_pair_list_equal(struct u16_u64_pair_list a, struct u16_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_u64_pair_list_compare(struct u16_u64_pair_list a, struct u16_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u16_u64_pair u16_u64_pair_clone(struct u16_u64_pair x) {
    return x;
}
bool u16_u64_pair_equal(struct u16_u64_pair a, struct u16_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u16_u64_pair_compare(struct u16_u64_pair a, struct u16_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u32_slice_pair_list u32_slice_pair_list_clone(struct u32_slice_pair_list x) {
    struct u32_slice_pair_list copy = COPY(x);
    return copy;
}
bool u32_slice_pair_list_equal(struct u32_slice_pair_list a, struct u32_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_slice_pair_list_compare(struct u32_slice_pair_list a, struct u32_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u8_x2_pair u32_u8_x2_pair_clone(const struct u32_u8_x2_pair *x) {
    return *x;
}
bool u32_u8_x2_pair_equal(const struct u32_u8_x2_pair *a, const struct u32_u8_x2_pair *b) {
    return a->first == b->first && u8_x2_equal(&a->second, &b->second);
}
int u32_u8_x2_pair_compare(const struct u32_u8_x2_pair *a, const struct u32_u8_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u8_x2_compare(&a->second, &b->second);
}
struct u32_u8_x2_pair_option u32_u8_x2_pair_option_clone(struct u32_u8_x2_pair_option x) {
    return x;
}
bool u32_u8_x2_pair_option_equal(struct u32_u8_x2_pair_option a, struct u32_u8_x2_pair_option b) {
    return a.some == b.some && (!a.some || u32_u8_x2_pair_equal(&a.value, &b.value));
}
int u32_u8_x2_pair_option_compare(struct u32_u8_x2_pair_option a, struct u32_u8_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u8_x2_pair_compare(&a.value, &b.value);
}
struct size_size_set_pair_list size_size_set_pair_list_clone(struct size_size_set_pair_list x) {
    struct size_size_set_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_size_set_pair_clone(item);
    return copy;
}
bool size_size_set_pair_list_equal(struct size_size_set_pair_list a, struct size_size_set_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_set_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_size_set_pair_list_compare(struct size_size_set_pair_list a, struct size_size_set_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_set_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_f64_option_pair bool_f64_option_pair_clone(struct bool_f64_option_pair x) {
    return x;
}
bool bool_f64_option_pair_equal(struct bool_f64_option_pair a, struct bool_f64_option_pair b) {
    return a.first == b.first && f64_option_equal(a.second, b.second);
}
int bool_f64_option_pair_compare(struct bool_f64_option_pair a, struct bool_f64_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : f64_option_compare(a.second, b.second);
}
struct size_range_x3 size_range_x3_clone(const struct size_range_x3 *x) {
    return *x;
}
bool size_range_x3_equal(const struct size_range_x3 *a, const struct size_range_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_range_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_range_x3_compare(const struct size_range_x3 *a, const struct size_range_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_range_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_i16_i16_triple_option u32_i16_i16_triple_option_clone(struct u32_i16_i16_triple_option x) {
    return x;
}
bool u32_i16_i16_triple_option_equal(struct u32_i16_i16_triple_option a, struct u32_i16_i16_triple_option b) {
    return a.some == b.some && (!a.some || u32_i16_i16_triple_equal(a.value, b.value));
}
int u32_i16_i16_triple_option_compare(struct u32_i16_i16_triple_option a, struct u32_i16_i16_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_i16_i16_triple_compare(a.value, b.value);
}
struct u16_x512 u16_x512_clone(const struct u16_x512 *x) {
    return *x;
}
bool u16_x512_equal(const struct u16_x512 *a, const struct u16_x512 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u16_x512_compare(const struct u16_x512 *a, const struct u16_x512 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i32_i32_i32_i32_option_tuple i32_i32_i32_i32_option_tuple_clone(struct i32_i32_i32_i32_option_tuple x) {
    return x;
}
bool i32_i32_i32_i32_option_tuple_equal(struct i32_i32_i32_i32_option_tuple a, struct i32_i32_i32_i32_option_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && i32_option_equal(a.fourth, b.fourth);
}
int i32_i32_i32_i32_option_tuple_compare(struct i32_i32_i32_i32_option_tuple a, struct i32_i32_i32_i32_option_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : i32_option_compare(a.fourth, b.fourth);
}
struct i32_i32_i32_i32_option_tuple_option i32_i32_i32_i32_option_tuple_option_clone(struct i32_i32_i32_i32_option_tuple_option x) {
    return x;
}
bool i32_i32_i32_i32_option_tuple_option_equal(struct i32_i32_i32_i32_option_tuple_option a, struct i32_i32_i32_i32_option_tuple_option b) {
    return a.some == b.some && (!a.some || i32_i32_i32_i32_option_tuple_equal(a.value, b.value));
}
int i32_i32_i32_i32_option_tuple_option_compare(struct i32_i32_i32_i32_option_tuple_option a, struct i32_i32_i32_i32_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_i32_i32_i32_option_tuple_compare(a.value, b.value);
}
struct u32_f32_x4_x3_pair u32_f32_x4_x3_pair_clone(const struct u32_f32_x4_x3_pair *x) {
    return *x;
}
bool u32_f32_x4_x3_pair_equal(const struct u32_f32_x4_x3_pair *a, const struct u32_f32_x4_x3_pair *b) {
    return a->first == b->first && f32_x4_x3_equal(&a->second, &b->second);
}
int u32_f32_x4_x3_pair_compare(const struct u32_f32_x4_x3_pair *a, const struct u32_f32_x4_x3_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f32_x4_x3_compare(&a->second, &b->second);
}
struct u32_f32_x4_x3_pair_option u32_f32_x4_x3_pair_option_clone(struct u32_f32_x4_x3_pair_option x) {
    return x;
}
bool u32_f32_x4_x3_pair_option_equal(struct u32_f32_x4_x3_pair_option a, struct u32_f32_x4_x3_pair_option b) {
    return a.some == b.some && (!a.some || u32_f32_x4_x3_pair_equal(&a.value, &b.value));
}
int u32_f32_x4_x3_pair_option_compare(struct u32_f32_x4_x3_pair_option a, struct u32_f32_x4_x3_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_f32_x4_x3_pair_compare(&a.value, &b.value);
}
struct u8_u32_f32_x4_x3_pair_option_pair u8_u32_f32_x4_x3_pair_option_pair_clone(const struct u8_u32_f32_x4_x3_pair_option_pair *x) {
    return *x;
}
bool u8_u32_f32_x4_x3_pair_option_pair_equal(const struct u8_u32_f32_x4_x3_pair_option_pair *a, const struct u8_u32_f32_x4_x3_pair_option_pair *b) {
    return a->first == b->first && u32_f32_x4_x3_pair_option_equal(a->second, b->second);
}
int u8_u32_f32_x4_x3_pair_option_pair_compare(const struct u8_u32_f32_x4_x3_pair_option_pair *a, const struct u8_u32_f32_x4_x3_pair_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_f32_x4_x3_pair_option_compare(a->second, b->second);
}
struct u8_u32_f32_x4_x3_pair_option_pair_option u8_u32_f32_x4_x3_pair_option_pair_option_clone(struct u8_u32_f32_x4_x3_pair_option_pair_option x) {
    return x;
}
bool u8_u32_f32_x4_x3_pair_option_pair_option_equal(struct u8_u32_f32_x4_x3_pair_option_pair_option a, struct u8_u32_f32_x4_x3_pair_option_pair_option b) {
    return a.some == b.some && (!a.some || u8_u32_f32_x4_x3_pair_option_pair_equal(&a.value, &b.value));
}
int u8_u32_f32_x4_x3_pair_option_pair_option_compare(struct u8_u32_f32_x4_x3_pair_option_pair_option a, struct u8_u32_f32_x4_x3_pair_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_u32_f32_x4_x3_pair_option_pair_compare(&a.value, &b.value);
}
struct size_slice_bool_pair_list_map size_slice_bool_pair_list_map_clone(struct size_slice_bool_pair_list_map x) {
    struct size_slice_bool_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_bool_pair_list_clone(item->value);
    }
    return copy;
}
bool size_slice_bool_pair_list_map_equal(struct size_slice_bool_pair_list_map a, struct size_slice_bool_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_bool_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_slice_bool_pair_list_map_compare(struct size_slice_bool_pair_list_map a, struct size_slice_bool_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_bool_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_mut_u32_pair slice_list_mut_u32_pair_clone(struct slice_list_mut_u32_pair x) {
    return x;
}
bool slice_list_mut_u32_pair_equal(struct slice_list_mut_u32_pair a, struct slice_list_mut_u32_pair b) {
    return (a.first == b.first || (a.first && b.first && slice_list_equal((*a.first), (*b.first)))) && a.second == b.second;
}
int slice_list_mut_u32_pair_compare(struct slice_list_mut_u32_pair a, struct slice_list_mut_u32_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : slice_list_compare((*a.first), (*b.first)));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_list_mut_u32_pair_option slice_list_mut_u32_pair_option_clone(struct slice_list_mut_u32_pair_option x) {
    return x;
}
bool slice_list_mut_u32_pair_option_equal(struct slice_list_mut_u32_pair_option a, struct slice_list_mut_u32_pair_option b) {
    return a.some == b.some && (!a.some || slice_list_mut_u32_pair_equal(a.value, b.value));
}
int slice_list_mut_u32_pair_option_compare(struct slice_list_mut_u32_pair_option a, struct slice_list_mut_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_mut_u32_pair_compare(a.value, b.value);
}
struct size_set_size_option_size_option_triple size_set_size_option_size_option_triple_clone(const struct size_set_size_option_size_option_triple *x) {
    struct size_set_size_option_size_option_triple copy = *x;
    copy.first = size_set_clone(copy.first);
    return copy;
}
bool size_set_size_option_size_option_triple_equal(const struct size_set_size_option_size_option_triple *a, const struct size_set_size_option_size_option_triple *b) {
    return size_set_equal(a->first, b->first) && size_option_equal(a->second, b->second) && size_option_equal(a->third, b->third);
}
int size_set_size_option_size_option_triple_compare(const struct size_set_size_option_size_option_triple *a, const struct size_set_size_option_size_option_triple *b) {
    int order = size_set_compare(a->first, b->first);
    if (!order) order = size_option_compare(a->second, b->second);
    return order ? order : size_option_compare(a->third, b->third);
}
struct size_set_size_option_size_option_triple_option size_set_size_option_size_option_triple_option_clone(struct size_set_size_option_size_option_triple_option x) {
    struct size_set_size_option_size_option_triple_option copy = x;
    if (copy.some) copy.value = size_set_size_option_size_option_triple_clone(&copy.value);
    return copy;
}
bool size_set_size_option_size_option_triple_option_equal(struct size_set_size_option_size_option_triple_option a, struct size_set_size_option_size_option_triple_option b) {
    return a.some == b.some && (!a.some || size_set_size_option_size_option_triple_equal(&a.value, &b.value));
}
int size_set_size_option_size_option_triple_option_compare(struct size_set_size_option_size_option_triple_option a, struct size_set_size_option_size_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_set_size_option_size_option_triple_compare(&a.value, &b.value);
}
struct f64_slice_pair f64_slice_pair_clone(struct f64_slice_pair x) {
    return x;
}
bool f64_slice_pair_equal(struct f64_slice_pair a, struct f64_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int f64_slice_pair_compare(struct f64_slice_pair a, struct f64_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct f64_slice_pair_option f64_slice_pair_option_clone(struct f64_slice_pair_option x) {
    return x;
}
bool f64_slice_pair_option_equal(struct f64_slice_pair_option a, struct f64_slice_pair_option b) {
    return a.some == b.some && (!a.some || f64_slice_pair_equal(a.value, b.value));
}
int f64_slice_pair_option_compare(struct f64_slice_pair_option a, struct f64_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_slice_pair_compare(a.value, b.value);
}
struct u32_u32_pair_set u32_u32_pair_set_clone(struct u32_u32_pair_set x) {
    struct u32_u32_pair_set copy = COPY(x);
    return copy;
}
bool u32_u32_pair_set_equal(struct u32_u32_pair_set a, struct u32_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_pair_set_compare(struct u32_u32_pair_set a, struct u32_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_slice_option_pair slice_list_slice_option_pair_clone(const struct slice_list_slice_option_pair *x) {
    struct slice_list_slice_option_pair copy = *x;
    copy.first = slice_list_clone(copy.first);
    return copy;
}
bool slice_list_slice_option_pair_equal(const struct slice_list_slice_option_pair *a, const struct slice_list_slice_option_pair *b) {
    return slice_list_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int slice_list_slice_option_pair_compare(const struct slice_list_slice_option_pair *a, const struct slice_list_slice_option_pair *b) {
    int order = slice_list_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct slice_list_slice_option_pair_option slice_list_slice_option_pair_option_clone(struct slice_list_slice_option_pair_option x) {
    struct slice_list_slice_option_pair_option copy = x;
    if (copy.some) copy.value = slice_list_slice_option_pair_clone(&copy.value);
    return copy;
}
bool slice_list_slice_option_pair_option_equal(struct slice_list_slice_option_pair_option a, struct slice_list_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_list_slice_option_pair_equal(&a.value, &b.value));
}
int slice_list_slice_option_pair_option_compare(struct slice_list_slice_option_pair_option a, struct slice_list_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_list_slice_option_pair_compare(&a.value, &b.value);
}
struct u32_u32_x3_list_pair u32_u32_x3_list_pair_clone(const struct u32_u32_x3_list_pair *x) {
    struct u32_u32_x3_list_pair copy = *x;
    copy.second = u32_x3_list_clone(copy.second);
    return copy;
}
bool u32_u32_x3_list_pair_equal(const struct u32_u32_x3_list_pair *a, const struct u32_u32_x3_list_pair *b) {
    return a->first == b->first && u32_x3_list_equal(a->second, b->second);
}
int u32_u32_x3_list_pair_compare(const struct u32_u32_x3_list_pair *a, const struct u32_u32_x3_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_x3_list_compare(a->second, b->second);
}
struct i32_x4_i32_x4_i64_i32_option_tuple_option i32_x4_i32_x4_i64_i32_option_tuple_option_clone(struct i32_x4_i32_x4_i64_i32_option_tuple_option x) {
    return x;
}
bool i32_x4_i32_x4_i64_i32_option_tuple_option_equal(struct i32_x4_i32_x4_i64_i32_option_tuple_option a, struct i32_x4_i32_x4_i64_i32_option_tuple_option b) {
    return a.some == b.some && (!a.some || i32_x4_i32_x4_i64_i32_option_tuple_equal(&a.value, &b.value));
}
int i32_x4_i32_x4_i64_i32_option_tuple_option_compare(struct i32_x4_i32_x4_i64_i32_option_tuple_option a, struct i32_x4_i32_x4_i64_i32_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x4_i32_x4_i64_i32_option_tuple_compare(&a.value, &b.value);
}
struct bool_u32_pair bool_u32_pair_clone(struct bool_u32_pair x) {
    return x;
}
bool bool_u32_pair_equal(struct bool_u32_pair a, struct bool_u32_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_u32_pair_compare(struct bool_u32_pair a, struct bool_u32_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bool_u32_pair_set bool_u32_pair_set_clone(struct bool_u32_pair_set x) {
    struct bool_u32_pair_set copy = COPY(x);
    return copy;
}
bool bool_u32_pair_set_equal(struct bool_u32_pair_set a, struct bool_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bool_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bool_u32_pair_set_compare(struct bool_u32_pair_set a, struct bool_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bool_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_u32_option_u32_option_list_triple bool_u32_option_u32_option_list_triple_clone(const struct bool_u32_option_u32_option_list_triple *x) {
    struct bool_u32_option_u32_option_list_triple copy = *x;
    copy.third = u32_option_list_clone(copy.third);
    return copy;
}
bool bool_u32_option_u32_option_list_triple_equal(const struct bool_u32_option_u32_option_list_triple *a, const struct bool_u32_option_u32_option_list_triple *b) {
    return a->first == b->first && u32_option_equal(a->second, b->second) && u32_option_list_equal(a->third, b->third);
}
int bool_u32_option_u32_option_list_triple_compare(const struct bool_u32_option_u32_option_list_triple *a, const struct bool_u32_option_u32_option_list_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u32_option_compare(a->second, b->second);
    return order ? order : u32_option_list_compare(a->third, b->third);
}
struct bool_u32_option_u32_option_list_triple_option bool_u32_option_u32_option_list_triple_option_clone(struct bool_u32_option_u32_option_list_triple_option x) {
    struct bool_u32_option_u32_option_list_triple_option copy = x;
    if (copy.some) copy.value = bool_u32_option_u32_option_list_triple_clone(&copy.value);
    return copy;
}
bool bool_u32_option_u32_option_list_triple_option_equal(struct bool_u32_option_u32_option_list_triple_option a, struct bool_u32_option_u32_option_list_triple_option b) {
    return a.some == b.some && (!a.some || bool_u32_option_u32_option_list_triple_equal(&a.value, &b.value));
}
int bool_u32_option_u32_option_list_triple_option_compare(struct bool_u32_option_u32_option_list_triple_option a, struct bool_u32_option_u32_option_list_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_u32_option_u32_option_list_triple_compare(&a.value, &b.value);
}
struct u32_option_slice_option_pair u32_option_slice_option_pair_clone(const struct u32_option_slice_option_pair *x) {
    return *x;
}
bool u32_option_slice_option_pair_equal(const struct u32_option_slice_option_pair *a, const struct u32_option_slice_option_pair *b) {
    return u32_option_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int u32_option_slice_option_pair_compare(const struct u32_option_slice_option_pair *a, const struct u32_option_slice_option_pair *b) {
    int order = u32_option_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct slice_size_option_pair slice_size_option_pair_clone(struct slice_size_option_pair x) {
    return x;
}
bool slice_size_option_pair_equal(struct slice_size_option_pair a, struct slice_size_option_pair b) {
    return slice_equal(a.first, b.first) && size_option_equal(a.second, b.second);
}
int slice_size_option_pair_compare(struct slice_size_option_pair a, struct slice_size_option_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : size_option_compare(a.second, b.second);
}
struct u32_u64_u64_pair_map u32_u64_u64_pair_map_clone(struct u32_u64_u64_pair_map x) {
    struct u32_u64_u64_pair_map copy = COPY(x);
    return copy;
}
bool u32_u64_u64_pair_map_equal(struct u32_u64_u64_pair_map a, struct u32_u64_u64_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_u64_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u64_u64_pair_map_compare(struct u32_u64_u64_pair_map a, struct u32_u64_u64_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_u64_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u64_option_pair_list u64_u64_option_pair_list_clone(struct u64_u64_option_pair_list x) {
    struct u64_u64_option_pair_list copy = COPY(x);
    return copy;
}
bool u64_u64_option_pair_list_equal(struct u64_u64_option_pair_list a, struct u64_u64_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_u64_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_u64_option_pair_list_compare(struct u64_u64_option_pair_list a, struct u64_u64_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_u64_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u64_u64_option_pair_list_pair u64_u64_u64_option_pair_list_pair_clone(const struct u64_u64_u64_option_pair_list_pair *x) {
    struct u64_u64_u64_option_pair_list_pair copy = *x;
    copy.second = u64_u64_option_pair_list_clone(copy.second);
    return copy;
}
bool u64_u64_u64_option_pair_list_pair_equal(const struct u64_u64_u64_option_pair_list_pair *a, const struct u64_u64_u64_option_pair_list_pair *b) {
    return a->first == b->first && u64_u64_option_pair_list_equal(a->second, b->second);
}
int u64_u64_u64_option_pair_list_pair_compare(const struct u64_u64_u64_option_pair_list_pair *a, const struct u64_u64_u64_option_pair_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u64_u64_option_pair_list_compare(a->second, b->second);
}
struct u64_u64_option_pair u64_u64_option_pair_clone(struct u64_u64_option_pair x) {
    return x;
}
bool u64_u64_option_pair_equal(struct u64_u64_option_pair a, struct u64_u64_option_pair b) {
    return a.first == b.first && u64_option_equal(a.second, b.second);
}
int u64_u64_option_pair_compare(struct u64_u64_option_pair a, struct u64_u64_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u64_option_compare(a.second, b.second);
}
struct u32_u64_u32_f32_f32_pair_triple_map u32_u64_u32_f32_f32_pair_triple_map_clone(struct u32_u64_u32_f32_f32_pair_triple_map x) {
    struct u32_u64_u32_f32_f32_pair_triple_map copy = COPY(x);
    return copy;
}
bool u32_u64_u32_f32_f32_pair_triple_map_equal(struct u32_u64_u32_f32_f32_pair_triple_map a, struct u32_u64_u32_f32_f32_pair_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_u32_f32_f32_pair_triple_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u64_u32_f32_f32_pair_triple_map_compare(struct u32_u64_u32_f32_f32_pair_triple_map a, struct u32_u64_u32_f32_f32_pair_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_u32_f32_f32_pair_triple_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_f32_f32_pair_triple u64_u32_f32_f32_pair_triple_clone(struct u64_u32_f32_f32_pair_triple x) {
    return x;
}
bool u64_u32_f32_f32_pair_triple_equal(struct u64_u32_f32_f32_pair_triple a, struct u64_u32_f32_f32_pair_triple b) {
    return a.first == b.first && a.second == b.second && f32_f32_pair_equal(a.third, b.third);
}
int u64_u32_f32_f32_pair_triple_compare(struct u64_u32_f32_f32_pair_triple a, struct u64_u32_f32_f32_pair_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : f32_f32_pair_compare(a.third, b.third);
}
struct u32_u32_u32_slice_option_triple_map u32_u32_u32_slice_option_triple_map_clone(struct u32_u32_u32_slice_option_triple_map x) {
    struct u32_u32_u32_slice_option_triple_map copy = COPY(x);
    return copy;
}
bool u32_u32_u32_slice_option_triple_map_equal(struct u32_u32_u32_slice_option_triple_map a, struct u32_u32_u32_slice_option_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_u32_slice_option_triple_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_u32_slice_option_triple_map_compare(struct u32_u32_u32_slice_option_triple_map a, struct u32_u32_u32_slice_option_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_u32_slice_option_triple_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_slice_option_triple u32_u32_slice_option_triple_clone(struct u32_u32_slice_option_triple x) {
    return x;
}
bool u32_u32_slice_option_triple_equal(struct u32_u32_slice_option_triple a, struct u32_u32_slice_option_triple b) {
    return a.first == b.first && a.second == b.second && slice_option_equal(a.third, b.third);
}
int u32_u32_slice_option_triple_compare(struct u32_u32_slice_option_triple a, struct u32_u32_slice_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_option_compare(a.third, b.third);
}
struct u32_u32_f32_f32_pair_pair_map u32_u32_f32_f32_pair_pair_map_clone(struct u32_u32_f32_f32_pair_pair_map x) {
    struct u32_u32_f32_f32_pair_pair_map copy = COPY(x);
    return copy;
}
bool u32_u32_f32_f32_pair_pair_map_equal(struct u32_u32_f32_f32_pair_pair_map a, struct u32_u32_f32_f32_pair_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_f32_f32_pair_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_f32_f32_pair_pair_map_compare(struct u32_u32_f32_f32_pair_pair_map a, struct u32_u32_f32_f32_pair_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_f32_f32_pair_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f32_f32_pair_pair u32_f32_f32_pair_pair_clone(struct u32_f32_f32_pair_pair x) {
    return x;
}
bool u32_f32_f32_pair_pair_equal(struct u32_f32_f32_pair_pair a, struct u32_f32_f32_pair_pair b) {
    return a.first == b.first && f32_f32_pair_equal(a.second, b.second);
}
int u32_f32_f32_pair_pair_compare(struct u32_f32_f32_pair_pair a, struct u32_f32_f32_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : f32_f32_pair_compare(a.second, b.second);
}
struct slice_u64_set_map slice_u64_set_map_clone(struct slice_u64_set_map x) {
    struct slice_u64_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u64_set_clone(item->value);
    }
    return copy;
}
bool slice_u64_set_map_equal(struct slice_u64_set_map a, struct slice_u64_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u64_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u64_set_map_compare(struct slice_u64_set_map a, struct slice_u64_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u64_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_slice_triple_list u32_slice_slice_triple_list_clone(struct u32_slice_slice_triple_list x) {
    struct u32_slice_slice_triple_list copy = COPY(x);
    return copy;
}
bool u32_slice_slice_triple_list_equal(struct u32_slice_slice_triple_list a, struct u32_slice_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slice_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_slice_slice_triple_list_compare(struct u32_slice_slice_triple_list a, struct u32_slice_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slice_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_slice_triple u32_slice_slice_triple_clone(const struct u32_slice_slice_triple *x) {
    return *x;
}
bool u32_slice_slice_triple_equal(const struct u32_slice_slice_triple *a, const struct u32_slice_slice_triple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int u32_slice_slice_triple_compare(const struct u32_slice_slice_triple *a, const struct u32_slice_slice_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct u32_u64_u32_pair_map u32_u64_u32_pair_map_clone(struct u32_u64_u32_pair_map x) {
    struct u32_u64_u32_pair_map copy = COPY(x);
    return copy;
}
bool u32_u64_u32_pair_map_equal(struct u32_u64_u32_pair_map a, struct u32_u64_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_u32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u64_u32_pair_map_compare(struct u32_u64_u32_pair_map a, struct u32_u64_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_u32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_u32_set_map u64_u32_set_map_clone(struct u64_u32_set_map x) {
    struct u64_u32_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_set_clone(item->value);
    }
    return copy;
}
bool u64_u32_set_map_equal(struct u64_u32_set_map a, struct u64_u32_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_u32_set_map_compare(struct u64_u32_set_map a, struct u64_u32_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_set_map slice_u32_set_map_clone(struct slice_u32_set_map x) {
    struct slice_u32_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_set_clone(item->value);
    }
    return copy;
}
bool slice_u32_set_map_equal(struct slice_u32_set_map a, struct slice_u32_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_set_map_compare(struct slice_u32_set_map a, struct slice_u32_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_option_x2_map u32_slice_option_x2_map_clone(struct u32_slice_option_x2_map x) {
    struct u32_slice_option_x2_map copy = COPY(x);
    return copy;
}
bool u32_slice_option_x2_map_equal(struct u32_slice_option_x2_map a, struct u32_slice_option_x2_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slice_option_x2_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_slice_option_x2_map_compare(struct u32_slice_option_x2_map a, struct u32_slice_option_x2_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slice_option_x2_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_f32_x4_pair u32_f32_x4_pair_clone(const struct u32_f32_x4_pair *x) {
    return *x;
}
bool u32_f32_x4_pair_equal(const struct u32_f32_x4_pair *a, const struct u32_f32_x4_pair *b) {
    return a->first == b->first && f32_x4_equal(&a->second, &b->second);
}
int u32_f32_x4_pair_compare(const struct u32_f32_x4_pair *a, const struct u32_f32_x4_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : f32_x4_compare(&a->second, &b->second);
}
struct u64_bool_pair_option u64_bool_pair_option_clone(struct u64_bool_pair_option x) {
    return x;
}
bool u64_bool_pair_option_equal(struct u64_bool_pair_option a, struct u64_bool_pair_option b) {
    return a.some == b.some && (!a.some || u64_bool_pair_equal(a.value, b.value));
}
int u64_bool_pair_option_compare(struct u64_bool_pair_option a, struct u64_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_bool_pair_compare(a.value, b.value);
}
struct u64_size_u8_x32_pair_map u64_size_u8_x32_pair_map_clone(struct u64_size_u8_x32_pair_map x) {
    struct u64_size_u8_x32_pair_map copy = COPY(x);
    return copy;
}
bool u64_size_u8_x32_pair_map_equal(struct u64_size_u8_x32_pair_map a, struct u64_size_u8_x32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_u8_x32_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_size_u8_x32_pair_map_compare(struct u64_size_u8_x32_pair_map a, struct u64_size_u8_x32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_u8_x32_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u8_x32_pair size_u8_x32_pair_clone(const struct size_u8_x32_pair *x) {
    return *x;
}
bool size_u8_x32_pair_equal(const struct size_u8_x32_pair *a, const struct size_u8_x32_pair *b) {
    return a->first == b->first && u8_x32_equal(&a->second, &b->second);
}
int size_u8_x32_pair_compare(const struct size_u8_x32_pair *a, const struct size_u8_x32_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u8_x32_compare(&a->second, &b->second);
}
struct size_x4 size_x4_clone(const struct size_x4 *x) {
    return *x;
}
bool size_x4_equal(const struct size_x4 *a, const struct size_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x4_compare(const struct size_x4 *a, const struct size_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u8_pair_size_map u32_u8_pair_size_map_clone(struct u32_u8_pair_size_map x) {
    struct u32_u8_pair_size_map copy = COPY(x);
    return copy;
}
bool u32_u8_pair_size_map_equal(struct u32_u8_pair_size_map a, struct u32_u8_pair_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int u32_u8_pair_size_map_compare(struct u32_u8_pair_size_map a, struct u32_u8_pair_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u8_pair_list_set u32_u8_pair_list_set_clone(struct u32_u8_pair_list_set x) {
    struct u32_u8_pair_list_set copy = COPY(x);
    EACH (item, copy) *item = u32_u8_pair_list_clone((*item));
    return copy;
}
bool u32_u8_pair_list_set_equal(struct u32_u8_pair_list_set a, struct u32_u8_pair_list_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u8_pair_list_set_compare(struct u32_u8_pair_list_set a, struct u32_u8_pair_list_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_u64_pair_slice_u32_x2_pair_map u8_u64_pair_slice_u32_x2_pair_map_clone(struct u8_u64_pair_slice_u32_x2_pair_map x) {
    struct u8_u64_pair_slice_u32_x2_pair_map copy = COPY(x);
    return copy;
}
bool u8_u64_pair_slice_u32_x2_pair_map_equal(struct u8_u64_pair_slice_u32_x2_pair_map a, struct u8_u64_pair_slice_u32_x2_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_u64_pair_equal(a.at[i].key, b.at[i].key) && slice_u32_x2_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u8_u64_pair_slice_u32_x2_pair_map_compare(struct u8_u64_pair_slice_u32_x2_pair_map a, struct u8_u64_pair_slice_u32_x2_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_u64_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_u32_x2_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_u64_pair u8_u64_pair_clone(struct u8_u64_pair x) {
    return x;
}
bool u8_u64_pair_equal(struct u8_u64_pair a, struct u8_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_u64_pair_compare(struct u8_u64_pair a, struct u8_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_u32_x2_pair slice_u32_x2_pair_clone(const struct slice_u32_x2_pair *x) {
    return *x;
}
bool slice_u32_x2_pair_equal(const struct slice_u32_x2_pair *a, const struct slice_u32_x2_pair *b) {
    return slice_equal(a->first, b->first) && u32_x2_equal(&a->second, &b->second);
}
int slice_u32_x2_pair_compare(const struct slice_u32_x2_pair *a, const struct slice_u32_x2_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : u32_x2_compare(&a->second, &b->second);
}
struct u32_u32_x2_pair u32_u32_x2_pair_clone(const struct u32_u32_x2_pair *x) {
    return *x;
}
bool u32_u32_x2_pair_equal(const struct u32_u32_x2_pair *a, const struct u32_u32_x2_pair *b) {
    return a->first == b->first && u32_x2_equal(&a->second, &b->second);
}
int u32_u32_x2_pair_compare(const struct u32_u32_x2_pair *a, const struct u32_u32_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_x2_compare(&a->second, &b->second);
}
struct u32_u32_x2_pair_list u32_u32_x2_pair_list_clone(struct u32_u32_x2_pair_list x) {
    struct u32_u32_x2_pair_list copy = COPY(x);
    return copy;
}
bool u32_u32_x2_pair_list_equal(struct u32_u32_x2_pair_list a, struct u32_u32_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_u32_x2_pair_list_compare(struct u32_u32_x2_pair_list a, struct u32_u32_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_x2_pair_list_option u32_u32_x2_pair_list_option_clone(struct u32_u32_x2_pair_list_option x) {
    struct u32_u32_x2_pair_list_option copy = x;
    if (copy.some) copy.value = u32_u32_x2_pair_list_clone(copy.value);
    return copy;
}
bool u32_u32_x2_pair_list_option_equal(struct u32_u32_x2_pair_list_option a, struct u32_u32_x2_pair_list_option b) {
    return a.some == b.some && (!a.some || u32_u32_x2_pair_list_equal(a.value, b.value));
}
int u32_u32_x2_pair_list_option_compare(struct u32_u32_x2_pair_list_option a, struct u32_u32_x2_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_x2_pair_list_compare(a.value, b.value);
}
struct u64_option_x2 u64_option_x2_clone(const struct u64_option_x2 *x) {
    return *x;
}
bool u64_option_x2_equal(const struct u64_option_x2 *a, const struct u64_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_option_x2_compare(const struct u64_option_x2 *a, const struct u64_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x2_list_option f32_x2_list_option_clone(struct f32_x2_list_option x) {
    struct f32_x2_list_option copy = x;
    if (copy.some) copy.value = f32_x2_list_clone(copy.value);
    return copy;
}
bool f32_x2_list_option_equal(struct f32_x2_list_option a, struct f32_x2_list_option b) {
    return a.some == b.some && (!a.some || f32_x2_list_equal(a.value, b.value));
}
int f32_x2_list_option_compare(struct f32_x2_list_option a, struct f32_x2_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_x2_list_compare(a.value, b.value);
}
struct f32_i32_x2_pair f32_i32_x2_pair_clone(const struct f32_i32_x2_pair *x) {
    return *x;
}
bool f32_i32_x2_pair_equal(const struct f32_i32_x2_pair *a, const struct f32_i32_x2_pair *b) {
    return a->first == b->first && i32_x2_equal(&a->second, &b->second);
}
int f32_i32_x2_pair_compare(const struct f32_i32_x2_pair *a, const struct f32_i32_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : i32_x2_compare(&a->second, &b->second);
}
struct i32_i32_pair_option i32_i32_pair_option_clone(struct i32_i32_pair_option x) {
    return x;
}
bool i32_i32_pair_option_equal(struct i32_i32_pair_option a, struct i32_i32_pair_option b) {
    return a.some == b.some && (!a.some || i32_i32_pair_equal(a.value, b.value));
}
int i32_i32_pair_option_compare(struct i32_i32_pair_option a, struct i32_i32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_i32_pair_compare(a.value, b.value);
}
struct i8_size_pair i8_size_pair_clone(struct i8_size_pair x) {
    return x;
}
bool i8_size_pair_equal(struct i8_size_pair a, struct i8_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i8_size_pair_compare(struct i8_size_pair a, struct i8_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct i8_size_pair_option i8_size_pair_option_clone(struct i8_size_pair_option x) {
    return x;
}
bool i8_size_pair_option_equal(struct i8_size_pair_option a, struct i8_size_pair_option b) {
    return a.some == b.some && (!a.some || i8_size_pair_equal(a.value, b.value));
}
int i8_size_pair_option_compare(struct i8_size_pair_option a, struct i8_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i8_size_pair_compare(a.value, b.value);
}
struct i32_mut_x2 i32_mut_x2_clone(const struct i32_mut_x2 *x) {
    return *x;
}
bool i32_mut_x2_equal(const struct i32_mut_x2 *a, const struct i32_mut_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && (*a->at[i]) == (*b->at[i]))))) return false;
    return true;
}
int i32_mut_x2_compare(const struct i32_mut_x2 *a, const struct i32_mut_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : ((*a->at[i]) > (*b->at[i])) - ((*a->at[i]) < (*b->at[i])));
        if (order) return order;
    }
    return 0;
}
struct i32_x4_i32_option_x4_pair_option i32_x4_i32_option_x4_pair_option_clone(struct i32_x4_i32_option_x4_pair_option x) {
    return x;
}
bool i32_x4_i32_option_x4_pair_option_equal(struct i32_x4_i32_option_x4_pair_option a, struct i32_x4_i32_option_x4_pair_option b) {
    return a.some == b.some && (!a.some || i32_x4_i32_option_x4_pair_equal(&a.value, &b.value));
}
int i32_x4_i32_option_x4_pair_option_compare(struct i32_x4_i32_option_x4_pair_option a, struct i32_x4_i32_option_x4_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x4_i32_option_x4_pair_compare(&a.value, &b.value);
}
struct slice_option_x1 slice_option_x1_clone(const struct slice_option_x1 *x) {
    return *x;
}
bool slice_option_x1_equal(const struct slice_option_x1 *a, const struct slice_option_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x1_compare(const struct slice_option_x1 *a, const struct slice_option_x1 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_u32_x2_pair_list slice_u32_x2_pair_list_clone(struct slice_u32_x2_pair_list x) {
    struct slice_u32_x2_pair_list copy = COPY(x);
    return copy;
}
bool slice_u32_x2_pair_list_equal(struct slice_u32_x2_pair_list a, struct slice_u32_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u32_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_u32_x2_pair_list_compare(struct slice_u32_x2_pair_list a, struct slice_u32_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u32_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x3_option u32_x3_option_clone(struct u32_x3_option x) {
    return x;
}
bool u32_x3_option_equal(struct u32_x3_option a, struct u32_x3_option b) {
    return a.some == b.some && (!a.some || u32_x3_equal(&a.value, &b.value));
}
int u32_x3_option_compare(struct u32_x3_option a, struct u32_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_x3_compare(&a.value, &b.value);
}
struct u8_x27 u8_x27_clone(const struct u8_x27 *x) {
    return *x;
}
bool u8_x27_equal(const struct u8_x27 *a, const struct u8_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x27_compare(const struct u8_x27 *a, const struct u8_x27 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_range_size_range_pair_list size_range_size_range_pair_list_clone(struct size_range_size_range_pair_list x) {
    struct size_range_size_range_pair_list copy = COPY(x);
    return copy;
}
bool size_range_size_range_pair_list_equal(struct size_range_size_range_pair_list a, struct size_range_size_range_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_size_range_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_size_range_pair_list_compare(struct size_range_size_range_pair_list a, struct size_range_size_range_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_size_range_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_size_range_pair size_range_size_range_pair_clone(struct size_range_size_range_pair x) {
    return x;
}
bool size_range_size_range_pair_equal(struct size_range_size_range_pair a, struct size_range_size_range_pair b) {
    return size_range_equal(a.first, b.first) && size_range_equal(a.second, b.second);
}
int size_range_size_range_pair_compare(struct size_range_size_range_pair a, struct size_range_size_range_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : size_range_compare(a.second, b.second);
}
struct size_range_slice_pair_list size_range_slice_pair_list_clone(struct size_range_slice_pair_list x) {
    struct size_range_slice_pair_list copy = COPY(x);
    return copy;
}
bool size_range_slice_pair_list_equal(struct size_range_slice_pair_list a, struct size_range_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_slice_pair_list_compare(struct size_range_slice_pair_list a, struct size_range_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_slice_pair size_range_slice_pair_clone(struct size_range_slice_pair x) {
    return x;
}
bool size_range_slice_pair_equal(struct size_range_slice_pair a, struct size_range_slice_pair b) {
    return size_range_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int size_range_slice_pair_compare(struct size_range_slice_pair a, struct size_range_slice_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct size_range_scalar_pair_list size_range_scalar_pair_list_clone(struct size_range_scalar_pair_list x) {
    struct size_range_scalar_pair_list copy = COPY(x);
    return copy;
}
bool size_range_scalar_pair_list_equal(struct size_range_scalar_pair_list a, struct size_range_scalar_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_scalar_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_scalar_pair_list_compare(struct size_range_scalar_pair_list a, struct size_range_scalar_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_scalar_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_scalar_pair size_range_scalar_pair_clone(struct size_range_scalar_pair x) {
    return x;
}
bool size_range_scalar_pair_equal(struct size_range_scalar_pair a, struct size_range_scalar_pair b) {
    return size_range_equal(a.first, b.first) && a.second == b.second;
}
int size_range_scalar_pair_compare(struct size_range_scalar_pair a, struct size_range_scalar_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_slice_pair_option size_slice_pair_option_clone(struct size_slice_pair_option x) {
    return x;
}
bool size_slice_pair_option_equal(struct size_slice_pair_option a, struct size_slice_pair_option b) {
    return a.some == b.some && (!a.some || size_slice_pair_equal(a.value, b.value));
}
int size_slice_pair_option_compare(struct size_slice_pair_option a, struct size_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_slice_pair_compare(a.value, b.value);
}
struct u8_size_pair u8_size_pair_clone(struct u8_size_pair x) {
    return x;
}
bool u8_size_pair_equal(struct u8_size_pair a, struct u8_size_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_size_pair_compare(struct u8_size_pair a, struct u8_size_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_size_pair_option u8_size_pair_option_clone(struct u8_size_pair_option x) {
    return x;
}
bool u8_size_pair_option_equal(struct u8_size_pair_option a, struct u8_size_pair_option b) {
    return a.some == b.some && (!a.some || u8_size_pair_equal(a.value, b.value));
}
int u8_size_pair_option_compare(struct u8_size_pair_option a, struct u8_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_size_pair_compare(a.value, b.value);
}
struct size_range_bool_pair size_range_bool_pair_clone(struct size_range_bool_pair x) {
    return x;
}
bool size_range_bool_pair_equal(struct size_range_bool_pair a, struct size_range_bool_pair b) {
    return size_range_equal(a.first, b.first) && a.second == b.second;
}
int size_range_bool_pair_compare(struct size_range_bool_pair a, struct size_range_bool_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_range_bool_pair_option size_range_bool_pair_option_clone(struct size_range_bool_pair_option x) {
    return x;
}
bool size_range_bool_pair_option_equal(struct size_range_bool_pair_option a, struct size_range_bool_pair_option b) {
    return a.some == b.some && (!a.some || size_range_bool_pair_equal(a.value, b.value));
}
int size_range_bool_pair_option_compare(struct size_range_bool_pair_option a, struct size_range_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_range_bool_pair_compare(a.value, b.value);
}
struct u8_size_slice_triple u8_size_slice_triple_clone(struct u8_size_slice_triple x) {
    return x;
}
bool u8_size_slice_triple_equal(struct u8_size_slice_triple a, struct u8_size_slice_triple b) {
    return a.first == b.first && a.second == b.second && slice_equal(a.third, b.third);
}
int u8_size_slice_triple_compare(struct u8_size_slice_triple a, struct u8_size_slice_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_compare(a.third, b.third);
}
struct u8_size_slice_triple_option u8_size_slice_triple_option_clone(struct u8_size_slice_triple_option x) {
    return x;
}
bool u8_size_slice_triple_option_equal(struct u8_size_slice_triple_option a, struct u8_size_slice_triple_option b) {
    return a.some == b.some && (!a.some || u8_size_slice_triple_equal(a.value, b.value));
}
int u8_size_slice_triple_option_compare(struct u8_size_slice_triple_option a, struct u8_size_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_size_slice_triple_compare(a.value, b.value);
}
struct size_range_list_bool_pair size_range_list_bool_pair_clone(const struct size_range_list_bool_pair *x) {
    struct size_range_list_bool_pair copy = *x;
    copy.first = size_range_list_clone(copy.first);
    return copy;
}
bool size_range_list_bool_pair_equal(const struct size_range_list_bool_pair *a, const struct size_range_list_bool_pair *b) {
    return size_range_list_equal(a->first, b->first) && a->second == b->second;
}
int size_range_list_bool_pair_compare(const struct size_range_list_bool_pair *a, const struct size_range_list_bool_pair *b) {
    int order = size_range_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct size_range_u8_slice_triple_list size_range_u8_slice_triple_list_clone(struct size_range_u8_slice_triple_list x) {
    struct size_range_u8_slice_triple_list copy = COPY(x);
    return copy;
}
bool size_range_u8_slice_triple_list_equal(struct size_range_u8_slice_triple_list a, struct size_range_u8_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_u8_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_range_u8_slice_triple_list_compare(struct size_range_u8_slice_triple_list a, struct size_range_u8_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_u8_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_u8_slice_triple size_range_u8_slice_triple_clone(const struct size_range_u8_slice_triple *x) {
    return *x;
}
bool size_range_u8_slice_triple_equal(const struct size_range_u8_slice_triple *a, const struct size_range_u8_slice_triple *b) {
    return size_range_equal(a->first, b->first) && a->second == b->second && slice_equal(a->third, b->third);
}
int size_range_u8_slice_triple_compare(const struct size_range_u8_slice_triple *a, const struct size_range_u8_slice_triple *b) {
    int order = size_range_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_size_range_list_size_range_option_triple_list slice_size_range_list_size_range_option_triple_list_clone(struct slice_size_range_list_size_range_option_triple_list x) {
    struct slice_size_range_list_size_range_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_size_range_list_size_range_option_triple_clone(item);
    return copy;
}
bool slice_size_range_list_size_range_option_triple_list_equal(struct slice_size_range_list_size_range_option_triple_list a, struct slice_size_range_list_size_range_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_range_list_size_range_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_size_range_list_size_range_option_triple_list_compare(struct slice_size_range_list_size_range_option_triple_list a, struct slice_size_range_list_size_range_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_range_list_size_range_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_range_list_size_range_option_triple slice_size_range_list_size_range_option_triple_clone(const struct slice_size_range_list_size_range_option_triple *x) {
    struct slice_size_range_list_size_range_option_triple copy = *x;
    copy.second = size_range_list_clone(copy.second);
    return copy;
}
bool slice_size_range_list_size_range_option_triple_equal(const struct slice_size_range_list_size_range_option_triple *a, const struct slice_size_range_list_size_range_option_triple *b) {
    return slice_equal(a->first, b->first) && size_range_list_equal(a->second, b->second) && size_range_option_equal(a->third, b->third);
}
int slice_size_range_list_size_range_option_triple_compare(const struct slice_size_range_list_size_range_option_triple *a, const struct slice_size_range_list_size_range_option_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = size_range_list_compare(a->second, b->second);
    return order ? order : size_range_option_compare(a->third, b->third);
}
struct size_range_slice_pair_list_size_range_list_pair size_range_slice_pair_list_size_range_list_pair_clone(const struct size_range_slice_pair_list_size_range_list_pair *x) {
    struct size_range_slice_pair_list_size_range_list_pair copy = *x;
    copy.first = size_range_slice_pair_list_clone(copy.first);
    copy.second = size_range_list_clone(copy.second);
    return copy;
}
bool size_range_slice_pair_list_size_range_list_pair_equal(const struct size_range_slice_pair_list_size_range_list_pair *a, const struct size_range_slice_pair_list_size_range_list_pair *b) {
    return size_range_slice_pair_list_equal(a->first, b->first) && size_range_list_equal(a->second, b->second);
}
int size_range_slice_pair_list_size_range_list_pair_compare(const struct size_range_slice_pair_list_size_range_list_pair *a, const struct size_range_slice_pair_list_size_range_list_pair *b) {
    int order = size_range_slice_pair_list_compare(a->first, b->first);
    return order ? order : size_range_list_compare(a->second, b->second);
}
struct size_range_slice_pair_list_size_range_option_pair size_range_slice_pair_list_size_range_option_pair_clone(const struct size_range_slice_pair_list_size_range_option_pair *x) {
    struct size_range_slice_pair_list_size_range_option_pair copy = *x;
    copy.first = size_range_slice_pair_list_clone(copy.first);
    return copy;
}
bool size_range_slice_pair_list_size_range_option_pair_equal(const struct size_range_slice_pair_list_size_range_option_pair *a, const struct size_range_slice_pair_list_size_range_option_pair *b) {
    return size_range_slice_pair_list_equal(a->first, b->first) && size_range_option_equal(a->second, b->second);
}
int size_range_slice_pair_list_size_range_option_pair_compare(const struct size_range_slice_pair_list_size_range_option_pair *a, const struct size_range_slice_pair_list_size_range_option_pair *b) {
    int order = size_range_slice_pair_list_compare(a->first, b->first);
    return order ? order : size_range_option_compare(a->second, b->second);
}
struct size_range_slice_pair_list_size_range_list_pair_option size_range_slice_pair_list_size_range_list_pair_option_clone(struct size_range_slice_pair_list_size_range_list_pair_option x) {
    struct size_range_slice_pair_list_size_range_list_pair_option copy = x;
    if (copy.some) copy.value = size_range_slice_pair_list_size_range_list_pair_clone(&copy.value);
    return copy;
}
bool size_range_slice_pair_list_size_range_list_pair_option_equal(struct size_range_slice_pair_list_size_range_list_pair_option a, struct size_range_slice_pair_list_size_range_list_pair_option b) {
    return a.some == b.some && (!a.some || size_range_slice_pair_list_size_range_list_pair_equal(&a.value, &b.value));
}
int size_range_slice_pair_list_size_range_list_pair_option_compare(struct size_range_slice_pair_list_size_range_list_pair_option a, struct size_range_slice_pair_list_size_range_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_range_slice_pair_list_size_range_list_pair_compare(&a.value, &b.value);
}
struct size_scalar_pair_list size_scalar_pair_list_clone(struct size_scalar_pair_list x) {
    struct size_scalar_pair_list copy = COPY(x);
    return copy;
}
bool size_scalar_pair_list_equal(struct size_scalar_pair_list a, struct size_scalar_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_scalar_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_scalar_pair_list_compare(struct size_scalar_pair_list a, struct size_scalar_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_scalar_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_scalar_pair size_scalar_pair_clone(struct size_scalar_pair x) {
    return x;
}
bool size_scalar_pair_equal(struct size_scalar_pair a, struct size_scalar_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_scalar_pair_compare(struct size_scalar_pair a, struct size_scalar_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_size_range_pair_list size_size_range_pair_list_clone(struct size_size_range_pair_list x) {
    struct size_size_range_pair_list copy = COPY(x);
    return copy;
}
bool size_size_range_pair_list_equal(struct size_size_range_pair_list a, struct size_size_range_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_range_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_range_pair_list_compare(struct size_size_range_pair_list a, struct size_size_range_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_range_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_bool_pair_list size_bool_pair_list_clone(struct size_bool_pair_list x) {
    struct size_bool_pair_list copy = COPY(x);
    return copy;
}
bool size_bool_pair_list_equal(struct size_bool_pair_list a, struct size_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_bool_pair_list_compare(struct size_bool_pair_list a, struct size_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_range_pair_option size_size_range_pair_option_clone(struct size_size_range_pair_option x) {
    return x;
}
bool size_size_range_pair_option_equal(struct size_size_range_pair_option a, struct size_size_range_pair_option b) {
    return a.some == b.some && (!a.some || size_size_range_pair_equal(a.value, b.value));
}
int size_size_range_pair_option_compare(struct size_size_range_pair_option a, struct size_size_range_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_range_pair_compare(a.value, b.value);
}
struct scalar_size_pair_option scalar_size_pair_option_clone(struct scalar_size_pair_option x) {
    return x;
}
bool scalar_size_pair_option_equal(struct scalar_size_pair_option a, struct scalar_size_pair_option b) {
    return a.some == b.some && (!a.some || scalar_size_pair_equal(a.value, b.value));
}
int scalar_size_pair_option_compare(struct scalar_size_pair_option a, struct scalar_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scalar_size_pair_compare(a.value, b.value);
}
struct size_i8_size_triple_list size_i8_size_triple_list_clone(struct size_i8_size_triple_list x) {
    struct size_i8_size_triple_list copy = COPY(x);
    return copy;
}
bool size_i8_size_triple_list_equal(struct size_i8_size_triple_list a, struct size_i8_size_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_i8_size_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_i8_size_triple_list_compare(struct size_i8_size_triple_list a, struct size_i8_size_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_i8_size_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_i8_size_triple size_i8_size_triple_clone(struct size_i8_size_triple x) {
    return x;
}
bool size_i8_size_triple_equal(struct size_i8_size_triple a, struct size_i8_size_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_i8_size_triple_compare(struct size_i8_size_triple a, struct size_i8_size_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_option_x4 slice_option_x4_clone(const struct slice_option_x4 *x) {
    return *x;
}
bool slice_option_x4_equal(const struct slice_option_x4 *a, const struct slice_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x4_compare(const struct slice_option_x4 *a, const struct slice_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_option_x8 slice_option_x8_clone(const struct slice_option_x8 *x) {
    return *x;
}
bool slice_option_x8_equal(const struct slice_option_x8 *a, const struct slice_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_option_x8_compare(const struct slice_option_x8 *a, const struct slice_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f64_list_option f64_list_option_clone(struct f64_list_option x) {
    struct f64_list_option copy = x;
    if (copy.some) copy.value = f64_list_clone(copy.value);
    return copy;
}
bool f64_list_option_equal(struct f64_list_option a, struct f64_list_option b) {
    return a.some == b.some && (!a.some || f64_list_equal(a.value, b.value));
}
int f64_list_option_compare(struct f64_list_option a, struct f64_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_list_compare(a.value, b.value);
}
struct bool_u8_pair bool_u8_pair_clone(struct bool_u8_pair x) {
    return x;
}
bool bool_u8_pair_equal(struct bool_u8_pair a, struct bool_u8_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_u8_pair_compare(struct bool_u8_pair a, struct bool_u8_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_f64_pair_f64_f64_pair_pair f64_f64_pair_f64_f64_pair_pair_clone(struct f64_f64_pair_f64_f64_pair_pair x) {
    return x;
}
bool f64_f64_pair_f64_f64_pair_pair_equal(struct f64_f64_pair_f64_f64_pair_pair a, struct f64_f64_pair_f64_f64_pair_pair b) {
    return f64_f64_pair_equal(a.first, b.first) && f64_f64_pair_equal(a.second, b.second);
}
int f64_f64_pair_f64_f64_pair_pair_compare(struct f64_f64_pair_f64_f64_pair_pair a, struct f64_f64_pair_f64_f64_pair_pair b) {
    int order = f64_f64_pair_compare(a.first, b.first);
    return order ? order : f64_f64_pair_compare(a.second, b.second);
}
struct f64_f64_pair_f64_f64_pair_pair_option f64_f64_pair_f64_f64_pair_pair_option_clone(struct f64_f64_pair_f64_f64_pair_pair_option x) {
    return x;
}
bool f64_f64_pair_f64_f64_pair_pair_option_equal(struct f64_f64_pair_f64_f64_pair_pair_option a, struct f64_f64_pair_f64_f64_pair_pair_option b) {
    return a.some == b.some && (!a.some || f64_f64_pair_f64_f64_pair_pair_equal(a.value, b.value));
}
int f64_f64_pair_f64_f64_pair_pair_option_compare(struct f64_f64_pair_f64_f64_pair_pair_option a, struct f64_f64_pair_f64_f64_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_pair_f64_f64_pair_pair_compare(a.value, b.value);
}
struct f32_x2_x5 f32_x2_x5_clone(const struct f32_x2_x5 *x) {
    return *x;
}
bool f32_x2_x5_equal(const struct f32_x2_x5 *a, const struct f32_x2_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(f32_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int f32_x2_x5_compare(const struct f32_x2_x5 *a, const struct f32_x2_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = f32_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_u32_pair_slice_result u32_u32_pair_slice_result_clone(const struct u32_u32_pair_slice_result *x) {
    return *x;
}
bool u32_u32_pair_slice_result_equal(const struct u32_u32_pair_slice_result *a, const struct u32_u32_pair_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u32_u32_pair_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int u32_u32_pair_slice_result_compare(const struct u32_u32_pair_slice_result *a, const struct u32_u32_pair_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u32_u32_pair_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct f64_list_list f64_list_list_clone(struct f64_list_list x) {
    struct f64_list_list copy = COPY(x);
    EACH (item, copy) *item = f64_list_clone((*item));
    return copy;
}
bool f64_list_list_equal(struct f64_list_list a, struct f64_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f64_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f64_list_list_compare(struct f64_list_list a, struct f64_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f64_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u16_option_pair_option slice_u16_option_pair_option_clone(struct slice_u16_option_pair_option x) {
    return x;
}
bool slice_u16_option_pair_option_equal(struct slice_u16_option_pair_option a, struct slice_u16_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_u16_option_pair_equal(a.value, b.value));
}
int slice_u16_option_pair_option_compare(struct slice_u16_option_pair_option a, struct slice_u16_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u16_option_pair_compare(a.value, b.value);
}
struct unit_u32_slice_pair_result unit_u32_slice_pair_result_clone(const struct unit_u32_slice_pair_result *x) {
    return *x;
}
bool unit_u32_slice_pair_result_equal(const struct unit_u32_slice_pair_result *a, const struct unit_u32_slice_pair_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : u32_slice_pair_equal(a->error, b->error);
}
int unit_u32_slice_pair_result_compare(const struct unit_u32_slice_pair_result *a, const struct unit_u32_slice_pair_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : u32_slice_pair_compare(a->error, b->error);
}
struct unit_u32_slice_pair_result_option unit_u32_slice_pair_result_option_clone(struct unit_u32_slice_pair_result_option x) {
    return x;
}
bool unit_u32_slice_pair_result_option_equal(struct unit_u32_slice_pair_result_option a, struct unit_u32_slice_pair_result_option b) {
    return a.some == b.some && (!a.some || unit_u32_slice_pair_result_equal(&a.value, &b.value));
}
int unit_u32_slice_pair_result_option_compare(struct unit_u32_slice_pair_result_option a, struct unit_u32_slice_pair_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return unit_u32_slice_pair_result_compare(&a.value, &b.value);
}
struct slice_slice_pair_json_map slice_slice_pair_json_map_clone(struct slice_slice_pair_json_map x) {
    struct slice_slice_pair_json_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_json_map_equal(struct slice_slice_pair_json_map a, struct slice_slice_pair_json_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && json_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_json_map_compare(struct slice_slice_pair_json_map a, struct slice_slice_pair_json_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = json_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct json_slice_result json_slice_result_clone(const struct json_slice_result *x) {
    return *x;
}
bool json_slice_result_equal(const struct json_slice_result *a, const struct json_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? json_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int json_slice_result_compare(const struct json_slice_result *a, const struct json_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? json_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_clone(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *x) {
    struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple copy = *x;
    copy.third = slice_json_map_clone(copy.third);
    copy.fourth = slice_u8_list_pair_list_clone(copy.fourth);
    return copy;
}
bool slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_equal(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *a, const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_json_map_equal(a->third, b->third) && slice_u8_list_pair_list_equal(a->fourth, b->fourth);
}
int slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_compare(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *a, const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = slice_json_map_compare(a->third, b->third);
    return order ? order : slice_u8_list_pair_list_compare(a->fourth, b->fourth);
}
struct u8_x4_list u8_x4_list_clone(struct u8_x4_list x) {
    struct u8_x4_list copy = COPY(x);
    return copy;
}
bool u8_x4_list_equal(struct u8_x4_list a, struct u8_x4_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_x4_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_x4_list_compare(struct u8_x4_list a, struct u8_x4_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_x4_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i32_u64_pair i32_u64_pair_clone(struct i32_u64_pair x) {
    return x;
}
bool i32_u64_pair_equal(struct i32_u64_pair a, struct i32_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int i32_u64_pair_compare(struct i32_u64_pair a, struct i32_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_u8_x32_pair slice_u8_x32_pair_clone(const struct slice_u8_x32_pair *x) {
    return *x;
}
bool slice_u8_x32_pair_equal(const struct slice_u8_x32_pair *a, const struct slice_u8_x32_pair *b) {
    return slice_equal(a->first, b->first) && u8_x32_equal(&a->second, &b->second);
}
int slice_u8_x32_pair_compare(const struct slice_u8_x32_pair *a, const struct slice_u8_x32_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : u8_x32_compare(&a->second, &b->second);
}
struct size_size_slice_triple_option size_size_slice_triple_option_clone(struct size_size_slice_triple_option x) {
    return x;
}
bool size_size_slice_triple_option_equal(struct size_size_slice_triple_option a, struct size_size_slice_triple_option b) {
    return a.some == b.some && (!a.some || size_size_slice_triple_equal(a.value, b.value));
}
int size_size_slice_triple_option_compare(struct size_size_slice_triple_option a, struct size_size_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_slice_triple_compare(a.value, b.value);
}
struct size_size_slice_slice_tuple size_size_slice_slice_tuple_clone(const struct size_size_slice_slice_tuple *x) {
    return *x;
}
bool size_size_slice_slice_tuple_equal(const struct size_size_slice_slice_tuple *a, const struct size_size_slice_slice_tuple *b) {
    return a->first == b->first && a->second == b->second && slice_equal(a->third, b->third) && slice_equal(a->fourth, b->fourth);
}
int size_size_slice_slice_tuple_compare(const struct size_size_slice_slice_tuple *a, const struct size_size_slice_slice_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = slice_compare(a->third, b->third);
    return order ? order : slice_compare(a->fourth, b->fourth);
}
struct size_size_slice_slice_tuple_option size_size_slice_slice_tuple_option_clone(struct size_size_slice_slice_tuple_option x) {
    return x;
}
bool size_size_slice_slice_tuple_option_equal(struct size_size_slice_slice_tuple_option a, struct size_size_slice_slice_tuple_option b) {
    return a.some == b.some && (!a.some || size_size_slice_slice_tuple_equal(&a.value, &b.value));
}
int size_size_slice_slice_tuple_option_compare(struct size_size_slice_slice_tuple_option a, struct size_size_slice_slice_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_slice_slice_tuple_compare(&a.value, &b.value);
}
struct size_size_slice_triple_list_option size_size_slice_triple_list_option_clone(struct size_size_slice_triple_list_option x) {
    struct size_size_slice_triple_list_option copy = x;
    if (copy.some) copy.value = size_size_slice_triple_list_clone(copy.value);
    return copy;
}
bool size_size_slice_triple_list_option_equal(struct size_size_slice_triple_list_option a, struct size_size_slice_triple_list_option b) {
    return a.some == b.some && (!a.some || size_size_slice_triple_list_equal(a.value, b.value));
}
int size_size_slice_triple_list_option_compare(struct size_size_slice_triple_list_option a, struct size_size_slice_triple_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_slice_triple_list_compare(a.value, b.value);
}
struct json_option_json_json_list_triple json_option_json_json_list_triple_clone(const struct json_option_json_json_list_triple *x) {
    struct json_option_json_json_list_triple copy = *x;
    copy.third = json_list_clone(copy.third);
    return copy;
}
bool json_option_json_json_list_triple_equal(const struct json_option_json_json_list_triple *a, const struct json_option_json_json_list_triple *b) {
    return json_option_equal(a->first, b->first) && json_equal(a->second, b->second) && json_list_equal(a->third, b->third);
}
int json_option_json_json_list_triple_compare(const struct json_option_json_json_list_triple *a, const struct json_option_json_json_list_triple *b) {
    int order = json_option_compare(a->first, b->first);
    if (!order) order = json_compare(a->second, b->second);
    return order ? order : json_list_compare(a->third, b->third);
}
struct slice_u32_slice_triple slice_u32_slice_triple_clone(const struct slice_u32_slice_triple *x) {
    return *x;
}
bool slice_u32_slice_triple_equal(const struct slice_u32_slice_triple *a, const struct slice_u32_slice_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && slice_equal(a->third, b->third);
}
int slice_u32_slice_triple_compare(const struct slice_u32_slice_triple *a, const struct slice_u32_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_u32_slice_triple_option slice_u32_slice_triple_option_clone(struct slice_u32_slice_triple_option x) {
    return x;
}
bool slice_u32_slice_triple_option_equal(struct slice_u32_slice_triple_option a, struct slice_u32_slice_triple_option b) {
    return a.some == b.some && (!a.some || slice_u32_slice_triple_equal(&a.value, &b.value));
}
int slice_u32_slice_triple_option_compare(struct slice_u32_slice_triple_option a, struct slice_u32_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u32_slice_triple_compare(&a.value, &b.value);
}
struct order_option order_option_clone(struct order_option x) {
    return x;
}
bool order_option_equal(struct order_option a, struct order_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int order_option_compare(struct order_option a, struct order_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct regex_ref_list regex_ref_list_clone(struct regex_ref_list x) {
    struct regex_ref_list copy = COPY(x);
    return copy;
}
bool regex_ref_list_equal(struct regex_ref_list a, struct regex_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int regex_ref_list_compare(struct regex_ref_list a, struct regex_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = 0;
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_json_triple slice_slice_json_triple_clone(const struct slice_slice_json_triple *x) {
    return *x;
}
bool slice_slice_json_triple_equal(const struct slice_slice_json_triple *a, const struct slice_slice_json_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && json_equal(a->third, b->third);
}
int slice_slice_json_triple_compare(const struct slice_slice_json_triple *a, const struct slice_slice_json_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : json_compare(a->third, b->third);
}
struct slice_slice_json_triple_option slice_slice_json_triple_option_clone(struct slice_slice_json_triple_option x) {
    return x;
}
bool slice_slice_json_triple_option_equal(struct slice_slice_json_triple_option a, struct slice_slice_json_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_json_triple_equal(&a.value, &b.value));
}
int slice_slice_json_triple_option_compare(struct slice_slice_json_triple_option a, struct slice_slice_json_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_json_triple_compare(&a.value, &b.value);
}
struct slice_slice_list_option_pair_list slice_slice_list_option_pair_list_clone(struct slice_slice_list_option_pair_list x) {
    struct slice_slice_list_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_list_option_pair_clone(item);
    return copy;
}
bool slice_slice_list_option_pair_list_equal(struct slice_slice_list_option_pair_list a, struct slice_slice_list_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_list_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_list_option_pair_list_compare(struct slice_slice_list_option_pair_list a, struct slice_slice_list_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_list_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_list_option_pair slice_slice_list_option_pair_clone(const struct slice_slice_list_option_pair *x) {
    struct slice_slice_list_option_pair copy = *x;
    copy.second = slice_list_option_clone(copy.second);
    return copy;
}
bool slice_slice_list_option_pair_equal(const struct slice_slice_list_option_pair *a, const struct slice_slice_list_option_pair *b) {
    return slice_equal(a->first, b->first) && slice_list_option_equal(a->second, b->second);
}
int slice_slice_list_option_pair_compare(const struct slice_slice_list_option_pair *a, const struct slice_slice_list_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_list_option_compare(a->second, b->second);
}
struct slice_slice_list_map_option slice_slice_list_map_option_clone(struct slice_slice_list_map_option x) {
    struct slice_slice_list_map_option copy = x;
    if (copy.some) copy.value = slice_slice_list_map_clone(copy.value);
    return copy;
}
bool slice_slice_list_map_option_equal(struct slice_slice_list_map_option a, struct slice_slice_list_map_option b) {
    return a.some == b.some && (!a.some || slice_slice_list_map_equal(a.value, b.value));
}
int slice_slice_list_map_option_compare(struct slice_slice_list_map_option a, struct slice_slice_list_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_list_map_compare(a.value, b.value);
}
struct slice_slice_slice_pair_option_pair slice_slice_slice_pair_option_pair_clone(const struct slice_slice_slice_pair_option_pair *x) {
    return *x;
}
bool slice_slice_slice_pair_option_pair_equal(const struct slice_slice_slice_pair_option_pair *a, const struct slice_slice_slice_pair_option_pair *b) {
    return slice_equal(a->first, b->first) && slice_slice_pair_option_equal(a->second, b->second);
}
int slice_slice_slice_pair_option_pair_compare(const struct slice_slice_slice_pair_option_pair *a, const struct slice_slice_slice_pair_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_slice_pair_option_compare(a->second, b->second);
}
struct slice_slice_slice_pair_option_pair_option slice_slice_slice_pair_option_pair_option_clone(struct slice_slice_slice_pair_option_pair_option x) {
    return x;
}
bool slice_slice_slice_pair_option_pair_option_equal(struct slice_slice_slice_pair_option_pair_option a, struct slice_slice_slice_pair_option_pair_option b) {
    return a.some == b.some && (!a.some || slice_slice_slice_pair_option_pair_equal(&a.value, &b.value));
}
int slice_slice_slice_pair_option_pair_option_compare(struct slice_slice_slice_pair_option_pair_option a, struct slice_slice_slice_pair_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_slice_pair_option_pair_compare(&a.value, &b.value);
}
struct bool_bool_pair_slice_u32_u32_slice_tuple bool_bool_pair_slice_u32_u32_slice_tuple_clone(const struct bool_bool_pair_slice_u32_u32_slice_tuple *x) {
    return *x;
}
bool bool_bool_pair_slice_u32_u32_slice_tuple_equal(const struct bool_bool_pair_slice_u32_u32_slice_tuple *a, const struct bool_bool_pair_slice_u32_u32_slice_tuple *b) {
    return bool_bool_pair_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third && a->fourth == b->fourth && slice_equal(a->fifth, b->fifth);
}
int bool_bool_pair_slice_u32_u32_slice_tuple_compare(const struct bool_bool_pair_slice_u32_u32_slice_tuple *a, const struct bool_bool_pair_slice_u32_u32_slice_tuple *b) {
    int order = bool_bool_pair_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : slice_compare(a->fifth, b->fifth);
}
struct json_ref_list json_ref_list_clone(struct json_ref_list x) {
    struct json_ref_list copy = COPY(x);
    return copy;
}
bool json_ref_list_equal(struct json_ref_list a, struct json_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && json_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int json_ref_list_compare(struct json_ref_list a, struct json_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : json_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_list_map u32_size_list_map_clone(struct u32_size_list_map x) {
    struct u32_size_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_list_clone(item->value);
    }
    return copy;
}
bool u32_size_list_map_equal(struct u32_size_list_map a, struct u32_size_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_size_list_map_compare(struct u32_size_list_map a, struct u32_size_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_set_list_slice_set_list_pair slice_set_list_slice_set_list_pair_clone(const struct slice_set_list_slice_set_list_pair *x) {
    struct slice_set_list_slice_set_list_pair copy = *x;
    copy.first = slice_set_list_clone(copy.first);
    copy.second = slice_set_list_clone(copy.second);
    return copy;
}
bool slice_set_list_slice_set_list_pair_equal(const struct slice_set_list_slice_set_list_pair *a, const struct slice_set_list_slice_set_list_pair *b) {
    return slice_set_list_equal(a->first, b->first) && slice_set_list_equal(a->second, b->second);
}
int slice_set_list_slice_set_list_pair_compare(const struct slice_set_list_slice_set_list_pair *a, const struct slice_set_list_slice_set_list_pair *b) {
    int order = slice_set_list_compare(a->first, b->first);
    return order ? order : slice_set_list_compare(a->second, b->second);
}
struct slice_size_range_pair_list slice_size_range_pair_list_clone(struct slice_size_range_pair_list x) {
    struct slice_size_range_pair_list copy = COPY(x);
    return copy;
}
bool slice_size_range_pair_list_equal(struct slice_size_range_pair_list a, struct slice_size_range_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_range_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_size_range_pair_list_compare(struct slice_size_range_pair_list a, struct slice_size_range_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_range_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_range_pair slice_size_range_pair_clone(struct slice_size_range_pair x) {
    return x;
}
bool slice_size_range_pair_equal(struct slice_size_range_pair a, struct slice_size_range_pair b) {
    return slice_equal(a.first, b.first) && size_range_equal(a.second, b.second);
}
int slice_size_range_pair_compare(struct slice_size_range_pair a, struct slice_size_range_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : size_range_compare(a.second, b.second);
}
struct size_size_pair_set_size_size_pair_set_pair size_size_pair_set_size_size_pair_set_pair_clone(const struct size_size_pair_set_size_size_pair_set_pair *x) {
    struct size_size_pair_set_size_size_pair_set_pair copy = *x;
    copy.first = size_size_pair_set_clone(copy.first);
    copy.second = size_size_pair_set_clone(copy.second);
    return copy;
}
bool size_size_pair_set_size_size_pair_set_pair_equal(const struct size_size_pair_set_size_size_pair_set_pair *a, const struct size_size_pair_set_size_size_pair_set_pair *b) {
    return size_size_pair_set_equal(a->first, b->first) && size_size_pair_set_equal(a->second, b->second);
}
int size_size_pair_set_size_size_pair_set_pair_compare(const struct size_size_pair_set_size_size_pair_set_pair *a, const struct size_size_pair_set_size_size_pair_set_pair *b) {
    int order = size_size_pair_set_compare(a->first, b->first);
    return order ? order : size_size_pair_set_compare(a->second, b->second);
}
struct u8_list_option_slice_result u8_list_option_slice_result_clone(const struct u8_list_option_slice_result *x) {
    struct u8_list_option_slice_result copy = *x;
    if (copy.ok) copy.value = u8_list_option_clone(copy.value);
    return copy;
}
bool u8_list_option_slice_result_equal(const struct u8_list_option_slice_result *a, const struct u8_list_option_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u8_list_option_equal(a->value, b->value) : slice_equal(a->error, b->error);
}
int u8_list_option_slice_result_compare(const struct u8_list_option_slice_result *a, const struct u8_list_option_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u8_list_option_compare(a->value, b->value) : slice_compare(a->error, b->error);
}
struct f64_f64_f64_option_triple f64_f64_f64_option_triple_clone(struct f64_f64_f64_option_triple x) {
    return x;
}
bool f64_f64_f64_option_triple_equal(struct f64_f64_f64_option_triple a, struct f64_f64_f64_option_triple b) {
    return a.first == b.first && a.second == b.second && f64_option_equal(a.third, b.third);
}
int f64_f64_f64_option_triple_compare(struct f64_f64_f64_option_triple a, struct f64_f64_f64_option_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : f64_option_compare(a.third, b.third);
}
struct slice_bool_bool_triple_option slice_bool_bool_triple_option_clone(struct slice_bool_bool_triple_option x) {
    return x;
}
bool slice_bool_bool_triple_option_equal(struct slice_bool_bool_triple_option a, struct slice_bool_bool_triple_option b) {
    return a.some == b.some && (!a.some || slice_bool_bool_triple_equal(a.value, b.value));
}
int slice_bool_bool_triple_option_compare(struct slice_bool_bool_triple_option a, struct slice_bool_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_bool_bool_triple_compare(a.value, b.value);
}
struct u32_x2_option_list u32_x2_option_list_clone(struct u32_x2_option_list x) {
    struct u32_x2_option_list copy = COPY(x);
    return copy;
}
bool u32_x2_option_list_equal(struct u32_x2_option_list a, struct u32_x2_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_x2_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_x2_option_list_compare(struct u32_x2_option_list a, struct u32_x2_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_x2_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_f32_slice_triple f32_f32_slice_triple_clone(struct f32_f32_slice_triple x) {
    return x;
}
bool f32_f32_slice_triple_equal(struct f32_f32_slice_triple a, struct f32_f32_slice_triple b) {
    return a.first == b.first && a.second == b.second && slice_equal(a.third, b.third);
}
int f32_f32_slice_triple_compare(struct f32_f32_slice_triple a, struct f32_f32_slice_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : slice_compare(a.third, b.third);
}
struct f32_f32_slice_triple_option f32_f32_slice_triple_option_clone(struct f32_f32_slice_triple_option x) {
    return x;
}
bool f32_f32_slice_triple_option_equal(struct f32_f32_slice_triple_option a, struct f32_f32_slice_triple_option b) {
    return a.some == b.some && (!a.some || f32_f32_slice_triple_equal(a.value, b.value));
}
int f32_f32_slice_triple_option_compare(struct f32_f32_slice_triple_option a, struct f32_f32_slice_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_f32_slice_triple_compare(a.value, b.value);
}
struct u32_slice_option_x2_ref_slice_list_triple_list u32_slice_option_x2_ref_slice_list_triple_list_clone(struct u32_slice_option_x2_ref_slice_list_triple_list x) {
    struct u32_slice_option_x2_ref_slice_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = u32_slice_option_x2_ref_slice_list_triple_clone(item);
    return copy;
}
bool u32_slice_option_x2_ref_slice_list_triple_list_equal(struct u32_slice_option_x2_ref_slice_list_triple_list a, struct u32_slice_option_x2_ref_slice_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slice_option_x2_ref_slice_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_slice_option_x2_ref_slice_list_triple_list_compare(struct u32_slice_option_x2_ref_slice_list_triple_list a, struct u32_slice_option_x2_ref_slice_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slice_option_x2_ref_slice_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_slice_option_x2_ref_slice_list_triple u32_slice_option_x2_ref_slice_list_triple_clone(const struct u32_slice_option_x2_ref_slice_list_triple *x) {
    struct u32_slice_option_x2_ref_slice_list_triple copy = *x;
    copy.third = slice_list_clone(copy.third);
    return copy;
}
bool u32_slice_option_x2_ref_slice_list_triple_equal(const struct u32_slice_option_x2_ref_slice_list_triple *a, const struct u32_slice_option_x2_ref_slice_list_triple *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && slice_option_x2_equal(a->second, b->second))) && slice_list_equal(a->third, b->third);
}
int u32_slice_option_x2_ref_slice_list_triple_compare(const struct u32_slice_option_x2_ref_slice_list_triple *a, const struct u32_slice_option_x2_ref_slice_list_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : slice_option_x2_compare(a->second, b->second));
    return order ? order : slice_list_compare(a->third, b->third);
}
struct u32_option_slice_u32_option_map_map u32_option_slice_u32_option_map_map_clone(struct u32_option_slice_u32_option_map_map x) {
    struct u32_option_slice_u32_option_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_u32_option_map_clone(item->value);
    }
    return copy;
}
bool u32_option_slice_u32_option_map_map_equal(struct u32_option_slice_u32_option_map_map a, struct u32_option_slice_u32_option_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_equal(a.at[i].key, b.at[i].key) && slice_u32_option_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_option_slice_u32_option_map_map_compare(struct u32_option_slice_u32_option_map_map a, struct u32_option_slice_u32_option_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_u32_option_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_option_map slice_u32_option_map_clone(struct slice_u32_option_map x) {
    struct slice_u32_option_map copy = COPY(x);
    return copy;
}
bool slice_u32_option_map_equal(struct slice_u32_option_map a, struct slice_u32_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_option_map_compare(struct slice_u32_option_map a, struct slice_u32_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_x2_u32_pair u32_x2_u32_pair_clone(const struct u32_x2_u32_pair *x) {
    return *x;
}
bool u32_x2_u32_pair_equal(const struct u32_x2_u32_pair *a, const struct u32_x2_u32_pair *b) {
    return u32_x2_equal(&a->first, &b->first) && a->second == b->second;
}
int u32_x2_u32_pair_compare(const struct u32_x2_u32_pair *a, const struct u32_x2_u32_pair *b) {
    int order = u32_x2_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct slice_slice_slice_bool_tuple slice_slice_slice_bool_tuple_clone(const struct slice_slice_slice_bool_tuple *x) {
    return *x;
}
bool slice_slice_slice_bool_tuple_equal(const struct slice_slice_slice_bool_tuple *a, const struct slice_slice_slice_bool_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_equal(a->third, b->third) && a->fourth == b->fourth;
}
int slice_slice_slice_bool_tuple_compare(const struct slice_slice_slice_bool_tuple *a, const struct slice_slice_slice_bool_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = slice_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct u32_u32_bool_bool_tuple u32_u32_bool_bool_tuple_clone(struct u32_u32_bool_bool_tuple x) {
    return x;
}
bool u32_u32_bool_bool_tuple_equal(struct u32_u32_bool_bool_tuple a, struct u32_u32_bool_bool_tuple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int u32_u32_bool_bool_tuple_compare(struct u32_u32_bool_bool_tuple a, struct u32_u32_bool_bool_tuple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct u8_u64_pair_slice_u32_x2_pair_pair u8_u64_pair_slice_u32_x2_pair_pair_clone(const struct u8_u64_pair_slice_u32_x2_pair_pair *x) {
    return *x;
}
bool u8_u64_pair_slice_u32_x2_pair_pair_equal(const struct u8_u64_pair_slice_u32_x2_pair_pair *a, const struct u8_u64_pair_slice_u32_x2_pair_pair *b) {
    return u8_u64_pair_equal(a->first, b->first) && slice_u32_x2_pair_equal(&a->second, &b->second);
}
int u8_u64_pair_slice_u32_x2_pair_pair_compare(const struct u8_u64_pair_slice_u32_x2_pair_pair *a, const struct u8_u64_pair_slice_u32_x2_pair_pair *b) {
    int order = u8_u64_pair_compare(a->first, b->first);
    return order ? order : slice_u32_x2_pair_compare(&a->second, &b->second);
}
struct u8_u64_pair_slice_u32_x2_pair_pair_option u8_u64_pair_slice_u32_x2_pair_pair_option_clone(struct u8_u64_pair_slice_u32_x2_pair_pair_option x) {
    return x;
}
bool u8_u64_pair_slice_u32_x2_pair_pair_option_equal(struct u8_u64_pair_slice_u32_x2_pair_pair_option a, struct u8_u64_pair_slice_u32_x2_pair_pair_option b) {
    return a.some == b.some && (!a.some || u8_u64_pair_slice_u32_x2_pair_pair_equal(&a.value, &b.value));
}
int u8_u64_pair_slice_u32_x2_pair_pair_option_compare(struct u8_u64_pair_slice_u32_x2_pair_pair_option a, struct u8_u64_pair_slice_u32_x2_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_u64_pair_slice_u32_x2_pair_pair_compare(&a.value, &b.value);
}
struct u32_u32_x3_pair u32_u32_x3_pair_clone(const struct u32_u32_x3_pair *x) {
    return *x;
}
bool u32_u32_x3_pair_equal(const struct u32_u32_x3_pair *a, const struct u32_u32_x3_pair *b) {
    return a->first == b->first && u32_x3_equal(&a->second, &b->second);
}
int u32_u32_x3_pair_compare(const struct u32_u32_x3_pair *a, const struct u32_u32_x3_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_x3_compare(&a->second, &b->second);
}
struct u32_u32_pair_u32_u32_pair_pair u32_u32_pair_u32_u32_pair_pair_clone(struct u32_u32_pair_u32_u32_pair_pair x) {
    return x;
}
bool u32_u32_pair_u32_u32_pair_pair_equal(struct u32_u32_pair_u32_u32_pair_pair a, struct u32_u32_pair_u32_u32_pair_pair b) {
    return u32_u32_pair_equal(a.first, b.first) && u32_u32_pair_equal(a.second, b.second);
}
int u32_u32_pair_u32_u32_pair_pair_compare(struct u32_u32_pair_u32_u32_pair_pair a, struct u32_u32_pair_u32_u32_pair_pair b) {
    int order = u32_u32_pair_compare(a.first, b.first);
    return order ? order : u32_u32_pair_compare(a.second, b.second);
}
struct u32_u32_pair_u32_u32_pair_pair_option u32_u32_pair_u32_u32_pair_pair_option_clone(struct u32_u32_pair_u32_u32_pair_pair_option x) {
    return x;
}
bool u32_u32_pair_u32_u32_pair_pair_option_equal(struct u32_u32_pair_u32_u32_pair_pair_option a, struct u32_u32_pair_u32_u32_pair_pair_option b) {
    return a.some == b.some && (!a.some || u32_u32_pair_u32_u32_pair_pair_equal(a.value, b.value));
}
int u32_u32_pair_u32_u32_pair_pair_option_compare(struct u32_u32_pair_u32_u32_pair_pair_option a, struct u32_u32_pair_u32_u32_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_pair_u32_u32_pair_pair_compare(a.value, b.value);
}
struct u32_u32_pair_u32_u32_pair_pair_option_option u32_u32_pair_u32_u32_pair_pair_option_option_clone(struct u32_u32_pair_u32_u32_pair_pair_option_option x) {
    return x;
}
bool u32_u32_pair_u32_u32_pair_pair_option_option_equal(struct u32_u32_pair_u32_u32_pair_pair_option_option a, struct u32_u32_pair_u32_u32_pair_pair_option_option b) {
    return a.some == b.some && (!a.some || u32_u32_pair_u32_u32_pair_pair_option_equal(a.value, b.value));
}
int u32_u32_pair_u32_u32_pair_pair_option_option_compare(struct u32_u32_pair_u32_u32_pair_pair_option_option a, struct u32_u32_pair_u32_u32_pair_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_pair_u32_u32_pair_pair_option_compare(a.value, b.value);
}
struct slice_option_bool_pair_option slice_option_bool_pair_option_clone(struct slice_option_bool_pair_option x) {
    return x;
}
bool slice_option_bool_pair_option_equal(struct slice_option_bool_pair_option a, struct slice_option_bool_pair_option b) {
    return a.some == b.some && (!a.some || slice_option_bool_pair_equal(a.value, b.value));
}
int slice_option_bool_pair_option_compare(struct slice_option_bool_pair_option a, struct slice_option_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_option_bool_pair_compare(a.value, b.value);
}
struct f64_x6_option f64_x6_option_clone(struct f64_x6_option x) {
    return x;
}
bool f64_x6_option_equal(struct f64_x6_option a, struct f64_x6_option b) {
    return a.some == b.some && (!a.some || f64_x6_equal(&a.value, &b.value));
}
int f64_x6_option_compare(struct f64_x6_option a, struct f64_x6_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_x6_compare(&a.value, &b.value);
}
struct i64_option_x3 i64_option_x3_clone(const struct i64_option_x3 *x) {
    return *x;
}
bool i64_option_x3_equal(const struct i64_option_x3 *a, const struct i64_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i64_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i64_option_x3_compare(const struct i64_option_x3 *a, const struct i64_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i64_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u32_slice_u32_x2_option_bool_tuple u32_slice_u32_x2_option_bool_tuple_clone(const struct u32_slice_u32_x2_option_bool_tuple *x) {
    return *x;
}
bool u32_slice_u32_x2_option_bool_tuple_equal(const struct u32_slice_u32_x2_option_bool_tuple *a, const struct u32_slice_u32_x2_option_bool_tuple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && u32_x2_option_equal(a->third, b->third) && a->fourth == b->fourth;
}
int u32_slice_u32_x2_option_bool_tuple_compare(const struct u32_slice_u32_x2_option_bool_tuple *a, const struct u32_slice_u32_x2_option_bool_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = u32_x2_option_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct u32_slice_u32_x2_option_bool_tuple_option u32_slice_u32_x2_option_bool_tuple_option_clone(struct u32_slice_u32_x2_option_bool_tuple_option x) {
    return x;
}
bool u32_slice_u32_x2_option_bool_tuple_option_equal(struct u32_slice_u32_x2_option_bool_tuple_option a, struct u32_slice_u32_x2_option_bool_tuple_option b) {
    return a.some == b.some && (!a.some || u32_slice_u32_x2_option_bool_tuple_equal(&a.value, &b.value));
}
int u32_slice_u32_x2_option_bool_tuple_option_compare(struct u32_slice_u32_x2_option_bool_tuple_option a, struct u32_slice_u32_x2_option_bool_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_slice_u32_x2_option_bool_tuple_compare(&a.value, &b.value);
}
struct slice_u8_list_pair_option slice_u8_list_pair_option_clone(struct slice_u8_list_pair_option x) {
    struct slice_u8_list_pair_option copy = x;
    if (copy.some) copy.value = slice_u8_list_pair_clone(&copy.value);
    return copy;
}
bool slice_u8_list_pair_option_equal(struct slice_u8_list_pair_option a, struct slice_u8_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_u8_list_pair_equal(&a.value, &b.value));
}
int slice_u8_list_pair_option_compare(struct slice_u8_list_pair_option a, struct slice_u8_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u8_list_pair_compare(&a.value, &b.value);
}
struct u32_u32_slice_bool_triple_map u32_u32_slice_bool_triple_map_clone(struct u32_u32_slice_bool_triple_map x) {
    struct u32_u32_slice_bool_triple_map copy = COPY(x);
    return copy;
}
bool u32_u32_slice_bool_triple_map_equal(struct u32_u32_slice_bool_triple_map a, struct u32_u32_slice_bool_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u32_slice_bool_triple_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_slice_bool_triple_map_compare(struct u32_u32_slice_bool_triple_map a, struct u32_u32_slice_bool_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u32_slice_bool_triple_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_x5 size_x5_clone(const struct size_x5 *x) {
    return *x;
}
bool size_x5_equal(const struct size_x5 *a, const struct size_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int size_x5_compare(const struct size_x5 *a, const struct size_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_list_option_u32_option_pair u8_list_option_u32_option_pair_clone(const struct u8_list_option_u32_option_pair *x) {
    struct u8_list_option_u32_option_pair copy = *x;
    copy.first = u8_list_option_clone(copy.first);
    return copy;
}
bool u8_list_option_u32_option_pair_equal(const struct u8_list_option_u32_option_pair *a, const struct u8_list_option_u32_option_pair *b) {
    return u8_list_option_equal(a->first, b->first) && u32_option_equal(a->second, b->second);
}
int u8_list_option_u32_option_pair_compare(const struct u8_list_option_u32_option_pair *a, const struct u8_list_option_u32_option_pair *b) {
    int order = u8_list_option_compare(a->first, b->first);
    return order ? order : u32_option_compare(a->second, b->second);
}
struct slice_slice_offset_triple slice_slice_offset_triple_clone(const struct slice_slice_offset_triple *x) {
    return *x;
}
bool slice_slice_offset_triple_equal(const struct slice_slice_offset_triple *a, const struct slice_slice_offset_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third;
}
int slice_slice_offset_triple_compare(const struct slice_slice_offset_triple *a, const struct slice_slice_offset_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u8_x128 u8_x128_clone(const struct u8_x128 *x) {
    return *x;
}
bool u8_x128_equal(const struct u8_x128 *a, const struct u8_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u8_x128_compare(const struct u8_x128 *a, const struct u8_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u64_list_option u64_list_option_clone(struct u64_list_option x) {
    struct u64_list_option copy = x;
    if (copy.some) copy.value = u64_list_clone(copy.value);
    return copy;
}
bool u64_list_option_equal(struct u64_list_option a, struct u64_list_option b) {
    return a.some == b.some && (!a.some || u64_list_equal(a.value, b.value));
}
int u64_list_option_compare(struct u64_list_option a, struct u64_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_list_compare(a.value, b.value);
}
struct u16_slice_pair_option u16_slice_pair_option_clone(struct u16_slice_pair_option x) {
    return x;
}
bool u16_slice_pair_option_equal(struct u16_slice_pair_option a, struct u16_slice_pair_option b) {
    return a.some == b.some && (!a.some || u16_slice_pair_equal(a.value, b.value));
}
int u16_slice_pair_option_compare(struct u16_slice_pair_option a, struct u16_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_slice_pair_compare(a.value, b.value);
}
struct f64_x6_bool_pair f64_x6_bool_pair_clone(const struct f64_x6_bool_pair *x) {
    return *x;
}
bool f64_x6_bool_pair_equal(const struct f64_x6_bool_pair *a, const struct f64_x6_bool_pair *b) {
    return f64_x6_equal(&a->first, &b->first) && a->second == b->second;
}
int f64_x6_bool_pair_compare(const struct f64_x6_bool_pair *a, const struct f64_x6_bool_pair *b) {
    int order = f64_x6_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct u64_u64_slice_pair_map u64_u64_slice_pair_map_clone(struct u64_u64_slice_pair_map x) {
    struct u64_u64_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_u64_slice_pair_map_equal(struct u64_u64_slice_pair_map a, struct u64_u64_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && u64_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_u64_slice_pair_map_compare(struct u64_u64_slice_pair_map a, struct u64_u64_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = u64_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_u32_u32_pair_set_map slice_u32_u32_pair_set_map_clone(struct slice_u32_u32_pair_set_map x) {
    struct slice_u32_u32_pair_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_u32_pair_set_clone(item->value);
    }
    return copy;
}
bool slice_u32_u32_pair_set_map_equal(struct slice_u32_u32_pair_set_map a, struct slice_u32_u32_pair_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && u32_u32_pair_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u32_u32_pair_set_map_compare(struct slice_u32_u32_pair_set_map a, struct slice_u32_u32_pair_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_u32_pair_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_u32_triple_list size_u32_u32_triple_list_clone(struct size_u32_u32_triple_list x) {
    struct size_u32_u32_triple_list copy = COPY(x);
    return copy;
}
bool size_u32_u32_triple_list_equal(struct size_u32_u32_triple_list a, struct size_u32_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u32_u32_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_u32_u32_triple_list_compare(struct size_u32_u32_triple_list a, struct size_u32_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u32_u32_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_u32_triple size_u32_u32_triple_clone(struct size_u32_u32_triple x) {
    return x;
}
bool size_u32_u32_triple_equal(struct size_u32_u32_triple a, struct size_u32_u32_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int size_u32_u32_triple_compare(struct size_u32_u32_triple a, struct size_u32_u32_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct slice_slice_list_bool_triple_list slice_slice_list_bool_triple_list_clone(struct slice_slice_list_bool_triple_list x) {
    struct slice_slice_list_bool_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_list_bool_triple_clone(item);
    return copy;
}
bool slice_slice_list_bool_triple_list_equal(struct slice_slice_list_bool_triple_list a, struct slice_slice_list_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_list_bool_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_list_bool_triple_list_compare(struct slice_slice_list_bool_triple_list a, struct slice_slice_list_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_list_bool_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_list_bool_triple slice_slice_list_bool_triple_clone(const struct slice_slice_list_bool_triple *x) {
    struct slice_slice_list_bool_triple copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool slice_slice_list_bool_triple_equal(const struct slice_slice_list_bool_triple *a, const struct slice_slice_list_bool_triple *b) {
    return slice_equal(a->first, b->first) && slice_list_equal(a->second, b->second) && a->third == b->third;
}
int slice_slice_list_bool_triple_compare(const struct slice_slice_list_bool_triple *a, const struct slice_slice_list_bool_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_list_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct offset_x3 offset_x3_clone(const struct offset_x3 *x) {
    return *x;
}
bool offset_x3_equal(const struct offset_x3 *a, const struct offset_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int offset_x3_compare(const struct offset_x3 *a, const struct offset_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_u32_pair_option slice_u32_pair_option_clone(struct slice_u32_pair_option x) {
    return x;
}
bool slice_u32_pair_option_equal(struct slice_u32_pair_option a, struct slice_u32_pair_option b) {
    return a.some == b.some && (!a.some || slice_u32_pair_equal(a.value, b.value));
}
int slice_u32_pair_option_compare(struct slice_u32_pair_option a, struct slice_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_u32_pair_compare(a.value, b.value);
}
struct u32_u32_bool_pair_option_pair_set u32_u32_bool_pair_option_pair_set_clone(struct u32_u32_bool_pair_option_pair_set x) {
    struct u32_u32_bool_pair_option_pair_set copy = COPY(x);
    return copy;
}
bool u32_u32_bool_pair_option_pair_set_equal(struct u32_u32_bool_pair_option_pair_set a, struct u32_u32_bool_pair_option_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_bool_pair_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_bool_pair_option_pair_set_compare(struct u32_u32_bool_pair_option_pair_set a, struct u32_u32_bool_pair_option_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_bool_pair_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_bool_pair_option_pair u32_u32_bool_pair_option_pair_clone(struct u32_u32_bool_pair_option_pair x) {
    return x;
}
bool u32_u32_bool_pair_option_pair_equal(struct u32_u32_bool_pair_option_pair a, struct u32_u32_bool_pair_option_pair b) {
    return a.first == b.first && u32_bool_pair_option_equal(a.second, b.second);
}
int u32_u32_bool_pair_option_pair_compare(struct u32_u32_bool_pair_option_pair a, struct u32_u32_bool_pair_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u32_bool_pair_option_compare(a.second, b.second);
}
struct u32_u32_bool_pair_option_bool_triple_set u32_u32_bool_pair_option_bool_triple_set_clone(struct u32_u32_bool_pair_option_bool_triple_set x) {
    struct u32_u32_bool_pair_option_bool_triple_set copy = COPY(x);
    return copy;
}
bool u32_u32_bool_pair_option_bool_triple_set_equal(struct u32_u32_bool_pair_option_bool_triple_set a, struct u32_u32_bool_pair_option_bool_triple_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_bool_pair_option_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_u32_bool_pair_option_bool_triple_set_compare(struct u32_u32_bool_pair_option_bool_triple_set a, struct u32_u32_bool_pair_option_bool_triple_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_bool_pair_option_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_bool_pair_option_bool_triple u32_u32_bool_pair_option_bool_triple_clone(struct u32_u32_bool_pair_option_bool_triple x) {
    return x;
}
bool u32_u32_bool_pair_option_bool_triple_equal(struct u32_u32_bool_pair_option_bool_triple a, struct u32_u32_bool_pair_option_bool_triple b) {
    return a.first == b.first && u32_bool_pair_option_equal(a.second, b.second) && a.third == b.third;
}
int u32_u32_bool_pair_option_bool_triple_compare(struct u32_u32_bool_pair_option_bool_triple a, struct u32_u32_bool_pair_option_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = u32_bool_pair_option_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_clone(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map x) {
    struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_clone(item->value);
    }
    return copy;
}
bool u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_equal(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map a, struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bool_pair_equal(a.at[i].key, b.at[i].key) && u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_compare(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map a, struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bool_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_clone(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list x) {
    struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list copy = COPY(x);
    return copy;
}
bool u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_equal(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_u32_option_u32_bool_pair_option_u32_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_compare(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_u32_option_u32_bool_pair_option_u32_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_u32_option_u32_bool_pair_option_u32_tuple u32_option_u32_option_u32_bool_pair_option_u32_tuple_clone(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *x) {
    return *x;
}
bool u32_option_u32_option_u32_bool_pair_option_u32_tuple_equal(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *b) {
    return u32_option_equal(a->first, b->first) && u32_option_equal(a->second, b->second) && u32_bool_pair_option_equal(a->third, b->third) && a->fourth == b->fourth;
}
int u32_option_u32_option_u32_bool_pair_option_u32_tuple_compare(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *b) {
    int order = u32_option_compare(a->first, b->first);
    if (!order) order = u32_option_compare(a->second, b->second);
    if (!order) order = u32_bool_pair_option_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_clone(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list x) {
    struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list copy = COPY(x);
    return copy;
}
bool u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_equal(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_compare(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_clone(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *x) {
    return *x;
}
bool u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_equal(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *b) {
    return u32_option_equal(a->first, b->first) && u32_option_equal(a->second, b->second) && u32_bool_pair_option_equal(a->third, b->third) && a->fourth == b->fourth && a->fifth == b->fifth;
}
int u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_compare(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *b) {
    int order = u32_option_compare(a->first, b->first);
    if (!order) order = u32_option_compare(a->second, b->second);
    if (!order) order = u32_bool_pair_option_compare(a->third, b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct slice_slice_pair_list_slice_slice_option_triple_list slice_slice_pair_list_slice_slice_option_triple_list_clone(struct slice_slice_pair_list_slice_slice_option_triple_list x) {
    struct slice_slice_pair_list_slice_slice_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_pair_list_slice_slice_option_triple_clone(item);
    return copy;
}
bool slice_slice_pair_list_slice_slice_option_triple_list_equal(struct slice_slice_pair_list_slice_slice_option_triple_list a, struct slice_slice_pair_list_slice_slice_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_list_slice_slice_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_pair_list_slice_slice_option_triple_list_compare(struct slice_slice_pair_list_slice_slice_option_triple_list a, struct slice_slice_pair_list_slice_slice_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_list_slice_slice_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_list_slice_slice_option_triple slice_slice_pair_list_slice_slice_option_triple_clone(const struct slice_slice_pair_list_slice_slice_option_triple *x) {
    struct slice_slice_pair_list_slice_slice_option_triple copy = *x;
    copy.first = slice_slice_pair_list_clone(copy.first);
    return copy;
}
bool slice_slice_pair_list_slice_slice_option_triple_equal(const struct slice_slice_pair_list_slice_slice_option_triple *a, const struct slice_slice_pair_list_slice_slice_option_triple *b) {
    return slice_slice_pair_list_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_option_equal(a->third, b->third);
}
int slice_slice_pair_list_slice_slice_option_triple_compare(const struct slice_slice_pair_list_slice_slice_option_triple *a, const struct slice_slice_pair_list_slice_slice_option_triple *b) {
    int order = slice_slice_pair_list_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct slice_size_slice_triple_list slice_size_slice_triple_list_clone(struct slice_size_slice_triple_list x) {
    struct slice_size_slice_triple_list copy = COPY(x);
    return copy;
}
bool slice_size_slice_triple_list_equal(struct slice_size_slice_triple_list a, struct slice_size_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_size_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_size_slice_triple_list_compare(struct slice_size_slice_triple_list a, struct slice_size_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_size_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_size_slice_triple slice_size_slice_triple_clone(const struct slice_size_slice_triple *x) {
    return *x;
}
bool slice_size_slice_triple_equal(const struct slice_size_slice_triple *a, const struct slice_size_slice_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && slice_equal(a->third, b->third);
}
int slice_size_slice_triple_compare(const struct slice_size_slice_triple *a, const struct slice_size_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_slice_option_pair_slice_set_map slice_slice_option_pair_slice_set_map_clone(struct slice_slice_option_pair_slice_set_map x) {
    struct slice_slice_option_pair_slice_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_set_clone(item->value);
    }
    return copy;
}
bool slice_slice_option_pair_slice_set_map_equal(struct slice_slice_option_pair_slice_set_map a, struct slice_slice_option_pair_slice_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_option_pair_equal(&a.at[i].key, &b.at[i].key) && slice_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_option_pair_slice_set_map_compare(struct slice_slice_option_pair_slice_set_map a, struct slice_slice_option_pair_slice_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_option_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_slice_option_bool_pair_list_tuple_list slice_slice_slice_slice_option_bool_pair_list_tuple_list_clone(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list x) {
    struct slice_slice_slice_slice_option_bool_pair_list_tuple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_slice_slice_option_bool_pair_list_tuple_clone(item);
    return copy;
}
bool slice_slice_slice_slice_option_bool_pair_list_tuple_list_equal(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list a, struct slice_slice_slice_slice_option_bool_pair_list_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_slice_slice_option_bool_pair_list_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_slice_slice_option_bool_pair_list_tuple_list_compare(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list a, struct slice_slice_slice_slice_option_bool_pair_list_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_slice_slice_option_bool_pair_list_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_slice_option_bool_pair_list_tuple slice_slice_slice_slice_option_bool_pair_list_tuple_clone(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *x) {
    struct slice_slice_slice_slice_option_bool_pair_list_tuple copy = *x;
    copy.fourth = slice_option_bool_pair_list_clone(copy.fourth);
    return copy;
}
bool slice_slice_slice_slice_option_bool_pair_list_tuple_equal(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *a, const struct slice_slice_slice_slice_option_bool_pair_list_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_equal(a->third, b->third) && slice_option_bool_pair_list_equal(a->fourth, b->fourth);
}
int slice_slice_slice_slice_option_bool_pair_list_tuple_compare(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *a, const struct slice_slice_slice_slice_option_bool_pair_list_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = slice_compare(a->third, b->third);
    return order ? order : slice_option_bool_pair_list_compare(a->fourth, b->fourth);
}
struct slice_option_bool_pair_slice_pair_size_map slice_option_bool_pair_slice_pair_size_map_clone(struct slice_option_bool_pair_slice_pair_size_map x) {
    struct slice_option_bool_pair_slice_pair_size_map copy = COPY(x);
    return copy;
}
bool slice_option_bool_pair_slice_pair_size_map_equal(struct slice_option_bool_pair_slice_pair_size_map a, struct slice_option_bool_pair_slice_pair_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_bool_pair_slice_pair_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_option_bool_pair_slice_pair_size_map_compare(struct slice_option_bool_pair_slice_pair_size_map a, struct slice_option_bool_pair_slice_pair_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_bool_pair_slice_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_bool_pair_slice_pair slice_option_bool_pair_slice_pair_clone(const struct slice_option_bool_pair_slice_pair *x) {
    return *x;
}
bool slice_option_bool_pair_slice_pair_equal(const struct slice_option_bool_pair_slice_pair *a, const struct slice_option_bool_pair_slice_pair *b) {
    return slice_option_bool_pair_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int slice_option_bool_pair_slice_pair_compare(const struct slice_option_bool_pair_slice_pair *a, const struct slice_option_bool_pair_slice_pair *b) {
    int order = slice_option_bool_pair_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_clone(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map x) {
    struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map copy = COPY(x);
    return copy;
}
bool slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_equal(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map a, struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_option_bool_pair_slice_pair_equal(&a.at[i].key, &b.at[i].key) && slice_slice_pair_option_size_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_compare(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map a, struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_option_bool_pair_slice_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_slice_pair_option_size_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_option_size_pair slice_slice_pair_option_size_pair_clone(const struct slice_slice_pair_option_size_pair *x) {
    return *x;
}
bool slice_slice_pair_option_size_pair_equal(const struct slice_slice_pair_option_size_pair *a, const struct slice_slice_pair_option_size_pair *b) {
    return slice_slice_pair_option_equal(a->first, b->first) && a->second == b->second;
}
int slice_slice_pair_option_size_pair_compare(const struct slice_slice_pair_option_size_pair *a, const struct slice_slice_pair_option_size_pair *b) {
    int order = slice_slice_pair_option_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct u32_x16 u32_x16_clone(const struct u32_x16 *x) {
    return *x;
}
bool u32_x16_equal(const struct u32_x16 *a, const struct u32_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int u32_x16_compare(const struct u32_x16 *a, const struct u32_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_list_option_x16 u8_list_option_x16_clone(const struct u8_list_option_x16 *x) {
    struct u8_list_option_x16 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = u8_list_option_clone(copy.at[i]);
    return copy;
}
bool u8_list_option_x16_equal(const struct u8_list_option_x16 *a, const struct u8_list_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u8_list_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u8_list_option_x16_compare(const struct u8_list_option_x16 *a, const struct u8_list_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u8_list_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_u8_list_pair_option size_u8_list_pair_option_clone(struct size_u8_list_pair_option x) {
    struct size_u8_list_pair_option copy = x;
    if (copy.some) copy.value = size_u8_list_pair_clone(&copy.value);
    return copy;
}
bool size_u8_list_pair_option_equal(struct size_u8_list_pair_option a, struct size_u8_list_pair_option b) {
    return a.some == b.some && (!a.some || size_u8_list_pair_equal(&a.value, &b.value));
}
int size_u8_list_pair_option_compare(struct size_u8_list_pair_option a, struct size_u8_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_u8_list_pair_compare(&a.value, &b.value);
}
struct slice_u8_x3_pair_list slice_u8_x3_pair_list_clone(struct slice_u8_x3_pair_list x) {
    struct slice_u8_x3_pair_list copy = COPY(x);
    return copy;
}
bool slice_u8_x3_pair_list_equal(struct slice_u8_x3_pair_list a, struct slice_u8_x3_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_x3_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_u8_x3_pair_list_compare(struct slice_u8_x3_pair_list a, struct slice_u8_x3_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_x3_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_size_triple_list slice_slice_size_triple_list_clone(struct slice_slice_size_triple_list x) {
    struct slice_slice_size_triple_list copy = COPY(x);
    return copy;
}
bool slice_slice_size_triple_list_equal(struct slice_slice_size_triple_list a, struct slice_slice_size_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_size_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_size_triple_list_compare(struct slice_slice_size_triple_list a, struct slice_slice_size_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_size_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_u32_triple_list slice_slice_u32_triple_list_clone(struct slice_slice_u32_triple_list x) {
    struct slice_slice_u32_triple_list copy = COPY(x);
    return copy;
}
bool slice_slice_u32_triple_list_equal(struct slice_slice_u32_triple_list a, struct slice_slice_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_u32_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_u32_triple_list_compare(struct slice_slice_u32_triple_list a, struct slice_slice_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_u32_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int u16_bool_u32_u32_tuple_order(const void *a, const void *b) {
    return u16_bool_u32_u32_tuple_compare((*(const struct u16_bool_u32_u32_tuple *)a), (*(const struct u16_bool_u32_u32_tuple *)b));
}
int u32_u16_pair_order(const void *a, const void *b) {
    return u32_u16_pair_compare((*(const struct u32_u16_pair *)a), (*(const struct u32_u16_pair *)b));
}
int u16_bool_u64_option_triple_order(const void *a, const void *b) {
    return u16_bool_u64_option_triple_compare((*(const struct u16_bool_u64_option_triple *)a), (*(const struct u16_bool_u64_option_triple *)b));
}
int u16_bool_pair_order(const void *a, const void *b) {
    return u16_bool_pair_compare((*(const struct u16_bool_pair *)a), (*(const struct u16_bool_pair *)b));
}
int u64_order(const void *a, const void *b) {
    return ((*(const uint64_t *)a) > (*(const uint64_t *)b)) - ((*(const uint64_t *)a) < (*(const uint64_t *)b));
}
int u32_u32_pair_order(const void *a, const void *b) {
    return u32_u32_pair_compare((*(const struct u32_u32_pair *)a), (*(const struct u32_u32_pair *)b));
}
int u32_size_pair_order(const void *a, const void *b) {
    return u32_size_pair_compare((*(const struct u32_size_pair *)a), (*(const struct u32_size_pair *)b));
}
int u64_u64_pair_order(const void *a, const void *b) {
    return u64_u64_pair_compare((*(const struct u64_u64_pair *)a), (*(const struct u64_u64_pair *)b));
}
int size_slice_pair_order(const void *a, const void *b) {
    return size_slice_pair_compare((*(const struct size_slice_pair *)a), (*(const struct size_slice_pair *)b));
}
int u32_bool_pair_order(const void *a, const void *b) {
    return u32_bool_pair_compare((*(const struct u32_bool_pair *)a), (*(const struct u32_bool_pair *)b));
}
int slice_slice_pair_order(const void *a, const void *b) {
    return slice_slice_pair_compare((*(const struct slice_slice_pair *)a), (*(const struct slice_slice_pair *)b));
}
int u8_list_order(const void *a, const void *b) {
    return u8_list_compare((*(const struct u8_list *)a), (*(const struct u8_list *)b));
}
int slice_list_order(const void *a, const void *b) {
    return slice_list_compare((*(const struct slice_list *)a), (*(const struct slice_list *)b));
}
int size_size_pair_order(const void *a, const void *b) {
    return size_size_pair_compare((*(const struct size_size_pair *)a), (*(const struct size_size_pair *)b));
}
int size_size_slice_triple_order(const void *a, const void *b) {
    return size_size_slice_triple_compare((*(const struct size_size_slice_triple *)a), (*(const struct size_size_slice_triple *)b));
}
int u32_u8_pair_order(const void *a, const void *b) {
    return u32_u8_pair_compare((*(const struct u32_u8_pair *)a), (*(const struct u32_u8_pair *)b));
}
int size_u64_pair_order(const void *a, const void *b) {
    return size_u64_pair_compare((*(const struct size_u64_pair *)a), (*(const struct size_u64_pair *)b));
}
int slice_bool_pair_order(const void *a, const void *b) {
    return slice_bool_pair_compare((*(const struct slice_bool_pair *)a), (*(const struct slice_bool_pair *)b));
}
int u8_u16_bool_triple_order(const void *a, const void *b) {
    return u8_u16_bool_triple_compare((*(const struct u8_u16_bool_triple *)a), (*(const struct u8_u16_bool_triple *)b));
}
int bool_slice_pair_list_order(const void *a, const void *b) {
    return bool_slice_pair_list_compare((*(const struct bool_slice_pair_list *)a), (*(const struct bool_slice_pair_list *)b));
}
int size_option_order(const void *a, const void *b) {
    return size_option_compare((*(const struct size_option *)a), (*(const struct size_option *)b));
}
int u32_list_order(const void *a, const void *b) {
    return u32_list_compare((*(const struct u32_list *)a), (*(const struct u32_list *)b));
}
int bool_slice_pair_order(const void *a, const void *b) {
    return bool_slice_pair_compare((*(const struct bool_slice_pair *)a), (*(const struct bool_slice_pair *)b));
}
int u16_order(const void *a, const void *b) {
    return ((*(const uint16_t *)a) > (*(const uint16_t *)b)) - ((*(const uint16_t *)a) < (*(const uint16_t *)b));
}
int u32_u32_u32_triple_order(const void *a, const void *b) {
    return u32_u32_u32_triple_compare((*(const struct u32_u32_u32_triple *)a), (*(const struct u32_u32_u32_triple *)b));
}
int u32_u32_u32_u32_tuple_order(const void *a, const void *b) {
    return u32_u32_u32_u32_tuple_compare((*(const struct u32_u32_u32_u32_tuple *)a), (*(const struct u32_u32_u32_u32_tuple *)b));
}
int slice_u32_pair_order(const void *a, const void *b) {
    return slice_u32_pair_compare((*(const struct slice_u32_pair *)a), (*(const struct slice_u32_pair *)b));
}
int slice_u8_pair_order(const void *a, const void *b) {
    return slice_u8_pair_compare((*(const struct slice_u8_pair *)a), (*(const struct slice_u8_pair *)b));
}
int scalar_order(const void *a, const void *b) {
    return ((*(const uint32_t *)a) > (*(const uint32_t *)b)) - ((*(const uint32_t *)a) < (*(const uint32_t *)b));
}
int i32_size_pair_order(const void *a, const void *b) {
    return i32_size_pair_compare((*(const struct i32_size_pair *)a), (*(const struct i32_size_pair *)b));
}
int size_x2_order(const void *a, const void *b) {
    return size_x2_compare(&(*(const struct size_x2 *)a), &(*(const struct size_x2 *)b));
}
int i64_order(const void *a, const void *b) {
    return ((*(const int64_t *)a) > (*(const int64_t *)b)) - ((*(const int64_t *)a) < (*(const int64_t *)b));
}
int i64_option_i64_x2_pair_order(const void *a, const void *b) {
    return i64_option_i64_x2_pair_compare(&(*(const struct i64_option_i64_x2_pair *)a), &(*(const struct i64_option_i64_x2_pair *)b));
}
int u64_size_pair_order(const void *a, const void *b) {
    return u64_size_pair_compare((*(const struct u64_size_pair *)a), (*(const struct u64_size_pair *)b));
}
int bool_u32_pair_order(const void *a, const void *b) {
    return bool_u32_pair_compare((*(const struct bool_u32_pair *)a), (*(const struct bool_u32_pair *)b));
}
int u32_u8_pair_list_order(const void *a, const void *b) {
    return u32_u8_pair_list_compare((*(const struct u32_u8_pair_list *)a), (*(const struct u32_u8_pair_list *)b));
}
int u8_u64_pair_order(const void *a, const void *b) {
    return u8_u64_pair_compare((*(const struct u8_u64_pair *)a), (*(const struct u8_u64_pair *)b));
}
int slice_u8_x32_pair_order(const void *a, const void *b) {
    return slice_u8_x32_pair_compare(&(*(const struct slice_u8_x32_pair *)a), &(*(const struct slice_u8_x32_pair *)b));
}
int u8_x32_order(const void *a, const void *b) {
    return u8_x32_compare(&(*(const struct u8_x32 *)a), &(*(const struct u8_x32 *)b));
}
int bool_bool_pair_slice_u32_u32_slice_tuple_order(const void *a, const void *b) {
    return bool_bool_pair_slice_u32_u32_slice_tuple_compare(&(*(const struct bool_bool_pair_slice_u32_u32_slice_tuple *)a), &(*(const struct bool_bool_pair_slice_u32_u32_slice_tuple *)b));
}
int u32_option_order(const void *a, const void *b) {
    return u32_option_compare((*(const struct u32_option *)a), (*(const struct u32_option *)b));
}
int slice_size_pair_option_order(const void *a, const void *b) {
    return slice_size_pair_option_compare((*(const struct slice_size_pair_option *)a), (*(const struct slice_size_pair_option *)b));
}
int u32_u32_bool_pair_option_pair_order(const void *a, const void *b) {
    return u32_u32_bool_pair_option_pair_compare((*(const struct u32_u32_bool_pair_option_pair *)a), (*(const struct u32_u32_bool_pair_option_pair *)b));
}
int u32_u32_bool_pair_option_bool_triple_order(const void *a, const void *b) {
    return u32_u32_bool_pair_option_bool_triple_compare((*(const struct u32_u32_bool_pair_option_bool_triple *)a), (*(const struct u32_u32_bool_pair_option_bool_triple *)b));
}
int slice_slice_option_pair_order(const void *a, const void *b) {
    return slice_slice_option_pair_compare(&(*(const struct slice_slice_option_pair *)a), &(*(const struct slice_slice_option_pair *)b));
}
int slice_option_bool_pair_slice_pair_order(const void *a, const void *b) {
    return slice_option_bool_pair_slice_pair_compare(&(*(const struct slice_option_bool_pair_slice_pair *)a), &(*(const struct slice_option_bool_pair_slice_pair *)b));
}
