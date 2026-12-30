// Fixed-point box geometry and its conversion boundaries (LLP 1186 §1).
#ifndef COMPILER_LAYOUT_UNIT_H
#define COMPILER_LAYOUT_UNIT_H
#include "../base/common.h"

struct layout_unit {
    int32_t value;
};

// Sizes in one main axis after subtracting margins, gaps and box edges.
struct flex_item {
    struct layout_unit base;
    struct layout_unit min;
    struct layout_unit max;
    float grow;
    float shrink;
};

struct layout_sum {
    int64_t value;
};

struct layout_pos {
    int64_t value;
};

struct layout_size {
    struct layout_unit width;
    struct layout_unit height;
};

struct layout_point {
    struct layout_unit x;
    struct layout_unit y;
};

struct layout_rect {
    struct layout_unit x;
    struct layout_unit y;
    struct layout_unit width;
    struct layout_unit height;
};

struct layout_sides {
    struct layout_unit top;
    struct layout_unit right;
    struct layout_unit bottom;
    struct layout_unit left;
};

enum available_kind : uint8_t {
    AVAILABLE_DEFINITE,
    AVAILABLE_MIN_CONTENT,
    AVAILABLE_MAX_CONTENT,
};
struct available {
    enum available_kind kind;
    union {
        struct layout_unit definite;
    };
};

enum rounding : uint8_t {
    ROUNDING_TRUNC,
    ROUNDING_FLOOR,
    ROUNDING_CEIL,
    ROUNDING_NEAREST_AWAY,
};

enum unit_diagnostic : uint8_t {
    UNIT_DIAGNOSTIC_NAN_INPUT,
    UNIT_DIAGNOSTIC_ZERO_DENOMINATOR,
    UNIT_DIAGNOSTIC_SATURATED,
    UNIT_DIAGNOSTIC_FACTOR_CLAMPED,
    UNIT_DIAGNOSTIC_NEEDS_INTRINSIC_SIZE,
};

struct layout_unit_option {
    bool some;
    struct layout_unit value;
};

struct available_x2 {
    struct available at[2];
};

struct layout_unit_option_x2 {
    struct layout_unit_option at[2];
};

struct layout_point_option {
    bool some;
    struct layout_point value;
};

struct layout_unit_x2 {
    struct layout_unit at[2];
};

struct i64_layout_unit_bool_triple_list {
    struct i64_layout_unit_bool_triple *at;
    uint32_t count, room;
};

struct i64_layout_unit_bool_triple {
    int64_t first;
    struct layout_unit second;
    bool third;
};

struct layout_unit_x3 {
    struct layout_unit at[3];
};

struct layout_unit_x3_option {
    bool some;
    struct layout_unit_x3 value;
};

struct layout_unit_x4 {
    struct layout_unit at[4];
};

struct layout_point_layout_size_pair {
    struct layout_point first;
    struct layout_size second;
};

struct layout_point_layout_size_pair_option {
    bool some;
    struct layout_point_layout_size_pair value;
};

struct unit_diagnostic_option {
    bool some;
    enum unit_diagnostic value;
};

struct layout_unit_unit_diagnostic_option_pair {
    struct layout_unit first;
    struct unit_diagnostic_option second;
};

struct layout_unit_layout_unit_pair {
    struct layout_unit first;
    struct layout_unit second;
};

struct layout_unit_layout_unit_pair_option {
    bool some;
    struct layout_unit_layout_unit_pair value;
};

struct layout_unit_x2_option {
    bool some;
    struct layout_unit_x2 value;
};

struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple {
    struct layout_unit first;
    struct layout_unit second;
    struct layout_unit third;
    struct layout_unit_option fourth;
};

struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option {
    bool some;
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple value;
};

struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple {
    struct layout_unit_option first;
    struct layout_unit second;
    struct layout_unit third;
    struct layout_unit_option fourth;
};

struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option {
    bool some;
    struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple value;
};

struct layout_unit_option_x4 {
    struct layout_unit_option at[4];
};

struct layout_unit_x4_layout_unit_x2_pair {
    struct layout_unit_x4 first;
    struct layout_unit_x2 second;
};

struct layout_size_option {
    bool some;
    struct layout_size value;
};

struct layout_unit_bool_pair {
    struct layout_unit first;
    bool second;
};

struct available_option {
    bool some;
    struct available value;
};

struct size_layout_unit_pair {
    size_t first;
    struct layout_unit second;
};

struct size_layout_unit_pair_option {
    bool some;
    struct size_layout_unit_pair value;
};

struct layout_unit_layout_unit_pair_list {
    struct layout_unit_layout_unit_pair *at;
    uint32_t count, room;
};

struct size_layout_unit_x2_pair {
    size_t first;
    struct layout_unit_x2 second;
};

struct size_layout_unit_x2_pair_option {
    bool some;
    struct size_layout_unit_x2_pair value;
};

struct size_size_layout_unit_x2_pair_list_map {
    struct size_size_layout_unit_x2_pair_list_map_entry *at;
    uint32_t count, room;
};

struct size_layout_unit_x2_pair_list {
    struct size_layout_unit_x2_pair *at;
    uint32_t count, room;
};

struct layout_point_list {
    struct layout_point *at;
    uint32_t count, room;
};

struct layout_unit_set {
    struct layout_unit *at;
    uint32_t count, room;
};

struct layout_unit_x2_x2 {
    struct layout_unit_x2 at[2];
};

struct layout_sides_option {
    bool some;
    struct layout_sides value;
};

struct layout_unit_list {
    struct layout_unit *at;
    uint32_t count, room;
};

struct layout_unit_layout_unit_list_pair {
    struct layout_unit first;
    struct layout_unit_list second;
};

struct layout_rect_option {
    bool some;
    struct layout_rect value;
};

struct layout_unit_option_option {
    bool some;
    struct layout_unit_option value;
};

struct layout_unit_x2_option_x2 {
    struct layout_unit_x2_option at[2];
};

struct layout_sum_x2 {
    struct layout_sum at[2];
};

struct layout_unit_bool_pair_option {
    bool some;
    struct layout_unit_bool_pair value;
};

struct layout_unit_option_x2_x2 {
    struct layout_unit_option_x2 at[2];
};

struct layout_unit_i64_pair {
    struct layout_unit first;
    int64_t second;
};

struct i64_layout_unit_pair {
    int64_t first;
    struct layout_unit second;
};

struct bool_layout_unit_x2_pair {
    bool first;
    struct layout_unit_x2 second;
};

struct bool_layout_unit_x2_pair_option {
    bool some;
    struct bool_layout_unit_x2_pair value;
};

struct layout_unit_x2_list {
    struct layout_unit_x2 *at;
    uint32_t count, room;
};

struct size_range_layout_unit_pair_list {
    struct size_range_layout_unit_pair *at;
    uint32_t count, room;
};

struct size_range_layout_unit_pair {
    struct size_range first;
    struct layout_unit second;
};

struct size_size_pair_layout_unit_pair {
    struct size_size_pair first;
    struct layout_unit second;
};

struct size_size_pair_layout_unit_pair_option {
    bool some;
    struct size_size_pair_layout_unit_pair value;
};

struct bool_layout_unit_pair {
    bool first;
    struct layout_unit second;
};

struct layout_point_i64_x2_pair {
    struct layout_point first;
    struct i64_x2 second;
};

struct layout_point_i64_x2_pair_option {
    bool some;
    struct layout_point_i64_x2_pair value;
};

struct i64_layout_unit_pair_x2 {
    struct i64_layout_unit_pair at[2];
};

struct layout_unit_layout_unit_layout_unit_triple {
    struct layout_unit first;
    struct layout_unit second;
    struct layout_unit third;
};

