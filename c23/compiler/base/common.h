// Lists, maps, options and tuples of plain values.
#ifndef COMPILER_COMMON_H
#define COMPILER_COMMON_H
#include "base.h"
#include "library.h"


struct u32_list {
    uint32_t *at;
    uint32_t count, room;
};

struct u32_option {
    bool some;
    uint32_t value;
};

struct u8_list {
    uint8_t *at;
    uint32_t count, room;
};

struct u32_set {
    uint32_t *at;
    uint32_t count, room;
};



struct slice_option {
    bool some;
    struct slice value;
};

struct slice_option_x5 {
    struct slice_option at[5];
};

struct size_set {
    size_t *at;
    uint32_t count, room;
};

struct size_option {
    bool some;
    size_t value;
};

struct slice_list_option {
    bool some;
    struct slice_list value;
};

struct slice_u32_pair_list {
    struct slice_u32_pair *at;
    uint32_t count, room;
};

struct slice_u32_pair {
    struct slice first;
    uint32_t second;
};

struct u32_slice_list_pair_list {
    struct u32_slice_list_pair *at;
    uint32_t count, room;
};

struct u32_slice_list_pair {
    uint32_t first;
    struct slice_list second;
};

struct size_list {
    size_t *at;
    uint32_t count, room;
};

struct slice_slice_pair_list {
    struct slice_slice_pair *at;
    uint32_t count, room;
};

struct slice_slice_pair {
    struct slice first;
    struct slice second;
};

struct u32_u32_pair_list {
    struct u32_u32_pair *at;
    uint32_t count, room;
};

struct u32_u32_pair {
    uint32_t first;
    uint32_t second;
};

struct bool_list {
    bool *at;
    uint32_t count, room;
};

struct slice_option_option {
    bool some;
    struct slice_option value;
};

struct f64_option {
    bool some;
    double value;
};

struct bool_option_list {
    struct bool_option *at;
    uint32_t count, room;
};

struct bool_option {
    bool some;
    bool value;
};

struct u16_option {
    bool some;
    uint16_t value;
};

struct size_size_size_triple {
    size_t first;
    size_t second;
    size_t third;
};

struct slice_list_size_set_pair {
    struct slice_list first;
    struct size_set second;
};

struct size_set_option {
    bool some;
    struct size_set value;
};

struct u32_x2 {
    uint32_t at[2];
};

struct u16_x4 {
    uint16_t at[4];
};

struct i16_x4 {
    int16_t at[4];
};

struct u8_x8 {
    uint8_t at[8];
};

struct u8_x11 {
    uint8_t at[11];
};

struct u16_x2 {
    uint16_t at[2];
};

struct u8_x4 {
    uint8_t at[4];
};

struct u32_x4 {
    uint32_t at[4];
};

struct u32_u32_pair_x4 {
    struct u32_u32_pair at[4];
};

struct u8_list_option {
    bool some;
    struct u8_list value;
};

struct u128_list {
    unsigned __int128 *at;
    uint32_t count, room;
};

struct u32_option_list_list {
    struct u32_option_list *at;
    uint32_t count, room;
};

struct u32_option_list {
    struct u32_option *at;
    uint32_t count, room;
};

struct pending_step {
    bool (*call)(void *context);
    void *context;
};

struct f32_option {
    bool some;
    float value;
};

struct f32_x3 {
    float at[3];
};

struct f32_x2 {
    float at[2];
};

struct f32_x3_option {
    bool some;
    struct f32_x3 value;
};

struct f32_f32_pair {
    float first;
    float second;
};

struct f32_f32_pair_option {
    bool some;
    struct f32_f32_pair value;
};

struct i32_x2 {
    int32_t at[2];
};

struct i32_option {
    bool some;
    int32_t value;
};

struct u32_x11 {
    uint32_t at[11];
};

struct u32_x11_option {
    bool some;
    struct u32_x11 value;
};

struct u64_option {
    bool some;
    uint64_t value;
};

struct i32_x4 {
    int32_t at[4];
};

struct i32_x4_x4 {
    struct i32_x4 at[4];
};

struct i32_x4_option {
    bool some;
    struct i32_x4 value;
};

struct i32_x4_x4_option {
    bool some;
    struct i32_x4_x4 value;
};

struct i32_option_x4 {
    struct i32_option at[4];
};

struct i32_x4_i32_option_x4_pair {
    struct i32_x4 first;
    struct i32_option_x4 second;
};

struct f32_x4 {
    float at[4];
};

struct f32_x4_x5 {
    struct f32_x4 at[5];
};

struct f32_x4_option {
    bool some;
    struct f32_x4 value;
};

struct i32_x2_option {
    bool some;
    struct i32_x2 value;
};

struct i32_x4_x5 {
    struct i32_x4 at[5];
};

struct i32_x4_x5_option {
    bool some;
    struct i32_x4_x5 value;
};

struct i32_i32_option_pair {
    int32_t first;
    struct i32_option second;
};

struct i32_i32_option_pair_option {
    bool some;
    struct i32_i32_option_pair value;
};

struct u32_bool_map {
    struct u32_bool_map_entry *at;
    uint32_t count, room;
};

struct u32_x3_list {
    struct u32_x3 *at;
    uint32_t count, room;
};

struct u32_x3 {
    uint32_t at[3];
};

struct u32_x2_list {
    struct u32_x2 *at;
    uint32_t count, room;
};

struct u32_x2_list_x2 {
    struct u32_x2_list at[2];
};

struct u8_x5 {
    uint8_t at[5];
};

struct u32_x2_option {
    bool some;
    struct u32_x2 value;
};

struct u32_x2_option_x4 {
    struct u32_x2_option at[4];
};

struct u32_x3_list_option {
    bool some;
    struct u32_x3_list value;
};

struct f32_x2_x4 {
    struct f32_x2 at[4];
};

struct slice_size_map {
    struct slice_size_map_entry *at;
    uint32_t count, room;
};

struct f64_list {
    double *at;
    uint32_t count, room;
};

struct f64_x2 {
    double at[2];
};

struct u64_u64_f64_x2_triple {
    uint64_t first;
    uint64_t second;
    struct f64_x2 third;
};

struct u64_u64_f64_x2_triple_option {
    bool some;
    struct u64_u64_f64_x2_triple value;
};

struct size_range {
    size_t start, end;
};

struct slice_bool_pair_list {
    struct slice_bool_pair *at;
    uint32_t count, room;
};

struct slice_bool_pair_list_option {
    bool some;
    struct slice_bool_pair_list value;
};

struct slice_bool_pair {
    struct slice first;
    bool second;
};

struct f64_x4 {
    double at[4];
};

struct u32_u32_u32_triple {
    uint32_t first;
    uint32_t second;
    uint32_t third;
};

struct slice_f64_bool_triple_list {
    struct slice_f64_bool_triple *at;
    uint32_t count, room;
};

struct slice_f64_bool_triple_list_option {
    bool some;
    struct slice_f64_bool_triple_list value;
};

struct slice_f64_bool_triple {
    struct slice first;
    double second;
    bool third;
};

struct u32_option_option {
    bool some;
    struct u32_option value;
};

struct slice_set_option {
    bool some;
    struct slice_set value;
};

struct u8_option {
    bool some;
    uint8_t value;
};

struct u16_u16_pair {
    uint16_t first;
    uint16_t second;
};

struct u16_u16_pair_option {
    bool some;
    struct u16_u16_pair value;
};

struct u16_f32_pair {
    uint16_t first;
    float second;
};

struct u64_list {
    uint64_t *at;
    uint32_t count, room;
};

struct u32_x5 {
    uint32_t at[5];
};

struct u16_u16_pair_list {
    struct u16_u16_pair *at;
    uint32_t count, room;
};

struct u16_u16_pair_list_x1 {
    struct u16_u16_pair_list at[1];
};

struct u32_u8_pair {
    uint32_t first;
    uint8_t second;
};

struct u32_u8_pair_option {
    bool some;
    struct u32_u8_pair value;
};

struct u64_x8_list {
    struct u64_x8 *at;
    uint32_t count, room;
};

struct u64_x8 {
    uint64_t at[8];
};

struct pending_step_list {
    struct pending_step *at;
    uint32_t count, room;
};

struct u64_x16 {
    uint64_t at[16];
};

struct f32_x2_list {
    struct f32_x2 *at;
    uint32_t count, room;
};

struct u64_x64 {
    uint64_t at[64];
};

struct u32_size_pair_option_x64_box_list {
    struct u32_size_pair_option_x64 **at;
    uint32_t count, room;
};

struct u32_size_pair {
    uint32_t first;
    size_t second;
};

struct u32_size_pair_option {
    bool some;
    struct u32_size_pair value;
};

struct u32_size_pair_option_x64 {
    struct u32_size_pair_option at[64];
};

struct u32_x4_option {
    bool some;
    struct u32_x4 value;
};

struct f64_x3 {
    double at[3];
};

struct bool_x4 {
    bool at[4];
};

struct slice_u32_map {
    struct slice_u32_map_entry *at;
    uint32_t count, room;
};

struct u64_x256_box_list {
    struct u64_x256 **at;
    uint32_t count, room;
};

struct u64_x256 {
    uint64_t at[256];
};

struct u16_bool_u32_u32_tuple {
    uint16_t first;
    bool second;
    uint32_t third;
    uint32_t fourth;
};

struct u32_range {
    uint32_t start, end;
};

struct u64_u32_pair_list {
    struct u64_u32_pair *at;
    uint32_t count, room;
};

struct u64_u32_pair {
    uint64_t first;
    uint32_t second;
};

struct u32_u16_pair {
    uint32_t first;
    uint16_t second;
};

struct u16_bool_u64_option_triple_u32_map {
    struct u16_bool_u64_option_triple_u32_map_entry *at;
    uint32_t count, room;
};

struct u16_bool_u64_option_triple {
    uint16_t first;
    bool second;
    struct u64_option third;
};

struct u16_bool_pair_slice_u32_map_map {
    struct u16_bool_pair_slice_u32_map_map_entry *at;
    uint32_t count, room;
};

struct u16_bool_pair {
    uint16_t first;
    bool second;
};

struct u16_bool_u32_u32_tuple_bool_option_map {
    struct u16_bool_u32_u32_tuple_bool_option_map_entry *at;
    uint32_t count, room;
};

struct f32_x2_x4_option {
    bool some;
    struct f32_x2_x4 value;
};

struct f32_x10 {
    float at[10];
};

struct f32_x2_option {
    bool some;
    struct f32_x2 value;
};

struct bool_x2 {
    bool at[2];
};

struct f32_x2_u8_pair {
    struct f32_x2 first;
    uint8_t second;
};

struct f32_x2_u8_pair_option {
    bool some;
    struct f32_x2_u8_pair value;
};

struct u16_list {
    uint16_t *at;
    uint32_t count, room;
};

struct u32_u8_map {
    struct u32_u8_map_entry *at;
    uint32_t count, room;
};

struct f32_x4_x2 {
    struct f32_x4 at[2];
};

struct f64_x4_option {
    bool some;
    struct f64_x4 value;
};

struct u8_x2 {
    uint8_t at[2];
};

struct u8_x2_option {
    bool some;
    struct u8_x2 value;
};

struct f32_x4_x3 {
    struct f32_x4 at[3];
};

struct f32_x4_x3_option {
    bool some;
    struct f32_x4_x3 value;
};

struct f64_f64_pair {
    double first;
    double second;
};

struct f64_f64_pair_option {
    bool some;
    struct f64_f64_pair value;
};

struct u64_size_pair {
    uint64_t first;
    size_t second;
};

struct size_slice_pair_list {
    struct size_slice_pair *at;
    uint32_t count, room;
};

struct size_slice_pair {
    size_t first;
    struct slice second;
};

struct slice_slice_map {
    struct slice_slice_map_entry *at;
    uint32_t count, room;
};

struct u8_list_slice_option_pair {
    struct u8_list first;
    struct slice_option second;
};

struct u8_list_slice_option_pair_option {
    bool some;
    struct u8_list_slice_option_pair value;
};

struct unit_slice_option_result {
    bool ok;
    union {
        struct slice_option error;
    };
};

struct size_size_pair {
    size_t first;
    size_t second;
};

struct size_size_pair_option {
    bool some;
    struct size_size_pair value;
};

struct u64_u64_map {
    struct u64_u64_map_entry *at;
    uint32_t count, room;
};

struct u64_u32_u32_pair_map {
    struct u64_u32_u32_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_pair_u64_pair_list {
    struct u32_u32_pair_u64_pair *at;
    uint32_t count, room;
};

struct u32_u32_pair_u64_pair {
    struct u32_u32_pair first;
    uint64_t second;
};

struct any_list {
    struct any *at;
    uint32_t count, room;
};

struct any_list_option {
    bool some;
    struct any_list value;
};

struct u32_u32_pair_u32_map {
    struct u32_u32_pair_u32_map_entry *at;
    uint32_t count, room;
};

struct u64_u32_map {
    struct u64_u32_map_entry *at;
    uint32_t count, room;
};

struct u32_x256_box_list {
    struct u32_x256 **at;
    uint32_t count, room;
};

struct u32_x256 {
    uint32_t at[256];
};

struct u32_size_pair_bool_map_box_option {
    bool some;
    struct u32_size_pair_bool_map *value;
};

struct u32_size_pair_bool_map {
    struct u32_size_pair_bool_map_entry *at;
    uint32_t count, room;
};

struct size_size_size_triple_list {
    struct size_size_size_triple *at;
    uint32_t count, room;
};

struct size_size_size_triple_list_option {
    bool some;
    struct size_size_size_triple_list value;
};

struct u64_u64_pair {
    uint64_t first;
    uint64_t second;
};

struct u32_x5_option {
    bool some;
    struct u32_x5 value;
};

struct u32_i32_i32_pair_map {
    struct u32_i32_i32_pair_map_entry *at;
    uint32_t count, room;
};

struct i32_i32_pair {
    int32_t first;
    int32_t second;
};

struct u8_x32 {
    uint8_t at[32];
};

struct u32_list_option {
    bool some;
    struct u32_list value;
};

struct slice_f64_x4_map {
    struct slice_f64_x4_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_option_pair_list {
    struct slice_slice_option_pair *at;
    uint32_t count, room;
};

struct slice_slice_option_pair {
    struct slice first;
    struct slice_option second;
};

struct slice_f64_x6_map {
    struct slice_f64_x6_map_entry *at;
    uint32_t count, room;
};

struct f64_x6 {
    double at[6];
};

struct slice_u32_x2_map {
    struct slice_u32_x2_map_entry *at;
    uint32_t count, room;
};

struct u32_u64_pair_list {
    struct u32_u64_pair *at;
    uint32_t count, room;
};

struct u32_u64_pair {
    uint32_t first;
    uint64_t second;
};

struct u64_u64_pair_set {
    struct u64_u64_pair *at;
    uint32_t count, room;
};

struct u32_slice_u32_triple {
    uint32_t first;
    struct slice second;
    uint32_t third;
};

struct u32_option_bool_pair {
    struct u32_option first;
    bool second;
};

struct u32_u8_bool_f32_x2_tuple {
    uint32_t first;
    uint8_t second;
    bool third;
    struct f32_x2 fourth;
};

struct u32_u8_bool_f32_x2_tuple_option {
    bool some;
    struct u32_u8_bool_f32_x2_tuple value;
};

struct u32_u32_pair_option {
    bool some;
    struct u32_u32_pair value;
};

struct bool_list_option {
    bool some;
    struct bool_list value;
};

struct u32_u32_pair_bool_map {
    struct u32_u32_pair_bool_map_entry *at;
    uint32_t count, room;
};

struct u32_bool_pair_bool_map {
    struct u32_bool_pair_bool_map_entry *at;
    uint32_t count, room;
};

struct u32_bool_pair {
    uint32_t first;
    bool second;
};

struct u32_u8_pair_list {
    struct u32_u8_pair *at;
    uint32_t count, room;
};

struct u32_i16_i16_triple_list {
    struct u32_i16_i16_triple *at;
    uint32_t count, room;
};

struct u32_i16_i16_triple {
    uint32_t first;
    int16_t second;
    int16_t third;
};

struct u32_i16_i16_triple_list_option {
    bool some;
    struct u32_i16_i16_triple_list value;
};

struct size_size_pair_list {
    struct size_size_pair *at;
    uint32_t count, room;
};

struct u8_x14 {
    uint8_t at[14];
};

struct u32_size_map {
    struct u32_size_map_entry *at;
    uint32_t count, room;
};

struct size_any_pair_list {
    struct size_any_pair *at;
    uint32_t count, room;
};

struct size_any_pair {
    size_t first;
    struct any second;
};

struct size_size_map {
    struct size_size_map_entry *at;
    uint32_t count, room;
};

struct u64_size_pair_option {
    bool some;
    struct u64_size_pair value;
};

struct size_list_option {
    bool some;
    struct size_list value;
};

struct u8_option_list {
    struct u8_option *at;
    uint32_t count, room;
};

struct size_option_list {
    struct size_option *at;
    uint32_t count, room;
};

struct u64_x4 {
    uint64_t at[4];
};

struct bool_x2_option {
    bool some;
    struct bool_x2 value;
};


struct u64_u8_list_size_triple_option_list {
    struct u64_u8_list_size_triple_option *at;
    uint32_t count, room;
};

struct u64_u8_list_size_triple {
    uint64_t first;
    struct u8_list second;
    size_t third;
};

struct u64_u8_list_size_triple_option {
    bool some;
    struct u64_u8_list_size_triple value;
};

struct i64_list {
    int64_t *at;
    uint32_t count, room;
};

struct u64_u32_pair_option_list {
    struct u64_u32_pair_option *at;
    uint32_t count, room;
};

struct u64_u32_pair_option {
    bool some;
    struct u64_u32_pair value;
};

struct size_range_list {
    struct size_range *at;
    uint32_t count, room;
};

struct f64_f64_pair_list {
    struct f64_f64_pair *at;
    uint32_t count, room;
};

struct size_x2 {
    size_t at[2];
};

struct u64_option_list {
    struct u64_option *at;
    uint32_t count, room;
};

struct i64_x4 {
    int64_t at[4];
};

struct u8_x3 {
    uint8_t at[3];
};

struct f32_i32_pair {
    float first;
    int32_t second;
};

struct f32_i32_pair_option {
    bool some;
    struct f32_i32_pair value;
};

struct i32_x5 {
    int32_t at[5];
};

struct i32_option_x2 {
    struct i32_option at[2];
};

struct i32_x3 {
    int32_t at[3];
};

struct i32_x3_option {
    bool some;
    struct i32_x3 value;
};

struct u32_option_u32_option_pair {
    struct u32_option first;
    struct u32_option second;
};

struct slice_x12 {
    struct slice at[12];
};

struct slice_x7 {
    struct slice at[7];
};

struct i64_u32_u32_triple {
    int64_t first;
    uint32_t second;
    uint32_t third;
};

struct u64_i32_pair {
    uint64_t first;
    int32_t second;
};

struct u8_x20 {
    uint8_t at[20];
};

struct u64_u64_u64_i32_tuple {
    uint64_t first;
    uint64_t second;
    uint64_t third;
    int32_t fourth;
};

struct u64_i32_pair_option {
    bool some;
    struct u64_i32_pair value;
};

struct u128_option {
    bool some;
    unsigned __int128 value;
};

struct f64_size_pair {
    double first;
    size_t second;
};

struct f64_size_pair_option {
    bool some;
    struct f64_size_pair value;
};

struct u8_list_u8_list_i64_triple {
    struct u8_list first;
    struct u8_list second;
    int64_t third;
};

struct u8_list_u8_list_i64_triple_option {
    bool some;
    struct u8_list_u8_list_i64_triple value;
};

struct u32_x40 {
    uint32_t at[40];
};

struct slice_u8_x3_pair {
    struct slice first;
    struct u8_x3 second;
};

struct slice_u8_x3_pair_x148 {
    struct slice_u8_x3_pair at[148];
};

struct u8_u8_pair {
    uint8_t first;
    uint8_t second;
};

struct u8_u8_pair_x26 {
    struct u8_u8_pair at[26];
};

struct u8_x3_option {
    bool some;
    struct u8_x3 value;
};

struct u8_x256 {
    uint8_t at[256];
};

struct f64_x16 {
    double at[16];
};

struct slice_f64_pair {
    struct slice first;
    double second;
};

struct slice_f64_pair_option {
    bool some;
    struct slice_f64_pair value;
};

struct scalar_x5 {
    uint32_t at[5];
};

struct slice_x3 {
    struct slice at[3];
};

struct slice_x3_slice_option_bool_triple {
    struct slice_x3 first;
    struct slice_option second;
    bool third;
};

struct slice_x3_slice_option_bool_triple_option {
    bool some;
    struct slice_x3_slice_option_bool_triple value;
};

struct slice_x3_slice_option_pair {
    struct slice_x3 first;
    struct slice_option second;
};

struct slice_x3_slice_option_pair_option {
    bool some;
    struct slice_x3_slice_option_pair value;
};

struct f64_bool_pair {
    double first;
    bool second;
};

struct f64_bool_pair_option {
    bool some;
    struct f64_bool_pair value;
};

struct f64_f64_f64_triple {
    double first;
    double second;
    double third;
};

struct f64_f64_f64_f64_tuple {
    double first;
    double second;
    double third;
    double fourth;
};

struct f64_x3_f64_pair {
    struct f64_x3 first;
    double second;
};

struct f32_u32_pair_list {
    struct f32_u32_pair *at;
    uint32_t count, room;
};

struct f32_u32_pair {
    float first;
    uint32_t second;
};

struct u32_x2_list_option {
    bool some;
    struct u32_x2_list value;
};

struct f32_list {
    float *at;
    uint32_t count, room;
};

struct f64_x255 {
    double at[255];
};

struct f64_x3_x3 {
    struct f64_x3 at[3];
};

struct f64_x3_option {
    bool some;
    struct f64_x3 value;
};

struct slice_slice_size_triple {
    struct slice first;
    struct slice second;
    size_t third;
};

struct slice_slice_size_triple_x12 {
    struct slice_slice_size_triple at[12];
};

struct slice_f64_list_f64_triple {
    struct slice first;
    struct f64_list second;
    double third;
};

struct slice_f64_list_f64_triple_option {
    bool some;
    struct slice_f64_list_f64_triple value;
};

struct slice_slice_pair_option {
    bool some;
    struct slice_slice_pair value;
};

struct f64_x7 {
    double at[7];
};

struct f32_f32_pair_list {
    struct f32_f32_pair *at;
    uint32_t count, room;
};

struct f32_x6 {
    float at[6];
};

struct slice_option_x6 {
    struct slice_option at[6];
};

struct slice_f64_pair_list {
    struct slice_f64_pair *at;
    uint32_t count, room;
};

struct slice_x8 {
    struct slice at[8];
};

struct u32_f64_pair_list {
    struct u32_f64_pair *at;
    uint32_t count, room;
};

struct u32_f64_pair {
    uint32_t first;
    double second;
};

struct f64_f64_option_f64_option_triple {
    double first;
    struct f64_option second;
    struct f64_option third;
};

struct f64_x2_option {
    bool some;
    struct f64_x2 value;
};

struct f64_f64_f64_triple_list {
    struct f64_f64_f64_triple *at;
    uint32_t count, room;
};

struct f64_f64_x2_pair {
    double first;
    struct f64_x2 second;
};

struct f64_f64_x2_pair_option {
    bool some;
    struct f64_f64_x2_pair value;
};

struct f64_x2_f64_pair {
    struct f64_x2 first;
    double second;
};

struct f64_x2_f64_pair_option {
    bool some;
    struct f64_x2_f64_pair value;
};

struct f64_x2_f64_f64_triple {
    struct f64_x2 first;
    double second;
    double third;
};

struct f64_x2_f64_f64_triple_option {
    bool some;
    struct f64_x2_f64_f64_triple value;
};

struct u64_set {
    uint64_t *at;
    uint32_t count, room;
};

struct bool_x29 {
    bool at[29];
};

struct u64_f64_f64_pair_map {
    struct u64_f64_f64_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_bool_map {
    struct u64_bool_map_entry *at;
    uint32_t count, room;
};

struct u64_bool_pair_list {
    struct u64_bool_pair *at;
    uint32_t count, room;
};

struct u64_bool_pair {
    uint64_t first;
    bool second;
};

struct u64_f64_x2_pair_list {
    struct u64_f64_x2_pair *at;
    uint32_t count, room;
};

struct u64_f64_x2_pair {
    uint64_t first;
    struct f64_x2 second;
};

struct u64_slice_map {
    struct u64_slice_map_entry *at;
    uint32_t count, room;
};

struct slice_f64_map {
    struct slice_f64_map_entry *at;
    uint32_t count, room;
};

struct u32_range_list {
    struct u32_range *at;
    uint32_t count, room;
};

struct f64_f64_option_pair {
    double first;
    struct f64_option second;
};

struct f64_option_f64_option_pair {
    struct f64_option first;
    struct f64_option second;
};

struct f64_x2_list {
    struct f64_x2 *at;
    uint32_t count, room;
};

struct f64_f64_f64_triple_x7 {
    struct f64_f64_f64_triple at[7];
};

struct u32_f64_x2_pair_list {
    struct u32_f64_x2_pair *at;
    uint32_t count, room;
};

struct u32_f64_x2_pair {
    uint32_t first;
    struct f64_x2 second;
};

struct u64_set_option {
    bool some;
    struct u64_set value;
};

struct f64_x4_f64_x4_pair {
    struct f64_x4 first;
    struct f64_x4 second;
};

struct u64_u64_option_f64_triple_list {
    struct u64_u64_option_f64_triple *at;
    uint32_t count, room;
};

struct u64_u64_option_f64_triple {
    uint64_t first;
    struct u64_option second;
    double third;
};

struct u64_slice_pair_list {
    struct u64_slice_pair *at;
    uint32_t count, room;
};

struct u64_slice_pair {
    uint64_t first;
    struct slice second;
};

struct size_bool_pair {
    size_t first;
    bool second;
};

struct slice_option_slice_list_pair {
    struct slice_option first;
    struct slice_list second;
};

struct slice_option_list {
    struct slice_option *at;
    uint32_t count, room;
};

struct slice_slice_pair_u32_map {
    struct slice_slice_pair_u32_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_slice_map {
    struct slice_slice_pair_slice_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_list_map {
    struct slice_slice_list_map_entry *at;
    uint32_t count, room;
};

struct u16_x2_option {
    bool some;
    struct u16_x2 value;
};

struct u32_slice_slice_pair_list_map {
    struct u32_slice_slice_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_slice_list_map_shared_map {
    struct slice_slice_slice_list_map_shared_map_entry *at;
    uint32_t count, room;
};

struct slice_f64_f64_pair_option_pair {
    struct slice first;
    struct f64_f64_pair_option second;
};

struct slice_f64_f64_pair_option_pair_option {
    bool some;
    struct slice_f64_f64_pair_option_pair value;
};

struct size_list_list {
    struct size_list *at;
    uint32_t count, room;
};

struct slice_x20 {
    struct slice at[20];
};

struct u32_u32_map {
    struct u32_u32_map_entry *at;
    uint32_t count, room;
};

struct size_size_set_pair {
    size_t first;
    struct size_set second;
};

struct size_set_list {
    struct size_set *at;
    uint32_t count, room;
};

struct size_size_bool_triple_list {
    struct size_size_bool_triple *at;
    uint32_t count, room;
};

struct size_size_bool_triple {
    size_t first;
    size_t second;
    bool third;
};

struct u32_bool_pair_option {
    bool some;
    struct u32_bool_pair value;
};

struct u32_u32_set_map {
    struct u32_u32_set_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_map_option {
    bool some;
    struct slice_slice_map value;
};

struct scalar_size_pair {
    uint32_t first;
    size_t second;
};

struct size_size_slice_triple_list {
    struct size_size_slice_triple *at;
    uint32_t count, room;
};

struct size_size_slice_triple {
    size_t first;
    size_t second;
    struct slice third;
};

struct slice_slice_slice_option_triple {
    struct slice first;
    struct slice second;
    struct slice_option third;
};

struct slice_bool_bool_pair_map {
    struct slice_bool_bool_pair_map_entry *at;
    uint32_t count, room;
};

struct bool_bool_pair {
    bool first;
    bool second;
};

struct slice_bool_pair_x13 {
    struct slice_bool_pair at[13];
};

struct slice_set_slice_set_pair {
    struct slice_set first;
    struct slice_set second;
};

struct slice_option_bool_pair_list {
    struct slice_option_bool_pair *at;
    uint32_t count, room;
};

struct slice_option_bool_pair {
    struct slice_option first;
    bool second;
};

struct slice_x6 {
    struct slice at[6];
};

struct slice_x5 {
    struct slice at[5];
};

struct slice_x16 {
    struct slice at[16];
};

struct slice_x13 {
    struct slice at[13];
};

struct slice_size_set_map {
    struct slice_size_set_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_u8_map_map {
    struct slice_slice_u8_map_map_entry *at;
    uint32_t count, room;
};

struct slice_u8_map {
    struct slice_u8_map_entry *at;
    uint32_t count, room;
};

struct bool_bool_pair_list {
    struct bool_bool_pair *at;
    uint32_t count, room;
};

struct slice_slice_pair_u8_map {
    struct slice_slice_pair_u8_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_set {
    struct slice_slice_pair *at;
    uint32_t count, room;
};

struct slice_size_slice_pair_list_map {
    struct slice_size_slice_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_x4 {
    struct slice at[4];
};

struct slice_size_size_pair_map {
    struct slice_size_size_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_option_slice_triple {
    struct slice first;
    struct slice_option second;
    struct slice third;
};

struct slice_slice_option_slice_triple_option {
    bool some;
    struct slice_slice_option_slice_triple value;
};

struct slice_x11 {
    struct slice at[11];
};

struct slice_size_pair {
    struct slice first;
    size_t second;
};

struct slice_slice_option_pair_option {
    bool some;
    struct slice_slice_option_pair value;
};

struct u32_u32_u32_u32_tuple {
    uint32_t first;
    uint32_t second;
    uint32_t third;
    uint32_t fourth;
};

struct scalar_scalar_pair {
    uint32_t first;
    uint32_t second;
};

struct slice_size_pair_option {
    bool some;
    struct slice_size_pair value;
};

struct u8_x24 {
    uint8_t at[24];
};

struct slice_slice_slice_map_pair {
    struct slice first;
    struct slice_slice_map second;
};

struct slice_list_list {
    struct slice_list *at;
    uint32_t count, room;
};

struct slice_list_set {
    struct slice_list *at;
    uint32_t count, room;
};

struct slice_u16_option_pair {
    struct slice first;
    struct u16_option second;
};

struct size_x16 {
    size_t at[16];
};

struct slice_list_size_option_size_option_triple {
    struct slice_list first;
    struct size_option second;
    struct size_option third;
};

struct slice_list_size_option_size_option_triple_option {
    bool some;
    struct slice_list_size_option_size_option_triple value;
};

struct slice_list_slice_pair {
    struct slice_list first;
    struct slice second;
};

struct slice_slice_x3_pair_list {
    struct slice_slice_x3_pair *at;
    uint32_t count, room;
};

struct slice_slice_x3_pair {
    struct slice first;
    struct slice_x3 second;
};

struct i64_i64_i64_triple {
    int64_t first;
    int64_t second;
    int64_t third;
};

struct i64_i64_i64_triple_option {
    bool some;
    struct i64_i64_i64_triple value;
};

struct i64_option {
    bool some;
    int64_t value;
};

struct scalar_list {
    uint32_t *at;
    uint32_t count, room;
};

struct u64_x3 {
    uint64_t at[3];
};

struct u32_u16_pair_option {
    bool some;
    struct u32_u16_pair value;
};

struct slice_x10 {
    struct slice at[10];
};

struct scalar_option {
    bool some;
    uint32_t value;
};

struct size_x79 {
    size_t at[79];
};

struct size_bool_pair_option {
    bool some;
    struct size_bool_pair value;
};

struct u32_x8 {
    uint32_t at[8];
};

struct slice_size_pair_list {
    struct slice_size_pair *at;
    uint32_t count, room;
};

struct size_u32_pair_list {
    struct size_u32_pair *at;
    uint32_t count, room;
};

struct size_u32_pair {
    size_t first;
    uint32_t second;
};

struct u32_bool_f64_option_triple_list {
    struct u32_bool_f64_option_triple *at;
    uint32_t count, room;
};

struct u32_bool_f64_option_triple {
    uint32_t first;
    bool second;
    struct f64_option third;
};

struct slice_u8_list_pair_list {
    struct slice_u8_list_pair *at;
    uint32_t count, room;
};

struct slice_u8_list_pair {
    struct slice first;
    struct u8_list second;
};

struct u32_u32_option_u32_option_pair_map {
    struct u32_u32_option_u32_option_pair_map_entry *at;
    uint32_t count, room;
};

struct u8_list_x79 {
    struct u8_list at[79];
};

struct bool_x3 {
    bool at[3];
};

struct u32_option_x3 {
    struct u32_option at[3];
};

struct u32_u32_list_pair {
    uint32_t first;
    struct u32_list second;
};

struct slice_size_pair_x82 {
    struct slice_size_pair at[82];
};

struct u64_x512 {
    uint64_t at[512];
};

struct u8_list_u32_option_option_pair {
    struct u8_list first;
    struct u32_option_option second;
};

struct slice_size_list_map {
    struct slice_size_list_map_entry *at;
    uint32_t count, room;
};

struct u32_slice_pair {
    uint32_t first;
    struct slice second;
};

struct slice_size_slice_size_map_shared_pair_map {
    struct slice_size_slice_size_map_shared_pair_map_entry *at;
    uint32_t count, room;
};

struct size_slice_size_map_shared_pair {
    size_t first;
    struct slice_size_map *second;
};

struct slice_slice_slice_map_map {
    struct slice_slice_slice_map_map_entry *at;
    uint32_t count, room;
};

struct slice_x2 {
    struct slice at[2];
};

struct slice_size_map_bool_pair {
    struct slice_size_map first;
    bool second;
};

struct slice_slice_option_list_map {
    struct slice_slice_option_list_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_list_slice_list_pair {
    struct slice_slice_pair_list first;
    struct slice_list second;
};

struct size_u64_pair_u32_size_pair_map {
    struct size_u64_pair_u32_size_pair_map_entry *at;
    uint32_t count, room;
};

struct size_u64_pair {
    size_t first;
    uint64_t second;
};

struct slice_x99 {
    struct slice at[99];
};

struct size_range_option {
    bool some;
    struct size_range value;
};

struct slice_slice_slice_triple_list {
    struct slice_slice_slice_triple *at;
    uint32_t count, room;
};

struct slice_slice_slice_triple {
    struct slice first;
    struct slice second;
    struct slice third;
};

struct slice_bool_pair_option {
    bool some;
    struct slice_bool_pair value;
};

struct size_slice_pair_list_list {
    struct size_slice_pair_list *at;
    uint32_t count, room;
};

struct bool_bool_bool_triple {
    bool first;
    bool second;
    bool third;
};

struct slice_set_list {
    struct slice_set *at;
    uint32_t count, room;
};

struct slice_bool_pair_bool_map {
    struct slice_bool_pair_bool_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_set_map {
    struct slice_slice_set_map_entry *at;
    uint32_t count, room;
};

struct slice_list_slice_list_pair {
    struct slice_list first;
    struct slice_list second;
};

struct slice_slice_slice_list_map_map {
    struct slice_slice_slice_list_map_map_entry *at;
    uint32_t count, room;
};

struct size_option_list_list {
    struct size_option_list *at;
    uint32_t count, room;
};

struct slice_size_map_list {
    struct slice_size_map *at;
    uint32_t count, room;
};

struct slice_slice_bool_triple {
    struct slice first;
    struct slice second;
    bool third;
};

struct slice_slice_bool_triple_option {
    bool some;
    struct slice_slice_bool_triple value;
};

struct f32_option_x4 {
    struct f32_option at[4];
};

struct slice_f32_list_pair_list {
    struct slice_f32_list_pair *at;
    uint32_t count, room;
};

struct slice_f32_list_pair {
    struct slice first;
    struct f32_list second;
};

struct f32_f32_pair_x2 {
    struct f32_f32_pair at[2];
};

struct f32_f32_pair_x2_option {
    bool some;
    struct f32_f32_pair_x2 value;
};

struct u64_x5 {
    uint64_t at[5];
};

struct slice_option_slice_option_pair {
    struct slice_option first;
    struct slice_option second;
};

struct u32_slice_pair_option {
    bool some;
    struct u32_slice_pair value;
};

struct u16_x64 {
    uint16_t at[64];
};

struct u16_x248 {
    uint16_t at[248];
};

struct f32_x3_f32_pair {
    struct f32_x3 first;
    float second;
};

struct f32_x3_f32_pair_option {
    bool some;
    struct f32_x3_f32_pair value;
};

struct i16_x4_option {
    bool some;
    struct i16_x4 value;
};

struct u16_x4_option {
    bool some;
    struct u16_x4 value;
};

struct slice_list_slice_pair_option {
    bool some;
    struct slice_list_slice_pair value;
};

struct u32_u32_pair_x16 {
    struct u32_u32_pair at[16];
};

struct u32_f32_pair {
    uint32_t first;
    float second;
};

struct u32_f32_pair_x8 {
    struct u32_f32_pair at[8];
};

struct u32_f32_pair_list {
    struct u32_f32_pair *at;
    uint32_t count, room;
};

struct bool_slice_list_pair {
    bool first;
    struct slice_list second;
};

struct bool_slice_list_pair_option {
    bool some;
    struct bool_slice_list_pair value;
};

struct scalar_f32_list_pair_list {
    struct scalar_f32_list_pair *at;
    uint32_t count, room;
};

struct scalar_f32_list_pair {
    uint32_t first;
    struct f32_list second;
};

struct i16_x3 {
    int16_t at[3];
};

struct slice_slice_pair_x5 {
    struct slice_slice_pair at[5];
};



struct f32_x4_x5_option {
    bool some;
    struct f32_x4_x5 value;
};

struct slice_slice_pair_x8 {
    struct slice_slice_pair at[8];
};

struct u8_u16_bool_triple {
    uint8_t first;
    uint16_t second;
    bool third;
};

struct u8_u16_pair {
    uint8_t first;
    uint16_t second;
};

struct u8_u16_pair_option {
    bool some;
    struct u8_u16_pair value;
};

struct closure_13 {
    struct f32_x3_f32_pair_option (*call)(struct slice);
};

struct bool_slice_pair_list {
    struct bool_slice_pair *at;
    uint32_t count, room;
};

struct bool_slice_pair {
    bool first;
    struct slice second;
};

struct slice_slice_bool_triple_list {
    struct slice_slice_bool_triple *at;
    uint32_t count, room;
};

struct u64_size_map {
    struct u64_size_map_entry *at;
    uint32_t count, room;
};

struct f32_option_option {
    bool some;
    struct f32_option value;
};

struct f32_x2_bool_pair {
    struct f32_x2 first;
    bool second;
};


struct f64_x3_f64_pair_option {
    bool some;
    struct f64_x3_f64_pair value;
};

struct f64_option_option {
    bool some;
    struct f64_option value;
};

struct bool_slice_pair_list_list {
    struct bool_slice_pair_list *at;
    uint32_t count, room;
};

struct bool_slice_pair_list_option {
    bool some;
    struct bool_slice_pair_list value;
};

struct bool_slice_pair_list_u16_map {
    struct bool_slice_pair_list_u16_map_entry *at;
    uint32_t count, room;
};

struct u32_slice_map {
    struct u32_slice_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_slice_pair_map {
    struct slice_slice_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct size_option_x2_list {
    struct size_option_x2 *at;
    uint32_t count, room;
};

struct size_option_x2 {
    struct size_option at[2];
};

struct u32_list_slice_list_pair_list {
    struct u32_list_slice_list_pair *at;
    uint32_t count, room;
};

struct u32_list_slice_list_pair {
    struct u32_list first;
    struct slice_list second;
};

struct slice_x2_option_list {
    struct slice_x2_option *at;
    uint32_t count, room;
};

struct slice_x2_option {
    bool some;
    struct slice_x2 value;
};

struct f64_f64_f64_u8_tuple {
    double first;
    double second;
    double third;
    uint8_t fourth;
};

struct f64_list_f64_pair {
    struct f64_list first;
    double second;
};

struct f64_option_list {
    struct f64_option *at;
    uint32_t count, room;
};

struct slice_option_x3 {
    struct slice_option at[3];
};

struct slice_size_slice_size_map_pair_map {
    struct slice_size_slice_size_map_pair_map_entry *at;
    uint32_t count, room;
};

struct size_slice_size_map_pair {
    size_t first;
    struct slice_size_map second;
};

struct size_size_pair_u32_list_slice_list_pair_map {
    struct size_size_pair_u32_list_slice_list_pair_map_entry *at;
    uint32_t count, room;
};

struct size_option_set_list {
    struct size_option_set *at;
    uint32_t count, room;
};

struct size_option_set {
    struct size_option *at;
    uint32_t count, room;
};

struct size_size_pair_size_option_x2_map {
    struct size_size_pair_size_option_x2_map_entry *at;
    uint32_t count, room;
};

struct f64_f64_f64_u8_tuple_option {
    bool some;
    struct f64_f64_f64_u8_tuple value;
};

struct u8_x16 {
    uint8_t at[16];
};

struct u8_x64 {
    uint8_t at[64];
};

struct u32_x64 {
    uint32_t at[64];
};


struct slice_slice_option_map {
    struct slice_slice_option_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_option_map_option {
    bool some;
    struct slice_slice_option_map value;
};

struct u32_u64_u64_triple {
    uint32_t first;
    uint64_t second;
    uint64_t third;
};

struct u32_u64_u64_triple_option {
    bool some;
    struct u32_u64_u64_triple value;
};

struct slice_slice_list_pair_list {
    struct slice_slice_list_pair *at;
    uint32_t count, room;
};

struct slice_slice_list_pair {
    struct slice first;
    struct slice_list second;
};

struct slice_slice_json_map_map {
    struct slice_slice_json_map_map_entry *at;
    uint32_t count, room;
};

struct slice_x26 {
    struct slice at[26];
};

struct json_option {
    bool some;
    struct json value;
};

struct slice_json_mut_pair_list {
    struct slice_json_mut_pair *at;
    uint32_t count, room;
};

struct slice_json_mut_pair {
    struct slice first;
    struct json *second;
};

struct slice_json_pair {
    struct slice first;
    struct json second;
};

struct slice_json_pair_option {
    bool some;
    struct slice_json_pair value;
};

struct slice_bool_map {
    struct slice_bool_map_entry *at;
    uint32_t count, room;
};

struct u32_mut_list {
    uint32_t **at;
    uint32_t count, room;
};

struct slice_x21 {
    struct slice at[21];
};

struct u8_x32_option {
    bool some;
    struct u8_x32 value;
};

struct u16_bool_pair_list {
    struct u16_bool_pair *at;
    uint32_t count, room;
};

struct slice_slice_u64_i64_option_tuple_list {
    struct slice_slice_u64_i64_option_tuple *at;
    uint32_t count, room;
};

struct slice_slice_u64_i64_option_tuple {
    struct slice first;
    struct slice second;
    uint64_t third;
    struct i64_option fourth;
};

struct bool_bool_pair_option {
    bool some;
    struct bool_bool_pair value;
};

struct slice_bool_bool_triple_list {
    struct slice_bool_bool_triple *at;
    uint32_t count, room;
};

struct slice_bool_bool_triple {
    struct slice first;
    bool second;
    bool third;
};

struct slice_scalar_option_pair {
    struct slice first;
    struct scalar_option second;
};

struct slice_list_slice_size_pair_list_pair {
    struct slice_list first;
    struct slice_size_pair_list second;
};

struct slice_list_slice_size_pair_list_pair_list {
    struct slice_list_slice_size_pair_list_pair *at;
    uint32_t count, room;
};

struct u32_u32_u32_triple_option {
    bool some;
    struct u32_u32_u32_triple value;
};

struct u32_u32_u32_option_triple {
    uint32_t first;
    uint32_t second;
    struct u32_option third;
};

struct u32_u32_u32_option_triple_option {
    bool some;
    struct u32_u32_u32_option_triple value;
};

struct u32_list_u32_map {
    struct u32_list_u32_map_entry *at;
    uint32_t count, room;
};

struct slice_size_size_result_map {
    struct slice_size_size_result_map_entry *at;
    uint32_t count, room;
};

struct size_size_result {
    bool ok;
    union {
        size_t value;
        size_t error;
    };
};

struct slice_json_list_pair_list {
    struct slice_json_list_pair *at;
    uint32_t count, room;
};

struct slice_json_list_pair {
    struct slice first;
    struct json_list second;
};

struct u32_u8_pair_set {
    struct u32_u8_pair *at;
    uint32_t count, room;
};

struct slice_u32_u32_pair_map {
    struct slice_u32_u32_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_u32_u32_pair_option_map {
    struct slice_u32_u32_pair_option_map_entry *at;
    uint32_t count, room;
};

struct u32_option_u32_pair {
    struct u32_option first;
    uint32_t second;
};

struct u32_u32_option_u32_option_pair_pair_list {
    struct u32_u32_option_u32_option_pair_pair *at;
    uint32_t count, room;
};

struct u32_u32_option_u32_option_pair_pair {
    uint32_t first;
    struct u32_option_u32_option_pair second;
};

struct size_u32_option_list_u32_option_triple {
    size_t first;
    struct u32_option_list second;
    struct u32_option third;
};

struct slice_u32_bool_triple_list {
    struct slice_u32_bool_triple *at;
    uint32_t count, room;
};

struct slice_u32_bool_triple {
    struct slice first;
    uint32_t second;
    bool third;
};

struct u16_set {
    uint16_t *at;
    uint32_t count, room;
};

struct slice_set_size_list_pair {
    struct slice_set first;
    struct size_list second;
};

struct bool_slice_set_option_bool_triple {
    bool first;
    struct slice_set_option second;
    bool third;
};

struct slice_size_map_slice_set_pair {
    struct slice_size_map first;
    struct slice_set second;
};

struct slice_slice_list_pair_x3 {
    struct slice_slice_list_pair at[3];
};

struct u8_u8_pair_list {
    struct u8_u8_pair *at;
    uint32_t count, room;
};

struct slice_x126 {
    struct slice at[126];
};

struct slice_option_json_ref_pair {
    struct slice_option first;
    const struct json *second;
};

struct slice_x47 {
    struct slice at[47];
};

struct slice_bool_map_option {
    bool some;
    struct slice_bool_map value;
};


struct slice_slice_list_pair_option {
    bool some;
    struct slice_slice_list_pair value;
};

struct slice_x9 {
    struct slice at[9];
};

struct slice_x27 {
    struct slice at[27];
};

struct slice_option_list_option {
    bool some;
    struct slice_option_list value;
};

struct size_size_slice_triple_list_scalar_option_pair {
    struct size_size_slice_triple_list first;
    struct scalar_option second;
};

struct slice_size_list_pair_list {
    struct slice_size_list_pair *at;
    uint32_t count, room;
};

struct slice_size_list_pair {
    struct slice first;
    struct size_list second;
};

struct f64_f64_pair_slice_result {
    bool ok;
    union {
        struct f64_f64_pair value;
        struct slice error;
    };
};

struct f64_f64_pair_slice_result_option {
    bool some;
    struct f64_f64_pair_slice_result value;
};

struct slice_slice_slice_pair_list_pair_list {
    struct slice_slice_slice_pair_list_pair *at;
    uint32_t count, room;
};

struct slice_slice_slice_pair_list_pair {
    struct slice first;
    struct slice_slice_pair_list second;
};

struct slice_x58 {
    struct slice at[58];
};

struct slice_f32_pair_list {
    struct slice_f32_pair *at;
    uint32_t count, room;
};

struct slice_f32_pair_list_option {
    bool some;
    struct slice_f32_pair_list value;
};

struct slice_f32_pair {
    struct slice first;
    float second;
};

struct slice_slice_option_pair_list_option {
    bool some;
    struct slice_slice_option_pair_list value;
};

struct slice_slice_pair_list_option {
    bool some;
    struct slice_slice_pair_list value;
};

struct u16_x299 {
    uint16_t at[299];
};

struct slice_x24 {
    struct slice at[24];
};

struct slice_x48 {
    struct slice at[48];
};

struct slice_list_bool_pair {
    struct slice_list first;
    bool second;
};

struct slice_list_bool_pair_option {
    bool some;
    struct slice_list_bool_pair value;
};

struct u32_u32_u32_triple_set {
    struct u32_u32_u32_triple *at;
    uint32_t count, room;
};

struct u64_option_list_list {
    struct u64_option_list *at;
    uint32_t count, room;
};

struct u32_u64_map {
    struct u32_u64_map_entry *at;
    uint32_t count, room;
};

struct u8_slice_pair {
    uint8_t first;
    struct slice second;
};

struct u8_slice_pair_option {
    bool some;
    struct u8_slice_pair value;
};

struct size_u32_pair_option {
    bool some;
    struct size_u32_pair value;
};

struct f64_f64_slice_triple {
    double first;
    double second;
    struct slice third;
};

struct f64_f64_slice_triple_option {
    bool some;
    struct f64_f64_slice_triple value;
};

struct slice_u16_pair_list {
    struct slice_u16_pair *at;
    uint32_t count, room;
};

struct slice_u16_pair {
    struct slice first;
    uint16_t second;
};

struct slice_slice_slice_bool_slice_tuple_list {
    struct slice_slice_slice_bool_slice_tuple *at;
    uint32_t count, room;
};

struct slice_slice_slice_bool_slice_tuple {
    struct slice first;
    struct slice second;
    struct slice third;
    bool fourth;
    struct slice fifth;
};

struct slice_f64_f64_pair_map {
    struct slice_f64_f64_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_f64_f64_pair_map_pair_list {
    struct slice_slice_f64_f64_pair_map_pair *at;
    uint32_t count, room;
};

struct slice_slice_f64_f64_pair_map_pair {
    struct slice first;
    struct slice_f64_f64_pair_map second;
};

struct slice_u8_pair_list {
    struct slice_u8_pair *at;
    uint32_t count, room;
};

struct slice_u8_pair {
    struct slice first;
    uint8_t second;
};

struct u32_u32_u32_u32_tuple_set {
    struct u32_u32_u32_u32_tuple *at;
    uint32_t count, room;
};

struct f32_f32_f32_triple {
    float first;
    float second;
    float third;
};

struct f32_f32_f32_triple_option {
    bool some;
    struct f32_f32_f32_triple value;
};

struct u8_x4_option {
    bool some;
    struct u8_x4 value;
};

struct slice_u32_pair_set {
    struct slice_u32_pair *at;
    uint32_t count, room;
};

struct slice_u32_u32_triple {
    struct slice first;
    uint32_t second;
    uint32_t third;
};

struct slice_u32_u32_triple_option {
    bool some;
    struct slice_u32_u32_triple value;
};

struct slice_option_x2 {
    struct slice_option at[2];
};

struct u32_u32_set_pair_list {
    struct u32_u32_set_pair *at;
    uint32_t count, room;
};

struct u32_u32_set_pair {
    uint32_t first;
    struct u32_set second;
};

struct size_slice_bool_pair_map {
    struct size_slice_bool_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_option_slice_option_pair_list {
    struct slice_option_slice_option_pair *at;
    uint32_t count, room;
};

struct u32_list_list {
    struct u32_list *at;
    uint32_t count, room;
};

struct u32_set_option {
    bool some;
    struct u32_set value;
};

struct size_size_pair_size_list_map {
    struct size_size_pair_size_list_map_entry *at;
    uint32_t count, room;
};

struct slice_size_x16_size_triple {
    struct slice first;
    struct size_x16 second;
    size_t third;
};

struct slice_size_x16_size_triple_option {
    bool some;
    struct slice_size_x16_size_triple value;
};

struct u64_slice_pair_option {
    bool some;
    struct u64_slice_pair value;
};

struct size_x2_u64_pair_list {
    struct size_x2_u64_pair *at;
    uint32_t count, room;
};

struct size_x2_u64_pair {
    struct size_x2 first;
    uint64_t second;
};

struct i64_i64_pair_list {
    struct i64_i64_pair *at;
    uint32_t count, room;
};

struct i64_i64_pair {
    int64_t first;
    int64_t second;
};

struct i32_size_pair {
    int32_t first;
    size_t second;
};

struct i64_option_x2 {
    struct i64_option at[2];
};

struct i64_x2 {
    int64_t at[2];
};

struct i64_option_i64_x2_pair_i64_x2_pair_list {
    struct i64_option_i64_x2_pair_i64_x2_pair *at;
    uint32_t count, room;
};

struct i64_option_i64_x2_pair {
    struct i64_option first;
    struct i64_x2 second;
};

struct i64_option_i64_x2_pair_i64_x2_pair {
    struct i64_option_i64_x2_pair first;
    struct i64_x2 second;
};

struct u128_size_u64_triple {
    unsigned __int128 first;
    size_t second;
    uint64_t third;
};

struct u128_size_u64_triple_option {
    bool some;
    struct u128_size_u64_triple value;
};

struct i128_i32_pair {
    __int128 first;
    int32_t second;
};

struct u8_bool_pair {
    uint8_t first;
    bool second;
};

struct u8_bool_pair_option {
    bool some;
    struct u8_bool_pair value;
};

struct u16_bool_pair_option {
    bool some;
    struct u16_bool_pair value;
};

struct size_size_size_size_tuple {
    size_t first;
    size_t second;
    size_t third;
    size_t fourth;
};

struct size_size_pair_set {
    struct size_size_pair *at;
    uint32_t count, room;
};

struct size_u64_u64_triple {
    size_t first;
    uint64_t second;
    uint64_t third;
};

struct u32_u128_u32_triple {
    uint32_t first;
    unsigned __int128 second;
    uint32_t third;
};

struct u64_u64_pair_option {
    bool some;
    struct u64_u64_pair value;
};

struct u32_x6 {
    uint32_t at[6];
};

struct u8_x816 {
    uint8_t at[816];
};

struct u8_x3240 {
    uint8_t at[3240];
};

struct u32_x303 {
    uint32_t at[303];
};

struct u8_x694 {
    uint8_t at[694];
};

struct u8_x544 {
    uint8_t at[544];
};

struct u8_x528 {
    uint8_t at[528];
};

struct u32_x62 {
    uint32_t at[62];
};

struct u8_x366 {
    uint8_t at[366];
};

struct i32_x46 {
    int32_t at[46];
};

struct u8_x102 {
    uint8_t at[102];
};

struct u8_x240 {
    uint8_t at[240];
};

struct u8_x400 {
    uint8_t at[400];
};

struct u8_x1904 {
    uint8_t at[1904];
};

struct u8_x3708 {
    uint8_t at[3708];
};

struct u32_x448 {
    uint32_t at[448];
};

struct u8_x1887 {
    uint8_t at[1887];
};

struct u8_x4280 {
    uint8_t at[4280];
};

struct u32_x632 {
    uint32_t at[632];
};

struct u8_x1989 {
    uint8_t at[1989];
};

struct u8_x680 {
    uint8_t at[680];
};

struct u8_x896 {
    uint8_t at[896];
};

struct u8_x1692 {
    uint8_t at[1692];
};

struct u8_x4440 {
    uint8_t at[4440];
};

struct u32_x714 {
    uint32_t at[714];
};

struct u8_x1877 {
    uint8_t at[1877];
};

struct u8_x1288 {
    uint8_t at[1288];
};

struct u32_x91 {
    uint32_t at[91];
};

struct u8_x285 {
    uint8_t at[285];
};

struct u16_x121 {
    uint16_t at[121];
};

struct scalar_x63 {
    uint32_t at[63];
};

struct u8_x63 {
    uint8_t at[63];
};

struct bool_x5 {
    bool at[5];
};

struct size_size_range_pair {
    size_t first;
    struct size_range second;
};

struct size_range_f64_pair {
    struct size_range first;
    double second;
};

struct size_range_f64_pair_option {
    bool some;
    struct size_range_f64_pair value;
};

struct size_size_pair_list_option {
    bool some;
    struct size_size_pair_list value;
};

struct bool_list_option_x2 {
    struct bool_list_option at[2];
};

struct bool_list_x2 {
    struct bool_list at[2];
};

struct size_u8_pair {
    size_t first;
    uint8_t second;
};

struct size_u8_pair_option {
    bool some;
    struct size_u8_pair value;
};

struct size_x8 {
    size_t at[8];
};

struct scalar_size_size_option_triple_list_list {
    struct scalar_size_size_option_triple_list *at;
    uint32_t count, room;
};

struct scalar_size_size_option_triple_list {
    struct scalar_size_size_option_triple *at;
    uint32_t count, room;
};

struct scalar_size_size_option_triple {
    uint32_t first;
    size_t second;
    struct size_option third;
};

struct scalar_size_map {
    struct scalar_size_map_entry *at;
    uint32_t count, room;
};

struct size_size_pair_list_list {
    struct size_size_pair_list *at;
    uint32_t count, room;
};

struct scalar_size_size_option_triple_option {
    bool some;
    struct scalar_size_size_option_triple value;
};

struct i32_list {
    int32_t *at;
    uint32_t count, room;
};

struct size_x2_x2 {
    struct size_x2 at[2];
};

struct i64_option_i64_pair {
    struct i64_option first;
    int64_t second;
};

struct size_x2_u64_map {
    struct size_x2_u64_map_entry *at;
    uint32_t count, room;
};

struct i64_i64_map {
    struct i64_i64_map_entry *at;
    uint32_t count, room;
};

struct i64_option_i64_x2_pair_i64_x2_map {
    struct i64_option_i64_x2_pair_i64_x2_map_entry *at;
    uint32_t count, room;
};

struct size_option_x32 {
    struct size_option at[32];
};

struct size_size_option_x32_pair {
    size_t first;
    struct size_option_x32 second;
};

struct size_size_option_x32_pair_option {
    bool some;
    struct size_size_option_x32_pair value;
};

struct i64_i64_map_option {
    bool some;
    struct i64_i64_map value;
};

struct i64_i64_map_option_x2 {
    struct i64_i64_map_option at[2];
};

struct bool_size_pair {
    bool first;
    size_t second;
};

struct bool_x2_list {
    struct bool_x2 *at;
    uint32_t count, room;
};

struct bool_x2_list_option {
    bool some;
    struct bool_x2_list value;
};

struct i64_range {
    int64_t start, end;
};

struct i64_range_option {
    bool some;
    struct i64_range value;
};

struct size_range_i64_pair_list {
    struct size_range_i64_pair *at;
    uint32_t count, room;
};

struct size_range_i64_pair {
    struct size_range first;
    int64_t second;
};

struct size_i64_map {
    struct size_i64_map_entry *at;
    uint32_t count, room;
};

struct size_i64_map_x2 {
    struct size_i64_map at[2];
};

struct size_i64_map_x2_x2 {
    struct size_i64_map_x2 at[2];
};

struct index_test_list {
    struct index_test *at;
    uint32_t count, room;
};

struct index_test {
    bool (*call)(void *context, size_t);
    void *context;
};

struct size_option_size_pair {
    struct size_option first;
    size_t second;
};

struct size_option_size_pair_option {
    bool some;
    struct size_option_size_pair value;
};

struct size_i64_pair {
    size_t first;
    int64_t second;
};

struct size_i64_pair_option {
    bool some;
    struct size_i64_pair value;
};

struct size_size_size_triple_option {
    bool some;
    struct size_size_size_triple value;
};

struct u32_list_u32_list_pair {
    struct u32_list first;
    struct u32_list second;
};

struct size_x3 {
    size_t at[3];
};

struct u32_size_pair_list {
    struct u32_size_pair *at;
    uint32_t count, room;
};

struct u32_size_pair_list_option {
    bool some;
    struct u32_size_pair_list value;
};

struct u32_u32_u32_triple_list {
    struct u32_u32_u32_triple *at;
    uint32_t count, room;
};


struct u32_f64_x2_map {
    struct u32_f64_x2_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_pair_x1 {
    struct u32_u32_pair at[1];
};

struct u32_u32_option_map {
    struct u32_u32_option_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple {
    uint32_t first;
    uint32_t second;
    uint32_t third;
    uint32_t fourth;
    uint32_t fifth;
    bool sixth;
    bool seventh;
    bool eighth;
    bool ninth;
};

struct unit_slice_result {
    bool ok;
    union {
        struct slice error;
    };
};

struct slice_option_x2_option {
    bool some;
    struct slice_option_x2 value;
};

struct size_u32_u64_triple_list {
    struct size_u32_u64_triple *at;
    uint32_t count, room;
};

struct size_u32_u64_triple {
    size_t first;
    uint32_t second;
    uint64_t third;
};

struct u32_u64_u32_pair_option_map {
    struct u32_u64_u32_pair_option_map_entry *at;
    uint32_t count, room;
};

struct u32_bool_pair_list {
    struct u32_bool_pair *at;
    uint32_t count, room;
};

struct size_size_size_size_tuple_list {
    struct size_size_size_size_tuple *at;
    uint32_t count, room;
};

struct u64_size_pair_x16 {
    struct u64_size_pair at[16];
};

struct u8_ref_size_pair {
    const uint8_t *first;
    size_t second;
};


struct u32_u64_pair_option {
    bool some;
    struct u32_u64_pair value;
};

struct bool_bool_u32_u64_pair_option_triple {
    bool first;
    bool second;
    struct u32_u64_pair_option third;
};

struct u32_x32 {
    uint32_t at[32];
};

struct slice_f64_x4_map_slice_f64_x4_map_pair {
    struct slice_f64_x4_map first;
    struct slice_f64_x4_map second;
};

struct f32_f32_f32_f32_tuple {
    float first;
    float second;
    float third;
    float fourth;
};

struct f32_f32_f32_f32_tuple_option {
    bool some;
    struct f32_f32_f32_f32_tuple value;
};

struct i64_u32_pair_list {
    struct i64_u32_pair *at;
    uint32_t count, room;
};

struct i64_u32_pair_list_option {
    bool some;
    struct i64_u32_pair_list value;
};

struct i64_u32_pair {
    int64_t first;
    uint32_t second;
};

struct i64_u32_pair_x16 {
    struct i64_u32_pair at[16];
};

struct u32_set_u32_set_pair {
    struct u32_set first;
    struct u32_set second;
};

struct u32_list_u32_size_pair_option_pair {
    struct u32_list first;
    struct u32_size_pair_option second;
};

struct u32_u32_option_u32_triple_list {
    struct u32_u32_option_u32_triple *at;
    uint32_t count, room;
};

struct u32_u32_option_u32_triple {
    uint32_t first;
    struct u32_option second;
    uint32_t third;
};

struct size_size_size_pair_map {
    struct size_size_size_pair_map_entry *at;
    uint32_t count, room;
};

struct size_size_size_pair_pair_list {
    struct size_size_size_pair_pair *at;
    uint32_t count, room;
};

struct size_size_size_pair_pair {
    size_t first;
    struct size_size_pair second;
};

struct u16_u32_x2_pair_list {
    struct u16_u32_x2_pair *at;
    uint32_t count, room;
};

struct u16_u32_x2_pair {
    uint16_t first;
    struct u32_x2 second;
};

struct u16_u32_x2_pair_option {
    bool some;
    struct u16_u32_x2_pair value;
};

struct u16_u32_pair_list {
    struct u16_u32_pair *at;
    uint32_t count, room;
};

struct u16_u32_pair {
    uint16_t first;
    uint32_t second;
};

struct u16_u32_pair_option {
    bool some;
    struct u16_u32_pair value;
};

struct u32_x64_shared_list {
    struct u32_x64 **at;
    uint32_t count, room;
};

struct u8_u8_pair_x16 {
    struct u8_u8_pair at[16];
};

struct f32_x13 {
    float at[13];
};

struct f32_x13_list {
    struct f32_x13 *at;
    uint32_t count, room;
};

struct f32_option_f32_pair {
    struct f32_option first;
    float second;
};

struct f32_x5 {
    float at[5];
};

struct u8_x22 {
    uint8_t at[22];
};

struct size_x9 {
    size_t at[9];
};

struct u8_x9 {
    uint8_t at[9];
};

struct size_size_set_map {
    struct size_size_set_map_entry *at;
    uint32_t count, room;
};

struct u32_f32_u32_triple {
    uint32_t first;
    float second;
    uint32_t third;
};

struct u32_f32_u32_triple_option {
    bool some;
    struct u32_f32_u32_triple value;
};

struct size_x2_option {
    bool some;
    struct size_x2 value;
};

struct size_size_option_pair {
    size_t first;
    struct size_option second;
};

struct bool_option_option {
    bool some;
    struct bool_option value;
};

struct offset_option {
    bool some;
    ptrdiff_t value;
};

struct bool_slice_option_pair {
    bool first;
    struct slice_option second;
};

struct bool_slice_option_pair_option {
    bool some;
    struct bool_slice_option_pair value;
};

struct u64_option_option {
    bool some;
    struct u64_option value;
};

struct u64_unit_result {
    bool ok;
    union {
        uint64_t value;
    };
};

struct u64_unit_result_option {
    bool some;
    struct u64_unit_result value;
};

struct u32_x2_x2 {
    struct u32_x2 at[2];
};

struct u32_x2_x2_option {
    bool some;
    struct u32_x2_x2 value;
};

struct bool_u64_pair {
    bool first;
    uint64_t second;
};

struct u32_option_list_option {
    bool some;
    struct u32_option_list value;
};

struct u32_u32_size_triple_list {
    struct u32_u32_size_triple *at;
    uint32_t count, room;
};

struct u32_u32_size_triple {
    uint32_t first;
    uint32_t second;
    size_t third;
};

struct u16_u16_x4_option_i16_x4_triple {
    uint16_t first;
    struct u16_x4_option second;
    struct i16_x4 third;
};

struct u32_size_pair_option_option {
    bool some;
    struct u32_size_pair_option value;
};

struct u32_f64_pair_option {
    bool some;
    struct u32_f64_pair value;
};

struct i32_x4_i32_x4_i64_i32_option_tuple {
    struct i32_x4 first;
    struct i32_x4 second;
    int64_t third;
    struct i32_option fourth;
};

struct u32_option_u32_pair_list {
    struct u32_option_u32_pair *at;
    uint32_t count, room;
};

struct bool_f32_x2_option_pair {
    bool first;
    struct f32_x2_option second;
};

struct u64_size_pair_x9 {
    struct u64_size_pair at[9];
};

struct u16_f32_pair_option {
    bool some;
    struct u16_f32_pair value;
};

struct f32_x4_option_option {
    bool some;
    struct f32_x4_option value;
};

struct f32_option_x2 {
    struct f32_option at[2];
};

struct u64_size_pair_list {
    struct u64_size_pair *at;
    uint32_t count, room;
};

struct f32_x11 {
    float at[11];
};

struct u64_slice_option_pair_list {
    struct u64_slice_option_pair *at;
    uint32_t count, room;
};

struct u64_slice_option_pair {
    uint64_t first;
    struct slice_option second;
};

struct f64_x23 {
    double at[23];
};

struct u32_size_pair_x16 {
    struct u32_size_pair at[16];
};

struct u32_x65 {
    uint32_t at[65];
};

struct u8_list_list {
    struct u8_list *at;
    uint32_t count, room;
};

struct slice_x38 {
    struct slice at[38];
};

struct slice_slice_slice_triple_option {
    bool some;
    struct slice_slice_slice_triple value;
};

struct u8_list_u8_list_pair {
    struct u8_list first;
    struct u8_list second;
};

struct slice_slice_u32_triple {
    struct slice first;
    struct slice second;
    uint32_t third;
};

struct slice_slice_u32_triple_x24 {
    struct slice_slice_u32_triple at[24];
};

struct u8_x413 {
    uint8_t at[413];
};

struct size_u8_list_pair {
    size_t first;
    struct u8_list second;
};

struct size_slice_list_map {
    struct size_slice_list_map_entry *at;
    uint32_t count, room;
};

struct size_slice_list_map_x1 {
    struct size_slice_list_map at[1];
};

struct size_slice_pair_list_x1 {
    struct size_slice_pair_list at[1];
};

struct size_u32_option_pair_list {
    struct size_u32_option_pair *at;
    uint32_t count, room;
};

struct size_u32_option_pair_list_x1 {
    struct size_u32_option_pair_list at[1];
};

struct size_u32_option_pair {
    size_t first;
    struct u32_option second;
};

struct size_size_size_pair_map_option {
    bool some;
    struct size_size_size_pair_map value;
};

struct u32_u64_pair_option_list {
    struct u32_u64_pair_option *at;
    uint32_t count, room;
};

struct size_u32_option_pair_option {
    bool some;
    struct size_u32_option_pair value;
};

struct size_slice_u8_triple {
    size_t first;
    struct slice second;
    uint8_t third;
};

struct size_slice_u8_triple_option {
    bool some;
    struct size_slice_u8_triple value;
};

struct slice_json_ref_pair_list {
    struct slice_json_ref_pair *at;
    uint32_t count, room;
};

struct slice_json_ref_pair {
    struct slice first;
    const struct json *second;
};

struct slice_x1 {
    struct slice at[1];
};

struct size_f64_pair {
    size_t first;
    double second;
};

struct size_f64_pair_option {
    bool some;
    struct size_f64_pair value;
};

struct size_range_x4 {
    struct size_range at[4];
};

struct u32_u32_list_size_list_pair_map {
    struct u32_u32_list_size_list_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_list_size_list_pair {
    struct u32_list first;
    struct size_list second;
};

struct size_u32_list_map {
    struct size_u32_list_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_u64_triple_list {
    struct u32_u32_u64_triple *at;
    uint32_t count, room;
};

struct u32_u32_u64_triple {
    uint32_t first;
    uint32_t second;
    uint64_t third;
};

struct slice_list_mut_slice_list_mut_pair {
    struct slice_list *first;
    struct slice_list *second;
};

struct slice_list_mut_slice_list_mut_pair_option {
    bool some;
    struct slice_list_mut_slice_list_mut_pair value;
};

struct u8_x21 {
    uint8_t at[21];
};

struct u32_slice_bool_triple {
    uint32_t first;
    struct slice second;
    bool third;
};

struct u16_option_option {
    bool some;
    struct u16_option value;
};

struct slice_slice_u32_size_tuple {
    struct slice first;
    struct slice second;
    uint32_t third;
    size_t fourth;
};

struct u16_slice_pair_list {
    struct u16_slice_pair *at;
    uint32_t count, room;
};

struct u16_slice_pair {
    uint16_t first;
    struct slice second;
};

struct u16_u32_slice_triple_list {
    struct u16_u32_slice_triple *at;
    uint32_t count, room;
};

struct u16_u32_slice_triple {
    uint16_t first;
    uint32_t second;
    struct slice third;
};

struct u16_x3 {
    uint16_t at[3];
};

struct u64_size_pair_set {
    struct u64_size_pair *at;
    uint32_t count, room;
};

struct size_list_size_list_pair {
    struct size_list first;
    struct size_list second;
};

struct u32_slice_pair_x2 {
    struct u32_slice_pair at[2];
};

struct u32_option_u32_slice_pair_x2_pair {
    struct u32_option first;
    struct u32_slice_pair_x2 second;
};

struct u32_option_u32_slice_pair_x2_pair_option {
    bool some;
    struct u32_option_u32_slice_pair_x2_pair value;
};

struct f32_x2_f32_x2_f32_triple {
    struct f32_x2 first;
    struct f32_x2 second;
    float third;
};

struct f32_x2_f32_x2_f32_triple_option {
    bool some;
    struct f32_x2_f32_x2_f32_triple value;
};

struct u32_u32_list_map {
    struct u32_u32_list_map_entry *at;
    uint32_t count, room;
};

struct dial_reader {
    struct u32_u8_pair_option (*call)(void *context, uint32_t, struct u32_option);
    void *context;
};

struct i64_slice_pair {
    int64_t first;
    struct slice second;
};

struct slice_f64_x2_pair {
    struct slice first;
    struct f64_x2 second;
};

struct slice_f64_x2_pair_option {
    bool some;
    struct slice_f64_x2_pair value;
};

struct i16_option {
    bool some;
    int16_t value;
};

struct bool_size_set_pair {
    bool first;
    struct size_set second;
};

struct size_option_size_set_pair {
    struct size_option first;
    struct size_set second;
};

struct size_slice_option_pair {
    size_t first;
    struct slice_option second;
};

struct slice_x14 {
    struct slice at[14];
};

struct i32_list_option {
    bool some;
    struct i32_list value;
};

struct u16_u8_pair_list {
    struct u16_u8_pair *at;
    uint32_t count, room;
};

struct u16_u8_pair {
    uint16_t first;
    uint8_t second;
};

struct slice_u16_u32_triple_list {
    struct slice_u16_u32_triple *at;
    uint32_t count, room;
};

struct slice_u16_u32_triple {
    struct slice first;
    uint16_t second;
    uint32_t third;
};

struct u16_u64_pair_list {
    struct u16_u64_pair *at;
    uint32_t count, room;
};

struct u16_u64_pair {
    uint16_t first;
    uint64_t second;
};

struct u32_slice_pair_list {
    struct u32_slice_pair *at;
    uint32_t count, room;
};

struct u32_u8_x2_pair {
    uint32_t first;
    struct u8_x2 second;
};

struct u32_u8_x2_pair_option {
    bool some;
    struct u32_u8_x2_pair value;
};

struct size_size_set_pair_list {
    struct size_size_set_pair *at;
    uint32_t count, room;
};

struct bool_f64_option_pair {
    bool first;
    struct f64_option second;
};

struct size_range_x3 {
    struct size_range at[3];
};

struct u32_i16_i16_triple_option {
    bool some;
    struct u32_i16_i16_triple value;
};

struct u16_x512 {
    uint16_t at[512];
};

struct i32_i32_i32_i32_option_tuple {
    int32_t first;
    int32_t second;
    int32_t third;
    struct i32_option fourth;
};

struct i32_i32_i32_i32_option_tuple_option {
    bool some;
    struct i32_i32_i32_i32_option_tuple value;
};

struct u32_f32_x4_x3_pair {
    uint32_t first;
    struct f32_x4_x3 second;
};

struct u32_f32_x4_x3_pair_option {
    bool some;
    struct u32_f32_x4_x3_pair value;
};

struct u8_u32_f32_x4_x3_pair_option_pair {
    uint8_t first;
    struct u32_f32_x4_x3_pair_option second;
};

struct u8_u32_f32_x4_x3_pair_option_pair_option {
    bool some;
    struct u8_u32_f32_x4_x3_pair_option_pair value;
};

struct size_slice_bool_pair_list_map {
    struct size_slice_bool_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_list_mut_u32_pair {
    struct slice_list *first;
    uint32_t second;
};

struct slice_list_mut_u32_pair_option {
    bool some;
    struct slice_list_mut_u32_pair value;
};

struct size_set_size_option_size_option_triple {
    struct size_set first;
    struct size_option second;
    struct size_option third;
};

struct size_set_size_option_size_option_triple_option {
    bool some;
    struct size_set_size_option_size_option_triple value;
};

struct f64_slice_pair {
    double first;
    struct slice second;
};

struct f64_slice_pair_option {
    bool some;
    struct f64_slice_pair value;
};

struct u32_u32_pair_set {
    struct u32_u32_pair *at;
    uint32_t count, room;
};

struct slice_list_slice_option_pair {
    struct slice_list first;
    struct slice_option second;
};

struct slice_list_slice_option_pair_option {
    bool some;
    struct slice_list_slice_option_pair value;
};

struct u32_u32_x3_list_pair {
    uint32_t first;
    struct u32_x3_list second;
};

struct i32_x4_i32_x4_i64_i32_option_tuple_option {
    bool some;
    struct i32_x4_i32_x4_i64_i32_option_tuple value;
};

struct bool_u32_pair {
    bool first;
    uint32_t second;
};

struct bool_u32_pair_set {
    struct bool_u32_pair *at;
    uint32_t count, room;
};

struct bool_u32_option_u32_option_list_triple {
    bool first;
    struct u32_option second;
    struct u32_option_list third;
};

struct bool_u32_option_u32_option_list_triple_option {
    bool some;
    struct bool_u32_option_u32_option_list_triple value;
};

struct u32_option_slice_option_pair {
    struct u32_option first;
    struct slice_option second;
};

struct slice_size_option_pair {
    struct slice first;
    struct size_option second;
};

struct u32_u64_u64_pair_map {
    struct u32_u64_u64_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_u64_option_pair_list {
    struct u64_u64_option_pair *at;
    uint32_t count, room;
};

struct u64_u64_u64_option_pair_list_pair {
    uint64_t first;
    struct u64_u64_option_pair_list second;
};

struct u64_u64_option_pair {
    uint64_t first;
    struct u64_option second;
};

struct u32_u64_u32_f32_f32_pair_triple_map {
    struct u32_u64_u32_f32_f32_pair_triple_map_entry *at;
    uint32_t count, room;
};

struct u64_u32_f32_f32_pair_triple {
    uint64_t first;
    uint32_t second;
    struct f32_f32_pair third;
};

struct u32_u32_u32_slice_option_triple_map {
    struct u32_u32_u32_slice_option_triple_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_slice_option_triple {
    uint32_t first;
    uint32_t second;
    struct slice_option third;
};

struct u32_u32_f32_f32_pair_pair_map {
    struct u32_u32_f32_f32_pair_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_f32_f32_pair_pair {
    uint32_t first;
    struct f32_f32_pair second;
};

struct slice_u64_set_map {
    struct slice_u64_set_map_entry *at;
    uint32_t count, room;
};

struct u32_slice_slice_triple_list {
    struct u32_slice_slice_triple *at;
    uint32_t count, room;
};

struct u32_slice_slice_triple {
    uint32_t first;
    struct slice second;
    struct slice third;
};

struct u32_u64_u32_pair_map {
    struct u32_u64_u32_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_u32_set_map {
    struct u64_u32_set_map_entry *at;
    uint32_t count, room;
};

struct slice_u32_set_map {
    struct slice_u32_set_map_entry *at;
    uint32_t count, room;
};

struct u32_slice_option_x2_map {
    struct u32_slice_option_x2_map_entry *at;
    uint32_t count, room;
};

struct u32_f32_x4_pair {
    uint32_t first;
    struct f32_x4 second;
};

struct u64_bool_pair_option {
    bool some;
    struct u64_bool_pair value;
};

struct u64_size_u8_x32_pair_map {
    struct u64_size_u8_x32_pair_map_entry *at;
    uint32_t count, room;
};

struct size_u8_x32_pair {
    size_t first;
    struct u8_x32 second;
};

struct size_x4 {
    size_t at[4];
};

struct u32_u8_pair_size_map {
    struct u32_u8_pair_size_map_entry *at;
    uint32_t count, room;
};

struct u32_u8_pair_list_set {
    struct u32_u8_pair_list *at;
    uint32_t count, room;
};

struct u8_u64_pair_slice_u32_x2_pair_map {
    struct u8_u64_pair_slice_u32_x2_pair_map_entry *at;
    uint32_t count, room;
};

struct u8_u64_pair {
    uint8_t first;
    uint64_t second;
};

struct slice_u32_x2_pair {
    struct slice first;
    struct u32_x2 second;
};

struct u32_u32_x2_pair {
    uint32_t first;
    struct u32_x2 second;
};

struct u32_u32_x2_pair_list {
    struct u32_u32_x2_pair *at;
    uint32_t count, room;
};

struct u32_u32_x2_pair_list_option {
    bool some;
    struct u32_u32_x2_pair_list value;
};

struct u64_option_x2 {
    struct u64_option at[2];
};

struct f32_x2_list_option {
    bool some;
    struct f32_x2_list value;
};

struct f32_i32_x2_pair {
    float first;
    struct i32_x2 second;
};

struct i32_i32_pair_option {
    bool some;
    struct i32_i32_pair value;
};

struct i8_size_pair {
    int8_t first;
    size_t second;
};

struct i8_size_pair_option {
    bool some;
    struct i8_size_pair value;
};

struct i32_mut_x2 {
    int32_t *at[2];
};

struct i32_x4_i32_option_x4_pair_option {
    bool some;
    struct i32_x4_i32_option_x4_pair value;
};

struct slice_option_x1 {
    struct slice_option at[1];
};

struct slice_u32_x2_pair_list {
    struct slice_u32_x2_pair *at;
    uint32_t count, room;
};

struct u32_x3_option {
    bool some;
    struct u32_x3 value;
};

struct u8_x27 {
    uint8_t at[27];
};

struct size_range_size_range_pair_list {
    struct size_range_size_range_pair *at;
    uint32_t count, room;
};

struct size_range_size_range_pair {
    struct size_range first;
    struct size_range second;
};

struct size_range_slice_pair_list {
    struct size_range_slice_pair *at;
    uint32_t count, room;
};

struct size_range_slice_pair {
    struct size_range first;
    struct slice second;
};

struct size_range_scalar_pair_list {
    struct size_range_scalar_pair *at;
    uint32_t count, room;
};

struct size_range_scalar_pair {
    struct size_range first;
    uint32_t second;
};

struct size_slice_pair_option {
    bool some;
    struct size_slice_pair value;
};

struct u8_size_pair {
    uint8_t first;
    size_t second;
};

struct u8_size_pair_option {
    bool some;
    struct u8_size_pair value;
};

struct size_range_bool_pair {
    struct size_range first;
    bool second;
};

struct size_range_bool_pair_option {
    bool some;
    struct size_range_bool_pair value;
};

struct u8_size_slice_triple {
    uint8_t first;
    size_t second;
    struct slice third;
};

struct u8_size_slice_triple_option {
    bool some;
    struct u8_size_slice_triple value;
};

struct size_range_list_bool_pair {
    struct size_range_list first;
    bool second;
};

struct size_range_u8_slice_triple_list {
    struct size_range_u8_slice_triple *at;
    uint32_t count, room;
};

struct size_range_u8_slice_triple {
    struct size_range first;
    uint8_t second;
    struct slice third;
};

struct slice_size_range_list_size_range_option_triple_list {
    struct slice_size_range_list_size_range_option_triple *at;
    uint32_t count, room;
};

struct slice_size_range_list_size_range_option_triple {
    struct slice first;
    struct size_range_list second;
    struct size_range_option third;
};

struct size_range_slice_pair_list_size_range_list_pair {
    struct size_range_slice_pair_list first;
    struct size_range_list second;
};

struct size_range_slice_pair_list_size_range_option_pair {
    struct size_range_slice_pair_list first;
    struct size_range_option second;
};

struct size_range_slice_pair_list_size_range_list_pair_option {
    bool some;
    struct size_range_slice_pair_list_size_range_list_pair value;
};

struct size_scalar_pair_list {
    struct size_scalar_pair *at;
    uint32_t count, room;
};

struct size_scalar_pair {
    size_t first;
    uint32_t second;
};

struct size_size_range_pair_list {
    struct size_size_range_pair *at;
    uint32_t count, room;
};

struct size_bool_pair_list {
    struct size_bool_pair *at;
    uint32_t count, room;
};

struct size_size_range_pair_option {
    bool some;
    struct size_size_range_pair value;
};

struct scalar_size_pair_option {
    bool some;
    struct scalar_size_pair value;
};

struct size_i8_size_triple_list {
    struct size_i8_size_triple *at;
    uint32_t count, room;
};

struct size_i8_size_triple {
    size_t first;
    int8_t second;
    size_t third;
};

struct slice_option_x4 {
    struct slice_option at[4];
};

struct slice_option_x8 {
    struct slice_option at[8];
};

struct f64_list_option {
    bool some;
    struct f64_list value;
};

struct bool_u8_pair {
    bool first;
    uint8_t second;
};

struct f64_f64_pair_f64_f64_pair_pair {
    struct f64_f64_pair first;
    struct f64_f64_pair second;
};

struct f64_f64_pair_f64_f64_pair_pair_option {
    bool some;
    struct f64_f64_pair_f64_f64_pair_pair value;
};

struct f32_x2_x5 {
    struct f32_x2 at[5];
};

struct u32_u32_pair_slice_result {
    bool ok;
    union {
        struct u32_u32_pair value;
        struct slice error;
    };
};

struct f64_list_list {
    struct f64_list *at;
    uint32_t count, room;
};

struct slice_u16_option_pair_option {
    bool some;
    struct slice_u16_option_pair value;
};

struct unit_u32_slice_pair_result {
    bool ok;
    union {
        struct u32_slice_pair error;
    };
};

struct unit_u32_slice_pair_result_option {
    bool some;
    struct unit_u32_slice_pair_result value;
};

struct slice_slice_pair_json_map {
    struct slice_slice_pair_json_map_entry *at;
    uint32_t count, room;
};

struct json_slice_result {
    bool ok;
    union {
        struct json value;
        struct slice error;
    };
};

struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple {
    struct slice first;
    struct slice second;
    struct slice_json_map third;
    struct slice_u8_list_pair_list fourth;
};

struct u8_x4_list {
    struct u8_x4 *at;
    uint32_t count, room;
};

struct i32_u64_pair {
    int32_t first;
    uint64_t second;
};

struct slice_u8_x32_pair {
    struct slice first;
    struct u8_x32 second;
};

struct size_size_slice_triple_option {
    bool some;
    struct size_size_slice_triple value;
};

struct size_size_slice_slice_tuple {
    size_t first;
    size_t second;
    struct slice third;
    struct slice fourth;
};

struct size_size_slice_slice_tuple_option {
    bool some;
    struct size_size_slice_slice_tuple value;
};

struct size_size_slice_triple_list_option {
    bool some;
    struct size_size_slice_triple_list value;
};

struct json_option_json_json_list_triple {
    struct json_option first;
    struct json second;
    struct json_list third;
};

struct slice_u32_slice_triple {
    struct slice first;
    uint32_t second;
    struct slice third;
};

struct slice_u32_slice_triple_option {
    bool some;
    struct slice_u32_slice_triple value;
};

struct order_option {
    bool some;
    int value;
};


struct regex_ref_list {
    const struct regex **at;
    uint32_t count, room;
};

struct slice_slice_json_triple {
    struct slice first;
    struct slice second;
    struct json third;
};

struct slice_slice_json_triple_option {
    bool some;
    struct slice_slice_json_triple value;
};

struct slice_slice_list_option_pair_list {
    struct slice_slice_list_option_pair *at;
    uint32_t count, room;
};

struct slice_slice_list_option_pair {
    struct slice first;
    struct slice_list_option second;
};

struct slice_slice_list_map_option {
    bool some;
    struct slice_slice_list_map value;
};

struct slice_slice_slice_pair_option_pair {
    struct slice first;
    struct slice_slice_pair_option second;
};

struct slice_slice_slice_pair_option_pair_option {
    bool some;
    struct slice_slice_slice_pair_option_pair value;
};

struct bool_bool_pair_slice_u32_u32_slice_tuple {
    struct bool_bool_pair first;
    struct slice second;
    uint32_t third;
    uint32_t fourth;
    struct slice fifth;
};

struct json_ref_list {
    const struct json **at;
    uint32_t count, room;
};

struct u32_size_list_map {
    struct u32_size_list_map_entry *at;
    uint32_t count, room;
};

struct slice_set_list_slice_set_list_pair {
    struct slice_set_list first;
    struct slice_set_list second;
};

struct slice_size_range_pair_list {
    struct slice_size_range_pair *at;
    uint32_t count, room;
};

struct slice_size_range_pair {
    struct slice first;
    struct size_range second;
};

struct size_size_pair_set_size_size_pair_set_pair {
    struct size_size_pair_set first;
    struct size_size_pair_set second;
};

struct u8_list_option_slice_result {
    bool ok;
    union {
        struct u8_list_option value;
        struct slice error;
    };
};

struct f64_f64_f64_option_triple {
    double first;
    double second;
    struct f64_option third;
};

struct slice_bool_bool_triple_option {
    bool some;
    struct slice_bool_bool_triple value;
};

struct u32_x2_option_list {
    struct u32_x2_option *at;
    uint32_t count, room;
};

struct f32_f32_slice_triple {
    float first;
    float second;
    struct slice third;
};

struct f32_f32_slice_triple_option {
    bool some;
    struct f32_f32_slice_triple value;
};

struct u32_slice_option_x2_ref_slice_list_triple_list {
    struct u32_slice_option_x2_ref_slice_list_triple *at;
    uint32_t count, room;
};

struct u32_slice_option_x2_ref_slice_list_triple {
    uint32_t first;
    const struct slice_option_x2 *second;
    struct slice_list third;
};

struct u32_option_slice_u32_option_map_map {
    struct u32_option_slice_u32_option_map_map_entry *at;
    uint32_t count, room;
};

struct slice_u32_option_map {
    struct slice_u32_option_map_entry *at;
    uint32_t count, room;
};

struct u32_x2_u32_pair {
    struct u32_x2 first;
    uint32_t second;
};

struct slice_slice_slice_bool_tuple {
    struct slice first;
    struct slice second;
    struct slice third;
    bool fourth;
};

struct u32_u32_bool_bool_tuple {
    uint32_t first;
    uint32_t second;
    bool third;
    bool fourth;
};

struct u8_u64_pair_slice_u32_x2_pair_pair {
    struct u8_u64_pair first;
    struct slice_u32_x2_pair second;
};

struct u8_u64_pair_slice_u32_x2_pair_pair_option {
    bool some;
    struct u8_u64_pair_slice_u32_x2_pair_pair value;
};

struct u32_u32_x3_pair {
    uint32_t first;
    struct u32_x3 second;
};

struct u32_u32_pair_u32_u32_pair_pair {
    struct u32_u32_pair first;
    struct u32_u32_pair second;
};

struct u32_u32_pair_u32_u32_pair_pair_option {
    bool some;
    struct u32_u32_pair_u32_u32_pair_pair value;
};

struct u32_u32_pair_u32_u32_pair_pair_option_option {
    bool some;
    struct u32_u32_pair_u32_u32_pair_pair_option value;
};

struct slice_option_bool_pair_option {
    bool some;
    struct slice_option_bool_pair value;
};

struct f64_x6_option {
    bool some;
    struct f64_x6 value;
};

struct i64_option_x3 {
    struct i64_option at[3];
};

struct u32_slice_u32_x2_option_bool_tuple {
    uint32_t first;
    struct slice second;
    struct u32_x2_option third;
    bool fourth;
};

struct u32_slice_u32_x2_option_bool_tuple_option {
    bool some;
    struct u32_slice_u32_x2_option_bool_tuple value;
};

struct slice_u8_list_pair_option {
    bool some;
    struct slice_u8_list_pair value;
};

struct u32_u32_slice_bool_triple_map {
    struct u32_u32_slice_bool_triple_map_entry *at;
    uint32_t count, room;
};

struct size_x5 {
    size_t at[5];
};

struct u8_list_option_u32_option_pair {
    struct u8_list_option first;
    struct u32_option second;
};

struct slice_slice_offset_triple {
    struct slice first;
    struct slice second;
    ptrdiff_t third;
};

struct u8_x128 {
    uint8_t at[128];
};

struct u64_list_option {
    bool some;
    struct u64_list value;
};

struct u16_slice_pair_option {
    bool some;
    struct u16_slice_pair value;
};

struct f64_x6_bool_pair {
    struct f64_x6 first;
    bool second;
};

struct u64_u64_slice_pair_map {
    struct u64_u64_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_u32_u32_pair_set_map {
    struct slice_u32_u32_pair_set_map_entry *at;
    uint32_t count, room;
};

struct size_u32_u32_triple_list {
    struct size_u32_u32_triple *at;
    uint32_t count, room;
};

struct size_u32_u32_triple {
    size_t first;
    uint32_t second;
    uint32_t third;
};

struct slice_slice_list_bool_triple_list {
    struct slice_slice_list_bool_triple *at;
    uint32_t count, room;
};

struct slice_slice_list_bool_triple {
    struct slice first;
    struct slice_list second;
    bool third;
};

struct offset_x3 {
    ptrdiff_t at[3];
};

struct slice_u32_pair_option {
    bool some;
    struct slice_u32_pair value;
};

struct u32_u32_bool_pair_option_pair_set {
    struct u32_u32_bool_pair_option_pair *at;
    uint32_t count, room;
};

struct u32_u32_bool_pair_option_pair {
    uint32_t first;
    struct u32_bool_pair_option second;
};

struct u32_u32_bool_pair_option_bool_triple_set {
    struct u32_u32_bool_pair_option_bool_triple *at;
    uint32_t count, room;
};

struct u32_u32_bool_pair_option_bool_triple {
    uint32_t first;
    struct u32_bool_pair_option second;
    bool third;
};

struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map {
    struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_entry *at;
    uint32_t count, room;
};

struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list {
    struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *at;
    uint32_t count, room;
};

struct u32_option_u32_option_u32_bool_pair_option_u32_tuple {
    struct u32_option first;
    struct u32_option second;
    struct u32_bool_pair_option third;
    uint32_t fourth;
};

struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list {
    struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *at;
    uint32_t count, room;
};

struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple {
    struct u32_option first;
    struct u32_option second;
    struct u32_bool_pair_option third;
    bool fourth;
    uint32_t fifth;
};

struct slice_slice_pair_list_slice_slice_option_triple_list {
    struct slice_slice_pair_list_slice_slice_option_triple *at;
    uint32_t count, room;
};

struct slice_slice_pair_list_slice_slice_option_triple {
    struct slice_slice_pair_list first;
    struct slice second;
    struct slice_option third;
};

struct slice_size_slice_triple_list {
    struct slice_size_slice_triple *at;
    uint32_t count, room;
};

struct slice_size_slice_triple {
    struct slice first;
    size_t second;
    struct slice third;
};

struct slice_slice_option_pair_slice_set_map {
    struct slice_slice_option_pair_slice_set_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_slice_slice_option_bool_pair_list_tuple_list {
    struct slice_slice_slice_slice_option_bool_pair_list_tuple *at;
    uint32_t count, room;
};

struct slice_slice_slice_slice_option_bool_pair_list_tuple {
    struct slice first;
    struct slice second;
    struct slice third;
    struct slice_option_bool_pair_list fourth;
};

struct slice_option_bool_pair_slice_pair_size_map {
    struct slice_option_bool_pair_slice_pair_size_map_entry *at;
    uint32_t count, room;
};

struct slice_option_bool_pair_slice_pair {
    struct slice_option_bool_pair first;
    struct slice second;
};

struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map {
    struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_option_size_pair {
    struct slice_slice_pair_option first;
    size_t second;
};

struct u32_x16 {
    uint32_t at[16];
};

struct u8_list_option_x16 {
    struct u8_list_option at[16];
};

struct size_u8_list_pair_option {
    bool some;
    struct size_u8_list_pair value;
};

struct slice_u8_x3_pair_list {
    struct slice_u8_x3_pair *at;
    uint32_t count, room;
};

struct slice_slice_size_triple_list {
    struct slice_slice_size_triple *at;
    uint32_t count, room;
};

struct slice_slice_u32_triple_list {
    struct slice_slice_u32_triple *at;
    uint32_t count, room;
};

struct u32_bool_map_entry {
    uint32_t key;
    bool value;
};

struct slice_size_map_entry {
    struct slice key;
    size_t value;
};

struct slice_u32_map_entry {
    struct slice key;
    uint32_t value;
};

struct u16_bool_u64_option_triple_u32_map_entry {
    struct u16_bool_u64_option_triple key;
    uint32_t value;
};

struct u16_bool_pair_slice_u32_map_map_entry {
    struct u16_bool_pair key;
    struct slice_u32_map value;
};

struct u16_bool_u32_u32_tuple_bool_option_map_entry {
    struct u16_bool_u32_u32_tuple key;
    struct bool_option value;
};

struct u32_u8_map_entry {
    uint32_t key;
    uint8_t value;
};

struct slice_slice_map_entry {
    struct slice key;
    struct slice value;
};

struct u64_u64_map_entry {
    uint64_t key;
    uint64_t value;
};

struct u64_u32_u32_pair_map_entry {
    uint64_t key;
    struct u32_u32_pair value;
};

struct u32_u32_pair_u32_map_entry {
    struct u32_u32_pair key;
    uint32_t value;
};

struct u64_u32_map_entry {
    uint64_t key;
    uint32_t value;
};

struct u32_size_pair_bool_map_entry {
    struct u32_size_pair key;
    bool value;
};

struct u32_i32_i32_pair_map_entry {
    uint32_t key;
    struct i32_i32_pair value;
};

struct slice_f64_x4_map_entry {
    struct slice key;
    struct f64_x4 value;
};

struct slice_f64_x6_map_entry {
    struct slice key;
    struct f64_x6 value;
};

struct slice_u32_x2_map_entry {
    struct slice key;
    struct u32_x2 value;
};

struct u32_u32_pair_bool_map_entry {
    struct u32_u32_pair key;
    bool value;
};

struct u32_bool_pair_bool_map_entry {
    struct u32_bool_pair key;
    bool value;
};

struct u32_size_map_entry {
    uint32_t key;
    size_t value;
};

struct size_size_map_entry {
    size_t key;
    size_t value;
};

struct u64_f64_f64_pair_map_entry {
    uint64_t key;
    struct f64_f64_pair value;
};

struct u64_bool_map_entry {
    uint64_t key;
    bool value;
};

struct u64_slice_map_entry {
    uint64_t key;
    struct slice value;
};

struct slice_f64_map_entry {
    struct slice key;
    double value;
};

struct slice_slice_pair_u32_map_entry {
    struct slice_slice_pair key;
    uint32_t value;
};

struct slice_slice_pair_slice_map_entry {
    struct slice_slice_pair key;
    struct slice value;
};

struct slice_slice_list_map_entry {
    struct slice key;
    struct slice_list value;
};

struct u32_slice_slice_pair_list_map_entry {
    uint32_t key;
    struct slice_slice_pair_list value;
};

struct slice_slice_slice_list_map_shared_map_entry {
    struct slice key;
    struct slice_slice_list_map *value;
};

struct u32_u32_map_entry {
    uint32_t key;
    uint32_t value;
};

struct u32_u32_set_map_entry {
    uint32_t key;
    struct u32_set value;
};

struct slice_bool_bool_pair_map_entry {
    struct slice key;
    struct bool_bool_pair value;
};

struct slice_size_set_map_entry {
    struct slice key;
    struct size_set value;
};

struct slice_slice_u8_map_map_entry {
    struct slice key;
    struct slice_u8_map value;
};

struct slice_u8_map_entry {
    struct slice key;
    uint8_t value;
};

struct slice_slice_pair_u8_map_entry {
    struct slice_slice_pair key;
    uint8_t value;
};

struct slice_size_slice_pair_list_map_entry {
    struct slice key;
    struct size_slice_pair_list value;
};

struct slice_size_size_pair_map_entry {
    struct slice key;
    struct size_size_pair value;
};

struct u32_u32_option_u32_option_pair_map_entry {
    uint32_t key;
    struct u32_option_u32_option_pair value;
};

struct slice_size_list_map_entry {
    struct slice key;
    struct size_list value;
};

struct slice_size_slice_size_map_shared_pair_map_entry {
    struct slice key;
    struct size_slice_size_map_shared_pair value;
};

struct slice_slice_slice_map_map_entry {
    struct slice key;
    struct slice_slice_map value;
};

struct slice_slice_option_list_map_entry {
    struct slice key;
    struct slice_option_list value;
};

struct size_u64_pair_u32_size_pair_map_entry {
    struct size_u64_pair key;
    struct u32_size_pair value;
};

struct slice_bool_pair_bool_map_entry {
    struct slice_bool_pair key;
    bool value;
};

struct slice_slice_set_map_entry {
    struct slice key;
    struct slice_set value;
};

struct slice_slice_slice_list_map_map_entry {
    struct slice key;
    struct slice_slice_list_map value;
};

struct u64_size_map_entry {
    uint64_t key;
    size_t value;
};

struct bool_slice_pair_list_u16_map_entry {
    struct bool_slice_pair_list key;
    uint16_t value;
};

struct u32_slice_map_entry {
    uint32_t key;
    struct slice value;
};

struct slice_slice_slice_pair_map_entry {
    struct slice key;
    struct slice_slice_pair value;
};

struct slice_size_slice_size_map_pair_map_entry {
    struct slice key;
    struct size_slice_size_map_pair value;
};

struct size_size_pair_u32_list_slice_list_pair_map_entry {
    struct size_size_pair key;
    struct u32_list_slice_list_pair value;
};

struct size_size_pair_size_option_x2_map_entry {
    struct size_size_pair key;
    struct size_option_x2 value;
};

struct slice_slice_option_map_entry {
    struct slice key;
    struct slice_option value;
};

struct slice_slice_json_map_map_entry {
    struct slice key;
    struct slice_json_map value;
};

struct slice_bool_map_entry {
    struct slice key;
    bool value;
};

struct u32_list_u32_map_entry {
    struct u32_list key;
    uint32_t value;
};

struct slice_size_size_result_map_entry {
    struct slice key;
    struct size_size_result value;
};

struct slice_u32_u32_pair_map_entry {
    struct slice key;
    struct u32_u32_pair value;
};

struct slice_u32_u32_pair_option_map_entry {
    struct slice key;
    struct u32_u32_pair_option value;
};

struct u32_u64_map_entry {
    uint32_t key;
    uint64_t value;
};

struct slice_f64_f64_pair_map_entry {
    struct slice key;
    struct f64_f64_pair value;
};

struct size_slice_bool_pair_map_entry {
    size_t key;
    struct slice_bool_pair value;
};

struct size_size_pair_size_list_map_entry {
    struct size_size_pair key;
    struct size_list value;
};

struct scalar_size_map_entry {
    uint32_t key;
    size_t value;
};

struct size_x2_u64_map_entry {
    struct size_x2 key;
    uint64_t value;
};

struct i64_i64_map_entry {
    int64_t key;
    int64_t value;
};

struct i64_option_i64_x2_pair_i64_x2_map_entry {
    struct i64_option_i64_x2_pair key;
    struct i64_x2 value;
};

struct size_i64_map_entry {
    size_t key;
    int64_t value;
};

struct u32_f64_x2_map_entry {
    uint32_t key;
    struct f64_x2 value;
};

struct u32_u32_option_map_entry {
    uint32_t key;
    struct u32_option value;
};

struct u32_u64_u32_pair_option_map_entry {
    uint32_t key;
    struct u64_u32_pair_option value;
};

struct size_size_size_pair_map_entry {
    size_t key;
    struct size_size_pair value;
};

struct size_size_set_map_entry {
    size_t key;
    struct size_set value;
};

struct size_slice_list_map_entry {
    size_t key;
    struct slice_list value;
};

struct u32_u32_list_size_list_pair_map_entry {
    uint32_t key;
    struct u32_list_size_list_pair value;
};

struct size_u32_list_map_entry {
    size_t key;
    struct u32_list value;
};

struct u32_u32_list_map_entry {
    uint32_t key;
    struct u32_list value;
};

struct size_slice_bool_pair_list_map_entry {
    size_t key;
    struct slice_bool_pair_list value;
};

struct u32_u64_u64_pair_map_entry {
    uint32_t key;
    struct u64_u64_pair value;
};

struct u32_u64_u32_f32_f32_pair_triple_map_entry {
    uint32_t key;
    struct u64_u32_f32_f32_pair_triple value;
};

struct u32_u32_u32_slice_option_triple_map_entry {
    uint32_t key;
    struct u32_u32_slice_option_triple value;
};

struct u32_u32_f32_f32_pair_pair_map_entry {
    uint32_t key;
    struct u32_f32_f32_pair_pair value;
};

struct slice_u64_set_map_entry {
    struct slice key;
    struct u64_set value;
};

struct u32_u64_u32_pair_map_entry {
    uint32_t key;
    struct u64_u32_pair value;
};

struct u64_u32_set_map_entry {
    uint64_t key;
    struct u32_set value;
};

struct slice_u32_set_map_entry {
    struct slice key;
    struct u32_set value;
};

struct u32_slice_option_x2_map_entry {
    uint32_t key;
    struct slice_option_x2 value;
};

struct u64_size_u8_x32_pair_map_entry {
    uint64_t key;
    struct size_u8_x32_pair value;
};

struct u32_u8_pair_size_map_entry {
    struct u32_u8_pair key;
    size_t value;
};

struct u8_u64_pair_slice_u32_x2_pair_map_entry {
    struct u8_u64_pair key;
    struct slice_u32_x2_pair value;
};

struct slice_slice_pair_json_map_entry {
    struct slice_slice_pair key;
    struct json value;
};

struct u32_size_list_map_entry {
    uint32_t key;
    struct size_list value;
};

struct u32_option_slice_u32_option_map_map_entry {
    struct u32_option key;
    struct slice_u32_option_map value;
};

struct slice_u32_option_map_entry {
    struct slice key;
    struct u32_option value;
};

struct u32_u32_slice_bool_triple_map_entry {
    uint32_t key;
    struct u32_slice_bool_triple value;
};

struct u64_u64_slice_pair_map_entry {
    uint64_t key;
    struct u64_slice_pair value;
};

struct slice_u32_u32_pair_set_map_entry {
    struct slice key;
    struct u32_u32_pair_set value;
};

struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_entry {
    struct u32_bool_pair key;
    struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list value;
};

struct slice_slice_option_pair_slice_set_map_entry {
    struct slice_slice_option_pair key;
    struct slice_set value;
};

struct slice_option_bool_pair_slice_pair_size_map_entry {
    struct slice_option_bool_pair_slice_pair key;
    size_t value;
};

struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_entry {
    struct slice_option_bool_pair_slice_pair key;
    struct slice_slice_pair_option_size_pair value;
};

struct u32_list u32_list_clone(struct u32_list x);
bool u32_list_equal(struct u32_list a, struct u32_list b);
int u32_list_compare(struct u32_list a, struct u32_list b);
struct u32_option u32_option_clone(struct u32_option x);
bool u32_option_equal(struct u32_option a, struct u32_option b);
int u32_option_compare(struct u32_option a, struct u32_option b);
struct slice_list slice_list_clone(struct slice_list x);
bool slice_list_equal(struct slice_list a, struct slice_list b);
int slice_list_compare(struct slice_list a, struct slice_list b);
struct u8_list u8_list_clone(struct u8_list x);
bool u8_list_equal(struct u8_list a, struct u8_list b);
int u8_list_compare(struct u8_list a, struct u8_list b);
struct u32_set u32_set_clone(struct u32_set x);
bool u32_set_equal(struct u32_set a, struct u32_set b);
int u32_set_compare(struct u32_set a, struct u32_set b);
struct slice_option slice_option_clone(struct slice_option x);
bool slice_option_equal(struct slice_option a, struct slice_option b);
int slice_option_compare(struct slice_option a, struct slice_option b);
struct slice_option_x5 slice_option_x5_clone(const struct slice_option_x5 *x);
bool slice_option_x5_equal(const struct slice_option_x5 *a, const struct slice_option_x5 *b);
int slice_option_x5_compare(const struct slice_option_x5 *a, const struct slice_option_x5 *b);
struct size_set size_set_clone(struct size_set x);
bool size_set_equal(struct size_set a, struct size_set b);
int size_set_compare(struct size_set a, struct size_set b);
struct size_option size_option_clone(struct size_option x);
bool size_option_equal(struct size_option a, struct size_option b);
int size_option_compare(struct size_option a, struct size_option b);
struct slice_list_option slice_list_option_clone(struct slice_list_option x);
bool slice_list_option_equal(struct slice_list_option a, struct slice_list_option b);
int slice_list_option_compare(struct slice_list_option a, struct slice_list_option b);
struct slice_u32_pair_list slice_u32_pair_list_clone(struct slice_u32_pair_list x);
bool slice_u32_pair_list_equal(struct slice_u32_pair_list a, struct slice_u32_pair_list b);
int slice_u32_pair_list_compare(struct slice_u32_pair_list a, struct slice_u32_pair_list b);
struct slice_u32_pair slice_u32_pair_clone(struct slice_u32_pair x);
bool slice_u32_pair_equal(struct slice_u32_pair a, struct slice_u32_pair b);
int slice_u32_pair_compare(struct slice_u32_pair a, struct slice_u32_pair b);
struct u32_slice_list_pair_list u32_slice_list_pair_list_clone(struct u32_slice_list_pair_list x);
bool u32_slice_list_pair_list_equal(struct u32_slice_list_pair_list a, struct u32_slice_list_pair_list b);
int u32_slice_list_pair_list_compare(struct u32_slice_list_pair_list a, struct u32_slice_list_pair_list b);
struct u32_slice_list_pair u32_slice_list_pair_clone(const struct u32_slice_list_pair *x);
bool u32_slice_list_pair_equal(const struct u32_slice_list_pair *a, const struct u32_slice_list_pair *b);
int u32_slice_list_pair_compare(const struct u32_slice_list_pair *a, const struct u32_slice_list_pair *b);
struct size_list size_list_clone(struct size_list x);
bool size_list_equal(struct size_list a, struct size_list b);
int size_list_compare(struct size_list a, struct size_list b);
struct slice_slice_pair_list slice_slice_pair_list_clone(struct slice_slice_pair_list x);
bool slice_slice_pair_list_equal(struct slice_slice_pair_list a, struct slice_slice_pair_list b);
int slice_slice_pair_list_compare(struct slice_slice_pair_list a, struct slice_slice_pair_list b);
struct slice_slice_pair slice_slice_pair_clone(struct slice_slice_pair x);
bool slice_slice_pair_equal(struct slice_slice_pair a, struct slice_slice_pair b);
int slice_slice_pair_compare(struct slice_slice_pair a, struct slice_slice_pair b);
struct u32_u32_pair_list u32_u32_pair_list_clone(struct u32_u32_pair_list x);
bool u32_u32_pair_list_equal(struct u32_u32_pair_list a, struct u32_u32_pair_list b);
int u32_u32_pair_list_compare(struct u32_u32_pair_list a, struct u32_u32_pair_list b);
struct u32_u32_pair u32_u32_pair_clone(struct u32_u32_pair x);
bool u32_u32_pair_equal(struct u32_u32_pair a, struct u32_u32_pair b);
int u32_u32_pair_compare(struct u32_u32_pair a, struct u32_u32_pair b);
struct bool_list bool_list_clone(struct bool_list x);
bool bool_list_equal(struct bool_list a, struct bool_list b);
int bool_list_compare(struct bool_list a, struct bool_list b);
struct slice_option_option slice_option_option_clone(struct slice_option_option x);
bool slice_option_option_equal(struct slice_option_option a, struct slice_option_option b);
int slice_option_option_compare(struct slice_option_option a, struct slice_option_option b);
struct f64_option f64_option_clone(struct f64_option x);
bool f64_option_equal(struct f64_option a, struct f64_option b);
int f64_option_compare(struct f64_option a, struct f64_option b);
struct bool_option_list bool_option_list_clone(struct bool_option_list x);
bool bool_option_list_equal(struct bool_option_list a, struct bool_option_list b);
int bool_option_list_compare(struct bool_option_list a, struct bool_option_list b);
struct bool_option bool_option_clone(struct bool_option x);
bool bool_option_equal(struct bool_option a, struct bool_option b);
int bool_option_compare(struct bool_option a, struct bool_option b);
struct u16_option u16_option_clone(struct u16_option x);
bool u16_option_equal(struct u16_option a, struct u16_option b);
int u16_option_compare(struct u16_option a, struct u16_option b);
struct size_size_size_triple size_size_size_triple_clone(struct size_size_size_triple x);
bool size_size_size_triple_equal(struct size_size_size_triple a, struct size_size_size_triple b);
int size_size_size_triple_compare(struct size_size_size_triple a, struct size_size_size_triple b);
struct slice_list_size_set_pair slice_list_size_set_pair_clone(const struct slice_list_size_set_pair *x);
bool slice_list_size_set_pair_equal(const struct slice_list_size_set_pair *a, const struct slice_list_size_set_pair *b);
int slice_list_size_set_pair_compare(const struct slice_list_size_set_pair *a, const struct slice_list_size_set_pair *b);
struct size_set_option size_set_option_clone(struct size_set_option x);
bool size_set_option_equal(struct size_set_option a, struct size_set_option b);
int size_set_option_compare(struct size_set_option a, struct size_set_option b);
struct u32_x2 u32_x2_clone(const struct u32_x2 *x);
bool u32_x2_equal(const struct u32_x2 *a, const struct u32_x2 *b);
int u32_x2_compare(const struct u32_x2 *a, const struct u32_x2 *b);
struct u16_x4 u16_x4_clone(const struct u16_x4 *x);
bool u16_x4_equal(const struct u16_x4 *a, const struct u16_x4 *b);
int u16_x4_compare(const struct u16_x4 *a, const struct u16_x4 *b);
struct i16_x4 i16_x4_clone(const struct i16_x4 *x);
bool i16_x4_equal(const struct i16_x4 *a, const struct i16_x4 *b);
int i16_x4_compare(const struct i16_x4 *a, const struct i16_x4 *b);
struct u8_x8 u8_x8_clone(const struct u8_x8 *x);
bool u8_x8_equal(const struct u8_x8 *a, const struct u8_x8 *b);
int u8_x8_compare(const struct u8_x8 *a, const struct u8_x8 *b);
struct u8_x11 u8_x11_clone(const struct u8_x11 *x);
bool u8_x11_equal(const struct u8_x11 *a, const struct u8_x11 *b);
int u8_x11_compare(const struct u8_x11 *a, const struct u8_x11 *b);
struct u16_x2 u16_x2_clone(const struct u16_x2 *x);
bool u16_x2_equal(const struct u16_x2 *a, const struct u16_x2 *b);
int u16_x2_compare(const struct u16_x2 *a, const struct u16_x2 *b);
struct u8_x4 u8_x4_clone(const struct u8_x4 *x);
bool u8_x4_equal(const struct u8_x4 *a, const struct u8_x4 *b);
int u8_x4_compare(const struct u8_x4 *a, const struct u8_x4 *b);
struct u32_x4 u32_x4_clone(const struct u32_x4 *x);
bool u32_x4_equal(const struct u32_x4 *a, const struct u32_x4 *b);
int u32_x4_compare(const struct u32_x4 *a, const struct u32_x4 *b);
struct u32_u32_pair_x4 u32_u32_pair_x4_clone(const struct u32_u32_pair_x4 *x);
bool u32_u32_pair_x4_equal(const struct u32_u32_pair_x4 *a, const struct u32_u32_pair_x4 *b);
int u32_u32_pair_x4_compare(const struct u32_u32_pair_x4 *a, const struct u32_u32_pair_x4 *b);
struct u8_list_option u8_list_option_clone(struct u8_list_option x);
bool u8_list_option_equal(struct u8_list_option a, struct u8_list_option b);
int u8_list_option_compare(struct u8_list_option a, struct u8_list_option b);
struct u128_list u128_list_clone(struct u128_list x);
bool u128_list_equal(struct u128_list a, struct u128_list b);
int u128_list_compare(struct u128_list a, struct u128_list b);
struct u32_option_list_list u32_option_list_list_clone(struct u32_option_list_list x);
bool u32_option_list_list_equal(struct u32_option_list_list a, struct u32_option_list_list b);
int u32_option_list_list_compare(struct u32_option_list_list a, struct u32_option_list_list b);
struct u32_option_list u32_option_list_clone(struct u32_option_list x);
bool u32_option_list_equal(struct u32_option_list a, struct u32_option_list b);
int u32_option_list_compare(struct u32_option_list a, struct u32_option_list b);
struct pending_step pending_step_clone(struct pending_step x);
bool pending_step_equal(struct pending_step a, struct pending_step b);
int pending_step_compare(struct pending_step a, struct pending_step b);
struct f32_option f32_option_clone(struct f32_option x);
bool f32_option_equal(struct f32_option a, struct f32_option b);
int f32_option_compare(struct f32_option a, struct f32_option b);
struct f32_x3 f32_x3_clone(const struct f32_x3 *x);
bool f32_x3_equal(const struct f32_x3 *a, const struct f32_x3 *b);
int f32_x3_compare(const struct f32_x3 *a, const struct f32_x3 *b);
struct f32_x2 f32_x2_clone(const struct f32_x2 *x);
bool f32_x2_equal(const struct f32_x2 *a, const struct f32_x2 *b);
int f32_x2_compare(const struct f32_x2 *a, const struct f32_x2 *b);
struct f32_x3_option f32_x3_option_clone(struct f32_x3_option x);
bool f32_x3_option_equal(struct f32_x3_option a, struct f32_x3_option b);
int f32_x3_option_compare(struct f32_x3_option a, struct f32_x3_option b);
struct f32_f32_pair f32_f32_pair_clone(struct f32_f32_pair x);
bool f32_f32_pair_equal(struct f32_f32_pair a, struct f32_f32_pair b);
int f32_f32_pair_compare(struct f32_f32_pair a, struct f32_f32_pair b);
struct f32_f32_pair_option f32_f32_pair_option_clone(struct f32_f32_pair_option x);
bool f32_f32_pair_option_equal(struct f32_f32_pair_option a, struct f32_f32_pair_option b);
int f32_f32_pair_option_compare(struct f32_f32_pair_option a, struct f32_f32_pair_option b);
struct i32_x2 i32_x2_clone(const struct i32_x2 *x);
bool i32_x2_equal(const struct i32_x2 *a, const struct i32_x2 *b);
int i32_x2_compare(const struct i32_x2 *a, const struct i32_x2 *b);
struct i32_option i32_option_clone(struct i32_option x);
bool i32_option_equal(struct i32_option a, struct i32_option b);
int i32_option_compare(struct i32_option a, struct i32_option b);
struct u32_x11 u32_x11_clone(const struct u32_x11 *x);
bool u32_x11_equal(const struct u32_x11 *a, const struct u32_x11 *b);
int u32_x11_compare(const struct u32_x11 *a, const struct u32_x11 *b);
struct u32_x11_option u32_x11_option_clone(struct u32_x11_option x);
bool u32_x11_option_equal(struct u32_x11_option a, struct u32_x11_option b);
int u32_x11_option_compare(struct u32_x11_option a, struct u32_x11_option b);
struct u64_option u64_option_clone(struct u64_option x);
bool u64_option_equal(struct u64_option a, struct u64_option b);
int u64_option_compare(struct u64_option a, struct u64_option b);
struct i32_x4 i32_x4_clone(const struct i32_x4 *x);
bool i32_x4_equal(const struct i32_x4 *a, const struct i32_x4 *b);
int i32_x4_compare(const struct i32_x4 *a, const struct i32_x4 *b);
struct i32_x4_x4 i32_x4_x4_clone(const struct i32_x4_x4 *x);
bool i32_x4_x4_equal(const struct i32_x4_x4 *a, const struct i32_x4_x4 *b);
int i32_x4_x4_compare(const struct i32_x4_x4 *a, const struct i32_x4_x4 *b);
struct i32_x4_option i32_x4_option_clone(struct i32_x4_option x);
bool i32_x4_option_equal(struct i32_x4_option a, struct i32_x4_option b);
int i32_x4_option_compare(struct i32_x4_option a, struct i32_x4_option b);
struct i32_x4_x4_option i32_x4_x4_option_clone(struct i32_x4_x4_option x);
bool i32_x4_x4_option_equal(struct i32_x4_x4_option a, struct i32_x4_x4_option b);
int i32_x4_x4_option_compare(struct i32_x4_x4_option a, struct i32_x4_x4_option b);
struct i32_option_x4 i32_option_x4_clone(const struct i32_option_x4 *x);
bool i32_option_x4_equal(const struct i32_option_x4 *a, const struct i32_option_x4 *b);
int i32_option_x4_compare(const struct i32_option_x4 *a, const struct i32_option_x4 *b);
struct i32_x4_i32_option_x4_pair i32_x4_i32_option_x4_pair_clone(const struct i32_x4_i32_option_x4_pair *x);
bool i32_x4_i32_option_x4_pair_equal(const struct i32_x4_i32_option_x4_pair *a, const struct i32_x4_i32_option_x4_pair *b);
int i32_x4_i32_option_x4_pair_compare(const struct i32_x4_i32_option_x4_pair *a, const struct i32_x4_i32_option_x4_pair *b);
struct f32_x4 f32_x4_clone(const struct f32_x4 *x);
bool f32_x4_equal(const struct f32_x4 *a, const struct f32_x4 *b);
int f32_x4_compare(const struct f32_x4 *a, const struct f32_x4 *b);
struct f32_x4_x5 f32_x4_x5_clone(const struct f32_x4_x5 *x);
bool f32_x4_x5_equal(const struct f32_x4_x5 *a, const struct f32_x4_x5 *b);
int f32_x4_x5_compare(const struct f32_x4_x5 *a, const struct f32_x4_x5 *b);
struct f32_x4_option f32_x4_option_clone(struct f32_x4_option x);
bool f32_x4_option_equal(struct f32_x4_option a, struct f32_x4_option b);
int f32_x4_option_compare(struct f32_x4_option a, struct f32_x4_option b);
struct i32_x2_option i32_x2_option_clone(struct i32_x2_option x);
bool i32_x2_option_equal(struct i32_x2_option a, struct i32_x2_option b);
int i32_x2_option_compare(struct i32_x2_option a, struct i32_x2_option b);
struct i32_x4_x5 i32_x4_x5_clone(const struct i32_x4_x5 *x);
bool i32_x4_x5_equal(const struct i32_x4_x5 *a, const struct i32_x4_x5 *b);
int i32_x4_x5_compare(const struct i32_x4_x5 *a, const struct i32_x4_x5 *b);
struct i32_x4_x5_option i32_x4_x5_option_clone(struct i32_x4_x5_option x);
bool i32_x4_x5_option_equal(struct i32_x4_x5_option a, struct i32_x4_x5_option b);
int i32_x4_x5_option_compare(struct i32_x4_x5_option a, struct i32_x4_x5_option b);
struct i32_i32_option_pair i32_i32_option_pair_clone(struct i32_i32_option_pair x);
bool i32_i32_option_pair_equal(struct i32_i32_option_pair a, struct i32_i32_option_pair b);
int i32_i32_option_pair_compare(struct i32_i32_option_pair a, struct i32_i32_option_pair b);
struct i32_i32_option_pair_option i32_i32_option_pair_option_clone(struct i32_i32_option_pair_option x);
bool i32_i32_option_pair_option_equal(struct i32_i32_option_pair_option a, struct i32_i32_option_pair_option b);
int i32_i32_option_pair_option_compare(struct i32_i32_option_pair_option a, struct i32_i32_option_pair_option b);
struct u32_bool_map u32_bool_map_clone(struct u32_bool_map x);
bool u32_bool_map_equal(struct u32_bool_map a, struct u32_bool_map b);
int u32_bool_map_compare(struct u32_bool_map a, struct u32_bool_map b);
struct u32_x3_list u32_x3_list_clone(struct u32_x3_list x);
bool u32_x3_list_equal(struct u32_x3_list a, struct u32_x3_list b);
int u32_x3_list_compare(struct u32_x3_list a, struct u32_x3_list b);
struct u32_x3 u32_x3_clone(const struct u32_x3 *x);
bool u32_x3_equal(const struct u32_x3 *a, const struct u32_x3 *b);
int u32_x3_compare(const struct u32_x3 *a, const struct u32_x3 *b);
struct u32_x2_list u32_x2_list_clone(struct u32_x2_list x);
bool u32_x2_list_equal(struct u32_x2_list a, struct u32_x2_list b);
int u32_x2_list_compare(struct u32_x2_list a, struct u32_x2_list b);
struct u32_x2_list_x2 u32_x2_list_x2_clone(const struct u32_x2_list_x2 *x);
bool u32_x2_list_x2_equal(const struct u32_x2_list_x2 *a, const struct u32_x2_list_x2 *b);
int u32_x2_list_x2_compare(const struct u32_x2_list_x2 *a, const struct u32_x2_list_x2 *b);
struct u8_x5 u8_x5_clone(const struct u8_x5 *x);
bool u8_x5_equal(const struct u8_x5 *a, const struct u8_x5 *b);
int u8_x5_compare(const struct u8_x5 *a, const struct u8_x5 *b);
struct u32_x2_option u32_x2_option_clone(struct u32_x2_option x);
bool u32_x2_option_equal(struct u32_x2_option a, struct u32_x2_option b);
int u32_x2_option_compare(struct u32_x2_option a, struct u32_x2_option b);
struct u32_x2_option_x4 u32_x2_option_x4_clone(const struct u32_x2_option_x4 *x);
bool u32_x2_option_x4_equal(const struct u32_x2_option_x4 *a, const struct u32_x2_option_x4 *b);
int u32_x2_option_x4_compare(const struct u32_x2_option_x4 *a, const struct u32_x2_option_x4 *b);
struct u32_x3_list_option u32_x3_list_option_clone(struct u32_x3_list_option x);
bool u32_x3_list_option_equal(struct u32_x3_list_option a, struct u32_x3_list_option b);
int u32_x3_list_option_compare(struct u32_x3_list_option a, struct u32_x3_list_option b);
struct f32_x2_x4 f32_x2_x4_clone(const struct f32_x2_x4 *x);
bool f32_x2_x4_equal(const struct f32_x2_x4 *a, const struct f32_x2_x4 *b);
int f32_x2_x4_compare(const struct f32_x2_x4 *a, const struct f32_x2_x4 *b);
struct slice_size_map slice_size_map_clone(struct slice_size_map x);
bool slice_size_map_equal(struct slice_size_map a, struct slice_size_map b);
int slice_size_map_compare(struct slice_size_map a, struct slice_size_map b);
struct f64_list f64_list_clone(struct f64_list x);
bool f64_list_equal(struct f64_list a, struct f64_list b);
int f64_list_compare(struct f64_list a, struct f64_list b);
struct f64_x2 f64_x2_clone(const struct f64_x2 *x);
bool f64_x2_equal(const struct f64_x2 *a, const struct f64_x2 *b);
int f64_x2_compare(const struct f64_x2 *a, const struct f64_x2 *b);
struct u64_u64_f64_x2_triple u64_u64_f64_x2_triple_clone(const struct u64_u64_f64_x2_triple *x);
bool u64_u64_f64_x2_triple_equal(const struct u64_u64_f64_x2_triple *a, const struct u64_u64_f64_x2_triple *b);
int u64_u64_f64_x2_triple_compare(const struct u64_u64_f64_x2_triple *a, const struct u64_u64_f64_x2_triple *b);
struct u64_u64_f64_x2_triple_option u64_u64_f64_x2_triple_option_clone(struct u64_u64_f64_x2_triple_option x);
bool u64_u64_f64_x2_triple_option_equal(struct u64_u64_f64_x2_triple_option a, struct u64_u64_f64_x2_triple_option b);
int u64_u64_f64_x2_triple_option_compare(struct u64_u64_f64_x2_triple_option a, struct u64_u64_f64_x2_triple_option b);
struct size_range size_range_clone(struct size_range x);
bool size_range_equal(struct size_range a, struct size_range b);
int size_range_compare(struct size_range a, struct size_range b);
struct slice_set slice_set_clone(struct slice_set x);
bool slice_set_equal(struct slice_set a, struct slice_set b);
int slice_set_compare(struct slice_set a, struct slice_set b);
struct slice_bool_pair_list slice_bool_pair_list_clone(struct slice_bool_pair_list x);
bool slice_bool_pair_list_equal(struct slice_bool_pair_list a, struct slice_bool_pair_list b);
int slice_bool_pair_list_compare(struct slice_bool_pair_list a, struct slice_bool_pair_list b);
struct slice_bool_pair_list_option slice_bool_pair_list_option_clone(struct slice_bool_pair_list_option x);
bool slice_bool_pair_list_option_equal(struct slice_bool_pair_list_option a, struct slice_bool_pair_list_option b);
int slice_bool_pair_list_option_compare(struct slice_bool_pair_list_option a, struct slice_bool_pair_list_option b);
struct slice_bool_pair slice_bool_pair_clone(struct slice_bool_pair x);
bool slice_bool_pair_equal(struct slice_bool_pair a, struct slice_bool_pair b);
int slice_bool_pair_compare(struct slice_bool_pair a, struct slice_bool_pair b);
struct f64_x4 f64_x4_clone(const struct f64_x4 *x);
bool f64_x4_equal(const struct f64_x4 *a, const struct f64_x4 *b);
int f64_x4_compare(const struct f64_x4 *a, const struct f64_x4 *b);
struct u32_u32_u32_triple u32_u32_u32_triple_clone(struct u32_u32_u32_triple x);
bool u32_u32_u32_triple_equal(struct u32_u32_u32_triple a, struct u32_u32_u32_triple b);
int u32_u32_u32_triple_compare(struct u32_u32_u32_triple a, struct u32_u32_u32_triple b);
struct slice_f64_bool_triple_list slice_f64_bool_triple_list_clone(struct slice_f64_bool_triple_list x);
bool slice_f64_bool_triple_list_equal(struct slice_f64_bool_triple_list a, struct slice_f64_bool_triple_list b);
int slice_f64_bool_triple_list_compare(struct slice_f64_bool_triple_list a, struct slice_f64_bool_triple_list b);
struct slice_f64_bool_triple_list_option slice_f64_bool_triple_list_option_clone(struct slice_f64_bool_triple_list_option x);
bool slice_f64_bool_triple_list_option_equal(struct slice_f64_bool_triple_list_option a, struct slice_f64_bool_triple_list_option b);
int slice_f64_bool_triple_list_option_compare(struct slice_f64_bool_triple_list_option a, struct slice_f64_bool_triple_list_option b);
struct slice_f64_bool_triple slice_f64_bool_triple_clone(struct slice_f64_bool_triple x);
bool slice_f64_bool_triple_equal(struct slice_f64_bool_triple a, struct slice_f64_bool_triple b);
int slice_f64_bool_triple_compare(struct slice_f64_bool_triple a, struct slice_f64_bool_triple b);
struct u32_option_option u32_option_option_clone(struct u32_option_option x);
bool u32_option_option_equal(struct u32_option_option a, struct u32_option_option b);
int u32_option_option_compare(struct u32_option_option a, struct u32_option_option b);
struct slice_set_option slice_set_option_clone(struct slice_set_option x);
bool slice_set_option_equal(struct slice_set_option a, struct slice_set_option b);
int slice_set_option_compare(struct slice_set_option a, struct slice_set_option b);
struct u8_option u8_option_clone(struct u8_option x);
bool u8_option_equal(struct u8_option a, struct u8_option b);
int u8_option_compare(struct u8_option a, struct u8_option b);
struct u16_u16_pair u16_u16_pair_clone(struct u16_u16_pair x);
bool u16_u16_pair_equal(struct u16_u16_pair a, struct u16_u16_pair b);
int u16_u16_pair_compare(struct u16_u16_pair a, struct u16_u16_pair b);
struct u16_u16_pair_option u16_u16_pair_option_clone(struct u16_u16_pair_option x);
bool u16_u16_pair_option_equal(struct u16_u16_pair_option a, struct u16_u16_pair_option b);
int u16_u16_pair_option_compare(struct u16_u16_pair_option a, struct u16_u16_pair_option b);
struct u16_f32_pair u16_f32_pair_clone(struct u16_f32_pair x);
bool u16_f32_pair_equal(struct u16_f32_pair a, struct u16_f32_pair b);
int u16_f32_pair_compare(struct u16_f32_pair a, struct u16_f32_pair b);
struct u64_list u64_list_clone(struct u64_list x);
bool u64_list_equal(struct u64_list a, struct u64_list b);
int u64_list_compare(struct u64_list a, struct u64_list b);
struct u32_x5 u32_x5_clone(const struct u32_x5 *x);
bool u32_x5_equal(const struct u32_x5 *a, const struct u32_x5 *b);
int u32_x5_compare(const struct u32_x5 *a, const struct u32_x5 *b);
struct u16_u16_pair_list u16_u16_pair_list_clone(struct u16_u16_pair_list x);
bool u16_u16_pair_list_equal(struct u16_u16_pair_list a, struct u16_u16_pair_list b);
int u16_u16_pair_list_compare(struct u16_u16_pair_list a, struct u16_u16_pair_list b);
struct u16_u16_pair_list_x1 u16_u16_pair_list_x1_clone(const struct u16_u16_pair_list_x1 *x);
bool u16_u16_pair_list_x1_equal(const struct u16_u16_pair_list_x1 *a, const struct u16_u16_pair_list_x1 *b);
int u16_u16_pair_list_x1_compare(const struct u16_u16_pair_list_x1 *a, const struct u16_u16_pair_list_x1 *b);
struct u32_u8_pair u32_u8_pair_clone(struct u32_u8_pair x);
bool u32_u8_pair_equal(struct u32_u8_pair a, struct u32_u8_pair b);
int u32_u8_pair_compare(struct u32_u8_pair a, struct u32_u8_pair b);
struct u32_u8_pair_option u32_u8_pair_option_clone(struct u32_u8_pair_option x);
bool u32_u8_pair_option_equal(struct u32_u8_pair_option a, struct u32_u8_pair_option b);
int u32_u8_pair_option_compare(struct u32_u8_pair_option a, struct u32_u8_pair_option b);
struct u64_x8_list u64_x8_list_clone(struct u64_x8_list x);
bool u64_x8_list_equal(struct u64_x8_list a, struct u64_x8_list b);
int u64_x8_list_compare(struct u64_x8_list a, struct u64_x8_list b);
struct u64_x8 u64_x8_clone(const struct u64_x8 *x);
bool u64_x8_equal(const struct u64_x8 *a, const struct u64_x8 *b);
int u64_x8_compare(const struct u64_x8 *a, const struct u64_x8 *b);
struct pending_step_list pending_step_list_clone(struct pending_step_list x);
bool pending_step_list_equal(struct pending_step_list a, struct pending_step_list b);
int pending_step_list_compare(struct pending_step_list a, struct pending_step_list b);
struct u64_x16 u64_x16_clone(const struct u64_x16 *x);
bool u64_x16_equal(const struct u64_x16 *a, const struct u64_x16 *b);
int u64_x16_compare(const struct u64_x16 *a, const struct u64_x16 *b);
struct f32_x2_list f32_x2_list_clone(struct f32_x2_list x);
bool f32_x2_list_equal(struct f32_x2_list a, struct f32_x2_list b);
int f32_x2_list_compare(struct f32_x2_list a, struct f32_x2_list b);
struct u64_x64 u64_x64_clone(const struct u64_x64 *x);
bool u64_x64_equal(const struct u64_x64 *a, const struct u64_x64 *b);
int u64_x64_compare(const struct u64_x64 *a, const struct u64_x64 *b);
struct u32_size_pair_option_x64_box_list u32_size_pair_option_x64_box_list_clone(struct u32_size_pair_option_x64_box_list x);
bool u32_size_pair_option_x64_box_list_equal(struct u32_size_pair_option_x64_box_list a, struct u32_size_pair_option_x64_box_list b);
int u32_size_pair_option_x64_box_list_compare(struct u32_size_pair_option_x64_box_list a, struct u32_size_pair_option_x64_box_list b);
struct u32_size_pair u32_size_pair_clone(struct u32_size_pair x);
bool u32_size_pair_equal(struct u32_size_pair a, struct u32_size_pair b);
int u32_size_pair_compare(struct u32_size_pair a, struct u32_size_pair b);
struct u32_size_pair_option u32_size_pair_option_clone(struct u32_size_pair_option x);
bool u32_size_pair_option_equal(struct u32_size_pair_option a, struct u32_size_pair_option b);
int u32_size_pair_option_compare(struct u32_size_pair_option a, struct u32_size_pair_option b);
struct u32_size_pair_option_x64 u32_size_pair_option_x64_clone(const struct u32_size_pair_option_x64 *x);
bool u32_size_pair_option_x64_equal(const struct u32_size_pair_option_x64 *a, const struct u32_size_pair_option_x64 *b);
int u32_size_pair_option_x64_compare(const struct u32_size_pair_option_x64 *a, const struct u32_size_pair_option_x64 *b);
struct u32_x4_option u32_x4_option_clone(struct u32_x4_option x);
bool u32_x4_option_equal(struct u32_x4_option a, struct u32_x4_option b);
int u32_x4_option_compare(struct u32_x4_option a, struct u32_x4_option b);
struct f64_x3 f64_x3_clone(const struct f64_x3 *x);
bool f64_x3_equal(const struct f64_x3 *a, const struct f64_x3 *b);
int f64_x3_compare(const struct f64_x3 *a, const struct f64_x3 *b);
struct bool_x4 bool_x4_clone(const struct bool_x4 *x);
bool bool_x4_equal(const struct bool_x4 *a, const struct bool_x4 *b);
int bool_x4_compare(const struct bool_x4 *a, const struct bool_x4 *b);
struct slice_u32_map slice_u32_map_clone(struct slice_u32_map x);
bool slice_u32_map_equal(struct slice_u32_map a, struct slice_u32_map b);
int slice_u32_map_compare(struct slice_u32_map a, struct slice_u32_map b);
struct u64_x256_box_list u64_x256_box_list_clone(struct u64_x256_box_list x);
bool u64_x256_box_list_equal(struct u64_x256_box_list a, struct u64_x256_box_list b);
int u64_x256_box_list_compare(struct u64_x256_box_list a, struct u64_x256_box_list b);
struct u64_x256 u64_x256_clone(const struct u64_x256 *x);
bool u64_x256_equal(const struct u64_x256 *a, const struct u64_x256 *b);
int u64_x256_compare(const struct u64_x256 *a, const struct u64_x256 *b);
struct u16_bool_u32_u32_tuple u16_bool_u32_u32_tuple_clone(struct u16_bool_u32_u32_tuple x);
bool u16_bool_u32_u32_tuple_equal(struct u16_bool_u32_u32_tuple a, struct u16_bool_u32_u32_tuple b);
int u16_bool_u32_u32_tuple_compare(struct u16_bool_u32_u32_tuple a, struct u16_bool_u32_u32_tuple b);
struct u32_range u32_range_clone(struct u32_range x);
bool u32_range_equal(struct u32_range a, struct u32_range b);
int u32_range_compare(struct u32_range a, struct u32_range b);
struct u64_u32_pair_list u64_u32_pair_list_clone(struct u64_u32_pair_list x);
bool u64_u32_pair_list_equal(struct u64_u32_pair_list a, struct u64_u32_pair_list b);
int u64_u32_pair_list_compare(struct u64_u32_pair_list a, struct u64_u32_pair_list b);
struct u64_u32_pair u64_u32_pair_clone(struct u64_u32_pair x);
bool u64_u32_pair_equal(struct u64_u32_pair a, struct u64_u32_pair b);
int u64_u32_pair_compare(struct u64_u32_pair a, struct u64_u32_pair b);
struct u32_u16_pair u32_u16_pair_clone(struct u32_u16_pair x);
bool u32_u16_pair_equal(struct u32_u16_pair a, struct u32_u16_pair b);
int u32_u16_pair_compare(struct u32_u16_pair a, struct u32_u16_pair b);
struct u16_bool_u64_option_triple_u32_map u16_bool_u64_option_triple_u32_map_clone(struct u16_bool_u64_option_triple_u32_map x);
bool u16_bool_u64_option_triple_u32_map_equal(struct u16_bool_u64_option_triple_u32_map a, struct u16_bool_u64_option_triple_u32_map b);
int u16_bool_u64_option_triple_u32_map_compare(struct u16_bool_u64_option_triple_u32_map a, struct u16_bool_u64_option_triple_u32_map b);
struct u16_bool_u64_option_triple u16_bool_u64_option_triple_clone(struct u16_bool_u64_option_triple x);
bool u16_bool_u64_option_triple_equal(struct u16_bool_u64_option_triple a, struct u16_bool_u64_option_triple b);
int u16_bool_u64_option_triple_compare(struct u16_bool_u64_option_triple a, struct u16_bool_u64_option_triple b);
struct u16_bool_pair_slice_u32_map_map u16_bool_pair_slice_u32_map_map_clone(struct u16_bool_pair_slice_u32_map_map x);
bool u16_bool_pair_slice_u32_map_map_equal(struct u16_bool_pair_slice_u32_map_map a, struct u16_bool_pair_slice_u32_map_map b);
int u16_bool_pair_slice_u32_map_map_compare(struct u16_bool_pair_slice_u32_map_map a, struct u16_bool_pair_slice_u32_map_map b);
struct u16_bool_pair u16_bool_pair_clone(struct u16_bool_pair x);
bool u16_bool_pair_equal(struct u16_bool_pair a, struct u16_bool_pair b);
int u16_bool_pair_compare(struct u16_bool_pair a, struct u16_bool_pair b);
struct u16_bool_u32_u32_tuple_bool_option_map u16_bool_u32_u32_tuple_bool_option_map_clone(struct u16_bool_u32_u32_tuple_bool_option_map x);
bool u16_bool_u32_u32_tuple_bool_option_map_equal(struct u16_bool_u32_u32_tuple_bool_option_map a, struct u16_bool_u32_u32_tuple_bool_option_map b);
int u16_bool_u32_u32_tuple_bool_option_map_compare(struct u16_bool_u32_u32_tuple_bool_option_map a, struct u16_bool_u32_u32_tuple_bool_option_map b);
struct f32_x2_x4_option f32_x2_x4_option_clone(struct f32_x2_x4_option x);
bool f32_x2_x4_option_equal(struct f32_x2_x4_option a, struct f32_x2_x4_option b);
int f32_x2_x4_option_compare(struct f32_x2_x4_option a, struct f32_x2_x4_option b);
struct f32_x10 f32_x10_clone(const struct f32_x10 *x);
bool f32_x10_equal(const struct f32_x10 *a, const struct f32_x10 *b);
int f32_x10_compare(const struct f32_x10 *a, const struct f32_x10 *b);
struct f32_x2_option f32_x2_option_clone(struct f32_x2_option x);
bool f32_x2_option_equal(struct f32_x2_option a, struct f32_x2_option b);
int f32_x2_option_compare(struct f32_x2_option a, struct f32_x2_option b);
struct bool_x2 bool_x2_clone(const struct bool_x2 *x);
bool bool_x2_equal(const struct bool_x2 *a, const struct bool_x2 *b);
int bool_x2_compare(const struct bool_x2 *a, const struct bool_x2 *b);
struct f32_x2_u8_pair f32_x2_u8_pair_clone(const struct f32_x2_u8_pair *x);
bool f32_x2_u8_pair_equal(const struct f32_x2_u8_pair *a, const struct f32_x2_u8_pair *b);
int f32_x2_u8_pair_compare(const struct f32_x2_u8_pair *a, const struct f32_x2_u8_pair *b);
struct f32_x2_u8_pair_option f32_x2_u8_pair_option_clone(struct f32_x2_u8_pair_option x);
bool f32_x2_u8_pair_option_equal(struct f32_x2_u8_pair_option a, struct f32_x2_u8_pair_option b);
int f32_x2_u8_pair_option_compare(struct f32_x2_u8_pair_option a, struct f32_x2_u8_pair_option b);
struct u16_list u16_list_clone(struct u16_list x);
bool u16_list_equal(struct u16_list a, struct u16_list b);
int u16_list_compare(struct u16_list a, struct u16_list b);
struct u32_u8_map u32_u8_map_clone(struct u32_u8_map x);
bool u32_u8_map_equal(struct u32_u8_map a, struct u32_u8_map b);
int u32_u8_map_compare(struct u32_u8_map a, struct u32_u8_map b);
struct f32_x4_x2 f32_x4_x2_clone(const struct f32_x4_x2 *x);
bool f32_x4_x2_equal(const struct f32_x4_x2 *a, const struct f32_x4_x2 *b);
int f32_x4_x2_compare(const struct f32_x4_x2 *a, const struct f32_x4_x2 *b);
struct f64_x4_option f64_x4_option_clone(struct f64_x4_option x);
bool f64_x4_option_equal(struct f64_x4_option a, struct f64_x4_option b);
int f64_x4_option_compare(struct f64_x4_option a, struct f64_x4_option b);
struct u8_x2 u8_x2_clone(const struct u8_x2 *x);
bool u8_x2_equal(const struct u8_x2 *a, const struct u8_x2 *b);
int u8_x2_compare(const struct u8_x2 *a, const struct u8_x2 *b);
struct u8_x2_option u8_x2_option_clone(struct u8_x2_option x);
bool u8_x2_option_equal(struct u8_x2_option a, struct u8_x2_option b);
int u8_x2_option_compare(struct u8_x2_option a, struct u8_x2_option b);
struct f32_x4_x3 f32_x4_x3_clone(const struct f32_x4_x3 *x);
bool f32_x4_x3_equal(const struct f32_x4_x3 *a, const struct f32_x4_x3 *b);
int f32_x4_x3_compare(const struct f32_x4_x3 *a, const struct f32_x4_x3 *b);
struct f32_x4_x3_option f32_x4_x3_option_clone(struct f32_x4_x3_option x);
bool f32_x4_x3_option_equal(struct f32_x4_x3_option a, struct f32_x4_x3_option b);
int f32_x4_x3_option_compare(struct f32_x4_x3_option a, struct f32_x4_x3_option b);
struct f64_f64_pair f64_f64_pair_clone(struct f64_f64_pair x);
bool f64_f64_pair_equal(struct f64_f64_pair a, struct f64_f64_pair b);
int f64_f64_pair_compare(struct f64_f64_pair a, struct f64_f64_pair b);
struct f64_f64_pair_option f64_f64_pair_option_clone(struct f64_f64_pair_option x);
bool f64_f64_pair_option_equal(struct f64_f64_pair_option a, struct f64_f64_pair_option b);
int f64_f64_pair_option_compare(struct f64_f64_pair_option a, struct f64_f64_pair_option b);
struct u64_size_pair u64_size_pair_clone(struct u64_size_pair x);
bool u64_size_pair_equal(struct u64_size_pair a, struct u64_size_pair b);
int u64_size_pair_compare(struct u64_size_pair a, struct u64_size_pair b);
struct size_slice_pair_list size_slice_pair_list_clone(struct size_slice_pair_list x);
bool size_slice_pair_list_equal(struct size_slice_pair_list a, struct size_slice_pair_list b);
int size_slice_pair_list_compare(struct size_slice_pair_list a, struct size_slice_pair_list b);
struct size_slice_pair size_slice_pair_clone(struct size_slice_pair x);
bool size_slice_pair_equal(struct size_slice_pair a, struct size_slice_pair b);
int size_slice_pair_compare(struct size_slice_pair a, struct size_slice_pair b);
struct slice_slice_map slice_slice_map_clone(struct slice_slice_map x);
bool slice_slice_map_equal(struct slice_slice_map a, struct slice_slice_map b);
int slice_slice_map_compare(struct slice_slice_map a, struct slice_slice_map b);
struct u8_list_slice_option_pair u8_list_slice_option_pair_clone(const struct u8_list_slice_option_pair *x);
bool u8_list_slice_option_pair_equal(const struct u8_list_slice_option_pair *a, const struct u8_list_slice_option_pair *b);
int u8_list_slice_option_pair_compare(const struct u8_list_slice_option_pair *a, const struct u8_list_slice_option_pair *b);
struct u8_list_slice_option_pair_option u8_list_slice_option_pair_option_clone(struct u8_list_slice_option_pair_option x);
bool u8_list_slice_option_pair_option_equal(struct u8_list_slice_option_pair_option a, struct u8_list_slice_option_pair_option b);
int u8_list_slice_option_pair_option_compare(struct u8_list_slice_option_pair_option a, struct u8_list_slice_option_pair_option b);
struct unit_slice_option_result unit_slice_option_result_clone(const struct unit_slice_option_result *x);
bool unit_slice_option_result_equal(const struct unit_slice_option_result *a, const struct unit_slice_option_result *b);
int unit_slice_option_result_compare(const struct unit_slice_option_result *a, const struct unit_slice_option_result *b);
struct size_size_pair size_size_pair_clone(struct size_size_pair x);
bool size_size_pair_equal(struct size_size_pair a, struct size_size_pair b);
int size_size_pair_compare(struct size_size_pair a, struct size_size_pair b);
struct size_size_pair_option size_size_pair_option_clone(struct size_size_pair_option x);
bool size_size_pair_option_equal(struct size_size_pair_option a, struct size_size_pair_option b);
int size_size_pair_option_compare(struct size_size_pair_option a, struct size_size_pair_option b);
struct u64_u64_map u64_u64_map_clone(struct u64_u64_map x);
bool u64_u64_map_equal(struct u64_u64_map a, struct u64_u64_map b);
int u64_u64_map_compare(struct u64_u64_map a, struct u64_u64_map b);
struct u64_u32_u32_pair_map u64_u32_u32_pair_map_clone(struct u64_u32_u32_pair_map x);
bool u64_u32_u32_pair_map_equal(struct u64_u32_u32_pair_map a, struct u64_u32_u32_pair_map b);
int u64_u32_u32_pair_map_compare(struct u64_u32_u32_pair_map a, struct u64_u32_u32_pair_map b);
struct u32_u32_pair_u64_pair_list u32_u32_pair_u64_pair_list_clone(struct u32_u32_pair_u64_pair_list x);
bool u32_u32_pair_u64_pair_list_equal(struct u32_u32_pair_u64_pair_list a, struct u32_u32_pair_u64_pair_list b);
int u32_u32_pair_u64_pair_list_compare(struct u32_u32_pair_u64_pair_list a, struct u32_u32_pair_u64_pair_list b);
struct u32_u32_pair_u64_pair u32_u32_pair_u64_pair_clone(struct u32_u32_pair_u64_pair x);
bool u32_u32_pair_u64_pair_equal(struct u32_u32_pair_u64_pair a, struct u32_u32_pair_u64_pair b);
int u32_u32_pair_u64_pair_compare(struct u32_u32_pair_u64_pair a, struct u32_u32_pair_u64_pair b);
struct any_list any_list_clone(struct any_list x);
bool any_list_equal(struct any_list a, struct any_list b);
int any_list_compare(struct any_list a, struct any_list b);
struct any_list_option any_list_option_clone(struct any_list_option x);
bool any_list_option_equal(struct any_list_option a, struct any_list_option b);
int any_list_option_compare(struct any_list_option a, struct any_list_option b);
struct u32_u32_pair_u32_map u32_u32_pair_u32_map_clone(struct u32_u32_pair_u32_map x);
bool u32_u32_pair_u32_map_equal(struct u32_u32_pair_u32_map a, struct u32_u32_pair_u32_map b);
int u32_u32_pair_u32_map_compare(struct u32_u32_pair_u32_map a, struct u32_u32_pair_u32_map b);
struct u64_u32_map u64_u32_map_clone(struct u64_u32_map x);
bool u64_u32_map_equal(struct u64_u32_map a, struct u64_u32_map b);
int u64_u32_map_compare(struct u64_u32_map a, struct u64_u32_map b);
struct u32_x256_box_list u32_x256_box_list_clone(struct u32_x256_box_list x);
bool u32_x256_box_list_equal(struct u32_x256_box_list a, struct u32_x256_box_list b);
int u32_x256_box_list_compare(struct u32_x256_box_list a, struct u32_x256_box_list b);
struct u32_x256 u32_x256_clone(const struct u32_x256 *x);
bool u32_x256_equal(const struct u32_x256 *a, const struct u32_x256 *b);
int u32_x256_compare(const struct u32_x256 *a, const struct u32_x256 *b);
struct u32_size_pair_bool_map_box_option u32_size_pair_bool_map_box_option_clone(struct u32_size_pair_bool_map_box_option x);
bool u32_size_pair_bool_map_box_option_equal(struct u32_size_pair_bool_map_box_option a, struct u32_size_pair_bool_map_box_option b);
int u32_size_pair_bool_map_box_option_compare(struct u32_size_pair_bool_map_box_option a, struct u32_size_pair_bool_map_box_option b);
struct u32_size_pair_bool_map u32_size_pair_bool_map_clone(struct u32_size_pair_bool_map x);
bool u32_size_pair_bool_map_equal(struct u32_size_pair_bool_map a, struct u32_size_pair_bool_map b);
int u32_size_pair_bool_map_compare(struct u32_size_pair_bool_map a, struct u32_size_pair_bool_map b);
struct size_size_size_triple_list size_size_size_triple_list_clone(struct size_size_size_triple_list x);
bool size_size_size_triple_list_equal(struct size_size_size_triple_list a, struct size_size_size_triple_list b);
int size_size_size_triple_list_compare(struct size_size_size_triple_list a, struct size_size_size_triple_list b);
struct size_size_size_triple_list_option size_size_size_triple_list_option_clone(struct size_size_size_triple_list_option x);
bool size_size_size_triple_list_option_equal(struct size_size_size_triple_list_option a, struct size_size_size_triple_list_option b);
int size_size_size_triple_list_option_compare(struct size_size_size_triple_list_option a, struct size_size_size_triple_list_option b);
struct u64_u64_pair u64_u64_pair_clone(struct u64_u64_pair x);
bool u64_u64_pair_equal(struct u64_u64_pair a, struct u64_u64_pair b);
int u64_u64_pair_compare(struct u64_u64_pair a, struct u64_u64_pair b);
struct u32_x5_option u32_x5_option_clone(struct u32_x5_option x);
bool u32_x5_option_equal(struct u32_x5_option a, struct u32_x5_option b);
int u32_x5_option_compare(struct u32_x5_option a, struct u32_x5_option b);
struct u32_i32_i32_pair_map u32_i32_i32_pair_map_clone(struct u32_i32_i32_pair_map x);
bool u32_i32_i32_pair_map_equal(struct u32_i32_i32_pair_map a, struct u32_i32_i32_pair_map b);
int u32_i32_i32_pair_map_compare(struct u32_i32_i32_pair_map a, struct u32_i32_i32_pair_map b);
struct i32_i32_pair i32_i32_pair_clone(struct i32_i32_pair x);
bool i32_i32_pair_equal(struct i32_i32_pair a, struct i32_i32_pair b);
int i32_i32_pair_compare(struct i32_i32_pair a, struct i32_i32_pair b);
struct u8_x32 u8_x32_clone(const struct u8_x32 *x);
bool u8_x32_equal(const struct u8_x32 *a, const struct u8_x32 *b);
int u8_x32_compare(const struct u8_x32 *a, const struct u8_x32 *b);
struct u32_list_option u32_list_option_clone(struct u32_list_option x);
bool u32_list_option_equal(struct u32_list_option a, struct u32_list_option b);
int u32_list_option_compare(struct u32_list_option a, struct u32_list_option b);
struct slice_f64_x4_map slice_f64_x4_map_clone(struct slice_f64_x4_map x);
bool slice_f64_x4_map_equal(struct slice_f64_x4_map a, struct slice_f64_x4_map b);
int slice_f64_x4_map_compare(struct slice_f64_x4_map a, struct slice_f64_x4_map b);
struct slice_slice_option_pair_list slice_slice_option_pair_list_clone(struct slice_slice_option_pair_list x);
bool slice_slice_option_pair_list_equal(struct slice_slice_option_pair_list a, struct slice_slice_option_pair_list b);
int slice_slice_option_pair_list_compare(struct slice_slice_option_pair_list a, struct slice_slice_option_pair_list b);
struct slice_slice_option_pair slice_slice_option_pair_clone(const struct slice_slice_option_pair *x);
bool slice_slice_option_pair_equal(const struct slice_slice_option_pair *a, const struct slice_slice_option_pair *b);
int slice_slice_option_pair_compare(const struct slice_slice_option_pair *a, const struct slice_slice_option_pair *b);
struct slice_f64_x6_map slice_f64_x6_map_clone(struct slice_f64_x6_map x);
bool slice_f64_x6_map_equal(struct slice_f64_x6_map a, struct slice_f64_x6_map b);
int slice_f64_x6_map_compare(struct slice_f64_x6_map a, struct slice_f64_x6_map b);
struct f64_x6 f64_x6_clone(const struct f64_x6 *x);
bool f64_x6_equal(const struct f64_x6 *a, const struct f64_x6 *b);
int f64_x6_compare(const struct f64_x6 *a, const struct f64_x6 *b);
struct slice_u32_x2_map slice_u32_x2_map_clone(struct slice_u32_x2_map x);
bool slice_u32_x2_map_equal(struct slice_u32_x2_map a, struct slice_u32_x2_map b);
int slice_u32_x2_map_compare(struct slice_u32_x2_map a, struct slice_u32_x2_map b);
struct u32_u64_pair_list u32_u64_pair_list_clone(struct u32_u64_pair_list x);
bool u32_u64_pair_list_equal(struct u32_u64_pair_list a, struct u32_u64_pair_list b);
int u32_u64_pair_list_compare(struct u32_u64_pair_list a, struct u32_u64_pair_list b);
struct u32_u64_pair u32_u64_pair_clone(struct u32_u64_pair x);
bool u32_u64_pair_equal(struct u32_u64_pair a, struct u32_u64_pair b);
int u32_u64_pair_compare(struct u32_u64_pair a, struct u32_u64_pair b);
struct u64_u64_pair_set u64_u64_pair_set_clone(struct u64_u64_pair_set x);
bool u64_u64_pair_set_equal(struct u64_u64_pair_set a, struct u64_u64_pair_set b);
int u64_u64_pair_set_compare(struct u64_u64_pair_set a, struct u64_u64_pair_set b);
struct u32_slice_u32_triple u32_slice_u32_triple_clone(struct u32_slice_u32_triple x);
bool u32_slice_u32_triple_equal(struct u32_slice_u32_triple a, struct u32_slice_u32_triple b);
int u32_slice_u32_triple_compare(struct u32_slice_u32_triple a, struct u32_slice_u32_triple b);
struct u32_option_bool_pair u32_option_bool_pair_clone(struct u32_option_bool_pair x);
bool u32_option_bool_pair_equal(struct u32_option_bool_pair a, struct u32_option_bool_pair b);
int u32_option_bool_pair_compare(struct u32_option_bool_pair a, struct u32_option_bool_pair b);
struct u32_u8_bool_f32_x2_tuple u32_u8_bool_f32_x2_tuple_clone(const struct u32_u8_bool_f32_x2_tuple *x);
bool u32_u8_bool_f32_x2_tuple_equal(const struct u32_u8_bool_f32_x2_tuple *a, const struct u32_u8_bool_f32_x2_tuple *b);
int u32_u8_bool_f32_x2_tuple_compare(const struct u32_u8_bool_f32_x2_tuple *a, const struct u32_u8_bool_f32_x2_tuple *b);
struct u32_u8_bool_f32_x2_tuple_option u32_u8_bool_f32_x2_tuple_option_clone(struct u32_u8_bool_f32_x2_tuple_option x);
bool u32_u8_bool_f32_x2_tuple_option_equal(struct u32_u8_bool_f32_x2_tuple_option a, struct u32_u8_bool_f32_x2_tuple_option b);
int u32_u8_bool_f32_x2_tuple_option_compare(struct u32_u8_bool_f32_x2_tuple_option a, struct u32_u8_bool_f32_x2_tuple_option b);
struct u32_u32_pair_option u32_u32_pair_option_clone(struct u32_u32_pair_option x);
bool u32_u32_pair_option_equal(struct u32_u32_pair_option a, struct u32_u32_pair_option b);
int u32_u32_pair_option_compare(struct u32_u32_pair_option a, struct u32_u32_pair_option b);
struct bool_list_option bool_list_option_clone(struct bool_list_option x);
bool bool_list_option_equal(struct bool_list_option a, struct bool_list_option b);
int bool_list_option_compare(struct bool_list_option a, struct bool_list_option b);
struct u32_u32_pair_bool_map u32_u32_pair_bool_map_clone(struct u32_u32_pair_bool_map x);
bool u32_u32_pair_bool_map_equal(struct u32_u32_pair_bool_map a, struct u32_u32_pair_bool_map b);
int u32_u32_pair_bool_map_compare(struct u32_u32_pair_bool_map a, struct u32_u32_pair_bool_map b);
struct u32_bool_pair_bool_map u32_bool_pair_bool_map_clone(struct u32_bool_pair_bool_map x);
bool u32_bool_pair_bool_map_equal(struct u32_bool_pair_bool_map a, struct u32_bool_pair_bool_map b);
int u32_bool_pair_bool_map_compare(struct u32_bool_pair_bool_map a, struct u32_bool_pair_bool_map b);
struct u32_bool_pair u32_bool_pair_clone(struct u32_bool_pair x);
bool u32_bool_pair_equal(struct u32_bool_pair a, struct u32_bool_pair b);
int u32_bool_pair_compare(struct u32_bool_pair a, struct u32_bool_pair b);
struct u32_u8_pair_list u32_u8_pair_list_clone(struct u32_u8_pair_list x);
bool u32_u8_pair_list_equal(struct u32_u8_pair_list a, struct u32_u8_pair_list b);
int u32_u8_pair_list_compare(struct u32_u8_pair_list a, struct u32_u8_pair_list b);
struct u32_i16_i16_triple_list u32_i16_i16_triple_list_clone(struct u32_i16_i16_triple_list x);
bool u32_i16_i16_triple_list_equal(struct u32_i16_i16_triple_list a, struct u32_i16_i16_triple_list b);
int u32_i16_i16_triple_list_compare(struct u32_i16_i16_triple_list a, struct u32_i16_i16_triple_list b);
struct u32_i16_i16_triple u32_i16_i16_triple_clone(struct u32_i16_i16_triple x);
bool u32_i16_i16_triple_equal(struct u32_i16_i16_triple a, struct u32_i16_i16_triple b);
int u32_i16_i16_triple_compare(struct u32_i16_i16_triple a, struct u32_i16_i16_triple b);
struct u32_i16_i16_triple_list_option u32_i16_i16_triple_list_option_clone(struct u32_i16_i16_triple_list_option x);
bool u32_i16_i16_triple_list_option_equal(struct u32_i16_i16_triple_list_option a, struct u32_i16_i16_triple_list_option b);
int u32_i16_i16_triple_list_option_compare(struct u32_i16_i16_triple_list_option a, struct u32_i16_i16_triple_list_option b);
struct size_size_pair_list size_size_pair_list_clone(struct size_size_pair_list x);
bool size_size_pair_list_equal(struct size_size_pair_list a, struct size_size_pair_list b);
int size_size_pair_list_compare(struct size_size_pair_list a, struct size_size_pair_list b);
struct u8_x14 u8_x14_clone(const struct u8_x14 *x);
bool u8_x14_equal(const struct u8_x14 *a, const struct u8_x14 *b);
int u8_x14_compare(const struct u8_x14 *a, const struct u8_x14 *b);
struct u32_size_map u32_size_map_clone(struct u32_size_map x);
bool u32_size_map_equal(struct u32_size_map a, struct u32_size_map b);
int u32_size_map_compare(struct u32_size_map a, struct u32_size_map b);
struct size_any_pair_list size_any_pair_list_clone(struct size_any_pair_list x);
bool size_any_pair_list_equal(struct size_any_pair_list a, struct size_any_pair_list b);
int size_any_pair_list_compare(struct size_any_pair_list a, struct size_any_pair_list b);
struct size_any_pair size_any_pair_clone(struct size_any_pair x);
bool size_any_pair_equal(struct size_any_pair a, struct size_any_pair b);
int size_any_pair_compare(struct size_any_pair a, struct size_any_pair b);
struct size_size_map size_size_map_clone(struct size_size_map x);
bool size_size_map_equal(struct size_size_map a, struct size_size_map b);
int size_size_map_compare(struct size_size_map a, struct size_size_map b);
struct u64_size_pair_option u64_size_pair_option_clone(struct u64_size_pair_option x);
bool u64_size_pair_option_equal(struct u64_size_pair_option a, struct u64_size_pair_option b);
int u64_size_pair_option_compare(struct u64_size_pair_option a, struct u64_size_pair_option b);
struct size_list_option size_list_option_clone(struct size_list_option x);
bool size_list_option_equal(struct size_list_option a, struct size_list_option b);
int size_list_option_compare(struct size_list_option a, struct size_list_option b);
struct u8_option_list u8_option_list_clone(struct u8_option_list x);
bool u8_option_list_equal(struct u8_option_list a, struct u8_option_list b);
int u8_option_list_compare(struct u8_option_list a, struct u8_option_list b);
struct size_option_list size_option_list_clone(struct size_option_list x);
bool size_option_list_equal(struct size_option_list a, struct size_option_list b);
int size_option_list_compare(struct size_option_list a, struct size_option_list b);
struct u64_x4 u64_x4_clone(const struct u64_x4 *x);
bool u64_x4_equal(const struct u64_x4 *a, const struct u64_x4 *b);
int u64_x4_compare(const struct u64_x4 *a, const struct u64_x4 *b);
struct bool_x2_option bool_x2_option_clone(struct bool_x2_option x);
bool bool_x2_option_equal(struct bool_x2_option a, struct bool_x2_option b);
int bool_x2_option_compare(struct bool_x2_option a, struct bool_x2_option b);
struct u64_u8_list_size_triple_option_list u64_u8_list_size_triple_option_list_clone(struct u64_u8_list_size_triple_option_list x);
bool u64_u8_list_size_triple_option_list_equal(struct u64_u8_list_size_triple_option_list a, struct u64_u8_list_size_triple_option_list b);
int u64_u8_list_size_triple_option_list_compare(struct u64_u8_list_size_triple_option_list a, struct u64_u8_list_size_triple_option_list b);
struct u64_u8_list_size_triple u64_u8_list_size_triple_clone(const struct u64_u8_list_size_triple *x);
bool u64_u8_list_size_triple_equal(const struct u64_u8_list_size_triple *a, const struct u64_u8_list_size_triple *b);
int u64_u8_list_size_triple_compare(const struct u64_u8_list_size_triple *a, const struct u64_u8_list_size_triple *b);
struct u64_u8_list_size_triple_option u64_u8_list_size_triple_option_clone(struct u64_u8_list_size_triple_option x);
bool u64_u8_list_size_triple_option_equal(struct u64_u8_list_size_triple_option a, struct u64_u8_list_size_triple_option b);
int u64_u8_list_size_triple_option_compare(struct u64_u8_list_size_triple_option a, struct u64_u8_list_size_triple_option b);
struct i64_list i64_list_clone(struct i64_list x);
bool i64_list_equal(struct i64_list a, struct i64_list b);
int i64_list_compare(struct i64_list a, struct i64_list b);
struct u64_u32_pair_option_list u64_u32_pair_option_list_clone(struct u64_u32_pair_option_list x);
bool u64_u32_pair_option_list_equal(struct u64_u32_pair_option_list a, struct u64_u32_pair_option_list b);
int u64_u32_pair_option_list_compare(struct u64_u32_pair_option_list a, struct u64_u32_pair_option_list b);
struct u64_u32_pair_option u64_u32_pair_option_clone(struct u64_u32_pair_option x);
bool u64_u32_pair_option_equal(struct u64_u32_pair_option a, struct u64_u32_pair_option b);
int u64_u32_pair_option_compare(struct u64_u32_pair_option a, struct u64_u32_pair_option b);
struct size_range_list size_range_list_clone(struct size_range_list x);
bool size_range_list_equal(struct size_range_list a, struct size_range_list b);
int size_range_list_compare(struct size_range_list a, struct size_range_list b);
struct f64_f64_pair_list f64_f64_pair_list_clone(struct f64_f64_pair_list x);
bool f64_f64_pair_list_equal(struct f64_f64_pair_list a, struct f64_f64_pair_list b);
int f64_f64_pair_list_compare(struct f64_f64_pair_list a, struct f64_f64_pair_list b);
struct size_x2 size_x2_clone(const struct size_x2 *x);
bool size_x2_equal(const struct size_x2 *a, const struct size_x2 *b);
int size_x2_compare(const struct size_x2 *a, const struct size_x2 *b);
struct u64_option_list u64_option_list_clone(struct u64_option_list x);
bool u64_option_list_equal(struct u64_option_list a, struct u64_option_list b);
int u64_option_list_compare(struct u64_option_list a, struct u64_option_list b);
struct i64_x4 i64_x4_clone(const struct i64_x4 *x);
bool i64_x4_equal(const struct i64_x4 *a, const struct i64_x4 *b);
int i64_x4_compare(const struct i64_x4 *a, const struct i64_x4 *b);
struct u8_x3 u8_x3_clone(const struct u8_x3 *x);
bool u8_x3_equal(const struct u8_x3 *a, const struct u8_x3 *b);
int u8_x3_compare(const struct u8_x3 *a, const struct u8_x3 *b);
struct f32_i32_pair f32_i32_pair_clone(struct f32_i32_pair x);
bool f32_i32_pair_equal(struct f32_i32_pair a, struct f32_i32_pair b);
int f32_i32_pair_compare(struct f32_i32_pair a, struct f32_i32_pair b);
struct f32_i32_pair_option f32_i32_pair_option_clone(struct f32_i32_pair_option x);
bool f32_i32_pair_option_equal(struct f32_i32_pair_option a, struct f32_i32_pair_option b);
int f32_i32_pair_option_compare(struct f32_i32_pair_option a, struct f32_i32_pair_option b);
struct i32_x5 i32_x5_clone(const struct i32_x5 *x);
bool i32_x5_equal(const struct i32_x5 *a, const struct i32_x5 *b);
int i32_x5_compare(const struct i32_x5 *a, const struct i32_x5 *b);
struct i32_option_x2 i32_option_x2_clone(const struct i32_option_x2 *x);
bool i32_option_x2_equal(const struct i32_option_x2 *a, const struct i32_option_x2 *b);
int i32_option_x2_compare(const struct i32_option_x2 *a, const struct i32_option_x2 *b);
struct i32_x3 i32_x3_clone(const struct i32_x3 *x);
bool i32_x3_equal(const struct i32_x3 *a, const struct i32_x3 *b);
int i32_x3_compare(const struct i32_x3 *a, const struct i32_x3 *b);
struct i32_x3_option i32_x3_option_clone(struct i32_x3_option x);
bool i32_x3_option_equal(struct i32_x3_option a, struct i32_x3_option b);
int i32_x3_option_compare(struct i32_x3_option a, struct i32_x3_option b);
struct u32_option_u32_option_pair u32_option_u32_option_pair_clone(struct u32_option_u32_option_pair x);
bool u32_option_u32_option_pair_equal(struct u32_option_u32_option_pair a, struct u32_option_u32_option_pair b);
int u32_option_u32_option_pair_compare(struct u32_option_u32_option_pair a, struct u32_option_u32_option_pair b);
struct slice_x12 slice_x12_clone(const struct slice_x12 *x);
bool slice_x12_equal(const struct slice_x12 *a, const struct slice_x12 *b);
int slice_x12_compare(const struct slice_x12 *a, const struct slice_x12 *b);
struct slice_x7 slice_x7_clone(const struct slice_x7 *x);
bool slice_x7_equal(const struct slice_x7 *a, const struct slice_x7 *b);
int slice_x7_compare(const struct slice_x7 *a, const struct slice_x7 *b);
struct i64_u32_u32_triple i64_u32_u32_triple_clone(struct i64_u32_u32_triple x);
bool i64_u32_u32_triple_equal(struct i64_u32_u32_triple a, struct i64_u32_u32_triple b);
int i64_u32_u32_triple_compare(struct i64_u32_u32_triple a, struct i64_u32_u32_triple b);
struct u64_i32_pair u64_i32_pair_clone(struct u64_i32_pair x);
bool u64_i32_pair_equal(struct u64_i32_pair a, struct u64_i32_pair b);
int u64_i32_pair_compare(struct u64_i32_pair a, struct u64_i32_pair b);
struct u8_x20 u8_x20_clone(const struct u8_x20 *x);
bool u8_x20_equal(const struct u8_x20 *a, const struct u8_x20 *b);
int u8_x20_compare(const struct u8_x20 *a, const struct u8_x20 *b);
struct u64_u64_u64_i32_tuple u64_u64_u64_i32_tuple_clone(struct u64_u64_u64_i32_tuple x);
bool u64_u64_u64_i32_tuple_equal(struct u64_u64_u64_i32_tuple a, struct u64_u64_u64_i32_tuple b);
int u64_u64_u64_i32_tuple_compare(struct u64_u64_u64_i32_tuple a, struct u64_u64_u64_i32_tuple b);
struct u64_i32_pair_option u64_i32_pair_option_clone(struct u64_i32_pair_option x);
bool u64_i32_pair_option_equal(struct u64_i32_pair_option a, struct u64_i32_pair_option b);
int u64_i32_pair_option_compare(struct u64_i32_pair_option a, struct u64_i32_pair_option b);
struct u128_option u128_option_clone(struct u128_option x);
bool u128_option_equal(struct u128_option a, struct u128_option b);
int u128_option_compare(struct u128_option a, struct u128_option b);
struct f64_size_pair f64_size_pair_clone(struct f64_size_pair x);
bool f64_size_pair_equal(struct f64_size_pair a, struct f64_size_pair b);
int f64_size_pair_compare(struct f64_size_pair a, struct f64_size_pair b);
struct f64_size_pair_option f64_size_pair_option_clone(struct f64_size_pair_option x);
bool f64_size_pair_option_equal(struct f64_size_pair_option a, struct f64_size_pair_option b);
int f64_size_pair_option_compare(struct f64_size_pair_option a, struct f64_size_pair_option b);
struct u8_list_u8_list_i64_triple u8_list_u8_list_i64_triple_clone(const struct u8_list_u8_list_i64_triple *x);
bool u8_list_u8_list_i64_triple_equal(const struct u8_list_u8_list_i64_triple *a, const struct u8_list_u8_list_i64_triple *b);
int u8_list_u8_list_i64_triple_compare(const struct u8_list_u8_list_i64_triple *a, const struct u8_list_u8_list_i64_triple *b);
struct u8_list_u8_list_i64_triple_option u8_list_u8_list_i64_triple_option_clone(struct u8_list_u8_list_i64_triple_option x);
bool u8_list_u8_list_i64_triple_option_equal(struct u8_list_u8_list_i64_triple_option a, struct u8_list_u8_list_i64_triple_option b);
int u8_list_u8_list_i64_triple_option_compare(struct u8_list_u8_list_i64_triple_option a, struct u8_list_u8_list_i64_triple_option b);
struct u32_x40 u32_x40_clone(const struct u32_x40 *x);
bool u32_x40_equal(const struct u32_x40 *a, const struct u32_x40 *b);
int u32_x40_compare(const struct u32_x40 *a, const struct u32_x40 *b);
struct slice_u8_x3_pair slice_u8_x3_pair_clone(const struct slice_u8_x3_pair *x);
bool slice_u8_x3_pair_equal(const struct slice_u8_x3_pair *a, const struct slice_u8_x3_pair *b);
int slice_u8_x3_pair_compare(const struct slice_u8_x3_pair *a, const struct slice_u8_x3_pair *b);
struct slice_u8_x3_pair_x148 slice_u8_x3_pair_x148_clone(const struct slice_u8_x3_pair_x148 *x);
bool slice_u8_x3_pair_x148_equal(const struct slice_u8_x3_pair_x148 *a, const struct slice_u8_x3_pair_x148 *b);
int slice_u8_x3_pair_x148_compare(const struct slice_u8_x3_pair_x148 *a, const struct slice_u8_x3_pair_x148 *b);
struct u8_u8_pair u8_u8_pair_clone(struct u8_u8_pair x);
bool u8_u8_pair_equal(struct u8_u8_pair a, struct u8_u8_pair b);
int u8_u8_pair_compare(struct u8_u8_pair a, struct u8_u8_pair b);
struct u8_u8_pair_x26 u8_u8_pair_x26_clone(const struct u8_u8_pair_x26 *x);
bool u8_u8_pair_x26_equal(const struct u8_u8_pair_x26 *a, const struct u8_u8_pair_x26 *b);
int u8_u8_pair_x26_compare(const struct u8_u8_pair_x26 *a, const struct u8_u8_pair_x26 *b);
struct u8_x3_option u8_x3_option_clone(struct u8_x3_option x);
bool u8_x3_option_equal(struct u8_x3_option a, struct u8_x3_option b);
int u8_x3_option_compare(struct u8_x3_option a, struct u8_x3_option b);
struct u8_x256 u8_x256_clone(const struct u8_x256 *x);
bool u8_x256_equal(const struct u8_x256 *a, const struct u8_x256 *b);
int u8_x256_compare(const struct u8_x256 *a, const struct u8_x256 *b);
struct f64_x16 f64_x16_clone(const struct f64_x16 *x);
bool f64_x16_equal(const struct f64_x16 *a, const struct f64_x16 *b);
int f64_x16_compare(const struct f64_x16 *a, const struct f64_x16 *b);
struct slice_f64_pair slice_f64_pair_clone(struct slice_f64_pair x);
bool slice_f64_pair_equal(struct slice_f64_pair a, struct slice_f64_pair b);
int slice_f64_pair_compare(struct slice_f64_pair a, struct slice_f64_pair b);
struct slice_f64_pair_option slice_f64_pair_option_clone(struct slice_f64_pair_option x);
bool slice_f64_pair_option_equal(struct slice_f64_pair_option a, struct slice_f64_pair_option b);
int slice_f64_pair_option_compare(struct slice_f64_pair_option a, struct slice_f64_pair_option b);
struct scalar_x5 scalar_x5_clone(const struct scalar_x5 *x);
bool scalar_x5_equal(const struct scalar_x5 *a, const struct scalar_x5 *b);
int scalar_x5_compare(const struct scalar_x5 *a, const struct scalar_x5 *b);
struct slice_x3 slice_x3_clone(const struct slice_x3 *x);
bool slice_x3_equal(const struct slice_x3 *a, const struct slice_x3 *b);
int slice_x3_compare(const struct slice_x3 *a, const struct slice_x3 *b);
struct slice_x3_slice_option_bool_triple slice_x3_slice_option_bool_triple_clone(const struct slice_x3_slice_option_bool_triple *x);
bool slice_x3_slice_option_bool_triple_equal(const struct slice_x3_slice_option_bool_triple *a, const struct slice_x3_slice_option_bool_triple *b);
int slice_x3_slice_option_bool_triple_compare(const struct slice_x3_slice_option_bool_triple *a, const struct slice_x3_slice_option_bool_triple *b);
struct slice_x3_slice_option_bool_triple_option slice_x3_slice_option_bool_triple_option_clone(struct slice_x3_slice_option_bool_triple_option x);
bool slice_x3_slice_option_bool_triple_option_equal(struct slice_x3_slice_option_bool_triple_option a, struct slice_x3_slice_option_bool_triple_option b);
int slice_x3_slice_option_bool_triple_option_compare(struct slice_x3_slice_option_bool_triple_option a, struct slice_x3_slice_option_bool_triple_option b);
struct slice_x3_slice_option_pair slice_x3_slice_option_pair_clone(const struct slice_x3_slice_option_pair *x);
bool slice_x3_slice_option_pair_equal(const struct slice_x3_slice_option_pair *a, const struct slice_x3_slice_option_pair *b);
int slice_x3_slice_option_pair_compare(const struct slice_x3_slice_option_pair *a, const struct slice_x3_slice_option_pair *b);
struct slice_x3_slice_option_pair_option slice_x3_slice_option_pair_option_clone(struct slice_x3_slice_option_pair_option x);
bool slice_x3_slice_option_pair_option_equal(struct slice_x3_slice_option_pair_option a, struct slice_x3_slice_option_pair_option b);
int slice_x3_slice_option_pair_option_compare(struct slice_x3_slice_option_pair_option a, struct slice_x3_slice_option_pair_option b);
struct f64_bool_pair f64_bool_pair_clone(struct f64_bool_pair x);
bool f64_bool_pair_equal(struct f64_bool_pair a, struct f64_bool_pair b);
int f64_bool_pair_compare(struct f64_bool_pair a, struct f64_bool_pair b);
struct f64_bool_pair_option f64_bool_pair_option_clone(struct f64_bool_pair_option x);
bool f64_bool_pair_option_equal(struct f64_bool_pair_option a, struct f64_bool_pair_option b);
int f64_bool_pair_option_compare(struct f64_bool_pair_option a, struct f64_bool_pair_option b);
struct f64_f64_f64_triple f64_f64_f64_triple_clone(struct f64_f64_f64_triple x);
bool f64_f64_f64_triple_equal(struct f64_f64_f64_triple a, struct f64_f64_f64_triple b);
int f64_f64_f64_triple_compare(struct f64_f64_f64_triple a, struct f64_f64_f64_triple b);
struct f64_f64_f64_f64_tuple f64_f64_f64_f64_tuple_clone(struct f64_f64_f64_f64_tuple x);
bool f64_f64_f64_f64_tuple_equal(struct f64_f64_f64_f64_tuple a, struct f64_f64_f64_f64_tuple b);
int f64_f64_f64_f64_tuple_compare(struct f64_f64_f64_f64_tuple a, struct f64_f64_f64_f64_tuple b);
struct f64_x3_f64_pair f64_x3_f64_pair_clone(const struct f64_x3_f64_pair *x);
bool f64_x3_f64_pair_equal(const struct f64_x3_f64_pair *a, const struct f64_x3_f64_pair *b);
int f64_x3_f64_pair_compare(const struct f64_x3_f64_pair *a, const struct f64_x3_f64_pair *b);
struct f32_u32_pair_list f32_u32_pair_list_clone(struct f32_u32_pair_list x);
bool f32_u32_pair_list_equal(struct f32_u32_pair_list a, struct f32_u32_pair_list b);
int f32_u32_pair_list_compare(struct f32_u32_pair_list a, struct f32_u32_pair_list b);
struct f32_u32_pair f32_u32_pair_clone(struct f32_u32_pair x);
bool f32_u32_pair_equal(struct f32_u32_pair a, struct f32_u32_pair b);
int f32_u32_pair_compare(struct f32_u32_pair a, struct f32_u32_pair b);
struct u32_x2_list_option u32_x2_list_option_clone(struct u32_x2_list_option x);
bool u32_x2_list_option_equal(struct u32_x2_list_option a, struct u32_x2_list_option b);
int u32_x2_list_option_compare(struct u32_x2_list_option a, struct u32_x2_list_option b);
struct f32_list f32_list_clone(struct f32_list x);
bool f32_list_equal(struct f32_list a, struct f32_list b);
int f32_list_compare(struct f32_list a, struct f32_list b);
struct f64_x255 f64_x255_clone(const struct f64_x255 *x);
bool f64_x255_equal(const struct f64_x255 *a, const struct f64_x255 *b);
int f64_x255_compare(const struct f64_x255 *a, const struct f64_x255 *b);
struct f64_x3_x3 f64_x3_x3_clone(const struct f64_x3_x3 *x);
bool f64_x3_x3_equal(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b);
int f64_x3_x3_compare(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b);
struct f64_x3_option f64_x3_option_clone(struct f64_x3_option x);
bool f64_x3_option_equal(struct f64_x3_option a, struct f64_x3_option b);
int f64_x3_option_compare(struct f64_x3_option a, struct f64_x3_option b);
struct slice_slice_size_triple slice_slice_size_triple_clone(const struct slice_slice_size_triple *x);
bool slice_slice_size_triple_equal(const struct slice_slice_size_triple *a, const struct slice_slice_size_triple *b);
int slice_slice_size_triple_compare(const struct slice_slice_size_triple *a, const struct slice_slice_size_triple *b);
struct slice_slice_size_triple_x12 slice_slice_size_triple_x12_clone(const struct slice_slice_size_triple_x12 *x);
bool slice_slice_size_triple_x12_equal(const struct slice_slice_size_triple_x12 *a, const struct slice_slice_size_triple_x12 *b);
int slice_slice_size_triple_x12_compare(const struct slice_slice_size_triple_x12 *a, const struct slice_slice_size_triple_x12 *b);
struct slice_f64_list_f64_triple slice_f64_list_f64_triple_clone(const struct slice_f64_list_f64_triple *x);
bool slice_f64_list_f64_triple_equal(const struct slice_f64_list_f64_triple *a, const struct slice_f64_list_f64_triple *b);
int slice_f64_list_f64_triple_compare(const struct slice_f64_list_f64_triple *a, const struct slice_f64_list_f64_triple *b);
struct slice_f64_list_f64_triple_option slice_f64_list_f64_triple_option_clone(struct slice_f64_list_f64_triple_option x);
bool slice_f64_list_f64_triple_option_equal(struct slice_f64_list_f64_triple_option a, struct slice_f64_list_f64_triple_option b);
int slice_f64_list_f64_triple_option_compare(struct slice_f64_list_f64_triple_option a, struct slice_f64_list_f64_triple_option b);
struct slice_slice_pair_option slice_slice_pair_option_clone(struct slice_slice_pair_option x);
bool slice_slice_pair_option_equal(struct slice_slice_pair_option a, struct slice_slice_pair_option b);
int slice_slice_pair_option_compare(struct slice_slice_pair_option a, struct slice_slice_pair_option b);
struct f64_x7 f64_x7_clone(const struct f64_x7 *x);
bool f64_x7_equal(const struct f64_x7 *a, const struct f64_x7 *b);
int f64_x7_compare(const struct f64_x7 *a, const struct f64_x7 *b);
struct f32_f32_pair_list f32_f32_pair_list_clone(struct f32_f32_pair_list x);
bool f32_f32_pair_list_equal(struct f32_f32_pair_list a, struct f32_f32_pair_list b);
int f32_f32_pair_list_compare(struct f32_f32_pair_list a, struct f32_f32_pair_list b);
struct f32_x6 f32_x6_clone(const struct f32_x6 *x);
bool f32_x6_equal(const struct f32_x6 *a, const struct f32_x6 *b);
int f32_x6_compare(const struct f32_x6 *a, const struct f32_x6 *b);
struct slice_option_x6 slice_option_x6_clone(const struct slice_option_x6 *x);
bool slice_option_x6_equal(const struct slice_option_x6 *a, const struct slice_option_x6 *b);
int slice_option_x6_compare(const struct slice_option_x6 *a, const struct slice_option_x6 *b);
struct slice_f64_pair_list slice_f64_pair_list_clone(struct slice_f64_pair_list x);
bool slice_f64_pair_list_equal(struct slice_f64_pair_list a, struct slice_f64_pair_list b);
int slice_f64_pair_list_compare(struct slice_f64_pair_list a, struct slice_f64_pair_list b);
struct slice_x8 slice_x8_clone(const struct slice_x8 *x);
bool slice_x8_equal(const struct slice_x8 *a, const struct slice_x8 *b);
int slice_x8_compare(const struct slice_x8 *a, const struct slice_x8 *b);
struct u32_f64_pair_list u32_f64_pair_list_clone(struct u32_f64_pair_list x);
bool u32_f64_pair_list_equal(struct u32_f64_pair_list a, struct u32_f64_pair_list b);
int u32_f64_pair_list_compare(struct u32_f64_pair_list a, struct u32_f64_pair_list b);
struct u32_f64_pair u32_f64_pair_clone(struct u32_f64_pair x);
bool u32_f64_pair_equal(struct u32_f64_pair a, struct u32_f64_pair b);
int u32_f64_pair_compare(struct u32_f64_pair a, struct u32_f64_pair b);
struct f64_f64_option_f64_option_triple f64_f64_option_f64_option_triple_clone(const struct f64_f64_option_f64_option_triple *x);
bool f64_f64_option_f64_option_triple_equal(const struct f64_f64_option_f64_option_triple *a, const struct f64_f64_option_f64_option_triple *b);
int f64_f64_option_f64_option_triple_compare(const struct f64_f64_option_f64_option_triple *a, const struct f64_f64_option_f64_option_triple *b);
struct f64_x2_option f64_x2_option_clone(struct f64_x2_option x);
bool f64_x2_option_equal(struct f64_x2_option a, struct f64_x2_option b);
int f64_x2_option_compare(struct f64_x2_option a, struct f64_x2_option b);
struct f64_f64_f64_triple_list f64_f64_f64_triple_list_clone(struct f64_f64_f64_triple_list x);
bool f64_f64_f64_triple_list_equal(struct f64_f64_f64_triple_list a, struct f64_f64_f64_triple_list b);
int f64_f64_f64_triple_list_compare(struct f64_f64_f64_triple_list a, struct f64_f64_f64_triple_list b);
struct f64_f64_x2_pair f64_f64_x2_pair_clone(const struct f64_f64_x2_pair *x);
bool f64_f64_x2_pair_equal(const struct f64_f64_x2_pair *a, const struct f64_f64_x2_pair *b);
int f64_f64_x2_pair_compare(const struct f64_f64_x2_pair *a, const struct f64_f64_x2_pair *b);
struct f64_f64_x2_pair_option f64_f64_x2_pair_option_clone(struct f64_f64_x2_pair_option x);
bool f64_f64_x2_pair_option_equal(struct f64_f64_x2_pair_option a, struct f64_f64_x2_pair_option b);
int f64_f64_x2_pair_option_compare(struct f64_f64_x2_pair_option a, struct f64_f64_x2_pair_option b);
struct f64_x2_f64_pair f64_x2_f64_pair_clone(const struct f64_x2_f64_pair *x);
bool f64_x2_f64_pair_equal(const struct f64_x2_f64_pair *a, const struct f64_x2_f64_pair *b);
int f64_x2_f64_pair_compare(const struct f64_x2_f64_pair *a, const struct f64_x2_f64_pair *b);
struct f64_x2_f64_pair_option f64_x2_f64_pair_option_clone(struct f64_x2_f64_pair_option x);
bool f64_x2_f64_pair_option_equal(struct f64_x2_f64_pair_option a, struct f64_x2_f64_pair_option b);
int f64_x2_f64_pair_option_compare(struct f64_x2_f64_pair_option a, struct f64_x2_f64_pair_option b);
struct f64_x2_f64_f64_triple f64_x2_f64_f64_triple_clone(const struct f64_x2_f64_f64_triple *x);
bool f64_x2_f64_f64_triple_equal(const struct f64_x2_f64_f64_triple *a, const struct f64_x2_f64_f64_triple *b);
int f64_x2_f64_f64_triple_compare(const struct f64_x2_f64_f64_triple *a, const struct f64_x2_f64_f64_triple *b);
struct f64_x2_f64_f64_triple_option f64_x2_f64_f64_triple_option_clone(struct f64_x2_f64_f64_triple_option x);
bool f64_x2_f64_f64_triple_option_equal(struct f64_x2_f64_f64_triple_option a, struct f64_x2_f64_f64_triple_option b);
int f64_x2_f64_f64_triple_option_compare(struct f64_x2_f64_f64_triple_option a, struct f64_x2_f64_f64_triple_option b);
struct u64_set u64_set_clone(struct u64_set x);
bool u64_set_equal(struct u64_set a, struct u64_set b);
int u64_set_compare(struct u64_set a, struct u64_set b);
struct bool_x29 bool_x29_clone(const struct bool_x29 *x);
bool bool_x29_equal(const struct bool_x29 *a, const struct bool_x29 *b);
int bool_x29_compare(const struct bool_x29 *a, const struct bool_x29 *b);
struct u64_f64_f64_pair_map u64_f64_f64_pair_map_clone(struct u64_f64_f64_pair_map x);
bool u64_f64_f64_pair_map_equal(struct u64_f64_f64_pair_map a, struct u64_f64_f64_pair_map b);
int u64_f64_f64_pair_map_compare(struct u64_f64_f64_pair_map a, struct u64_f64_f64_pair_map b);
struct u64_bool_map u64_bool_map_clone(struct u64_bool_map x);
bool u64_bool_map_equal(struct u64_bool_map a, struct u64_bool_map b);
int u64_bool_map_compare(struct u64_bool_map a, struct u64_bool_map b);
struct u64_bool_pair_list u64_bool_pair_list_clone(struct u64_bool_pair_list x);
bool u64_bool_pair_list_equal(struct u64_bool_pair_list a, struct u64_bool_pair_list b);
int u64_bool_pair_list_compare(struct u64_bool_pair_list a, struct u64_bool_pair_list b);
struct u64_bool_pair u64_bool_pair_clone(struct u64_bool_pair x);
bool u64_bool_pair_equal(struct u64_bool_pair a, struct u64_bool_pair b);
int u64_bool_pair_compare(struct u64_bool_pair a, struct u64_bool_pair b);
struct u64_f64_x2_pair_list u64_f64_x2_pair_list_clone(struct u64_f64_x2_pair_list x);
bool u64_f64_x2_pair_list_equal(struct u64_f64_x2_pair_list a, struct u64_f64_x2_pair_list b);
int u64_f64_x2_pair_list_compare(struct u64_f64_x2_pair_list a, struct u64_f64_x2_pair_list b);
struct u64_f64_x2_pair u64_f64_x2_pair_clone(const struct u64_f64_x2_pair *x);
bool u64_f64_x2_pair_equal(const struct u64_f64_x2_pair *a, const struct u64_f64_x2_pair *b);
int u64_f64_x2_pair_compare(const struct u64_f64_x2_pair *a, const struct u64_f64_x2_pair *b);
struct u64_slice_map u64_slice_map_clone(struct u64_slice_map x);
bool u64_slice_map_equal(struct u64_slice_map a, struct u64_slice_map b);
int u64_slice_map_compare(struct u64_slice_map a, struct u64_slice_map b);
struct slice_f64_map slice_f64_map_clone(struct slice_f64_map x);
bool slice_f64_map_equal(struct slice_f64_map a, struct slice_f64_map b);
int slice_f64_map_compare(struct slice_f64_map a, struct slice_f64_map b);
struct u32_range_list u32_range_list_clone(struct u32_range_list x);
bool u32_range_list_equal(struct u32_range_list a, struct u32_range_list b);
int u32_range_list_compare(struct u32_range_list a, struct u32_range_list b);
struct f64_f64_option_pair f64_f64_option_pair_clone(struct f64_f64_option_pair x);
bool f64_f64_option_pair_equal(struct f64_f64_option_pair a, struct f64_f64_option_pair b);
int f64_f64_option_pair_compare(struct f64_f64_option_pair a, struct f64_f64_option_pair b);
struct f64_option_f64_option_pair f64_option_f64_option_pair_clone(struct f64_option_f64_option_pair x);
bool f64_option_f64_option_pair_equal(struct f64_option_f64_option_pair a, struct f64_option_f64_option_pair b);
int f64_option_f64_option_pair_compare(struct f64_option_f64_option_pair a, struct f64_option_f64_option_pair b);
struct f64_x2_list f64_x2_list_clone(struct f64_x2_list x);
bool f64_x2_list_equal(struct f64_x2_list a, struct f64_x2_list b);
int f64_x2_list_compare(struct f64_x2_list a, struct f64_x2_list b);
struct f64_f64_f64_triple_x7 f64_f64_f64_triple_x7_clone(const struct f64_f64_f64_triple_x7 *x);
bool f64_f64_f64_triple_x7_equal(const struct f64_f64_f64_triple_x7 *a, const struct f64_f64_f64_triple_x7 *b);
int f64_f64_f64_triple_x7_compare(const struct f64_f64_f64_triple_x7 *a, const struct f64_f64_f64_triple_x7 *b);
struct u32_f64_x2_pair_list u32_f64_x2_pair_list_clone(struct u32_f64_x2_pair_list x);
bool u32_f64_x2_pair_list_equal(struct u32_f64_x2_pair_list a, struct u32_f64_x2_pair_list b);
int u32_f64_x2_pair_list_compare(struct u32_f64_x2_pair_list a, struct u32_f64_x2_pair_list b);
struct u32_f64_x2_pair u32_f64_x2_pair_clone(const struct u32_f64_x2_pair *x);
bool u32_f64_x2_pair_equal(const struct u32_f64_x2_pair *a, const struct u32_f64_x2_pair *b);
int u32_f64_x2_pair_compare(const struct u32_f64_x2_pair *a, const struct u32_f64_x2_pair *b);
struct u64_set_option u64_set_option_clone(struct u64_set_option x);
bool u64_set_option_equal(struct u64_set_option a, struct u64_set_option b);
int u64_set_option_compare(struct u64_set_option a, struct u64_set_option b);
struct f64_x4_f64_x4_pair f64_x4_f64_x4_pair_clone(const struct f64_x4_f64_x4_pair *x);
bool f64_x4_f64_x4_pair_equal(const struct f64_x4_f64_x4_pair *a, const struct f64_x4_f64_x4_pair *b);
int f64_x4_f64_x4_pair_compare(const struct f64_x4_f64_x4_pair *a, const struct f64_x4_f64_x4_pair *b);
struct u64_u64_option_f64_triple_list u64_u64_option_f64_triple_list_clone(struct u64_u64_option_f64_triple_list x);
bool u64_u64_option_f64_triple_list_equal(struct u64_u64_option_f64_triple_list a, struct u64_u64_option_f64_triple_list b);
int u64_u64_option_f64_triple_list_compare(struct u64_u64_option_f64_triple_list a, struct u64_u64_option_f64_triple_list b);
struct u64_u64_option_f64_triple u64_u64_option_f64_triple_clone(struct u64_u64_option_f64_triple x);
bool u64_u64_option_f64_triple_equal(struct u64_u64_option_f64_triple a, struct u64_u64_option_f64_triple b);
int u64_u64_option_f64_triple_compare(struct u64_u64_option_f64_triple a, struct u64_u64_option_f64_triple b);
struct u64_slice_pair_list u64_slice_pair_list_clone(struct u64_slice_pair_list x);
bool u64_slice_pair_list_equal(struct u64_slice_pair_list a, struct u64_slice_pair_list b);
int u64_slice_pair_list_compare(struct u64_slice_pair_list a, struct u64_slice_pair_list b);
struct u64_slice_pair u64_slice_pair_clone(struct u64_slice_pair x);
bool u64_slice_pair_equal(struct u64_slice_pair a, struct u64_slice_pair b);
int u64_slice_pair_compare(struct u64_slice_pair a, struct u64_slice_pair b);
struct size_bool_pair size_bool_pair_clone(struct size_bool_pair x);
bool size_bool_pair_equal(struct size_bool_pair a, struct size_bool_pair b);
int size_bool_pair_compare(struct size_bool_pair a, struct size_bool_pair b);
struct slice_option_slice_list_pair slice_option_slice_list_pair_clone(const struct slice_option_slice_list_pair *x);
bool slice_option_slice_list_pair_equal(const struct slice_option_slice_list_pair *a, const struct slice_option_slice_list_pair *b);
int slice_option_slice_list_pair_compare(const struct slice_option_slice_list_pair *a, const struct slice_option_slice_list_pair *b);
struct slice_option_list slice_option_list_clone(struct slice_option_list x);
bool slice_option_list_equal(struct slice_option_list a, struct slice_option_list b);
int slice_option_list_compare(struct slice_option_list a, struct slice_option_list b);
struct slice_slice_pair_u32_map slice_slice_pair_u32_map_clone(struct slice_slice_pair_u32_map x);
bool slice_slice_pair_u32_map_equal(struct slice_slice_pair_u32_map a, struct slice_slice_pair_u32_map b);
int slice_slice_pair_u32_map_compare(struct slice_slice_pair_u32_map a, struct slice_slice_pair_u32_map b);
struct slice_slice_pair_slice_map slice_slice_pair_slice_map_clone(struct slice_slice_pair_slice_map x);
bool slice_slice_pair_slice_map_equal(struct slice_slice_pair_slice_map a, struct slice_slice_pair_slice_map b);
int slice_slice_pair_slice_map_compare(struct slice_slice_pair_slice_map a, struct slice_slice_pair_slice_map b);
struct slice_slice_list_map slice_slice_list_map_clone(struct slice_slice_list_map x);
bool slice_slice_list_map_equal(struct slice_slice_list_map a, struct slice_slice_list_map b);
int slice_slice_list_map_compare(struct slice_slice_list_map a, struct slice_slice_list_map b);
struct u16_x2_option u16_x2_option_clone(struct u16_x2_option x);
bool u16_x2_option_equal(struct u16_x2_option a, struct u16_x2_option b);
int u16_x2_option_compare(struct u16_x2_option a, struct u16_x2_option b);
struct u32_slice_slice_pair_list_map u32_slice_slice_pair_list_map_clone(struct u32_slice_slice_pair_list_map x);
bool u32_slice_slice_pair_list_map_equal(struct u32_slice_slice_pair_list_map a, struct u32_slice_slice_pair_list_map b);
int u32_slice_slice_pair_list_map_compare(struct u32_slice_slice_pair_list_map a, struct u32_slice_slice_pair_list_map b);
struct slice_slice_slice_list_map_shared_map slice_slice_slice_list_map_shared_map_clone(struct slice_slice_slice_list_map_shared_map x);
bool slice_slice_slice_list_map_shared_map_equal(struct slice_slice_slice_list_map_shared_map a, struct slice_slice_slice_list_map_shared_map b);
int slice_slice_slice_list_map_shared_map_compare(struct slice_slice_slice_list_map_shared_map a, struct slice_slice_slice_list_map_shared_map b);
struct slice_f64_f64_pair_option_pair slice_f64_f64_pair_option_pair_clone(const struct slice_f64_f64_pair_option_pair *x);
bool slice_f64_f64_pair_option_pair_equal(const struct slice_f64_f64_pair_option_pair *a, const struct slice_f64_f64_pair_option_pair *b);
int slice_f64_f64_pair_option_pair_compare(const struct slice_f64_f64_pair_option_pair *a, const struct slice_f64_f64_pair_option_pair *b);
struct slice_f64_f64_pair_option_pair_option slice_f64_f64_pair_option_pair_option_clone(struct slice_f64_f64_pair_option_pair_option x);
bool slice_f64_f64_pair_option_pair_option_equal(struct slice_f64_f64_pair_option_pair_option a, struct slice_f64_f64_pair_option_pair_option b);
int slice_f64_f64_pair_option_pair_option_compare(struct slice_f64_f64_pair_option_pair_option a, struct slice_f64_f64_pair_option_pair_option b);
struct size_list_list size_list_list_clone(struct size_list_list x);
bool size_list_list_equal(struct size_list_list a, struct size_list_list b);
int size_list_list_compare(struct size_list_list a, struct size_list_list b);
struct slice_x20 slice_x20_clone(const struct slice_x20 *x);
bool slice_x20_equal(const struct slice_x20 *a, const struct slice_x20 *b);
int slice_x20_compare(const struct slice_x20 *a, const struct slice_x20 *b);
struct u32_u32_map u32_u32_map_clone(struct u32_u32_map x);
bool u32_u32_map_equal(struct u32_u32_map a, struct u32_u32_map b);
int u32_u32_map_compare(struct u32_u32_map a, struct u32_u32_map b);
struct size_size_set_pair size_size_set_pair_clone(const struct size_size_set_pair *x);
bool size_size_set_pair_equal(const struct size_size_set_pair *a, const struct size_size_set_pair *b);
int size_size_set_pair_compare(const struct size_size_set_pair *a, const struct size_size_set_pair *b);
struct size_set_list size_set_list_clone(struct size_set_list x);
bool size_set_list_equal(struct size_set_list a, struct size_set_list b);
int size_set_list_compare(struct size_set_list a, struct size_set_list b);
struct size_size_bool_triple_list size_size_bool_triple_list_clone(struct size_size_bool_triple_list x);
bool size_size_bool_triple_list_equal(struct size_size_bool_triple_list a, struct size_size_bool_triple_list b);
int size_size_bool_triple_list_compare(struct size_size_bool_triple_list a, struct size_size_bool_triple_list b);
struct size_size_bool_triple size_size_bool_triple_clone(struct size_size_bool_triple x);
bool size_size_bool_triple_equal(struct size_size_bool_triple a, struct size_size_bool_triple b);
int size_size_bool_triple_compare(struct size_size_bool_triple a, struct size_size_bool_triple b);
struct u32_bool_pair_option u32_bool_pair_option_clone(struct u32_bool_pair_option x);
bool u32_bool_pair_option_equal(struct u32_bool_pair_option a, struct u32_bool_pair_option b);
int u32_bool_pair_option_compare(struct u32_bool_pair_option a, struct u32_bool_pair_option b);
struct u32_u32_set_map u32_u32_set_map_clone(struct u32_u32_set_map x);
bool u32_u32_set_map_equal(struct u32_u32_set_map a, struct u32_u32_set_map b);
int u32_u32_set_map_compare(struct u32_u32_set_map a, struct u32_u32_set_map b);
struct slice_slice_map_option slice_slice_map_option_clone(struct slice_slice_map_option x);
bool slice_slice_map_option_equal(struct slice_slice_map_option a, struct slice_slice_map_option b);
int slice_slice_map_option_compare(struct slice_slice_map_option a, struct slice_slice_map_option b);
struct scalar_size_pair scalar_size_pair_clone(struct scalar_size_pair x);
bool scalar_size_pair_equal(struct scalar_size_pair a, struct scalar_size_pair b);
int scalar_size_pair_compare(struct scalar_size_pair a, struct scalar_size_pair b);
struct size_size_slice_triple_list size_size_slice_triple_list_clone(struct size_size_slice_triple_list x);
bool size_size_slice_triple_list_equal(struct size_size_slice_triple_list a, struct size_size_slice_triple_list b);
int size_size_slice_triple_list_compare(struct size_size_slice_triple_list a, struct size_size_slice_triple_list b);
struct size_size_slice_triple size_size_slice_triple_clone(struct size_size_slice_triple x);
bool size_size_slice_triple_equal(struct size_size_slice_triple a, struct size_size_slice_triple b);
int size_size_slice_triple_compare(struct size_size_slice_triple a, struct size_size_slice_triple b);
struct slice_slice_slice_option_triple slice_slice_slice_option_triple_clone(const struct slice_slice_slice_option_triple *x);
bool slice_slice_slice_option_triple_equal(const struct slice_slice_slice_option_triple *a, const struct slice_slice_slice_option_triple *b);
int slice_slice_slice_option_triple_compare(const struct slice_slice_slice_option_triple *a, const struct slice_slice_slice_option_triple *b);
struct slice_bool_bool_pair_map slice_bool_bool_pair_map_clone(struct slice_bool_bool_pair_map x);
bool slice_bool_bool_pair_map_equal(struct slice_bool_bool_pair_map a, struct slice_bool_bool_pair_map b);
int slice_bool_bool_pair_map_compare(struct slice_bool_bool_pair_map a, struct slice_bool_bool_pair_map b);
struct bool_bool_pair bool_bool_pair_clone(struct bool_bool_pair x);
bool bool_bool_pair_equal(struct bool_bool_pair a, struct bool_bool_pair b);
int bool_bool_pair_compare(struct bool_bool_pair a, struct bool_bool_pair b);
struct slice_bool_pair_x13 slice_bool_pair_x13_clone(const struct slice_bool_pair_x13 *x);
bool slice_bool_pair_x13_equal(const struct slice_bool_pair_x13 *a, const struct slice_bool_pair_x13 *b);
int slice_bool_pair_x13_compare(const struct slice_bool_pair_x13 *a, const struct slice_bool_pair_x13 *b);
struct slice_set_slice_set_pair slice_set_slice_set_pair_clone(const struct slice_set_slice_set_pair *x);
bool slice_set_slice_set_pair_equal(const struct slice_set_slice_set_pair *a, const struct slice_set_slice_set_pair *b);
int slice_set_slice_set_pair_compare(const struct slice_set_slice_set_pair *a, const struct slice_set_slice_set_pair *b);
struct slice_option_bool_pair_list slice_option_bool_pair_list_clone(struct slice_option_bool_pair_list x);
bool slice_option_bool_pair_list_equal(struct slice_option_bool_pair_list a, struct slice_option_bool_pair_list b);
int slice_option_bool_pair_list_compare(struct slice_option_bool_pair_list a, struct slice_option_bool_pair_list b);
struct slice_option_bool_pair slice_option_bool_pair_clone(struct slice_option_bool_pair x);
bool slice_option_bool_pair_equal(struct slice_option_bool_pair a, struct slice_option_bool_pair b);
int slice_option_bool_pair_compare(struct slice_option_bool_pair a, struct slice_option_bool_pair b);
struct slice_x6 slice_x6_clone(const struct slice_x6 *x);
bool slice_x6_equal(const struct slice_x6 *a, const struct slice_x6 *b);
int slice_x6_compare(const struct slice_x6 *a, const struct slice_x6 *b);
struct slice_x5 slice_x5_clone(const struct slice_x5 *x);
bool slice_x5_equal(const struct slice_x5 *a, const struct slice_x5 *b);
int slice_x5_compare(const struct slice_x5 *a, const struct slice_x5 *b);
struct slice_x16 slice_x16_clone(const struct slice_x16 *x);
bool slice_x16_equal(const struct slice_x16 *a, const struct slice_x16 *b);
int slice_x16_compare(const struct slice_x16 *a, const struct slice_x16 *b);
struct slice_x13 slice_x13_clone(const struct slice_x13 *x);
bool slice_x13_equal(const struct slice_x13 *a, const struct slice_x13 *b);
int slice_x13_compare(const struct slice_x13 *a, const struct slice_x13 *b);
struct slice_size_set_map slice_size_set_map_clone(struct slice_size_set_map x);
bool slice_size_set_map_equal(struct slice_size_set_map a, struct slice_size_set_map b);
int slice_size_set_map_compare(struct slice_size_set_map a, struct slice_size_set_map b);
struct slice_slice_u8_map_map slice_slice_u8_map_map_clone(struct slice_slice_u8_map_map x);
bool slice_slice_u8_map_map_equal(struct slice_slice_u8_map_map a, struct slice_slice_u8_map_map b);
int slice_slice_u8_map_map_compare(struct slice_slice_u8_map_map a, struct slice_slice_u8_map_map b);
struct slice_u8_map slice_u8_map_clone(struct slice_u8_map x);
bool slice_u8_map_equal(struct slice_u8_map a, struct slice_u8_map b);
int slice_u8_map_compare(struct slice_u8_map a, struct slice_u8_map b);
struct bool_bool_pair_list bool_bool_pair_list_clone(struct bool_bool_pair_list x);
bool bool_bool_pair_list_equal(struct bool_bool_pair_list a, struct bool_bool_pair_list b);
int bool_bool_pair_list_compare(struct bool_bool_pair_list a, struct bool_bool_pair_list b);
struct slice_slice_pair_u8_map slice_slice_pair_u8_map_clone(struct slice_slice_pair_u8_map x);
bool slice_slice_pair_u8_map_equal(struct slice_slice_pair_u8_map a, struct slice_slice_pair_u8_map b);
int slice_slice_pair_u8_map_compare(struct slice_slice_pair_u8_map a, struct slice_slice_pair_u8_map b);
struct slice_slice_pair_set slice_slice_pair_set_clone(struct slice_slice_pair_set x);
bool slice_slice_pair_set_equal(struct slice_slice_pair_set a, struct slice_slice_pair_set b);
int slice_slice_pair_set_compare(struct slice_slice_pair_set a, struct slice_slice_pair_set b);
struct slice_size_slice_pair_list_map slice_size_slice_pair_list_map_clone(struct slice_size_slice_pair_list_map x);
bool slice_size_slice_pair_list_map_equal(struct slice_size_slice_pair_list_map a, struct slice_size_slice_pair_list_map b);
int slice_size_slice_pair_list_map_compare(struct slice_size_slice_pair_list_map a, struct slice_size_slice_pair_list_map b);
struct slice_x4 slice_x4_clone(const struct slice_x4 *x);
bool slice_x4_equal(const struct slice_x4 *a, const struct slice_x4 *b);
int slice_x4_compare(const struct slice_x4 *a, const struct slice_x4 *b);
struct slice_size_size_pair_map slice_size_size_pair_map_clone(struct slice_size_size_pair_map x);
bool slice_size_size_pair_map_equal(struct slice_size_size_pair_map a, struct slice_size_size_pair_map b);
int slice_size_size_pair_map_compare(struct slice_size_size_pair_map a, struct slice_size_size_pair_map b);
struct slice_slice_option_slice_triple slice_slice_option_slice_triple_clone(const struct slice_slice_option_slice_triple *x);
bool slice_slice_option_slice_triple_equal(const struct slice_slice_option_slice_triple *a, const struct slice_slice_option_slice_triple *b);
int slice_slice_option_slice_triple_compare(const struct slice_slice_option_slice_triple *a, const struct slice_slice_option_slice_triple *b);
struct slice_slice_option_slice_triple_option slice_slice_option_slice_triple_option_clone(struct slice_slice_option_slice_triple_option x);
bool slice_slice_option_slice_triple_option_equal(struct slice_slice_option_slice_triple_option a, struct slice_slice_option_slice_triple_option b);
int slice_slice_option_slice_triple_option_compare(struct slice_slice_option_slice_triple_option a, struct slice_slice_option_slice_triple_option b);
struct slice_x11 slice_x11_clone(const struct slice_x11 *x);
bool slice_x11_equal(const struct slice_x11 *a, const struct slice_x11 *b);
int slice_x11_compare(const struct slice_x11 *a, const struct slice_x11 *b);
struct slice_size_pair slice_size_pair_clone(struct slice_size_pair x);
bool slice_size_pair_equal(struct slice_size_pair a, struct slice_size_pair b);
int slice_size_pair_compare(struct slice_size_pair a, struct slice_size_pair b);
struct slice_slice_option_pair_option slice_slice_option_pair_option_clone(struct slice_slice_option_pair_option x);
bool slice_slice_option_pair_option_equal(struct slice_slice_option_pair_option a, struct slice_slice_option_pair_option b);
int slice_slice_option_pair_option_compare(struct slice_slice_option_pair_option a, struct slice_slice_option_pair_option b);
struct u32_u32_u32_u32_tuple u32_u32_u32_u32_tuple_clone(struct u32_u32_u32_u32_tuple x);
bool u32_u32_u32_u32_tuple_equal(struct u32_u32_u32_u32_tuple a, struct u32_u32_u32_u32_tuple b);
int u32_u32_u32_u32_tuple_compare(struct u32_u32_u32_u32_tuple a, struct u32_u32_u32_u32_tuple b);
struct scalar_scalar_pair scalar_scalar_pair_clone(struct scalar_scalar_pair x);
bool scalar_scalar_pair_equal(struct scalar_scalar_pair a, struct scalar_scalar_pair b);
int scalar_scalar_pair_compare(struct scalar_scalar_pair a, struct scalar_scalar_pair b);
struct slice_size_pair_option slice_size_pair_option_clone(struct slice_size_pair_option x);
bool slice_size_pair_option_equal(struct slice_size_pair_option a, struct slice_size_pair_option b);
int slice_size_pair_option_compare(struct slice_size_pair_option a, struct slice_size_pair_option b);
struct u8_x24 u8_x24_clone(const struct u8_x24 *x);
bool u8_x24_equal(const struct u8_x24 *a, const struct u8_x24 *b);
int u8_x24_compare(const struct u8_x24 *a, const struct u8_x24 *b);
struct slice_slice_slice_map_pair slice_slice_slice_map_pair_clone(const struct slice_slice_slice_map_pair *x);
bool slice_slice_slice_map_pair_equal(const struct slice_slice_slice_map_pair *a, const struct slice_slice_slice_map_pair *b);
int slice_slice_slice_map_pair_compare(const struct slice_slice_slice_map_pair *a, const struct slice_slice_slice_map_pair *b);
struct slice_list_list slice_list_list_clone(struct slice_list_list x);
bool slice_list_list_equal(struct slice_list_list a, struct slice_list_list b);
int slice_list_list_compare(struct slice_list_list a, struct slice_list_list b);
struct slice_list_set slice_list_set_clone(struct slice_list_set x);
bool slice_list_set_equal(struct slice_list_set a, struct slice_list_set b);
int slice_list_set_compare(struct slice_list_set a, struct slice_list_set b);
struct slice_u16_option_pair slice_u16_option_pair_clone(struct slice_u16_option_pair x);
bool slice_u16_option_pair_equal(struct slice_u16_option_pair a, struct slice_u16_option_pair b);
int slice_u16_option_pair_compare(struct slice_u16_option_pair a, struct slice_u16_option_pair b);
struct size_x16 size_x16_clone(const struct size_x16 *x);
bool size_x16_equal(const struct size_x16 *a, const struct size_x16 *b);
int size_x16_compare(const struct size_x16 *a, const struct size_x16 *b);
struct slice_list_size_option_size_option_triple slice_list_size_option_size_option_triple_clone(const struct slice_list_size_option_size_option_triple *x);
bool slice_list_size_option_size_option_triple_equal(const struct slice_list_size_option_size_option_triple *a, const struct slice_list_size_option_size_option_triple *b);
int slice_list_size_option_size_option_triple_compare(const struct slice_list_size_option_size_option_triple *a, const struct slice_list_size_option_size_option_triple *b);
struct slice_list_size_option_size_option_triple_option slice_list_size_option_size_option_triple_option_clone(struct slice_list_size_option_size_option_triple_option x);
bool slice_list_size_option_size_option_triple_option_equal(struct slice_list_size_option_size_option_triple_option a, struct slice_list_size_option_size_option_triple_option b);
int slice_list_size_option_size_option_triple_option_compare(struct slice_list_size_option_size_option_triple_option a, struct slice_list_size_option_size_option_triple_option b);
struct slice_list_slice_pair slice_list_slice_pair_clone(const struct slice_list_slice_pair *x);
bool slice_list_slice_pair_equal(const struct slice_list_slice_pair *a, const struct slice_list_slice_pair *b);
int slice_list_slice_pair_compare(const struct slice_list_slice_pair *a, const struct slice_list_slice_pair *b);
struct slice_slice_x3_pair_list slice_slice_x3_pair_list_clone(struct slice_slice_x3_pair_list x);
bool slice_slice_x3_pair_list_equal(struct slice_slice_x3_pair_list a, struct slice_slice_x3_pair_list b);
int slice_slice_x3_pair_list_compare(struct slice_slice_x3_pair_list a, struct slice_slice_x3_pair_list b);
struct slice_slice_x3_pair slice_slice_x3_pair_clone(const struct slice_slice_x3_pair *x);
bool slice_slice_x3_pair_equal(const struct slice_slice_x3_pair *a, const struct slice_slice_x3_pair *b);
int slice_slice_x3_pair_compare(const struct slice_slice_x3_pair *a, const struct slice_slice_x3_pair *b);
struct i64_i64_i64_triple i64_i64_i64_triple_clone(struct i64_i64_i64_triple x);
bool i64_i64_i64_triple_equal(struct i64_i64_i64_triple a, struct i64_i64_i64_triple b);
int i64_i64_i64_triple_compare(struct i64_i64_i64_triple a, struct i64_i64_i64_triple b);
struct i64_i64_i64_triple_option i64_i64_i64_triple_option_clone(struct i64_i64_i64_triple_option x);
bool i64_i64_i64_triple_option_equal(struct i64_i64_i64_triple_option a, struct i64_i64_i64_triple_option b);
int i64_i64_i64_triple_option_compare(struct i64_i64_i64_triple_option a, struct i64_i64_i64_triple_option b);
struct i64_option i64_option_clone(struct i64_option x);
bool i64_option_equal(struct i64_option a, struct i64_option b);
int i64_option_compare(struct i64_option a, struct i64_option b);
struct scalar_list scalar_list_clone(struct scalar_list x);
bool scalar_list_equal(struct scalar_list a, struct scalar_list b);
int scalar_list_compare(struct scalar_list a, struct scalar_list b);
struct u64_x3 u64_x3_clone(const struct u64_x3 *x);
bool u64_x3_equal(const struct u64_x3 *a, const struct u64_x3 *b);
int u64_x3_compare(const struct u64_x3 *a, const struct u64_x3 *b);
struct u32_u16_pair_option u32_u16_pair_option_clone(struct u32_u16_pair_option x);
bool u32_u16_pair_option_equal(struct u32_u16_pair_option a, struct u32_u16_pair_option b);
int u32_u16_pair_option_compare(struct u32_u16_pair_option a, struct u32_u16_pair_option b);
struct slice_x10 slice_x10_clone(const struct slice_x10 *x);
bool slice_x10_equal(const struct slice_x10 *a, const struct slice_x10 *b);
int slice_x10_compare(const struct slice_x10 *a, const struct slice_x10 *b);
struct scalar_option scalar_option_clone(struct scalar_option x);
bool scalar_option_equal(struct scalar_option a, struct scalar_option b);
int scalar_option_compare(struct scalar_option a, struct scalar_option b);
struct size_x79 size_x79_clone(const struct size_x79 *x);
bool size_x79_equal(const struct size_x79 *a, const struct size_x79 *b);
int size_x79_compare(const struct size_x79 *a, const struct size_x79 *b);
struct size_bool_pair_option size_bool_pair_option_clone(struct size_bool_pair_option x);
bool size_bool_pair_option_equal(struct size_bool_pair_option a, struct size_bool_pair_option b);
int size_bool_pair_option_compare(struct size_bool_pair_option a, struct size_bool_pair_option b);
struct u32_x8 u32_x8_clone(const struct u32_x8 *x);
bool u32_x8_equal(const struct u32_x8 *a, const struct u32_x8 *b);
int u32_x8_compare(const struct u32_x8 *a, const struct u32_x8 *b);
struct slice_size_pair_list slice_size_pair_list_clone(struct slice_size_pair_list x);
bool slice_size_pair_list_equal(struct slice_size_pair_list a, struct slice_size_pair_list b);
int slice_size_pair_list_compare(struct slice_size_pair_list a, struct slice_size_pair_list b);
struct size_u32_pair_list size_u32_pair_list_clone(struct size_u32_pair_list x);
bool size_u32_pair_list_equal(struct size_u32_pair_list a, struct size_u32_pair_list b);
int size_u32_pair_list_compare(struct size_u32_pair_list a, struct size_u32_pair_list b);
struct size_u32_pair size_u32_pair_clone(struct size_u32_pair x);
bool size_u32_pair_equal(struct size_u32_pair a, struct size_u32_pair b);
int size_u32_pair_compare(struct size_u32_pair a, struct size_u32_pair b);
struct u32_bool_f64_option_triple_list u32_bool_f64_option_triple_list_clone(struct u32_bool_f64_option_triple_list x);
bool u32_bool_f64_option_triple_list_equal(struct u32_bool_f64_option_triple_list a, struct u32_bool_f64_option_triple_list b);
int u32_bool_f64_option_triple_list_compare(struct u32_bool_f64_option_triple_list a, struct u32_bool_f64_option_triple_list b);
struct u32_bool_f64_option_triple u32_bool_f64_option_triple_clone(struct u32_bool_f64_option_triple x);
bool u32_bool_f64_option_triple_equal(struct u32_bool_f64_option_triple a, struct u32_bool_f64_option_triple b);
int u32_bool_f64_option_triple_compare(struct u32_bool_f64_option_triple a, struct u32_bool_f64_option_triple b);
struct slice_u8_list_pair_list slice_u8_list_pair_list_clone(struct slice_u8_list_pair_list x);
bool slice_u8_list_pair_list_equal(struct slice_u8_list_pair_list a, struct slice_u8_list_pair_list b);
int slice_u8_list_pair_list_compare(struct slice_u8_list_pair_list a, struct slice_u8_list_pair_list b);
struct slice_u8_list_pair slice_u8_list_pair_clone(const struct slice_u8_list_pair *x);
bool slice_u8_list_pair_equal(const struct slice_u8_list_pair *a, const struct slice_u8_list_pair *b);
int slice_u8_list_pair_compare(const struct slice_u8_list_pair *a, const struct slice_u8_list_pair *b);
struct u32_u32_option_u32_option_pair_map u32_u32_option_u32_option_pair_map_clone(struct u32_u32_option_u32_option_pair_map x);
bool u32_u32_option_u32_option_pair_map_equal(struct u32_u32_option_u32_option_pair_map a, struct u32_u32_option_u32_option_pair_map b);
int u32_u32_option_u32_option_pair_map_compare(struct u32_u32_option_u32_option_pair_map a, struct u32_u32_option_u32_option_pair_map b);
struct u8_list_x79 u8_list_x79_clone(const struct u8_list_x79 *x);
bool u8_list_x79_equal(const struct u8_list_x79 *a, const struct u8_list_x79 *b);
int u8_list_x79_compare(const struct u8_list_x79 *a, const struct u8_list_x79 *b);
struct bool_x3 bool_x3_clone(const struct bool_x3 *x);
bool bool_x3_equal(const struct bool_x3 *a, const struct bool_x3 *b);
int bool_x3_compare(const struct bool_x3 *a, const struct bool_x3 *b);
struct u32_option_x3 u32_option_x3_clone(const struct u32_option_x3 *x);
bool u32_option_x3_equal(const struct u32_option_x3 *a, const struct u32_option_x3 *b);
int u32_option_x3_compare(const struct u32_option_x3 *a, const struct u32_option_x3 *b);
struct u32_u32_list_pair u32_u32_list_pair_clone(const struct u32_u32_list_pair *x);
bool u32_u32_list_pair_equal(const struct u32_u32_list_pair *a, const struct u32_u32_list_pair *b);
int u32_u32_list_pair_compare(const struct u32_u32_list_pair *a, const struct u32_u32_list_pair *b);
struct slice_size_pair_x82 slice_size_pair_x82_clone(const struct slice_size_pair_x82 *x);
bool slice_size_pair_x82_equal(const struct slice_size_pair_x82 *a, const struct slice_size_pair_x82 *b);
int slice_size_pair_x82_compare(const struct slice_size_pair_x82 *a, const struct slice_size_pair_x82 *b);
struct u64_x512 u64_x512_clone(const struct u64_x512 *x);
bool u64_x512_equal(const struct u64_x512 *a, const struct u64_x512 *b);
int u64_x512_compare(const struct u64_x512 *a, const struct u64_x512 *b);
struct u8_list_u32_option_option_pair u8_list_u32_option_option_pair_clone(const struct u8_list_u32_option_option_pair *x);
bool u8_list_u32_option_option_pair_equal(const struct u8_list_u32_option_option_pair *a, const struct u8_list_u32_option_option_pair *b);
int u8_list_u32_option_option_pair_compare(const struct u8_list_u32_option_option_pair *a, const struct u8_list_u32_option_option_pair *b);
struct slice_size_list_map slice_size_list_map_clone(struct slice_size_list_map x);
bool slice_size_list_map_equal(struct slice_size_list_map a, struct slice_size_list_map b);
int slice_size_list_map_compare(struct slice_size_list_map a, struct slice_size_list_map b);
struct u32_slice_pair u32_slice_pair_clone(struct u32_slice_pair x);
bool u32_slice_pair_equal(struct u32_slice_pair a, struct u32_slice_pair b);
int u32_slice_pair_compare(struct u32_slice_pair a, struct u32_slice_pair b);
struct slice_size_slice_size_map_shared_pair_map slice_size_slice_size_map_shared_pair_map_clone(struct slice_size_slice_size_map_shared_pair_map x);
bool slice_size_slice_size_map_shared_pair_map_equal(struct slice_size_slice_size_map_shared_pair_map a, struct slice_size_slice_size_map_shared_pair_map b);
int slice_size_slice_size_map_shared_pair_map_compare(struct slice_size_slice_size_map_shared_pair_map a, struct slice_size_slice_size_map_shared_pair_map b);
struct size_slice_size_map_shared_pair size_slice_size_map_shared_pair_clone(struct size_slice_size_map_shared_pair x);
bool size_slice_size_map_shared_pair_equal(struct size_slice_size_map_shared_pair a, struct size_slice_size_map_shared_pair b);
int size_slice_size_map_shared_pair_compare(struct size_slice_size_map_shared_pair a, struct size_slice_size_map_shared_pair b);
struct slice_slice_slice_map_map slice_slice_slice_map_map_clone(struct slice_slice_slice_map_map x);
bool slice_slice_slice_map_map_equal(struct slice_slice_slice_map_map a, struct slice_slice_slice_map_map b);
int slice_slice_slice_map_map_compare(struct slice_slice_slice_map_map a, struct slice_slice_slice_map_map b);
struct slice_x2 slice_x2_clone(const struct slice_x2 *x);
bool slice_x2_equal(const struct slice_x2 *a, const struct slice_x2 *b);
int slice_x2_compare(const struct slice_x2 *a, const struct slice_x2 *b);
struct slice_size_map_bool_pair slice_size_map_bool_pair_clone(const struct slice_size_map_bool_pair *x);
bool slice_size_map_bool_pair_equal(const struct slice_size_map_bool_pair *a, const struct slice_size_map_bool_pair *b);
int slice_size_map_bool_pair_compare(const struct slice_size_map_bool_pair *a, const struct slice_size_map_bool_pair *b);
struct slice_slice_option_list_map slice_slice_option_list_map_clone(struct slice_slice_option_list_map x);
bool slice_slice_option_list_map_equal(struct slice_slice_option_list_map a, struct slice_slice_option_list_map b);
int slice_slice_option_list_map_compare(struct slice_slice_option_list_map a, struct slice_slice_option_list_map b);
struct slice_slice_pair_list_slice_list_pair slice_slice_pair_list_slice_list_pair_clone(const struct slice_slice_pair_list_slice_list_pair *x);
bool slice_slice_pair_list_slice_list_pair_equal(const struct slice_slice_pair_list_slice_list_pair *a, const struct slice_slice_pair_list_slice_list_pair *b);
int slice_slice_pair_list_slice_list_pair_compare(const struct slice_slice_pair_list_slice_list_pair *a, const struct slice_slice_pair_list_slice_list_pair *b);
struct size_u64_pair_u32_size_pair_map size_u64_pair_u32_size_pair_map_clone(struct size_u64_pair_u32_size_pair_map x);
bool size_u64_pair_u32_size_pair_map_equal(struct size_u64_pair_u32_size_pair_map a, struct size_u64_pair_u32_size_pair_map b);
int size_u64_pair_u32_size_pair_map_compare(struct size_u64_pair_u32_size_pair_map a, struct size_u64_pair_u32_size_pair_map b);
struct size_u64_pair size_u64_pair_clone(struct size_u64_pair x);
bool size_u64_pair_equal(struct size_u64_pair a, struct size_u64_pair b);
int size_u64_pair_compare(struct size_u64_pair a, struct size_u64_pair b);
struct slice_x99 slice_x99_clone(const struct slice_x99 *x);
bool slice_x99_equal(const struct slice_x99 *a, const struct slice_x99 *b);
int slice_x99_compare(const struct slice_x99 *a, const struct slice_x99 *b);
struct size_range_option size_range_option_clone(struct size_range_option x);
bool size_range_option_equal(struct size_range_option a, struct size_range_option b);
int size_range_option_compare(struct size_range_option a, struct size_range_option b);
struct slice_slice_slice_triple_list slice_slice_slice_triple_list_clone(struct slice_slice_slice_triple_list x);
bool slice_slice_slice_triple_list_equal(struct slice_slice_slice_triple_list a, struct slice_slice_slice_triple_list b);
int slice_slice_slice_triple_list_compare(struct slice_slice_slice_triple_list a, struct slice_slice_slice_triple_list b);
struct slice_slice_slice_triple slice_slice_slice_triple_clone(const struct slice_slice_slice_triple *x);
bool slice_slice_slice_triple_equal(const struct slice_slice_slice_triple *a, const struct slice_slice_slice_triple *b);
int slice_slice_slice_triple_compare(const struct slice_slice_slice_triple *a, const struct slice_slice_slice_triple *b);
struct slice_bool_pair_option slice_bool_pair_option_clone(struct slice_bool_pair_option x);
bool slice_bool_pair_option_equal(struct slice_bool_pair_option a, struct slice_bool_pair_option b);
int slice_bool_pair_option_compare(struct slice_bool_pair_option a, struct slice_bool_pair_option b);
struct size_slice_pair_list_list size_slice_pair_list_list_clone(struct size_slice_pair_list_list x);
bool size_slice_pair_list_list_equal(struct size_slice_pair_list_list a, struct size_slice_pair_list_list b);
int size_slice_pair_list_list_compare(struct size_slice_pair_list_list a, struct size_slice_pair_list_list b);
struct bool_bool_bool_triple bool_bool_bool_triple_clone(struct bool_bool_bool_triple x);
bool bool_bool_bool_triple_equal(struct bool_bool_bool_triple a, struct bool_bool_bool_triple b);
int bool_bool_bool_triple_compare(struct bool_bool_bool_triple a, struct bool_bool_bool_triple b);
struct slice_set_list slice_set_list_clone(struct slice_set_list x);
bool slice_set_list_equal(struct slice_set_list a, struct slice_set_list b);
int slice_set_list_compare(struct slice_set_list a, struct slice_set_list b);
struct slice_bool_pair_bool_map slice_bool_pair_bool_map_clone(struct slice_bool_pair_bool_map x);
bool slice_bool_pair_bool_map_equal(struct slice_bool_pair_bool_map a, struct slice_bool_pair_bool_map b);
int slice_bool_pair_bool_map_compare(struct slice_bool_pair_bool_map a, struct slice_bool_pair_bool_map b);
struct slice_slice_set_map slice_slice_set_map_clone(struct slice_slice_set_map x);
bool slice_slice_set_map_equal(struct slice_slice_set_map a, struct slice_slice_set_map b);
int slice_slice_set_map_compare(struct slice_slice_set_map a, struct slice_slice_set_map b);
struct slice_list_slice_list_pair slice_list_slice_list_pair_clone(const struct slice_list_slice_list_pair *x);
bool slice_list_slice_list_pair_equal(const struct slice_list_slice_list_pair *a, const struct slice_list_slice_list_pair *b);
int slice_list_slice_list_pair_compare(const struct slice_list_slice_list_pair *a, const struct slice_list_slice_list_pair *b);
struct slice_slice_slice_list_map_map slice_slice_slice_list_map_map_clone(struct slice_slice_slice_list_map_map x);
bool slice_slice_slice_list_map_map_equal(struct slice_slice_slice_list_map_map a, struct slice_slice_slice_list_map_map b);
int slice_slice_slice_list_map_map_compare(struct slice_slice_slice_list_map_map a, struct slice_slice_slice_list_map_map b);
struct size_option_list_list size_option_list_list_clone(struct size_option_list_list x);
bool size_option_list_list_equal(struct size_option_list_list a, struct size_option_list_list b);
int size_option_list_list_compare(struct size_option_list_list a, struct size_option_list_list b);
struct slice_size_map_list slice_size_map_list_clone(struct slice_size_map_list x);
bool slice_size_map_list_equal(struct slice_size_map_list a, struct slice_size_map_list b);
int slice_size_map_list_compare(struct slice_size_map_list a, struct slice_size_map_list b);
struct slice_slice_bool_triple slice_slice_bool_triple_clone(const struct slice_slice_bool_triple *x);
bool slice_slice_bool_triple_equal(const struct slice_slice_bool_triple *a, const struct slice_slice_bool_triple *b);
int slice_slice_bool_triple_compare(const struct slice_slice_bool_triple *a, const struct slice_slice_bool_triple *b);
struct slice_slice_bool_triple_option slice_slice_bool_triple_option_clone(struct slice_slice_bool_triple_option x);
bool slice_slice_bool_triple_option_equal(struct slice_slice_bool_triple_option a, struct slice_slice_bool_triple_option b);
int slice_slice_bool_triple_option_compare(struct slice_slice_bool_triple_option a, struct slice_slice_bool_triple_option b);
struct f32_option_x4 f32_option_x4_clone(const struct f32_option_x4 *x);
bool f32_option_x4_equal(const struct f32_option_x4 *a, const struct f32_option_x4 *b);
int f32_option_x4_compare(const struct f32_option_x4 *a, const struct f32_option_x4 *b);
struct slice_f32_list_pair_list slice_f32_list_pair_list_clone(struct slice_f32_list_pair_list x);
bool slice_f32_list_pair_list_equal(struct slice_f32_list_pair_list a, struct slice_f32_list_pair_list b);
int slice_f32_list_pair_list_compare(struct slice_f32_list_pair_list a, struct slice_f32_list_pair_list b);
struct slice_f32_list_pair slice_f32_list_pair_clone(const struct slice_f32_list_pair *x);
bool slice_f32_list_pair_equal(const struct slice_f32_list_pair *a, const struct slice_f32_list_pair *b);
int slice_f32_list_pair_compare(const struct slice_f32_list_pair *a, const struct slice_f32_list_pair *b);
struct f32_f32_pair_x2 f32_f32_pair_x2_clone(const struct f32_f32_pair_x2 *x);
bool f32_f32_pair_x2_equal(const struct f32_f32_pair_x2 *a, const struct f32_f32_pair_x2 *b);
int f32_f32_pair_x2_compare(const struct f32_f32_pair_x2 *a, const struct f32_f32_pair_x2 *b);
struct f32_f32_pair_x2_option f32_f32_pair_x2_option_clone(struct f32_f32_pair_x2_option x);
bool f32_f32_pair_x2_option_equal(struct f32_f32_pair_x2_option a, struct f32_f32_pair_x2_option b);
int f32_f32_pair_x2_option_compare(struct f32_f32_pair_x2_option a, struct f32_f32_pair_x2_option b);
struct u64_x5 u64_x5_clone(const struct u64_x5 *x);
bool u64_x5_equal(const struct u64_x5 *a, const struct u64_x5 *b);
int u64_x5_compare(const struct u64_x5 *a, const struct u64_x5 *b);
struct slice_option_slice_option_pair slice_option_slice_option_pair_clone(const struct slice_option_slice_option_pair *x);
bool slice_option_slice_option_pair_equal(const struct slice_option_slice_option_pair *a, const struct slice_option_slice_option_pair *b);
int slice_option_slice_option_pair_compare(const struct slice_option_slice_option_pair *a, const struct slice_option_slice_option_pair *b);
struct u32_slice_pair_option u32_slice_pair_option_clone(struct u32_slice_pair_option x);
bool u32_slice_pair_option_equal(struct u32_slice_pair_option a, struct u32_slice_pair_option b);
int u32_slice_pair_option_compare(struct u32_slice_pair_option a, struct u32_slice_pair_option b);
struct u16_x64 u16_x64_clone(const struct u16_x64 *x);
bool u16_x64_equal(const struct u16_x64 *a, const struct u16_x64 *b);
int u16_x64_compare(const struct u16_x64 *a, const struct u16_x64 *b);
struct u16_x248 u16_x248_clone(const struct u16_x248 *x);
bool u16_x248_equal(const struct u16_x248 *a, const struct u16_x248 *b);
int u16_x248_compare(const struct u16_x248 *a, const struct u16_x248 *b);
struct f32_x3_f32_pair f32_x3_f32_pair_clone(const struct f32_x3_f32_pair *x);
bool f32_x3_f32_pair_equal(const struct f32_x3_f32_pair *a, const struct f32_x3_f32_pair *b);
int f32_x3_f32_pair_compare(const struct f32_x3_f32_pair *a, const struct f32_x3_f32_pair *b);
struct f32_x3_f32_pair_option f32_x3_f32_pair_option_clone(struct f32_x3_f32_pair_option x);
bool f32_x3_f32_pair_option_equal(struct f32_x3_f32_pair_option a, struct f32_x3_f32_pair_option b);
int f32_x3_f32_pair_option_compare(struct f32_x3_f32_pair_option a, struct f32_x3_f32_pair_option b);
struct i16_x4_option i16_x4_option_clone(struct i16_x4_option x);
bool i16_x4_option_equal(struct i16_x4_option a, struct i16_x4_option b);
int i16_x4_option_compare(struct i16_x4_option a, struct i16_x4_option b);
struct u16_x4_option u16_x4_option_clone(struct u16_x4_option x);
bool u16_x4_option_equal(struct u16_x4_option a, struct u16_x4_option b);
int u16_x4_option_compare(struct u16_x4_option a, struct u16_x4_option b);
struct slice_list_slice_pair_option slice_list_slice_pair_option_clone(struct slice_list_slice_pair_option x);
bool slice_list_slice_pair_option_equal(struct slice_list_slice_pair_option a, struct slice_list_slice_pair_option b);
int slice_list_slice_pair_option_compare(struct slice_list_slice_pair_option a, struct slice_list_slice_pair_option b);
struct u32_u32_pair_x16 u32_u32_pair_x16_clone(const struct u32_u32_pair_x16 *x);
bool u32_u32_pair_x16_equal(const struct u32_u32_pair_x16 *a, const struct u32_u32_pair_x16 *b);
int u32_u32_pair_x16_compare(const struct u32_u32_pair_x16 *a, const struct u32_u32_pair_x16 *b);
struct u32_f32_pair u32_f32_pair_clone(struct u32_f32_pair x);
bool u32_f32_pair_equal(struct u32_f32_pair a, struct u32_f32_pair b);
int u32_f32_pair_compare(struct u32_f32_pair a, struct u32_f32_pair b);
struct u32_f32_pair_x8 u32_f32_pair_x8_clone(const struct u32_f32_pair_x8 *x);
bool u32_f32_pair_x8_equal(const struct u32_f32_pair_x8 *a, const struct u32_f32_pair_x8 *b);
int u32_f32_pair_x8_compare(const struct u32_f32_pair_x8 *a, const struct u32_f32_pair_x8 *b);
struct u32_f32_pair_list u32_f32_pair_list_clone(struct u32_f32_pair_list x);
bool u32_f32_pair_list_equal(struct u32_f32_pair_list a, struct u32_f32_pair_list b);
int u32_f32_pair_list_compare(struct u32_f32_pair_list a, struct u32_f32_pair_list b);
struct bool_slice_list_pair bool_slice_list_pair_clone(const struct bool_slice_list_pair *x);
bool bool_slice_list_pair_equal(const struct bool_slice_list_pair *a, const struct bool_slice_list_pair *b);
int bool_slice_list_pair_compare(const struct bool_slice_list_pair *a, const struct bool_slice_list_pair *b);
struct bool_slice_list_pair_option bool_slice_list_pair_option_clone(struct bool_slice_list_pair_option x);
bool bool_slice_list_pair_option_equal(struct bool_slice_list_pair_option a, struct bool_slice_list_pair_option b);
int bool_slice_list_pair_option_compare(struct bool_slice_list_pair_option a, struct bool_slice_list_pair_option b);
struct scalar_f32_list_pair_list scalar_f32_list_pair_list_clone(struct scalar_f32_list_pair_list x);
bool scalar_f32_list_pair_list_equal(struct scalar_f32_list_pair_list a, struct scalar_f32_list_pair_list b);
int scalar_f32_list_pair_list_compare(struct scalar_f32_list_pair_list a, struct scalar_f32_list_pair_list b);
struct scalar_f32_list_pair scalar_f32_list_pair_clone(const struct scalar_f32_list_pair *x);
bool scalar_f32_list_pair_equal(const struct scalar_f32_list_pair *a, const struct scalar_f32_list_pair *b);
int scalar_f32_list_pair_compare(const struct scalar_f32_list_pair *a, const struct scalar_f32_list_pair *b);
struct i16_x3 i16_x3_clone(const struct i16_x3 *x);
bool i16_x3_equal(const struct i16_x3 *a, const struct i16_x3 *b);
int i16_x3_compare(const struct i16_x3 *a, const struct i16_x3 *b);
struct slice_slice_pair_x5 slice_slice_pair_x5_clone(const struct slice_slice_pair_x5 *x);
bool slice_slice_pair_x5_equal(const struct slice_slice_pair_x5 *a, const struct slice_slice_pair_x5 *b);
int slice_slice_pair_x5_compare(const struct slice_slice_pair_x5 *a, const struct slice_slice_pair_x5 *b);
struct f32_x4_x5_option f32_x4_x5_option_clone(struct f32_x4_x5_option x);
bool f32_x4_x5_option_equal(struct f32_x4_x5_option a, struct f32_x4_x5_option b);
int f32_x4_x5_option_compare(struct f32_x4_x5_option a, struct f32_x4_x5_option b);
struct slice_slice_pair_x8 slice_slice_pair_x8_clone(const struct slice_slice_pair_x8 *x);
bool slice_slice_pair_x8_equal(const struct slice_slice_pair_x8 *a, const struct slice_slice_pair_x8 *b);
int slice_slice_pair_x8_compare(const struct slice_slice_pair_x8 *a, const struct slice_slice_pair_x8 *b);
struct u8_u16_bool_triple u8_u16_bool_triple_clone(struct u8_u16_bool_triple x);
bool u8_u16_bool_triple_equal(struct u8_u16_bool_triple a, struct u8_u16_bool_triple b);
int u8_u16_bool_triple_compare(struct u8_u16_bool_triple a, struct u8_u16_bool_triple b);
struct u8_u16_pair u8_u16_pair_clone(struct u8_u16_pair x);
bool u8_u16_pair_equal(struct u8_u16_pair a, struct u8_u16_pair b);
int u8_u16_pair_compare(struct u8_u16_pair a, struct u8_u16_pair b);
struct u8_u16_pair_option u8_u16_pair_option_clone(struct u8_u16_pair_option x);
bool u8_u16_pair_option_equal(struct u8_u16_pair_option a, struct u8_u16_pair_option b);
int u8_u16_pair_option_compare(struct u8_u16_pair_option a, struct u8_u16_pair_option b);
struct closure_13 closure_13_clone(struct closure_13 x);
bool closure_13_equal(struct closure_13 a, struct closure_13 b);
int closure_13_compare(struct closure_13 a, struct closure_13 b);
struct bool_slice_pair_list bool_slice_pair_list_clone(struct bool_slice_pair_list x);
bool bool_slice_pair_list_equal(struct bool_slice_pair_list a, struct bool_slice_pair_list b);
int bool_slice_pair_list_compare(struct bool_slice_pair_list a, struct bool_slice_pair_list b);
struct bool_slice_pair bool_slice_pair_clone(struct bool_slice_pair x);
bool bool_slice_pair_equal(struct bool_slice_pair a, struct bool_slice_pair b);
int bool_slice_pair_compare(struct bool_slice_pair a, struct bool_slice_pair b);
struct slice_slice_bool_triple_list slice_slice_bool_triple_list_clone(struct slice_slice_bool_triple_list x);
bool slice_slice_bool_triple_list_equal(struct slice_slice_bool_triple_list a, struct slice_slice_bool_triple_list b);
int slice_slice_bool_triple_list_compare(struct slice_slice_bool_triple_list a, struct slice_slice_bool_triple_list b);
struct u64_size_map u64_size_map_clone(struct u64_size_map x);
bool u64_size_map_equal(struct u64_size_map a, struct u64_size_map b);
int u64_size_map_compare(struct u64_size_map a, struct u64_size_map b);
struct f32_option_option f32_option_option_clone(struct f32_option_option x);
bool f32_option_option_equal(struct f32_option_option a, struct f32_option_option b);
int f32_option_option_compare(struct f32_option_option a, struct f32_option_option b);
struct f32_x2_bool_pair f32_x2_bool_pair_clone(const struct f32_x2_bool_pair *x);
bool f32_x2_bool_pair_equal(const struct f32_x2_bool_pair *a, const struct f32_x2_bool_pair *b);
int f32_x2_bool_pair_compare(const struct f32_x2_bool_pair *a, const struct f32_x2_bool_pair *b);
struct f64_x3_f64_pair_option f64_x3_f64_pair_option_clone(struct f64_x3_f64_pair_option x);
bool f64_x3_f64_pair_option_equal(struct f64_x3_f64_pair_option a, struct f64_x3_f64_pair_option b);
int f64_x3_f64_pair_option_compare(struct f64_x3_f64_pair_option a, struct f64_x3_f64_pair_option b);
struct f64_option_option f64_option_option_clone(struct f64_option_option x);
bool f64_option_option_equal(struct f64_option_option a, struct f64_option_option b);
int f64_option_option_compare(struct f64_option_option a, struct f64_option_option b);
struct bool_slice_pair_list_list bool_slice_pair_list_list_clone(struct bool_slice_pair_list_list x);
bool bool_slice_pair_list_list_equal(struct bool_slice_pair_list_list a, struct bool_slice_pair_list_list b);
int bool_slice_pair_list_list_compare(struct bool_slice_pair_list_list a, struct bool_slice_pair_list_list b);
struct bool_slice_pair_list_option bool_slice_pair_list_option_clone(struct bool_slice_pair_list_option x);
bool bool_slice_pair_list_option_equal(struct bool_slice_pair_list_option a, struct bool_slice_pair_list_option b);
int bool_slice_pair_list_option_compare(struct bool_slice_pair_list_option a, struct bool_slice_pair_list_option b);
struct bool_slice_pair_list_u16_map bool_slice_pair_list_u16_map_clone(struct bool_slice_pair_list_u16_map x);
bool bool_slice_pair_list_u16_map_equal(struct bool_slice_pair_list_u16_map a, struct bool_slice_pair_list_u16_map b);
int bool_slice_pair_list_u16_map_compare(struct bool_slice_pair_list_u16_map a, struct bool_slice_pair_list_u16_map b);
struct u32_slice_map u32_slice_map_clone(struct u32_slice_map x);
bool u32_slice_map_equal(struct u32_slice_map a, struct u32_slice_map b);
int u32_slice_map_compare(struct u32_slice_map a, struct u32_slice_map b);
struct slice_slice_slice_pair_map slice_slice_slice_pair_map_clone(struct slice_slice_slice_pair_map x);
bool slice_slice_slice_pair_map_equal(struct slice_slice_slice_pair_map a, struct slice_slice_slice_pair_map b);
int slice_slice_slice_pair_map_compare(struct slice_slice_slice_pair_map a, struct slice_slice_slice_pair_map b);
struct size_option_x2_list size_option_x2_list_clone(struct size_option_x2_list x);
bool size_option_x2_list_equal(struct size_option_x2_list a, struct size_option_x2_list b);
int size_option_x2_list_compare(struct size_option_x2_list a, struct size_option_x2_list b);
struct size_option_x2 size_option_x2_clone(const struct size_option_x2 *x);
bool size_option_x2_equal(const struct size_option_x2 *a, const struct size_option_x2 *b);
int size_option_x2_compare(const struct size_option_x2 *a, const struct size_option_x2 *b);
struct u32_list_slice_list_pair_list u32_list_slice_list_pair_list_clone(struct u32_list_slice_list_pair_list x);
bool u32_list_slice_list_pair_list_equal(struct u32_list_slice_list_pair_list a, struct u32_list_slice_list_pair_list b);
int u32_list_slice_list_pair_list_compare(struct u32_list_slice_list_pair_list a, struct u32_list_slice_list_pair_list b);
struct u32_list_slice_list_pair u32_list_slice_list_pair_clone(const struct u32_list_slice_list_pair *x);
bool u32_list_slice_list_pair_equal(const struct u32_list_slice_list_pair *a, const struct u32_list_slice_list_pair *b);
int u32_list_slice_list_pair_compare(const struct u32_list_slice_list_pair *a, const struct u32_list_slice_list_pair *b);
struct slice_x2_option_list slice_x2_option_list_clone(struct slice_x2_option_list x);
bool slice_x2_option_list_equal(struct slice_x2_option_list a, struct slice_x2_option_list b);
int slice_x2_option_list_compare(struct slice_x2_option_list a, struct slice_x2_option_list b);
struct slice_x2_option slice_x2_option_clone(struct slice_x2_option x);
bool slice_x2_option_equal(struct slice_x2_option a, struct slice_x2_option b);
int slice_x2_option_compare(struct slice_x2_option a, struct slice_x2_option b);
struct f64_f64_f64_u8_tuple f64_f64_f64_u8_tuple_clone(struct f64_f64_f64_u8_tuple x);
bool f64_f64_f64_u8_tuple_equal(struct f64_f64_f64_u8_tuple a, struct f64_f64_f64_u8_tuple b);
int f64_f64_f64_u8_tuple_compare(struct f64_f64_f64_u8_tuple a, struct f64_f64_f64_u8_tuple b);
struct f64_list_f64_pair f64_list_f64_pair_clone(const struct f64_list_f64_pair *x);
bool f64_list_f64_pair_equal(const struct f64_list_f64_pair *a, const struct f64_list_f64_pair *b);
int f64_list_f64_pair_compare(const struct f64_list_f64_pair *a, const struct f64_list_f64_pair *b);
struct f64_option_list f64_option_list_clone(struct f64_option_list x);
bool f64_option_list_equal(struct f64_option_list a, struct f64_option_list b);
int f64_option_list_compare(struct f64_option_list a, struct f64_option_list b);
struct slice_option_x3 slice_option_x3_clone(const struct slice_option_x3 *x);
bool slice_option_x3_equal(const struct slice_option_x3 *a, const struct slice_option_x3 *b);
int slice_option_x3_compare(const struct slice_option_x3 *a, const struct slice_option_x3 *b);
struct slice_size_slice_size_map_pair_map slice_size_slice_size_map_pair_map_clone(struct slice_size_slice_size_map_pair_map x);
bool slice_size_slice_size_map_pair_map_equal(struct slice_size_slice_size_map_pair_map a, struct slice_size_slice_size_map_pair_map b);
int slice_size_slice_size_map_pair_map_compare(struct slice_size_slice_size_map_pair_map a, struct slice_size_slice_size_map_pair_map b);
struct size_slice_size_map_pair size_slice_size_map_pair_clone(const struct size_slice_size_map_pair *x);
bool size_slice_size_map_pair_equal(const struct size_slice_size_map_pair *a, const struct size_slice_size_map_pair *b);
int size_slice_size_map_pair_compare(const struct size_slice_size_map_pair *a, const struct size_slice_size_map_pair *b);
struct size_size_pair_u32_list_slice_list_pair_map size_size_pair_u32_list_slice_list_pair_map_clone(struct size_size_pair_u32_list_slice_list_pair_map x);
bool size_size_pair_u32_list_slice_list_pair_map_equal(struct size_size_pair_u32_list_slice_list_pair_map a, struct size_size_pair_u32_list_slice_list_pair_map b);
int size_size_pair_u32_list_slice_list_pair_map_compare(struct size_size_pair_u32_list_slice_list_pair_map a, struct size_size_pair_u32_list_slice_list_pair_map b);
struct size_option_set_list size_option_set_list_clone(struct size_option_set_list x);
bool size_option_set_list_equal(struct size_option_set_list a, struct size_option_set_list b);
int size_option_set_list_compare(struct size_option_set_list a, struct size_option_set_list b);
struct size_option_set size_option_set_clone(struct size_option_set x);
bool size_option_set_equal(struct size_option_set a, struct size_option_set b);
int size_option_set_compare(struct size_option_set a, struct size_option_set b);
struct size_size_pair_size_option_x2_map size_size_pair_size_option_x2_map_clone(struct size_size_pair_size_option_x2_map x);
bool size_size_pair_size_option_x2_map_equal(struct size_size_pair_size_option_x2_map a, struct size_size_pair_size_option_x2_map b);
int size_size_pair_size_option_x2_map_compare(struct size_size_pair_size_option_x2_map a, struct size_size_pair_size_option_x2_map b);
struct f64_f64_f64_u8_tuple_option f64_f64_f64_u8_tuple_option_clone(struct f64_f64_f64_u8_tuple_option x);
bool f64_f64_f64_u8_tuple_option_equal(struct f64_f64_f64_u8_tuple_option a, struct f64_f64_f64_u8_tuple_option b);
int f64_f64_f64_u8_tuple_option_compare(struct f64_f64_f64_u8_tuple_option a, struct f64_f64_f64_u8_tuple_option b);
struct u8_x16 u8_x16_clone(const struct u8_x16 *x);
bool u8_x16_equal(const struct u8_x16 *a, const struct u8_x16 *b);
int u8_x16_compare(const struct u8_x16 *a, const struct u8_x16 *b);
struct u8_x64 u8_x64_clone(const struct u8_x64 *x);
bool u8_x64_equal(const struct u8_x64 *a, const struct u8_x64 *b);
int u8_x64_compare(const struct u8_x64 *a, const struct u8_x64 *b);
struct u32_x64 u32_x64_clone(const struct u32_x64 *x);
bool u32_x64_equal(const struct u32_x64 *a, const struct u32_x64 *b);
int u32_x64_compare(const struct u32_x64 *a, const struct u32_x64 *b);
struct slice_slice_option_map slice_slice_option_map_clone(struct slice_slice_option_map x);
bool slice_slice_option_map_equal(struct slice_slice_option_map a, struct slice_slice_option_map b);
int slice_slice_option_map_compare(struct slice_slice_option_map a, struct slice_slice_option_map b);
struct slice_slice_option_map_option slice_slice_option_map_option_clone(struct slice_slice_option_map_option x);
bool slice_slice_option_map_option_equal(struct slice_slice_option_map_option a, struct slice_slice_option_map_option b);
int slice_slice_option_map_option_compare(struct slice_slice_option_map_option a, struct slice_slice_option_map_option b);
struct u32_u64_u64_triple u32_u64_u64_triple_clone(struct u32_u64_u64_triple x);
bool u32_u64_u64_triple_equal(struct u32_u64_u64_triple a, struct u32_u64_u64_triple b);
int u32_u64_u64_triple_compare(struct u32_u64_u64_triple a, struct u32_u64_u64_triple b);
struct u32_u64_u64_triple_option u32_u64_u64_triple_option_clone(struct u32_u64_u64_triple_option x);
bool u32_u64_u64_triple_option_equal(struct u32_u64_u64_triple_option a, struct u32_u64_u64_triple_option b);
int u32_u64_u64_triple_option_compare(struct u32_u64_u64_triple_option a, struct u32_u64_u64_triple_option b);
struct slice_slice_list_pair_list slice_slice_list_pair_list_clone(struct slice_slice_list_pair_list x);
bool slice_slice_list_pair_list_equal(struct slice_slice_list_pair_list a, struct slice_slice_list_pair_list b);
int slice_slice_list_pair_list_compare(struct slice_slice_list_pair_list a, struct slice_slice_list_pair_list b);
struct slice_slice_list_pair slice_slice_list_pair_clone(const struct slice_slice_list_pair *x);
bool slice_slice_list_pair_equal(const struct slice_slice_list_pair *a, const struct slice_slice_list_pair *b);
int slice_slice_list_pair_compare(const struct slice_slice_list_pair *a, const struct slice_slice_list_pair *b);
struct slice_json_map slice_json_map_clone(struct slice_json_map x);
bool slice_json_map_equal(struct slice_json_map a, struct slice_json_map b);
int slice_json_map_compare(struct slice_json_map a, struct slice_json_map b);
struct slice_slice_json_map_map slice_slice_json_map_map_clone(struct slice_slice_json_map_map x);
bool slice_slice_json_map_map_equal(struct slice_slice_json_map_map a, struct slice_slice_json_map_map b);
int slice_slice_json_map_map_compare(struct slice_slice_json_map_map a, struct slice_slice_json_map_map b);
struct slice_x26 slice_x26_clone(const struct slice_x26 *x);
bool slice_x26_equal(const struct slice_x26 *a, const struct slice_x26 *b);
int slice_x26_compare(const struct slice_x26 *a, const struct slice_x26 *b);
struct json_option json_option_clone(struct json_option x);
bool json_option_equal(struct json_option a, struct json_option b);
int json_option_compare(struct json_option a, struct json_option b);
struct slice_json_mut_pair_list slice_json_mut_pair_list_clone(struct slice_json_mut_pair_list x);
bool slice_json_mut_pair_list_equal(struct slice_json_mut_pair_list a, struct slice_json_mut_pair_list b);
int slice_json_mut_pair_list_compare(struct slice_json_mut_pair_list a, struct slice_json_mut_pair_list b);
struct slice_json_mut_pair slice_json_mut_pair_clone(struct slice_json_mut_pair x);
bool slice_json_mut_pair_equal(struct slice_json_mut_pair a, struct slice_json_mut_pair b);
int slice_json_mut_pair_compare(struct slice_json_mut_pair a, struct slice_json_mut_pair b);
struct slice_json_pair slice_json_pair_clone(const struct slice_json_pair *x);
bool slice_json_pair_equal(const struct slice_json_pair *a, const struct slice_json_pair *b);
int slice_json_pair_compare(const struct slice_json_pair *a, const struct slice_json_pair *b);
struct slice_json_pair_option slice_json_pair_option_clone(struct slice_json_pair_option x);
bool slice_json_pair_option_equal(struct slice_json_pair_option a, struct slice_json_pair_option b);
int slice_json_pair_option_compare(struct slice_json_pair_option a, struct slice_json_pair_option b);
struct slice_bool_map slice_bool_map_clone(struct slice_bool_map x);
bool slice_bool_map_equal(struct slice_bool_map a, struct slice_bool_map b);
int slice_bool_map_compare(struct slice_bool_map a, struct slice_bool_map b);
struct u32_mut_list u32_mut_list_clone(struct u32_mut_list x);
bool u32_mut_list_equal(struct u32_mut_list a, struct u32_mut_list b);
int u32_mut_list_compare(struct u32_mut_list a, struct u32_mut_list b);
struct slice_x21 slice_x21_clone(const struct slice_x21 *x);
bool slice_x21_equal(const struct slice_x21 *a, const struct slice_x21 *b);
int slice_x21_compare(const struct slice_x21 *a, const struct slice_x21 *b);
struct u8_x32_option u8_x32_option_clone(struct u8_x32_option x);
bool u8_x32_option_equal(struct u8_x32_option a, struct u8_x32_option b);
int u8_x32_option_compare(struct u8_x32_option a, struct u8_x32_option b);
struct u16_bool_pair_list u16_bool_pair_list_clone(struct u16_bool_pair_list x);
bool u16_bool_pair_list_equal(struct u16_bool_pair_list a, struct u16_bool_pair_list b);
int u16_bool_pair_list_compare(struct u16_bool_pair_list a, struct u16_bool_pair_list b);
struct slice_slice_u64_i64_option_tuple_list slice_slice_u64_i64_option_tuple_list_clone(struct slice_slice_u64_i64_option_tuple_list x);
bool slice_slice_u64_i64_option_tuple_list_equal(struct slice_slice_u64_i64_option_tuple_list a, struct slice_slice_u64_i64_option_tuple_list b);
int slice_slice_u64_i64_option_tuple_list_compare(struct slice_slice_u64_i64_option_tuple_list a, struct slice_slice_u64_i64_option_tuple_list b);
struct slice_slice_u64_i64_option_tuple slice_slice_u64_i64_option_tuple_clone(const struct slice_slice_u64_i64_option_tuple *x);
bool slice_slice_u64_i64_option_tuple_equal(const struct slice_slice_u64_i64_option_tuple *a, const struct slice_slice_u64_i64_option_tuple *b);
int slice_slice_u64_i64_option_tuple_compare(const struct slice_slice_u64_i64_option_tuple *a, const struct slice_slice_u64_i64_option_tuple *b);
struct bool_bool_pair_option bool_bool_pair_option_clone(struct bool_bool_pair_option x);
bool bool_bool_pair_option_equal(struct bool_bool_pair_option a, struct bool_bool_pair_option b);
int bool_bool_pair_option_compare(struct bool_bool_pair_option a, struct bool_bool_pair_option b);
struct slice_bool_bool_triple_list slice_bool_bool_triple_list_clone(struct slice_bool_bool_triple_list x);
bool slice_bool_bool_triple_list_equal(struct slice_bool_bool_triple_list a, struct slice_bool_bool_triple_list b);
int slice_bool_bool_triple_list_compare(struct slice_bool_bool_triple_list a, struct slice_bool_bool_triple_list b);
struct slice_bool_bool_triple slice_bool_bool_triple_clone(struct slice_bool_bool_triple x);
bool slice_bool_bool_triple_equal(struct slice_bool_bool_triple a, struct slice_bool_bool_triple b);
int slice_bool_bool_triple_compare(struct slice_bool_bool_triple a, struct slice_bool_bool_triple b);
struct slice_scalar_option_pair slice_scalar_option_pair_clone(struct slice_scalar_option_pair x);
bool slice_scalar_option_pair_equal(struct slice_scalar_option_pair a, struct slice_scalar_option_pair b);
int slice_scalar_option_pair_compare(struct slice_scalar_option_pair a, struct slice_scalar_option_pair b);
struct slice_list_slice_size_pair_list_pair slice_list_slice_size_pair_list_pair_clone(const struct slice_list_slice_size_pair_list_pair *x);
bool slice_list_slice_size_pair_list_pair_equal(const struct slice_list_slice_size_pair_list_pair *a, const struct slice_list_slice_size_pair_list_pair *b);
int slice_list_slice_size_pair_list_pair_compare(const struct slice_list_slice_size_pair_list_pair *a, const struct slice_list_slice_size_pair_list_pair *b);
struct slice_list_slice_size_pair_list_pair_list slice_list_slice_size_pair_list_pair_list_clone(struct slice_list_slice_size_pair_list_pair_list x);
bool slice_list_slice_size_pair_list_pair_list_equal(struct slice_list_slice_size_pair_list_pair_list a, struct slice_list_slice_size_pair_list_pair_list b);
int slice_list_slice_size_pair_list_pair_list_compare(struct slice_list_slice_size_pair_list_pair_list a, struct slice_list_slice_size_pair_list_pair_list b);
struct u32_u32_u32_triple_option u32_u32_u32_triple_option_clone(struct u32_u32_u32_triple_option x);
bool u32_u32_u32_triple_option_equal(struct u32_u32_u32_triple_option a, struct u32_u32_u32_triple_option b);
int u32_u32_u32_triple_option_compare(struct u32_u32_u32_triple_option a, struct u32_u32_u32_triple_option b);
struct u32_u32_u32_option_triple u32_u32_u32_option_triple_clone(struct u32_u32_u32_option_triple x);
bool u32_u32_u32_option_triple_equal(struct u32_u32_u32_option_triple a, struct u32_u32_u32_option_triple b);
int u32_u32_u32_option_triple_compare(struct u32_u32_u32_option_triple a, struct u32_u32_u32_option_triple b);
struct u32_u32_u32_option_triple_option u32_u32_u32_option_triple_option_clone(struct u32_u32_u32_option_triple_option x);
bool u32_u32_u32_option_triple_option_equal(struct u32_u32_u32_option_triple_option a, struct u32_u32_u32_option_triple_option b);
int u32_u32_u32_option_triple_option_compare(struct u32_u32_u32_option_triple_option a, struct u32_u32_u32_option_triple_option b);
struct u32_list_u32_map u32_list_u32_map_clone(struct u32_list_u32_map x);
bool u32_list_u32_map_equal(struct u32_list_u32_map a, struct u32_list_u32_map b);
int u32_list_u32_map_compare(struct u32_list_u32_map a, struct u32_list_u32_map b);
struct slice_size_size_result_map slice_size_size_result_map_clone(struct slice_size_size_result_map x);
bool slice_size_size_result_map_equal(struct slice_size_size_result_map a, struct slice_size_size_result_map b);
int slice_size_size_result_map_compare(struct slice_size_size_result_map a, struct slice_size_size_result_map b);
struct size_size_result size_size_result_clone(const struct size_size_result *x);
bool size_size_result_equal(const struct size_size_result *a, const struct size_size_result *b);
int size_size_result_compare(const struct size_size_result *a, const struct size_size_result *b);
struct slice_json_list_pair_list slice_json_list_pair_list_clone(struct slice_json_list_pair_list x);
bool slice_json_list_pair_list_equal(struct slice_json_list_pair_list a, struct slice_json_list_pair_list b);
int slice_json_list_pair_list_compare(struct slice_json_list_pair_list a, struct slice_json_list_pair_list b);
struct json_list json_list_clone(struct json_list x);
bool json_list_equal(struct json_list a, struct json_list b);
int json_list_compare(struct json_list a, struct json_list b);
struct slice_json_list_pair slice_json_list_pair_clone(const struct slice_json_list_pair *x);
bool slice_json_list_pair_equal(const struct slice_json_list_pair *a, const struct slice_json_list_pair *b);
int slice_json_list_pair_compare(const struct slice_json_list_pair *a, const struct slice_json_list_pair *b);
struct u32_u8_pair_set u32_u8_pair_set_clone(struct u32_u8_pair_set x);
bool u32_u8_pair_set_equal(struct u32_u8_pair_set a, struct u32_u8_pair_set b);
int u32_u8_pair_set_compare(struct u32_u8_pair_set a, struct u32_u8_pair_set b);
struct slice_u32_u32_pair_map slice_u32_u32_pair_map_clone(struct slice_u32_u32_pair_map x);
bool slice_u32_u32_pair_map_equal(struct slice_u32_u32_pair_map a, struct slice_u32_u32_pair_map b);
int slice_u32_u32_pair_map_compare(struct slice_u32_u32_pair_map a, struct slice_u32_u32_pair_map b);
struct slice_u32_u32_pair_option_map slice_u32_u32_pair_option_map_clone(struct slice_u32_u32_pair_option_map x);
bool slice_u32_u32_pair_option_map_equal(struct slice_u32_u32_pair_option_map a, struct slice_u32_u32_pair_option_map b);
int slice_u32_u32_pair_option_map_compare(struct slice_u32_u32_pair_option_map a, struct slice_u32_u32_pair_option_map b);
struct u32_option_u32_pair u32_option_u32_pair_clone(struct u32_option_u32_pair x);
bool u32_option_u32_pair_equal(struct u32_option_u32_pair a, struct u32_option_u32_pair b);
int u32_option_u32_pair_compare(struct u32_option_u32_pair a, struct u32_option_u32_pair b);
struct u32_u32_option_u32_option_pair_pair_list u32_u32_option_u32_option_pair_pair_list_clone(struct u32_u32_option_u32_option_pair_pair_list x);
bool u32_u32_option_u32_option_pair_pair_list_equal(struct u32_u32_option_u32_option_pair_pair_list a, struct u32_u32_option_u32_option_pair_pair_list b);
int u32_u32_option_u32_option_pair_pair_list_compare(struct u32_u32_option_u32_option_pair_pair_list a, struct u32_u32_option_u32_option_pair_pair_list b);
struct u32_u32_option_u32_option_pair_pair u32_u32_option_u32_option_pair_pair_clone(struct u32_u32_option_u32_option_pair_pair x);
bool u32_u32_option_u32_option_pair_pair_equal(struct u32_u32_option_u32_option_pair_pair a, struct u32_u32_option_u32_option_pair_pair b);
int u32_u32_option_u32_option_pair_pair_compare(struct u32_u32_option_u32_option_pair_pair a, struct u32_u32_option_u32_option_pair_pair b);
struct size_u32_option_list_u32_option_triple size_u32_option_list_u32_option_triple_clone(const struct size_u32_option_list_u32_option_triple *x);
bool size_u32_option_list_u32_option_triple_equal(const struct size_u32_option_list_u32_option_triple *a, const struct size_u32_option_list_u32_option_triple *b);
int size_u32_option_list_u32_option_triple_compare(const struct size_u32_option_list_u32_option_triple *a, const struct size_u32_option_list_u32_option_triple *b);
struct slice_u32_bool_triple_list slice_u32_bool_triple_list_clone(struct slice_u32_bool_triple_list x);
bool slice_u32_bool_triple_list_equal(struct slice_u32_bool_triple_list a, struct slice_u32_bool_triple_list b);
int slice_u32_bool_triple_list_compare(struct slice_u32_bool_triple_list a, struct slice_u32_bool_triple_list b);
struct slice_u32_bool_triple slice_u32_bool_triple_clone(struct slice_u32_bool_triple x);
bool slice_u32_bool_triple_equal(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b);
int slice_u32_bool_triple_compare(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b);
struct u16_set u16_set_clone(struct u16_set x);
bool u16_set_equal(struct u16_set a, struct u16_set b);
int u16_set_compare(struct u16_set a, struct u16_set b);
struct slice_set_size_list_pair slice_set_size_list_pair_clone(const struct slice_set_size_list_pair *x);
bool slice_set_size_list_pair_equal(const struct slice_set_size_list_pair *a, const struct slice_set_size_list_pair *b);
int slice_set_size_list_pair_compare(const struct slice_set_size_list_pair *a, const struct slice_set_size_list_pair *b);
struct bool_slice_set_option_bool_triple bool_slice_set_option_bool_triple_clone(const struct bool_slice_set_option_bool_triple *x);
bool bool_slice_set_option_bool_triple_equal(const struct bool_slice_set_option_bool_triple *a, const struct bool_slice_set_option_bool_triple *b);
int bool_slice_set_option_bool_triple_compare(const struct bool_slice_set_option_bool_triple *a, const struct bool_slice_set_option_bool_triple *b);
struct slice_size_map_slice_set_pair slice_size_map_slice_set_pair_clone(const struct slice_size_map_slice_set_pair *x);
bool slice_size_map_slice_set_pair_equal(const struct slice_size_map_slice_set_pair *a, const struct slice_size_map_slice_set_pair *b);
int slice_size_map_slice_set_pair_compare(const struct slice_size_map_slice_set_pair *a, const struct slice_size_map_slice_set_pair *b);
struct slice_slice_list_pair_x3 slice_slice_list_pair_x3_clone(const struct slice_slice_list_pair_x3 *x);
bool slice_slice_list_pair_x3_equal(const struct slice_slice_list_pair_x3 *a, const struct slice_slice_list_pair_x3 *b);
int slice_slice_list_pair_x3_compare(const struct slice_slice_list_pair_x3 *a, const struct slice_slice_list_pair_x3 *b);
struct u8_u8_pair_list u8_u8_pair_list_clone(struct u8_u8_pair_list x);
bool u8_u8_pair_list_equal(struct u8_u8_pair_list a, struct u8_u8_pair_list b);
int u8_u8_pair_list_compare(struct u8_u8_pair_list a, struct u8_u8_pair_list b);
struct slice_x126 slice_x126_clone(const struct slice_x126 *x);
bool slice_x126_equal(const struct slice_x126 *a, const struct slice_x126 *b);
int slice_x126_compare(const struct slice_x126 *a, const struct slice_x126 *b);
struct slice_option_json_ref_pair slice_option_json_ref_pair_clone(struct slice_option_json_ref_pair x);
bool slice_option_json_ref_pair_equal(struct slice_option_json_ref_pair a, struct slice_option_json_ref_pair b);
int slice_option_json_ref_pair_compare(struct slice_option_json_ref_pair a, struct slice_option_json_ref_pair b);
struct slice_x47 slice_x47_clone(const struct slice_x47 *x);
bool slice_x47_equal(const struct slice_x47 *a, const struct slice_x47 *b);
int slice_x47_compare(const struct slice_x47 *a, const struct slice_x47 *b);
struct slice_bool_map_option slice_bool_map_option_clone(struct slice_bool_map_option x);
bool slice_bool_map_option_equal(struct slice_bool_map_option a, struct slice_bool_map_option b);
int slice_bool_map_option_compare(struct slice_bool_map_option a, struct slice_bool_map_option b);
struct slice_slice_list_pair_option slice_slice_list_pair_option_clone(struct slice_slice_list_pair_option x);
bool slice_slice_list_pair_option_equal(struct slice_slice_list_pair_option a, struct slice_slice_list_pair_option b);
int slice_slice_list_pair_option_compare(struct slice_slice_list_pair_option a, struct slice_slice_list_pair_option b);
struct slice_x9 slice_x9_clone(const struct slice_x9 *x);
bool slice_x9_equal(const struct slice_x9 *a, const struct slice_x9 *b);
int slice_x9_compare(const struct slice_x9 *a, const struct slice_x9 *b);
struct slice_x27 slice_x27_clone(const struct slice_x27 *x);
bool slice_x27_equal(const struct slice_x27 *a, const struct slice_x27 *b);
int slice_x27_compare(const struct slice_x27 *a, const struct slice_x27 *b);
struct slice_option_list_option slice_option_list_option_clone(struct slice_option_list_option x);
bool slice_option_list_option_equal(struct slice_option_list_option a, struct slice_option_list_option b);
int slice_option_list_option_compare(struct slice_option_list_option a, struct slice_option_list_option b);
struct size_size_slice_triple_list_scalar_option_pair size_size_slice_triple_list_scalar_option_pair_clone(const struct size_size_slice_triple_list_scalar_option_pair *x);
bool size_size_slice_triple_list_scalar_option_pair_equal(const struct size_size_slice_triple_list_scalar_option_pair *a, const struct size_size_slice_triple_list_scalar_option_pair *b);
int size_size_slice_triple_list_scalar_option_pair_compare(const struct size_size_slice_triple_list_scalar_option_pair *a, const struct size_size_slice_triple_list_scalar_option_pair *b);
struct slice_size_list_pair_list slice_size_list_pair_list_clone(struct slice_size_list_pair_list x);
bool slice_size_list_pair_list_equal(struct slice_size_list_pair_list a, struct slice_size_list_pair_list b);
int slice_size_list_pair_list_compare(struct slice_size_list_pair_list a, struct slice_size_list_pair_list b);
struct slice_size_list_pair slice_size_list_pair_clone(const struct slice_size_list_pair *x);
bool slice_size_list_pair_equal(const struct slice_size_list_pair *a, const struct slice_size_list_pair *b);
int slice_size_list_pair_compare(const struct slice_size_list_pair *a, const struct slice_size_list_pair *b);
struct f64_f64_pair_slice_result f64_f64_pair_slice_result_clone(const struct f64_f64_pair_slice_result *x);
bool f64_f64_pair_slice_result_equal(const struct f64_f64_pair_slice_result *a, const struct f64_f64_pair_slice_result *b);
int f64_f64_pair_slice_result_compare(const struct f64_f64_pair_slice_result *a, const struct f64_f64_pair_slice_result *b);
struct f64_f64_pair_slice_result_option f64_f64_pair_slice_result_option_clone(struct f64_f64_pair_slice_result_option x);
bool f64_f64_pair_slice_result_option_equal(struct f64_f64_pair_slice_result_option a, struct f64_f64_pair_slice_result_option b);
int f64_f64_pair_slice_result_option_compare(struct f64_f64_pair_slice_result_option a, struct f64_f64_pair_slice_result_option b);
struct slice_slice_slice_pair_list_pair_list slice_slice_slice_pair_list_pair_list_clone(struct slice_slice_slice_pair_list_pair_list x);
bool slice_slice_slice_pair_list_pair_list_equal(struct slice_slice_slice_pair_list_pair_list a, struct slice_slice_slice_pair_list_pair_list b);
int slice_slice_slice_pair_list_pair_list_compare(struct slice_slice_slice_pair_list_pair_list a, struct slice_slice_slice_pair_list_pair_list b);
struct slice_slice_slice_pair_list_pair slice_slice_slice_pair_list_pair_clone(const struct slice_slice_slice_pair_list_pair *x);
bool slice_slice_slice_pair_list_pair_equal(const struct slice_slice_slice_pair_list_pair *a, const struct slice_slice_slice_pair_list_pair *b);
int slice_slice_slice_pair_list_pair_compare(const struct slice_slice_slice_pair_list_pair *a, const struct slice_slice_slice_pair_list_pair *b);
struct slice_x58 slice_x58_clone(const struct slice_x58 *x);
bool slice_x58_equal(const struct slice_x58 *a, const struct slice_x58 *b);
int slice_x58_compare(const struct slice_x58 *a, const struct slice_x58 *b);
struct slice_f32_pair_list slice_f32_pair_list_clone(struct slice_f32_pair_list x);
bool slice_f32_pair_list_equal(struct slice_f32_pair_list a, struct slice_f32_pair_list b);
int slice_f32_pair_list_compare(struct slice_f32_pair_list a, struct slice_f32_pair_list b);
struct slice_f32_pair_list_option slice_f32_pair_list_option_clone(struct slice_f32_pair_list_option x);
bool slice_f32_pair_list_option_equal(struct slice_f32_pair_list_option a, struct slice_f32_pair_list_option b);
int slice_f32_pair_list_option_compare(struct slice_f32_pair_list_option a, struct slice_f32_pair_list_option b);
struct slice_f32_pair slice_f32_pair_clone(struct slice_f32_pair x);
bool slice_f32_pair_equal(struct slice_f32_pair a, struct slice_f32_pair b);
int slice_f32_pair_compare(struct slice_f32_pair a, struct slice_f32_pair b);
struct slice_slice_option_pair_list_option slice_slice_option_pair_list_option_clone(struct slice_slice_option_pair_list_option x);
bool slice_slice_option_pair_list_option_equal(struct slice_slice_option_pair_list_option a, struct slice_slice_option_pair_list_option b);
int slice_slice_option_pair_list_option_compare(struct slice_slice_option_pair_list_option a, struct slice_slice_option_pair_list_option b);
struct slice_slice_pair_list_option slice_slice_pair_list_option_clone(struct slice_slice_pair_list_option x);
bool slice_slice_pair_list_option_equal(struct slice_slice_pair_list_option a, struct slice_slice_pair_list_option b);
int slice_slice_pair_list_option_compare(struct slice_slice_pair_list_option a, struct slice_slice_pair_list_option b);
struct u16_x299 u16_x299_clone(const struct u16_x299 *x);
bool u16_x299_equal(const struct u16_x299 *a, const struct u16_x299 *b);
int u16_x299_compare(const struct u16_x299 *a, const struct u16_x299 *b);
struct slice_x24 slice_x24_clone(const struct slice_x24 *x);
bool slice_x24_equal(const struct slice_x24 *a, const struct slice_x24 *b);
int slice_x24_compare(const struct slice_x24 *a, const struct slice_x24 *b);
struct slice_x48 slice_x48_clone(const struct slice_x48 *x);
bool slice_x48_equal(const struct slice_x48 *a, const struct slice_x48 *b);
int slice_x48_compare(const struct slice_x48 *a, const struct slice_x48 *b);
struct slice_list_bool_pair slice_list_bool_pair_clone(const struct slice_list_bool_pair *x);
bool slice_list_bool_pair_equal(const struct slice_list_bool_pair *a, const struct slice_list_bool_pair *b);
int slice_list_bool_pair_compare(const struct slice_list_bool_pair *a, const struct slice_list_bool_pair *b);
struct slice_list_bool_pair_option slice_list_bool_pair_option_clone(struct slice_list_bool_pair_option x);
bool slice_list_bool_pair_option_equal(struct slice_list_bool_pair_option a, struct slice_list_bool_pair_option b);
int slice_list_bool_pair_option_compare(struct slice_list_bool_pair_option a, struct slice_list_bool_pair_option b);
struct u32_u32_u32_triple_set u32_u32_u32_triple_set_clone(struct u32_u32_u32_triple_set x);
bool u32_u32_u32_triple_set_equal(struct u32_u32_u32_triple_set a, struct u32_u32_u32_triple_set b);
int u32_u32_u32_triple_set_compare(struct u32_u32_u32_triple_set a, struct u32_u32_u32_triple_set b);
struct u64_option_list_list u64_option_list_list_clone(struct u64_option_list_list x);
bool u64_option_list_list_equal(struct u64_option_list_list a, struct u64_option_list_list b);
int u64_option_list_list_compare(struct u64_option_list_list a, struct u64_option_list_list b);
struct u32_u64_map u32_u64_map_clone(struct u32_u64_map x);
bool u32_u64_map_equal(struct u32_u64_map a, struct u32_u64_map b);
int u32_u64_map_compare(struct u32_u64_map a, struct u32_u64_map b);
struct u8_slice_pair u8_slice_pair_clone(struct u8_slice_pair x);
bool u8_slice_pair_equal(struct u8_slice_pair a, struct u8_slice_pair b);
int u8_slice_pair_compare(struct u8_slice_pair a, struct u8_slice_pair b);
struct u8_slice_pair_option u8_slice_pair_option_clone(struct u8_slice_pair_option x);
bool u8_slice_pair_option_equal(struct u8_slice_pair_option a, struct u8_slice_pair_option b);
int u8_slice_pair_option_compare(struct u8_slice_pair_option a, struct u8_slice_pair_option b);
struct size_u32_pair_option size_u32_pair_option_clone(struct size_u32_pair_option x);
bool size_u32_pair_option_equal(struct size_u32_pair_option a, struct size_u32_pair_option b);
int size_u32_pair_option_compare(struct size_u32_pair_option a, struct size_u32_pair_option b);
struct f64_f64_slice_triple f64_f64_slice_triple_clone(struct f64_f64_slice_triple x);
bool f64_f64_slice_triple_equal(struct f64_f64_slice_triple a, struct f64_f64_slice_triple b);
int f64_f64_slice_triple_compare(struct f64_f64_slice_triple a, struct f64_f64_slice_triple b);
struct f64_f64_slice_triple_option f64_f64_slice_triple_option_clone(struct f64_f64_slice_triple_option x);
bool f64_f64_slice_triple_option_equal(struct f64_f64_slice_triple_option a, struct f64_f64_slice_triple_option b);
int f64_f64_slice_triple_option_compare(struct f64_f64_slice_triple_option a, struct f64_f64_slice_triple_option b);
struct slice_u16_pair_list slice_u16_pair_list_clone(struct slice_u16_pair_list x);
bool slice_u16_pair_list_equal(struct slice_u16_pair_list a, struct slice_u16_pair_list b);
int slice_u16_pair_list_compare(struct slice_u16_pair_list a, struct slice_u16_pair_list b);
struct slice_u16_pair slice_u16_pair_clone(struct slice_u16_pair x);
bool slice_u16_pair_equal(struct slice_u16_pair a, struct slice_u16_pair b);
int slice_u16_pair_compare(struct slice_u16_pair a, struct slice_u16_pair b);
struct slice_slice_slice_bool_slice_tuple_list slice_slice_slice_bool_slice_tuple_list_clone(struct slice_slice_slice_bool_slice_tuple_list x);
bool slice_slice_slice_bool_slice_tuple_list_equal(struct slice_slice_slice_bool_slice_tuple_list a, struct slice_slice_slice_bool_slice_tuple_list b);
int slice_slice_slice_bool_slice_tuple_list_compare(struct slice_slice_slice_bool_slice_tuple_list a, struct slice_slice_slice_bool_slice_tuple_list b);
struct slice_slice_slice_bool_slice_tuple slice_slice_slice_bool_slice_tuple_clone(const struct slice_slice_slice_bool_slice_tuple *x);
bool slice_slice_slice_bool_slice_tuple_equal(const struct slice_slice_slice_bool_slice_tuple *a, const struct slice_slice_slice_bool_slice_tuple *b);
int slice_slice_slice_bool_slice_tuple_compare(const struct slice_slice_slice_bool_slice_tuple *a, const struct slice_slice_slice_bool_slice_tuple *b);
struct slice_f64_f64_pair_map slice_f64_f64_pair_map_clone(struct slice_f64_f64_pair_map x);
bool slice_f64_f64_pair_map_equal(struct slice_f64_f64_pair_map a, struct slice_f64_f64_pair_map b);
int slice_f64_f64_pair_map_compare(struct slice_f64_f64_pair_map a, struct slice_f64_f64_pair_map b);
struct slice_slice_f64_f64_pair_map_pair_list slice_slice_f64_f64_pair_map_pair_list_clone(struct slice_slice_f64_f64_pair_map_pair_list x);
bool slice_slice_f64_f64_pair_map_pair_list_equal(struct slice_slice_f64_f64_pair_map_pair_list a, struct slice_slice_f64_f64_pair_map_pair_list b);
int slice_slice_f64_f64_pair_map_pair_list_compare(struct slice_slice_f64_f64_pair_map_pair_list a, struct slice_slice_f64_f64_pair_map_pair_list b);
struct slice_slice_f64_f64_pair_map_pair slice_slice_f64_f64_pair_map_pair_clone(const struct slice_slice_f64_f64_pair_map_pair *x);
bool slice_slice_f64_f64_pair_map_pair_equal(const struct slice_slice_f64_f64_pair_map_pair *a, const struct slice_slice_f64_f64_pair_map_pair *b);
int slice_slice_f64_f64_pair_map_pair_compare(const struct slice_slice_f64_f64_pair_map_pair *a, const struct slice_slice_f64_f64_pair_map_pair *b);
struct slice_u8_pair_list slice_u8_pair_list_clone(struct slice_u8_pair_list x);
bool slice_u8_pair_list_equal(struct slice_u8_pair_list a, struct slice_u8_pair_list b);
int slice_u8_pair_list_compare(struct slice_u8_pair_list a, struct slice_u8_pair_list b);
struct slice_u8_pair slice_u8_pair_clone(struct slice_u8_pair x);
bool slice_u8_pair_equal(struct slice_u8_pair a, struct slice_u8_pair b);
int slice_u8_pair_compare(struct slice_u8_pair a, struct slice_u8_pair b);
struct u32_u32_u32_u32_tuple_set u32_u32_u32_u32_tuple_set_clone(struct u32_u32_u32_u32_tuple_set x);
bool u32_u32_u32_u32_tuple_set_equal(struct u32_u32_u32_u32_tuple_set a, struct u32_u32_u32_u32_tuple_set b);
int u32_u32_u32_u32_tuple_set_compare(struct u32_u32_u32_u32_tuple_set a, struct u32_u32_u32_u32_tuple_set b);
struct f32_f32_f32_triple f32_f32_f32_triple_clone(struct f32_f32_f32_triple x);
bool f32_f32_f32_triple_equal(struct f32_f32_f32_triple a, struct f32_f32_f32_triple b);
int f32_f32_f32_triple_compare(struct f32_f32_f32_triple a, struct f32_f32_f32_triple b);
struct f32_f32_f32_triple_option f32_f32_f32_triple_option_clone(struct f32_f32_f32_triple_option x);
bool f32_f32_f32_triple_option_equal(struct f32_f32_f32_triple_option a, struct f32_f32_f32_triple_option b);
int f32_f32_f32_triple_option_compare(struct f32_f32_f32_triple_option a, struct f32_f32_f32_triple_option b);
struct u8_x4_option u8_x4_option_clone(struct u8_x4_option x);
bool u8_x4_option_equal(struct u8_x4_option a, struct u8_x4_option b);
int u8_x4_option_compare(struct u8_x4_option a, struct u8_x4_option b);
struct slice_u32_pair_set slice_u32_pair_set_clone(struct slice_u32_pair_set x);
bool slice_u32_pair_set_equal(struct slice_u32_pair_set a, struct slice_u32_pair_set b);
int slice_u32_pair_set_compare(struct slice_u32_pair_set a, struct slice_u32_pair_set b);
struct slice_u32_u32_triple slice_u32_u32_triple_clone(struct slice_u32_u32_triple x);
bool slice_u32_u32_triple_equal(struct slice_u32_u32_triple a, struct slice_u32_u32_triple b);
int slice_u32_u32_triple_compare(struct slice_u32_u32_triple a, struct slice_u32_u32_triple b);
struct slice_u32_u32_triple_option slice_u32_u32_triple_option_clone(struct slice_u32_u32_triple_option x);
bool slice_u32_u32_triple_option_equal(struct slice_u32_u32_triple_option a, struct slice_u32_u32_triple_option b);
int slice_u32_u32_triple_option_compare(struct slice_u32_u32_triple_option a, struct slice_u32_u32_triple_option b);
struct slice_option_x2 slice_option_x2_clone(const struct slice_option_x2 *x);
bool slice_option_x2_equal(const struct slice_option_x2 *a, const struct slice_option_x2 *b);
int slice_option_x2_compare(const struct slice_option_x2 *a, const struct slice_option_x2 *b);
struct u32_u32_set_pair_list u32_u32_set_pair_list_clone(struct u32_u32_set_pair_list x);
bool u32_u32_set_pair_list_equal(struct u32_u32_set_pair_list a, struct u32_u32_set_pair_list b);
int u32_u32_set_pair_list_compare(struct u32_u32_set_pair_list a, struct u32_u32_set_pair_list b);
struct u32_u32_set_pair u32_u32_set_pair_clone(const struct u32_u32_set_pair *x);
bool u32_u32_set_pair_equal(const struct u32_u32_set_pair *a, const struct u32_u32_set_pair *b);
int u32_u32_set_pair_compare(const struct u32_u32_set_pair *a, const struct u32_u32_set_pair *b);
struct size_slice_bool_pair_map size_slice_bool_pair_map_clone(struct size_slice_bool_pair_map x);
bool size_slice_bool_pair_map_equal(struct size_slice_bool_pair_map a, struct size_slice_bool_pair_map b);
int size_slice_bool_pair_map_compare(struct size_slice_bool_pair_map a, struct size_slice_bool_pair_map b);
struct slice_option_slice_option_pair_list slice_option_slice_option_pair_list_clone(struct slice_option_slice_option_pair_list x);
bool slice_option_slice_option_pair_list_equal(struct slice_option_slice_option_pair_list a, struct slice_option_slice_option_pair_list b);
int slice_option_slice_option_pair_list_compare(struct slice_option_slice_option_pair_list a, struct slice_option_slice_option_pair_list b);
struct u32_list_list u32_list_list_clone(struct u32_list_list x);
bool u32_list_list_equal(struct u32_list_list a, struct u32_list_list b);
int u32_list_list_compare(struct u32_list_list a, struct u32_list_list b);
struct u32_set_option u32_set_option_clone(struct u32_set_option x);
bool u32_set_option_equal(struct u32_set_option a, struct u32_set_option b);
int u32_set_option_compare(struct u32_set_option a, struct u32_set_option b);
struct size_size_pair_size_list_map size_size_pair_size_list_map_clone(struct size_size_pair_size_list_map x);
bool size_size_pair_size_list_map_equal(struct size_size_pair_size_list_map a, struct size_size_pair_size_list_map b);
int size_size_pair_size_list_map_compare(struct size_size_pair_size_list_map a, struct size_size_pair_size_list_map b);
struct slice_size_x16_size_triple slice_size_x16_size_triple_clone(const struct slice_size_x16_size_triple *x);
bool slice_size_x16_size_triple_equal(const struct slice_size_x16_size_triple *a, const struct slice_size_x16_size_triple *b);
int slice_size_x16_size_triple_compare(const struct slice_size_x16_size_triple *a, const struct slice_size_x16_size_triple *b);
struct slice_size_x16_size_triple_option slice_size_x16_size_triple_option_clone(struct slice_size_x16_size_triple_option x);
bool slice_size_x16_size_triple_option_equal(struct slice_size_x16_size_triple_option a, struct slice_size_x16_size_triple_option b);
int slice_size_x16_size_triple_option_compare(struct slice_size_x16_size_triple_option a, struct slice_size_x16_size_triple_option b);
struct u64_slice_pair_option u64_slice_pair_option_clone(struct u64_slice_pair_option x);
bool u64_slice_pair_option_equal(struct u64_slice_pair_option a, struct u64_slice_pair_option b);
int u64_slice_pair_option_compare(struct u64_slice_pair_option a, struct u64_slice_pair_option b);
struct size_x2_u64_pair_list size_x2_u64_pair_list_clone(struct size_x2_u64_pair_list x);
bool size_x2_u64_pair_list_equal(struct size_x2_u64_pair_list a, struct size_x2_u64_pair_list b);
int size_x2_u64_pair_list_compare(struct size_x2_u64_pair_list a, struct size_x2_u64_pair_list b);
struct size_x2_u64_pair size_x2_u64_pair_clone(const struct size_x2_u64_pair *x);
bool size_x2_u64_pair_equal(const struct size_x2_u64_pair *a, const struct size_x2_u64_pair *b);
int size_x2_u64_pair_compare(const struct size_x2_u64_pair *a, const struct size_x2_u64_pair *b);
struct i64_i64_pair_list i64_i64_pair_list_clone(struct i64_i64_pair_list x);
bool i64_i64_pair_list_equal(struct i64_i64_pair_list a, struct i64_i64_pair_list b);
int i64_i64_pair_list_compare(struct i64_i64_pair_list a, struct i64_i64_pair_list b);
struct i64_i64_pair i64_i64_pair_clone(struct i64_i64_pair x);
bool i64_i64_pair_equal(struct i64_i64_pair a, struct i64_i64_pair b);
int i64_i64_pair_compare(struct i64_i64_pair a, struct i64_i64_pair b);
struct i32_size_pair i32_size_pair_clone(struct i32_size_pair x);
bool i32_size_pair_equal(struct i32_size_pair a, struct i32_size_pair b);
int i32_size_pair_compare(struct i32_size_pair a, struct i32_size_pair b);
struct i64_option_x2 i64_option_x2_clone(const struct i64_option_x2 *x);
bool i64_option_x2_equal(const struct i64_option_x2 *a, const struct i64_option_x2 *b);
int i64_option_x2_compare(const struct i64_option_x2 *a, const struct i64_option_x2 *b);
struct i64_x2 i64_x2_clone(const struct i64_x2 *x);
bool i64_x2_equal(const struct i64_x2 *a, const struct i64_x2 *b);
int i64_x2_compare(const struct i64_x2 *a, const struct i64_x2 *b);
struct i64_option_i64_x2_pair_i64_x2_pair_list i64_option_i64_x2_pair_i64_x2_pair_list_clone(struct i64_option_i64_x2_pair_i64_x2_pair_list x);
bool i64_option_i64_x2_pair_i64_x2_pair_list_equal(struct i64_option_i64_x2_pair_i64_x2_pair_list a, struct i64_option_i64_x2_pair_i64_x2_pair_list b);
int i64_option_i64_x2_pair_i64_x2_pair_list_compare(struct i64_option_i64_x2_pair_i64_x2_pair_list a, struct i64_option_i64_x2_pair_i64_x2_pair_list b);
struct i64_option_i64_x2_pair i64_option_i64_x2_pair_clone(const struct i64_option_i64_x2_pair *x);
bool i64_option_i64_x2_pair_equal(const struct i64_option_i64_x2_pair *a, const struct i64_option_i64_x2_pair *b);
int i64_option_i64_x2_pair_compare(const struct i64_option_i64_x2_pair *a, const struct i64_option_i64_x2_pair *b);
struct i64_option_i64_x2_pair_i64_x2_pair i64_option_i64_x2_pair_i64_x2_pair_clone(const struct i64_option_i64_x2_pair_i64_x2_pair *x);
bool i64_option_i64_x2_pair_i64_x2_pair_equal(const struct i64_option_i64_x2_pair_i64_x2_pair *a, const struct i64_option_i64_x2_pair_i64_x2_pair *b);
int i64_option_i64_x2_pair_i64_x2_pair_compare(const struct i64_option_i64_x2_pair_i64_x2_pair *a, const struct i64_option_i64_x2_pair_i64_x2_pair *b);
struct u128_size_u64_triple u128_size_u64_triple_clone(struct u128_size_u64_triple x);
bool u128_size_u64_triple_equal(struct u128_size_u64_triple a, struct u128_size_u64_triple b);
int u128_size_u64_triple_compare(struct u128_size_u64_triple a, struct u128_size_u64_triple b);
struct u128_size_u64_triple_option u128_size_u64_triple_option_clone(struct u128_size_u64_triple_option x);
bool u128_size_u64_triple_option_equal(struct u128_size_u64_triple_option a, struct u128_size_u64_triple_option b);
int u128_size_u64_triple_option_compare(struct u128_size_u64_triple_option a, struct u128_size_u64_triple_option b);
struct i128_i32_pair i128_i32_pair_clone(struct i128_i32_pair x);
bool i128_i32_pair_equal(struct i128_i32_pair a, struct i128_i32_pair b);
int i128_i32_pair_compare(struct i128_i32_pair a, struct i128_i32_pair b);
struct u8_bool_pair u8_bool_pair_clone(struct u8_bool_pair x);
bool u8_bool_pair_equal(struct u8_bool_pair a, struct u8_bool_pair b);
int u8_bool_pair_compare(struct u8_bool_pair a, struct u8_bool_pair b);
struct u8_bool_pair_option u8_bool_pair_option_clone(struct u8_bool_pair_option x);
bool u8_bool_pair_option_equal(struct u8_bool_pair_option a, struct u8_bool_pair_option b);
int u8_bool_pair_option_compare(struct u8_bool_pair_option a, struct u8_bool_pair_option b);
struct u16_bool_pair_option u16_bool_pair_option_clone(struct u16_bool_pair_option x);
bool u16_bool_pair_option_equal(struct u16_bool_pair_option a, struct u16_bool_pair_option b);
int u16_bool_pair_option_compare(struct u16_bool_pair_option a, struct u16_bool_pair_option b);
struct size_size_size_size_tuple size_size_size_size_tuple_clone(struct size_size_size_size_tuple x);
bool size_size_size_size_tuple_equal(struct size_size_size_size_tuple a, struct size_size_size_size_tuple b);
int size_size_size_size_tuple_compare(struct size_size_size_size_tuple a, struct size_size_size_size_tuple b);
struct size_size_pair_set size_size_pair_set_clone(struct size_size_pair_set x);
bool size_size_pair_set_equal(struct size_size_pair_set a, struct size_size_pair_set b);
int size_size_pair_set_compare(struct size_size_pair_set a, struct size_size_pair_set b);
struct size_u64_u64_triple size_u64_u64_triple_clone(struct size_u64_u64_triple x);
bool size_u64_u64_triple_equal(struct size_u64_u64_triple a, struct size_u64_u64_triple b);
int size_u64_u64_triple_compare(struct size_u64_u64_triple a, struct size_u64_u64_triple b);
struct u32_u128_u32_triple u32_u128_u32_triple_clone(struct u32_u128_u32_triple x);
bool u32_u128_u32_triple_equal(struct u32_u128_u32_triple a, struct u32_u128_u32_triple b);
int u32_u128_u32_triple_compare(struct u32_u128_u32_triple a, struct u32_u128_u32_triple b);
struct u64_u64_pair_option u64_u64_pair_option_clone(struct u64_u64_pair_option x);
bool u64_u64_pair_option_equal(struct u64_u64_pair_option a, struct u64_u64_pair_option b);
int u64_u64_pair_option_compare(struct u64_u64_pair_option a, struct u64_u64_pair_option b);
struct u32_x6 u32_x6_clone(const struct u32_x6 *x);
bool u32_x6_equal(const struct u32_x6 *a, const struct u32_x6 *b);
int u32_x6_compare(const struct u32_x6 *a, const struct u32_x6 *b);
struct u8_x816 u8_x816_clone(const struct u8_x816 *x);
bool u8_x816_equal(const struct u8_x816 *a, const struct u8_x816 *b);
int u8_x816_compare(const struct u8_x816 *a, const struct u8_x816 *b);
struct u8_x3240 u8_x3240_clone(const struct u8_x3240 *x);
bool u8_x3240_equal(const struct u8_x3240 *a, const struct u8_x3240 *b);
int u8_x3240_compare(const struct u8_x3240 *a, const struct u8_x3240 *b);
struct u32_x303 u32_x303_clone(const struct u32_x303 *x);
bool u32_x303_equal(const struct u32_x303 *a, const struct u32_x303 *b);
int u32_x303_compare(const struct u32_x303 *a, const struct u32_x303 *b);
struct u8_x694 u8_x694_clone(const struct u8_x694 *x);
bool u8_x694_equal(const struct u8_x694 *a, const struct u8_x694 *b);
int u8_x694_compare(const struct u8_x694 *a, const struct u8_x694 *b);
struct u8_x544 u8_x544_clone(const struct u8_x544 *x);
bool u8_x544_equal(const struct u8_x544 *a, const struct u8_x544 *b);
int u8_x544_compare(const struct u8_x544 *a, const struct u8_x544 *b);
struct u8_x528 u8_x528_clone(const struct u8_x528 *x);
bool u8_x528_equal(const struct u8_x528 *a, const struct u8_x528 *b);
int u8_x528_compare(const struct u8_x528 *a, const struct u8_x528 *b);
struct u32_x62 u32_x62_clone(const struct u32_x62 *x);
bool u32_x62_equal(const struct u32_x62 *a, const struct u32_x62 *b);
int u32_x62_compare(const struct u32_x62 *a, const struct u32_x62 *b);
struct u8_x366 u8_x366_clone(const struct u8_x366 *x);
bool u8_x366_equal(const struct u8_x366 *a, const struct u8_x366 *b);
int u8_x366_compare(const struct u8_x366 *a, const struct u8_x366 *b);
struct i32_x46 i32_x46_clone(const struct i32_x46 *x);
bool i32_x46_equal(const struct i32_x46 *a, const struct i32_x46 *b);
int i32_x46_compare(const struct i32_x46 *a, const struct i32_x46 *b);
struct u8_x102 u8_x102_clone(const struct u8_x102 *x);
bool u8_x102_equal(const struct u8_x102 *a, const struct u8_x102 *b);
int u8_x102_compare(const struct u8_x102 *a, const struct u8_x102 *b);
struct u8_x240 u8_x240_clone(const struct u8_x240 *x);
bool u8_x240_equal(const struct u8_x240 *a, const struct u8_x240 *b);
int u8_x240_compare(const struct u8_x240 *a, const struct u8_x240 *b);
struct u8_x400 u8_x400_clone(const struct u8_x400 *x);
bool u8_x400_equal(const struct u8_x400 *a, const struct u8_x400 *b);
int u8_x400_compare(const struct u8_x400 *a, const struct u8_x400 *b);
struct u8_x1904 u8_x1904_clone(const struct u8_x1904 *x);
bool u8_x1904_equal(const struct u8_x1904 *a, const struct u8_x1904 *b);
int u8_x1904_compare(const struct u8_x1904 *a, const struct u8_x1904 *b);
struct u8_x3708 u8_x3708_clone(const struct u8_x3708 *x);
bool u8_x3708_equal(const struct u8_x3708 *a, const struct u8_x3708 *b);
int u8_x3708_compare(const struct u8_x3708 *a, const struct u8_x3708 *b);
struct u32_x448 u32_x448_clone(const struct u32_x448 *x);
bool u32_x448_equal(const struct u32_x448 *a, const struct u32_x448 *b);
int u32_x448_compare(const struct u32_x448 *a, const struct u32_x448 *b);
struct u8_x1887 u8_x1887_clone(const struct u8_x1887 *x);
bool u8_x1887_equal(const struct u8_x1887 *a, const struct u8_x1887 *b);
int u8_x1887_compare(const struct u8_x1887 *a, const struct u8_x1887 *b);
struct u8_x4280 u8_x4280_clone(const struct u8_x4280 *x);
bool u8_x4280_equal(const struct u8_x4280 *a, const struct u8_x4280 *b);
int u8_x4280_compare(const struct u8_x4280 *a, const struct u8_x4280 *b);
struct u32_x632 u32_x632_clone(const struct u32_x632 *x);
bool u32_x632_equal(const struct u32_x632 *a, const struct u32_x632 *b);
int u32_x632_compare(const struct u32_x632 *a, const struct u32_x632 *b);
struct u8_x1989 u8_x1989_clone(const struct u8_x1989 *x);
bool u8_x1989_equal(const struct u8_x1989 *a, const struct u8_x1989 *b);
int u8_x1989_compare(const struct u8_x1989 *a, const struct u8_x1989 *b);
struct u8_x680 u8_x680_clone(const struct u8_x680 *x);
bool u8_x680_equal(const struct u8_x680 *a, const struct u8_x680 *b);
int u8_x680_compare(const struct u8_x680 *a, const struct u8_x680 *b);
struct u8_x896 u8_x896_clone(const struct u8_x896 *x);
bool u8_x896_equal(const struct u8_x896 *a, const struct u8_x896 *b);
int u8_x896_compare(const struct u8_x896 *a, const struct u8_x896 *b);
struct u8_x1692 u8_x1692_clone(const struct u8_x1692 *x);
bool u8_x1692_equal(const struct u8_x1692 *a, const struct u8_x1692 *b);
int u8_x1692_compare(const struct u8_x1692 *a, const struct u8_x1692 *b);
struct u8_x4440 u8_x4440_clone(const struct u8_x4440 *x);
bool u8_x4440_equal(const struct u8_x4440 *a, const struct u8_x4440 *b);
int u8_x4440_compare(const struct u8_x4440 *a, const struct u8_x4440 *b);
struct u32_x714 u32_x714_clone(const struct u32_x714 *x);
bool u32_x714_equal(const struct u32_x714 *a, const struct u32_x714 *b);
int u32_x714_compare(const struct u32_x714 *a, const struct u32_x714 *b);
struct u8_x1877 u8_x1877_clone(const struct u8_x1877 *x);
bool u8_x1877_equal(const struct u8_x1877 *a, const struct u8_x1877 *b);
int u8_x1877_compare(const struct u8_x1877 *a, const struct u8_x1877 *b);
struct u8_x1288 u8_x1288_clone(const struct u8_x1288 *x);
bool u8_x1288_equal(const struct u8_x1288 *a, const struct u8_x1288 *b);
int u8_x1288_compare(const struct u8_x1288 *a, const struct u8_x1288 *b);
struct u32_x91 u32_x91_clone(const struct u32_x91 *x);
bool u32_x91_equal(const struct u32_x91 *a, const struct u32_x91 *b);
int u32_x91_compare(const struct u32_x91 *a, const struct u32_x91 *b);
struct u8_x285 u8_x285_clone(const struct u8_x285 *x);
bool u8_x285_equal(const struct u8_x285 *a, const struct u8_x285 *b);
int u8_x285_compare(const struct u8_x285 *a, const struct u8_x285 *b);
struct u16_x121 u16_x121_clone(const struct u16_x121 *x);
bool u16_x121_equal(const struct u16_x121 *a, const struct u16_x121 *b);
int u16_x121_compare(const struct u16_x121 *a, const struct u16_x121 *b);
struct scalar_x63 scalar_x63_clone(const struct scalar_x63 *x);
bool scalar_x63_equal(const struct scalar_x63 *a, const struct scalar_x63 *b);
int scalar_x63_compare(const struct scalar_x63 *a, const struct scalar_x63 *b);
struct u8_x63 u8_x63_clone(const struct u8_x63 *x);
bool u8_x63_equal(const struct u8_x63 *a, const struct u8_x63 *b);
int u8_x63_compare(const struct u8_x63 *a, const struct u8_x63 *b);
struct bool_x5 bool_x5_clone(const struct bool_x5 *x);
bool bool_x5_equal(const struct bool_x5 *a, const struct bool_x5 *b);
int bool_x5_compare(const struct bool_x5 *a, const struct bool_x5 *b);
struct size_size_range_pair size_size_range_pair_clone(struct size_size_range_pair x);
bool size_size_range_pair_equal(struct size_size_range_pair a, struct size_size_range_pair b);
int size_size_range_pair_compare(struct size_size_range_pair a, struct size_size_range_pair b);
struct size_range_f64_pair size_range_f64_pair_clone(struct size_range_f64_pair x);
bool size_range_f64_pair_equal(struct size_range_f64_pair a, struct size_range_f64_pair b);
int size_range_f64_pair_compare(struct size_range_f64_pair a, struct size_range_f64_pair b);
struct size_range_f64_pair_option size_range_f64_pair_option_clone(struct size_range_f64_pair_option x);
bool size_range_f64_pair_option_equal(struct size_range_f64_pair_option a, struct size_range_f64_pair_option b);
int size_range_f64_pair_option_compare(struct size_range_f64_pair_option a, struct size_range_f64_pair_option b);
struct size_size_pair_list_option size_size_pair_list_option_clone(struct size_size_pair_list_option x);
bool size_size_pair_list_option_equal(struct size_size_pair_list_option a, struct size_size_pair_list_option b);
int size_size_pair_list_option_compare(struct size_size_pair_list_option a, struct size_size_pair_list_option b);
struct bool_list_option_x2 bool_list_option_x2_clone(const struct bool_list_option_x2 *x);
bool bool_list_option_x2_equal(const struct bool_list_option_x2 *a, const struct bool_list_option_x2 *b);
int bool_list_option_x2_compare(const struct bool_list_option_x2 *a, const struct bool_list_option_x2 *b);
struct bool_list_x2 bool_list_x2_clone(const struct bool_list_x2 *x);
bool bool_list_x2_equal(const struct bool_list_x2 *a, const struct bool_list_x2 *b);
int bool_list_x2_compare(const struct bool_list_x2 *a, const struct bool_list_x2 *b);
struct size_u8_pair size_u8_pair_clone(struct size_u8_pair x);
bool size_u8_pair_equal(struct size_u8_pair a, struct size_u8_pair b);
int size_u8_pair_compare(struct size_u8_pair a, struct size_u8_pair b);
struct size_u8_pair_option size_u8_pair_option_clone(struct size_u8_pair_option x);
bool size_u8_pair_option_equal(struct size_u8_pair_option a, struct size_u8_pair_option b);
int size_u8_pair_option_compare(struct size_u8_pair_option a, struct size_u8_pair_option b);
struct size_x8 size_x8_clone(const struct size_x8 *x);
bool size_x8_equal(const struct size_x8 *a, const struct size_x8 *b);
int size_x8_compare(const struct size_x8 *a, const struct size_x8 *b);
struct scalar_size_size_option_triple_list_list scalar_size_size_option_triple_list_list_clone(struct scalar_size_size_option_triple_list_list x);
bool scalar_size_size_option_triple_list_list_equal(struct scalar_size_size_option_triple_list_list a, struct scalar_size_size_option_triple_list_list b);
int scalar_size_size_option_triple_list_list_compare(struct scalar_size_size_option_triple_list_list a, struct scalar_size_size_option_triple_list_list b);
struct scalar_size_size_option_triple_list scalar_size_size_option_triple_list_clone(struct scalar_size_size_option_triple_list x);
bool scalar_size_size_option_triple_list_equal(struct scalar_size_size_option_triple_list a, struct scalar_size_size_option_triple_list b);
int scalar_size_size_option_triple_list_compare(struct scalar_size_size_option_triple_list a, struct scalar_size_size_option_triple_list b);
struct scalar_size_size_option_triple scalar_size_size_option_triple_clone(struct scalar_size_size_option_triple x);
bool scalar_size_size_option_triple_equal(struct scalar_size_size_option_triple a, struct scalar_size_size_option_triple b);
int scalar_size_size_option_triple_compare(struct scalar_size_size_option_triple a, struct scalar_size_size_option_triple b);
struct scalar_size_map scalar_size_map_clone(struct scalar_size_map x);
bool scalar_size_map_equal(struct scalar_size_map a, struct scalar_size_map b);
int scalar_size_map_compare(struct scalar_size_map a, struct scalar_size_map b);
struct size_size_pair_list_list size_size_pair_list_list_clone(struct size_size_pair_list_list x);
bool size_size_pair_list_list_equal(struct size_size_pair_list_list a, struct size_size_pair_list_list b);
int size_size_pair_list_list_compare(struct size_size_pair_list_list a, struct size_size_pair_list_list b);
struct scalar_size_size_option_triple_option scalar_size_size_option_triple_option_clone(struct scalar_size_size_option_triple_option x);
bool scalar_size_size_option_triple_option_equal(struct scalar_size_size_option_triple_option a, struct scalar_size_size_option_triple_option b);
int scalar_size_size_option_triple_option_compare(struct scalar_size_size_option_triple_option a, struct scalar_size_size_option_triple_option b);
struct i32_list i32_list_clone(struct i32_list x);
bool i32_list_equal(struct i32_list a, struct i32_list b);
int i32_list_compare(struct i32_list a, struct i32_list b);
struct size_x2_x2 size_x2_x2_clone(const struct size_x2_x2 *x);
bool size_x2_x2_equal(const struct size_x2_x2 *a, const struct size_x2_x2 *b);
int size_x2_x2_compare(const struct size_x2_x2 *a, const struct size_x2_x2 *b);
struct i64_option_i64_pair i64_option_i64_pair_clone(struct i64_option_i64_pair x);
bool i64_option_i64_pair_equal(struct i64_option_i64_pair a, struct i64_option_i64_pair b);
int i64_option_i64_pair_compare(struct i64_option_i64_pair a, struct i64_option_i64_pair b);
struct size_x2_u64_map size_x2_u64_map_clone(struct size_x2_u64_map x);
bool size_x2_u64_map_equal(struct size_x2_u64_map a, struct size_x2_u64_map b);
int size_x2_u64_map_compare(struct size_x2_u64_map a, struct size_x2_u64_map b);
struct i64_i64_map i64_i64_map_clone(struct i64_i64_map x);
bool i64_i64_map_equal(struct i64_i64_map a, struct i64_i64_map b);
int i64_i64_map_compare(struct i64_i64_map a, struct i64_i64_map b);
struct i64_option_i64_x2_pair_i64_x2_map i64_option_i64_x2_pair_i64_x2_map_clone(struct i64_option_i64_x2_pair_i64_x2_map x);
bool i64_option_i64_x2_pair_i64_x2_map_equal(struct i64_option_i64_x2_pair_i64_x2_map a, struct i64_option_i64_x2_pair_i64_x2_map b);
int i64_option_i64_x2_pair_i64_x2_map_compare(struct i64_option_i64_x2_pair_i64_x2_map a, struct i64_option_i64_x2_pair_i64_x2_map b);
struct size_option_x32 size_option_x32_clone(const struct size_option_x32 *x);
bool size_option_x32_equal(const struct size_option_x32 *a, const struct size_option_x32 *b);
int size_option_x32_compare(const struct size_option_x32 *a, const struct size_option_x32 *b);
struct size_size_option_x32_pair size_size_option_x32_pair_clone(const struct size_size_option_x32_pair *x);
bool size_size_option_x32_pair_equal(const struct size_size_option_x32_pair *a, const struct size_size_option_x32_pair *b);
int size_size_option_x32_pair_compare(const struct size_size_option_x32_pair *a, const struct size_size_option_x32_pair *b);
struct size_size_option_x32_pair_option size_size_option_x32_pair_option_clone(struct size_size_option_x32_pair_option x);
bool size_size_option_x32_pair_option_equal(struct size_size_option_x32_pair_option a, struct size_size_option_x32_pair_option b);
int size_size_option_x32_pair_option_compare(struct size_size_option_x32_pair_option a, struct size_size_option_x32_pair_option b);
struct i64_i64_map_option i64_i64_map_option_clone(struct i64_i64_map_option x);
bool i64_i64_map_option_equal(struct i64_i64_map_option a, struct i64_i64_map_option b);
int i64_i64_map_option_compare(struct i64_i64_map_option a, struct i64_i64_map_option b);
struct i64_i64_map_option_x2 i64_i64_map_option_x2_clone(const struct i64_i64_map_option_x2 *x);
bool i64_i64_map_option_x2_equal(const struct i64_i64_map_option_x2 *a, const struct i64_i64_map_option_x2 *b);
int i64_i64_map_option_x2_compare(const struct i64_i64_map_option_x2 *a, const struct i64_i64_map_option_x2 *b);
struct bool_size_pair bool_size_pair_clone(struct bool_size_pair x);
bool bool_size_pair_equal(struct bool_size_pair a, struct bool_size_pair b);
int bool_size_pair_compare(struct bool_size_pair a, struct bool_size_pair b);
struct bool_x2_list bool_x2_list_clone(struct bool_x2_list x);
bool bool_x2_list_equal(struct bool_x2_list a, struct bool_x2_list b);
int bool_x2_list_compare(struct bool_x2_list a, struct bool_x2_list b);
struct bool_x2_list_option bool_x2_list_option_clone(struct bool_x2_list_option x);
bool bool_x2_list_option_equal(struct bool_x2_list_option a, struct bool_x2_list_option b);
int bool_x2_list_option_compare(struct bool_x2_list_option a, struct bool_x2_list_option b);
struct i64_range i64_range_clone(struct i64_range x);
bool i64_range_equal(struct i64_range a, struct i64_range b);
int i64_range_compare(struct i64_range a, struct i64_range b);
struct i64_range_option i64_range_option_clone(struct i64_range_option x);
bool i64_range_option_equal(struct i64_range_option a, struct i64_range_option b);
int i64_range_option_compare(struct i64_range_option a, struct i64_range_option b);
struct size_range_i64_pair_list size_range_i64_pair_list_clone(struct size_range_i64_pair_list x);
bool size_range_i64_pair_list_equal(struct size_range_i64_pair_list a, struct size_range_i64_pair_list b);
int size_range_i64_pair_list_compare(struct size_range_i64_pair_list a, struct size_range_i64_pair_list b);
struct size_range_i64_pair size_range_i64_pair_clone(struct size_range_i64_pair x);
bool size_range_i64_pair_equal(struct size_range_i64_pair a, struct size_range_i64_pair b);
int size_range_i64_pair_compare(struct size_range_i64_pair a, struct size_range_i64_pair b);
struct size_i64_map size_i64_map_clone(struct size_i64_map x);
bool size_i64_map_equal(struct size_i64_map a, struct size_i64_map b);
int size_i64_map_compare(struct size_i64_map a, struct size_i64_map b);
struct size_i64_map_x2 size_i64_map_x2_clone(const struct size_i64_map_x2 *x);
bool size_i64_map_x2_equal(const struct size_i64_map_x2 *a, const struct size_i64_map_x2 *b);
int size_i64_map_x2_compare(const struct size_i64_map_x2 *a, const struct size_i64_map_x2 *b);
struct size_i64_map_x2_x2 size_i64_map_x2_x2_clone(const struct size_i64_map_x2_x2 *x);
bool size_i64_map_x2_x2_equal(const struct size_i64_map_x2_x2 *a, const struct size_i64_map_x2_x2 *b);
int size_i64_map_x2_x2_compare(const struct size_i64_map_x2_x2 *a, const struct size_i64_map_x2_x2 *b);
struct index_test_list index_test_list_clone(struct index_test_list x);
bool index_test_list_equal(struct index_test_list a, struct index_test_list b);
int index_test_list_compare(struct index_test_list a, struct index_test_list b);
struct index_test index_test_clone(struct index_test x);
bool index_test_equal(struct index_test a, struct index_test b);
int index_test_compare(struct index_test a, struct index_test b);
struct size_option_size_pair size_option_size_pair_clone(struct size_option_size_pair x);
bool size_option_size_pair_equal(struct size_option_size_pair a, struct size_option_size_pair b);
int size_option_size_pair_compare(struct size_option_size_pair a, struct size_option_size_pair b);
struct size_option_size_pair_option size_option_size_pair_option_clone(struct size_option_size_pair_option x);
bool size_option_size_pair_option_equal(struct size_option_size_pair_option a, struct size_option_size_pair_option b);
int size_option_size_pair_option_compare(struct size_option_size_pair_option a, struct size_option_size_pair_option b);
struct size_i64_pair size_i64_pair_clone(struct size_i64_pair x);
bool size_i64_pair_equal(struct size_i64_pair a, struct size_i64_pair b);
int size_i64_pair_compare(struct size_i64_pair a, struct size_i64_pair b);
struct size_i64_pair_option size_i64_pair_option_clone(struct size_i64_pair_option x);
bool size_i64_pair_option_equal(struct size_i64_pair_option a, struct size_i64_pair_option b);
int size_i64_pair_option_compare(struct size_i64_pair_option a, struct size_i64_pair_option b);
struct size_size_size_triple_option size_size_size_triple_option_clone(struct size_size_size_triple_option x);
bool size_size_size_triple_option_equal(struct size_size_size_triple_option a, struct size_size_size_triple_option b);
int size_size_size_triple_option_compare(struct size_size_size_triple_option a, struct size_size_size_triple_option b);
struct u32_list_u32_list_pair u32_list_u32_list_pair_clone(const struct u32_list_u32_list_pair *x);
bool u32_list_u32_list_pair_equal(const struct u32_list_u32_list_pair *a, const struct u32_list_u32_list_pair *b);
int u32_list_u32_list_pair_compare(const struct u32_list_u32_list_pair *a, const struct u32_list_u32_list_pair *b);
struct size_x3 size_x3_clone(const struct size_x3 *x);
bool size_x3_equal(const struct size_x3 *a, const struct size_x3 *b);
int size_x3_compare(const struct size_x3 *a, const struct size_x3 *b);
struct u32_size_pair_list u32_size_pair_list_clone(struct u32_size_pair_list x);
bool u32_size_pair_list_equal(struct u32_size_pair_list a, struct u32_size_pair_list b);
int u32_size_pair_list_compare(struct u32_size_pair_list a, struct u32_size_pair_list b);
struct u32_size_pair_list_option u32_size_pair_list_option_clone(struct u32_size_pair_list_option x);
bool u32_size_pair_list_option_equal(struct u32_size_pair_list_option a, struct u32_size_pair_list_option b);
int u32_size_pair_list_option_compare(struct u32_size_pair_list_option a, struct u32_size_pair_list_option b);
struct u32_u32_u32_triple_list u32_u32_u32_triple_list_clone(struct u32_u32_u32_triple_list x);
bool u32_u32_u32_triple_list_equal(struct u32_u32_u32_triple_list a, struct u32_u32_u32_triple_list b);
int u32_u32_u32_triple_list_compare(struct u32_u32_u32_triple_list a, struct u32_u32_u32_triple_list b);
struct u32_f64_x2_map u32_f64_x2_map_clone(struct u32_f64_x2_map x);
bool u32_f64_x2_map_equal(struct u32_f64_x2_map a, struct u32_f64_x2_map b);
int u32_f64_x2_map_compare(struct u32_f64_x2_map a, struct u32_f64_x2_map b);
struct u32_u32_pair_x1 u32_u32_pair_x1_clone(const struct u32_u32_pair_x1 *x);
bool u32_u32_pair_x1_equal(const struct u32_u32_pair_x1 *a, const struct u32_u32_pair_x1 *b);
int u32_u32_pair_x1_compare(const struct u32_u32_pair_x1 *a, const struct u32_u32_pair_x1 *b);
struct u32_u32_option_map u32_u32_option_map_clone(struct u32_u32_option_map x);
bool u32_u32_option_map_equal(struct u32_u32_option_map a, struct u32_u32_option_map b);
int u32_u32_option_map_compare(struct u32_u32_option_map a, struct u32_u32_option_map b);
struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_clone(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple x);
bool u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_equal(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple a, struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple b);
int u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_compare(struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple a, struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple b);
struct unit_slice_result unit_slice_result_clone(const struct unit_slice_result *x);
bool unit_slice_result_equal(const struct unit_slice_result *a, const struct unit_slice_result *b);
int unit_slice_result_compare(const struct unit_slice_result *a, const struct unit_slice_result *b);
struct slice_option_x2_option slice_option_x2_option_clone(struct slice_option_x2_option x);
bool slice_option_x2_option_equal(struct slice_option_x2_option a, struct slice_option_x2_option b);
int slice_option_x2_option_compare(struct slice_option_x2_option a, struct slice_option_x2_option b);
struct size_u32_u64_triple_list size_u32_u64_triple_list_clone(struct size_u32_u64_triple_list x);
bool size_u32_u64_triple_list_equal(struct size_u32_u64_triple_list a, struct size_u32_u64_triple_list b);
int size_u32_u64_triple_list_compare(struct size_u32_u64_triple_list a, struct size_u32_u64_triple_list b);
struct size_u32_u64_triple size_u32_u64_triple_clone(struct size_u32_u64_triple x);
bool size_u32_u64_triple_equal(struct size_u32_u64_triple a, struct size_u32_u64_triple b);
int size_u32_u64_triple_compare(struct size_u32_u64_triple a, struct size_u32_u64_triple b);
struct u32_u64_u32_pair_option_map u32_u64_u32_pair_option_map_clone(struct u32_u64_u32_pair_option_map x);
bool u32_u64_u32_pair_option_map_equal(struct u32_u64_u32_pair_option_map a, struct u32_u64_u32_pair_option_map b);
int u32_u64_u32_pair_option_map_compare(struct u32_u64_u32_pair_option_map a, struct u32_u64_u32_pair_option_map b);
struct u32_bool_pair_list u32_bool_pair_list_clone(struct u32_bool_pair_list x);
bool u32_bool_pair_list_equal(struct u32_bool_pair_list a, struct u32_bool_pair_list b);
int u32_bool_pair_list_compare(struct u32_bool_pair_list a, struct u32_bool_pair_list b);
struct size_size_size_size_tuple_list size_size_size_size_tuple_list_clone(struct size_size_size_size_tuple_list x);
bool size_size_size_size_tuple_list_equal(struct size_size_size_size_tuple_list a, struct size_size_size_size_tuple_list b);
int size_size_size_size_tuple_list_compare(struct size_size_size_size_tuple_list a, struct size_size_size_size_tuple_list b);
struct u64_size_pair_x16 u64_size_pair_x16_clone(const struct u64_size_pair_x16 *x);
bool u64_size_pair_x16_equal(const struct u64_size_pair_x16 *a, const struct u64_size_pair_x16 *b);
int u64_size_pair_x16_compare(const struct u64_size_pair_x16 *a, const struct u64_size_pair_x16 *b);
struct u8_ref_size_pair u8_ref_size_pair_clone(struct u8_ref_size_pair x);
bool u8_ref_size_pair_equal(struct u8_ref_size_pair a, struct u8_ref_size_pair b);
int u8_ref_size_pair_compare(struct u8_ref_size_pair a, struct u8_ref_size_pair b);
struct u32_u64_pair_option u32_u64_pair_option_clone(struct u32_u64_pair_option x);
bool u32_u64_pair_option_equal(struct u32_u64_pair_option a, struct u32_u64_pair_option b);
int u32_u64_pair_option_compare(struct u32_u64_pair_option a, struct u32_u64_pair_option b);
struct bool_bool_u32_u64_pair_option_triple bool_bool_u32_u64_pair_option_triple_clone(struct bool_bool_u32_u64_pair_option_triple x);
bool bool_bool_u32_u64_pair_option_triple_equal(struct bool_bool_u32_u64_pair_option_triple a, struct bool_bool_u32_u64_pair_option_triple b);
int bool_bool_u32_u64_pair_option_triple_compare(struct bool_bool_u32_u64_pair_option_triple a, struct bool_bool_u32_u64_pair_option_triple b);
struct u32_x32 u32_x32_clone(const struct u32_x32 *x);
bool u32_x32_equal(const struct u32_x32 *a, const struct u32_x32 *b);
int u32_x32_compare(const struct u32_x32 *a, const struct u32_x32 *b);
struct slice_f64_x4_map_slice_f64_x4_map_pair slice_f64_x4_map_slice_f64_x4_map_pair_clone(const struct slice_f64_x4_map_slice_f64_x4_map_pair *x);
bool slice_f64_x4_map_slice_f64_x4_map_pair_equal(const struct slice_f64_x4_map_slice_f64_x4_map_pair *a, const struct slice_f64_x4_map_slice_f64_x4_map_pair *b);
int slice_f64_x4_map_slice_f64_x4_map_pair_compare(const struct slice_f64_x4_map_slice_f64_x4_map_pair *a, const struct slice_f64_x4_map_slice_f64_x4_map_pair *b);
struct f32_f32_f32_f32_tuple f32_f32_f32_f32_tuple_clone(struct f32_f32_f32_f32_tuple x);
bool f32_f32_f32_f32_tuple_equal(struct f32_f32_f32_f32_tuple a, struct f32_f32_f32_f32_tuple b);
int f32_f32_f32_f32_tuple_compare(struct f32_f32_f32_f32_tuple a, struct f32_f32_f32_f32_tuple b);
struct f32_f32_f32_f32_tuple_option f32_f32_f32_f32_tuple_option_clone(struct f32_f32_f32_f32_tuple_option x);
bool f32_f32_f32_f32_tuple_option_equal(struct f32_f32_f32_f32_tuple_option a, struct f32_f32_f32_f32_tuple_option b);
int f32_f32_f32_f32_tuple_option_compare(struct f32_f32_f32_f32_tuple_option a, struct f32_f32_f32_f32_tuple_option b);
struct i64_u32_pair_list i64_u32_pair_list_clone(struct i64_u32_pair_list x);
bool i64_u32_pair_list_equal(struct i64_u32_pair_list a, struct i64_u32_pair_list b);
int i64_u32_pair_list_compare(struct i64_u32_pair_list a, struct i64_u32_pair_list b);
struct i64_u32_pair_list_option i64_u32_pair_list_option_clone(struct i64_u32_pair_list_option x);
bool i64_u32_pair_list_option_equal(struct i64_u32_pair_list_option a, struct i64_u32_pair_list_option b);
int i64_u32_pair_list_option_compare(struct i64_u32_pair_list_option a, struct i64_u32_pair_list_option b);
struct i64_u32_pair i64_u32_pair_clone(struct i64_u32_pair x);
bool i64_u32_pair_equal(struct i64_u32_pair a, struct i64_u32_pair b);
int i64_u32_pair_compare(struct i64_u32_pair a, struct i64_u32_pair b);
struct i64_u32_pair_x16 i64_u32_pair_x16_clone(const struct i64_u32_pair_x16 *x);
bool i64_u32_pair_x16_equal(const struct i64_u32_pair_x16 *a, const struct i64_u32_pair_x16 *b);
int i64_u32_pair_x16_compare(const struct i64_u32_pair_x16 *a, const struct i64_u32_pair_x16 *b);
struct u32_set_u32_set_pair u32_set_u32_set_pair_clone(const struct u32_set_u32_set_pair *x);
bool u32_set_u32_set_pair_equal(const struct u32_set_u32_set_pair *a, const struct u32_set_u32_set_pair *b);
int u32_set_u32_set_pair_compare(const struct u32_set_u32_set_pair *a, const struct u32_set_u32_set_pair *b);
struct u32_list_u32_size_pair_option_pair u32_list_u32_size_pair_option_pair_clone(const struct u32_list_u32_size_pair_option_pair *x);
bool u32_list_u32_size_pair_option_pair_equal(const struct u32_list_u32_size_pair_option_pair *a, const struct u32_list_u32_size_pair_option_pair *b);
int u32_list_u32_size_pair_option_pair_compare(const struct u32_list_u32_size_pair_option_pair *a, const struct u32_list_u32_size_pair_option_pair *b);
struct u32_u32_option_u32_triple_list u32_u32_option_u32_triple_list_clone(struct u32_u32_option_u32_triple_list x);
bool u32_u32_option_u32_triple_list_equal(struct u32_u32_option_u32_triple_list a, struct u32_u32_option_u32_triple_list b);
int u32_u32_option_u32_triple_list_compare(struct u32_u32_option_u32_triple_list a, struct u32_u32_option_u32_triple_list b);
struct u32_u32_option_u32_triple u32_u32_option_u32_triple_clone(struct u32_u32_option_u32_triple x);
bool u32_u32_option_u32_triple_equal(struct u32_u32_option_u32_triple a, struct u32_u32_option_u32_triple b);
int u32_u32_option_u32_triple_compare(struct u32_u32_option_u32_triple a, struct u32_u32_option_u32_triple b);
struct size_size_size_pair_map size_size_size_pair_map_clone(struct size_size_size_pair_map x);
bool size_size_size_pair_map_equal(struct size_size_size_pair_map a, struct size_size_size_pair_map b);
int size_size_size_pair_map_compare(struct size_size_size_pair_map a, struct size_size_size_pair_map b);
struct size_size_size_pair_pair_list size_size_size_pair_pair_list_clone(struct size_size_size_pair_pair_list x);
bool size_size_size_pair_pair_list_equal(struct size_size_size_pair_pair_list a, struct size_size_size_pair_pair_list b);
int size_size_size_pair_pair_list_compare(struct size_size_size_pair_pair_list a, struct size_size_size_pair_pair_list b);
struct size_size_size_pair_pair size_size_size_pair_pair_clone(struct size_size_size_pair_pair x);
bool size_size_size_pair_pair_equal(struct size_size_size_pair_pair a, struct size_size_size_pair_pair b);
int size_size_size_pair_pair_compare(struct size_size_size_pair_pair a, struct size_size_size_pair_pair b);
struct u16_u32_x2_pair_list u16_u32_x2_pair_list_clone(struct u16_u32_x2_pair_list x);
bool u16_u32_x2_pair_list_equal(struct u16_u32_x2_pair_list a, struct u16_u32_x2_pair_list b);
int u16_u32_x2_pair_list_compare(struct u16_u32_x2_pair_list a, struct u16_u32_x2_pair_list b);
struct u16_u32_x2_pair u16_u32_x2_pair_clone(const struct u16_u32_x2_pair *x);
bool u16_u32_x2_pair_equal(const struct u16_u32_x2_pair *a, const struct u16_u32_x2_pair *b);
int u16_u32_x2_pair_compare(const struct u16_u32_x2_pair *a, const struct u16_u32_x2_pair *b);
struct u16_u32_x2_pair_option u16_u32_x2_pair_option_clone(struct u16_u32_x2_pair_option x);
bool u16_u32_x2_pair_option_equal(struct u16_u32_x2_pair_option a, struct u16_u32_x2_pair_option b);
int u16_u32_x2_pair_option_compare(struct u16_u32_x2_pair_option a, struct u16_u32_x2_pair_option b);
struct u16_u32_pair_list u16_u32_pair_list_clone(struct u16_u32_pair_list x);
bool u16_u32_pair_list_equal(struct u16_u32_pair_list a, struct u16_u32_pair_list b);
int u16_u32_pair_list_compare(struct u16_u32_pair_list a, struct u16_u32_pair_list b);
struct u16_u32_pair u16_u32_pair_clone(struct u16_u32_pair x);
bool u16_u32_pair_equal(struct u16_u32_pair a, struct u16_u32_pair b);
int u16_u32_pair_compare(struct u16_u32_pair a, struct u16_u32_pair b);
struct u16_u32_pair_option u16_u32_pair_option_clone(struct u16_u32_pair_option x);
bool u16_u32_pair_option_equal(struct u16_u32_pair_option a, struct u16_u32_pair_option b);
int u16_u32_pair_option_compare(struct u16_u32_pair_option a, struct u16_u32_pair_option b);
struct u32_x64_shared_list u32_x64_shared_list_clone(struct u32_x64_shared_list x);
bool u32_x64_shared_list_equal(struct u32_x64_shared_list a, struct u32_x64_shared_list b);
int u32_x64_shared_list_compare(struct u32_x64_shared_list a, struct u32_x64_shared_list b);
struct u8_u8_pair_x16 u8_u8_pair_x16_clone(const struct u8_u8_pair_x16 *x);
bool u8_u8_pair_x16_equal(const struct u8_u8_pair_x16 *a, const struct u8_u8_pair_x16 *b);
int u8_u8_pair_x16_compare(const struct u8_u8_pair_x16 *a, const struct u8_u8_pair_x16 *b);
struct f32_x13 f32_x13_clone(const struct f32_x13 *x);
bool f32_x13_equal(const struct f32_x13 *a, const struct f32_x13 *b);
int f32_x13_compare(const struct f32_x13 *a, const struct f32_x13 *b);
struct f32_x13_list f32_x13_list_clone(struct f32_x13_list x);
bool f32_x13_list_equal(struct f32_x13_list a, struct f32_x13_list b);
int f32_x13_list_compare(struct f32_x13_list a, struct f32_x13_list b);
struct f32_option_f32_pair f32_option_f32_pair_clone(struct f32_option_f32_pair x);
bool f32_option_f32_pair_equal(struct f32_option_f32_pair a, struct f32_option_f32_pair b);
int f32_option_f32_pair_compare(struct f32_option_f32_pair a, struct f32_option_f32_pair b);
struct f32_x5 f32_x5_clone(const struct f32_x5 *x);
bool f32_x5_equal(const struct f32_x5 *a, const struct f32_x5 *b);
int f32_x5_compare(const struct f32_x5 *a, const struct f32_x5 *b);
struct u8_x22 u8_x22_clone(const struct u8_x22 *x);
bool u8_x22_equal(const struct u8_x22 *a, const struct u8_x22 *b);
int u8_x22_compare(const struct u8_x22 *a, const struct u8_x22 *b);
struct size_x9 size_x9_clone(const struct size_x9 *x);
bool size_x9_equal(const struct size_x9 *a, const struct size_x9 *b);
int size_x9_compare(const struct size_x9 *a, const struct size_x9 *b);
struct u8_x9 u8_x9_clone(const struct u8_x9 *x);
bool u8_x9_equal(const struct u8_x9 *a, const struct u8_x9 *b);
int u8_x9_compare(const struct u8_x9 *a, const struct u8_x9 *b);
struct size_size_set_map size_size_set_map_clone(struct size_size_set_map x);
bool size_size_set_map_equal(struct size_size_set_map a, struct size_size_set_map b);
int size_size_set_map_compare(struct size_size_set_map a, struct size_size_set_map b);
struct u32_f32_u32_triple u32_f32_u32_triple_clone(struct u32_f32_u32_triple x);
bool u32_f32_u32_triple_equal(struct u32_f32_u32_triple a, struct u32_f32_u32_triple b);
int u32_f32_u32_triple_compare(struct u32_f32_u32_triple a, struct u32_f32_u32_triple b);
struct u32_f32_u32_triple_option u32_f32_u32_triple_option_clone(struct u32_f32_u32_triple_option x);
bool u32_f32_u32_triple_option_equal(struct u32_f32_u32_triple_option a, struct u32_f32_u32_triple_option b);
int u32_f32_u32_triple_option_compare(struct u32_f32_u32_triple_option a, struct u32_f32_u32_triple_option b);
struct size_x2_option size_x2_option_clone(struct size_x2_option x);
bool size_x2_option_equal(struct size_x2_option a, struct size_x2_option b);
int size_x2_option_compare(struct size_x2_option a, struct size_x2_option b);
struct size_size_option_pair size_size_option_pair_clone(struct size_size_option_pair x);
bool size_size_option_pair_equal(struct size_size_option_pair a, struct size_size_option_pair b);
int size_size_option_pair_compare(struct size_size_option_pair a, struct size_size_option_pair b);
struct bool_option_option bool_option_option_clone(struct bool_option_option x);
bool bool_option_option_equal(struct bool_option_option a, struct bool_option_option b);
int bool_option_option_compare(struct bool_option_option a, struct bool_option_option b);
struct offset_option offset_option_clone(struct offset_option x);
bool offset_option_equal(struct offset_option a, struct offset_option b);
int offset_option_compare(struct offset_option a, struct offset_option b);
struct bool_slice_option_pair bool_slice_option_pair_clone(struct bool_slice_option_pair x);
bool bool_slice_option_pair_equal(struct bool_slice_option_pair a, struct bool_slice_option_pair b);
int bool_slice_option_pair_compare(struct bool_slice_option_pair a, struct bool_slice_option_pair b);
struct bool_slice_option_pair_option bool_slice_option_pair_option_clone(struct bool_slice_option_pair_option x);
bool bool_slice_option_pair_option_equal(struct bool_slice_option_pair_option a, struct bool_slice_option_pair_option b);
int bool_slice_option_pair_option_compare(struct bool_slice_option_pair_option a, struct bool_slice_option_pair_option b);
struct u64_option_option u64_option_option_clone(struct u64_option_option x);
bool u64_option_option_equal(struct u64_option_option a, struct u64_option_option b);
int u64_option_option_compare(struct u64_option_option a, struct u64_option_option b);
struct u64_unit_result u64_unit_result_clone(const struct u64_unit_result *x);
bool u64_unit_result_equal(const struct u64_unit_result *a, const struct u64_unit_result *b);
int u64_unit_result_compare(const struct u64_unit_result *a, const struct u64_unit_result *b);
struct u64_unit_result_option u64_unit_result_option_clone(struct u64_unit_result_option x);
bool u64_unit_result_option_equal(struct u64_unit_result_option a, struct u64_unit_result_option b);
int u64_unit_result_option_compare(struct u64_unit_result_option a, struct u64_unit_result_option b);
struct u32_x2_x2 u32_x2_x2_clone(const struct u32_x2_x2 *x);
bool u32_x2_x2_equal(const struct u32_x2_x2 *a, const struct u32_x2_x2 *b);
int u32_x2_x2_compare(const struct u32_x2_x2 *a, const struct u32_x2_x2 *b);
struct u32_x2_x2_option u32_x2_x2_option_clone(struct u32_x2_x2_option x);
bool u32_x2_x2_option_equal(struct u32_x2_x2_option a, struct u32_x2_x2_option b);
int u32_x2_x2_option_compare(struct u32_x2_x2_option a, struct u32_x2_x2_option b);
struct bool_u64_pair bool_u64_pair_clone(struct bool_u64_pair x);
bool bool_u64_pair_equal(struct bool_u64_pair a, struct bool_u64_pair b);
int bool_u64_pair_compare(struct bool_u64_pair a, struct bool_u64_pair b);
struct u32_option_list_option u32_option_list_option_clone(struct u32_option_list_option x);
bool u32_option_list_option_equal(struct u32_option_list_option a, struct u32_option_list_option b);
int u32_option_list_option_compare(struct u32_option_list_option a, struct u32_option_list_option b);
struct u32_u32_size_triple_list u32_u32_size_triple_list_clone(struct u32_u32_size_triple_list x);
bool u32_u32_size_triple_list_equal(struct u32_u32_size_triple_list a, struct u32_u32_size_triple_list b);
int u32_u32_size_triple_list_compare(struct u32_u32_size_triple_list a, struct u32_u32_size_triple_list b);
struct u32_u32_size_triple u32_u32_size_triple_clone(struct u32_u32_size_triple x);
bool u32_u32_size_triple_equal(struct u32_u32_size_triple a, struct u32_u32_size_triple b);
int u32_u32_size_triple_compare(struct u32_u32_size_triple a, struct u32_u32_size_triple b);
struct u16_u16_x4_option_i16_x4_triple u16_u16_x4_option_i16_x4_triple_clone(const struct u16_u16_x4_option_i16_x4_triple *x);
bool u16_u16_x4_option_i16_x4_triple_equal(const struct u16_u16_x4_option_i16_x4_triple *a, const struct u16_u16_x4_option_i16_x4_triple *b);
int u16_u16_x4_option_i16_x4_triple_compare(const struct u16_u16_x4_option_i16_x4_triple *a, const struct u16_u16_x4_option_i16_x4_triple *b);
struct u32_size_pair_option_option u32_size_pair_option_option_clone(struct u32_size_pair_option_option x);
bool u32_size_pair_option_option_equal(struct u32_size_pair_option_option a, struct u32_size_pair_option_option b);
int u32_size_pair_option_option_compare(struct u32_size_pair_option_option a, struct u32_size_pair_option_option b);
struct u32_f64_pair_option u32_f64_pair_option_clone(struct u32_f64_pair_option x);
bool u32_f64_pair_option_equal(struct u32_f64_pair_option a, struct u32_f64_pair_option b);
int u32_f64_pair_option_compare(struct u32_f64_pair_option a, struct u32_f64_pair_option b);
struct i32_x4_i32_x4_i64_i32_option_tuple i32_x4_i32_x4_i64_i32_option_tuple_clone(const struct i32_x4_i32_x4_i64_i32_option_tuple *x);
bool i32_x4_i32_x4_i64_i32_option_tuple_equal(const struct i32_x4_i32_x4_i64_i32_option_tuple *a, const struct i32_x4_i32_x4_i64_i32_option_tuple *b);
int i32_x4_i32_x4_i64_i32_option_tuple_compare(const struct i32_x4_i32_x4_i64_i32_option_tuple *a, const struct i32_x4_i32_x4_i64_i32_option_tuple *b);
struct u32_option_u32_pair_list u32_option_u32_pair_list_clone(struct u32_option_u32_pair_list x);
bool u32_option_u32_pair_list_equal(struct u32_option_u32_pair_list a, struct u32_option_u32_pair_list b);
int u32_option_u32_pair_list_compare(struct u32_option_u32_pair_list a, struct u32_option_u32_pair_list b);
struct bool_f32_x2_option_pair bool_f32_x2_option_pair_clone(const struct bool_f32_x2_option_pair *x);
bool bool_f32_x2_option_pair_equal(const struct bool_f32_x2_option_pair *a, const struct bool_f32_x2_option_pair *b);
int bool_f32_x2_option_pair_compare(const struct bool_f32_x2_option_pair *a, const struct bool_f32_x2_option_pair *b);
struct u64_size_pair_x9 u64_size_pair_x9_clone(const struct u64_size_pair_x9 *x);
bool u64_size_pair_x9_equal(const struct u64_size_pair_x9 *a, const struct u64_size_pair_x9 *b);
int u64_size_pair_x9_compare(const struct u64_size_pair_x9 *a, const struct u64_size_pair_x9 *b);
struct u16_f32_pair_option u16_f32_pair_option_clone(struct u16_f32_pair_option x);
bool u16_f32_pair_option_equal(struct u16_f32_pair_option a, struct u16_f32_pair_option b);
int u16_f32_pair_option_compare(struct u16_f32_pair_option a, struct u16_f32_pair_option b);
struct f32_x4_option_option f32_x4_option_option_clone(struct f32_x4_option_option x);
bool f32_x4_option_option_equal(struct f32_x4_option_option a, struct f32_x4_option_option b);
int f32_x4_option_option_compare(struct f32_x4_option_option a, struct f32_x4_option_option b);
struct f32_option_x2 f32_option_x2_clone(const struct f32_option_x2 *x);
bool f32_option_x2_equal(const struct f32_option_x2 *a, const struct f32_option_x2 *b);
int f32_option_x2_compare(const struct f32_option_x2 *a, const struct f32_option_x2 *b);
struct u64_size_pair_list u64_size_pair_list_clone(struct u64_size_pair_list x);
bool u64_size_pair_list_equal(struct u64_size_pair_list a, struct u64_size_pair_list b);
int u64_size_pair_list_compare(struct u64_size_pair_list a, struct u64_size_pair_list b);
struct f32_x11 f32_x11_clone(const struct f32_x11 *x);
bool f32_x11_equal(const struct f32_x11 *a, const struct f32_x11 *b);
int f32_x11_compare(const struct f32_x11 *a, const struct f32_x11 *b);
struct u64_slice_option_pair_list u64_slice_option_pair_list_clone(struct u64_slice_option_pair_list x);
bool u64_slice_option_pair_list_equal(struct u64_slice_option_pair_list a, struct u64_slice_option_pair_list b);
int u64_slice_option_pair_list_compare(struct u64_slice_option_pair_list a, struct u64_slice_option_pair_list b);
struct u64_slice_option_pair u64_slice_option_pair_clone(struct u64_slice_option_pair x);
bool u64_slice_option_pair_equal(struct u64_slice_option_pair a, struct u64_slice_option_pair b);
int u64_slice_option_pair_compare(struct u64_slice_option_pair a, struct u64_slice_option_pair b);
struct f64_x23 f64_x23_clone(const struct f64_x23 *x);
bool f64_x23_equal(const struct f64_x23 *a, const struct f64_x23 *b);
int f64_x23_compare(const struct f64_x23 *a, const struct f64_x23 *b);
struct u32_size_pair_x16 u32_size_pair_x16_clone(const struct u32_size_pair_x16 *x);
bool u32_size_pair_x16_equal(const struct u32_size_pair_x16 *a, const struct u32_size_pair_x16 *b);
int u32_size_pair_x16_compare(const struct u32_size_pair_x16 *a, const struct u32_size_pair_x16 *b);
struct u32_x65 u32_x65_clone(const struct u32_x65 *x);
bool u32_x65_equal(const struct u32_x65 *a, const struct u32_x65 *b);
int u32_x65_compare(const struct u32_x65 *a, const struct u32_x65 *b);
struct u8_list_list u8_list_list_clone(struct u8_list_list x);
bool u8_list_list_equal(struct u8_list_list a, struct u8_list_list b);
int u8_list_list_compare(struct u8_list_list a, struct u8_list_list b);
struct slice_x38 slice_x38_clone(const struct slice_x38 *x);
bool slice_x38_equal(const struct slice_x38 *a, const struct slice_x38 *b);
int slice_x38_compare(const struct slice_x38 *a, const struct slice_x38 *b);
struct slice_slice_slice_triple_option slice_slice_slice_triple_option_clone(struct slice_slice_slice_triple_option x);
bool slice_slice_slice_triple_option_equal(struct slice_slice_slice_triple_option a, struct slice_slice_slice_triple_option b);
int slice_slice_slice_triple_option_compare(struct slice_slice_slice_triple_option a, struct slice_slice_slice_triple_option b);
struct u8_list_u8_list_pair u8_list_u8_list_pair_clone(const struct u8_list_u8_list_pair *x);
bool u8_list_u8_list_pair_equal(const struct u8_list_u8_list_pair *a, const struct u8_list_u8_list_pair *b);
int u8_list_u8_list_pair_compare(const struct u8_list_u8_list_pair *a, const struct u8_list_u8_list_pair *b);
struct slice_slice_u32_triple slice_slice_u32_triple_clone(const struct slice_slice_u32_triple *x);
bool slice_slice_u32_triple_equal(const struct slice_slice_u32_triple *a, const struct slice_slice_u32_triple *b);
int slice_slice_u32_triple_compare(const struct slice_slice_u32_triple *a, const struct slice_slice_u32_triple *b);
struct slice_slice_u32_triple_x24 slice_slice_u32_triple_x24_clone(const struct slice_slice_u32_triple_x24 *x);
bool slice_slice_u32_triple_x24_equal(const struct slice_slice_u32_triple_x24 *a, const struct slice_slice_u32_triple_x24 *b);
int slice_slice_u32_triple_x24_compare(const struct slice_slice_u32_triple_x24 *a, const struct slice_slice_u32_triple_x24 *b);
struct u8_x413 u8_x413_clone(const struct u8_x413 *x);
bool u8_x413_equal(const struct u8_x413 *a, const struct u8_x413 *b);
int u8_x413_compare(const struct u8_x413 *a, const struct u8_x413 *b);
struct size_u8_list_pair size_u8_list_pair_clone(const struct size_u8_list_pair *x);
bool size_u8_list_pair_equal(const struct size_u8_list_pair *a, const struct size_u8_list_pair *b);
int size_u8_list_pair_compare(const struct size_u8_list_pair *a, const struct size_u8_list_pair *b);
struct size_slice_list_map size_slice_list_map_clone(struct size_slice_list_map x);
bool size_slice_list_map_equal(struct size_slice_list_map a, struct size_slice_list_map b);
int size_slice_list_map_compare(struct size_slice_list_map a, struct size_slice_list_map b);
struct size_slice_list_map_x1 size_slice_list_map_x1_clone(const struct size_slice_list_map_x1 *x);
bool size_slice_list_map_x1_equal(const struct size_slice_list_map_x1 *a, const struct size_slice_list_map_x1 *b);
int size_slice_list_map_x1_compare(const struct size_slice_list_map_x1 *a, const struct size_slice_list_map_x1 *b);
struct size_slice_pair_list_x1 size_slice_pair_list_x1_clone(const struct size_slice_pair_list_x1 *x);
bool size_slice_pair_list_x1_equal(const struct size_slice_pair_list_x1 *a, const struct size_slice_pair_list_x1 *b);
int size_slice_pair_list_x1_compare(const struct size_slice_pair_list_x1 *a, const struct size_slice_pair_list_x1 *b);
struct size_u32_option_pair_list size_u32_option_pair_list_clone(struct size_u32_option_pair_list x);
bool size_u32_option_pair_list_equal(struct size_u32_option_pair_list a, struct size_u32_option_pair_list b);
int size_u32_option_pair_list_compare(struct size_u32_option_pair_list a, struct size_u32_option_pair_list b);
struct size_u32_option_pair_list_x1 size_u32_option_pair_list_x1_clone(const struct size_u32_option_pair_list_x1 *x);
bool size_u32_option_pair_list_x1_equal(const struct size_u32_option_pair_list_x1 *a, const struct size_u32_option_pair_list_x1 *b);
int size_u32_option_pair_list_x1_compare(const struct size_u32_option_pair_list_x1 *a, const struct size_u32_option_pair_list_x1 *b);
struct size_u32_option_pair size_u32_option_pair_clone(struct size_u32_option_pair x);
bool size_u32_option_pair_equal(struct size_u32_option_pair a, struct size_u32_option_pair b);
int size_u32_option_pair_compare(struct size_u32_option_pair a, struct size_u32_option_pair b);
struct size_size_size_pair_map_option size_size_size_pair_map_option_clone(struct size_size_size_pair_map_option x);
bool size_size_size_pair_map_option_equal(struct size_size_size_pair_map_option a, struct size_size_size_pair_map_option b);
int size_size_size_pair_map_option_compare(struct size_size_size_pair_map_option a, struct size_size_size_pair_map_option b);
struct u32_u64_pair_option_list u32_u64_pair_option_list_clone(struct u32_u64_pair_option_list x);
bool u32_u64_pair_option_list_equal(struct u32_u64_pair_option_list a, struct u32_u64_pair_option_list b);
int u32_u64_pair_option_list_compare(struct u32_u64_pair_option_list a, struct u32_u64_pair_option_list b);
struct size_u32_option_pair_option size_u32_option_pair_option_clone(struct size_u32_option_pair_option x);
bool size_u32_option_pair_option_equal(struct size_u32_option_pair_option a, struct size_u32_option_pair_option b);
int size_u32_option_pair_option_compare(struct size_u32_option_pair_option a, struct size_u32_option_pair_option b);
struct size_slice_u8_triple size_slice_u8_triple_clone(struct size_slice_u8_triple x);
bool size_slice_u8_triple_equal(struct size_slice_u8_triple a, struct size_slice_u8_triple b);
int size_slice_u8_triple_compare(struct size_slice_u8_triple a, struct size_slice_u8_triple b);
struct size_slice_u8_triple_option size_slice_u8_triple_option_clone(struct size_slice_u8_triple_option x);
bool size_slice_u8_triple_option_equal(struct size_slice_u8_triple_option a, struct size_slice_u8_triple_option b);
int size_slice_u8_triple_option_compare(struct size_slice_u8_triple_option a, struct size_slice_u8_triple_option b);
struct slice_json_ref_pair_list slice_json_ref_pair_list_clone(struct slice_json_ref_pair_list x);
bool slice_json_ref_pair_list_equal(struct slice_json_ref_pair_list a, struct slice_json_ref_pair_list b);
int slice_json_ref_pair_list_compare(struct slice_json_ref_pair_list a, struct slice_json_ref_pair_list b);
struct slice_json_ref_pair slice_json_ref_pair_clone(struct slice_json_ref_pair x);
bool slice_json_ref_pair_equal(struct slice_json_ref_pair a, struct slice_json_ref_pair b);
int slice_json_ref_pair_compare(struct slice_json_ref_pair a, struct slice_json_ref_pair b);
struct slice_x1 slice_x1_clone(const struct slice_x1 *x);
bool slice_x1_equal(const struct slice_x1 *a, const struct slice_x1 *b);
int slice_x1_compare(const struct slice_x1 *a, const struct slice_x1 *b);
struct size_f64_pair size_f64_pair_clone(struct size_f64_pair x);
bool size_f64_pair_equal(struct size_f64_pair a, struct size_f64_pair b);
int size_f64_pair_compare(struct size_f64_pair a, struct size_f64_pair b);
struct size_f64_pair_option size_f64_pair_option_clone(struct size_f64_pair_option x);
bool size_f64_pair_option_equal(struct size_f64_pair_option a, struct size_f64_pair_option b);
int size_f64_pair_option_compare(struct size_f64_pair_option a, struct size_f64_pair_option b);
struct size_range_x4 size_range_x4_clone(const struct size_range_x4 *x);
bool size_range_x4_equal(const struct size_range_x4 *a, const struct size_range_x4 *b);
int size_range_x4_compare(const struct size_range_x4 *a, const struct size_range_x4 *b);
struct u32_u32_list_size_list_pair_map u32_u32_list_size_list_pair_map_clone(struct u32_u32_list_size_list_pair_map x);
bool u32_u32_list_size_list_pair_map_equal(struct u32_u32_list_size_list_pair_map a, struct u32_u32_list_size_list_pair_map b);
int u32_u32_list_size_list_pair_map_compare(struct u32_u32_list_size_list_pair_map a, struct u32_u32_list_size_list_pair_map b);
struct u32_list_size_list_pair u32_list_size_list_pair_clone(const struct u32_list_size_list_pair *x);
bool u32_list_size_list_pair_equal(const struct u32_list_size_list_pair *a, const struct u32_list_size_list_pair *b);
int u32_list_size_list_pair_compare(const struct u32_list_size_list_pair *a, const struct u32_list_size_list_pair *b);
struct size_u32_list_map size_u32_list_map_clone(struct size_u32_list_map x);
bool size_u32_list_map_equal(struct size_u32_list_map a, struct size_u32_list_map b);
int size_u32_list_map_compare(struct size_u32_list_map a, struct size_u32_list_map b);
struct u32_u32_u64_triple_list u32_u32_u64_triple_list_clone(struct u32_u32_u64_triple_list x);
bool u32_u32_u64_triple_list_equal(struct u32_u32_u64_triple_list a, struct u32_u32_u64_triple_list b);
int u32_u32_u64_triple_list_compare(struct u32_u32_u64_triple_list a, struct u32_u32_u64_triple_list b);
struct u32_u32_u64_triple u32_u32_u64_triple_clone(struct u32_u32_u64_triple x);
bool u32_u32_u64_triple_equal(struct u32_u32_u64_triple a, struct u32_u32_u64_triple b);
int u32_u32_u64_triple_compare(struct u32_u32_u64_triple a, struct u32_u32_u64_triple b);
struct slice_list_mut_slice_list_mut_pair slice_list_mut_slice_list_mut_pair_clone(struct slice_list_mut_slice_list_mut_pair x);
bool slice_list_mut_slice_list_mut_pair_equal(struct slice_list_mut_slice_list_mut_pair a, struct slice_list_mut_slice_list_mut_pair b);
int slice_list_mut_slice_list_mut_pair_compare(struct slice_list_mut_slice_list_mut_pair a, struct slice_list_mut_slice_list_mut_pair b);
struct slice_list_mut_slice_list_mut_pair_option slice_list_mut_slice_list_mut_pair_option_clone(struct slice_list_mut_slice_list_mut_pair_option x);
bool slice_list_mut_slice_list_mut_pair_option_equal(struct slice_list_mut_slice_list_mut_pair_option a, struct slice_list_mut_slice_list_mut_pair_option b);
int slice_list_mut_slice_list_mut_pair_option_compare(struct slice_list_mut_slice_list_mut_pair_option a, struct slice_list_mut_slice_list_mut_pair_option b);
struct u8_x21 u8_x21_clone(const struct u8_x21 *x);
bool u8_x21_equal(const struct u8_x21 *a, const struct u8_x21 *b);
int u8_x21_compare(const struct u8_x21 *a, const struct u8_x21 *b);
struct u32_slice_bool_triple u32_slice_bool_triple_clone(struct u32_slice_bool_triple x);
bool u32_slice_bool_triple_equal(struct u32_slice_bool_triple a, struct u32_slice_bool_triple b);
int u32_slice_bool_triple_compare(struct u32_slice_bool_triple a, struct u32_slice_bool_triple b);
struct u16_option_option u16_option_option_clone(struct u16_option_option x);
bool u16_option_option_equal(struct u16_option_option a, struct u16_option_option b);
int u16_option_option_compare(struct u16_option_option a, struct u16_option_option b);
struct slice_slice_u32_size_tuple slice_slice_u32_size_tuple_clone(const struct slice_slice_u32_size_tuple *x);
bool slice_slice_u32_size_tuple_equal(const struct slice_slice_u32_size_tuple *a, const struct slice_slice_u32_size_tuple *b);
int slice_slice_u32_size_tuple_compare(const struct slice_slice_u32_size_tuple *a, const struct slice_slice_u32_size_tuple *b);
struct u16_slice_pair_list u16_slice_pair_list_clone(struct u16_slice_pair_list x);
bool u16_slice_pair_list_equal(struct u16_slice_pair_list a, struct u16_slice_pair_list b);
int u16_slice_pair_list_compare(struct u16_slice_pair_list a, struct u16_slice_pair_list b);
struct u16_slice_pair u16_slice_pair_clone(struct u16_slice_pair x);
bool u16_slice_pair_equal(struct u16_slice_pair a, struct u16_slice_pair b);
int u16_slice_pair_compare(struct u16_slice_pair a, struct u16_slice_pair b);
struct u16_u32_slice_triple_list u16_u32_slice_triple_list_clone(struct u16_u32_slice_triple_list x);
bool u16_u32_slice_triple_list_equal(struct u16_u32_slice_triple_list a, struct u16_u32_slice_triple_list b);
int u16_u32_slice_triple_list_compare(struct u16_u32_slice_triple_list a, struct u16_u32_slice_triple_list b);
struct u16_u32_slice_triple u16_u32_slice_triple_clone(struct u16_u32_slice_triple x);
bool u16_u32_slice_triple_equal(struct u16_u32_slice_triple a, struct u16_u32_slice_triple b);
int u16_u32_slice_triple_compare(struct u16_u32_slice_triple a, struct u16_u32_slice_triple b);
struct u16_x3 u16_x3_clone(const struct u16_x3 *x);
bool u16_x3_equal(const struct u16_x3 *a, const struct u16_x3 *b);
int u16_x3_compare(const struct u16_x3 *a, const struct u16_x3 *b);
struct u64_size_pair_set u64_size_pair_set_clone(struct u64_size_pair_set x);
bool u64_size_pair_set_equal(struct u64_size_pair_set a, struct u64_size_pair_set b);
int u64_size_pair_set_compare(struct u64_size_pair_set a, struct u64_size_pair_set b);
struct size_list_size_list_pair size_list_size_list_pair_clone(const struct size_list_size_list_pair *x);
bool size_list_size_list_pair_equal(const struct size_list_size_list_pair *a, const struct size_list_size_list_pair *b);
int size_list_size_list_pair_compare(const struct size_list_size_list_pair *a, const struct size_list_size_list_pair *b);
struct u32_slice_pair_x2 u32_slice_pair_x2_clone(const struct u32_slice_pair_x2 *x);
bool u32_slice_pair_x2_equal(const struct u32_slice_pair_x2 *a, const struct u32_slice_pair_x2 *b);
int u32_slice_pair_x2_compare(const struct u32_slice_pair_x2 *a, const struct u32_slice_pair_x2 *b);
struct u32_option_u32_slice_pair_x2_pair u32_option_u32_slice_pair_x2_pair_clone(const struct u32_option_u32_slice_pair_x2_pair *x);
bool u32_option_u32_slice_pair_x2_pair_equal(const struct u32_option_u32_slice_pair_x2_pair *a, const struct u32_option_u32_slice_pair_x2_pair *b);
int u32_option_u32_slice_pair_x2_pair_compare(const struct u32_option_u32_slice_pair_x2_pair *a, const struct u32_option_u32_slice_pair_x2_pair *b);
struct u32_option_u32_slice_pair_x2_pair_option u32_option_u32_slice_pair_x2_pair_option_clone(struct u32_option_u32_slice_pair_x2_pair_option x);
bool u32_option_u32_slice_pair_x2_pair_option_equal(struct u32_option_u32_slice_pair_x2_pair_option a, struct u32_option_u32_slice_pair_x2_pair_option b);
int u32_option_u32_slice_pair_x2_pair_option_compare(struct u32_option_u32_slice_pair_x2_pair_option a, struct u32_option_u32_slice_pair_x2_pair_option b);
struct f32_x2_f32_x2_f32_triple f32_x2_f32_x2_f32_triple_clone(const struct f32_x2_f32_x2_f32_triple *x);
bool f32_x2_f32_x2_f32_triple_equal(const struct f32_x2_f32_x2_f32_triple *a, const struct f32_x2_f32_x2_f32_triple *b);
int f32_x2_f32_x2_f32_triple_compare(const struct f32_x2_f32_x2_f32_triple *a, const struct f32_x2_f32_x2_f32_triple *b);
struct f32_x2_f32_x2_f32_triple_option f32_x2_f32_x2_f32_triple_option_clone(struct f32_x2_f32_x2_f32_triple_option x);
bool f32_x2_f32_x2_f32_triple_option_equal(struct f32_x2_f32_x2_f32_triple_option a, struct f32_x2_f32_x2_f32_triple_option b);
int f32_x2_f32_x2_f32_triple_option_compare(struct f32_x2_f32_x2_f32_triple_option a, struct f32_x2_f32_x2_f32_triple_option b);
struct u32_u32_list_map u32_u32_list_map_clone(struct u32_u32_list_map x);
bool u32_u32_list_map_equal(struct u32_u32_list_map a, struct u32_u32_list_map b);
int u32_u32_list_map_compare(struct u32_u32_list_map a, struct u32_u32_list_map b);
struct dial_reader dial_reader_clone(struct dial_reader x);
bool dial_reader_equal(struct dial_reader a, struct dial_reader b);
int dial_reader_compare(struct dial_reader a, struct dial_reader b);
struct i64_slice_pair i64_slice_pair_clone(struct i64_slice_pair x);
bool i64_slice_pair_equal(struct i64_slice_pair a, struct i64_slice_pair b);
int i64_slice_pair_compare(struct i64_slice_pair a, struct i64_slice_pair b);
struct slice_f64_x2_pair slice_f64_x2_pair_clone(const struct slice_f64_x2_pair *x);
bool slice_f64_x2_pair_equal(const struct slice_f64_x2_pair *a, const struct slice_f64_x2_pair *b);
int slice_f64_x2_pair_compare(const struct slice_f64_x2_pair *a, const struct slice_f64_x2_pair *b);
struct slice_f64_x2_pair_option slice_f64_x2_pair_option_clone(struct slice_f64_x2_pair_option x);
bool slice_f64_x2_pair_option_equal(struct slice_f64_x2_pair_option a, struct slice_f64_x2_pair_option b);
int slice_f64_x2_pair_option_compare(struct slice_f64_x2_pair_option a, struct slice_f64_x2_pair_option b);
struct i16_option i16_option_clone(struct i16_option x);
bool i16_option_equal(struct i16_option a, struct i16_option b);
int i16_option_compare(struct i16_option a, struct i16_option b);
struct bool_size_set_pair bool_size_set_pair_clone(const struct bool_size_set_pair *x);
bool bool_size_set_pair_equal(const struct bool_size_set_pair *a, const struct bool_size_set_pair *b);
int bool_size_set_pair_compare(const struct bool_size_set_pair *a, const struct bool_size_set_pair *b);
struct size_option_size_set_pair size_option_size_set_pair_clone(const struct size_option_size_set_pair *x);
bool size_option_size_set_pair_equal(const struct size_option_size_set_pair *a, const struct size_option_size_set_pair *b);
int size_option_size_set_pair_compare(const struct size_option_size_set_pair *a, const struct size_option_size_set_pair *b);
struct size_slice_option_pair size_slice_option_pair_clone(struct size_slice_option_pair x);
bool size_slice_option_pair_equal(struct size_slice_option_pair a, struct size_slice_option_pair b);
int size_slice_option_pair_compare(struct size_slice_option_pair a, struct size_slice_option_pair b);
struct slice_x14 slice_x14_clone(const struct slice_x14 *x);
bool slice_x14_equal(const struct slice_x14 *a, const struct slice_x14 *b);
int slice_x14_compare(const struct slice_x14 *a, const struct slice_x14 *b);
struct i32_list_option i32_list_option_clone(struct i32_list_option x);
bool i32_list_option_equal(struct i32_list_option a, struct i32_list_option b);
int i32_list_option_compare(struct i32_list_option a, struct i32_list_option b);
struct u16_u8_pair_list u16_u8_pair_list_clone(struct u16_u8_pair_list x);
bool u16_u8_pair_list_equal(struct u16_u8_pair_list a, struct u16_u8_pair_list b);
int u16_u8_pair_list_compare(struct u16_u8_pair_list a, struct u16_u8_pair_list b);
struct u16_u8_pair u16_u8_pair_clone(struct u16_u8_pair x);
bool u16_u8_pair_equal(struct u16_u8_pair a, struct u16_u8_pair b);
int u16_u8_pair_compare(struct u16_u8_pair a, struct u16_u8_pair b);
struct slice_u16_u32_triple_list slice_u16_u32_triple_list_clone(struct slice_u16_u32_triple_list x);
bool slice_u16_u32_triple_list_equal(struct slice_u16_u32_triple_list a, struct slice_u16_u32_triple_list b);
int slice_u16_u32_triple_list_compare(struct slice_u16_u32_triple_list a, struct slice_u16_u32_triple_list b);
struct slice_u16_u32_triple slice_u16_u32_triple_clone(struct slice_u16_u32_triple x);
bool slice_u16_u32_triple_equal(struct slice_u16_u32_triple a, struct slice_u16_u32_triple b);
int slice_u16_u32_triple_compare(struct slice_u16_u32_triple a, struct slice_u16_u32_triple b);
struct u16_u64_pair_list u16_u64_pair_list_clone(struct u16_u64_pair_list x);
bool u16_u64_pair_list_equal(struct u16_u64_pair_list a, struct u16_u64_pair_list b);
int u16_u64_pair_list_compare(struct u16_u64_pair_list a, struct u16_u64_pair_list b);
struct u16_u64_pair u16_u64_pair_clone(struct u16_u64_pair x);
bool u16_u64_pair_equal(struct u16_u64_pair a, struct u16_u64_pair b);
int u16_u64_pair_compare(struct u16_u64_pair a, struct u16_u64_pair b);
struct u32_slice_pair_list u32_slice_pair_list_clone(struct u32_slice_pair_list x);
bool u32_slice_pair_list_equal(struct u32_slice_pair_list a, struct u32_slice_pair_list b);
int u32_slice_pair_list_compare(struct u32_slice_pair_list a, struct u32_slice_pair_list b);
struct u32_u8_x2_pair u32_u8_x2_pair_clone(const struct u32_u8_x2_pair *x);
bool u32_u8_x2_pair_equal(const struct u32_u8_x2_pair *a, const struct u32_u8_x2_pair *b);
int u32_u8_x2_pair_compare(const struct u32_u8_x2_pair *a, const struct u32_u8_x2_pair *b);
struct u32_u8_x2_pair_option u32_u8_x2_pair_option_clone(struct u32_u8_x2_pair_option x);
bool u32_u8_x2_pair_option_equal(struct u32_u8_x2_pair_option a, struct u32_u8_x2_pair_option b);
int u32_u8_x2_pair_option_compare(struct u32_u8_x2_pair_option a, struct u32_u8_x2_pair_option b);
struct size_size_set_pair_list size_size_set_pair_list_clone(struct size_size_set_pair_list x);
bool size_size_set_pair_list_equal(struct size_size_set_pair_list a, struct size_size_set_pair_list b);
int size_size_set_pair_list_compare(struct size_size_set_pair_list a, struct size_size_set_pair_list b);
struct bool_f64_option_pair bool_f64_option_pair_clone(struct bool_f64_option_pair x);
bool bool_f64_option_pair_equal(struct bool_f64_option_pair a, struct bool_f64_option_pair b);
int bool_f64_option_pair_compare(struct bool_f64_option_pair a, struct bool_f64_option_pair b);
struct size_range_x3 size_range_x3_clone(const struct size_range_x3 *x);
bool size_range_x3_equal(const struct size_range_x3 *a, const struct size_range_x3 *b);
int size_range_x3_compare(const struct size_range_x3 *a, const struct size_range_x3 *b);
struct u32_i16_i16_triple_option u32_i16_i16_triple_option_clone(struct u32_i16_i16_triple_option x);
bool u32_i16_i16_triple_option_equal(struct u32_i16_i16_triple_option a, struct u32_i16_i16_triple_option b);
int u32_i16_i16_triple_option_compare(struct u32_i16_i16_triple_option a, struct u32_i16_i16_triple_option b);
struct u16_x512 u16_x512_clone(const struct u16_x512 *x);
bool u16_x512_equal(const struct u16_x512 *a, const struct u16_x512 *b);
int u16_x512_compare(const struct u16_x512 *a, const struct u16_x512 *b);
struct i32_i32_i32_i32_option_tuple i32_i32_i32_i32_option_tuple_clone(struct i32_i32_i32_i32_option_tuple x);
bool i32_i32_i32_i32_option_tuple_equal(struct i32_i32_i32_i32_option_tuple a, struct i32_i32_i32_i32_option_tuple b);
int i32_i32_i32_i32_option_tuple_compare(struct i32_i32_i32_i32_option_tuple a, struct i32_i32_i32_i32_option_tuple b);
struct i32_i32_i32_i32_option_tuple_option i32_i32_i32_i32_option_tuple_option_clone(struct i32_i32_i32_i32_option_tuple_option x);
bool i32_i32_i32_i32_option_tuple_option_equal(struct i32_i32_i32_i32_option_tuple_option a, struct i32_i32_i32_i32_option_tuple_option b);
int i32_i32_i32_i32_option_tuple_option_compare(struct i32_i32_i32_i32_option_tuple_option a, struct i32_i32_i32_i32_option_tuple_option b);
struct u32_f32_x4_x3_pair u32_f32_x4_x3_pair_clone(const struct u32_f32_x4_x3_pair *x);
bool u32_f32_x4_x3_pair_equal(const struct u32_f32_x4_x3_pair *a, const struct u32_f32_x4_x3_pair *b);
int u32_f32_x4_x3_pair_compare(const struct u32_f32_x4_x3_pair *a, const struct u32_f32_x4_x3_pair *b);
struct u32_f32_x4_x3_pair_option u32_f32_x4_x3_pair_option_clone(struct u32_f32_x4_x3_pair_option x);
bool u32_f32_x4_x3_pair_option_equal(struct u32_f32_x4_x3_pair_option a, struct u32_f32_x4_x3_pair_option b);
int u32_f32_x4_x3_pair_option_compare(struct u32_f32_x4_x3_pair_option a, struct u32_f32_x4_x3_pair_option b);
struct u8_u32_f32_x4_x3_pair_option_pair u8_u32_f32_x4_x3_pair_option_pair_clone(const struct u8_u32_f32_x4_x3_pair_option_pair *x);
bool u8_u32_f32_x4_x3_pair_option_pair_equal(const struct u8_u32_f32_x4_x3_pair_option_pair *a, const struct u8_u32_f32_x4_x3_pair_option_pair *b);
int u8_u32_f32_x4_x3_pair_option_pair_compare(const struct u8_u32_f32_x4_x3_pair_option_pair *a, const struct u8_u32_f32_x4_x3_pair_option_pair *b);
struct u8_u32_f32_x4_x3_pair_option_pair_option u8_u32_f32_x4_x3_pair_option_pair_option_clone(struct u8_u32_f32_x4_x3_pair_option_pair_option x);
bool u8_u32_f32_x4_x3_pair_option_pair_option_equal(struct u8_u32_f32_x4_x3_pair_option_pair_option a, struct u8_u32_f32_x4_x3_pair_option_pair_option b);
int u8_u32_f32_x4_x3_pair_option_pair_option_compare(struct u8_u32_f32_x4_x3_pair_option_pair_option a, struct u8_u32_f32_x4_x3_pair_option_pair_option b);
struct size_slice_bool_pair_list_map size_slice_bool_pair_list_map_clone(struct size_slice_bool_pair_list_map x);
bool size_slice_bool_pair_list_map_equal(struct size_slice_bool_pair_list_map a, struct size_slice_bool_pair_list_map b);
int size_slice_bool_pair_list_map_compare(struct size_slice_bool_pair_list_map a, struct size_slice_bool_pair_list_map b);
struct slice_list_mut_u32_pair slice_list_mut_u32_pair_clone(struct slice_list_mut_u32_pair x);
bool slice_list_mut_u32_pair_equal(struct slice_list_mut_u32_pair a, struct slice_list_mut_u32_pair b);
int slice_list_mut_u32_pair_compare(struct slice_list_mut_u32_pair a, struct slice_list_mut_u32_pair b);
struct slice_list_mut_u32_pair_option slice_list_mut_u32_pair_option_clone(struct slice_list_mut_u32_pair_option x);
bool slice_list_mut_u32_pair_option_equal(struct slice_list_mut_u32_pair_option a, struct slice_list_mut_u32_pair_option b);
int slice_list_mut_u32_pair_option_compare(struct slice_list_mut_u32_pair_option a, struct slice_list_mut_u32_pair_option b);
struct size_set_size_option_size_option_triple size_set_size_option_size_option_triple_clone(const struct size_set_size_option_size_option_triple *x);
bool size_set_size_option_size_option_triple_equal(const struct size_set_size_option_size_option_triple *a, const struct size_set_size_option_size_option_triple *b);
int size_set_size_option_size_option_triple_compare(const struct size_set_size_option_size_option_triple *a, const struct size_set_size_option_size_option_triple *b);
struct size_set_size_option_size_option_triple_option size_set_size_option_size_option_triple_option_clone(struct size_set_size_option_size_option_triple_option x);
bool size_set_size_option_size_option_triple_option_equal(struct size_set_size_option_size_option_triple_option a, struct size_set_size_option_size_option_triple_option b);
int size_set_size_option_size_option_triple_option_compare(struct size_set_size_option_size_option_triple_option a, struct size_set_size_option_size_option_triple_option b);
struct f64_slice_pair f64_slice_pair_clone(struct f64_slice_pair x);
bool f64_slice_pair_equal(struct f64_slice_pair a, struct f64_slice_pair b);
int f64_slice_pair_compare(struct f64_slice_pair a, struct f64_slice_pair b);
struct f64_slice_pair_option f64_slice_pair_option_clone(struct f64_slice_pair_option x);
bool f64_slice_pair_option_equal(struct f64_slice_pair_option a, struct f64_slice_pair_option b);
int f64_slice_pair_option_compare(struct f64_slice_pair_option a, struct f64_slice_pair_option b);
struct u32_u32_pair_set u32_u32_pair_set_clone(struct u32_u32_pair_set x);
bool u32_u32_pair_set_equal(struct u32_u32_pair_set a, struct u32_u32_pair_set b);
int u32_u32_pair_set_compare(struct u32_u32_pair_set a, struct u32_u32_pair_set b);
struct slice_list_slice_option_pair slice_list_slice_option_pair_clone(const struct slice_list_slice_option_pair *x);
bool slice_list_slice_option_pair_equal(const struct slice_list_slice_option_pair *a, const struct slice_list_slice_option_pair *b);
int slice_list_slice_option_pair_compare(const struct slice_list_slice_option_pair *a, const struct slice_list_slice_option_pair *b);
struct slice_list_slice_option_pair_option slice_list_slice_option_pair_option_clone(struct slice_list_slice_option_pair_option x);
bool slice_list_slice_option_pair_option_equal(struct slice_list_slice_option_pair_option a, struct slice_list_slice_option_pair_option b);
int slice_list_slice_option_pair_option_compare(struct slice_list_slice_option_pair_option a, struct slice_list_slice_option_pair_option b);
struct u32_u32_x3_list_pair u32_u32_x3_list_pair_clone(const struct u32_u32_x3_list_pair *x);
bool u32_u32_x3_list_pair_equal(const struct u32_u32_x3_list_pair *a, const struct u32_u32_x3_list_pair *b);
int u32_u32_x3_list_pair_compare(const struct u32_u32_x3_list_pair *a, const struct u32_u32_x3_list_pair *b);
struct i32_x4_i32_x4_i64_i32_option_tuple_option i32_x4_i32_x4_i64_i32_option_tuple_option_clone(struct i32_x4_i32_x4_i64_i32_option_tuple_option x);
bool i32_x4_i32_x4_i64_i32_option_tuple_option_equal(struct i32_x4_i32_x4_i64_i32_option_tuple_option a, struct i32_x4_i32_x4_i64_i32_option_tuple_option b);
int i32_x4_i32_x4_i64_i32_option_tuple_option_compare(struct i32_x4_i32_x4_i64_i32_option_tuple_option a, struct i32_x4_i32_x4_i64_i32_option_tuple_option b);
struct bool_u32_pair bool_u32_pair_clone(struct bool_u32_pair x);
bool bool_u32_pair_equal(struct bool_u32_pair a, struct bool_u32_pair b);
int bool_u32_pair_compare(struct bool_u32_pair a, struct bool_u32_pair b);
struct bool_u32_pair_set bool_u32_pair_set_clone(struct bool_u32_pair_set x);
bool bool_u32_pair_set_equal(struct bool_u32_pair_set a, struct bool_u32_pair_set b);
int bool_u32_pair_set_compare(struct bool_u32_pair_set a, struct bool_u32_pair_set b);
struct bool_u32_option_u32_option_list_triple bool_u32_option_u32_option_list_triple_clone(const struct bool_u32_option_u32_option_list_triple *x);
bool bool_u32_option_u32_option_list_triple_equal(const struct bool_u32_option_u32_option_list_triple *a, const struct bool_u32_option_u32_option_list_triple *b);
int bool_u32_option_u32_option_list_triple_compare(const struct bool_u32_option_u32_option_list_triple *a, const struct bool_u32_option_u32_option_list_triple *b);
struct bool_u32_option_u32_option_list_triple_option bool_u32_option_u32_option_list_triple_option_clone(struct bool_u32_option_u32_option_list_triple_option x);
bool bool_u32_option_u32_option_list_triple_option_equal(struct bool_u32_option_u32_option_list_triple_option a, struct bool_u32_option_u32_option_list_triple_option b);
int bool_u32_option_u32_option_list_triple_option_compare(struct bool_u32_option_u32_option_list_triple_option a, struct bool_u32_option_u32_option_list_triple_option b);
struct u32_option_slice_option_pair u32_option_slice_option_pair_clone(const struct u32_option_slice_option_pair *x);
bool u32_option_slice_option_pair_equal(const struct u32_option_slice_option_pair *a, const struct u32_option_slice_option_pair *b);
int u32_option_slice_option_pair_compare(const struct u32_option_slice_option_pair *a, const struct u32_option_slice_option_pair *b);
struct slice_size_option_pair slice_size_option_pair_clone(struct slice_size_option_pair x);
bool slice_size_option_pair_equal(struct slice_size_option_pair a, struct slice_size_option_pair b);
int slice_size_option_pair_compare(struct slice_size_option_pair a, struct slice_size_option_pair b);
struct u32_u64_u64_pair_map u32_u64_u64_pair_map_clone(struct u32_u64_u64_pair_map x);
bool u32_u64_u64_pair_map_equal(struct u32_u64_u64_pair_map a, struct u32_u64_u64_pair_map b);
int u32_u64_u64_pair_map_compare(struct u32_u64_u64_pair_map a, struct u32_u64_u64_pair_map b);
struct u64_u64_option_pair_list u64_u64_option_pair_list_clone(struct u64_u64_option_pair_list x);
bool u64_u64_option_pair_list_equal(struct u64_u64_option_pair_list a, struct u64_u64_option_pair_list b);
int u64_u64_option_pair_list_compare(struct u64_u64_option_pair_list a, struct u64_u64_option_pair_list b);
struct u64_u64_u64_option_pair_list_pair u64_u64_u64_option_pair_list_pair_clone(const struct u64_u64_u64_option_pair_list_pair *x);
bool u64_u64_u64_option_pair_list_pair_equal(const struct u64_u64_u64_option_pair_list_pair *a, const struct u64_u64_u64_option_pair_list_pair *b);
int u64_u64_u64_option_pair_list_pair_compare(const struct u64_u64_u64_option_pair_list_pair *a, const struct u64_u64_u64_option_pair_list_pair *b);
struct u64_u64_option_pair u64_u64_option_pair_clone(struct u64_u64_option_pair x);
bool u64_u64_option_pair_equal(struct u64_u64_option_pair a, struct u64_u64_option_pair b);
int u64_u64_option_pair_compare(struct u64_u64_option_pair a, struct u64_u64_option_pair b);
struct u32_u64_u32_f32_f32_pair_triple_map u32_u64_u32_f32_f32_pair_triple_map_clone(struct u32_u64_u32_f32_f32_pair_triple_map x);
bool u32_u64_u32_f32_f32_pair_triple_map_equal(struct u32_u64_u32_f32_f32_pair_triple_map a, struct u32_u64_u32_f32_f32_pair_triple_map b);
int u32_u64_u32_f32_f32_pair_triple_map_compare(struct u32_u64_u32_f32_f32_pair_triple_map a, struct u32_u64_u32_f32_f32_pair_triple_map b);
struct u64_u32_f32_f32_pair_triple u64_u32_f32_f32_pair_triple_clone(struct u64_u32_f32_f32_pair_triple x);
bool u64_u32_f32_f32_pair_triple_equal(struct u64_u32_f32_f32_pair_triple a, struct u64_u32_f32_f32_pair_triple b);
int u64_u32_f32_f32_pair_triple_compare(struct u64_u32_f32_f32_pair_triple a, struct u64_u32_f32_f32_pair_triple b);
struct u32_u32_u32_slice_option_triple_map u32_u32_u32_slice_option_triple_map_clone(struct u32_u32_u32_slice_option_triple_map x);
bool u32_u32_u32_slice_option_triple_map_equal(struct u32_u32_u32_slice_option_triple_map a, struct u32_u32_u32_slice_option_triple_map b);
int u32_u32_u32_slice_option_triple_map_compare(struct u32_u32_u32_slice_option_triple_map a, struct u32_u32_u32_slice_option_triple_map b);
struct u32_u32_slice_option_triple u32_u32_slice_option_triple_clone(struct u32_u32_slice_option_triple x);
bool u32_u32_slice_option_triple_equal(struct u32_u32_slice_option_triple a, struct u32_u32_slice_option_triple b);
int u32_u32_slice_option_triple_compare(struct u32_u32_slice_option_triple a, struct u32_u32_slice_option_triple b);
struct u32_u32_f32_f32_pair_pair_map u32_u32_f32_f32_pair_pair_map_clone(struct u32_u32_f32_f32_pair_pair_map x);
bool u32_u32_f32_f32_pair_pair_map_equal(struct u32_u32_f32_f32_pair_pair_map a, struct u32_u32_f32_f32_pair_pair_map b);
int u32_u32_f32_f32_pair_pair_map_compare(struct u32_u32_f32_f32_pair_pair_map a, struct u32_u32_f32_f32_pair_pair_map b);
struct u32_f32_f32_pair_pair u32_f32_f32_pair_pair_clone(struct u32_f32_f32_pair_pair x);
bool u32_f32_f32_pair_pair_equal(struct u32_f32_f32_pair_pair a, struct u32_f32_f32_pair_pair b);
int u32_f32_f32_pair_pair_compare(struct u32_f32_f32_pair_pair a, struct u32_f32_f32_pair_pair b);
struct slice_u64_set_map slice_u64_set_map_clone(struct slice_u64_set_map x);
bool slice_u64_set_map_equal(struct slice_u64_set_map a, struct slice_u64_set_map b);
int slice_u64_set_map_compare(struct slice_u64_set_map a, struct slice_u64_set_map b);
struct u32_slice_slice_triple_list u32_slice_slice_triple_list_clone(struct u32_slice_slice_triple_list x);
bool u32_slice_slice_triple_list_equal(struct u32_slice_slice_triple_list a, struct u32_slice_slice_triple_list b);
int u32_slice_slice_triple_list_compare(struct u32_slice_slice_triple_list a, struct u32_slice_slice_triple_list b);
struct u32_slice_slice_triple u32_slice_slice_triple_clone(const struct u32_slice_slice_triple *x);
bool u32_slice_slice_triple_equal(const struct u32_slice_slice_triple *a, const struct u32_slice_slice_triple *b);
int u32_slice_slice_triple_compare(const struct u32_slice_slice_triple *a, const struct u32_slice_slice_triple *b);
struct u32_u64_u32_pair_map u32_u64_u32_pair_map_clone(struct u32_u64_u32_pair_map x);
bool u32_u64_u32_pair_map_equal(struct u32_u64_u32_pair_map a, struct u32_u64_u32_pair_map b);
int u32_u64_u32_pair_map_compare(struct u32_u64_u32_pair_map a, struct u32_u64_u32_pair_map b);
struct u64_u32_set_map u64_u32_set_map_clone(struct u64_u32_set_map x);
bool u64_u32_set_map_equal(struct u64_u32_set_map a, struct u64_u32_set_map b);
int u64_u32_set_map_compare(struct u64_u32_set_map a, struct u64_u32_set_map b);
struct slice_u32_set_map slice_u32_set_map_clone(struct slice_u32_set_map x);
bool slice_u32_set_map_equal(struct slice_u32_set_map a, struct slice_u32_set_map b);
int slice_u32_set_map_compare(struct slice_u32_set_map a, struct slice_u32_set_map b);
struct u32_slice_option_x2_map u32_slice_option_x2_map_clone(struct u32_slice_option_x2_map x);
bool u32_slice_option_x2_map_equal(struct u32_slice_option_x2_map a, struct u32_slice_option_x2_map b);
int u32_slice_option_x2_map_compare(struct u32_slice_option_x2_map a, struct u32_slice_option_x2_map b);
struct u32_f32_x4_pair u32_f32_x4_pair_clone(const struct u32_f32_x4_pair *x);
bool u32_f32_x4_pair_equal(const struct u32_f32_x4_pair *a, const struct u32_f32_x4_pair *b);
int u32_f32_x4_pair_compare(const struct u32_f32_x4_pair *a, const struct u32_f32_x4_pair *b);
struct u64_bool_pair_option u64_bool_pair_option_clone(struct u64_bool_pair_option x);
bool u64_bool_pair_option_equal(struct u64_bool_pair_option a, struct u64_bool_pair_option b);
int u64_bool_pair_option_compare(struct u64_bool_pair_option a, struct u64_bool_pair_option b);
struct u64_size_u8_x32_pair_map u64_size_u8_x32_pair_map_clone(struct u64_size_u8_x32_pair_map x);
bool u64_size_u8_x32_pair_map_equal(struct u64_size_u8_x32_pair_map a, struct u64_size_u8_x32_pair_map b);
int u64_size_u8_x32_pair_map_compare(struct u64_size_u8_x32_pair_map a, struct u64_size_u8_x32_pair_map b);
struct size_u8_x32_pair size_u8_x32_pair_clone(const struct size_u8_x32_pair *x);
bool size_u8_x32_pair_equal(const struct size_u8_x32_pair *a, const struct size_u8_x32_pair *b);
int size_u8_x32_pair_compare(const struct size_u8_x32_pair *a, const struct size_u8_x32_pair *b);
struct size_x4 size_x4_clone(const struct size_x4 *x);
bool size_x4_equal(const struct size_x4 *a, const struct size_x4 *b);
int size_x4_compare(const struct size_x4 *a, const struct size_x4 *b);
struct u32_u8_pair_size_map u32_u8_pair_size_map_clone(struct u32_u8_pair_size_map x);
bool u32_u8_pair_size_map_equal(struct u32_u8_pair_size_map a, struct u32_u8_pair_size_map b);
int u32_u8_pair_size_map_compare(struct u32_u8_pair_size_map a, struct u32_u8_pair_size_map b);
struct u32_u8_pair_list_set u32_u8_pair_list_set_clone(struct u32_u8_pair_list_set x);
bool u32_u8_pair_list_set_equal(struct u32_u8_pair_list_set a, struct u32_u8_pair_list_set b);
int u32_u8_pair_list_set_compare(struct u32_u8_pair_list_set a, struct u32_u8_pair_list_set b);
struct u8_u64_pair_slice_u32_x2_pair_map u8_u64_pair_slice_u32_x2_pair_map_clone(struct u8_u64_pair_slice_u32_x2_pair_map x);
bool u8_u64_pair_slice_u32_x2_pair_map_equal(struct u8_u64_pair_slice_u32_x2_pair_map a, struct u8_u64_pair_slice_u32_x2_pair_map b);
int u8_u64_pair_slice_u32_x2_pair_map_compare(struct u8_u64_pair_slice_u32_x2_pair_map a, struct u8_u64_pair_slice_u32_x2_pair_map b);
struct u8_u64_pair u8_u64_pair_clone(struct u8_u64_pair x);
bool u8_u64_pair_equal(struct u8_u64_pair a, struct u8_u64_pair b);
int u8_u64_pair_compare(struct u8_u64_pair a, struct u8_u64_pair b);
struct slice_u32_x2_pair slice_u32_x2_pair_clone(const struct slice_u32_x2_pair *x);
bool slice_u32_x2_pair_equal(const struct slice_u32_x2_pair *a, const struct slice_u32_x2_pair *b);
int slice_u32_x2_pair_compare(const struct slice_u32_x2_pair *a, const struct slice_u32_x2_pair *b);
struct u32_u32_x2_pair u32_u32_x2_pair_clone(const struct u32_u32_x2_pair *x);
bool u32_u32_x2_pair_equal(const struct u32_u32_x2_pair *a, const struct u32_u32_x2_pair *b);
int u32_u32_x2_pair_compare(const struct u32_u32_x2_pair *a, const struct u32_u32_x2_pair *b);
struct u32_u32_x2_pair_list u32_u32_x2_pair_list_clone(struct u32_u32_x2_pair_list x);
bool u32_u32_x2_pair_list_equal(struct u32_u32_x2_pair_list a, struct u32_u32_x2_pair_list b);
int u32_u32_x2_pair_list_compare(struct u32_u32_x2_pair_list a, struct u32_u32_x2_pair_list b);
struct u32_u32_x2_pair_list_option u32_u32_x2_pair_list_option_clone(struct u32_u32_x2_pair_list_option x);
bool u32_u32_x2_pair_list_option_equal(struct u32_u32_x2_pair_list_option a, struct u32_u32_x2_pair_list_option b);
int u32_u32_x2_pair_list_option_compare(struct u32_u32_x2_pair_list_option a, struct u32_u32_x2_pair_list_option b);
struct u64_option_x2 u64_option_x2_clone(const struct u64_option_x2 *x);
bool u64_option_x2_equal(const struct u64_option_x2 *a, const struct u64_option_x2 *b);
int u64_option_x2_compare(const struct u64_option_x2 *a, const struct u64_option_x2 *b);
struct f32_x2_list_option f32_x2_list_option_clone(struct f32_x2_list_option x);
bool f32_x2_list_option_equal(struct f32_x2_list_option a, struct f32_x2_list_option b);
int f32_x2_list_option_compare(struct f32_x2_list_option a, struct f32_x2_list_option b);
struct f32_i32_x2_pair f32_i32_x2_pair_clone(const struct f32_i32_x2_pair *x);
bool f32_i32_x2_pair_equal(const struct f32_i32_x2_pair *a, const struct f32_i32_x2_pair *b);
int f32_i32_x2_pair_compare(const struct f32_i32_x2_pair *a, const struct f32_i32_x2_pair *b);
struct i32_i32_pair_option i32_i32_pair_option_clone(struct i32_i32_pair_option x);
bool i32_i32_pair_option_equal(struct i32_i32_pair_option a, struct i32_i32_pair_option b);
int i32_i32_pair_option_compare(struct i32_i32_pair_option a, struct i32_i32_pair_option b);
struct i8_size_pair i8_size_pair_clone(struct i8_size_pair x);
bool i8_size_pair_equal(struct i8_size_pair a, struct i8_size_pair b);
int i8_size_pair_compare(struct i8_size_pair a, struct i8_size_pair b);
struct i8_size_pair_option i8_size_pair_option_clone(struct i8_size_pair_option x);
bool i8_size_pair_option_equal(struct i8_size_pair_option a, struct i8_size_pair_option b);
int i8_size_pair_option_compare(struct i8_size_pair_option a, struct i8_size_pair_option b);
struct i32_mut_x2 i32_mut_x2_clone(const struct i32_mut_x2 *x);
bool i32_mut_x2_equal(const struct i32_mut_x2 *a, const struct i32_mut_x2 *b);
int i32_mut_x2_compare(const struct i32_mut_x2 *a, const struct i32_mut_x2 *b);
struct i32_x4_i32_option_x4_pair_option i32_x4_i32_option_x4_pair_option_clone(struct i32_x4_i32_option_x4_pair_option x);
bool i32_x4_i32_option_x4_pair_option_equal(struct i32_x4_i32_option_x4_pair_option a, struct i32_x4_i32_option_x4_pair_option b);
int i32_x4_i32_option_x4_pair_option_compare(struct i32_x4_i32_option_x4_pair_option a, struct i32_x4_i32_option_x4_pair_option b);
struct slice_option_x1 slice_option_x1_clone(const struct slice_option_x1 *x);
bool slice_option_x1_equal(const struct slice_option_x1 *a, const struct slice_option_x1 *b);
int slice_option_x1_compare(const struct slice_option_x1 *a, const struct slice_option_x1 *b);
struct slice_u32_x2_pair_list slice_u32_x2_pair_list_clone(struct slice_u32_x2_pair_list x);
bool slice_u32_x2_pair_list_equal(struct slice_u32_x2_pair_list a, struct slice_u32_x2_pair_list b);
int slice_u32_x2_pair_list_compare(struct slice_u32_x2_pair_list a, struct slice_u32_x2_pair_list b);
struct u32_x3_option u32_x3_option_clone(struct u32_x3_option x);
bool u32_x3_option_equal(struct u32_x3_option a, struct u32_x3_option b);
int u32_x3_option_compare(struct u32_x3_option a, struct u32_x3_option b);
struct u8_x27 u8_x27_clone(const struct u8_x27 *x);
bool u8_x27_equal(const struct u8_x27 *a, const struct u8_x27 *b);
int u8_x27_compare(const struct u8_x27 *a, const struct u8_x27 *b);
struct size_range_size_range_pair_list size_range_size_range_pair_list_clone(struct size_range_size_range_pair_list x);
bool size_range_size_range_pair_list_equal(struct size_range_size_range_pair_list a, struct size_range_size_range_pair_list b);
int size_range_size_range_pair_list_compare(struct size_range_size_range_pair_list a, struct size_range_size_range_pair_list b);
struct size_range_size_range_pair size_range_size_range_pair_clone(struct size_range_size_range_pair x);
bool size_range_size_range_pair_equal(struct size_range_size_range_pair a, struct size_range_size_range_pair b);
int size_range_size_range_pair_compare(struct size_range_size_range_pair a, struct size_range_size_range_pair b);
struct size_range_slice_pair_list size_range_slice_pair_list_clone(struct size_range_slice_pair_list x);
bool size_range_slice_pair_list_equal(struct size_range_slice_pair_list a, struct size_range_slice_pair_list b);
int size_range_slice_pair_list_compare(struct size_range_slice_pair_list a, struct size_range_slice_pair_list b);
struct size_range_slice_pair size_range_slice_pair_clone(struct size_range_slice_pair x);
bool size_range_slice_pair_equal(struct size_range_slice_pair a, struct size_range_slice_pair b);
int size_range_slice_pair_compare(struct size_range_slice_pair a, struct size_range_slice_pair b);
struct size_range_scalar_pair_list size_range_scalar_pair_list_clone(struct size_range_scalar_pair_list x);
bool size_range_scalar_pair_list_equal(struct size_range_scalar_pair_list a, struct size_range_scalar_pair_list b);
int size_range_scalar_pair_list_compare(struct size_range_scalar_pair_list a, struct size_range_scalar_pair_list b);
struct size_range_scalar_pair size_range_scalar_pair_clone(struct size_range_scalar_pair x);
bool size_range_scalar_pair_equal(struct size_range_scalar_pair a, struct size_range_scalar_pair b);
int size_range_scalar_pair_compare(struct size_range_scalar_pair a, struct size_range_scalar_pair b);
struct size_slice_pair_option size_slice_pair_option_clone(struct size_slice_pair_option x);
bool size_slice_pair_option_equal(struct size_slice_pair_option a, struct size_slice_pair_option b);
int size_slice_pair_option_compare(struct size_slice_pair_option a, struct size_slice_pair_option b);
struct u8_size_pair u8_size_pair_clone(struct u8_size_pair x);
bool u8_size_pair_equal(struct u8_size_pair a, struct u8_size_pair b);
int u8_size_pair_compare(struct u8_size_pair a, struct u8_size_pair b);
struct u8_size_pair_option u8_size_pair_option_clone(struct u8_size_pair_option x);
bool u8_size_pair_option_equal(struct u8_size_pair_option a, struct u8_size_pair_option b);
int u8_size_pair_option_compare(struct u8_size_pair_option a, struct u8_size_pair_option b);
struct size_range_bool_pair size_range_bool_pair_clone(struct size_range_bool_pair x);
bool size_range_bool_pair_equal(struct size_range_bool_pair a, struct size_range_bool_pair b);
int size_range_bool_pair_compare(struct size_range_bool_pair a, struct size_range_bool_pair b);
struct size_range_bool_pair_option size_range_bool_pair_option_clone(struct size_range_bool_pair_option x);
bool size_range_bool_pair_option_equal(struct size_range_bool_pair_option a, struct size_range_bool_pair_option b);
int size_range_bool_pair_option_compare(struct size_range_bool_pair_option a, struct size_range_bool_pair_option b);
struct u8_size_slice_triple u8_size_slice_triple_clone(struct u8_size_slice_triple x);
bool u8_size_slice_triple_equal(struct u8_size_slice_triple a, struct u8_size_slice_triple b);
int u8_size_slice_triple_compare(struct u8_size_slice_triple a, struct u8_size_slice_triple b);
struct u8_size_slice_triple_option u8_size_slice_triple_option_clone(struct u8_size_slice_triple_option x);
bool u8_size_slice_triple_option_equal(struct u8_size_slice_triple_option a, struct u8_size_slice_triple_option b);
int u8_size_slice_triple_option_compare(struct u8_size_slice_triple_option a, struct u8_size_slice_triple_option b);
struct size_range_list_bool_pair size_range_list_bool_pair_clone(const struct size_range_list_bool_pair *x);
bool size_range_list_bool_pair_equal(const struct size_range_list_bool_pair *a, const struct size_range_list_bool_pair *b);
int size_range_list_bool_pair_compare(const struct size_range_list_bool_pair *a, const struct size_range_list_bool_pair *b);
struct size_range_u8_slice_triple_list size_range_u8_slice_triple_list_clone(struct size_range_u8_slice_triple_list x);
bool size_range_u8_slice_triple_list_equal(struct size_range_u8_slice_triple_list a, struct size_range_u8_slice_triple_list b);
int size_range_u8_slice_triple_list_compare(struct size_range_u8_slice_triple_list a, struct size_range_u8_slice_triple_list b);
struct size_range_u8_slice_triple size_range_u8_slice_triple_clone(const struct size_range_u8_slice_triple *x);
bool size_range_u8_slice_triple_equal(const struct size_range_u8_slice_triple *a, const struct size_range_u8_slice_triple *b);
int size_range_u8_slice_triple_compare(const struct size_range_u8_slice_triple *a, const struct size_range_u8_slice_triple *b);
struct slice_size_range_list_size_range_option_triple_list slice_size_range_list_size_range_option_triple_list_clone(struct slice_size_range_list_size_range_option_triple_list x);
bool slice_size_range_list_size_range_option_triple_list_equal(struct slice_size_range_list_size_range_option_triple_list a, struct slice_size_range_list_size_range_option_triple_list b);
int slice_size_range_list_size_range_option_triple_list_compare(struct slice_size_range_list_size_range_option_triple_list a, struct slice_size_range_list_size_range_option_triple_list b);
struct slice_size_range_list_size_range_option_triple slice_size_range_list_size_range_option_triple_clone(const struct slice_size_range_list_size_range_option_triple *x);
bool slice_size_range_list_size_range_option_triple_equal(const struct slice_size_range_list_size_range_option_triple *a, const struct slice_size_range_list_size_range_option_triple *b);
int slice_size_range_list_size_range_option_triple_compare(const struct slice_size_range_list_size_range_option_triple *a, const struct slice_size_range_list_size_range_option_triple *b);
struct size_range_slice_pair_list_size_range_list_pair size_range_slice_pair_list_size_range_list_pair_clone(const struct size_range_slice_pair_list_size_range_list_pair *x);
bool size_range_slice_pair_list_size_range_list_pair_equal(const struct size_range_slice_pair_list_size_range_list_pair *a, const struct size_range_slice_pair_list_size_range_list_pair *b);
int size_range_slice_pair_list_size_range_list_pair_compare(const struct size_range_slice_pair_list_size_range_list_pair *a, const struct size_range_slice_pair_list_size_range_list_pair *b);
struct size_range_slice_pair_list_size_range_option_pair size_range_slice_pair_list_size_range_option_pair_clone(const struct size_range_slice_pair_list_size_range_option_pair *x);
bool size_range_slice_pair_list_size_range_option_pair_equal(const struct size_range_slice_pair_list_size_range_option_pair *a, const struct size_range_slice_pair_list_size_range_option_pair *b);
int size_range_slice_pair_list_size_range_option_pair_compare(const struct size_range_slice_pair_list_size_range_option_pair *a, const struct size_range_slice_pair_list_size_range_option_pair *b);
struct size_range_slice_pair_list_size_range_list_pair_option size_range_slice_pair_list_size_range_list_pair_option_clone(struct size_range_slice_pair_list_size_range_list_pair_option x);
bool size_range_slice_pair_list_size_range_list_pair_option_equal(struct size_range_slice_pair_list_size_range_list_pair_option a, struct size_range_slice_pair_list_size_range_list_pair_option b);
int size_range_slice_pair_list_size_range_list_pair_option_compare(struct size_range_slice_pair_list_size_range_list_pair_option a, struct size_range_slice_pair_list_size_range_list_pair_option b);
struct size_scalar_pair_list size_scalar_pair_list_clone(struct size_scalar_pair_list x);
bool size_scalar_pair_list_equal(struct size_scalar_pair_list a, struct size_scalar_pair_list b);
int size_scalar_pair_list_compare(struct size_scalar_pair_list a, struct size_scalar_pair_list b);
struct size_scalar_pair size_scalar_pair_clone(struct size_scalar_pair x);
bool size_scalar_pair_equal(struct size_scalar_pair a, struct size_scalar_pair b);
int size_scalar_pair_compare(struct size_scalar_pair a, struct size_scalar_pair b);
struct size_size_range_pair_list size_size_range_pair_list_clone(struct size_size_range_pair_list x);
bool size_size_range_pair_list_equal(struct size_size_range_pair_list a, struct size_size_range_pair_list b);
int size_size_range_pair_list_compare(struct size_size_range_pair_list a, struct size_size_range_pair_list b);
struct size_bool_pair_list size_bool_pair_list_clone(struct size_bool_pair_list x);
bool size_bool_pair_list_equal(struct size_bool_pair_list a, struct size_bool_pair_list b);
int size_bool_pair_list_compare(struct size_bool_pair_list a, struct size_bool_pair_list b);
struct size_size_range_pair_option size_size_range_pair_option_clone(struct size_size_range_pair_option x);
bool size_size_range_pair_option_equal(struct size_size_range_pair_option a, struct size_size_range_pair_option b);
int size_size_range_pair_option_compare(struct size_size_range_pair_option a, struct size_size_range_pair_option b);
struct scalar_size_pair_option scalar_size_pair_option_clone(struct scalar_size_pair_option x);
bool scalar_size_pair_option_equal(struct scalar_size_pair_option a, struct scalar_size_pair_option b);
int scalar_size_pair_option_compare(struct scalar_size_pair_option a, struct scalar_size_pair_option b);
struct size_i8_size_triple_list size_i8_size_triple_list_clone(struct size_i8_size_triple_list x);
bool size_i8_size_triple_list_equal(struct size_i8_size_triple_list a, struct size_i8_size_triple_list b);
int size_i8_size_triple_list_compare(struct size_i8_size_triple_list a, struct size_i8_size_triple_list b);
struct size_i8_size_triple size_i8_size_triple_clone(struct size_i8_size_triple x);
bool size_i8_size_triple_equal(struct size_i8_size_triple a, struct size_i8_size_triple b);
int size_i8_size_triple_compare(struct size_i8_size_triple a, struct size_i8_size_triple b);
struct slice_option_x4 slice_option_x4_clone(const struct slice_option_x4 *x);
bool slice_option_x4_equal(const struct slice_option_x4 *a, const struct slice_option_x4 *b);
int slice_option_x4_compare(const struct slice_option_x4 *a, const struct slice_option_x4 *b);
struct slice_option_x8 slice_option_x8_clone(const struct slice_option_x8 *x);
bool slice_option_x8_equal(const struct slice_option_x8 *a, const struct slice_option_x8 *b);
int slice_option_x8_compare(const struct slice_option_x8 *a, const struct slice_option_x8 *b);
struct f64_list_option f64_list_option_clone(struct f64_list_option x);
bool f64_list_option_equal(struct f64_list_option a, struct f64_list_option b);
int f64_list_option_compare(struct f64_list_option a, struct f64_list_option b);
struct bool_u8_pair bool_u8_pair_clone(struct bool_u8_pair x);
bool bool_u8_pair_equal(struct bool_u8_pair a, struct bool_u8_pair b);
int bool_u8_pair_compare(struct bool_u8_pair a, struct bool_u8_pair b);
struct f64_f64_pair_f64_f64_pair_pair f64_f64_pair_f64_f64_pair_pair_clone(struct f64_f64_pair_f64_f64_pair_pair x);
bool f64_f64_pair_f64_f64_pair_pair_equal(struct f64_f64_pair_f64_f64_pair_pair a, struct f64_f64_pair_f64_f64_pair_pair b);
int f64_f64_pair_f64_f64_pair_pair_compare(struct f64_f64_pair_f64_f64_pair_pair a, struct f64_f64_pair_f64_f64_pair_pair b);
struct f64_f64_pair_f64_f64_pair_pair_option f64_f64_pair_f64_f64_pair_pair_option_clone(struct f64_f64_pair_f64_f64_pair_pair_option x);
bool f64_f64_pair_f64_f64_pair_pair_option_equal(struct f64_f64_pair_f64_f64_pair_pair_option a, struct f64_f64_pair_f64_f64_pair_pair_option b);
int f64_f64_pair_f64_f64_pair_pair_option_compare(struct f64_f64_pair_f64_f64_pair_pair_option a, struct f64_f64_pair_f64_f64_pair_pair_option b);
struct f32_x2_x5 f32_x2_x5_clone(const struct f32_x2_x5 *x);
bool f32_x2_x5_equal(const struct f32_x2_x5 *a, const struct f32_x2_x5 *b);
int f32_x2_x5_compare(const struct f32_x2_x5 *a, const struct f32_x2_x5 *b);
struct u32_u32_pair_slice_result u32_u32_pair_slice_result_clone(const struct u32_u32_pair_slice_result *x);
bool u32_u32_pair_slice_result_equal(const struct u32_u32_pair_slice_result *a, const struct u32_u32_pair_slice_result *b);
int u32_u32_pair_slice_result_compare(const struct u32_u32_pair_slice_result *a, const struct u32_u32_pair_slice_result *b);
struct f64_list_list f64_list_list_clone(struct f64_list_list x);
bool f64_list_list_equal(struct f64_list_list a, struct f64_list_list b);
int f64_list_list_compare(struct f64_list_list a, struct f64_list_list b);
struct slice_u16_option_pair_option slice_u16_option_pair_option_clone(struct slice_u16_option_pair_option x);
bool slice_u16_option_pair_option_equal(struct slice_u16_option_pair_option a, struct slice_u16_option_pair_option b);
int slice_u16_option_pair_option_compare(struct slice_u16_option_pair_option a, struct slice_u16_option_pair_option b);
struct unit_u32_slice_pair_result unit_u32_slice_pair_result_clone(const struct unit_u32_slice_pair_result *x);
bool unit_u32_slice_pair_result_equal(const struct unit_u32_slice_pair_result *a, const struct unit_u32_slice_pair_result *b);
int unit_u32_slice_pair_result_compare(const struct unit_u32_slice_pair_result *a, const struct unit_u32_slice_pair_result *b);
struct unit_u32_slice_pair_result_option unit_u32_slice_pair_result_option_clone(struct unit_u32_slice_pair_result_option x);
bool unit_u32_slice_pair_result_option_equal(struct unit_u32_slice_pair_result_option a, struct unit_u32_slice_pair_result_option b);
int unit_u32_slice_pair_result_option_compare(struct unit_u32_slice_pair_result_option a, struct unit_u32_slice_pair_result_option b);
struct slice_slice_pair_json_map slice_slice_pair_json_map_clone(struct slice_slice_pair_json_map x);
bool slice_slice_pair_json_map_equal(struct slice_slice_pair_json_map a, struct slice_slice_pair_json_map b);
int slice_slice_pair_json_map_compare(struct slice_slice_pair_json_map a, struct slice_slice_pair_json_map b);
struct json_slice_result json_slice_result_clone(const struct json_slice_result *x);
bool json_slice_result_equal(const struct json_slice_result *a, const struct json_slice_result *b);
int json_slice_result_compare(const struct json_slice_result *a, const struct json_slice_result *b);
struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_clone(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *x);
bool slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_equal(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *a, const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *b);
int slice_slice_slice_json_map_slice_u8_list_pair_list_tuple_compare(const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *a, const struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple *b);
struct u8_x4_list u8_x4_list_clone(struct u8_x4_list x);
bool u8_x4_list_equal(struct u8_x4_list a, struct u8_x4_list b);
int u8_x4_list_compare(struct u8_x4_list a, struct u8_x4_list b);
struct i32_u64_pair i32_u64_pair_clone(struct i32_u64_pair x);
bool i32_u64_pair_equal(struct i32_u64_pair a, struct i32_u64_pair b);
int i32_u64_pair_compare(struct i32_u64_pair a, struct i32_u64_pair b);
struct slice_u8_x32_pair slice_u8_x32_pair_clone(const struct slice_u8_x32_pair *x);
bool slice_u8_x32_pair_equal(const struct slice_u8_x32_pair *a, const struct slice_u8_x32_pair *b);
int slice_u8_x32_pair_compare(const struct slice_u8_x32_pair *a, const struct slice_u8_x32_pair *b);
struct size_size_slice_triple_option size_size_slice_triple_option_clone(struct size_size_slice_triple_option x);
bool size_size_slice_triple_option_equal(struct size_size_slice_triple_option a, struct size_size_slice_triple_option b);
int size_size_slice_triple_option_compare(struct size_size_slice_triple_option a, struct size_size_slice_triple_option b);
struct size_size_slice_slice_tuple size_size_slice_slice_tuple_clone(const struct size_size_slice_slice_tuple *x);
bool size_size_slice_slice_tuple_equal(const struct size_size_slice_slice_tuple *a, const struct size_size_slice_slice_tuple *b);
int size_size_slice_slice_tuple_compare(const struct size_size_slice_slice_tuple *a, const struct size_size_slice_slice_tuple *b);
struct size_size_slice_slice_tuple_option size_size_slice_slice_tuple_option_clone(struct size_size_slice_slice_tuple_option x);
bool size_size_slice_slice_tuple_option_equal(struct size_size_slice_slice_tuple_option a, struct size_size_slice_slice_tuple_option b);
int size_size_slice_slice_tuple_option_compare(struct size_size_slice_slice_tuple_option a, struct size_size_slice_slice_tuple_option b);
struct size_size_slice_triple_list_option size_size_slice_triple_list_option_clone(struct size_size_slice_triple_list_option x);
bool size_size_slice_triple_list_option_equal(struct size_size_slice_triple_list_option a, struct size_size_slice_triple_list_option b);
int size_size_slice_triple_list_option_compare(struct size_size_slice_triple_list_option a, struct size_size_slice_triple_list_option b);
struct json_option_json_json_list_triple json_option_json_json_list_triple_clone(const struct json_option_json_json_list_triple *x);
bool json_option_json_json_list_triple_equal(const struct json_option_json_json_list_triple *a, const struct json_option_json_json_list_triple *b);
int json_option_json_json_list_triple_compare(const struct json_option_json_json_list_triple *a, const struct json_option_json_json_list_triple *b);
struct slice_u32_slice_triple slice_u32_slice_triple_clone(const struct slice_u32_slice_triple *x);
bool slice_u32_slice_triple_equal(const struct slice_u32_slice_triple *a, const struct slice_u32_slice_triple *b);
int slice_u32_slice_triple_compare(const struct slice_u32_slice_triple *a, const struct slice_u32_slice_triple *b);
struct slice_u32_slice_triple_option slice_u32_slice_triple_option_clone(struct slice_u32_slice_triple_option x);
bool slice_u32_slice_triple_option_equal(struct slice_u32_slice_triple_option a, struct slice_u32_slice_triple_option b);
int slice_u32_slice_triple_option_compare(struct slice_u32_slice_triple_option a, struct slice_u32_slice_triple_option b);
struct order_option order_option_clone(struct order_option x);
bool order_option_equal(struct order_option a, struct order_option b);
int order_option_compare(struct order_option a, struct order_option b);
struct regex_ref_list regex_ref_list_clone(struct regex_ref_list x);
bool regex_ref_list_equal(struct regex_ref_list a, struct regex_ref_list b);
int regex_ref_list_compare(struct regex_ref_list a, struct regex_ref_list b);
struct slice_slice_json_triple slice_slice_json_triple_clone(const struct slice_slice_json_triple *x);
bool slice_slice_json_triple_equal(const struct slice_slice_json_triple *a, const struct slice_slice_json_triple *b);
int slice_slice_json_triple_compare(const struct slice_slice_json_triple *a, const struct slice_slice_json_triple *b);
struct slice_slice_json_triple_option slice_slice_json_triple_option_clone(struct slice_slice_json_triple_option x);
bool slice_slice_json_triple_option_equal(struct slice_slice_json_triple_option a, struct slice_slice_json_triple_option b);
int slice_slice_json_triple_option_compare(struct slice_slice_json_triple_option a, struct slice_slice_json_triple_option b);
struct slice_slice_list_option_pair_list slice_slice_list_option_pair_list_clone(struct slice_slice_list_option_pair_list x);
bool slice_slice_list_option_pair_list_equal(struct slice_slice_list_option_pair_list a, struct slice_slice_list_option_pair_list b);
int slice_slice_list_option_pair_list_compare(struct slice_slice_list_option_pair_list a, struct slice_slice_list_option_pair_list b);
struct slice_slice_list_option_pair slice_slice_list_option_pair_clone(const struct slice_slice_list_option_pair *x);
bool slice_slice_list_option_pair_equal(const struct slice_slice_list_option_pair *a, const struct slice_slice_list_option_pair *b);
int slice_slice_list_option_pair_compare(const struct slice_slice_list_option_pair *a, const struct slice_slice_list_option_pair *b);
struct slice_slice_list_map_option slice_slice_list_map_option_clone(struct slice_slice_list_map_option x);
bool slice_slice_list_map_option_equal(struct slice_slice_list_map_option a, struct slice_slice_list_map_option b);
int slice_slice_list_map_option_compare(struct slice_slice_list_map_option a, struct slice_slice_list_map_option b);
struct slice_slice_slice_pair_option_pair slice_slice_slice_pair_option_pair_clone(const struct slice_slice_slice_pair_option_pair *x);
bool slice_slice_slice_pair_option_pair_equal(const struct slice_slice_slice_pair_option_pair *a, const struct slice_slice_slice_pair_option_pair *b);
int slice_slice_slice_pair_option_pair_compare(const struct slice_slice_slice_pair_option_pair *a, const struct slice_slice_slice_pair_option_pair *b);
struct slice_slice_slice_pair_option_pair_option slice_slice_slice_pair_option_pair_option_clone(struct slice_slice_slice_pair_option_pair_option x);
bool slice_slice_slice_pair_option_pair_option_equal(struct slice_slice_slice_pair_option_pair_option a, struct slice_slice_slice_pair_option_pair_option b);
int slice_slice_slice_pair_option_pair_option_compare(struct slice_slice_slice_pair_option_pair_option a, struct slice_slice_slice_pair_option_pair_option b);
struct bool_bool_pair_slice_u32_u32_slice_tuple bool_bool_pair_slice_u32_u32_slice_tuple_clone(const struct bool_bool_pair_slice_u32_u32_slice_tuple *x);
bool bool_bool_pair_slice_u32_u32_slice_tuple_equal(const struct bool_bool_pair_slice_u32_u32_slice_tuple *a, const struct bool_bool_pair_slice_u32_u32_slice_tuple *b);
int bool_bool_pair_slice_u32_u32_slice_tuple_compare(const struct bool_bool_pair_slice_u32_u32_slice_tuple *a, const struct bool_bool_pair_slice_u32_u32_slice_tuple *b);
struct json_ref_list json_ref_list_clone(struct json_ref_list x);
bool json_ref_list_equal(struct json_ref_list a, struct json_ref_list b);
int json_ref_list_compare(struct json_ref_list a, struct json_ref_list b);
struct u32_size_list_map u32_size_list_map_clone(struct u32_size_list_map x);
bool u32_size_list_map_equal(struct u32_size_list_map a, struct u32_size_list_map b);
int u32_size_list_map_compare(struct u32_size_list_map a, struct u32_size_list_map b);
struct slice_set_list_slice_set_list_pair slice_set_list_slice_set_list_pair_clone(const struct slice_set_list_slice_set_list_pair *x);
bool slice_set_list_slice_set_list_pair_equal(const struct slice_set_list_slice_set_list_pair *a, const struct slice_set_list_slice_set_list_pair *b);
int slice_set_list_slice_set_list_pair_compare(const struct slice_set_list_slice_set_list_pair *a, const struct slice_set_list_slice_set_list_pair *b);
struct slice_size_range_pair_list slice_size_range_pair_list_clone(struct slice_size_range_pair_list x);
bool slice_size_range_pair_list_equal(struct slice_size_range_pair_list a, struct slice_size_range_pair_list b);
int slice_size_range_pair_list_compare(struct slice_size_range_pair_list a, struct slice_size_range_pair_list b);
struct slice_size_range_pair slice_size_range_pair_clone(struct slice_size_range_pair x);
bool slice_size_range_pair_equal(struct slice_size_range_pair a, struct slice_size_range_pair b);
int slice_size_range_pair_compare(struct slice_size_range_pair a, struct slice_size_range_pair b);
struct size_size_pair_set_size_size_pair_set_pair size_size_pair_set_size_size_pair_set_pair_clone(const struct size_size_pair_set_size_size_pair_set_pair *x);
bool size_size_pair_set_size_size_pair_set_pair_equal(const struct size_size_pair_set_size_size_pair_set_pair *a, const struct size_size_pair_set_size_size_pair_set_pair *b);
int size_size_pair_set_size_size_pair_set_pair_compare(const struct size_size_pair_set_size_size_pair_set_pair *a, const struct size_size_pair_set_size_size_pair_set_pair *b);
struct u8_list_option_slice_result u8_list_option_slice_result_clone(const struct u8_list_option_slice_result *x);
bool u8_list_option_slice_result_equal(const struct u8_list_option_slice_result *a, const struct u8_list_option_slice_result *b);
int u8_list_option_slice_result_compare(const struct u8_list_option_slice_result *a, const struct u8_list_option_slice_result *b);
struct f64_f64_f64_option_triple f64_f64_f64_option_triple_clone(struct f64_f64_f64_option_triple x);
bool f64_f64_f64_option_triple_equal(struct f64_f64_f64_option_triple a, struct f64_f64_f64_option_triple b);
int f64_f64_f64_option_triple_compare(struct f64_f64_f64_option_triple a, struct f64_f64_f64_option_triple b);
struct slice_bool_bool_triple_option slice_bool_bool_triple_option_clone(struct slice_bool_bool_triple_option x);
bool slice_bool_bool_triple_option_equal(struct slice_bool_bool_triple_option a, struct slice_bool_bool_triple_option b);
int slice_bool_bool_triple_option_compare(struct slice_bool_bool_triple_option a, struct slice_bool_bool_triple_option b);
struct u32_x2_option_list u32_x2_option_list_clone(struct u32_x2_option_list x);
bool u32_x2_option_list_equal(struct u32_x2_option_list a, struct u32_x2_option_list b);
int u32_x2_option_list_compare(struct u32_x2_option_list a, struct u32_x2_option_list b);
struct f32_f32_slice_triple f32_f32_slice_triple_clone(struct f32_f32_slice_triple x);
bool f32_f32_slice_triple_equal(struct f32_f32_slice_triple a, struct f32_f32_slice_triple b);
int f32_f32_slice_triple_compare(struct f32_f32_slice_triple a, struct f32_f32_slice_triple b);
struct f32_f32_slice_triple_option f32_f32_slice_triple_option_clone(struct f32_f32_slice_triple_option x);
bool f32_f32_slice_triple_option_equal(struct f32_f32_slice_triple_option a, struct f32_f32_slice_triple_option b);
int f32_f32_slice_triple_option_compare(struct f32_f32_slice_triple_option a, struct f32_f32_slice_triple_option b);
struct u32_slice_option_x2_ref_slice_list_triple_list u32_slice_option_x2_ref_slice_list_triple_list_clone(struct u32_slice_option_x2_ref_slice_list_triple_list x);
bool u32_slice_option_x2_ref_slice_list_triple_list_equal(struct u32_slice_option_x2_ref_slice_list_triple_list a, struct u32_slice_option_x2_ref_slice_list_triple_list b);
int u32_slice_option_x2_ref_slice_list_triple_list_compare(struct u32_slice_option_x2_ref_slice_list_triple_list a, struct u32_slice_option_x2_ref_slice_list_triple_list b);
struct u32_slice_option_x2_ref_slice_list_triple u32_slice_option_x2_ref_slice_list_triple_clone(const struct u32_slice_option_x2_ref_slice_list_triple *x);
bool u32_slice_option_x2_ref_slice_list_triple_equal(const struct u32_slice_option_x2_ref_slice_list_triple *a, const struct u32_slice_option_x2_ref_slice_list_triple *b);
int u32_slice_option_x2_ref_slice_list_triple_compare(const struct u32_slice_option_x2_ref_slice_list_triple *a, const struct u32_slice_option_x2_ref_slice_list_triple *b);
struct u32_option_slice_u32_option_map_map u32_option_slice_u32_option_map_map_clone(struct u32_option_slice_u32_option_map_map x);
bool u32_option_slice_u32_option_map_map_equal(struct u32_option_slice_u32_option_map_map a, struct u32_option_slice_u32_option_map_map b);
int u32_option_slice_u32_option_map_map_compare(struct u32_option_slice_u32_option_map_map a, struct u32_option_slice_u32_option_map_map b);
struct slice_u32_option_map slice_u32_option_map_clone(struct slice_u32_option_map x);
bool slice_u32_option_map_equal(struct slice_u32_option_map a, struct slice_u32_option_map b);
int slice_u32_option_map_compare(struct slice_u32_option_map a, struct slice_u32_option_map b);
struct u32_x2_u32_pair u32_x2_u32_pair_clone(const struct u32_x2_u32_pair *x);
bool u32_x2_u32_pair_equal(const struct u32_x2_u32_pair *a, const struct u32_x2_u32_pair *b);
int u32_x2_u32_pair_compare(const struct u32_x2_u32_pair *a, const struct u32_x2_u32_pair *b);
struct slice_slice_slice_bool_tuple slice_slice_slice_bool_tuple_clone(const struct slice_slice_slice_bool_tuple *x);
bool slice_slice_slice_bool_tuple_equal(const struct slice_slice_slice_bool_tuple *a, const struct slice_slice_slice_bool_tuple *b);
int slice_slice_slice_bool_tuple_compare(const struct slice_slice_slice_bool_tuple *a, const struct slice_slice_slice_bool_tuple *b);
struct u32_u32_bool_bool_tuple u32_u32_bool_bool_tuple_clone(struct u32_u32_bool_bool_tuple x);
bool u32_u32_bool_bool_tuple_equal(struct u32_u32_bool_bool_tuple a, struct u32_u32_bool_bool_tuple b);
int u32_u32_bool_bool_tuple_compare(struct u32_u32_bool_bool_tuple a, struct u32_u32_bool_bool_tuple b);
struct u8_u64_pair_slice_u32_x2_pair_pair u8_u64_pair_slice_u32_x2_pair_pair_clone(const struct u8_u64_pair_slice_u32_x2_pair_pair *x);
bool u8_u64_pair_slice_u32_x2_pair_pair_equal(const struct u8_u64_pair_slice_u32_x2_pair_pair *a, const struct u8_u64_pair_slice_u32_x2_pair_pair *b);
int u8_u64_pair_slice_u32_x2_pair_pair_compare(const struct u8_u64_pair_slice_u32_x2_pair_pair *a, const struct u8_u64_pair_slice_u32_x2_pair_pair *b);
struct u8_u64_pair_slice_u32_x2_pair_pair_option u8_u64_pair_slice_u32_x2_pair_pair_option_clone(struct u8_u64_pair_slice_u32_x2_pair_pair_option x);
bool u8_u64_pair_slice_u32_x2_pair_pair_option_equal(struct u8_u64_pair_slice_u32_x2_pair_pair_option a, struct u8_u64_pair_slice_u32_x2_pair_pair_option b);
int u8_u64_pair_slice_u32_x2_pair_pair_option_compare(struct u8_u64_pair_slice_u32_x2_pair_pair_option a, struct u8_u64_pair_slice_u32_x2_pair_pair_option b);
struct u32_u32_x3_pair u32_u32_x3_pair_clone(const struct u32_u32_x3_pair *x);
bool u32_u32_x3_pair_equal(const struct u32_u32_x3_pair *a, const struct u32_u32_x3_pair *b);
int u32_u32_x3_pair_compare(const struct u32_u32_x3_pair *a, const struct u32_u32_x3_pair *b);
struct u32_u32_pair_u32_u32_pair_pair u32_u32_pair_u32_u32_pair_pair_clone(struct u32_u32_pair_u32_u32_pair_pair x);
bool u32_u32_pair_u32_u32_pair_pair_equal(struct u32_u32_pair_u32_u32_pair_pair a, struct u32_u32_pair_u32_u32_pair_pair b);
int u32_u32_pair_u32_u32_pair_pair_compare(struct u32_u32_pair_u32_u32_pair_pair a, struct u32_u32_pair_u32_u32_pair_pair b);
struct u32_u32_pair_u32_u32_pair_pair_option u32_u32_pair_u32_u32_pair_pair_option_clone(struct u32_u32_pair_u32_u32_pair_pair_option x);
bool u32_u32_pair_u32_u32_pair_pair_option_equal(struct u32_u32_pair_u32_u32_pair_pair_option a, struct u32_u32_pair_u32_u32_pair_pair_option b);
int u32_u32_pair_u32_u32_pair_pair_option_compare(struct u32_u32_pair_u32_u32_pair_pair_option a, struct u32_u32_pair_u32_u32_pair_pair_option b);
struct u32_u32_pair_u32_u32_pair_pair_option_option u32_u32_pair_u32_u32_pair_pair_option_option_clone(struct u32_u32_pair_u32_u32_pair_pair_option_option x);
bool u32_u32_pair_u32_u32_pair_pair_option_option_equal(struct u32_u32_pair_u32_u32_pair_pair_option_option a, struct u32_u32_pair_u32_u32_pair_pair_option_option b);
int u32_u32_pair_u32_u32_pair_pair_option_option_compare(struct u32_u32_pair_u32_u32_pair_pair_option_option a, struct u32_u32_pair_u32_u32_pair_pair_option_option b);
struct slice_option_bool_pair_option slice_option_bool_pair_option_clone(struct slice_option_bool_pair_option x);
bool slice_option_bool_pair_option_equal(struct slice_option_bool_pair_option a, struct slice_option_bool_pair_option b);
int slice_option_bool_pair_option_compare(struct slice_option_bool_pair_option a, struct slice_option_bool_pair_option b);
struct f64_x6_option f64_x6_option_clone(struct f64_x6_option x);
bool f64_x6_option_equal(struct f64_x6_option a, struct f64_x6_option b);
int f64_x6_option_compare(struct f64_x6_option a, struct f64_x6_option b);
struct i64_option_x3 i64_option_x3_clone(const struct i64_option_x3 *x);
bool i64_option_x3_equal(const struct i64_option_x3 *a, const struct i64_option_x3 *b);
int i64_option_x3_compare(const struct i64_option_x3 *a, const struct i64_option_x3 *b);
struct u32_slice_u32_x2_option_bool_tuple u32_slice_u32_x2_option_bool_tuple_clone(const struct u32_slice_u32_x2_option_bool_tuple *x);
bool u32_slice_u32_x2_option_bool_tuple_equal(const struct u32_slice_u32_x2_option_bool_tuple *a, const struct u32_slice_u32_x2_option_bool_tuple *b);
int u32_slice_u32_x2_option_bool_tuple_compare(const struct u32_slice_u32_x2_option_bool_tuple *a, const struct u32_slice_u32_x2_option_bool_tuple *b);
struct u32_slice_u32_x2_option_bool_tuple_option u32_slice_u32_x2_option_bool_tuple_option_clone(struct u32_slice_u32_x2_option_bool_tuple_option x);
bool u32_slice_u32_x2_option_bool_tuple_option_equal(struct u32_slice_u32_x2_option_bool_tuple_option a, struct u32_slice_u32_x2_option_bool_tuple_option b);
int u32_slice_u32_x2_option_bool_tuple_option_compare(struct u32_slice_u32_x2_option_bool_tuple_option a, struct u32_slice_u32_x2_option_bool_tuple_option b);
struct slice_u8_list_pair_option slice_u8_list_pair_option_clone(struct slice_u8_list_pair_option x);
bool slice_u8_list_pair_option_equal(struct slice_u8_list_pair_option a, struct slice_u8_list_pair_option b);
int slice_u8_list_pair_option_compare(struct slice_u8_list_pair_option a, struct slice_u8_list_pair_option b);
struct u32_u32_slice_bool_triple_map u32_u32_slice_bool_triple_map_clone(struct u32_u32_slice_bool_triple_map x);
bool u32_u32_slice_bool_triple_map_equal(struct u32_u32_slice_bool_triple_map a, struct u32_u32_slice_bool_triple_map b);
int u32_u32_slice_bool_triple_map_compare(struct u32_u32_slice_bool_triple_map a, struct u32_u32_slice_bool_triple_map b);
struct size_x5 size_x5_clone(const struct size_x5 *x);
bool size_x5_equal(const struct size_x5 *a, const struct size_x5 *b);
int size_x5_compare(const struct size_x5 *a, const struct size_x5 *b);
struct u8_list_option_u32_option_pair u8_list_option_u32_option_pair_clone(const struct u8_list_option_u32_option_pair *x);
bool u8_list_option_u32_option_pair_equal(const struct u8_list_option_u32_option_pair *a, const struct u8_list_option_u32_option_pair *b);
int u8_list_option_u32_option_pair_compare(const struct u8_list_option_u32_option_pair *a, const struct u8_list_option_u32_option_pair *b);
struct slice_slice_offset_triple slice_slice_offset_triple_clone(const struct slice_slice_offset_triple *x);
bool slice_slice_offset_triple_equal(const struct slice_slice_offset_triple *a, const struct slice_slice_offset_triple *b);
int slice_slice_offset_triple_compare(const struct slice_slice_offset_triple *a, const struct slice_slice_offset_triple *b);
struct u8_x128 u8_x128_clone(const struct u8_x128 *x);
bool u8_x128_equal(const struct u8_x128 *a, const struct u8_x128 *b);
int u8_x128_compare(const struct u8_x128 *a, const struct u8_x128 *b);
struct u64_list_option u64_list_option_clone(struct u64_list_option x);
bool u64_list_option_equal(struct u64_list_option a, struct u64_list_option b);
int u64_list_option_compare(struct u64_list_option a, struct u64_list_option b);
struct u16_slice_pair_option u16_slice_pair_option_clone(struct u16_slice_pair_option x);
bool u16_slice_pair_option_equal(struct u16_slice_pair_option a, struct u16_slice_pair_option b);
int u16_slice_pair_option_compare(struct u16_slice_pair_option a, struct u16_slice_pair_option b);
struct f64_x6_bool_pair f64_x6_bool_pair_clone(const struct f64_x6_bool_pair *x);
bool f64_x6_bool_pair_equal(const struct f64_x6_bool_pair *a, const struct f64_x6_bool_pair *b);
int f64_x6_bool_pair_compare(const struct f64_x6_bool_pair *a, const struct f64_x6_bool_pair *b);
struct u64_u64_slice_pair_map u64_u64_slice_pair_map_clone(struct u64_u64_slice_pair_map x);
bool u64_u64_slice_pair_map_equal(struct u64_u64_slice_pair_map a, struct u64_u64_slice_pair_map b);
int u64_u64_slice_pair_map_compare(struct u64_u64_slice_pair_map a, struct u64_u64_slice_pair_map b);
struct slice_u32_u32_pair_set_map slice_u32_u32_pair_set_map_clone(struct slice_u32_u32_pair_set_map x);
bool slice_u32_u32_pair_set_map_equal(struct slice_u32_u32_pair_set_map a, struct slice_u32_u32_pair_set_map b);
int slice_u32_u32_pair_set_map_compare(struct slice_u32_u32_pair_set_map a, struct slice_u32_u32_pair_set_map b);
struct size_u32_u32_triple_list size_u32_u32_triple_list_clone(struct size_u32_u32_triple_list x);
bool size_u32_u32_triple_list_equal(struct size_u32_u32_triple_list a, struct size_u32_u32_triple_list b);
int size_u32_u32_triple_list_compare(struct size_u32_u32_triple_list a, struct size_u32_u32_triple_list b);
struct size_u32_u32_triple size_u32_u32_triple_clone(struct size_u32_u32_triple x);
bool size_u32_u32_triple_equal(struct size_u32_u32_triple a, struct size_u32_u32_triple b);
int size_u32_u32_triple_compare(struct size_u32_u32_triple a, struct size_u32_u32_triple b);
struct slice_slice_list_bool_triple_list slice_slice_list_bool_triple_list_clone(struct slice_slice_list_bool_triple_list x);
bool slice_slice_list_bool_triple_list_equal(struct slice_slice_list_bool_triple_list a, struct slice_slice_list_bool_triple_list b);
int slice_slice_list_bool_triple_list_compare(struct slice_slice_list_bool_triple_list a, struct slice_slice_list_bool_triple_list b);
struct slice_slice_list_bool_triple slice_slice_list_bool_triple_clone(const struct slice_slice_list_bool_triple *x);
bool slice_slice_list_bool_triple_equal(const struct slice_slice_list_bool_triple *a, const struct slice_slice_list_bool_triple *b);
int slice_slice_list_bool_triple_compare(const struct slice_slice_list_bool_triple *a, const struct slice_slice_list_bool_triple *b);
struct offset_x3 offset_x3_clone(const struct offset_x3 *x);
bool offset_x3_equal(const struct offset_x3 *a, const struct offset_x3 *b);
int offset_x3_compare(const struct offset_x3 *a, const struct offset_x3 *b);
struct slice_u32_pair_option slice_u32_pair_option_clone(struct slice_u32_pair_option x);
bool slice_u32_pair_option_equal(struct slice_u32_pair_option a, struct slice_u32_pair_option b);
int slice_u32_pair_option_compare(struct slice_u32_pair_option a, struct slice_u32_pair_option b);
struct u32_u32_bool_pair_option_pair_set u32_u32_bool_pair_option_pair_set_clone(struct u32_u32_bool_pair_option_pair_set x);
bool u32_u32_bool_pair_option_pair_set_equal(struct u32_u32_bool_pair_option_pair_set a, struct u32_u32_bool_pair_option_pair_set b);
int u32_u32_bool_pair_option_pair_set_compare(struct u32_u32_bool_pair_option_pair_set a, struct u32_u32_bool_pair_option_pair_set b);
struct u32_u32_bool_pair_option_pair u32_u32_bool_pair_option_pair_clone(struct u32_u32_bool_pair_option_pair x);
bool u32_u32_bool_pair_option_pair_equal(struct u32_u32_bool_pair_option_pair a, struct u32_u32_bool_pair_option_pair b);
int u32_u32_bool_pair_option_pair_compare(struct u32_u32_bool_pair_option_pair a, struct u32_u32_bool_pair_option_pair b);
struct u32_u32_bool_pair_option_bool_triple_set u32_u32_bool_pair_option_bool_triple_set_clone(struct u32_u32_bool_pair_option_bool_triple_set x);
bool u32_u32_bool_pair_option_bool_triple_set_equal(struct u32_u32_bool_pair_option_bool_triple_set a, struct u32_u32_bool_pair_option_bool_triple_set b);
int u32_u32_bool_pair_option_bool_triple_set_compare(struct u32_u32_bool_pair_option_bool_triple_set a, struct u32_u32_bool_pair_option_bool_triple_set b);
struct u32_u32_bool_pair_option_bool_triple u32_u32_bool_pair_option_bool_triple_clone(struct u32_u32_bool_pair_option_bool_triple x);
bool u32_u32_bool_pair_option_bool_triple_equal(struct u32_u32_bool_pair_option_bool_triple a, struct u32_u32_bool_pair_option_bool_triple b);
int u32_u32_bool_pair_option_bool_triple_compare(struct u32_u32_bool_pair_option_bool_triple a, struct u32_u32_bool_pair_option_bool_triple b);
struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_clone(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map x);
bool u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_equal(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map a, struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map b);
int u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map_compare(struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map a, struct u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map b);
struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_clone(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list x);
bool u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_equal(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list b);
int u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_compare(struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list b);
struct u32_option_u32_option_u32_bool_pair_option_u32_tuple u32_option_u32_option_u32_bool_pair_option_u32_tuple_clone(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *x);
bool u32_option_u32_option_u32_bool_pair_option_u32_tuple_equal(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *b);
int u32_option_u32_option_u32_bool_pair_option_u32_tuple_compare(const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_u32_tuple *b);
struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_clone(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list x);
bool u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_equal(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list b);
int u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list_compare(struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list a, struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_list b);
struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_clone(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *x);
bool u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_equal(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *b);
int u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple_compare(const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *a, const struct u32_option_u32_option_u32_bool_pair_option_bool_u32_tuple *b);
struct slice_slice_pair_list_slice_slice_option_triple_list slice_slice_pair_list_slice_slice_option_triple_list_clone(struct slice_slice_pair_list_slice_slice_option_triple_list x);
bool slice_slice_pair_list_slice_slice_option_triple_list_equal(struct slice_slice_pair_list_slice_slice_option_triple_list a, struct slice_slice_pair_list_slice_slice_option_triple_list b);
int slice_slice_pair_list_slice_slice_option_triple_list_compare(struct slice_slice_pair_list_slice_slice_option_triple_list a, struct slice_slice_pair_list_slice_slice_option_triple_list b);
struct slice_slice_pair_list_slice_slice_option_triple slice_slice_pair_list_slice_slice_option_triple_clone(const struct slice_slice_pair_list_slice_slice_option_triple *x);
bool slice_slice_pair_list_slice_slice_option_triple_equal(const struct slice_slice_pair_list_slice_slice_option_triple *a, const struct slice_slice_pair_list_slice_slice_option_triple *b);
int slice_slice_pair_list_slice_slice_option_triple_compare(const struct slice_slice_pair_list_slice_slice_option_triple *a, const struct slice_slice_pair_list_slice_slice_option_triple *b);
struct slice_size_slice_triple_list slice_size_slice_triple_list_clone(struct slice_size_slice_triple_list x);
bool slice_size_slice_triple_list_equal(struct slice_size_slice_triple_list a, struct slice_size_slice_triple_list b);
int slice_size_slice_triple_list_compare(struct slice_size_slice_triple_list a, struct slice_size_slice_triple_list b);
struct slice_size_slice_triple slice_size_slice_triple_clone(const struct slice_size_slice_triple *x);
bool slice_size_slice_triple_equal(const struct slice_size_slice_triple *a, const struct slice_size_slice_triple *b);
int slice_size_slice_triple_compare(const struct slice_size_slice_triple *a, const struct slice_size_slice_triple *b);
struct slice_slice_option_pair_slice_set_map slice_slice_option_pair_slice_set_map_clone(struct slice_slice_option_pair_slice_set_map x);
bool slice_slice_option_pair_slice_set_map_equal(struct slice_slice_option_pair_slice_set_map a, struct slice_slice_option_pair_slice_set_map b);
int slice_slice_option_pair_slice_set_map_compare(struct slice_slice_option_pair_slice_set_map a, struct slice_slice_option_pair_slice_set_map b);
struct slice_slice_slice_slice_option_bool_pair_list_tuple_list slice_slice_slice_slice_option_bool_pair_list_tuple_list_clone(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list x);
bool slice_slice_slice_slice_option_bool_pair_list_tuple_list_equal(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list a, struct slice_slice_slice_slice_option_bool_pair_list_tuple_list b);
int slice_slice_slice_slice_option_bool_pair_list_tuple_list_compare(struct slice_slice_slice_slice_option_bool_pair_list_tuple_list a, struct slice_slice_slice_slice_option_bool_pair_list_tuple_list b);
struct slice_slice_slice_slice_option_bool_pair_list_tuple slice_slice_slice_slice_option_bool_pair_list_tuple_clone(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *x);
bool slice_slice_slice_slice_option_bool_pair_list_tuple_equal(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *a, const struct slice_slice_slice_slice_option_bool_pair_list_tuple *b);
int slice_slice_slice_slice_option_bool_pair_list_tuple_compare(const struct slice_slice_slice_slice_option_bool_pair_list_tuple *a, const struct slice_slice_slice_slice_option_bool_pair_list_tuple *b);
struct slice_option_bool_pair_slice_pair_size_map slice_option_bool_pair_slice_pair_size_map_clone(struct slice_option_bool_pair_slice_pair_size_map x);
bool slice_option_bool_pair_slice_pair_size_map_equal(struct slice_option_bool_pair_slice_pair_size_map a, struct slice_option_bool_pair_slice_pair_size_map b);
int slice_option_bool_pair_slice_pair_size_map_compare(struct slice_option_bool_pair_slice_pair_size_map a, struct slice_option_bool_pair_slice_pair_size_map b);
struct slice_option_bool_pair_slice_pair slice_option_bool_pair_slice_pair_clone(const struct slice_option_bool_pair_slice_pair *x);
bool slice_option_bool_pair_slice_pair_equal(const struct slice_option_bool_pair_slice_pair *a, const struct slice_option_bool_pair_slice_pair *b);
int slice_option_bool_pair_slice_pair_compare(const struct slice_option_bool_pair_slice_pair *a, const struct slice_option_bool_pair_slice_pair *b);
struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_clone(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map x);
bool slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_equal(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map a, struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map b);
int slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map_compare(struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map a, struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map b);
struct slice_slice_pair_option_size_pair slice_slice_pair_option_size_pair_clone(const struct slice_slice_pair_option_size_pair *x);
bool slice_slice_pair_option_size_pair_equal(const struct slice_slice_pair_option_size_pair *a, const struct slice_slice_pair_option_size_pair *b);
int slice_slice_pair_option_size_pair_compare(const struct slice_slice_pair_option_size_pair *a, const struct slice_slice_pair_option_size_pair *b);
struct u32_x16 u32_x16_clone(const struct u32_x16 *x);
bool u32_x16_equal(const struct u32_x16 *a, const struct u32_x16 *b);
int u32_x16_compare(const struct u32_x16 *a, const struct u32_x16 *b);
struct u8_list_option_x16 u8_list_option_x16_clone(const struct u8_list_option_x16 *x);
bool u8_list_option_x16_equal(const struct u8_list_option_x16 *a, const struct u8_list_option_x16 *b);
int u8_list_option_x16_compare(const struct u8_list_option_x16 *a, const struct u8_list_option_x16 *b);
struct size_u8_list_pair_option size_u8_list_pair_option_clone(struct size_u8_list_pair_option x);
bool size_u8_list_pair_option_equal(struct size_u8_list_pair_option a, struct size_u8_list_pair_option b);
int size_u8_list_pair_option_compare(struct size_u8_list_pair_option a, struct size_u8_list_pair_option b);
struct slice_u8_x3_pair_list slice_u8_x3_pair_list_clone(struct slice_u8_x3_pair_list x);
bool slice_u8_x3_pair_list_equal(struct slice_u8_x3_pair_list a, struct slice_u8_x3_pair_list b);
int slice_u8_x3_pair_list_compare(struct slice_u8_x3_pair_list a, struct slice_u8_x3_pair_list b);
struct slice_slice_size_triple_list slice_slice_size_triple_list_clone(struct slice_slice_size_triple_list x);
bool slice_slice_size_triple_list_equal(struct slice_slice_size_triple_list a, struct slice_slice_size_triple_list b);
int slice_slice_size_triple_list_compare(struct slice_slice_size_triple_list a, struct slice_slice_size_triple_list b);
struct slice_slice_u32_triple_list slice_slice_u32_triple_list_clone(struct slice_slice_u32_triple_list x);
bool slice_slice_u32_triple_list_equal(struct slice_slice_u32_triple_list a, struct slice_slice_u32_triple_list b);
int slice_slice_u32_triple_list_compare(struct slice_slice_u32_triple_list a, struct slice_slice_u32_triple_list b);
int u16_bool_u32_u32_tuple_order(const void *a, const void *b);
int u32_u16_pair_order(const void *a, const void *b);
int u16_bool_u64_option_triple_order(const void *a, const void *b);
int u16_bool_pair_order(const void *a, const void *b);
int u64_order(const void *a, const void *b);
int u32_u32_pair_order(const void *a, const void *b);
int u32_size_pair_order(const void *a, const void *b);
int u64_u64_pair_order(const void *a, const void *b);
int size_slice_pair_order(const void *a, const void *b);
int u32_bool_pair_order(const void *a, const void *b);
int slice_slice_pair_order(const void *a, const void *b);
int u8_list_order(const void *a, const void *b);
int slice_list_order(const void *a, const void *b);
int size_size_pair_order(const void *a, const void *b);
int size_size_slice_triple_order(const void *a, const void *b);
int u32_u8_pair_order(const void *a, const void *b);
int size_u64_pair_order(const void *a, const void *b);
int slice_bool_pair_order(const void *a, const void *b);
int u8_u16_bool_triple_order(const void *a, const void *b);
int bool_slice_pair_list_order(const void *a, const void *b);
int size_option_order(const void *a, const void *b);
int u32_list_order(const void *a, const void *b);
int bool_slice_pair_order(const void *a, const void *b);
int u16_order(const void *a, const void *b);
int u32_u32_u32_triple_order(const void *a, const void *b);
int u32_u32_u32_u32_tuple_order(const void *a, const void *b);
int slice_u32_pair_order(const void *a, const void *b);
int slice_u8_pair_order(const void *a, const void *b);
int scalar_order(const void *a, const void *b);
int i32_size_pair_order(const void *a, const void *b);
int size_x2_order(const void *a, const void *b);
int i64_order(const void *a, const void *b);
int i64_option_i64_x2_pair_order(const void *a, const void *b);
int u64_size_pair_order(const void *a, const void *b);
int bool_u32_pair_order(const void *a, const void *b);
int u32_u8_pair_list_order(const void *a, const void *b);
int u8_u64_pair_order(const void *a, const void *b);
int slice_u8_x32_pair_order(const void *a, const void *b);
int u8_x32_order(const void *a, const void *b);
int bool_bool_pair_slice_u32_u32_slice_tuple_order(const void *a, const void *b);
int u32_option_order(const void *a, const void *b);
int slice_size_pair_option_order(const void *a, const void *b);
int u32_u32_bool_pair_option_pair_order(const void *a, const void *b);
int u32_u32_bool_pair_option_bool_triple_order(const void *a, const void *b);
int slice_slice_option_pair_order(const void *a, const void *b);
int slice_option_bool_pair_slice_pair_order(const void *a, const void *b);
SET_FUNCTIONS(u32_set, uint32_t, u32_order);
SET_FUNCTIONS(size_set, size_t, size_order);
MAP_FUNCTIONS(u32_bool_map, uint32_t, bool, u32_order);
MAP_FUNCTIONS(slice_size_map, struct slice, size_t, slice_order);
MAP_FUNCTIONS(slice_u32_map, struct slice, uint32_t, slice_order);
MAP_FUNCTIONS(u16_bool_u64_option_triple_u32_map, struct u16_bool_u64_option_triple, uint32_t, u16_bool_u64_option_triple_order);
MAP_FUNCTIONS(u16_bool_pair_slice_u32_map_map, struct u16_bool_pair, struct slice_u32_map, u16_bool_pair_order);
MAP_FUNCTIONS(u16_bool_u32_u32_tuple_bool_option_map, struct u16_bool_u32_u32_tuple, struct bool_option, u16_bool_u32_u32_tuple_order);
MAP_FUNCTIONS(u32_u8_map, uint32_t, uint8_t, u32_order);
MAP_FUNCTIONS(slice_slice_map, struct slice, struct slice, slice_order);
MAP_FUNCTIONS(u64_u64_map, uint64_t, uint64_t, u64_order);
MAP_FUNCTIONS(u64_u32_u32_pair_map, uint64_t, struct u32_u32_pair, u64_order);
MAP_FUNCTIONS(u32_u32_pair_u32_map, struct u32_u32_pair, uint32_t, u32_u32_pair_order);
MAP_FUNCTIONS(u64_u32_map, uint64_t, uint32_t, u64_order);
MAP_FUNCTIONS(u32_size_pair_bool_map, struct u32_size_pair, bool, u32_size_pair_order);
MAP_FUNCTIONS(u32_i32_i32_pair_map, uint32_t, struct i32_i32_pair, u32_order);
MAP_FUNCTIONS(slice_f64_x4_map, struct slice, struct f64_x4, slice_order);
MAP_FUNCTIONS(slice_f64_x6_map, struct slice, struct f64_x6, slice_order);
MAP_FUNCTIONS(slice_u32_x2_map, struct slice, struct u32_x2, slice_order);
SET_FUNCTIONS(u64_u64_pair_set, struct u64_u64_pair, u64_u64_pair_order);
MAP_FUNCTIONS(u32_u32_pair_bool_map, struct u32_u32_pair, bool, u32_u32_pair_order);
MAP_FUNCTIONS(u32_bool_pair_bool_map, struct u32_bool_pair, bool, u32_bool_pair_order);
MAP_FUNCTIONS(u32_size_map, uint32_t, size_t, u32_order);
MAP_FUNCTIONS(size_size_map, size_t, size_t, size_order);
SET_FUNCTIONS(u64_set, uint64_t, u64_order);
MAP_FUNCTIONS(u64_f64_f64_pair_map, uint64_t, struct f64_f64_pair, u64_order);
MAP_FUNCTIONS(u64_bool_map, uint64_t, bool, u64_order);
MAP_FUNCTIONS(u64_slice_map, uint64_t, struct slice, u64_order);
MAP_FUNCTIONS(slice_f64_map, struct slice, double, slice_order);
MAP_FUNCTIONS(slice_slice_pair_u32_map, struct slice_slice_pair, uint32_t, slice_slice_pair_order);
MAP_FUNCTIONS(slice_slice_pair_slice_map, struct slice_slice_pair, struct slice, slice_slice_pair_order);
MAP_FUNCTIONS(slice_slice_list_map, struct slice, struct slice_list, slice_order);
MAP_FUNCTIONS(u32_slice_slice_pair_list_map, uint32_t, struct slice_slice_pair_list, u32_order);
MAP_FUNCTIONS(slice_slice_slice_list_map_shared_map, struct slice, struct slice_slice_list_map *, slice_order);
MAP_FUNCTIONS(u32_u32_map, uint32_t, uint32_t, u32_order);
MAP_FUNCTIONS(u32_u32_set_map, uint32_t, struct u32_set, u32_order);
MAP_FUNCTIONS(slice_bool_bool_pair_map, struct slice, struct bool_bool_pair, slice_order);
MAP_FUNCTIONS(slice_size_set_map, struct slice, struct size_set, slice_order);
MAP_FUNCTIONS(slice_slice_u8_map_map, struct slice, struct slice_u8_map, slice_order);
MAP_FUNCTIONS(slice_u8_map, struct slice, uint8_t, slice_order);
MAP_FUNCTIONS(slice_slice_pair_u8_map, struct slice_slice_pair, uint8_t, slice_slice_pair_order);
SET_FUNCTIONS(slice_slice_pair_set, struct slice_slice_pair, slice_slice_pair_order);
MAP_FUNCTIONS(slice_size_slice_pair_list_map, struct slice, struct size_slice_pair_list, slice_order);
MAP_FUNCTIONS(slice_size_size_pair_map, struct slice, struct size_size_pair, slice_order);
SET_FUNCTIONS(slice_list_set, struct slice_list, slice_list_order);
MAP_FUNCTIONS(u32_u32_option_u32_option_pair_map, uint32_t, struct u32_option_u32_option_pair, u32_order);
MAP_FUNCTIONS(slice_size_list_map, struct slice, struct size_list, slice_order);
MAP_FUNCTIONS(slice_size_slice_size_map_shared_pair_map, struct slice, struct size_slice_size_map_shared_pair, slice_order);
MAP_FUNCTIONS(slice_slice_slice_map_map, struct slice, struct slice_slice_map, slice_order);
MAP_FUNCTIONS(slice_slice_option_list_map, struct slice, struct slice_option_list, slice_order);
MAP_FUNCTIONS(size_u64_pair_u32_size_pair_map, struct size_u64_pair, struct u32_size_pair, size_u64_pair_order);
MAP_FUNCTIONS(slice_bool_pair_bool_map, struct slice_bool_pair, bool, slice_bool_pair_order);
MAP_FUNCTIONS(slice_slice_set_map, struct slice, struct slice_set, slice_order);
MAP_FUNCTIONS(slice_slice_slice_list_map_map, struct slice, struct slice_slice_list_map, slice_order);
MAP_FUNCTIONS(u64_size_map, uint64_t, size_t, u64_order);
MAP_FUNCTIONS(bool_slice_pair_list_u16_map, struct bool_slice_pair_list, uint16_t, bool_slice_pair_list_order);
MAP_FUNCTIONS(u32_slice_map, uint32_t, struct slice, u32_order);
MAP_FUNCTIONS(slice_slice_slice_pair_map, struct slice, struct slice_slice_pair, slice_order);
MAP_FUNCTIONS(slice_size_slice_size_map_pair_map, struct slice, struct size_slice_size_map_pair, slice_order);
MAP_FUNCTIONS(size_size_pair_u32_list_slice_list_pair_map, struct size_size_pair, struct u32_list_slice_list_pair, size_size_pair_order);
SET_FUNCTIONS(size_option_set, struct size_option, size_option_order);
MAP_FUNCTIONS(size_size_pair_size_option_x2_map, struct size_size_pair, struct size_option_x2, size_size_pair_order);
MAP_FUNCTIONS(slice_slice_option_map, struct slice, struct slice_option, slice_order);
MAP_FUNCTIONS(slice_slice_json_map_map, struct slice, struct slice_json_map, slice_order);
MAP_FUNCTIONS(slice_bool_map, struct slice, bool, slice_order);
MAP_FUNCTIONS(u32_list_u32_map, struct u32_list, uint32_t, u32_list_order);
MAP_FUNCTIONS(slice_size_size_result_map, struct slice, struct size_size_result, slice_order);
SET_FUNCTIONS(u32_u8_pair_set, struct u32_u8_pair, u32_u8_pair_order);
MAP_FUNCTIONS(slice_u32_u32_pair_map, struct slice, struct u32_u32_pair, slice_order);
MAP_FUNCTIONS(slice_u32_u32_pair_option_map, struct slice, struct u32_u32_pair_option, slice_order);
SET_FUNCTIONS(u16_set, uint16_t, u16_order);
SET_FUNCTIONS(u32_u32_u32_triple_set, struct u32_u32_u32_triple, u32_u32_u32_triple_order);
MAP_FUNCTIONS(u32_u64_map, uint32_t, uint64_t, u32_order);
MAP_FUNCTIONS(slice_f64_f64_pair_map, struct slice, struct f64_f64_pair, slice_order);
SET_FUNCTIONS(u32_u32_u32_u32_tuple_set, struct u32_u32_u32_u32_tuple, u32_u32_u32_u32_tuple_order);
SET_FUNCTIONS(slice_u32_pair_set, struct slice_u32_pair, slice_u32_pair_order);
MAP_FUNCTIONS(size_slice_bool_pair_map, size_t, struct slice_bool_pair, size_order);
MAP_FUNCTIONS(size_size_pair_size_list_map, struct size_size_pair, struct size_list, size_size_pair_order);
SET_FUNCTIONS(size_size_pair_set, struct size_size_pair, size_size_pair_order);
MAP_FUNCTIONS(scalar_size_map, uint32_t, size_t, scalar_order);
MAP_FUNCTIONS(size_x2_u64_map, struct size_x2, uint64_t, size_x2_order);
MAP_FUNCTIONS(i64_i64_map, int64_t, int64_t, i64_order);
MAP_FUNCTIONS(i64_option_i64_x2_pair_i64_x2_map, struct i64_option_i64_x2_pair, struct i64_x2, i64_option_i64_x2_pair_order);
MAP_FUNCTIONS(size_i64_map, size_t, int64_t, size_order);
MAP_FUNCTIONS(u32_f64_x2_map, uint32_t, struct f64_x2, u32_order);
MAP_FUNCTIONS(u32_u32_option_map, uint32_t, struct u32_option, u32_order);
MAP_FUNCTIONS(u32_u64_u32_pair_option_map, uint32_t, struct u64_u32_pair_option, u32_order);
MAP_FUNCTIONS(size_size_size_pair_map, size_t, struct size_size_pair, size_order);
MAP_FUNCTIONS(size_size_set_map, size_t, struct size_set, size_order);
MAP_FUNCTIONS(size_slice_list_map, size_t, struct slice_list, size_order);
MAP_FUNCTIONS(u32_u32_list_size_list_pair_map, uint32_t, struct u32_list_size_list_pair, u32_order);
MAP_FUNCTIONS(size_u32_list_map, size_t, struct u32_list, size_order);
SET_FUNCTIONS(u64_size_pair_set, struct u64_size_pair, u64_size_pair_order);
MAP_FUNCTIONS(u32_u32_list_map, uint32_t, struct u32_list, u32_order);
MAP_FUNCTIONS(size_slice_bool_pair_list_map, size_t, struct slice_bool_pair_list, size_order);
SET_FUNCTIONS(u32_u32_pair_set, struct u32_u32_pair, u32_u32_pair_order);
SET_FUNCTIONS(bool_u32_pair_set, struct bool_u32_pair, bool_u32_pair_order);
MAP_FUNCTIONS(u32_u64_u64_pair_map, uint32_t, struct u64_u64_pair, u32_order);
MAP_FUNCTIONS(u32_u64_u32_f32_f32_pair_triple_map, uint32_t, struct u64_u32_f32_f32_pair_triple, u32_order);
MAP_FUNCTIONS(u32_u32_u32_slice_option_triple_map, uint32_t, struct u32_u32_slice_option_triple, u32_order);
MAP_FUNCTIONS(u32_u32_f32_f32_pair_pair_map, uint32_t, struct u32_f32_f32_pair_pair, u32_order);
MAP_FUNCTIONS(slice_u64_set_map, struct slice, struct u64_set, slice_order);
MAP_FUNCTIONS(u32_u64_u32_pair_map, uint32_t, struct u64_u32_pair, u32_order);
MAP_FUNCTIONS(u64_u32_set_map, uint64_t, struct u32_set, u64_order);
MAP_FUNCTIONS(slice_u32_set_map, struct slice, struct u32_set, slice_order);
MAP_FUNCTIONS(u32_slice_option_x2_map, uint32_t, struct slice_option_x2, u32_order);
MAP_FUNCTIONS(u64_size_u8_x32_pair_map, uint64_t, struct size_u8_x32_pair, u64_order);
MAP_FUNCTIONS(u32_u8_pair_size_map, struct u32_u8_pair, size_t, u32_u8_pair_order);
SET_FUNCTIONS(u32_u8_pair_list_set, struct u32_u8_pair_list, u32_u8_pair_list_order);
MAP_FUNCTIONS(u8_u64_pair_slice_u32_x2_pair_map, struct u8_u64_pair, struct slice_u32_x2_pair, u8_u64_pair_order);
MAP_FUNCTIONS(slice_slice_pair_json_map, struct slice_slice_pair, struct json, slice_slice_pair_order);
MAP_FUNCTIONS(u32_size_list_map, uint32_t, struct size_list, u32_order);
MAP_FUNCTIONS(u32_option_slice_u32_option_map_map, struct u32_option, struct slice_u32_option_map, u32_option_order);
MAP_FUNCTIONS(slice_u32_option_map, struct slice, struct u32_option, slice_order);
MAP_FUNCTIONS(u32_u32_slice_bool_triple_map, uint32_t, struct u32_slice_bool_triple, u32_order);
MAP_FUNCTIONS(u64_u64_slice_pair_map, uint64_t, struct u64_slice_pair, u64_order);
MAP_FUNCTIONS(slice_u32_u32_pair_set_map, struct slice, struct u32_u32_pair_set, slice_order);
SET_FUNCTIONS(u32_u32_bool_pair_option_pair_set, struct u32_u32_bool_pair_option_pair, u32_u32_bool_pair_option_pair_order);
SET_FUNCTIONS(u32_u32_bool_pair_option_bool_triple_set, struct u32_u32_bool_pair_option_bool_triple, u32_u32_bool_pair_option_bool_triple_order);
MAP_FUNCTIONS(u32_bool_pair_u32_option_u32_option_u32_bool_pair_option_u32_tuple_list_map, struct u32_bool_pair, struct u32_option_u32_option_u32_bool_pair_option_u32_tuple_list, u32_bool_pair_order);
MAP_FUNCTIONS(slice_slice_option_pair_slice_set_map, struct slice_slice_option_pair, struct slice_set, slice_slice_option_pair_order);
MAP_FUNCTIONS(slice_option_bool_pair_slice_pair_size_map, struct slice_option_bool_pair_slice_pair, size_t, slice_option_bool_pair_slice_pair_order);
MAP_FUNCTIONS(slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map, struct slice_option_bool_pair_slice_pair, struct slice_slice_pair_option_size_pair, slice_option_bool_pair_slice_pair_order);
#include "debug.h"
#endif
