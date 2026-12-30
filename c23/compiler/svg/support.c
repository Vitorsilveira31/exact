// Copies, equality and order of the types of svg.h.
#include "svg.h"

struct parsed_color parsed_color_clone(struct parsed_color x) {
    return x;
}
bool parsed_color_equal(struct parsed_color a, struct parsed_color b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PARSED_COLOR_FIXED:
        return a.fixed == b.fixed;
    case PARSED_COLOR_LIGHT_DARK:
        return a.light_dark.light == b.light_dark.light && a.light_dark.dark == b.light_dark.dark;
    case PARSED_COLOR_UNSUPPORTED:
        return slice_equal(a.unsupported, b.unsupported);
    default:
        return true;
    }
}
int parsed_color_compare(struct parsed_color a, struct parsed_color b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PARSED_COLOR_FIXED: {
        return (a.fixed > b.fixed) - (a.fixed < b.fixed);
    }
    case PARSED_COLOR_LIGHT_DARK: {
        int order = (a.light_dark.light > b.light_dark.light) - (a.light_dark.light < b.light_dark.light);
        return order ? order : (a.light_dark.dark > b.light_dark.dark) - (a.light_dark.dark < b.light_dark.dark);
    }
    case PARSED_COLOR_UNSUPPORTED: {
        return slice_compare(a.unsupported, b.unsupported);
    }
    default:
        return 0;
    }
}
struct authored_command authored_command_clone(const struct authored_command *x) {
    return *x;
}
bool authored_command_equal(const struct authored_command *a, const struct authored_command *b) {
    return a->verb == b->verb && f64_x7_equal(&a->args, &b->args);
}
int authored_command_compare(const struct authored_command *a, const struct authored_command *b) {
    int order = (a->verb > b->verb) - (a->verb < b->verb);
    return order ? order : f64_x7_compare(&a->args, &b->args);
}
struct seg seg_clone(struct seg x) {
    return x;
}
bool seg_equal(struct seg a, struct seg b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SEG_MOVE:
        return a.move.x == b.move.x && a.move.y == b.move.y;
    case SEG_LINE:
        return a.line.x == b.line.x && a.line.y == b.line.y;
    case SEG_CUBIC:
        return a.cubic.x1 == b.cubic.x1 && a.cubic.y1 == b.cubic.y1 && a.cubic.x2 == b.cubic.x2 && a.cubic.y2 == b.cubic.y2 && a.cubic.x == b.cubic.x && a.cubic.y == b.cubic.y;
    default:
        return true;
    }
}
int seg_compare(struct seg a, struct seg b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SEG_MOVE: {
        int order = (a.move.x > b.move.x) - (a.move.x < b.move.x);
        return order ? order : (a.move.y > b.move.y) - (a.move.y < b.move.y);
    }
    case SEG_LINE: {
        int order = (a.line.x > b.line.x) - (a.line.x < b.line.x);
        return order ? order : (a.line.y > b.line.y) - (a.line.y < b.line.y);
    }
    case SEG_CUBIC: {
        int order = (a.cubic.x1 > b.cubic.x1) - (a.cubic.x1 < b.cubic.x1);
        if (!order) order = (a.cubic.y1 > b.cubic.y1) - (a.cubic.y1 < b.cubic.y1);
        if (!order) order = (a.cubic.x2 > b.cubic.x2) - (a.cubic.x2 < b.cubic.x2);
        if (!order) order = (a.cubic.y2 > b.cubic.y2) - (a.cubic.y2 < b.cubic.y2);
        if (!order) order = (a.cubic.x > b.cubic.x) - (a.cubic.x < b.cubic.x);
        return order ? order : (a.cubic.y > b.cubic.y) - (a.cubic.y < b.cubic.y);
    }
    default:
        return 0;
    }
}
struct seg_list seg_list_clone(struct seg_list x) {
    struct seg_list copy = COPY(x);
    return copy;
}
bool seg_list_equal(struct seg_list a, struct seg_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(seg_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int seg_list_compare(struct seg_list a, struct seg_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = seg_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path path_clone(const struct path *x) {
    struct path copy = *x;
    copy.value = seg_list_clone(copy.value);
    return copy;
}
bool path_equal(const struct path *a, const struct path *b) {
    return seg_list_equal(a->value, b->value);
}
int path_compare(const struct path *a, const struct path *b) {
    return seg_list_compare(a->value, b->value);
}
struct path_lexer path_lexer_clone(const struct path_lexer *x) {
    struct path_lexer copy = *x;
    copy.s = u8_list_clone(copy.s);
    return copy;
}
bool path_lexer_equal(const struct path_lexer *a, const struct path_lexer *b) {
    return u8_list_equal(a->s, b->s) && a->i == b->i;
}
int path_lexer_compare(const struct path_lexer *a, const struct path_lexer *b) {
    int order = u8_list_compare(a->s, b->s);
    return order ? order : (a->i > b->i) - (a->i < b->i);
}
struct transform_fn transform_fn_clone(struct transform_fn x) {
    return x;
}
bool transform_fn_equal(struct transform_fn a, struct transform_fn b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TRANSFORM_FN_MATRIX:
        return f32_x6_equal(&a.matrix, &b.matrix);
    case TRANSFORM_FN_TRANSLATE:
        return a.translate.x == b.translate.x && a.translate.y == b.translate.y;
    case TRANSFORM_FN_SCALE:
        return a.scale.x == b.scale.x && a.scale.y == b.scale.y;
    case TRANSFORM_FN_ROTATE:
        return a.rotate.degrees == b.rotate.degrees && a.rotate.x == b.rotate.x && a.rotate.y == b.rotate.y;
    case TRANSFORM_FN_SKEW:
        return a.skew.x == b.skew.x && a.skew.y == b.skew.y;
    case TRANSFORM_FN_SKEW_X:
        return a.skew_x == b.skew_x;
    case TRANSFORM_FN_SKEW_Y:
        return a.skew_y == b.skew_y;
    default:
        return true;
    }
}
int transform_fn_compare(struct transform_fn a, struct transform_fn b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TRANSFORM_FN_MATRIX: {
        return f32_x6_compare(&a.matrix, &b.matrix);
    }
    case TRANSFORM_FN_TRANSLATE: {
        int order = (a.translate.x > b.translate.x) - (a.translate.x < b.translate.x);
        return order ? order : (a.translate.y > b.translate.y) - (a.translate.y < b.translate.y);
    }
    case TRANSFORM_FN_SCALE: {
        int order = (a.scale.x > b.scale.x) - (a.scale.x < b.scale.x);
        return order ? order : (a.scale.y > b.scale.y) - (a.scale.y < b.scale.y);
    }
    case TRANSFORM_FN_ROTATE: {
        int order = (a.rotate.degrees > b.rotate.degrees) - (a.rotate.degrees < b.rotate.degrees);
        if (!order) order = (a.rotate.x > b.rotate.x) - (a.rotate.x < b.rotate.x);
        return order ? order : (a.rotate.y > b.rotate.y) - (a.rotate.y < b.rotate.y);
    }
    case TRANSFORM_FN_SKEW: {
        int order = (a.skew.x > b.skew.x) - (a.skew.x < b.skew.x);
        return order ? order : (a.skew.y > b.skew.y) - (a.skew.y < b.skew.y);
    }
    case TRANSFORM_FN_SKEW_X: {
        return (a.skew_x > b.skew_x) - (a.skew_x < b.skew_x);
    }
    case TRANSFORM_FN_SKEW_Y: {
        return (a.skew_y > b.skew_y) - (a.skew_y < b.skew_y);
    }
    default:
        return 0;
    }
}
struct transform_fn_list transform_fn_list_clone(struct transform_fn_list x) {
    struct transform_fn_list copy = COPY(x);
    return copy;
}
bool transform_fn_list_equal(struct transform_fn_list a, struct transform_fn_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_fn_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int transform_fn_list_compare(struct transform_fn_list a, struct transform_fn_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_fn_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_list transform_list_clone(const struct transform_list *x) {
    struct transform_list copy = *x;
    copy.value = transform_fn_list_clone(copy.value);
    return copy;
}
bool transform_list_equal(const struct transform_list *a, const struct transform_list *b) {
    return transform_fn_list_equal(a->value, b->value);
}
int transform_list_compare(const struct transform_list *a, const struct transform_list *b) {
    return transform_fn_list_compare(a->value, b->value);
}
struct view_box view_box_clone(struct view_box x) {
    return x;
}
bool view_box_equal(struct view_box a, struct view_box b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int view_box_compare(struct view_box a, struct view_box b) {
    int order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct parsed_color_option parsed_color_option_clone(struct parsed_color_option x) {
    return x;
}
bool parsed_color_option_equal(struct parsed_color_option a, struct parsed_color_option b) {
    return a.some == b.some && (!a.some || parsed_color_equal(a.value, b.value));
}
int parsed_color_option_compare(struct parsed_color_option a, struct parsed_color_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return parsed_color_compare(a.value, b.value);
}
struct path_option path_option_clone(struct path_option x) {
    struct path_option copy = x;
    if (copy.some) copy.value = path_clone(&copy.value);
    return copy;
}
bool path_option_equal(struct path_option a, struct path_option b) {
    return a.some == b.some && (!a.some || path_equal(&a.value, &b.value));
}
int path_option_compare(struct path_option a, struct path_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return path_compare(&a.value, &b.value);
}
struct authored_command_list authored_command_list_clone(struct authored_command_list x) {
    struct authored_command_list copy = COPY(x);
    return copy;
}
bool authored_command_list_equal(struct authored_command_list a, struct authored_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(authored_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int authored_command_list_compare(struct authored_command_list a, struct authored_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = authored_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_size_list_bool_authored_command_list_tuple path_size_list_bool_authored_command_list_tuple_clone(const struct path_size_list_bool_authored_command_list_tuple *x) {
    struct path_size_list_bool_authored_command_list_tuple copy = *x;
    copy.first = path_clone(&copy.first);
    copy.second = size_list_clone(copy.second);
    copy.fourth = authored_command_list_clone(copy.fourth);
    return copy;
}
bool path_size_list_bool_authored_command_list_tuple_equal(const struct path_size_list_bool_authored_command_list_tuple *a, const struct path_size_list_bool_authored_command_list_tuple *b) {
    return path_equal(&a->first, &b->first) && size_list_equal(a->second, b->second) && a->third == b->third && authored_command_list_equal(a->fourth, b->fourth);
}
int path_size_list_bool_authored_command_list_tuple_compare(const struct path_size_list_bool_authored_command_list_tuple *a, const struct path_size_list_bool_authored_command_list_tuple *b) {
    int order = path_compare(&a->first, &b->first);
    if (!order) order = size_list_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : authored_command_list_compare(a->fourth, b->fourth);
}
struct transform_fn_option transform_fn_option_clone(struct transform_fn_option x) {
    return x;
}
bool transform_fn_option_equal(struct transform_fn_option a, struct transform_fn_option b) {
    return a.some == b.some && (!a.some || transform_fn_equal(a.value, b.value));
}
int transform_fn_option_compare(struct transform_fn_option a, struct transform_fn_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_fn_compare(a.value, b.value);
}
struct view_box_option view_box_option_clone(struct view_box_option x) {
    return x;
}
bool view_box_option_equal(struct view_box_option a, struct view_box_option b) {
    return a.some == b.some && (!a.some || view_box_equal(a.value, b.value));
}
int view_box_option_compare(struct view_box_option a, struct view_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return view_box_compare(a.value, b.value);
}
struct ids_prop_id_option ids_prop_id_option_clone(struct ids_prop_id_option x) {
    return x;
}
bool ids_prop_id_option_equal(struct ids_prop_id_option a, struct ids_prop_id_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int ids_prop_id_option_compare(struct ids_prop_id_option a, struct ids_prop_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ids_style_id_option ids_style_id_option_clone(struct ids_style_id_option x) {
    return x;
}
bool ids_style_id_option_equal(struct ids_style_id_option a, struct ids_style_id_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int ids_style_id_option_compare(struct ids_style_id_option a, struct ids_style_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ids_node_type_option ids_node_type_option_clone(struct ids_node_type_option x) {
    return x;
}
bool ids_node_type_option_equal(struct ids_node_type_option a, struct ids_node_type_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int ids_node_type_option_compare(struct ids_node_type_option a, struct ids_node_type_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct transform_list_option transform_list_option_clone(struct transform_list_option x) {
    struct transform_list_option copy = x;
    if (copy.some) copy.value = transform_list_clone(&copy.value);
    return copy;
}
bool transform_list_option_equal(struct transform_list_option a, struct transform_list_option b) {
    return a.some == b.some && (!a.some || transform_list_equal(&a.value, &b.value));
}
int transform_list_option_compare(struct transform_list_option a, struct transform_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_list_compare(&a.value, &b.value);
}
struct transform_list_ref_list transform_list_ref_list_clone(struct transform_list_ref_list x) {
    struct transform_list_ref_list copy = COPY(x);
    return copy;
}
bool transform_list_ref_list_equal(struct transform_list_ref_list a, struct transform_list_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && transform_list_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int transform_list_ref_list_compare(struct transform_list_ref_list a, struct transform_list_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : transform_list_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_list_list transform_list_list_clone(struct transform_list_list x) {
    struct transform_list_list copy = COPY(x);
    EACH (item, copy) *item = transform_list_clone(item);
    return copy;
}
bool transform_list_list_equal(struct transform_list_list a, struct transform_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_list_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_list_list_compare(struct transform_list_list a, struct transform_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_list_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ids_prop_id_x6 ids_prop_id_x6_clone(const struct ids_prop_id_x6 *x) {
    return *x;
}
bool ids_prop_id_x6_equal(const struct ids_prop_id_x6 *a, const struct ids_prop_id_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int ids_prop_id_x6_compare(const struct ids_prop_id_x6 *a, const struct ids_prop_id_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ids_style_id_x9 ids_style_id_x9_clone(const struct ids_style_id_x9 *x) {
    return *x;
}
bool ids_style_id_x9_equal(const struct ids_style_id_x9 *a, const struct ids_style_id_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int ids_style_id_x9_compare(const struct ids_style_id_x9 *a, const struct ids_style_id_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ids_prop_id_list ids_prop_id_list_clone(struct ids_prop_id_list x) {
    struct ids_prop_id_list copy = COPY(x);
    return copy;
}
bool ids_prop_id_list_equal(struct ids_prop_id_list a, struct ids_prop_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int ids_prop_id_list_compare(struct ids_prop_id_list a, struct ids_prop_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ids_style_id_list ids_style_id_list_clone(struct ids_style_id_list x) {
    struct ids_style_id_list copy = COPY(x);
    return copy;
}
bool ids_style_id_list_equal(struct ids_style_id_list a, struct ids_style_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int ids_style_id_list_compare(struct ids_style_id_list a, struct ids_style_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