struct layout_unit_layout_unit_layout_unit_triple_option {
    bool some;
    struct layout_unit_layout_unit_layout_unit_triple value;
};

struct layout_unit_x4_layout_sides_layout_unit_x2_triple {
    struct layout_unit_x4 first;
    struct layout_sides second;
    struct layout_unit_x2 third;
};

struct layout_unit_x4_layout_sides_layout_unit_x2_triple_option {
    bool some;
    struct layout_unit_x4_layout_sides_layout_unit_x2_triple value;
};

struct layout_unit_i64_option_pair {
    struct layout_unit first;
    struct i64_option second;
};

struct layout_unit_i64_option_pair_option {
    bool some;
    struct layout_unit_i64_option_pair value;
};

struct layout_unit_option_layout_unit_x2_pair {
    struct layout_unit_option first;
    struct layout_unit_x2 second;
};

struct size_size_layout_unit_x2_pair_list_map_entry {
    size_t key;
    struct size_layout_unit_x2_pair_list value;
};

#include "support.h"

// ---- layout/unit/src/lib.rs --------------------------------------------------------------------

enum : int32_t { LAYOUT_UNIT_LAYOUT_UNIT_SCALE = 64 };
// A line whose advance is within one layout unit of its offer still fits (CSS Text 3 §5: the
// browser compares in layout units). Greedy and balanced line breaking both decide fit by `fits`.
extern const double FIT_ALLOWANCE;
// Whether an advance of `used` pixels fits an offer of `offer` pixels.
bool layout_unit_fits(double used, double offer);
extern const int32_t LAYOUT_UNIT_LAYOUT_UNIT_LAYOUT_UNIT_SCALE;
extern const struct layout_unit LAYOUT_UNIT_ZERO;
extern const struct layout_unit LAYOUT_UNIT_MIN;
extern const struct layout_unit LAYOUT_UNIT_MAX;
struct layout_unit layout_unit_from_raw(int32_t raw);
int32_t layout_unit_raw(struct layout_unit self);
struct layout_unit layout_unit_own_add(struct layout_unit self, struct layout_unit rhs);
struct layout_unit layout_unit_own_sub(struct layout_unit self, struct layout_unit rhs);
bool layout_unit_from_f64(double v, enum rounding r, struct layout_unit *out, enum unit_diagnostic *error);
// Layout geometry clamps overflow while still refusing an undefined value.
bool layout_unit_saturating_from_f64(double v, enum rounding r, struct layout_unit *out, enum unit_diagnostic *error);
bool layout_unit_quantize(double v, enum rounding r, struct layout_unit_unit_diagnostic_option_pair *out, enum unit_diagnostic *error);
double layout_unit_to_f64(struct layout_unit self);
struct layout_unit layout_unit_add_add(struct layout_unit self, struct layout_unit rhs);
struct layout_unit layout_unit_sub_sub(struct layout_unit self, struct layout_unit rhs);
extern const struct layout_sum LAYOUT_SUM_ZERO;
struct layout_sum layout_sum_from_raw(int64_t raw);
int64_t layout_sum_raw(struct layout_sum self);
struct layout_sum layout_sum_add_unit(struct layout_sum self, struct layout_unit v);
struct layout_sum layout_sum_sub_unit(struct layout_sum self, struct layout_unit v);
struct layout_unit layout_sum_saturate_to_unit(struct layout_sum self);
struct layout_pos layout_pos_from_raw(int64_t raw);
int64_t layout_pos_raw(struct layout_pos self);
struct layout_unit_unit_diagnostic_option_pair layout_unit_narrow(__int128 v);
struct layout_unit_unit_diagnostic_option_pair layout_unit_mul_div(struct layout_unit len, int64_t num, int64_t den, enum rounding rounding);
// The percentage is a fraction of the basis (1.0 means 100%).
double layout_unit_percent_px(struct layout_unit basis, float fraction);
#endif
