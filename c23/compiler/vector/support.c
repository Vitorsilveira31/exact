// Copies, equality and order of the types of vector.h.
#include "vector.h"

struct lower_value lower_value_clone(struct lower_value x) {
    return x;
}
bool lower_value_equal(struct lower_value a, struct lower_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LOWER_VALUE_STR:
        return slice_equal(a.str, b.str);
    case LOWER_VALUE_NUM:
        return a.num == b.num;
    case LOWER_VALUE_BOOL:
        return a.bool_ == b.bool_;
    default:
        return true;
    }
}
int lower_value_compare(struct lower_value a, struct lower_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LOWER_VALUE_STR: {
        return slice_compare(a.str, b.str);
    }
    case LOWER_VALUE_NUM: {
        return (a.num > b.num) - (a.num < b.num);
    }
    case LOWER_VALUE_BOOL: {
        return (a.bool_ > b.bool_) - (a.bool_ < b.bool_);
    }
    default:
        return 0;
    }
}
struct record_seg_list record_seg_list_clone(struct record_seg_list x) {
    struct record_seg_list copy = COPY(x);
    return copy;
}
bool record_seg_list_equal(struct record_seg_list a, struct record_seg_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(record_seg_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int record_seg_list_compare(struct record_seg_list a, struct record_seg_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = record_seg_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct record_geometry record_geometry_clone(const struct record_geometry *x) {
    struct record_geometry copy = *x;
    switch (copy.kind) {
    case RECORD_GEOMETRY_PATH:
        copy.path = record_seg_list_clone(copy.path);
        break;
    default:
        break;
    }
    return copy;
}
bool record_geometry_equal(const struct record_geometry *a, const struct record_geometry *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RECORD_GEOMETRY_PATH:
        return record_seg_list_equal(a->path, b->path);
    case RECORD_GEOMETRY_ELLIPSE:
        return a->ellipse.cx == b->ellipse.cx && a->ellipse.cy == b->ellipse.cy && a->ellipse.rx == b->ellipse.rx && a->ellipse.ry == b->ellipse.ry;
    case RECORD_GEOMETRY_RECT:
        return a->rect.x == b->rect.x && a->rect.y == b->rect.y && a->rect.w == b->rect.w && a->rect.h == b->rect.h && a->rect.rx == b->rect.rx && a->rect.ry == b->rect.ry;
    default:
        return true;
    }
}
int record_geometry_compare(const struct record_geometry *a, const struct record_geometry *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RECORD_GEOMETRY_PATH: {
        return record_seg_list_compare(a->path, b->path);
    }
    case RECORD_GEOMETRY_ELLIPSE: {
        int order = (a->ellipse.cx > b->ellipse.cx) - (a->ellipse.cx < b->ellipse.cx);
        if (!order) order = (a->ellipse.cy > b->ellipse.cy) - (a->ellipse.cy < b->ellipse.cy);
        if (!order) order = (a->ellipse.rx > b->ellipse.rx) - (a->ellipse.rx < b->ellipse.rx);
        return order ? order : (a->ellipse.ry > b->ellipse.ry) - (a->ellipse.ry < b->ellipse.ry);
    }
    case RECORD_GEOMETRY_RECT: {
        int order = (a->rect.x > b->rect.x) - (a->rect.x < b->rect.x);
        if (!order) order = (a->rect.y > b->rect.y) - (a->rect.y < b->rect.y);
        if (!order) order = (a->rect.w > b->rect.w) - (a->rect.w < b->rect.w);
        if (!order) order = (a->rect.h > b->rect.h) - (a->rect.h < b->rect.h);
        if (!order) order = (a->rect.rx > b->rect.rx) - (a->rect.rx < b->rect.rx);
        return order ? order : (a->rect.ry > b->rect.ry) - (a->rect.ry < b->rect.ry);
    }
    default:
        return 0;
    }
}
struct record_seg record_seg_clone(struct record_seg x) {
    return x;
}
bool record_seg_equal(struct record_seg a, struct record_seg b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case RECORD_SEG_MOVE:
        return a.move.x == b.move.x && a.move.y == b.move.y;
    case RECORD_SEG_LINE:
        return a.line.x == b.line.x && a.line.y == b.line.y;
    case RECORD_SEG_CUBIC:
        return a.cubic.x1 == b.cubic.x1 && a.cubic.y1 == b.cubic.y1 && a.cubic.x2 == b.cubic.x2 && a.cubic.y2 == b.cubic.y2 && a.cubic.x == b.cubic.x && a.cubic.y == b.cubic.y;
    default:
        return true;
    }
}
int record_seg_compare(struct record_seg a, struct record_seg b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case RECORD_SEG_MOVE: {
        int order = (a.move.x > b.move.x) - (a.move.x < b.move.x);
        return order ? order : (a.move.y > b.move.y) - (a.move.y < b.move.y);
    }
    case RECORD_SEG_LINE: {
        int order = (a.line.x > b.line.x) - (a.line.x < b.line.x);
        return order ? order : (a.line.y > b.line.y) - (a.line.y < b.line.y);
    }
    case RECORD_SEG_CUBIC: {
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
struct record_geometry_option record_geometry_option_clone(struct record_geometry_option x) {
    struct record_geometry_option copy = x;
    if (copy.some) copy.value = record_geometry_clone(&copy.value);
    return copy;
}
bool record_geometry_option_equal(struct record_geometry_option a, struct record_geometry_option b) {
    return a.some == b.some && (!a.some || record_geometry_equal(&a.value, &b.value));
}
int record_geometry_option_compare(struct record_geometry_option a, struct record_geometry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return record_geometry_compare(&a.value, &b.value);
}
