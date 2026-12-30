// Copies, equality and order of the types of layout-unit.h.
#include "layout-unit.h"

struct layout_unit layout_unit_clone(struct layout_unit x) {
    return x;
}
bool layout_unit_equal(struct layout_unit a, struct layout_unit b) {
    return a.value == b.value;
}
int layout_unit_compare(struct layout_unit a, struct layout_unit b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct flex_item flex_item_clone(struct flex_item x) {
    return x;
}
bool flex_item_equal(struct flex_item a, struct flex_item b) {
    return layout_unit_equal(a.base, b.base) && layout_unit_equal(a.min, b.min) && layout_unit_equal(a.max, b.max) && a.grow == b.grow && a.shrink == b.shrink;
}
int flex_item_compare(struct flex_item a, struct flex_item b) {
    int order = layout_unit_compare(a.base, b.base);
    if (!order) order = layout_unit_compare(a.min, b.min);
    if (!order) order = layout_unit_compare(a.max, b.max);
    if (!order) order = (a.grow > b.grow) - (a.grow < b.grow);
    return order ? order : (a.shrink > b.shrink) - (a.shrink < b.shrink);
}
struct layout_sum layout_sum_clone(struct layout_sum x) {
    return x;
}
bool layout_sum_equal(struct layout_sum a, struct layout_sum b) {
    return a.value == b.value;
}
int layout_sum_compare(struct layout_sum a, struct layout_sum b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct layout_pos layout_pos_clone(struct layout_pos x) {
    return x;
}
bool layout_pos_equal(struct layout_pos a, struct layout_pos b) {
    return a.value == b.value;
}
int layout_pos_compare(struct layout_pos a, struct layout_pos b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct layout_size layout_size_clone(struct layout_size x) {
    return x;
}
bool layout_size_equal(struct layout_size a, struct layout_size b) {
    return layout_unit_equal(a.width, b.width) && layout_unit_equal(a.height, b.height);
}
int layout_size_compare(struct layout_size a, struct layout_size b) {
    int order = layout_unit_compare(a.width, b.width);
    return order ? order : layout_unit_compare(a.height, b.height);
}
struct layout_point layout_point_clone(struct layout_point x) {
    return x;
}
bool layout_point_equal(struct layout_point a, struct layout_point b) {
    return layout_unit_equal(a.x, b.x) && layout_unit_equal(a.y, b.y);
}
int layout_point_compare(struct layout_point a, struct layout_point b) {
    int order = layout_unit_compare(a.x, b.x);
    return order ? order : layout_unit_compare(a.y, b.y);
}
struct layout_rect layout_rect_clone(struct layout_rect x) {
    return x;
}
bool layout_rect_equal(struct layout_rect a, struct layout_rect b) {
    return layout_unit_equal(a.x, b.x) && layout_unit_equal(a.y, b.y) && layout_unit_equal(a.width, b.width) && layout_unit_equal(a.height, b.height);
}
int layout_rect_compare(struct layout_rect a, struct layout_rect b) {
    int order = layout_unit_compare(a.x, b.x);
    if (!order) order = layout_unit_compare(a.y, b.y);
    if (!order) order = layout_unit_compare(a.width, b.width);
    return order ? order : layout_unit_compare(a.height, b.height);
}
struct layout_sides layout_sides_clone(struct layout_sides x) {
    return x;
}
bool layout_sides_equal(struct layout_sides a, struct layout_sides b) {
    return layout_unit_equal(a.top, b.top) && layout_unit_equal(a.right, b.right) && layout_unit_equal(a.bottom, b.bottom) && layout_unit_equal(a.left, b.left);
}
int layout_sides_compare(struct layout_sides a, struct layout_sides b) {
    int order = layout_unit_compare(a.top, b.top);
    if (!order) order = layout_unit_compare(a.right, b.right);
    if (!order) order = layout_unit_compare(a.bottom, b.bottom);
    return order ? order : layout_unit_compare(a.left, b.left);
}
struct available available_clone(struct available x) {
    return x;
}
bool available_equal(struct available a, struct available b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case AVAILABLE_DEFINITE:
        return layout_unit_equal(a.definite, b.definite);
    default:
        return true;
    }
}
int available_compare(struct available a, struct available b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case AVAILABLE_DEFINITE: {
        return layout_unit_compare(a.definite, b.definite);
    }
    default:
        return 0;
    }
}
struct layout_unit_option layout_unit_option_clone(struct layout_unit_option x) {
    return x;
}
bool layout_unit_option_equal(struct layout_unit_option a, struct layout_unit_option b) {
    return a.some == b.some && (!a.some || layout_unit_equal(a.value, b.value));
}
int layout_unit_option_compare(struct layout_unit_option a, struct layout_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_compare(a.value, b.value);
}
struct available_x2 available_x2_clone(const struct available_x2 *x) {
    return *x;
}
bool available_x2_equal(const struct available_x2 *a, const struct available_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(available_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int available_x2_compare(const struct available_x2 *a, const struct available_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = available_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_option_x2 layout_unit_option_x2_clone(const struct layout_unit_option_x2 *x) {
    return *x;
}
bool layout_unit_option_x2_equal(const struct layout_unit_option_x2 *a, const struct layout_unit_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_option_x2_compare(const struct layout_unit_option_x2 *a, const struct layout_unit_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_point_option layout_point_option_clone(struct layout_point_option x) {
    return x;
}
bool layout_point_option_equal(struct layout_point_option a, struct layout_point_option b) {
    return a.some == b.some && (!a.some || layout_point_equal(a.value, b.value));
}
int layout_point_option_compare(struct layout_point_option a, struct layout_point_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_point_compare(a.value, b.value);
}
struct layout_unit_x2 layout_unit_x2_clone(const struct layout_unit_x2 *x) {
    return *x;
}
bool layout_unit_x2_equal(const struct layout_unit_x2 *a, const struct layout_unit_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_x2_compare(const struct layout_unit_x2 *a, const struct layout_unit_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct i64_layout_unit_bool_triple_list i64_layout_unit_bool_triple_list_clone(struct i64_layout_unit_bool_triple_list x) {
    struct i64_layout_unit_bool_triple_list copy = COPY(x);
    return copy;
}
bool i64_layout_unit_bool_triple_list_equal(struct i64_layout_unit_bool_triple_list a, struct i64_layout_unit_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i64_layout_unit_bool_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int i64_layout_unit_bool_triple_list_compare(struct i64_layout_unit_bool_triple_list a, struct i64_layout_unit_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i64_layout_unit_bool_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct i64_layout_unit_bool_triple i64_layout_unit_bool_triple_clone(struct i64_layout_unit_bool_triple x) {
    return x;
}
bool i64_layout_unit_bool_triple_equal(struct i64_layout_unit_bool_triple a, struct i64_layout_unit_bool_triple b) {
    return a.first == b.first && layout_unit_equal(a.second, b.second) && a.third == b.third;
}
int i64_layout_unit_bool_triple_compare(struct i64_layout_unit_bool_triple a, struct i64_layout_unit_bool_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = layout_unit_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct layout_unit_x3 layout_unit_x3_clone(const struct layout_unit_x3 *x) {
    return *x;
}
bool layout_unit_x3_equal(const struct layout_unit_x3 *a, const struct layout_unit_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_x3_compare(const struct layout_unit_x3 *a, const struct layout_unit_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_x3_option layout_unit_x3_option_clone(struct layout_unit_x3_option x) {
    return x;
}
bool layout_unit_x3_option_equal(struct layout_unit_x3_option a, struct layout_unit_x3_option b) {
    return a.some == b.some && (!a.some || layout_unit_x3_equal(&a.value, &b.value));
}
int layout_unit_x3_option_compare(struct layout_unit_x3_option a, struct layout_unit_x3_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_x3_compare(&a.value, &b.value);
}
struct layout_unit_x4 layout_unit_x4_clone(const struct layout_unit_x4 *x) {
    return *x;
}
bool layout_unit_x4_equal(const struct layout_unit_x4 *a, const struct layout_unit_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_x4_compare(const struct layout_unit_x4 *a, const struct layout_unit_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_point_layout_size_pair layout_point_layout_size_pair_clone(struct layout_point_layout_size_pair x) {
    return x;
}
bool layout_point_layout_size_pair_equal(struct layout_point_layout_size_pair a, struct layout_point_layout_size_pair b) {
    return layout_point_equal(a.first, b.first) && layout_size_equal(a.second, b.second);
}
int layout_point_layout_size_pair_compare(struct layout_point_layout_size_pair a, struct layout_point_layout_size_pair b) {
    int order = layout_point_compare(a.first, b.first);
    return order ? order : layout_size_compare(a.second, b.second);
}
struct layout_point_layout_size_pair_option layout_point_layout_size_pair_option_clone(struct layout_point_layout_size_pair_option x) {
    return x;
}
bool layout_point_layout_size_pair_option_equal(struct layout_point_layout_size_pair_option a, struct layout_point_layout_size_pair_option b) {
    return a.some == b.some && (!a.some || layout_point_layout_size_pair_equal(a.value, b.value));
}
int layout_point_layout_size_pair_option_compare(struct layout_point_layout_size_pair_option a, struct layout_point_layout_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_point_layout_size_pair_compare(a.value, b.value);
}
struct unit_diagnostic_option unit_diagnostic_option_clone(struct unit_diagnostic_option x) {
    return x;
}
bool unit_diagnostic_option_equal(struct unit_diagnostic_option a, struct unit_diagnostic_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int unit_diagnostic_option_compare(struct unit_diagnostic_option a, struct unit_diagnostic_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct layout_unit_unit_diagnostic_option_pair layout_unit_unit_diagnostic_option_pair_clone(struct layout_unit_unit_diagnostic_option_pair x) {
    return x;
}
bool layout_unit_unit_diagnostic_option_pair_equal(struct layout_unit_unit_diagnostic_option_pair a, struct layout_unit_unit_diagnostic_option_pair b) {
    return layout_unit_equal(a.first, b.first) && unit_diagnostic_option_equal(a.second, b.second);
}
int layout_unit_unit_diagnostic_option_pair_compare(struct layout_unit_unit_diagnostic_option_pair a, struct layout_unit_unit_diagnostic_option_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : unit_diagnostic_option_compare(a.second, b.second);
}
struct layout_unit_layout_unit_pair layout_unit_layout_unit_pair_clone(struct layout_unit_layout_unit_pair x) {
    return x;
}
bool layout_unit_layout_unit_pair_equal(struct layout_unit_layout_unit_pair a, struct layout_unit_layout_unit_pair b) {
    return layout_unit_equal(a.first, b.first) && layout_unit_equal(a.second, b.second);
}
int layout_unit_layout_unit_pair_compare(struct layout_unit_layout_unit_pair a, struct layout_unit_layout_unit_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct layout_unit_layout_unit_pair_option layout_unit_layout_unit_pair_option_clone(struct layout_unit_layout_unit_pair_option x) {
    return x;
}
bool layout_unit_layout_unit_pair_option_equal(struct layout_unit_layout_unit_pair_option a, struct layout_unit_layout_unit_pair_option b) {
    return a.some == b.some && (!a.some || layout_unit_layout_unit_pair_equal(a.value, b.value));
}
int layout_unit_layout_unit_pair_option_compare(struct layout_unit_layout_unit_pair_option a, struct layout_unit_layout_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_layout_unit_pair_compare(a.value, b.value);
}
struct layout_unit_x2_option layout_unit_x2_option_clone(struct layout_unit_x2_option x) {
    return x;
}
bool layout_unit_x2_option_equal(struct layout_unit_x2_option a, struct layout_unit_x2_option b) {
    return a.some == b.some && (!a.some || layout_unit_x2_equal(&a.value, &b.value));
}
int layout_unit_x2_option_compare(struct layout_unit_x2_option a, struct layout_unit_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_x2_compare(&a.value, &b.value);
}
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_clone(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple x) {
    return x;
}
bool layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_equal(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple a, struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple b) {
    return layout_unit_equal(a.first, b.first) && layout_unit_equal(a.second, b.second) && layout_unit_equal(a.third, b.third) && layout_unit_option_equal(a.fourth, b.fourth);
}
int layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_compare(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple a, struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple b) {
    int order = layout_unit_compare(a.first, b.first);
    if (!order) order = layout_unit_compare(a.second, b.second);
    if (!order) order = layout_unit_compare(a.third, b.third);
    return order ? order : layout_unit_option_compare(a.fourth, b.fourth);
}
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option_clone(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option x) {
    return x;
}
bool layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option_equal(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option a, struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option b) {
    return a.some == b.some && (!a.some || layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_equal(a.value, b.value));
}
int layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option_compare(struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option a, struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_compare(a.value, b.value);
}
struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_clone(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple x) {
    return x;
}
bool layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_equal(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple a, struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple b) {
    return layout_unit_option_equal(a.first, b.first) && layout_unit_equal(a.second, b.second) && layout_unit_equal(a.third, b.third) && layout_unit_option_equal(a.fourth, b.fourth);
}
int layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_compare(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple a, struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple b) {
    int order = layout_unit_option_compare(a.first, b.first);
    if (!order) order = layout_unit_compare(a.second, b.second);
    if (!order) order = layout_unit_compare(a.third, b.third);
    return order ? order : layout_unit_option_compare(a.fourth, b.fourth);
}
struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option_clone(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option x) {
    return x;
}
bool layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option_equal(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option a, struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option b) {
    return a.some == b.some && (!a.some || layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_equal(a.value, b.value));
}
int layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option_compare(struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option a, struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_compare(a.value, b.value);
}
struct layout_unit_option_x4 layout_unit_option_x4_clone(const struct layout_unit_option_x4 *x) {
    return *x;
}
bool layout_unit_option_x4_equal(const struct layout_unit_option_x4 *a, const struct layout_unit_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_option_x4_compare(const struct layout_unit_option_x4 *a, const struct layout_unit_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_x4_layout_unit_x2_pair layout_unit_x4_layout_unit_x2_pair_clone(const struct layout_unit_x4_layout_unit_x2_pair *x) {
    return *x;
}
bool layout_unit_x4_layout_unit_x2_pair_equal(const struct layout_unit_x4_layout_unit_x2_pair *a, const struct layout_unit_x4_layout_unit_x2_pair *b) {
    return layout_unit_x4_equal(&a->first, &b->first) && layout_unit_x2_equal(&a->second, &b->second);
}
int layout_unit_x4_layout_unit_x2_pair_compare(const struct layout_unit_x4_layout_unit_x2_pair *a, const struct layout_unit_x4_layout_unit_x2_pair *b) {
    int order = layout_unit_x4_compare(&a->first, &b->first);
    return order ? order : layout_unit_x2_compare(&a->second, &b->second);
}
struct layout_size_option layout_size_option_clone(struct layout_size_option x) {
    return x;
}
bool layout_size_option_equal(struct layout_size_option a, struct layout_size_option b) {
    return a.some == b.some && (!a.some || layout_size_equal(a.value, b.value));
}
int layout_size_option_compare(struct layout_size_option a, struct layout_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_size_compare(a.value, b.value);
}
struct layout_unit_bool_pair layout_unit_bool_pair_clone(struct layout_unit_bool_pair x) {
    return x;
}
bool layout_unit_bool_pair_equal(struct layout_unit_bool_pair a, struct layout_unit_bool_pair b) {
    return layout_unit_equal(a.first, b.first) && a.second == b.second;
}
int layout_unit_bool_pair_compare(struct layout_unit_bool_pair a, struct layout_unit_bool_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct available_option available_option_clone(struct available_option x) {
    return x;
}
bool available_option_equal(struct available_option a, struct available_option b) {
    return a.some == b.some && (!a.some || available_equal(a.value, b.value));
}
int available_option_compare(struct available_option a, struct available_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return available_compare(a.value, b.value);
}
struct size_layout_unit_pair size_layout_unit_pair_clone(struct size_layout_unit_pair x) {
    return x;
}
bool size_layout_unit_pair_equal(struct size_layout_unit_pair a, struct size_layout_unit_pair b) {
    return a.first == b.first && layout_unit_equal(a.second, b.second);
}
int size_layout_unit_pair_compare(struct size_layout_unit_pair a, struct size_layout_unit_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct size_layout_unit_pair_option size_layout_unit_pair_option_clone(struct size_layout_unit_pair_option x) {
    return x;
}
bool size_layout_unit_pair_option_equal(struct size_layout_unit_pair_option a, struct size_layout_unit_pair_option b) {
    return a.some == b.some && (!a.some || size_layout_unit_pair_equal(a.value, b.value));
}
int size_layout_unit_pair_option_compare(struct size_layout_unit_pair_option a, struct size_layout_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_layout_unit_pair_compare(a.value, b.value);
}
struct layout_unit_layout_unit_pair_list layout_unit_layout_unit_pair_list_clone(struct layout_unit_layout_unit_pair_list x) {
    struct layout_unit_layout_unit_pair_list copy = COPY(x);
    return copy;
}
bool layout_unit_layout_unit_pair_list_equal(struct layout_unit_layout_unit_pair_list a, struct layout_unit_layout_unit_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_unit_layout_unit_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_unit_layout_unit_pair_list_compare(struct layout_unit_layout_unit_pair_list a, struct layout_unit_layout_unit_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_unit_layout_unit_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_layout_unit_x2_pair size_layout_unit_x2_pair_clone(const struct size_layout_unit_x2_pair *x) {
    return *x;
}
bool size_layout_unit_x2_pair_equal(const struct size_layout_unit_x2_pair *a, const struct size_layout_unit_x2_pair *b) {
    return a->first == b->first && layout_unit_x2_equal(&a->second, &b->second);
}
int size_layout_unit_x2_pair_compare(const struct size_layout_unit_x2_pair *a, const struct size_layout_unit_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : layout_unit_x2_compare(&a->second, &b->second);
}
struct size_layout_unit_x2_pair_option size_layout_unit_x2_pair_option_clone(struct size_layout_unit_x2_pair_option x) {
    return x;
}
bool size_layout_unit_x2_pair_option_equal(struct size_layout_unit_x2_pair_option a, struct size_layout_unit_x2_pair_option b) {
    return a.some == b.some && (!a.some || size_layout_unit_x2_pair_equal(&a.value, &b.value));
}
int size_layout_unit_x2_pair_option_compare(struct size_layout_unit_x2_pair_option a, struct size_layout_unit_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_layout_unit_x2_pair_compare(&a.value, &b.value);
}
struct size_size_layout_unit_x2_pair_list_map size_size_layout_unit_x2_pair_list_map_clone(struct size_size_layout_unit_x2_pair_list_map x) {
    struct size_size_layout_unit_x2_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_layout_unit_x2_pair_list_clone(item->value);
    }
    return copy;
}
bool size_size_layout_unit_x2_pair_list_map_equal(struct size_size_layout_unit_x2_pair_list_map a, struct size_size_layout_unit_x2_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_layout_unit_x2_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_layout_unit_x2_pair_list_map_compare(struct size_size_layout_unit_x2_pair_list_map a, struct size_size_layout_unit_x2_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_layout_unit_x2_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_layout_unit_x2_pair_list size_layout_unit_x2_pair_list_clone(struct size_layout_unit_x2_pair_list x) {
    struct size_layout_unit_x2_pair_list copy = COPY(x);
    return copy;
}
bool size_layout_unit_x2_pair_list_equal(struct size_layout_unit_x2_pair_list a, struct size_layout_unit_x2_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_layout_unit_x2_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_layout_unit_x2_pair_list_compare(struct size_layout_unit_x2_pair_list a, struct size_layout_unit_x2_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_layout_unit_x2_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_point_list layout_point_list_clone(struct layout_point_list x) {
    struct layout_point_list copy = COPY(x);
    return copy;
}
bool layout_point_list_equal(struct layout_point_list a, struct layout_point_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_point_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_point_list_compare(struct layout_point_list a, struct layout_point_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_point_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_unit_set layout_unit_set_clone(struct layout_unit_set x) {
    struct layout_unit_set copy = COPY(x);
    return copy;
}
bool layout_unit_set_equal(struct layout_unit_set a, struct layout_unit_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_unit_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_unit_set_compare(struct layout_unit_set a, struct layout_unit_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_unit_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_unit_x2_x2 layout_unit_x2_x2_clone(const struct layout_unit_x2_x2 *x) {
    return *x;
}
bool layout_unit_x2_x2_equal(const struct layout_unit_x2_x2 *a, const struct layout_unit_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int layout_unit_x2_x2_compare(const struct layout_unit_x2_x2 *a, const struct layout_unit_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_sides_option layout_sides_option_clone(struct layout_sides_option x) {
    return x;
}
bool layout_sides_option_equal(struct layout_sides_option a, struct layout_sides_option b) {
    return a.some == b.some && (!a.some || layout_sides_equal(a.value, b.value));
}
int layout_sides_option_compare(struct layout_sides_option a, struct layout_sides_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_sides_compare(a.value, b.value);
}
struct layout_unit_list layout_unit_list_clone(struct layout_unit_list x) {
    struct layout_unit_list copy = COPY(x);
    return copy;
}
bool layout_unit_list_equal(struct layout_unit_list a, struct layout_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_unit_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int layout_unit_list_compare(struct layout_unit_list a, struct layout_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_unit_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_unit_layout_unit_list_pair layout_unit_layout_unit_list_pair_clone(const struct layout_unit_layout_unit_list_pair *x) {
    struct layout_unit_layout_unit_list_pair copy = *x;
    copy.second = layout_unit_list_clone(copy.second);
    return copy;
}
bool layout_unit_layout_unit_list_pair_equal(const struct layout_unit_layout_unit_list_pair *a, const struct layout_unit_layout_unit_list_pair *b) {
    return layout_unit_equal(a->first, b->first) && layout_unit_list_equal(a->second, b->second);
}
int layout_unit_layout_unit_list_pair_compare(const struct layout_unit_layout_unit_list_pair *a, const struct layout_unit_layout_unit_list_pair *b) {
    int order = layout_unit_compare(a->first, b->first);
    return order ? order : layout_unit_list_compare(a->second, b->second);
}
struct layout_rect_option layout_rect_option_clone(struct layout_rect_option x) {
    return x;
}
bool layout_rect_option_equal(struct layout_rect_option a, struct layout_rect_option b) {
    return a.some == b.some && (!a.some || layout_rect_equal(a.value, b.value));
}
int layout_rect_option_compare(struct layout_rect_option a, struct layout_rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_rect_compare(a.value, b.value);
}
struct layout_unit_option_option layout_unit_option_option_clone(struct layout_unit_option_option x) {
    return x;
}
bool layout_unit_option_option_equal(struct layout_unit_option_option a, struct layout_unit_option_option b) {
    return a.some == b.some && (!a.some || layout_unit_option_equal(a.value, b.value));
}
int layout_unit_option_option_compare(struct layout_unit_option_option a, struct layout_unit_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_option_compare(a.value, b.value);
}
struct layout_unit_x2_option_x2 layout_unit_x2_option_x2_clone(const struct layout_unit_x2_option_x2 *x) {
    return *x;
}
bool layout_unit_x2_option_x2_equal(const struct layout_unit_x2_option_x2 *a, const struct layout_unit_x2_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_x2_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_x2_option_x2_compare(const struct layout_unit_x2_option_x2 *a, const struct layout_unit_x2_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_x2_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_sum_x2 layout_sum_x2_clone(const struct layout_sum_x2 *x) {
    return *x;
}
bool layout_sum_x2_equal(const struct layout_sum_x2 *a, const struct layout_sum_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_sum_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_sum_x2_compare(const struct layout_sum_x2 *a, const struct layout_sum_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_sum_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_bool_pair_option layout_unit_bool_pair_option_clone(struct layout_unit_bool_pair_option x) {
    return x;
}
bool layout_unit_bool_pair_option_equal(struct layout_unit_bool_pair_option a, struct layout_unit_bool_pair_option b) {
    return a.some == b.some && (!a.some || layout_unit_bool_pair_equal(a.value, b.value));
}
int layout_unit_bool_pair_option_compare(struct layout_unit_bool_pair_option a, struct layout_unit_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_bool_pair_compare(a.value, b.value);
}
struct layout_unit_option_x2_x2 layout_unit_option_x2_x2_clone(const struct layout_unit_option_x2_x2 *x) {
    return *x;
}
bool layout_unit_option_x2_x2_equal(const struct layout_unit_option_x2_x2 *a, const struct layout_unit_option_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_option_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int layout_unit_option_x2_x2_compare(const struct layout_unit_option_x2_x2 *a, const struct layout_unit_option_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_option_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_i64_pair layout_unit_i64_pair_clone(struct layout_unit_i64_pair x) {
    return x;
}
bool layout_unit_i64_pair_equal(struct layout_unit_i64_pair a, struct layout_unit_i64_pair b) {
    return layout_unit_equal(a.first, b.first) && a.second == b.second;
}
int layout_unit_i64_pair_compare(struct layout_unit_i64_pair a, struct layout_unit_i64_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct i64_layout_unit_pair i64_layout_unit_pair_clone(struct i64_layout_unit_pair x) {
    return x;
}
bool i64_layout_unit_pair_equal(struct i64_layout_unit_pair a, struct i64_layout_unit_pair b) {
    return a.first == b.first && layout_unit_equal(a.second, b.second);
}
int i64_layout_unit_pair_compare(struct i64_layout_unit_pair a, struct i64_layout_unit_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct bool_layout_unit_x2_pair bool_layout_unit_x2_pair_clone(const struct bool_layout_unit_x2_pair *x) {
    return *x;
}
bool bool_layout_unit_x2_pair_equal(const struct bool_layout_unit_x2_pair *a, const struct bool_layout_unit_x2_pair *b) {
    return a->first == b->first && layout_unit_x2_equal(&a->second, &b->second);
}
int bool_layout_unit_x2_pair_compare(const struct bool_layout_unit_x2_pair *a, const struct bool_layout_unit_x2_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : layout_unit_x2_compare(&a->second, &b->second);
}
struct bool_layout_unit_x2_pair_option bool_layout_unit_x2_pair_option_clone(struct bool_layout_unit_x2_pair_option x) {
    return x;
}
bool bool_layout_unit_x2_pair_option_equal(struct bool_layout_unit_x2_pair_option a, struct bool_layout_unit_x2_pair_option b) {
    return a.some == b.some && (!a.some || bool_layout_unit_x2_pair_equal(&a.value, &b.value));
}
int bool_layout_unit_x2_pair_option_compare(struct bool_layout_unit_x2_pair_option a, struct bool_layout_unit_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_layout_unit_x2_pair_compare(&a.value, &b.value);
}
struct layout_unit_x2_list layout_unit_x2_list_clone(struct layout_unit_x2_list x) {
    struct layout_unit_x2_list copy = COPY(x);
    return copy;
}
bool layout_unit_x2_list_equal(struct layout_unit_x2_list a, struct layout_unit_x2_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(layout_unit_x2_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int layout_unit_x2_list_compare(struct layout_unit_x2_list a, struct layout_unit_x2_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = layout_unit_x2_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_layout_unit_pair_list size_range_layout_unit_pair_list_clone(struct size_range_layout_unit_pair_list x) {
    struct size_range_layout_unit_pair_list copy = COPY(x);
    return copy;
}
bool size_range_layout_unit_pair_list_equal(struct size_range_layout_unit_pair_list a, struct size_range_layout_unit_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_layout_unit_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_layout_unit_pair_list_compare(struct size_range_layout_unit_pair_list a, struct size_range_layout_unit_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_layout_unit_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_layout_unit_pair size_range_layout_unit_pair_clone(struct size_range_layout_unit_pair x) {
    return x;
}
bool size_range_layout_unit_pair_equal(struct size_range_layout_unit_pair a, struct size_range_layout_unit_pair b) {
    return size_range_equal(a.first, b.first) && layout_unit_equal(a.second, b.second);
}
int size_range_layout_unit_pair_compare(struct size_range_layout_unit_pair a, struct size_range_layout_unit_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct size_size_pair_layout_unit_pair size_size_pair_layout_unit_pair_clone(struct size_size_pair_layout_unit_pair x) {
    return x;
}
bool size_size_pair_layout_unit_pair_equal(struct size_size_pair_layout_unit_pair a, struct size_size_pair_layout_unit_pair b) {
    return size_size_pair_equal(a.first, b.first) && layout_unit_equal(a.second, b.second);
}
int size_size_pair_layout_unit_pair_compare(struct size_size_pair_layout_unit_pair a, struct size_size_pair_layout_unit_pair b) {
    int order = size_size_pair_compare(a.first, b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct size_size_pair_layout_unit_pair_option size_size_pair_layout_unit_pair_option_clone(struct size_size_pair_layout_unit_pair_option x) {
    return x;
}
bool size_size_pair_layout_unit_pair_option_equal(struct size_size_pair_layout_unit_pair_option a, struct size_size_pair_layout_unit_pair_option b) {
    return a.some == b.some && (!a.some || size_size_pair_layout_unit_pair_equal(a.value, b.value));
}
int size_size_pair_layout_unit_pair_option_compare(struct size_size_pair_layout_unit_pair_option a, struct size_size_pair_layout_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_size_pair_layout_unit_pair_compare(a.value, b.value);
}
struct bool_layout_unit_pair bool_layout_unit_pair_clone(struct bool_layout_unit_pair x) {
    return x;
}
bool bool_layout_unit_pair_equal(struct bool_layout_unit_pair a, struct bool_layout_unit_pair b) {
    return a.first == b.first && layout_unit_equal(a.second, b.second);
}
int bool_layout_unit_pair_compare(struct bool_layout_unit_pair a, struct bool_layout_unit_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct layout_point_i64_x2_pair layout_point_i64_x2_pair_clone(const struct layout_point_i64_x2_pair *x) {
    return *x;
}
bool layout_point_i64_x2_pair_equal(const struct layout_point_i64_x2_pair *a, const struct layout_point_i64_x2_pair *b) {
    return layout_point_equal(a->first, b->first) && i64_x2_equal(&a->second, &b->second);
}
int layout_point_i64_x2_pair_compare(const struct layout_point_i64_x2_pair *a, const struct layout_point_i64_x2_pair *b) {
    int order = layout_point_compare(a->first, b->first);
    return order ? order : i64_x2_compare(&a->second, &b->second);
}
struct layout_point_i64_x2_pair_option layout_point_i64_x2_pair_option_clone(struct layout_point_i64_x2_pair_option x) {
    return x;
}
bool layout_point_i64_x2_pair_option_equal(struct layout_point_i64_x2_pair_option a, struct layout_point_i64_x2_pair_option b) {
    return a.some == b.some && (!a.some || layout_point_i64_x2_pair_equal(&a.value, &b.value));
}
int layout_point_i64_x2_pair_option_compare(struct layout_point_i64_x2_pair_option a, struct layout_point_i64_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_point_i64_x2_pair_compare(&a.value, &b.value);
}
struct i64_layout_unit_pair_x2 i64_layout_unit_pair_x2_clone(const struct i64_layout_unit_pair_x2 *x) {
    return *x;
}
bool i64_layout_unit_pair_x2_equal(const struct i64_layout_unit_pair_x2 *a, const struct i64_layout_unit_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i64_layout_unit_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i64_layout_unit_pair_x2_compare(const struct i64_layout_unit_pair_x2 *a, const struct i64_layout_unit_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i64_layout_unit_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct layout_unit_layout_unit_layout_unit_triple layout_unit_layout_unit_layout_unit_triple_clone(struct layout_unit_layout_unit_layout_unit_triple x) {
    return x;
}
bool layout_unit_layout_unit_layout_unit_triple_equal(struct layout_unit_layout_unit_layout_unit_triple a, struct layout_unit_layout_unit_layout_unit_triple b) {
    return layout_unit_equal(a.first, b.first) && layout_unit_equal(a.second, b.second) && layout_unit_equal(a.third, b.third);
}
int layout_unit_layout_unit_layout_unit_triple_compare(struct layout_unit_layout_unit_layout_unit_triple a, struct layout_unit_layout_unit_layout_unit_triple b) {
    int order = layout_unit_compare(a.first, b.first);
    if (!order) order = layout_unit_compare(a.second, b.second);
    return order ? order : layout_unit_compare(a.third, b.third);
}
struct layout_unit_layout_unit_layout_unit_triple_option layout_unit_layout_unit_layout_unit_triple_option_clone(struct layout_unit_layout_unit_layout_unit_triple_option x) {
    return x;
}
bool layout_unit_layout_unit_layout_unit_triple_option_equal(struct layout_unit_layout_unit_layout_unit_triple_option a, struct layout_unit_layout_unit_layout_unit_triple_option b) {
    return a.some == b.some && (!a.some || layout_unit_layout_unit_layout_unit_triple_equal(a.value, b.value));
}
int layout_unit_layout_unit_layout_unit_triple_option_compare(struct layout_unit_layout_unit_layout_unit_triple_option a, struct layout_unit_layout_unit_layout_unit_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_layout_unit_layout_unit_triple_compare(a.value, b.value);
}
struct layout_unit_x4_layout_sides_layout_unit_x2_triple layout_unit_x4_layout_sides_layout_unit_x2_triple_clone(const struct layout_unit_x4_layout_sides_layout_unit_x2_triple *x) {
    return *x;
}
bool layout_unit_x4_layout_sides_layout_unit_x2_triple_equal(const struct layout_unit_x4_layout_sides_layout_unit_x2_triple *a, const struct layout_unit_x4_layout_sides_layout_unit_x2_triple *b) {
    return layout_unit_x4_equal(&a->first, &b->first) && layout_sides_equal(a->second, b->second) && layout_unit_x2_equal(&a->third, &b->third);
}
int layout_unit_x4_layout_sides_layout_unit_x2_triple_compare(const struct layout_unit_x4_layout_sides_layout_unit_x2_triple *a, const struct layout_unit_x4_layout_sides_layout_unit_x2_triple *b) {
    int order = layout_unit_x4_compare(&a->first, &b->first);
    if (!order) order = layout_sides_compare(a->second, b->second);
    return order ? order : layout_unit_x2_compare(&a->third, &b->third);
}
struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option layout_unit_x4_layout_sides_layout_unit_x2_triple_option_clone(struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option x) {
    return x;
}
bool layout_unit_x4_layout_sides_layout_unit_x2_triple_option_equal(struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option a, struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option b) {
    return a.some == b.some && (!a.some || layout_unit_x4_layout_sides_layout_unit_x2_triple_equal(&a.value, &b.value));
}
int layout_unit_x4_layout_sides_layout_unit_x2_triple_option_compare(struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option a, struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_x4_layout_sides_layout_unit_x2_triple_compare(&a.value, &b.value);
}
struct layout_unit_i64_option_pair layout_unit_i64_option_pair_clone(struct layout_unit_i64_option_pair x) {
    return x;
}
bool layout_unit_i64_option_pair_equal(struct layout_unit_i64_option_pair a, struct layout_unit_i64_option_pair b) {
    return layout_unit_equal(a.first, b.first) && i64_option_equal(a.second, b.second);
}
int layout_unit_i64_option_pair_compare(struct layout_unit_i64_option_pair a, struct layout_unit_i64_option_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : i64_option_compare(a.second, b.second);
}
struct layout_unit_i64_option_pair_option layout_unit_i64_option_pair_option_clone(struct layout_unit_i64_option_pair_option x) {
    return x;
}
bool layout_unit_i64_option_pair_option_equal(struct layout_unit_i64_option_pair_option a, struct layout_unit_i64_option_pair_option b) {
    return a.some == b.some && (!a.some || layout_unit_i64_option_pair_equal(a.value, b.value));
}
int layout_unit_i64_option_pair_option_compare(struct layout_unit_i64_option_pair_option a, struct layout_unit_i64_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_i64_option_pair_compare(a.value, b.value);
}
struct layout_unit_option_layout_unit_x2_pair layout_unit_option_layout_unit_x2_pair_clone(const struct layout_unit_option_layout_unit_x2_pair *x) {
    return *x;
}
bool layout_unit_option_layout_unit_x2_pair_equal(const struct layout_unit_option_layout_unit_x2_pair *a, const struct layout_unit_option_layout_unit_x2_pair *b) {
    return layout_unit_option_equal(a->first, b->first) && layout_unit_x2_equal(&a->second, &b->second);
}
int layout_unit_option_layout_unit_x2_pair_compare(const struct layout_unit_option_layout_unit_x2_pair *a, const struct layout_unit_option_layout_unit_x2_pair *b) {
    int order = layout_unit_option_compare(a->first, b->first);
    return order ? order : layout_unit_x2_compare(&a->second, &b->second);
}
int layout_unit_order(const void *a, const void *b) {
    return layout_unit_compare((*(const struct layout_unit *)a), (*(const struct layout_unit *)b));
}
