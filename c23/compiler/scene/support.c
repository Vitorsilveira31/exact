// Copies, equality and order of the types of scene.h.
#include "scene.h"

struct access_set access_set_clone(const struct access_set *x) {
    return *x;
}
bool access_set_equal(const struct access_set *a, const struct access_set *b) {
    return a->node == b->node && a->position == b->position && a->size == b->size && a->rows == b->rows && a->columns == b->columns && a->row == b->row && a->column == b->column && a->multiselectable == b->multiselectable && a->role_offset == b->role_offset && a->role_count == b->role_count;
}
int access_set_compare(const struct access_set *a, const struct access_set *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->position > b->position) - (a->position < b->position);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->rows > b->rows) - (a->rows < b->rows);
    if (!order) order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = (a->multiselectable > b->multiselectable) - (a->multiselectable < b->multiselectable);
    if (!order) order = (a->role_offset > b->role_offset) - (a->role_offset < b->role_offset);
    return order ? order : (a->role_count > b->role_count) - (a->role_count < b->role_count);
}
struct exgl_glyph exgl_glyph_clone(struct exgl_glyph x) {
    return x;
}
bool exgl_glyph_equal(struct exgl_glyph a, struct exgl_glyph b) {
    return a.gid == b.gid && a.x == b.x && a.y == b.y && a.advance == b.advance && a.source_start == b.source_start && a.source_end == b.source_end;
}
int exgl_glyph_compare(struct exgl_glyph a, struct exgl_glyph b) {
    int order = (a.gid > b.gid) - (a.gid < b.gid);
    if (!order) order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.advance > b.advance) - (a.advance < b.advance);
    if (!order) order = (a.source_start > b.source_start) - (a.source_start < b.source_start);
    return order ? order : (a.source_end > b.source_end) - (a.source_end < b.source_end);
}
struct exgl_glyph_list exgl_glyph_list_clone(struct exgl_glyph_list x) {
    struct exgl_glyph_list copy = COPY(x);
    return copy;
}
bool exgl_glyph_list_equal(struct exgl_glyph_list a, struct exgl_glyph_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exgl_glyph_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int exgl_glyph_list_compare(struct exgl_glyph_list a, struct exgl_glyph_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exgl_glyph_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exgl_run exgl_run_clone(const struct exgl_run *x) {
    struct exgl_run copy = *x;
    copy.glyphs = exgl_glyph_list_clone(copy.glyphs);
    return copy;
}
bool exgl_run_equal(const struct exgl_run *a, const struct exgl_run *b) {
    return a->face_index == b->face_index && a->size_bits == b->size_bits && a->color_rgba == b->color_rgba && a->decorations == b->decorations && exgl_glyph_list_equal(a->glyphs, b->glyphs);
}
int exgl_run_compare(const struct exgl_run *a, const struct exgl_run *b) {
    int order = (a->face_index > b->face_index) - (a->face_index < b->face_index);
    if (!order) order = (a->size_bits > b->size_bits) - (a->size_bits < b->size_bits);
    if (!order) order = (a->color_rgba > b->color_rgba) - (a->color_rgba < b->color_rgba);
    if (!order) order = (a->decorations > b->decorations) - (a->decorations < b->decorations);
    return order ? order : exgl_glyph_list_compare(a->glyphs, b->glyphs);
}
struct exgl_run_list exgl_run_list_clone(struct exgl_run_list x) {
    struct exgl_run_list copy = COPY(x);
    EACH (item, copy) *item = exgl_run_clone(item);
    return copy;
}
bool exgl_run_list_equal(struct exgl_run_list a, struct exgl_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exgl_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exgl_run_list_compare(struct exgl_run_list a, struct exgl_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exgl_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exgl_line exgl_line_clone(const struct exgl_line *x) {
    struct exgl_line copy = *x;
    copy.runs = exgl_run_list_clone(copy.runs);
    return copy;
}
bool exgl_line_equal(const struct exgl_line *a, const struct exgl_line *b) {
    return a->origin_x == b->origin_x && a->origin_y == b->origin_y && a->baseline == b->baseline && a->used == b->used && a->height == b->height && exgl_run_list_equal(a->runs, b->runs);
}
int exgl_line_compare(const struct exgl_line *a, const struct exgl_line *b) {
    int order = (a->origin_x > b->origin_x) - (a->origin_x < b->origin_x);
    if (!order) order = (a->origin_y > b->origin_y) - (a->origin_y < b->origin_y);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->used > b->used) - (a->used < b->used);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    return order ? order : exgl_run_list_compare(a->runs, b->runs);
}
struct exgl_line_list exgl_line_list_clone(struct exgl_line_list x) {
    struct exgl_line_list copy = COPY(x);
    EACH (item, copy) *item = exgl_line_clone(item);
    return copy;
}
bool exgl_line_list_equal(struct exgl_line_list a, struct exgl_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exgl_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exgl_line_list_compare(struct exgl_line_list a, struct exgl_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exgl_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exgl_document exgl_document_clone(const struct exgl_document *x) {
    struct exgl_document copy = *x;
    copy.lines = exgl_line_list_clone(copy.lines);
    return copy;
}
bool exgl_document_equal(const struct exgl_document *a, const struct exgl_document *b) {
    return a->version == b->version && a->rtl == b->rtl && slice_equal(a->source_text, b->source_text) && exgl_line_list_equal(a->lines, b->lines);
}
int exgl_document_compare(const struct exgl_document *a, const struct exgl_document *b) {
    int order = (a->version > b->version) - (a->version < b->version);
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    if (!order) order = slice_compare(a->source_text, b->source_text);
    return order ? order : exgl_line_list_compare(a->lines, b->lines);
}
struct exgl_fields exgl_fields_clone(const struct exgl_fields *x) {
    struct exgl_fields copy = *x;
    copy.value = u8_list_clone(copy.value);
    return copy;
}
bool exgl_fields_equal(const struct exgl_fields *a, const struct exgl_fields *b) {
    return u8_list_equal(a->value, b->value);
}
int exgl_fields_compare(const struct exgl_fields *a, const struct exgl_fields *b) {
    return u8_list_compare(a->value, b->value);
}
struct wire_easing wire_easing_clone(const struct wire_easing *x) {
    struct wire_easing copy = *x;
    switch (copy.kind) {
    case WIRE_EASING_PIECEWISE_LINEAR:
        copy.piecewise_linear = f32_f32_pair_list_clone(copy.piecewise_linear);
        break;
    default:
        break;
    }
    return copy;
}
bool wire_easing_equal(const struct wire_easing *a, const struct wire_easing *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WIRE_EASING_CUBIC_BEZIER:
        return a->cubic_bezier.x1 == b->cubic_bezier.x1 && a->cubic_bezier.y1 == b->cubic_bezier.y1 && a->cubic_bezier.x2 == b->cubic_bezier.x2 && a->cubic_bezier.y2 == b->cubic_bezier.y2;
    case WIRE_EASING_PIECEWISE_LINEAR:
        return f32_f32_pair_list_equal(a->piecewise_linear, b->piecewise_linear);
    default:
        return true;
    }
}
int wire_easing_compare(const struct wire_easing *a, const struct wire_easing *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WIRE_EASING_CUBIC_BEZIER: {
        int order = (a->cubic_bezier.x1 > b->cubic_bezier.x1) - (a->cubic_bezier.x1 < b->cubic_bezier.x1);
        if (!order) order = (a->cubic_bezier.y1 > b->cubic_bezier.y1) - (a->cubic_bezier.y1 < b->cubic_bezier.y1);
        if (!order) order = (a->cubic_bezier.x2 > b->cubic_bezier.x2) - (a->cubic_bezier.x2 < b->cubic_bezier.x2);
        return order ? order : (a->cubic_bezier.y2 > b->cubic_bezier.y2) - (a->cubic_bezier.y2 < b->cubic_bezier.y2);
    }
    case WIRE_EASING_PIECEWISE_LINEAR: {
        return f32_f32_pair_list_compare(a->piecewise_linear, b->piecewise_linear);
    }
    default:
        return 0;
    }
}
struct wire_easing_option wire_easing_option_clone(struct wire_easing_option x) {
    struct wire_easing_option copy = x;
    if (copy.some) copy.value = wire_easing_clone(&copy.value);
    return copy;
}
bool wire_easing_option_equal(struct wire_easing_option a, struct wire_easing_option b) {
    return a.some == b.some && (!a.some || wire_easing_equal(&a.value, &b.value));
}
int wire_easing_option_compare(struct wire_easing_option a, struct wire_easing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wire_easing_compare(&a.value, &b.value);
}
struct wire_stop wire_stop_clone(const struct wire_stop *x) {
    struct wire_stop copy = *x;
    copy.easing = wire_easing_option_clone(copy.easing);
    return copy;
}
bool wire_stop_equal(const struct wire_stop *a, const struct wire_stop *b) {
    return a->offset == b->offset && wire_easing_option_equal(a->easing, b->easing) && f32_option_equal(a->opacity, b->opacity) && f32_x4_option_equal(a->translate, b->translate) && f32_x2_option_equal(a->scale, b->scale) && f32_option_equal(a->rotate, b->rotate) && u32_x2_option_equal(a->background, b->background);
}
int wire_stop_compare(const struct wire_stop *a, const struct wire_stop *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    if (!order) order = wire_easing_option_compare(a->easing, b->easing);
    if (!order) order = f32_option_compare(a->opacity, b->opacity);
    if (!order) order = f32_x4_option_compare(a->translate, b->translate);
    if (!order) order = f32_x2_option_compare(a->scale, b->scale);
    if (!order) order = f32_option_compare(a->rotate, b->rotate);
    return order ? order : u32_x2_option_compare(a->background, b->background);
}
struct wire_stop_list wire_stop_list_clone(struct wire_stop_list x) {
    struct wire_stop_list copy = COPY(x);
    EACH (item, copy) *item = wire_stop_clone(item);
    return copy;
}
bool wire_stop_list_equal(struct wire_stop_list a, struct wire_stop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(wire_stop_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int wire_stop_list_compare(struct wire_stop_list a, struct wire_stop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = wire_stop_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wire_anim wire_anim_clone(const struct wire_anim *x) {
    struct wire_anim copy = *x;
    copy.easing = wire_easing_clone(&copy.easing);
    copy.stops = wire_stop_list_clone(copy.stops);
    return copy;
}
bool wire_anim_equal(const struct wire_anim *a, const struct wire_anim *b) {
    return slice_equal(a->name, b->name) && a->duration_ms == b->duration_ms && a->delay_ms == b->delay_ms && a->iterations == b->iterations && a->infinite == b->infinite && a->paused == b->paused && a->direction == b->direction && a->fill_mode == b->fill_mode && wire_easing_equal(&a->easing, &b->easing) && wire_stop_list_equal(a->stops, b->stops);
}
int wire_anim_compare(const struct wire_anim *a, const struct wire_anim *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->duration_ms > b->duration_ms) - (a->duration_ms < b->duration_ms);
    if (!order) order = (a->delay_ms > b->delay_ms) - (a->delay_ms < b->delay_ms);
    if (!order) order = (a->iterations > b->iterations) - (a->iterations < b->iterations);
    if (!order) order = (a->infinite > b->infinite) - (a->infinite < b->infinite);
    if (!order) order = (a->paused > b->paused) - (a->paused < b->paused);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->fill_mode > b->fill_mode) - (a->fill_mode < b->fill_mode);
    if (!order) order = wire_easing_compare(&a->easing, &b->easing);
    return order ? order : wire_stop_list_compare(a->stops, b->stops);
}
struct wire_timeline wire_timeline_clone(const struct wire_timeline *x) {
    struct wire_timeline copy = *x;
    copy.scope = u32_list_clone(copy.scope);
    return copy;
}
bool wire_timeline_equal(const struct wire_timeline *a, const struct wire_timeline *b) {
    return a->source == b->source && a->consumer == b->consumer && a->horizontal == b->horizontal && a->drag == b->drag && a->percent_mask == b->percent_mask && f32_x2_equal(&a->range, &b->range) && u32_list_equal(a->scope, b->scope);
}
int wire_timeline_compare(const struct wire_timeline *a, const struct wire_timeline *b) {
    int order = (a->source > b->source) - (a->source < b->source);
    if (!order) order = (a->consumer > b->consumer) - (a->consumer < b->consumer);
    if (!order) order = (a->horizontal > b->horizontal) - (a->horizontal < b->horizontal);
    if (!order) order = (a->drag > b->drag) - (a->drag < b->drag);
    if (!order) order = (a->percent_mask > b->percent_mask) - (a->percent_mask < b->percent_mask);
    if (!order) order = f32_x2_compare(&a->range, &b->range);
    return order ? order : u32_list_compare(a->scope, b->scope);
}
struct wire_cursor wire_cursor_clone(const struct wire_cursor *x) {
    struct wire_cursor copy = *x;
    copy.first = u8_list_clone(copy.first);
    return copy;
}
bool wire_cursor_equal(const struct wire_cursor *a, const struct wire_cursor *b) {
    return u8_list_equal(a->first, b->first) && a->second == b->second;
}
int wire_cursor_compare(const struct wire_cursor *a, const struct wire_cursor *b) {
    int order = u8_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct wire_anim_list wire_anim_list_clone(struct wire_anim_list x) {
    struct wire_anim_list copy = COPY(x);
    EACH (item, copy) *item = wire_anim_clone(item);
    return copy;
}
bool wire_anim_list_equal(struct wire_anim_list a, struct wire_anim_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(wire_anim_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int wire_anim_list_compare(struct wire_anim_list a, struct wire_anim_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = wire_anim_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wire_timeline_option wire_timeline_option_clone(struct wire_timeline_option x) {
    struct wire_timeline_option copy = x;
    if (copy.some) copy.value = wire_timeline_clone(&copy.value);
    return copy;
}
bool wire_timeline_option_equal(struct wire_timeline_option a, struct wire_timeline_option b) {
    return a.some == b.some && (!a.some || wire_timeline_equal(&a.value, &b.value));
}
int wire_timeline_option_compare(struct wire_timeline_option a, struct wire_timeline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wire_timeline_compare(&a.value, &b.value);
}
struct wire_motion wire_motion_clone(const struct wire_motion *x) {
    struct wire_motion copy = *x;
    copy.enter = wire_anim_list_clone(copy.enter);
    copy.exit = wire_anim_list_clone(copy.exit);
    copy.timeline = wire_timeline_option_clone(copy.timeline);
    return copy;
}
bool wire_motion_equal(const struct wire_motion *a, const struct wire_motion *b) {
    return wire_anim_list_equal(a->enter, b->enter) && wire_anim_list_equal(a->exit, b->exit) && wire_timeline_option_equal(a->timeline, b->timeline);
}
int wire_motion_compare(const struct wire_motion *a, const struct wire_motion *b) {
    int order = wire_anim_list_compare(a->enter, b->enter);
    if (!order) order = wire_anim_list_compare(a->exit, b->exit);
    return order ? order : wire_timeline_option_compare(a->timeline, b->timeline);
}
struct scene_position scene_position_clone(struct scene_position x) {
    return x;
}
bool scene_position_equal(struct scene_position a, struct scene_position b) {
    return a.node == b.node && a.tx == b.tx && a.ty == b.ty;
}
int scene_position_compare(struct scene_position a, struct scene_position b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.tx > b.tx) - (a.tx < b.tx);
    return order ? order : (a.ty > b.ty) - (a.ty < b.ty);
}
struct scene_gradient_stop scene_gradient_stop_clone(struct scene_gradient_stop x) {
    return x;
}
bool scene_gradient_stop_equal(struct scene_gradient_stop a, struct scene_gradient_stop b) {
    return a.at == b.at && a.rgba == b.rgba;
}
int scene_gradient_stop_compare(struct scene_gradient_stop a, struct scene_gradient_stop b) {
    int order = (a.at > b.at) - (a.at < b.at);
    return order ? order : (a.rgba > b.rgba) - (a.rgba < b.rgba);
}
struct scene_gradient_stop_x16 scene_gradient_stop_x16_clone(const struct scene_gradient_stop_x16 *x) {
    return *x;
}
bool scene_gradient_stop_x16_equal(const struct scene_gradient_stop_x16 *a, const struct scene_gradient_stop_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(scene_gradient_stop_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int scene_gradient_stop_x16_compare(const struct scene_gradient_stop_x16 *a, const struct scene_gradient_stop_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = scene_gradient_stop_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct gradient_ramp gradient_ramp_clone(const struct gradient_ramp *x) {
    return *x;
}
bool gradient_ramp_equal(const struct gradient_ramp *a, const struct gradient_ramp *b) {
    return a->count == b->count && scene_gradient_stop_x16_equal(&a->stops, &b->stops);
}
int gradient_ramp_compare(const struct gradient_ramp *a, const struct gradient_ramp *b) {
    int order = (a->count > b->count) - (a->count < b->count);
    return order ? order : scene_gradient_stop_x16_compare(&a->stops, &b->stops);
}
struct gradient_layer gradient_layer_clone(const struct gradient_layer *x) {
    return *x;
}
bool gradient_layer_equal(const struct gradient_layer *a, const struct gradient_layer *b) {
    return a->start_x == b->start_x && a->start_y == b->start_y && a->end_x == b->end_x && a->end_y == b->end_y && gradient_ramp_equal(&a->light, &b->light) && gradient_ramp_equal(&a->dark, &b->dark);
}
int gradient_layer_compare(const struct gradient_layer *a, const struct gradient_layer *b) {
    int order = (a->start_x > b->start_x) - (a->start_x < b->start_x);
    if (!order) order = (a->start_y > b->start_y) - (a->start_y < b->start_y);
    if (!order) order = (a->end_x > b->end_x) - (a->end_x < b->end_x);
    if (!order) order = (a->end_y > b->end_y) - (a->end_y < b->end_y);
    if (!order) order = gradient_ramp_compare(&a->light, &b->light);
    return order ? order : gradient_ramp_compare(&a->dark, &b->dark);
}
struct transition_timing transition_timing_clone(const struct transition_timing *x) {
    return *x;
}
bool transition_timing_equal(const struct transition_timing *a, const struct transition_timing *b) {
    return a->curve == b->curve && a->duration == b->duration && a->delay == b->delay && a->stiffness == b->stiffness && a->damping == b->damping && a->mass == b->mass && a->x1 == b->x1 && a->y1 == b->y1 && a->x2 == b->x2 && a->y2 == b->y2;
}
int transition_timing_compare(const struct transition_timing *a, const struct transition_timing *b) {
    int order = (a->curve > b->curve) - (a->curve < b->curve);
    if (!order) order = (a->duration > b->duration) - (a->duration < b->duration);
    if (!order) order = (a->delay > b->delay) - (a->delay < b->delay);
    if (!order) order = (a->stiffness > b->stiffness) - (a->stiffness < b->stiffness);
    if (!order) order = (a->damping > b->damping) - (a->damping < b->damping);
    if (!order) order = (a->mass > b->mass) - (a->mass < b->mass);
    if (!order) order = (a->x1 > b->x1) - (a->x1 < b->x1);
    if (!order) order = (a->y1 > b->y1) - (a->y1 < b->y1);
    if (!order) order = (a->x2 > b->x2) - (a->x2 < b->x2);
    return order ? order : (a->y2 > b->y2) - (a->y2 < b->y2);
}
struct scene_header scene_header_clone(const struct scene_header *x) {
    return *x;
}
bool scene_header_equal(const struct scene_header *a, const struct scene_header *b) {
    return a->session == b->session && a->revision == b->revision && a->base == b->base && a->tables == b->tables && a->schema == b->schema && a->generation == b->generation && a->whole == b->whole && a->roots == b->roots;
}
int scene_header_compare(const struct scene_header *a, const struct scene_header *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = (a->tables > b->tables) - (a->tables < b->tables);
    if (!order) order = (a->schema > b->schema) - (a->schema < b->schema);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
    return order ? order : (a->roots > b->roots) - (a->roots < b->roots);
}
struct removal removal_clone(struct removal x) {
    return x;
}
bool removal_equal(struct removal a, struct removal b) {
    return a.key == b.key && a.table == b.table;
}
int removal_compare(struct removal a, struct removal b) {
    int order = (a.key > b.key) - (a.key < b.key);
    return order ? order : (a.table > b.table) - (a.table < b.table);
}
struct scene_target scene_target_clone(struct scene_target x) {
    return x;
}
bool scene_target_equal(struct scene_target a, struct scene_target b) {
    return a.revision == b.revision && a.node == b.node && a.generation == b.generation;
}
int scene_target_compare(struct scene_target a, struct scene_target b) {
    int order = (a.revision > b.revision) - (a.revision < b.revision);
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct scene_observation scene_observation_clone(const struct scene_observation *x) {
    return *x;
}
bool scene_observation_equal(const struct scene_observation *a, const struct scene_observation *b) {
    return a->session == b->session && a->revision == b->revision && a->generation == b->generation && a->node == b->node && a->node_generation == b->node_generation && a->interaction == b->interaction && a->kind == b->kind && a->phase == b->phase && a->value_offset == b->value_offset && a->value_count == b->value_count;
}
int scene_observation_compare(const struct scene_observation *a, const struct scene_observation *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->node_generation > b->node_generation) - (a->node_generation < b->node_generation);
    if (!order) order = (a->interaction > b->interaction) - (a->interaction < b->interaction);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = (a->value_offset > b->value_offset) - (a->value_offset < b->value_offset);
    return order ? order : (a->value_count > b->value_count) - (a->value_count < b->value_count);
}
struct acknowledgement acknowledgement_clone(struct acknowledgement x) {
    return x;
}
bool acknowledgement_equal(struct acknowledgement a, struct acknowledgement b) {
    return a.session == b.session && a.revision == b.revision && a.generation == b.generation;
}
int acknowledgement_compare(struct acknowledgement a, struct acknowledgement b) {
    int order = (a.session > b.session) - (a.session < b.session);
    if (!order) order = (a.revision > b.revision) - (a.revision < b.revision);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct scene_metrics scene_metrics_clone(struct scene_metrics x) {
    return x;
}
bool scene_metrics_equal(struct scene_metrics a, struct scene_metrics b) {
    return a.width == b.width && a.height == b.height && a.baseline == b.baseline;
}
int scene_metrics_compare(struct scene_metrics a, struct scene_metrics b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    return order ? order : (a.baseline > b.baseline) - (a.baseline < b.baseline);
}
struct resolved_style resolved_style_clone(const struct resolved_style *x) {
    return *x;
}
bool resolved_style_equal(const struct resolved_style *a, const struct resolved_style *b) {
    return a->size == b->size && a->weight == b->weight && a->slant == b->slant && a->stretch == b->stretch && a->optical == b->optical && a->family == b->family && a->line_height_set == b->line_height_set && a->line_height == b->line_height && a->spacing == b->spacing && a->numeric == b->numeric && a->ligatures == b->ligatures && a->bold == b->bold && a->variations_offset == b->variations_offset && a->variations_count == b->variations_count && a->features_offset == b->features_offset && a->features_count == b->features_count;
}
int resolved_style_compare(const struct resolved_style *a, const struct resolved_style *b) {
    int order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->slant > b->slant) - (a->slant < b->slant);
    if (!order) order = (a->stretch > b->stretch) - (a->stretch < b->stretch);
    if (!order) order = (a->optical > b->optical) - (a->optical < b->optical);
    if (!order) order = (a->family > b->family) - (a->family < b->family);
    if (!order) order = (a->line_height_set > b->line_height_set) - (a->line_height_set < b->line_height_set);
    if (!order) order = (a->line_height > b->line_height) - (a->line_height < b->line_height);
    if (!order) order = (a->spacing > b->spacing) - (a->spacing < b->spacing);
    if (!order) order = (a->numeric > b->numeric) - (a->numeric < b->numeric);
    if (!order) order = (a->ligatures > b->ligatures) - (a->ligatures < b->ligatures);
    if (!order) order = (a->bold > b->bold) - (a->bold < b->bold);
    if (!order) order = (a->variations_offset > b->variations_offset) - (a->variations_offset < b->variations_offset);
    if (!order) order = (a->variations_count > b->variations_count) - (a->variations_count < b->variations_count);
    if (!order) order = (a->features_offset > b->features_offset) - (a->features_offset < b->features_offset);
    return order ? order : (a->features_count > b->features_count) - (a->features_count < b->features_count);
}
struct measure_run measure_run_clone(const struct measure_run *x) {
    return *x;
}
bool measure_run_equal(const struct measure_run *a, const struct measure_run *b) {
    return resolved_style_equal(&a->style, &b->style) && a->text_offset == b->text_offset && a->text_count == b->text_count;
}
int measure_run_compare(const struct measure_run *a, const struct measure_run *b) {
    int order = resolved_style_compare(&a->style, &b->style);
    if (!order) order = (a->text_offset > b->text_offset) - (a->text_offset < b->text_offset);
    return order ? order : (a->text_count > b->text_count) - (a->text_count < b->text_count);
}
struct measure_paragraph measure_paragraph_clone(const struct measure_paragraph *x) {
    return *x;
}
bool measure_paragraph_equal(const struct measure_paragraph *a, const struct measure_paragraph *b) {
    return resolved_style_equal(&a->strut, &b->strut) && a->markup == b->markup && a->direction == b->direction && a->alignment == b->alignment && a->clamp == b->clamp && a->overflow == b->overflow && a->wrap == b->wrap && a->whitespace == b->whitespace && a->wrap_style == b->wrap_style && a->indent == b->indent && a->hyphens == b->hyphens && a->trim == b->trim && a->edge == b->edge && a->field == b->field;
}
int measure_paragraph_compare(const struct measure_paragraph *a, const struct measure_paragraph *b) {
    int order = resolved_style_compare(&a->strut, &b->strut);
    if (!order) order = (a->markup > b->markup) - (a->markup < b->markup);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->alignment > b->alignment) - (a->alignment < b->alignment);
    if (!order) order = (a->clamp > b->clamp) - (a->clamp < b->clamp);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = (a->wrap > b->wrap) - (a->wrap < b->wrap);
    if (!order) order = (a->whitespace > b->whitespace) - (a->whitespace < b->whitespace);
    if (!order) order = (a->wrap_style > b->wrap_style) - (a->wrap_style < b->wrap_style);
    if (!order) order = (a->indent > b->indent) - (a->indent < b->indent);
    if (!order) order = (a->hyphens > b->hyphens) - (a->hyphens < b->hyphens);
    if (!order) order = (a->trim > b->trim) - (a->trim < b->trim);
    if (!order) order = (a->edge > b->edge) - (a->edge < b->edge);
    return order ? order : (a->field > b->field) - (a->field < b->field);
}
struct natural_image_size natural_image_size_clone(const struct natural_image_size *x) {
    return *x;
}
bool natural_image_size_equal(const struct natural_image_size *a, const struct natural_image_size *b) {
    return a->session == b->session && a->revision == b->revision && a->node == b->node && a->generation == b->generation && a->width == b->width && a->height == b->height && a->source_offset == b->source_offset && a->source_count == b->source_count;
}
int natural_image_size_compare(const struct natural_image_size *a, const struct natural_image_size *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->source_offset > b->source_offset) - (a->source_offset < b->source_offset);
    return order ? order : (a->source_count > b->source_count) - (a->source_count < b->source_count);
}
struct replace replace_clone(struct replace x) {
    return x;
}
bool replace_equal(struct replace a, struct replace b) {
    return a.node == b.node && a.from == b.from;
}
int replace_compare(struct replace a, struct replace b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.from > b.from) - (a.from < b.from);
}
struct native_decision native_decision_clone(struct native_decision x) {
    return x;
}
bool native_decision_equal(struct native_decision a, struct native_decision b) {
    return a.request == b.request && a.node == b.node && a.generation == b.generation && a.allowed == b.allowed;
}
int native_decision_compare(struct native_decision a, struct native_decision b) {
    int order = (a.request > b.request) - (a.request < b.request);
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.generation > b.generation) - (a.generation < b.generation);
    return order ? order : (a.allowed > b.allowed) - (a.allowed < b.allowed);
}
struct scene_node scene_node_clone(const struct scene_node *x) {
    return *x;
}
bool scene_node_equal(const struct scene_node *a, const struct scene_node *b) {
    return a->node == b->node && a->generation == b->generation && a->kind == b->kind && a->flags == b->flags && a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height && a->children_offset == b->children_offset && a->children_count == b->children_count;
}
int scene_node_compare(const struct scene_node *a, const struct scene_node *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->children_offset > b->children_offset) - (a->children_offset < b->children_offset);
    return order ? order : (a->children_count > b->children_count) - (a->children_count < b->children_count);
}
struct scene_text scene_text_clone(struct scene_text x) {
    return x;
}
bool scene_text_equal(struct scene_text a, struct scene_text b) {
    return a.node == b.node
        && a.text_offset == b.text_offset
        && a.text_count == b.text_count
#if EXACT_NATIVE
        && a.selectable == b.selectable
#endif
        ;
}
int scene_text_compare(struct scene_text a, struct scene_text b) {
    int order = 0;
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.text_offset > b.text_offset) - (a.text_offset < b.text_offset);
    if (!order) order = (a.text_count > b.text_count) - (a.text_count < b.text_count);
#if EXACT_NATIVE
    if (!order) order = (a.selectable > b.selectable) - (a.selectable < b.selectable);
#endif
    return order;
}
struct scene_label scene_label_clone(struct scene_label x) {
    return x;
}
bool scene_label_equal(struct scene_label a, struct scene_label b) {
    return a.node == b.node && a.label_offset == b.label_offset && a.label_count == b.label_count;
}
int scene_label_compare(struct scene_label a, struct scene_label b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.label_offset > b.label_offset) - (a.label_offset < b.label_offset);
    return order ? order : (a.label_count > b.label_count) - (a.label_count < b.label_count);
}
struct scene_authored scene_authored_clone(struct scene_authored x) {
    return x;
}
bool scene_authored_equal(struct scene_authored a, struct scene_authored b) {
    return a.node == b.node && a.role == b.role && a.state == b.state && a.value == b.value;
}
int scene_authored_compare(struct scene_authored a, struct scene_authored b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.role > b.role) - (a.role < b.role);
    if (!order) order = (a.state > b.state) - (a.state < b.state);
    return order ? order : (a.value > b.value) - (a.value < b.value);
}
struct scene_font scene_font_clone(struct scene_font x) {
    return x;
}
bool scene_font_equal(struct scene_font a, struct scene_font b) {
    return a.node == b.node && a.size == b.size;
}
int scene_font_compare(struct scene_font a, struct scene_font b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.size > b.size) - (a.size < b.size);
}
struct slop slop_clone(struct slop x) {
    return x;
}
bool slop_equal(struct slop a, struct slop b) {
    return a.node == b.node && a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.left == b.left;
}
int slop_compare(struct slop a, struct slop b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.top > b.top) - (a.top < b.top);
    if (!order) order = (a.right > b.right) - (a.right < b.right);
    if (!order) order = (a.bottom > b.bottom) - (a.bottom < b.bottom);
    return order ? order : (a.left > b.left) - (a.left < b.left);
}
struct scene_entry scene_entry_clone(const struct scene_entry *x) {
    return *x;
}
bool scene_entry_equal(const struct scene_entry *a, const struct scene_entry *b) {
    return a->visit == b->visit
        && a->node == b->node
        && a->outlet == b->outlet
        && a->order == b->order
        && a->presentation == b->presentation
        && a->url_offset == b->url_offset
        && a->url_count == b->url_count
        && a->route == b->route
        && a->modal_group == b->modal_group
        && a->column == b->column
        && a->presented_stack == b->presented_stack
#if EXACT_NATIVE
        && a->back_withheld == b->back_withheld
#endif
        ;
}
int scene_entry_compare(const struct scene_entry *a, const struct scene_entry *b) {
    int order = 0;
    if (!order) order = (a->visit > b->visit) - (a->visit < b->visit);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->outlet > b->outlet) - (a->outlet < b->outlet);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = (a->presentation > b->presentation) - (a->presentation < b->presentation);
    if (!order) order = (a->url_offset > b->url_offset) - (a->url_offset < b->url_offset);
    if (!order) order = (a->url_count > b->url_count) - (a->url_count < b->url_count);
    if (!order) order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = (a->modal_group > b->modal_group) - (a->modal_group < b->modal_group);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = (a->presented_stack > b->presented_stack) - (a->presented_stack < b->presented_stack);
#if EXACT_NATIVE
    if (!order) order = (a->back_withheld > b->back_withheld) - (a->back_withheld < b->back_withheld);
#endif
    return order;
}
struct scene_site scene_site_clone(struct scene_site x) {
    return x;
}
bool scene_site_equal(struct scene_site a, struct scene_site b) {
    return a.node == b.node
        && a.site == b.site
#if EXACT_NATIVE
        && a.grouped_edges == b.grouped_edges
#endif
#if EXACT_GEOMETRY_OBSERVERS && EXACT_NATIVE
        && a.resize == b.resize
        && a.intersect == b.intersect
        && a.observer_root == b.observer_root
        && a.margin_percent == b.margin_percent
        && f32_x4_equal(&a.margin, &b.margin)
        && a.content_x == b.content_x
        && a.content_y == b.content_y
        && a.content_width == b.content_width
        && a.content_height == b.content_height
#endif
        ;
}
int scene_site_compare(struct scene_site a, struct scene_site b) {
    int order = 0;
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.site > b.site) - (a.site < b.site);
#if EXACT_NATIVE
    if (!order) order = (a.grouped_edges > b.grouped_edges) - (a.grouped_edges < b.grouped_edges);
#endif
#if EXACT_GEOMETRY_OBSERVERS && EXACT_NATIVE
    if (!order) order = (a.resize > b.resize) - (a.resize < b.resize);
    if (!order) order = (a.intersect > b.intersect) - (a.intersect < b.intersect);
    if (!order) order = (a.observer_root > b.observer_root) - (a.observer_root < b.observer_root);
    if (!order) order = (a.margin_percent > b.margin_percent) - (a.margin_percent < b.margin_percent);
    if (!order) order = f32_x4_compare(&a.margin, &b.margin);
    if (!order) order = (a.content_x > b.content_x) - (a.content_x < b.content_x);
    if (!order) order = (a.content_y > b.content_y) - (a.content_y < b.content_y);
    if (!order) order = (a.content_width > b.content_width) - (a.content_width < b.content_width);
    if (!order) order = (a.content_height > b.content_height) - (a.content_height < b.content_height);
#endif
    return order;
}
struct scene_paint scene_paint_clone(const struct scene_paint *x) {
    return *x;
}
bool scene_paint_equal(const struct scene_paint *a, const struct scene_paint *b) {
    return a->node == b->node && a->background_light == b->background_light && a->background_dark == b->background_dark && a->top == b->top && a->top_light == b->top_light && a->top_dark == b->top_dark && a->right == b->right && a->right_light == b->right_light && a->right_dark == b->right_dark && a->bottom == b->bottom && a->bottom_light == b->bottom_light && a->bottom_dark == b->bottom_dark && a->left == b->left && a->left_light == b->left_light && a->left_dark == b->left_dark && a->top_left_x == b->top_left_x && a->top_left_y == b->top_left_y && a->top_right_x == b->top_right_x && a->top_right_y == b->top_right_y && a->bottom_right_x == b->bottom_right_x && a->bottom_right_y == b->bottom_right_y && a->bottom_left_x == b->bottom_left_x && a->bottom_left_y == b->bottom_left_y;
}
int scene_paint_compare(const struct scene_paint *a, const struct scene_paint *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->background_light > b->background_light) - (a->background_light < b->background_light);
    if (!order) order = (a->background_dark > b->background_dark) - (a->background_dark < b->background_dark);
    if (!order) order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->top_light > b->top_light) - (a->top_light < b->top_light);
    if (!order) order = (a->top_dark > b->top_dark) - (a->top_dark < b->top_dark);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = (a->right_light > b->right_light) - (a->right_light < b->right_light);
    if (!order) order = (a->right_dark > b->right_dark) - (a->right_dark < b->right_dark);
    if (!order) order = (a->bottom > b->bottom) - (a->bottom < b->bottom);
    if (!order) order = (a->bottom_light > b->bottom_light) - (a->bottom_light < b->bottom_light);
    if (!order) order = (a->bottom_dark > b->bottom_dark) - (a->bottom_dark < b->bottom_dark);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->left_light > b->left_light) - (a->left_light < b->left_light);
    if (!order) order = (a->left_dark > b->left_dark) - (a->left_dark < b->left_dark);
    if (!order) order = (a->top_left_x > b->top_left_x) - (a->top_left_x < b->top_left_x);
    if (!order) order = (a->top_left_y > b->top_left_y) - (a->top_left_y < b->top_left_y);
    if (!order) order = (a->top_right_x > b->top_right_x) - (a->top_right_x < b->top_right_x);
    if (!order) order = (a->top_right_y > b->top_right_y) - (a->top_right_y < b->top_right_y);
    if (!order) order = (a->bottom_right_x > b->bottom_right_x) - (a->bottom_right_x < b->bottom_right_x);
    if (!order) order = (a->bottom_right_y > b->bottom_right_y) - (a->bottom_right_y < b->bottom_right_y);
    if (!order) order = (a->bottom_left_x > b->bottom_left_x) - (a->bottom_left_x < b->bottom_left_x);
    return order ? order : (a->bottom_left_y > b->bottom_left_y) - (a->bottom_left_y < b->bottom_left_y);
}
struct scene_paint_order scene_paint_order_clone(struct scene_paint_order x) {
    return x;
}
bool scene_paint_order_equal(struct scene_paint_order a, struct scene_paint_order b) {
    return a.node == b.node && a.rank == b.rank && a.isolated == b.isolated && a.policy == b.policy;
}
int scene_paint_order_compare(struct scene_paint_order a, struct scene_paint_order b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.rank > b.rank) - (a.rank < b.rank);
    if (!order) order = (a.isolated > b.isolated) - (a.isolated < b.isolated);
    return order ? order : (a.policy > b.policy) - (a.policy < b.policy);
}
struct text_colour text_colour_clone(struct text_colour x) {
    return x;
}
bool text_colour_equal(struct text_colour a, struct text_colour b) {
    return a.node == b.node && a.light == b.light && a.dark == b.dark;
}
int text_colour_compare(struct text_colour a, struct text_colour b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.light > b.light) - (a.light < b.light);
    return order ? order : (a.dark > b.dark) - (a.dark < b.dark);
}
struct clip_rect clip_rect_clone(struct clip_rect x) {
    return x;
}
bool clip_rect_equal(struct clip_rect a, struct clip_rect b) {
    return a.node == b.node && a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int clip_rect_compare(struct clip_rect a, struct clip_rect b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct heading heading_clone(struct heading x) {
    return x;
}
bool heading_equal(struct heading a, struct heading b) {
    return a.node == b.node && a.level == b.level && a.size == b.size && a.weight == b.weight;
}
int heading_compare(struct heading a, struct heading b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.level > b.level) - (a.level < b.level);
    if (!order) order = (a.size > b.size) - (a.size < b.size);
    return order ? order : (a.weight > b.weight) - (a.weight < b.weight);
}
struct scene_text_style scene_text_style_clone(const struct scene_text_style *x) {
    return *x;
}
bool scene_text_style_equal(const struct scene_text_style *a, const struct scene_text_style *b) {
    return a->node == b->node
        && a->weight == b->weight
        && a->alignment == b->alignment
        && a->own_weight == b->own_weight
#if EXACT_TYPOGRAPHY
        && a->line_height_set == b->line_height_set
        && a->line_height == b->line_height
        && a->baseline == b->baseline
        && a->clamp == b->clamp
        && a->overflow == b->overflow
        && a->whitespace == b->whitespace
        && a->spacing == b->spacing
        && a->slant == b->slant
        && a->numeric == b->numeric
        && a->decoration == b->decoration
        && a->direction == b->direction
        && a->family == b->family
        && a->hyphens == b->hyphens
        && a->trim == b->trim
        && a->edge == b->edge
#endif
        ;
}
int scene_text_style_compare(const struct scene_text_style *a, const struct scene_text_style *b) {
    int order = 0;
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->alignment > b->alignment) - (a->alignment < b->alignment);
    if (!order) order = (a->own_weight > b->own_weight) - (a->own_weight < b->own_weight);
#if EXACT_TYPOGRAPHY
    if (!order) order = (a->line_height_set > b->line_height_set) - (a->line_height_set < b->line_height_set);
    if (!order) order = (a->line_height > b->line_height) - (a->line_height < b->line_height);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->clamp > b->clamp) - (a->clamp < b->clamp);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = (a->whitespace > b->whitespace) - (a->whitespace < b->whitespace);
    if (!order) order = (a->spacing > b->spacing) - (a->spacing < b->spacing);
    if (!order) order = (a->slant > b->slant) - (a->slant < b->slant);
    if (!order) order = (a->numeric > b->numeric) - (a->numeric < b->numeric);
    if (!order) order = (a->decoration > b->decoration) - (a->decoration < b->decoration);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->family > b->family) - (a->family < b->family);
    if (!order) order = (a->hyphens > b->hyphens) - (a->hyphens < b->hyphens);
    if (!order) order = (a->trim > b->trim) - (a->trim < b->trim);
    if (!order) order = (a->edge > b->edge) - (a->edge < b->edge);
#endif
    return order;
}
struct image_source image_source_clone(struct image_source x) {
    return x;
}
bool image_source_equal(struct image_source a, struct image_source b) {
    return a.node == b.node && a.kind == b.kind && a.source_offset == b.source_offset && a.source_count == b.source_count;
}
int image_source_compare(struct image_source a, struct image_source b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.source_offset > b.source_offset) - (a.source_offset < b.source_offset);
    return order ? order : (a.source_count > b.source_count) - (a.source_count < b.source_count);
}
struct image_style image_style_clone(const struct image_style *x) {
    return *x;
}
bool image_style_equal(const struct image_style *a, const struct image_style *b) {
    return a->node == b->node && a->fit == b->fit && a->extend == b->extend && a->tint == b->tint && a->light == b->light && a->dark == b->dark && a->symbol_ink == b->symbol_ink && a->symbol_rendering == b->symbol_rendering && a->palette_count == b->palette_count && a->palette_1_light == b->palette_1_light && a->palette_1_dark == b->palette_1_dark && a->palette_1_role == b->palette_1_role && a->palette_2_light == b->palette_2_light && a->palette_2_dark == b->palette_2_dark && a->palette_2_role == b->palette_2_role && a->palette_3_light == b->palette_3_light && a->palette_3_dark == b->palette_3_dark && a->palette_3_role == b->palette_3_role;
}
int image_style_compare(const struct image_style *a, const struct image_style *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->fit > b->fit) - (a->fit < b->fit);
    if (!order) order = (a->extend > b->extend) - (a->extend < b->extend);
    if (!order) order = (a->tint > b->tint) - (a->tint < b->tint);
    if (!order) order = (a->light > b->light) - (a->light < b->light);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->symbol_ink > b->symbol_ink) - (a->symbol_ink < b->symbol_ink);
    if (!order) order = (a->symbol_rendering > b->symbol_rendering) - (a->symbol_rendering < b->symbol_rendering);
    if (!order) order = (a->palette_count > b->palette_count) - (a->palette_count < b->palette_count);
    if (!order) order = (a->palette_1_light > b->palette_1_light) - (a->palette_1_light < b->palette_1_light);
    if (!order) order = (a->palette_1_dark > b->palette_1_dark) - (a->palette_1_dark < b->palette_1_dark);
    if (!order) order = (a->palette_1_role > b->palette_1_role) - (a->palette_1_role < b->palette_1_role);
    if (!order) order = (a->palette_2_light > b->palette_2_light) - (a->palette_2_light < b->palette_2_light);
    if (!order) order = (a->palette_2_dark > b->palette_2_dark) - (a->palette_2_dark < b->palette_2_dark);
    if (!order) order = (a->palette_2_role > b->palette_2_role) - (a->palette_2_role < b->palette_2_role);
    if (!order) order = (a->palette_3_light > b->palette_3_light) - (a->palette_3_light < b->palette_3_light);
    if (!order) order = (a->palette_3_dark > b->palette_3_dark) - (a->palette_3_dark < b->palette_3_dark);
    return order ? order : (a->palette_3_role > b->palette_3_role) - (a->palette_3_role < b->palette_3_role);
}
struct field_hints field_hints_clone(const struct field_hints *x) {
    return *x;
}
bool field_hints_equal(const struct field_hints *a, const struct field_hints *b) {
    return a->node == b->node && a->capitalization == b->capitalization && a->keyboard == b->keyboard && a->returnkey == b->returnkey && a->content == b->content && a->correction_off == b->correction_off && a->spelling_off == b->spelling_off && a->multiple == b->multiple && a->markdown == b->markdown && a->editor_events == b->editor_events && a->content_sizing == b->content_sizing && a->substitutions_off == b->substitutions_off && a->search == b->search && a->secure == b->secure && a->coloured == b->coloured && a->light == b->light && a->dark == b->dark && a->scroll_margin_top == b->scroll_margin_top && a->scroll_margin_bottom == b->scroll_margin_bottom && a->max_length_plus_one == b->max_length_plus_one && a->placeholder_offset == b->placeholder_offset && a->placeholder_count == b->placeholder_count;
}
int field_hints_compare(const struct field_hints *a, const struct field_hints *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->capitalization > b->capitalization) - (a->capitalization < b->capitalization);
    if (!order) order = (a->keyboard > b->keyboard) - (a->keyboard < b->keyboard);
    if (!order) order = (a->returnkey > b->returnkey) - (a->returnkey < b->returnkey);
    if (!order) order = (a->content > b->content) - (a->content < b->content);
    if (!order) order = (a->correction_off > b->correction_off) - (a->correction_off < b->correction_off);
    if (!order) order = (a->spelling_off > b->spelling_off) - (a->spelling_off < b->spelling_off);
    if (!order) order = (a->multiple > b->multiple) - (a->multiple < b->multiple);
    if (!order) order = (a->markdown > b->markdown) - (a->markdown < b->markdown);
    if (!order) order = (a->editor_events > b->editor_events) - (a->editor_events < b->editor_events);
    if (!order) order = (a->content_sizing > b->content_sizing) - (a->content_sizing < b->content_sizing);
    if (!order) order = (a->substitutions_off > b->substitutions_off) - (a->substitutions_off < b->substitutions_off);
    if (!order) order = (a->search > b->search) - (a->search < b->search);
    if (!order) order = (a->secure > b->secure) - (a->secure < b->secure);
    if (!order) order = (a->coloured > b->coloured) - (a->coloured < b->coloured);
    if (!order) order = (a->light > b->light) - (a->light < b->light);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->scroll_margin_top > b->scroll_margin_top) - (a->scroll_margin_top < b->scroll_margin_top);
    if (!order) order = (a->scroll_margin_bottom > b->scroll_margin_bottom) - (a->scroll_margin_bottom < b->scroll_margin_bottom);
    if (!order) order = (a->max_length_plus_one > b->max_length_plus_one) - (a->max_length_plus_one < b->max_length_plus_one);
    if (!order) order = (a->placeholder_offset > b->placeholder_offset) - (a->placeholder_offset < b->placeholder_offset);
    return order ? order : (a->placeholder_count > b->placeholder_count) - (a->placeholder_count < b->placeholder_count);
}
struct scene_dialog scene_dialog_clone(const struct scene_dialog *x) {
    return *x;
}
bool scene_dialog_equal(const struct scene_dialog *a, const struct scene_dialog *b) {
    return a->node == b->node
        && a->kind == b->kind
        && a->commanded == b->commanded
        && a->closedby == b->closedby
        && a->has_detents == b->has_detents
        && a->grabber == b->grabber
        && a->title_or_detents_offset == b->title_or_detents_offset
        && a->title_or_detents_count == b->title_or_detents_count
#if EXACT_POPOVER_SIDE
        && a->side == b->side
#endif
        ;
}
int scene_dialog_compare(const struct scene_dialog *a, const struct scene_dialog *b) {
    int order = 0;
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->commanded > b->commanded) - (a->commanded < b->commanded);
    if (!order) order = (a->closedby > b->closedby) - (a->closedby < b->closedby);
    if (!order) order = (a->has_detents > b->has_detents) - (a->has_detents < b->has_detents);
    if (!order) order = (a->grabber > b->grabber) - (a->grabber < b->grabber);
    if (!order) order = (a->title_or_detents_offset > b->title_or_detents_offset) - (a->title_or_detents_offset < b->title_or_detents_offset);
    if (!order) order = (a->title_or_detents_count > b->title_or_detents_count) - (a->title_or_detents_count < b->title_or_detents_count);
#if EXACT_POPOVER_SIDE
    if (!order) order = (a->side > b->side) - (a->side < b->side);
#endif
    return order;
}
struct dialog_part dialog_part_clone(struct dialog_part x) {
    return x;
}
bool dialog_part_equal(struct dialog_part a, struct dialog_part b) {
    return a.node == b.node && a.owner == b.owner && a.part == b.part && a.style == b.style && a.preferred == b.preferred;
}
int dialog_part_compare(struct dialog_part a, struct dialog_part b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.owner > b.owner) - (a.owner < b.owner);
    if (!order) order = (a.part > b.part) - (a.part < b.part);
    if (!order) order = (a.style > b.style) - (a.style < b.style);
    return order ? order : (a.preferred > b.preferred) - (a.preferred < b.preferred);
}
struct scene_invocation scene_invocation_clone(struct scene_invocation x) {
    return x;
}
bool scene_invocation_equal(struct scene_invocation a, struct scene_invocation b) {
    return a.node == b.node
        && a.target == b.target
        && a.command == b.command
        && a.menu_order == b.menu_order
#if EXACT_INTEREST
        && a.interest == b.interest
#endif
        ;
}
int scene_invocation_compare(struct scene_invocation a, struct scene_invocation b) {
    int order = 0;
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.target > b.target) - (a.target < b.target);
    if (!order) order = (a.command > b.command) - (a.command < b.command);
    if (!order) order = (a.menu_order > b.menu_order) - (a.menu_order < b.menu_order);
#if EXACT_INTEREST
    if (!order) order = (a.interest > b.interest) - (a.interest < b.interest);
#endif
    return order;
}
struct scene_effect scene_effect_clone(struct scene_effect x) {
    return x;
}
bool scene_effect_equal(struct scene_effect a, struct scene_effect b) {
    return a.node == b.node && a.opacity == b.opacity && a.interactive == b.interactive && a.disabled_styled == b.disabled_styled;
}
int scene_effect_compare(struct scene_effect a, struct scene_effect b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.opacity > b.opacity) - (a.opacity < b.opacity);
    if (!order) order = (a.interactive > b.interactive) - (a.interactive < b.interactive);
    return order ? order : (a.disabled_styled > b.disabled_styled) - (a.disabled_styled < b.disabled_styled);
}
struct snap_port snap_port_clone(struct snap_port x) {
    return x;
}
bool snap_port_equal(struct snap_port a, struct snap_port b) {
    return a.node == b.node && a.axes == b.axes && a.mandatory == b.mandatory && a.padding_top == b.padding_top && a.padding_right == b.padding_right && a.padding_bottom == b.padding_bottom && a.padding_left == b.padding_left;
}
int snap_port_compare(struct snap_port a, struct snap_port b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.axes > b.axes) - (a.axes < b.axes);
    if (!order) order = (a.mandatory > b.mandatory) - (a.mandatory < b.mandatory);
    if (!order) order = (a.padding_top > b.padding_top) - (a.padding_top < b.padding_top);
    if (!order) order = (a.padding_right > b.padding_right) - (a.padding_right < b.padding_right);
    if (!order) order = (a.padding_bottom > b.padding_bottom) - (a.padding_bottom < b.padding_bottom);
    return order ? order : (a.padding_left > b.padding_left) - (a.padding_left < b.padding_left);
}
struct snap_area snap_area_clone(const struct snap_area *x) {
    return *x;
}
bool snap_area_equal(const struct snap_area *a, const struct snap_area *b) {
    return a->node == b->node && a->owner == b->owner && a->stop_always == b->stop_always && a->x_align == b->x_align && a->y_align == b->y_align && a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height;
}
int snap_area_compare(const struct snap_area *a, const struct snap_area *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->owner > b->owner) - (a->owner < b->owner);
    if (!order) order = (a->stop_always > b->stop_always) - (a->stop_always < b->stop_always);
    if (!order) order = (a->x_align > b->x_align) - (a->x_align < b->x_align);
    if (!order) order = (a->y_align > b->y_align) - (a->y_align < b->y_align);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    return order ? order : (a->height > b->height) - (a->height < b->height);
}
struct scene_href scene_href_clone(struct scene_href x) {
    return x;
}
bool scene_href_equal(struct scene_href a, struct scene_href b) {
    return a.node == b.node && a.external == b.external && a.springload == b.springload && a.destination_offset == b.destination_offset && a.destination_count == b.destination_count;
}
int scene_href_compare(struct scene_href a, struct scene_href b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.external > b.external) - (a.external < b.external);
    if (!order) order = (a.springload > b.springload) - (a.springload < b.springload);
    if (!order) order = (a.destination_offset > b.destination_offset) - (a.destination_offset < b.destination_offset);
    return order ? order : (a.destination_count > b.destination_count) - (a.destination_count < b.destination_count);
}
struct gesture gesture_clone(const struct gesture *x) {
    return *x;
}
bool gesture_equal(const struct gesture *a, const struct gesture *b) {
    return a->node == b->node && a->style_mask == b->style_mask && a->tx == b->tx && a->ty == b->ty && a->scale == b->scale && a->rotate == b->rotate && a->opacity == b->opacity && a->height == b->height && a->target_depth == b->target_depth && a->spec_offset == b->spec_offset && a->spec_count == b->spec_count;
}
int gesture_compare(const struct gesture *a, const struct gesture *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->style_mask > b->style_mask) - (a->style_mask < b->style_mask);
    if (!order) order = (a->tx > b->tx) - (a->tx < b->tx);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = (a->rotate > b->rotate) - (a->rotate < b->rotate);
    if (!order) order = (a->opacity > b->opacity) - (a->opacity < b->opacity);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->target_depth > b->target_depth) - (a->target_depth < b->target_depth);
    if (!order) order = (a->spec_offset > b->spec_offset) - (a->spec_offset < b->spec_offset);
    return order ? order : (a->spec_count > b->spec_count) - (a->spec_count < b->spec_count);
}
struct reorder reorder_clone(const struct reorder *x) {
    return *x;
}
bool reorder_equal(const struct reorder *a, const struct reorder *b) {
    return a->node == b->node && a->role == b->role && a->parent_list == b->parent_list && a->row_node == b->row_node && a->flags == b->flags && a->index == b->index && a->id_len == b->id_len && a->first_y == b->first_y && a->text_offset == b->text_offset && a->text_count == b->text_count;
}
int reorder_compare(const struct reorder *a, const struct reorder *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->role > b->role) - (a->role < b->role);
    if (!order) order = (a->parent_list > b->parent_list) - (a->parent_list < b->parent_list);
    if (!order) order = (a->row_node > b->row_node) - (a->row_node < b->row_node);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = (a->id_len > b->id_len) - (a->id_len < b->id_len);
    if (!order) order = (a->first_y > b->first_y) - (a->first_y < b->first_y);
    if (!order) order = (a->text_offset > b->text_offset) - (a->text_offset < b->text_offset);
    return order ? order : (a->text_count > b->text_count) - (a->text_count < b->text_count);
}
struct chrome chrome_clone(const struct chrome *x) {
    return *x;
}
bool chrome_equal(const struct chrome *a, const struct chrome *b) {
    return a->node == b->node && a->bar == b->bar && a->mode == b->mode && a->title_mode == b->title_mode && a->scroll == b->scroll && a->header == b->header && a->back == b->back && a->title_weight == b->title_weight && a->subtitle == b->subtitle && a->implicit_backgrounds == b->implicit_backgrounds && a->selected_detent == b->selected_detent && a->detent_request == b->detent_request && a->sheet_grabber == b->sheet_grabber && a->title_offset == b->title_offset && a->title_count == b->title_count;
}
int chrome_compare(const struct chrome *a, const struct chrome *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->bar > b->bar) - (a->bar < b->bar);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->title_mode > b->title_mode) - (a->title_mode < b->title_mode);
    if (!order) order = (a->scroll > b->scroll) - (a->scroll < b->scroll);
    if (!order) order = (a->header > b->header) - (a->header < b->header);
    if (!order) order = (a->back > b->back) - (a->back < b->back);
    if (!order) order = (a->title_weight > b->title_weight) - (a->title_weight < b->title_weight);
    if (!order) order = (a->subtitle > b->subtitle) - (a->subtitle < b->subtitle);
    if (!order) order = (a->implicit_backgrounds > b->implicit_backgrounds) - (a->implicit_backgrounds < b->implicit_backgrounds);
    if (!order) order = (a->selected_detent > b->selected_detent) - (a->selected_detent < b->selected_detent);
    if (!order) order = (a->detent_request > b->detent_request) - (a->detent_request < b->detent_request);
    if (!order) order = (a->sheet_grabber > b->sheet_grabber) - (a->sheet_grabber < b->sheet_grabber);
    if (!order) order = (a->title_offset > b->title_offset) - (a->title_offset < b->title_offset);
    return order ? order : (a->title_count > b->title_count) - (a->title_count < b->title_count);
}
struct chrome_item chrome_item_clone(struct chrome_item x) {
    return x;
}
bool chrome_item_equal(struct chrome_item a, struct chrome_item b) {
    return a.node == b.node && a.route == b.route && a.header == b.header && a.ordinal == b.ordinal && a.flags == b.flags && a.results == b.results && a.spec_offset == b.spec_offset && a.spec_count == b.spec_count;
}
int chrome_item_compare(struct chrome_item a, struct chrome_item b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.route > b.route) - (a.route < b.route);
    if (!order) order = (a.header > b.header) - (a.header < b.header);
    if (!order) order = (a.ordinal > b.ordinal) - (a.ordinal < b.ordinal);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.results > b.results) - (a.results < b.results);
    if (!order) order = (a.spec_offset > b.spec_offset) - (a.spec_offset < b.spec_offset);
    return order ? order : (a.spec_count > b.spec_count) - (a.spec_count < b.spec_count);
}
struct viewport_fit viewport_fit_clone(struct viewport_fit x) {
    return x;
}
bool viewport_fit_equal(struct viewport_fit a, struct viewport_fit b) {
    return a.node == b.node && a.cover == b.cover;
}
int viewport_fit_compare(struct viewport_fit a, struct viewport_fit b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.cover > b.cover) - (a.cover < b.cover);
}
struct scene_covered scene_covered_clone(struct scene_covered x) {
    return x;
}
bool scene_covered_equal(struct scene_covered a, struct scene_covered b) {
    return a.node == b.node && a.whole == b.whole;
}
int scene_covered_compare(struct scene_covered a, struct scene_covered b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.whole > b.whole) - (a.whole < b.whole);
}
struct video_media video_media_clone(struct video_media x) {
    return x;
}
bool video_media_equal(struct video_media a, struct video_media b) {
    return a.node == b.node && a.flags == b.flags && a.fit == b.fit && a.volume == b.volume && a.rate == b.rate && a.position == b.position && a.src_offset == b.src_offset && a.src_count == b.src_count;
}
int video_media_compare(struct video_media a, struct video_media b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.fit > b.fit) - (a.fit < b.fit);
    if (!order) order = (a.volume > b.volume) - (a.volume < b.volume);
    if (!order) order = (a.rate > b.rate) - (a.rate < b.rate);
    if (!order) order = (a.position > b.position) - (a.position < b.position);
    if (!order) order = (a.src_offset > b.src_offset) - (a.src_offset < b.src_offset);
    return order ? order : (a.src_count > b.src_count) - (a.src_count < b.src_count);
}
struct native_view_data native_view_data_clone(struct native_view_data x) {
    return x;
}
bool native_view_data_equal(struct native_view_data a, struct native_view_data b) {
    return a.node == b.node && a.payload_offset == b.payload_offset && a.payload_count == b.payload_count;
}
int native_view_data_compare(struct native_view_data a, struct native_view_data b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.payload_offset > b.payload_offset) - (a.payload_offset < b.payload_offset);
    return order ? order : (a.payload_count > b.payload_count) - (a.payload_count < b.payload_count);
}
struct scene_material scene_material_clone(const struct scene_material *x) {
    return *x;
}
bool scene_material_equal(const struct scene_material *a, const struct scene_material *b) {
    return a->node == b->node && a->material == b->material && a->group == b->group && a->group_spacing == b->group_spacing && a->interactive == b->interactive && a->tinted == b->tinted && a->tint_light == b->tint_light && a->tint_dark == b->tint_dark && a->blur_radius == b->blur_radius;
}
int scene_material_compare(const struct scene_material *a, const struct scene_material *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->material > b->material) - (a->material < b->material);
    if (!order) order = (a->group > b->group) - (a->group < b->group);
    if (!order) order = (a->group_spacing > b->group_spacing) - (a->group_spacing < b->group_spacing);
    if (!order) order = (a->interactive > b->interactive) - (a->interactive < b->interactive);
    if (!order) order = (a->tinted > b->tinted) - (a->tinted < b->tinted);
    if (!order) order = (a->tint_light > b->tint_light) - (a->tint_light < b->tint_light);
    if (!order) order = (a->tint_dark > b->tint_dark) - (a->tint_dark < b->tint_dark);
    return order ? order : (a->blur_radius > b->blur_radius) - (a->blur_radius < b->blur_radius);
}
struct tab_bar tab_bar_clone(struct tab_bar x) {
    return x;
}
bool tab_bar_equal(struct tab_bar a, struct tab_bar b) {
    return a.node == b.node && a.outlet == b.outlet && a.accessory == b.accessory && a.hidden == b.hidden && a.selected_index == b.selected_index && a.item_count == b.item_count && a.minimize == b.minimize && a.adaptive == b.adaptive;
}
int tab_bar_compare(struct tab_bar a, struct tab_bar b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.outlet > b.outlet) - (a.outlet < b.outlet);
    if (!order) order = (a.accessory > b.accessory) - (a.accessory < b.accessory);
    if (!order) order = (a.hidden > b.hidden) - (a.hidden < b.hidden);
    if (!order) order = (a.selected_index > b.selected_index) - (a.selected_index < b.selected_index);
    if (!order) order = (a.item_count > b.item_count) - (a.item_count < b.item_count);
    if (!order) order = (a.minimize > b.minimize) - (a.minimize < b.minimize);
    return order ? order : (a.adaptive > b.adaptive) - (a.adaptive < b.adaptive);
}
struct tab_bar_accessory tab_bar_accessory_clone(struct tab_bar_accessory x) {
    return x;
}
bool tab_bar_accessory_equal(struct tab_bar_accessory a, struct tab_bar_accessory b) {
    return a.node == b.node && a.bar == b.bar;
}
int tab_bar_accessory_compare(struct tab_bar_accessory a, struct tab_bar_accessory b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.bar > b.bar) - (a.bar < b.bar);
}
struct tab_bar_item tab_bar_item_clone(struct tab_bar_item x) {
    return x;
}
bool tab_bar_item_equal(struct tab_bar_item a, struct tab_bar_item b) {
    return a.node == b.node && a.bar == b.bar && a.ordinal == b.ordinal && a.flags == b.flags && a.spec_offset == b.spec_offset && a.spec_count == b.spec_count;
}
int tab_bar_item_compare(struct tab_bar_item a, struct tab_bar_item b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.bar > b.bar) - (a.bar < b.bar);
    if (!order) order = (a.ordinal > b.ordinal) - (a.ordinal < b.ordinal);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.spec_offset > b.spec_offset) - (a.spec_offset < b.spec_offset);
    return order ? order : (a.spec_count > b.spec_count) - (a.spec_count < b.spec_count);
}
struct scene_box_shadow scene_box_shadow_clone(struct scene_box_shadow x) {
    return x;
}
bool scene_box_shadow_equal(struct scene_box_shadow a, struct scene_box_shadow b) {
    return a.node == b.node && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int scene_box_shadow_compare(struct scene_box_shadow a, struct scene_box_shadow b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct transform transform_clone(const struct transform *x) {
    return *x;
}
bool transform_equal(const struct transform *a, const struct transform *b) {
    return a->node == b->node && a->tx == b->tx && a->ty == b->ty && a->tx_pct == b->tx_pct && a->ty_pct == b->ty_pct && a->tz == b->tz && a->scale == b->scale && a->scale_y == b->scale_y && a->angle == b->angle && a->axis_x == b->axis_x && a->axis_y == b->axis_y && a->axis_z == b->axis_z && a->continuous == b->continuous && a->touch_action == b->touch_action && a->transitions == b->transitions && transition_timing_equal(&a->scale_timing, &b->scale_timing) && transition_timing_equal(&a->opacity_timing, &b->opacity_timing) && transition_timing_equal(&a->translate_timing, &b->translate_timing) && transition_timing_equal(&a->height_timing, &b->height_timing) && transition_timing_equal(&a->layout_timing, &b->layout_timing) && transition_timing_equal(&a->rotate_timing, &b->rotate_timing) && transition_timing_equal(&a->background_timing, &b->background_timing);
}
int transform_compare(const struct transform *a, const struct transform *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->tx > b->tx) - (a->tx < b->tx);
    if (!order) order = (a->ty > b->ty) - (a->ty < b->ty);
    if (!order) order = (a->tx_pct > b->tx_pct) - (a->tx_pct < b->tx_pct);
    if (!order) order = (a->ty_pct > b->ty_pct) - (a->ty_pct < b->ty_pct);
    if (!order) order = (a->tz > b->tz) - (a->tz < b->tz);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = (a->scale_y > b->scale_y) - (a->scale_y < b->scale_y);
    if (!order) order = (a->angle > b->angle) - (a->angle < b->angle);
    if (!order) order = (a->axis_x > b->axis_x) - (a->axis_x < b->axis_x);
    if (!order) order = (a->axis_y > b->axis_y) - (a->axis_y < b->axis_y);
    if (!order) order = (a->axis_z > b->axis_z) - (a->axis_z < b->axis_z);
    if (!order) order = (a->continuous > b->continuous) - (a->continuous < b->continuous);
    if (!order) order = (a->touch_action > b->touch_action) - (a->touch_action < b->touch_action);
    if (!order) order = (a->transitions > b->transitions) - (a->transitions < b->transitions);
    if (!order) order = transition_timing_compare(&a->scale_timing, &b->scale_timing);
    if (!order) order = transition_timing_compare(&a->opacity_timing, &b->opacity_timing);
    if (!order) order = transition_timing_compare(&a->translate_timing, &b->translate_timing);
    if (!order) order = transition_timing_compare(&a->height_timing, &b->height_timing);
    if (!order) order = transition_timing_compare(&a->layout_timing, &b->layout_timing);
    if (!order) order = transition_timing_compare(&a->rotate_timing, &b->rotate_timing);
    return order ? order : transition_timing_compare(&a->background_timing, &b->background_timing);
}
struct menu_command menu_command_clone(struct menu_command x) {
    return x;
}
bool menu_command_equal(struct menu_command a, struct menu_command b) {
    return a.node == b.node && a.flags == b.flags && a.spec_offset == b.spec_offset && a.spec_count == b.spec_count;
}
int menu_command_compare(struct menu_command a, struct menu_command b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.spec_offset > b.spec_offset) - (a.spec_offset < b.spec_offset);
    return order ? order : (a.spec_count > b.spec_count) - (a.spec_count < b.spec_count);
}
struct form_control form_control_clone(struct form_control x) {
    return x;
}
bool form_control_equal(struct form_control a, struct form_control b) {
    return a.node == b.node && a.flags == b.flags && a.value == b.value && a.min == b.min && a.max == b.max && a.step == b.step;
}
int form_control_compare(struct form_control a, struct form_control b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.value > b.value) - (a.value < b.value);
    if (!order) order = (a.min > b.min) - (a.min < b.min);
    if (!order) order = (a.max > b.max) - (a.max < b.max);
    return order ? order : (a.step > b.step) - (a.step < b.step);
}
struct shortcut shortcut_clone(struct shortcut x) {
    return x;
}
bool shortcut_equal(struct shortcut a, struct shortcut b) {
    return a.node == b.node && a.chords_offset == b.chords_offset && a.chords_count == b.chords_count;
}
int shortcut_compare(struct shortcut a, struct shortcut b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.chords_offset > b.chords_offset) - (a.chords_offset < b.chords_offset);
    return order ? order : (a.chords_count > b.chords_count) - (a.chords_count < b.chords_count);
}
struct context_menu context_menu_clone(struct context_menu x) {
    return x;
}
bool context_menu_equal(struct context_menu a, struct context_menu b) {
    return a.node == b.node && a.target == b.target && a.menu_order == b.menu_order;
}
int context_menu_compare(struct context_menu a, struct context_menu b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.target > b.target) - (a.target < b.target);
    return order ? order : (a.menu_order > b.menu_order) - (a.menu_order < b.menu_order);
}
struct vector_paint vector_paint_clone(const struct vector_paint *x) {
    return *x;
}
bool vector_paint_equal(const struct vector_paint *a, const struct vector_paint *b) {
    return a->node == b->node && a->site == b->site && a->current == b->current && a->light == b->light && a->dark == b->dark && a->fill == b->fill && a->fill_light == b->fill_light && a->fill_dark == b->fill_dark && a->stroke == b->stroke && a->stroke_light == b->stroke_light && a->stroke_dark == b->stroke_dark && a->radius == b->radius && a->stroke_width == b->stroke_width && a->stroke_opacity == b->stroke_opacity && a->dash_offset == b->dash_offset && a->path_offset == b->path_offset && a->path_count == b->path_count;
}
int vector_paint_compare(const struct vector_paint *a, const struct vector_paint *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->site > b->site) - (a->site < b->site);
    if (!order) order = (a->current > b->current) - (a->current < b->current);
    if (!order) order = (a->light > b->light) - (a->light < b->light);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = (a->fill > b->fill) - (a->fill < b->fill);
    if (!order) order = (a->fill_light > b->fill_light) - (a->fill_light < b->fill_light);
    if (!order) order = (a->fill_dark > b->fill_dark) - (a->fill_dark < b->fill_dark);
    if (!order) order = (a->stroke > b->stroke) - (a->stroke < b->stroke);
    if (!order) order = (a->stroke_light > b->stroke_light) - (a->stroke_light < b->stroke_light);
    if (!order) order = (a->stroke_dark > b->stroke_dark) - (a->stroke_dark < b->stroke_dark);
    if (!order) order = (a->radius > b->radius) - (a->radius < b->radius);
    if (!order) order = (a->stroke_width > b->stroke_width) - (a->stroke_width < b->stroke_width);
    if (!order) order = (a->stroke_opacity > b->stroke_opacity) - (a->stroke_opacity < b->stroke_opacity);
    if (!order) order = (a->dash_offset > b->dash_offset) - (a->dash_offset < b->dash_offset);
    if (!order) order = (a->path_offset > b->path_offset) - (a->path_offset < b->path_offset);
    return order ? order : (a->path_count > b->path_count) - (a->path_count < b->path_count);
}
struct scroll_extent scroll_extent_clone(struct scroll_extent x) {
    return x;
}
bool scroll_extent_equal(struct scroll_extent a, struct scroll_extent b) {
    return a.node == b.node
        && a.width == b.width
        && a.height == b.height
        && a.keyboard_dismissal == b.keyboard_dismissal
        && a.report_axis == b.report_axis
#if EXACT_NATIVE
        && a.drag_start == b.drag_start
        && a.overscroll_y == b.overscroll_y
#endif
        ;
}
int scroll_extent_compare(struct scroll_extent a, struct scroll_extent b) {
    int order = 0;
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    if (!order) order = (a.keyboard_dismissal > b.keyboard_dismissal) - (a.keyboard_dismissal < b.keyboard_dismissal);
    if (!order) order = (a.report_axis > b.report_axis) - (a.report_axis < b.report_axis);
#if EXACT_NATIVE
    if (!order) order = (a.drag_start > b.drag_start) - (a.drag_start < b.drag_start);
    if (!order) order = (a.overscroll_y > b.overscroll_y) - (a.overscroll_y < b.overscroll_y);
#endif
    return order;
}
struct field_insets field_insets_clone(struct field_insets x) {
    return x;
}
bool field_insets_equal(struct field_insets a, struct field_insets b) {
    return a.node == b.node && a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.left == b.left;
}
int field_insets_compare(struct field_insets a, struct field_insets b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.top > b.top) - (a.top < b.top);
    if (!order) order = (a.right > b.right) - (a.right < b.right);
    if (!order) order = (a.bottom > b.bottom) - (a.bottom < b.bottom);
    return order ? order : (a.left > b.left) - (a.left < b.left);
}
struct web_view_source web_view_source_clone(struct web_view_source x) {
    return x;
}
bool web_view_source_equal(struct web_view_source a, struct web_view_source b) {
    return a.node == b.node && a.src_offset == b.src_offset && a.src_count == b.src_count;
}
int web_view_source_compare(struct web_view_source a, struct web_view_source b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.src_offset > b.src_offset) - (a.src_offset < b.src_offset);
    return order ? order : (a.src_count > b.src_count) - (a.src_count < b.src_count);
}
struct advisory_title advisory_title_clone(struct advisory_title x) {
    return x;
}
bool advisory_title_equal(struct advisory_title a, struct advisory_title b) {
    return a.node == b.node && a.text_offset == b.text_offset && a.text_count == b.text_count;
}
int advisory_title_compare(struct advisory_title a, struct advisory_title b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.text_offset > b.text_offset) - (a.text_offset < b.text_offset);
    return order ? order : (a.text_count > b.text_count) - (a.text_count < b.text_count);
}
struct pointer_target pointer_target_clone(const struct pointer_target *x) {
    return *x;
}
bool pointer_target_equal(const struct pointer_target *a, const struct pointer_target *b) {
    return a->node == b->node && a->down == b->down && a->motion == b->motion && a->up == b->up && a->wheel == b->wheel && a->history == b->history && a->history_visit == b->history_visit && a->text_offset == b->text_offset && a->text_count == b->text_count;
}
int pointer_target_compare(const struct pointer_target *a, const struct pointer_target *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->down > b->down) - (a->down < b->down);
    if (!order) order = (a->motion > b->motion) - (a->motion < b->motion);
    if (!order) order = (a->up > b->up) - (a->up < b->up);
    if (!order) order = (a->wheel > b->wheel) - (a->wheel < b->wheel);
    if (!order) order = (a->history > b->history) - (a->history < b->history);
    if (!order) order = (a->history_visit > b->history_visit) - (a->history_visit < b->history_visit);
    if (!order) order = (a->text_offset > b->text_offset) - (a->text_offset < b->text_offset);
    return order ? order : (a->text_count > b->text_count) - (a->text_count < b->text_count);
}
struct scene_drag_offer scene_drag_offer_clone(const struct scene_drag_offer *x) {
    return *x;
}
bool scene_drag_offer_equal(const struct scene_drag_offer *a, const struct scene_drag_offer *b) {
    return a->node == b->node && a->plain_end == b->plain_end && a->html_end == b->html_end && a->type_end == b->type_end && a->data_end == b->data_end && a->assets_end == b->assets_end && a->has_pictures == b->has_pictures && a->drag_start == b->drag_start && a->drag_end == b->drag_end && a->lift_shape == b->lift_shape && a->lift_inset == b->lift_inset && a->lift_radius == b->lift_radius && a->lift_ground == b->lift_ground && a->payload_offset == b->payload_offset && a->payload_count == b->payload_count;
}
int scene_drag_offer_compare(const struct scene_drag_offer *a, const struct scene_drag_offer *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->plain_end > b->plain_end) - (a->plain_end < b->plain_end);
    if (!order) order = (a->html_end > b->html_end) - (a->html_end < b->html_end);
    if (!order) order = (a->type_end > b->type_end) - (a->type_end < b->type_end);
    if (!order) order = (a->data_end > b->data_end) - (a->data_end < b->data_end);
    if (!order) order = (a->assets_end > b->assets_end) - (a->assets_end < b->assets_end);
    if (!order) order = (a->has_pictures > b->has_pictures) - (a->has_pictures < b->has_pictures);
    if (!order) order = (a->drag_start > b->drag_start) - (a->drag_start < b->drag_start);
    if (!order) order = (a->drag_end > b->drag_end) - (a->drag_end < b->drag_end);
    if (!order) order = (a->lift_shape > b->lift_shape) - (a->lift_shape < b->lift_shape);
    if (!order) order = (a->lift_inset > b->lift_inset) - (a->lift_inset < b->lift_inset);
    if (!order) order = (a->lift_radius > b->lift_radius) - (a->lift_radius < b->lift_radius);
    if (!order) order = (a->lift_ground > b->lift_ground) - (a->lift_ground < b->lift_ground);
    if (!order) order = (a->payload_offset > b->payload_offset) - (a->payload_offset < b->payload_offset);
    return order ? order : (a->payload_count > b->payload_count) - (a->payload_count < b->payload_count);
}
struct drop_target drop_target_clone(struct drop_target x) {
    return x;
}
bool drop_target_equal(struct drop_target a, struct drop_target b) {
    return a.node == b.node && a.type_end == b.type_end && a.drag_enter == b.drag_enter && a.drag_over == b.drag_over && a.drag_leave == b.drag_leave && a.payload_offset == b.payload_offset && a.payload_count == b.payload_count;
}
int drop_target_compare(struct drop_target a, struct drop_target b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.type_end > b.type_end) - (a.type_end < b.type_end);
    if (!order) order = (a.drag_enter > b.drag_enter) - (a.drag_enter < b.drag_enter);
    if (!order) order = (a.drag_over > b.drag_over) - (a.drag_over < b.drag_over);
    if (!order) order = (a.drag_leave > b.drag_leave) - (a.drag_leave < b.drag_leave);
    if (!order) order = (a.payload_offset > b.payload_offset) - (a.payload_offset < b.payload_offset);
    return order ? order : (a.payload_count > b.payload_count) - (a.payload_count < b.payload_count);
}
struct press_cue press_cue_clone(struct press_cue x) {
    return x;
}
bool press_cue_equal(struct press_cue a, struct press_cue b) {
    return a.node == b.node && a.cue == b.cue;
}
int press_cue_compare(struct press_cue a, struct press_cue b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.cue > b.cue) - (a.cue < b.cue);
}
struct foreground_blur foreground_blur_clone(struct foreground_blur x) {
    return x;
}
bool foreground_blur_equal(struct foreground_blur a, struct foreground_blur b) {
    return a.node == b.node && a.radius == b.radius;
}
int foreground_blur_compare(struct foreground_blur a, struct foreground_blur b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.radius > b.radius) - (a.radius < b.radius);
}
struct scroll_edge scroll_edge_clone(struct scroll_edge x) {
    return x;
}
bool scroll_edge_equal(struct scroll_edge a, struct scroll_edge b) {
    return a.node == b.node && a.effect == b.effect && a.soft == b.soft && a.hard == b.hard && a.hidden == b.hidden;
}
int scroll_edge_compare(struct scroll_edge a, struct scroll_edge b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.effect > b.effect) - (a.effect < b.effect);
    if (!order) order = (a.soft > b.soft) - (a.soft < b.soft);
    if (!order) order = (a.hard > b.hard) - (a.hard < b.hard);
    return order ? order : (a.hidden > b.hidden) - (a.hidden < b.hidden);
}
struct scene_refresh scene_refresh_clone(struct scene_refresh x) {
    return x;
}
bool scene_refresh_equal(struct scene_refresh a, struct scene_refresh b) {
    return a.node == b.node && a.flags == b.flags;
}
int scene_refresh_compare(struct scene_refresh a, struct scene_refresh b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.flags > b.flags) - (a.flags < b.flags);
}
struct press_feedback press_feedback_clone(struct press_feedback x) {
    return x;
}
bool press_feedback_equal(struct press_feedback a, struct press_feedback b) {
    return a.node == b.node && a.opacity == b.opacity && a.scale == b.scale && a.bg_light == b.bg_light && a.bg_dark == b.bg_dark && a.flags == b.flags;
}
int press_feedback_compare(struct press_feedback a, struct press_feedback b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.opacity > b.opacity) - (a.opacity < b.opacity);
    if (!order) order = (a.scale > b.scale) - (a.scale < b.scale);
    if (!order) order = (a.bg_light > b.bg_light) - (a.bg_light < b.bg_light);
    if (!order) order = (a.bg_dark > b.bg_dark) - (a.bg_dark < b.bg_dark);
    return order ? order : (a.flags > b.flags) - (a.flags < b.flags);
}
struct keyframe_anim keyframe_anim_clone(struct keyframe_anim x) {
    return x;
}
bool keyframe_anim_equal(struct keyframe_anim a, struct keyframe_anim b) {
    return a.node == b.node && a.flags == b.flags && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int keyframe_anim_compare(struct keyframe_anim a, struct keyframe_anim b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct gradient_layer_x3 gradient_layer_x3_clone(const struct gradient_layer_x3 *x) {
    return *x;
}
bool gradient_layer_x3_equal(const struct gradient_layer_x3 *a, const struct gradient_layer_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(gradient_layer_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int gradient_layer_x3_compare(const struct gradient_layer_x3 *a, const struct gradient_layer_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = gradient_layer_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct linear_gradient linear_gradient_clone(const struct linear_gradient *x) {
    return *x;
}
bool linear_gradient_equal(const struct linear_gradient *a, const struct linear_gradient *b) {
    return a->node == b->node
        && a->start_x == b->start_x
        && a->start_y == b->start_y
        && a->end_x == b->end_x
        && a->end_y == b->end_y
        && gradient_ramp_equal(&a->light, &b->light)
        && gradient_ramp_equal(&a->dark, &b->dark)
#if EXACT_BACKGROUND_LAYERS
        && a->radial == b->radial
        && a->above_count == b->above_count
        && gradient_layer_x3_equal(&a->above, &b->above)
#endif
        ;
}
int linear_gradient_compare(const struct linear_gradient *a, const struct linear_gradient *b) {
    int order = 0;
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->start_x > b->start_x) - (a->start_x < b->start_x);
    if (!order) order = (a->start_y > b->start_y) - (a->start_y < b->start_y);
    if (!order) order = (a->end_x > b->end_x) - (a->end_x < b->end_x);
    if (!order) order = (a->end_y > b->end_y) - (a->end_y < b->end_y);
    if (!order) order = gradient_ramp_compare(&a->light, &b->light);
    if (!order) order = gradient_ramp_compare(&a->dark, &b->dark);
#if EXACT_BACKGROUND_LAYERS
    if (!order) order = (a->radial > b->radial) - (a->radial < b->radial);
    if (!order) order = (a->above_count > b->above_count) - (a->above_count < b->above_count);
    if (!order) order = gradient_layer_x3_compare(&a->above, &b->above);
#endif
    return order;
}
struct text_selection text_selection_clone(struct text_selection x) {
    return x;
}
bool text_selection_equal(struct text_selection a, struct text_selection b) {
    return a.node == b.node && a.enabled == b.enabled;
}
int text_selection_compare(struct text_selection a, struct text_selection b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.enabled > b.enabled) - (a.enabled < b.enabled);
}
struct keyboard_hints keyboard_hints_clone(struct keyboard_hints x) {
    return x;
}
bool keyboard_hints_equal(struct keyboard_hints a, struct keyboard_hints b) {
    return a.node == b.node
        && a.flags == b.flags
        && a.rank == b.rank
#if EXACT_MAC_TYPE_SELECT
        && a.type_select_offset == b.type_select_offset
        && a.type_select_count == b.type_select_count
#endif
        ;
}
int keyboard_hints_compare(struct keyboard_hints a, struct keyboard_hints b) {
    int order = 0;
    if (!order) order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.rank > b.rank) - (a.rank < b.rank);
#if EXACT_MAC_TYPE_SELECT
    if (!order) order = (a.type_select_offset > b.type_select_offset) - (a.type_select_offset < b.type_select_offset);
    if (!order) order = (a.type_select_count > b.type_select_count) - (a.type_select_count < b.type_select_count);
#endif
    return order;
}
struct scroll_placement scroll_placement_clone(struct scroll_placement x) {
    return x;
}
bool scroll_placement_equal(struct scroll_placement a, struct scroll_placement b) {
    return a.node == b.node && a.sequence == b.sequence && a.input_epoch == b.input_epoch && a.kind == b.kind && a.run == b.run && a.total == b.total;
}
int scroll_placement_compare(struct scroll_placement a, struct scroll_placement b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.sequence > b.sequence) - (a.sequence < b.sequence);
    if (!order) order = (a.input_epoch > b.input_epoch) - (a.input_epoch < b.input_epoch);
    if (!order) order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.run > b.run) - (a.run < b.run);
    return order ? order : (a.total > b.total) - (a.total < b.total);
}
struct border_pattern border_pattern_clone(struct border_pattern x) {
    return x;
}
bool border_pattern_equal(struct border_pattern a, struct border_pattern b) {
    return a.node == b.node && a.styles == b.styles;
}
int border_pattern_compare(struct border_pattern a, struct border_pattern b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.styles > b.styles) - (a.styles < b.styles);
}
struct system_bars system_bars_clone(struct system_bars x) {
    return x;
}
bool system_bars_equal(struct system_bars a, struct system_bars b) {
    return a.node == b.node && a.style == b.style && a.visibility == b.visibility && a.fade == b.fade;
}
int system_bars_compare(struct system_bars a, struct system_bars b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.style > b.style) - (a.style < b.style);
    if (!order) order = (a.visibility > b.visibility) - (a.visibility < b.visibility);
    return order ? order : (a.fade > b.fade) - (a.fade < b.fade);
}
struct scene_scroll_policy scene_scroll_policy_clone(const struct scene_scroll_policy *x) {
    return *x;
}
bool scene_scroll_policy_equal(const struct scene_scroll_policy *a, const struct scene_scroll_policy *b) {
    return a->node == b->node && a->mode == b->mode && a->indicators == b->indicators && a->content_top == b->content_top && a->content_right == b->content_right && a->content_bottom == b->content_bottom && a->content_left == b->content_left && a->vertical_top == b->vertical_top && a->vertical_right == b->vertical_right && a->vertical_bottom == b->vertical_bottom && a->vertical_left == b->vertical_left && a->horizontal_top == b->horizontal_top && a->horizontal_right == b->horizontal_right && a->horizontal_bottom == b->horizontal_bottom && a->horizontal_left == b->horizontal_left;
}
int scene_scroll_policy_compare(const struct scene_scroll_policy *a, const struct scene_scroll_policy *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->indicators > b->indicators) - (a->indicators < b->indicators);
    if (!order) order = (a->content_top > b->content_top) - (a->content_top < b->content_top);
    if (!order) order = (a->content_right > b->content_right) - (a->content_right < b->content_right);
    if (!order) order = (a->content_bottom > b->content_bottom) - (a->content_bottom < b->content_bottom);
    if (!order) order = (a->content_left > b->content_left) - (a->content_left < b->content_left);
    if (!order) order = (a->vertical_top > b->vertical_top) - (a->vertical_top < b->vertical_top);
    if (!order) order = (a->vertical_right > b->vertical_right) - (a->vertical_right < b->vertical_right);
    if (!order) order = (a->vertical_bottom > b->vertical_bottom) - (a->vertical_bottom < b->vertical_bottom);
    if (!order) order = (a->vertical_left > b->vertical_left) - (a->vertical_left < b->vertical_left);
    if (!order) order = (a->horizontal_top > b->horizontal_top) - (a->horizontal_top < b->horizontal_top);
    if (!order) order = (a->horizontal_right > b->horizontal_right) - (a->horizontal_right < b->horizontal_right);
    if (!order) order = (a->horizontal_bottom > b->horizontal_bottom) - (a->horizontal_bottom < b->horizontal_bottom);
    return order ? order : (a->horizontal_left > b->horizontal_left) - (a->horizontal_left < b->horizontal_left);
}
struct view_margins view_margins_clone(struct view_margins x) {
    return x;
}
bool view_margins_equal(struct view_margins a, struct view_margins b) {
    return a.node == b.node && a.mode == b.mode && a.preserve == b.preserve && a.from_safe_area == b.from_safe_area && a.top == b.top && a.right_or_leading == b.right_or_leading && a.bottom == b.bottom && a.left_or_trailing == b.left_or_trailing;
}
int view_margins_compare(struct view_margins a, struct view_margins b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.mode > b.mode) - (a.mode < b.mode);
    if (!order) order = (a.preserve > b.preserve) - (a.preserve < b.preserve);
    if (!order) order = (a.from_safe_area > b.from_safe_area) - (a.from_safe_area < b.from_safe_area);
    if (!order) order = (a.top > b.top) - (a.top < b.top);
    if (!order) order = (a.right_or_leading > b.right_or_leading) - (a.right_or_leading < b.right_or_leading);
    if (!order) order = (a.bottom > b.bottom) - (a.bottom < b.bottom);
    return order ? order : (a.left_or_trailing > b.left_or_trailing) - (a.left_or_trailing < b.left_or_trailing);
}
struct scene_controller_margins scene_controller_margins_clone(struct scene_controller_margins x) {
    return x;
}
bool scene_controller_margins_equal(struct scene_controller_margins a, struct scene_controller_margins b) {
    return a.node == b.node && a.minimum == b.minimum && a.ignores_bottom == b.ignores_bottom && a.additional_top == b.additional_top && a.additional_right == b.additional_right && a.additional_bottom == b.additional_bottom && a.additional_left == b.additional_left;
}
int scene_controller_margins_compare(struct scene_controller_margins a, struct scene_controller_margins b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.minimum > b.minimum) - (a.minimum < b.minimum);
    if (!order) order = (a.ignores_bottom > b.ignores_bottom) - (a.ignores_bottom < b.ignores_bottom);
    if (!order) order = (a.additional_top > b.additional_top) - (a.additional_top < b.additional_top);
    if (!order) order = (a.additional_right > b.additional_right) - (a.additional_right < b.additional_right);
    if (!order) order = (a.additional_bottom > b.additional_bottom) - (a.additional_bottom < b.additional_bottom);
    return order ? order : (a.additional_left > b.additional_left) - (a.additional_left < b.additional_left);
}
struct scene_scroll_position scene_scroll_position_clone(struct scene_scroll_position x) {
    return x;
}
bool scene_scroll_position_equal(struct scene_scroll_position a, struct scene_scroll_position b) {
    return a.node == b.node && a.axes == b.axes && a.left == b.left && a.top == b.top;
}
int scene_scroll_position_compare(struct scene_scroll_position a, struct scene_scroll_position b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.axes > b.axes) - (a.axes < b.axes);
    if (!order) order = (a.left > b.left) - (a.left < b.left);
    return order ? order : (a.top > b.top) - (a.top < b.top);
}
struct scene_markdown_runs scene_markdown_runs_clone(struct scene_markdown_runs x) {
    return x;
}
bool scene_markdown_runs_equal(struct scene_markdown_runs a, struct scene_markdown_runs b) {
    return a.node == b.node && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int scene_markdown_runs_compare(struct scene_markdown_runs a, struct scene_markdown_runs b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct audio_playback audio_playback_clone(struct audio_playback x) {
    return x;
}
bool audio_playback_equal(struct audio_playback a, struct audio_playback b) {
    return a.node == b.node && a.volume == b.volume && a.rate == b.rate;
}
int audio_playback_compare(struct audio_playback a, struct audio_playback b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.volume > b.volume) - (a.volume < b.volume);
    return order ? order : (a.rate > b.rate) - (a.rate < b.rate);
}
struct hatch hatch_clone(struct hatch x) {
    return x;
}
bool hatch_equal(struct hatch a, struct hatch b) {
    return a.node == b.node && a.payload_offset == b.payload_offset && a.payload_count == b.payload_count;
}
int hatch_compare(struct hatch a, struct hatch b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.payload_offset > b.payload_offset) - (a.payload_offset < b.payload_offset);
    return order ? order : (a.payload_count > b.payload_count) - (a.payload_count < b.payload_count);
}
struct paragraph_links paragraph_links_clone(struct paragraph_links x) {
    return x;
}
bool paragraph_links_equal(struct paragraph_links a, struct paragraph_links b) {
    return a.node == b.node && a.links_offset == b.links_offset && a.links_count == b.links_count;
}
int paragraph_links_compare(struct paragraph_links a, struct paragraph_links b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.links_offset > b.links_offset) - (a.links_offset < b.links_offset);
    return order ? order : (a.links_count > b.links_count) - (a.links_count < b.links_count);
}
struct button_face button_face_clone(const struct button_face *x) {
    return *x;
}
bool button_face_equal(const struct button_face *a, const struct button_face *b) {
    return a->node == b->node && a->style == b->style && a->control_size == b->control_size && a->image_placement == b->image_placement && a->flags == b->flags && a->image_padding == b->image_padding && a->inset_top == b->inset_top && a->inset_right == b->inset_right && a->inset_bottom == b->inset_bottom && a->inset_left == b->inset_left && a->corner_style == b->corner_style && a->corner_radius == b->corner_radius && a->text_align == b->text_align && a->line_break == b->line_break && a->tint_light == b->tint_light && a->tint_dark == b->tint_dark;
}
int button_face_compare(const struct button_face *a, const struct button_face *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    if (!order) order = (a->control_size > b->control_size) - (a->control_size < b->control_size);
    if (!order) order = (a->image_placement > b->image_placement) - (a->image_placement < b->image_placement);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->image_padding > b->image_padding) - (a->image_padding < b->image_padding);
    if (!order) order = (a->inset_top > b->inset_top) - (a->inset_top < b->inset_top);
    if (!order) order = (a->inset_right > b->inset_right) - (a->inset_right < b->inset_right);
    if (!order) order = (a->inset_bottom > b->inset_bottom) - (a->inset_bottom < b->inset_bottom);
    if (!order) order = (a->inset_left > b->inset_left) - (a->inset_left < b->inset_left);
    if (!order) order = (a->corner_style > b->corner_style) - (a->corner_style < b->corner_style);
    if (!order) order = (a->corner_radius > b->corner_radius) - (a->corner_radius < b->corner_radius);
    if (!order) order = (a->text_align > b->text_align) - (a->text_align < b->text_align);
    if (!order) order = (a->line_break > b->line_break) - (a->line_break < b->line_break);
    if (!order) order = (a->tint_light > b->tint_light) - (a->tint_light < b->tint_light);
    return order ? order : (a->tint_dark > b->tint_dark) - (a->tint_dark < b->tint_dark);
}
struct field_decorations field_decorations_clone(struct field_decorations x) {
    return x;
}
bool field_decorations_equal(struct field_decorations a, struct field_decorations b) {
    return a.node == b.node && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int field_decorations_compare(struct field_decorations a, struct field_decorations b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct route_source route_source_clone(struct route_source x) {
    return x;
}
bool route_source_equal(struct route_source a, struct route_source b) {
    return a.node == b.node && a.source == b.source;
}
int route_source_compare(struct route_source a, struct route_source b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.source > b.source) - (a.source < b.source);
}
struct access_actions access_actions_clone(struct access_actions x) {
    return x;
}
bool access_actions_equal(struct access_actions a, struct access_actions b) {
    return a.node == b.node && a.targets_offset == b.targets_offset && a.targets_count == b.targets_count;
}
int access_actions_compare(struct access_actions a, struct access_actions b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.targets_offset > b.targets_offset) - (a.targets_offset < b.targets_offset);
    return order ? order : (a.targets_count > b.targets_count) - (a.targets_count < b.targets_count);
}
struct access_details access_details_clone(struct access_details x) {
    return x;
}
bool access_details_equal(struct access_details a, struct access_details b) {
    return a.node == b.node && a.items_offset == b.items_offset && a.items_count == b.items_count;
}
int access_details_compare(struct access_details a, struct access_details b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.items_offset > b.items_offset) - (a.items_offset < b.items_offset);
    return order ? order : (a.items_count > b.items_count) - (a.items_count < b.items_count);
}
struct colour_roles colour_roles_clone(const struct colour_roles *x) {
    return *x;
}
bool colour_roles_equal(const struct colour_roles *a, const struct colour_roles *b) {
    return a->node == b->node && a->background == b->background && a->top == b->top && a->right == b->right && a->bottom == b->bottom && a->left == b->left && a->text == b->text && a->tint == b->tint && a->symbol_tint == b->symbol_tint && a->inset == b->inset;
}
int colour_roles_compare(const struct colour_roles *a, const struct colour_roles *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->background > b->background) - (a->background < b->background);
    if (!order) order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = (a->bottom > b->bottom) - (a->bottom < b->bottom);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->text > b->text) - (a->text < b->text);
    if (!order) order = (a->tint > b->tint) - (a->tint < b->tint);
    if (!order) order = (a->symbol_tint > b->symbol_tint) - (a->symbol_tint < b->symbol_tint);
    return order ? order : (a->inset > b->inset) - (a->inset < b->inset);
}
struct row_template row_template_clone(struct row_template x) {
    return x;
}
bool row_template_equal(struct row_template a, struct row_template b) {
    return a.node == b.node && a.template_id == b.template_id;
}
int row_template_compare(struct row_template a, struct row_template b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.template_id > b.template_id) - (a.template_id < b.template_id);
}
struct runtime_vector runtime_vector_clone(struct runtime_vector x) {
    return x;
}
bool runtime_vector_equal(struct runtime_vector a, struct runtime_vector b) {
    return a.node == b.node && a.flags == b.flags && a.fill_role == b.fill_role && a.stroke_role == b.stroke_role && a.grad_top == b.grad_top && a.grad_bottom == b.grad_bottom && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int runtime_vector_compare(struct runtime_vector a, struct runtime_vector b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.fill_role > b.fill_role) - (a.fill_role < b.fill_role);
    if (!order) order = (a.stroke_role > b.stroke_role) - (a.stroke_role < b.stroke_role);
    if (!order) order = (a.grad_top > b.grad_top) - (a.grad_top < b.grad_top);
    if (!order) order = (a.grad_bottom > b.grad_bottom) - (a.grad_bottom < b.grad_bottom);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct vector_hit_target vector_hit_target_clone(struct vector_hit_target x) {
    return x;
}
bool vector_hit_target_equal(struct vector_hit_target a, struct vector_hit_target b) {
    return a.node == b.node && a.point_count == b.point_count && a.x_min == b.x_min && a.x_max == b.x_max && a.y_min == b.y_min && a.y_max == b.y_max && a.targets_offset == b.targets_offset && a.targets_count == b.targets_count;
}
int vector_hit_target_compare(struct vector_hit_target a, struct vector_hit_target b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.point_count > b.point_count) - (a.point_count < b.point_count);
    if (!order) order = (a.x_min > b.x_min) - (a.x_min < b.x_min);
    if (!order) order = (a.x_max > b.x_max) - (a.x_max < b.x_max);
    if (!order) order = (a.y_min > b.y_min) - (a.y_min < b.y_min);
    if (!order) order = (a.y_max > b.y_max) - (a.y_max < b.y_max);
    if (!order) order = (a.targets_offset > b.targets_offset) - (a.targets_offset < b.targets_offset);
    return order ? order : (a.targets_count > b.targets_count) - (a.targets_count < b.targets_count);
}
struct scene_text_language scene_text_language_clone(struct scene_text_language x) {
    return x;
}
bool scene_text_language_equal(struct scene_text_language a, struct scene_text_language b) {
    return a.node == b.node && a.tag_offset == b.tag_offset && a.tag_count == b.tag_count;
}
int scene_text_language_compare(struct scene_text_language a, struct scene_text_language b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.tag_offset > b.tag_offset) - (a.tag_offset < b.tag_offset);
    return order ? order : (a.tag_count > b.tag_count) - (a.tag_count < b.tag_count);
}
struct scroll_clip scroll_clip_clone(struct scroll_clip x) {
    return x;
}
bool scroll_clip_equal(struct scroll_clip a, struct scroll_clip b) {
    return a.node == b.node && a.x == b.x && a.y == b.y;
}
int scroll_clip_compare(struct scroll_clip a, struct scroll_clip b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.x > b.x) - (a.x < b.x);
    return order ? order : (a.y > b.y) - (a.y < b.y);
}
struct hover_feedback hover_feedback_clone(const struct hover_feedback *x) {
    return *x;
}
bool hover_feedback_equal(const struct hover_feedback *a, const struct hover_feedback *b) {
    return a->node == b->node && a->flags == b->flags && a->up == b->up && a->ink_up == b->ink_up && a->opacity == b->opacity && a->scale_x == b->scale_x && a->scale_y == b->scale_y && a->bg_light == b->bg_light && a->bg_dark == b->bg_dark && a->top_light == b->top_light && a->top_dark == b->top_dark && a->right_light == b->right_light && a->right_dark == b->right_dark && a->bottom_light == b->bottom_light && a->bottom_dark == b->bottom_dark && a->left_light == b->left_light && a->left_dark == b->left_dark && a->ink_light == b->ink_light && a->ink_dark == b->ink_dark && a->roles == b->roles && a->border_roles == b->border_roles;
}
int hover_feedback_compare(const struct hover_feedback *a, const struct hover_feedback *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = (a->up > b->up) - (a->up < b->up);
    if (!order) order = (a->ink_up > b->ink_up) - (a->ink_up < b->ink_up);
    if (!order) order = (a->opacity > b->opacity) - (a->opacity < b->opacity);
    if (!order) order = (a->scale_x > b->scale_x) - (a->scale_x < b->scale_x);
    if (!order) order = (a->scale_y > b->scale_y) - (a->scale_y < b->scale_y);
    if (!order) order = (a->bg_light > b->bg_light) - (a->bg_light < b->bg_light);
    if (!order) order = (a->bg_dark > b->bg_dark) - (a->bg_dark < b->bg_dark);
    if (!order) order = (a->top_light > b->top_light) - (a->top_light < b->top_light);
    if (!order) order = (a->top_dark > b->top_dark) - (a->top_dark < b->top_dark);
    if (!order) order = (a->right_light > b->right_light) - (a->right_light < b->right_light);
    if (!order) order = (a->right_dark > b->right_dark) - (a->right_dark < b->right_dark);
    if (!order) order = (a->bottom_light > b->bottom_light) - (a->bottom_light < b->bottom_light);
    if (!order) order = (a->bottom_dark > b->bottom_dark) - (a->bottom_dark < b->bottom_dark);
    if (!order) order = (a->left_light > b->left_light) - (a->left_light < b->left_light);
    if (!order) order = (a->left_dark > b->left_dark) - (a->left_dark < b->left_dark);
    if (!order) order = (a->ink_light > b->ink_light) - (a->ink_light < b->ink_light);
    if (!order) order = (a->ink_dark > b->ink_dark) - (a->ink_dark < b->ink_dark);
    if (!order) order = (a->roles > b->roles) - (a->roles < b->roles);
    return order ? order : (a->border_roles > b->border_roles) - (a->border_roles < b->border_roles);
}
struct scroll_zoom scroll_zoom_clone(struct scroll_zoom x) {
    return x;
}
bool scroll_zoom_equal(struct scroll_zoom a, struct scroll_zoom b) {
    return a.node == b.node && a.max == b.max;
}
int scroll_zoom_compare(struct scroll_zoom a, struct scroll_zoom b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.max > b.max) - (a.max < b.max);
}
struct u64_colour_roles_slice_pair_map u64_colour_roles_slice_pair_map_clone(struct u64_colour_roles_slice_pair_map x) {
    struct u64_colour_roles_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_colour_roles_slice_pair_map_equal(struct u64_colour_roles_slice_pair_map a, struct u64_colour_roles_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && colour_roles_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_colour_roles_slice_pair_map_compare(struct u64_colour_roles_slice_pair_map a, struct u64_colour_roles_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = colour_roles_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_row_template_slice_pair_map u64_row_template_slice_pair_map_clone(struct u64_row_template_slice_pair_map x) {
    struct u64_row_template_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_row_template_slice_pair_map_equal(struct u64_row_template_slice_pair_map a, struct u64_row_template_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && row_template_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_row_template_slice_pair_map_compare(struct u64_row_template_slice_pair_map a, struct u64_row_template_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = row_template_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_runtime_vector_slice_pair_map u64_runtime_vector_slice_pair_map_clone(struct u64_runtime_vector_slice_pair_map x) {
    struct u64_runtime_vector_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_runtime_vector_slice_pair_map_equal(struct u64_runtime_vector_slice_pair_map a, struct u64_runtime_vector_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && runtime_vector_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_runtime_vector_slice_pair_map_compare(struct u64_runtime_vector_slice_pair_map a, struct u64_runtime_vector_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = runtime_vector_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_vector_hit_target_slice_pair_map u64_vector_hit_target_slice_pair_map_clone(struct u64_vector_hit_target_slice_pair_map x) {
    struct u64_vector_hit_target_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_vector_hit_target_slice_pair_map_equal(struct u64_vector_hit_target_slice_pair_map a, struct u64_vector_hit_target_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && vector_hit_target_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_vector_hit_target_slice_pair_map_compare(struct u64_vector_hit_target_slice_pair_map a, struct u64_vector_hit_target_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = vector_hit_target_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_text_language_slice_pair_map u64_scene_text_language_slice_pair_map_clone(struct u64_scene_text_language_slice_pair_map x) {
    struct u64_scene_text_language_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_text_language_slice_pair_map_equal(struct u64_scene_text_language_slice_pair_map a, struct u64_scene_text_language_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_text_language_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_text_language_slice_pair_map_compare(struct u64_scene_text_language_slice_pair_map a, struct u64_scene_text_language_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_text_language_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scroll_clip_slice_pair_map u64_scroll_clip_slice_pair_map_clone(struct u64_scroll_clip_slice_pair_map x) {
    struct u64_scroll_clip_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scroll_clip_slice_pair_map_equal(struct u64_scroll_clip_slice_pair_map a, struct u64_scroll_clip_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scroll_clip_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scroll_clip_slice_pair_map_compare(struct u64_scroll_clip_slice_pair_map a, struct u64_scroll_clip_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scroll_clip_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_hover_feedback_slice_pair_map u64_hover_feedback_slice_pair_map_clone(struct u64_hover_feedback_slice_pair_map x) {
    struct u64_hover_feedback_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_hover_feedback_slice_pair_map_equal(struct u64_hover_feedback_slice_pair_map a, struct u64_hover_feedback_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && hover_feedback_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_hover_feedback_slice_pair_map_compare(struct u64_hover_feedback_slice_pair_map a, struct u64_hover_feedback_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = hover_feedback_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scroll_zoom_slice_pair_map u64_scroll_zoom_slice_pair_map_clone(struct u64_scroll_zoom_slice_pair_map x) {
    struct u64_scroll_zoom_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scroll_zoom_slice_pair_map_equal(struct u64_scroll_zoom_slice_pair_map a, struct u64_scroll_zoom_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scroll_zoom_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scroll_zoom_slice_pair_map_compare(struct u64_scroll_zoom_slice_pair_map a, struct u64_scroll_zoom_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scroll_zoom_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sparse_sides sparse_sides_clone(const struct sparse_sides *x) {
    struct sparse_sides copy = *x;
#if EXACT_SCENE_COLOURS
    copy.colour_roles = u64_colour_roles_slice_pair_map_clone(copy.colour_roles);
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    copy.row_templates = u64_row_template_slice_pair_map_clone(copy.row_templates);
    copy.runtime_vectors = u64_runtime_vector_slice_pair_map_clone(copy.runtime_vectors);
    copy.vector_hit_targets = u64_vector_hit_target_slice_pair_map_clone(copy.vector_hit_targets);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    copy.text_languages = u64_scene_text_language_slice_pair_map_clone(copy.text_languages);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    copy.scroll_clips = u64_scroll_clip_slice_pair_map_clone(copy.scroll_clips);
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    copy.hover_feedback = u64_hover_feedback_slice_pair_map_clone(copy.hover_feedback);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    copy.scroll_zooms = u64_scroll_zoom_slice_pair_map_clone(copy.scroll_zooms);
#endif
    return copy;
}
bool sparse_sides_equal(const struct sparse_sides *a, const struct sparse_sides *b) {
    (void)a;
    (void)b;
    return true
#if EXACT_SCENE_COLOURS
        && u64_colour_roles_slice_pair_map_equal(a->colour_roles, b->colour_roles)
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
        && u64_row_template_slice_pair_map_equal(a->row_templates, b->row_templates)
        && u64_runtime_vector_slice_pair_map_equal(a->runtime_vectors, b->runtime_vectors)
        && u64_vector_hit_target_slice_pair_map_equal(a->vector_hit_targets, b->vector_hit_targets)
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
        && u64_scene_text_language_slice_pair_map_equal(a->text_languages, b->text_languages)
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
        && u64_scroll_clip_slice_pair_map_equal(a->scroll_clips, b->scroll_clips)
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
        && u64_hover_feedback_slice_pair_map_equal(a->hover_feedback, b->hover_feedback)
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
        && u64_scroll_zoom_slice_pair_map_equal(a->scroll_zooms, b->scroll_zooms)
#endif
        ;
}
int sparse_sides_compare(const struct sparse_sides *a, const struct sparse_sides *b) {
    (void)a;
    (void)b;
    int order = 0;
#if EXACT_SCENE_COLOURS
    if (!order) order = u64_colour_roles_slice_pair_map_compare(a->colour_roles, b->colour_roles);
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    if (!order) order = u64_row_template_slice_pair_map_compare(a->row_templates, b->row_templates);
    if (!order) order = u64_runtime_vector_slice_pair_map_compare(a->runtime_vectors, b->runtime_vectors);
    if (!order) order = u64_vector_hit_target_slice_pair_map_compare(a->vector_hit_targets, b->vector_hit_targets);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    if (!order) order = u64_scene_text_language_slice_pair_map_compare(a->text_languages, b->text_languages);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    if (!order) order = u64_scroll_clip_slice_pair_map_compare(a->scroll_clips, b->scroll_clips);
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    if (!order) order = u64_hover_feedback_slice_pair_map_compare(a->hover_feedback, b->hover_feedback);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    if (!order) order = u64_scroll_zoom_slice_pair_map_compare(a->scroll_zooms, b->scroll_zooms);
#endif
    return order;
}
struct scene_sparse scene_sparse_clone(const struct scene_sparse *x) {
    struct scene_sparse copy = *x;
    copy.value = copy.value ? BOX(sparse_sides_clone(copy.value)) : nullptr;
    return copy;
}
int scene_sparse_compare(const struct scene_sparse *a, const struct scene_sparse *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : sparse_sides_compare(a->value, b->value));
}
struct scene_node_list scene_node_list_clone(struct scene_node_list x) {
    struct scene_node_list copy = COPY(x);
    return copy;
}
bool scene_node_list_equal(struct scene_node_list a, struct scene_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_node_list_compare(struct scene_node_list a, struct scene_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_text_list scene_text_list_clone(struct scene_text_list x) {
    struct scene_text_list copy = COPY(x);
    return copy;
}
bool scene_text_list_equal(struct scene_text_list a, struct scene_text_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_text_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_text_list_compare(struct scene_text_list a, struct scene_text_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_text_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_label_list scene_label_list_clone(struct scene_label_list x) {
    struct scene_label_list copy = COPY(x);
    return copy;
}
bool scene_label_list_equal(struct scene_label_list a, struct scene_label_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_label_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_label_list_compare(struct scene_label_list a, struct scene_label_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_label_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_authored_list scene_authored_list_clone(struct scene_authored_list x) {
    struct scene_authored_list copy = COPY(x);
    return copy;
}
bool scene_authored_list_equal(struct scene_authored_list a, struct scene_authored_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_authored_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_authored_list_compare(struct scene_authored_list a, struct scene_authored_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_authored_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_font_list scene_font_list_clone(struct scene_font_list x) {
    struct scene_font_list copy = COPY(x);
    return copy;
}
bool scene_font_list_equal(struct scene_font_list a, struct scene_font_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_font_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_font_list_compare(struct scene_font_list a, struct scene_font_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_font_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slop_list slop_list_clone(struct slop_list x) {
    struct slop_list copy = COPY(x);
    return copy;
}
bool slop_list_equal(struct slop_list a, struct slop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slop_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slop_list_compare(struct slop_list a, struct slop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slop_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_entry_list scene_entry_list_clone(struct scene_entry_list x) {
    struct scene_entry_list copy = COPY(x);
    return copy;
}
bool scene_entry_list_equal(struct scene_entry_list a, struct scene_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_entry_list_compare(struct scene_entry_list a, struct scene_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_site_list scene_site_list_clone(struct scene_site_list x) {
    struct scene_site_list copy = COPY(x);
    return copy;
}
bool scene_site_list_equal(struct scene_site_list a, struct scene_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_site_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_site_list_compare(struct scene_site_list a, struct scene_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_site_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_paint_list scene_paint_list_clone(struct scene_paint_list x) {
    struct scene_paint_list copy = COPY(x);
    return copy;
}
bool scene_paint_list_equal(struct scene_paint_list a, struct scene_paint_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_paint_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_paint_list_compare(struct scene_paint_list a, struct scene_paint_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_paint_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_paint_order_list scene_paint_order_list_clone(struct scene_paint_order_list x) {
    struct scene_paint_order_list copy = COPY(x);
    return copy;
}
bool scene_paint_order_list_equal(struct scene_paint_order_list a, struct scene_paint_order_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_paint_order_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_paint_order_list_compare(struct scene_paint_order_list a, struct scene_paint_order_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_paint_order_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_colour_list text_colour_list_clone(struct text_colour_list x) {
    struct text_colour_list copy = COPY(x);
    return copy;
}
bool text_colour_list_equal(struct text_colour_list a, struct text_colour_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_colour_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int text_colour_list_compare(struct text_colour_list a, struct text_colour_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_colour_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct clip_rect_list clip_rect_list_clone(struct clip_rect_list x) {
    struct clip_rect_list copy = COPY(x);
    return copy;
}
bool clip_rect_list_equal(struct clip_rect_list a, struct clip_rect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(clip_rect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int clip_rect_list_compare(struct clip_rect_list a, struct clip_rect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = clip_rect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct heading_list heading_list_clone(struct heading_list x) {
    struct heading_list copy = COPY(x);
    return copy;
}
bool heading_list_equal(struct heading_list a, struct heading_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(heading_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int heading_list_compare(struct heading_list a, struct heading_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = heading_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_text_style_list scene_text_style_list_clone(struct scene_text_style_list x) {
    struct scene_text_style_list copy = COPY(x);
    return copy;
}
bool scene_text_style_list_equal(struct scene_text_style_list a, struct scene_text_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_text_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_text_style_list_compare(struct scene_text_style_list a, struct scene_text_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_text_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_source_list image_source_list_clone(struct image_source_list x) {
    struct image_source_list copy = COPY(x);
    return copy;
}
bool image_source_list_equal(struct image_source_list a, struct image_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(image_source_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int image_source_list_compare(struct image_source_list a, struct image_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = image_source_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct image_style_list image_style_list_clone(struct image_style_list x) {
    struct image_style_list copy = COPY(x);
    return copy;
}
bool image_style_list_equal(struct image_style_list a, struct image_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(image_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int image_style_list_compare(struct image_style_list a, struct image_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = image_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_hints_list field_hints_list_clone(struct field_hints_list x) {
    struct field_hints_list copy = COPY(x);
    return copy;
}
bool field_hints_list_equal(struct field_hints_list a, struct field_hints_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_hints_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int field_hints_list_compare(struct field_hints_list a, struct field_hints_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_hints_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_dialog_list scene_dialog_list_clone(struct scene_dialog_list x) {
    struct scene_dialog_list copy = COPY(x);
    return copy;
}
bool scene_dialog_list_equal(struct scene_dialog_list a, struct scene_dialog_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_dialog_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_dialog_list_compare(struct scene_dialog_list a, struct scene_dialog_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_dialog_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dialog_part_list dialog_part_list_clone(struct dialog_part_list x) {
    struct dialog_part_list copy = COPY(x);
    return copy;
}
bool dialog_part_list_equal(struct dialog_part_list a, struct dialog_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dialog_part_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int dialog_part_list_compare(struct dialog_part_list a, struct dialog_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dialog_part_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_invocation_list scene_invocation_list_clone(struct scene_invocation_list x) {
    struct scene_invocation_list copy = COPY(x);
    return copy;
}
bool scene_invocation_list_equal(struct scene_invocation_list a, struct scene_invocation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_invocation_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_invocation_list_compare(struct scene_invocation_list a, struct scene_invocation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_invocation_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_effect_list scene_effect_list_clone(struct scene_effect_list x) {
    struct scene_effect_list copy = COPY(x);
    return copy;
}
bool scene_effect_list_equal(struct scene_effect_list a, struct scene_effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_effect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_effect_list_compare(struct scene_effect_list a, struct scene_effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_effect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct snap_port_list snap_port_list_clone(struct snap_port_list x) {
    struct snap_port_list copy = COPY(x);
    return copy;
}
bool snap_port_list_equal(struct snap_port_list a, struct snap_port_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(snap_port_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int snap_port_list_compare(struct snap_port_list a, struct snap_port_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = snap_port_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct snap_area_list snap_area_list_clone(struct snap_area_list x) {
    struct snap_area_list copy = COPY(x);
    return copy;
}
bool snap_area_list_equal(struct snap_area_list a, struct snap_area_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(snap_area_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int snap_area_list_compare(struct snap_area_list a, struct snap_area_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = snap_area_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_href_list scene_href_list_clone(struct scene_href_list x) {
    struct scene_href_list copy = COPY(x);
    return copy;
}
bool scene_href_list_equal(struct scene_href_list a, struct scene_href_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_href_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_href_list_compare(struct scene_href_list a, struct scene_href_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_href_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gesture_list gesture_list_clone(struct gesture_list x) {
    struct gesture_list copy = COPY(x);
    return copy;
}
bool gesture_list_equal(struct gesture_list a, struct gesture_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gesture_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gesture_list_compare(struct gesture_list a, struct gesture_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gesture_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reorder_list reorder_list_clone(struct reorder_list x) {
    struct reorder_list copy = COPY(x);
    return copy;
}
bool reorder_list_equal(struct reorder_list a, struct reorder_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reorder_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reorder_list_compare(struct reorder_list a, struct reorder_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reorder_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct chrome_list chrome_list_clone(struct chrome_list x) {
    struct chrome_list copy = COPY(x);
    return copy;
}
bool chrome_list_equal(struct chrome_list a, struct chrome_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(chrome_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int chrome_list_compare(struct chrome_list a, struct chrome_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = chrome_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct chrome_item_list chrome_item_list_clone(struct chrome_item_list x) {
    struct chrome_item_list copy = COPY(x);
    return copy;
}
bool chrome_item_list_equal(struct chrome_item_list a, struct chrome_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(chrome_item_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int chrome_item_list_compare(struct chrome_item_list a, struct chrome_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = chrome_item_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct viewport_fit_list viewport_fit_list_clone(struct viewport_fit_list x) {
    struct viewport_fit_list copy = COPY(x);
    return copy;
}
bool viewport_fit_list_equal(struct viewport_fit_list a, struct viewport_fit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(viewport_fit_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int viewport_fit_list_compare(struct viewport_fit_list a, struct viewport_fit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = viewport_fit_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_covered_list scene_covered_list_clone(struct scene_covered_list x) {
    struct scene_covered_list copy = COPY(x);
    return copy;
}
bool scene_covered_list_equal(struct scene_covered_list a, struct scene_covered_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_covered_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_covered_list_compare(struct scene_covered_list a, struct scene_covered_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_covered_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct video_media_list video_media_list_clone(struct video_media_list x) {
    struct video_media_list copy = COPY(x);
    return copy;
}
bool video_media_list_equal(struct video_media_list a, struct video_media_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(video_media_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int video_media_list_compare(struct video_media_list a, struct video_media_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = video_media_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct native_view_data_list native_view_data_list_clone(struct native_view_data_list x) {
    struct native_view_data_list copy = COPY(x);
    return copy;
}
bool native_view_data_list_equal(struct native_view_data_list a, struct native_view_data_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(native_view_data_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int native_view_data_list_compare(struct native_view_data_list a, struct native_view_data_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = native_view_data_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_material_list scene_material_list_clone(struct scene_material_list x) {
    struct scene_material_list copy = COPY(x);
    return copy;
}
bool scene_material_list_equal(struct scene_material_list a, struct scene_material_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_material_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_material_list_compare(struct scene_material_list a, struct scene_material_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_material_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_bar_list tab_bar_list_clone(struct tab_bar_list x) {
    struct tab_bar_list copy = COPY(x);
    return copy;
}
bool tab_bar_list_equal(struct tab_bar_list a, struct tab_bar_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tab_bar_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int tab_bar_list_compare(struct tab_bar_list a, struct tab_bar_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tab_bar_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_bar_accessory_list tab_bar_accessory_list_clone(struct tab_bar_accessory_list x) {
    struct tab_bar_accessory_list copy = COPY(x);
    return copy;
}
bool tab_bar_accessory_list_equal(struct tab_bar_accessory_list a, struct tab_bar_accessory_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tab_bar_accessory_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int tab_bar_accessory_list_compare(struct tab_bar_accessory_list a, struct tab_bar_accessory_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tab_bar_accessory_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_bar_item_list tab_bar_item_list_clone(struct tab_bar_item_list x) {
    struct tab_bar_item_list copy = COPY(x);
    return copy;
}
bool tab_bar_item_list_equal(struct tab_bar_item_list a, struct tab_bar_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tab_bar_item_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int tab_bar_item_list_compare(struct tab_bar_item_list a, struct tab_bar_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tab_bar_item_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_box_shadow_list scene_box_shadow_list_clone(struct scene_box_shadow_list x) {
    struct scene_box_shadow_list copy = COPY(x);
    return copy;
}
bool scene_box_shadow_list_equal(struct scene_box_shadow_list a, struct scene_box_shadow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_box_shadow_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_box_shadow_list_compare(struct scene_box_shadow_list a, struct scene_box_shadow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_box_shadow_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_list_items transform_list_items_clone(struct transform_list_items x) {
    struct transform_list_items copy = COPY(x);
    return copy;
}
bool transform_list_items_equal(struct transform_list_items a, struct transform_list_items b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_list_items_compare(struct transform_list_items a, struct transform_list_items b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct menu_command_list menu_command_list_clone(struct menu_command_list x) {
    struct menu_command_list copy = COPY(x);
    return copy;
}
bool menu_command_list_equal(struct menu_command_list a, struct menu_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(menu_command_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int menu_command_list_compare(struct menu_command_list a, struct menu_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = menu_command_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct form_control_list form_control_list_clone(struct form_control_list x) {
    struct form_control_list copy = COPY(x);
    return copy;
}
bool form_control_list_equal(struct form_control_list a, struct form_control_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(form_control_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int form_control_list_compare(struct form_control_list a, struct form_control_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = form_control_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shortcut_list shortcut_list_clone(struct shortcut_list x) {
    struct shortcut_list copy = COPY(x);
    return copy;
}
bool shortcut_list_equal(struct shortcut_list a, struct shortcut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shortcut_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int shortcut_list_compare(struct shortcut_list a, struct shortcut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shortcut_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct context_menu_list context_menu_list_clone(struct context_menu_list x) {
    struct context_menu_list copy = COPY(x);
    return copy;
}
bool context_menu_list_equal(struct context_menu_list a, struct context_menu_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(context_menu_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int context_menu_list_compare(struct context_menu_list a, struct context_menu_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = context_menu_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct document_title_list document_title_list_clone(struct document_title_list x) {
    struct document_title_list copy = COPY(x);
    return copy;
}
bool document_title_list_equal(struct document_title_list a, struct document_title_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(document_title_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int document_title_list_compare(struct document_title_list a, struct document_title_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = document_title_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_colour_scope_list scene_colour_scope_list_clone(struct scene_colour_scope_list x) {
    struct scene_colour_scope_list copy = COPY(x);
    return copy;
}
bool scene_colour_scope_list_equal(struct scene_colour_scope_list a, struct scene_colour_scope_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_colour_scope_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_colour_scope_list_compare(struct scene_colour_scope_list a, struct scene_colour_scope_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_colour_scope_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct vector_paint_list vector_paint_list_clone(struct vector_paint_list x) {
    struct vector_paint_list copy = COPY(x);
    return copy;
}
bool vector_paint_list_equal(struct vector_paint_list a, struct vector_paint_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(vector_paint_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int vector_paint_list_compare(struct vector_paint_list a, struct vector_paint_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = vector_paint_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_extent_list scroll_extent_list_clone(struct scroll_extent_list x) {
    struct scroll_extent_list copy = COPY(x);
    return copy;
}
bool scroll_extent_list_equal(struct scroll_extent_list a, struct scroll_extent_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scroll_extent_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scroll_extent_list_compare(struct scroll_extent_list a, struct scroll_extent_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scroll_extent_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct glyph_lines_list glyph_lines_list_clone(struct glyph_lines_list x) {
    struct glyph_lines_list copy = COPY(x);
    return copy;
}
bool glyph_lines_list_equal(struct glyph_lines_list a, struct glyph_lines_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(glyph_lines_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int glyph_lines_list_compare(struct glyph_lines_list a, struct glyph_lines_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = glyph_lines_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_insets_list field_insets_list_clone(struct field_insets_list x) {
    struct field_insets_list copy = COPY(x);
    return copy;
}
bool field_insets_list_equal(struct field_insets_list a, struct field_insets_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_insets_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_insets_list_compare(struct field_insets_list a, struct field_insets_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_insets_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct web_view_source_list web_view_source_list_clone(struct web_view_source_list x) {
    struct web_view_source_list copy = COPY(x);
    return copy;
}
bool web_view_source_list_equal(struct web_view_source_list a, struct web_view_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(web_view_source_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int web_view_source_list_compare(struct web_view_source_list a, struct web_view_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = web_view_source_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct advisory_title_list advisory_title_list_clone(struct advisory_title_list x) {
    struct advisory_title_list copy = COPY(x);
    return copy;
}
bool advisory_title_list_equal(struct advisory_title_list a, struct advisory_title_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(advisory_title_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int advisory_title_list_compare(struct advisory_title_list a, struct advisory_title_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = advisory_title_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pointer_target_list pointer_target_list_clone(struct pointer_target_list x) {
    struct pointer_target_list copy = COPY(x);
    return copy;
}
bool pointer_target_list_equal(struct pointer_target_list a, struct pointer_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(pointer_target_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int pointer_target_list_compare(struct pointer_target_list a, struct pointer_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = pointer_target_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_drag_offer_list scene_drag_offer_list_clone(struct scene_drag_offer_list x) {
    struct scene_drag_offer_list copy = COPY(x);
    return copy;
}
bool scene_drag_offer_list_equal(struct scene_drag_offer_list a, struct scene_drag_offer_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_drag_offer_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_drag_offer_list_compare(struct scene_drag_offer_list a, struct scene_drag_offer_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_drag_offer_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct drop_target_list drop_target_list_clone(struct drop_target_list x) {
    struct drop_target_list copy = COPY(x);
    return copy;
}
bool drop_target_list_equal(struct drop_target_list a, struct drop_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(drop_target_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int drop_target_list_compare(struct drop_target_list a, struct drop_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = drop_target_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct press_cue_list press_cue_list_clone(struct press_cue_list x) {
    struct press_cue_list copy = COPY(x);
    return copy;
}
bool press_cue_list_equal(struct press_cue_list a, struct press_cue_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(press_cue_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int press_cue_list_compare(struct press_cue_list a, struct press_cue_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = press_cue_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct foreground_blur_list foreground_blur_list_clone(struct foreground_blur_list x) {
    struct foreground_blur_list copy = COPY(x);
    return copy;
}
bool foreground_blur_list_equal(struct foreground_blur_list a, struct foreground_blur_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(foreground_blur_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int foreground_blur_list_compare(struct foreground_blur_list a, struct foreground_blur_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = foreground_blur_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_edge_list scroll_edge_list_clone(struct scroll_edge_list x) {
    struct scroll_edge_list copy = COPY(x);
    return copy;
}
bool scroll_edge_list_equal(struct scroll_edge_list a, struct scroll_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scroll_edge_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scroll_edge_list_compare(struct scroll_edge_list a, struct scroll_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scroll_edge_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_refresh_list scene_refresh_list_clone(struct scene_refresh_list x) {
    struct scene_refresh_list copy = COPY(x);
    return copy;
}
bool scene_refresh_list_equal(struct scene_refresh_list a, struct scene_refresh_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_refresh_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_refresh_list_compare(struct scene_refresh_list a, struct scene_refresh_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_refresh_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct press_feedback_list press_feedback_list_clone(struct press_feedback_list x) {
    struct press_feedback_list copy = COPY(x);
    return copy;
}
bool press_feedback_list_equal(struct press_feedback_list a, struct press_feedback_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(press_feedback_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int press_feedback_list_compare(struct press_feedback_list a, struct press_feedback_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = press_feedback_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyframe_anim_list keyframe_anim_list_clone(struct keyframe_anim_list x) {
    struct keyframe_anim_list copy = COPY(x);
    return copy;
}
bool keyframe_anim_list_equal(struct keyframe_anim_list a, struct keyframe_anim_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyframe_anim_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int keyframe_anim_list_compare(struct keyframe_anim_list a, struct keyframe_anim_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyframe_anim_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct linear_gradient_list linear_gradient_list_clone(struct linear_gradient_list x) {
    struct linear_gradient_list copy = COPY(x);
    return copy;
}
bool linear_gradient_list_equal(struct linear_gradient_list a, struct linear_gradient_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(linear_gradient_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int linear_gradient_list_compare(struct linear_gradient_list a, struct linear_gradient_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = linear_gradient_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_selection_list text_selection_list_clone(struct text_selection_list x) {
    struct text_selection_list copy = COPY(x);
    return copy;
}
bool text_selection_list_equal(struct text_selection_list a, struct text_selection_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_selection_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int text_selection_list_compare(struct text_selection_list a, struct text_selection_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_selection_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyboard_hints_list keyboard_hints_list_clone(struct keyboard_hints_list x) {
    struct keyboard_hints_list copy = COPY(x);
    return copy;
}
bool keyboard_hints_list_equal(struct keyboard_hints_list a, struct keyboard_hints_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyboard_hints_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int keyboard_hints_list_compare(struct keyboard_hints_list a, struct keyboard_hints_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyboard_hints_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_placement_list scroll_placement_list_clone(struct scroll_placement_list x) {
    struct scroll_placement_list copy = COPY(x);
    return copy;
}
bool scroll_placement_list_equal(struct scroll_placement_list a, struct scroll_placement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scroll_placement_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scroll_placement_list_compare(struct scroll_placement_list a, struct scroll_placement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scroll_placement_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct border_pattern_list border_pattern_list_clone(struct border_pattern_list x) {
    struct border_pattern_list copy = COPY(x);
    return copy;
}
bool border_pattern_list_equal(struct border_pattern_list a, struct border_pattern_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(border_pattern_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int border_pattern_list_compare(struct border_pattern_list a, struct border_pattern_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = border_pattern_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct system_bars_list system_bars_list_clone(struct system_bars_list x) {
    struct system_bars_list copy = COPY(x);
    return copy;
}
bool system_bars_list_equal(struct system_bars_list a, struct system_bars_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(system_bars_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int system_bars_list_compare(struct system_bars_list a, struct system_bars_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = system_bars_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_scroll_policy_list scene_scroll_policy_list_clone(struct scene_scroll_policy_list x) {
    struct scene_scroll_policy_list copy = COPY(x);
    return copy;
}
bool scene_scroll_policy_list_equal(struct scene_scroll_policy_list a, struct scene_scroll_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_scroll_policy_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_scroll_policy_list_compare(struct scene_scroll_policy_list a, struct scene_scroll_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_scroll_policy_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_margins_list view_margins_list_clone(struct view_margins_list x) {
    struct view_margins_list copy = COPY(x);
    return copy;
}
bool view_margins_list_equal(struct view_margins_list a, struct view_margins_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_margins_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int view_margins_list_compare(struct view_margins_list a, struct view_margins_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_margins_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_controller_margins_list scene_controller_margins_list_clone(struct scene_controller_margins_list x) {
    struct scene_controller_margins_list copy = COPY(x);
    return copy;
}
bool scene_controller_margins_list_equal(struct scene_controller_margins_list a, struct scene_controller_margins_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_controller_margins_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_controller_margins_list_compare(struct scene_controller_margins_list a, struct scene_controller_margins_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_controller_margins_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_scroll_position_list scene_scroll_position_list_clone(struct scene_scroll_position_list x) {
    struct scene_scroll_position_list copy = COPY(x);
    return copy;
}
bool scene_scroll_position_list_equal(struct scene_scroll_position_list a, struct scene_scroll_position_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_scroll_position_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_scroll_position_list_compare(struct scene_scroll_position_list a, struct scene_scroll_position_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_scroll_position_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_markdown_runs_list scene_markdown_runs_list_clone(struct scene_markdown_runs_list x) {
    struct scene_markdown_runs_list copy = COPY(x);
    return copy;
}
bool scene_markdown_runs_list_equal(struct scene_markdown_runs_list a, struct scene_markdown_runs_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_markdown_runs_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_markdown_runs_list_compare(struct scene_markdown_runs_list a, struct scene_markdown_runs_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_markdown_runs_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct audio_playback_list audio_playback_list_clone(struct audio_playback_list x) {
    struct audio_playback_list copy = COPY(x);
    return copy;
}
bool audio_playback_list_equal(struct audio_playback_list a, struct audio_playback_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(audio_playback_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int audio_playback_list_compare(struct audio_playback_list a, struct audio_playback_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = audio_playback_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct hatch_list hatch_list_clone(struct hatch_list x) {
    struct hatch_list copy = COPY(x);
    return copy;
}
bool hatch_list_equal(struct hatch_list a, struct hatch_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(hatch_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int hatch_list_compare(struct hatch_list a, struct hatch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = hatch_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct paragraph_links_list paragraph_links_list_clone(struct paragraph_links_list x) {
    struct paragraph_links_list copy = COPY(x);
    return copy;
}
bool paragraph_links_list_equal(struct paragraph_links_list a, struct paragraph_links_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paragraph_links_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int paragraph_links_list_compare(struct paragraph_links_list a, struct paragraph_links_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paragraph_links_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct button_face_list button_face_list_clone(struct button_face_list x) {
    struct button_face_list copy = COPY(x);
    return copy;
}
bool button_face_list_equal(struct button_face_list a, struct button_face_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(button_face_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int button_face_list_compare(struct button_face_list a, struct button_face_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = button_face_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_decorations_list field_decorations_list_clone(struct field_decorations_list x) {
    struct field_decorations_list copy = COPY(x);
    return copy;
}
bool field_decorations_list_equal(struct field_decorations_list a, struct field_decorations_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_decorations_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int field_decorations_list_compare(struct field_decorations_list a, struct field_decorations_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_decorations_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_source_list route_source_list_clone(struct route_source_list x) {
    struct route_source_list copy = COPY(x);
    return copy;
}
bool route_source_list_equal(struct route_source_list a, struct route_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_source_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int route_source_list_compare(struct route_source_list a, struct route_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_source_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct access_actions_list access_actions_list_clone(struct access_actions_list x) {
    struct access_actions_list copy = COPY(x);
    return copy;
}
bool access_actions_list_equal(struct access_actions_list a, struct access_actions_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(access_actions_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int access_actions_list_compare(struct access_actions_list a, struct access_actions_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = access_actions_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct access_details_list access_details_list_clone(struct access_details_list x) {
    struct access_details_list copy = COPY(x);
    return copy;
}
bool access_details_list_equal(struct access_details_list a, struct access_details_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(access_details_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int access_details_list_compare(struct access_details_list a, struct access_details_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = access_details_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct access_set_list access_set_list_clone(struct access_set_list x) {
    struct access_set_list copy = COPY(x);
    return copy;
}
bool access_set_list_equal(struct access_set_list a, struct access_set_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(access_set_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int access_set_list_compare(struct access_set_list a, struct access_set_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = access_set_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct removal_list removal_list_clone(struct removal_list x) {
    struct removal_list copy = COPY(x);
    return copy;
}
bool removal_list_equal(struct removal_list a, struct removal_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(removal_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int removal_list_compare(struct removal_list a, struct removal_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = removal_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct colour_roles_list colour_roles_list_clone(struct colour_roles_list x) {
    struct colour_roles_list copy = COPY(x);
    return copy;
}
bool colour_roles_list_equal(struct colour_roles_list a, struct colour_roles_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(colour_roles_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int colour_roles_list_compare(struct colour_roles_list a, struct colour_roles_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = colour_roles_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct row_template_list row_template_list_clone(struct row_template_list x) {
    struct row_template_list copy = COPY(x);
    return copy;
}
bool row_template_list_equal(struct row_template_list a, struct row_template_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(row_template_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int row_template_list_compare(struct row_template_list a, struct row_template_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = row_template_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct runtime_vector_list runtime_vector_list_clone(struct runtime_vector_list x) {
    struct runtime_vector_list copy = COPY(x);
    return copy;
}
bool runtime_vector_list_equal(struct runtime_vector_list a, struct runtime_vector_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(runtime_vector_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int runtime_vector_list_compare(struct runtime_vector_list a, struct runtime_vector_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = runtime_vector_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct vector_hit_target_list vector_hit_target_list_clone(struct vector_hit_target_list x) {
    struct vector_hit_target_list copy = COPY(x);
    return copy;
}
bool vector_hit_target_list_equal(struct vector_hit_target_list a, struct vector_hit_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(vector_hit_target_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int vector_hit_target_list_compare(struct vector_hit_target_list a, struct vector_hit_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = vector_hit_target_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_text_language_list scene_text_language_list_clone(struct scene_text_language_list x) {
    struct scene_text_language_list copy = COPY(x);
    return copy;
}
bool scene_text_language_list_equal(struct scene_text_language_list a, struct scene_text_language_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_text_language_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_text_language_list_compare(struct scene_text_language_list a, struct scene_text_language_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_text_language_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_clip_list scroll_clip_list_clone(struct scroll_clip_list x) {
    struct scroll_clip_list copy = COPY(x);
    return copy;
}
bool scroll_clip_list_equal(struct scroll_clip_list a, struct scroll_clip_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scroll_clip_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scroll_clip_list_compare(struct scroll_clip_list a, struct scroll_clip_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scroll_clip_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct hover_feedback_list hover_feedback_list_clone(struct hover_feedback_list x) {
    struct hover_feedback_list copy = COPY(x);
    return copy;
}
bool hover_feedback_list_equal(struct hover_feedback_list a, struct hover_feedback_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(hover_feedback_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int hover_feedback_list_compare(struct hover_feedback_list a, struct hover_feedback_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = hover_feedback_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_zoom_list scroll_zoom_list_clone(struct scroll_zoom_list x) {
    struct scroll_zoom_list copy = COPY(x);
    return copy;
}
bool scroll_zoom_list_equal(struct scroll_zoom_list a, struct scroll_zoom_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scroll_zoom_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scroll_zoom_list_compare(struct scroll_zoom_list a, struct scroll_zoom_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scroll_zoom_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct replace_list replace_list_clone(struct replace_list x) {
    struct replace_list copy = COPY(x);
    return copy;
}
bool replace_list_equal(struct replace_list a, struct replace_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(replace_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int replace_list_compare(struct replace_list a, struct replace_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = replace_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_position_list scene_position_list_clone(struct scene_position_list x) {
    struct scene_position_list copy = COPY(x);
    return copy;
}
bool scene_position_list_equal(struct scene_position_list a, struct scene_position_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_position_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_position_list_compare(struct scene_position_list a, struct scene_position_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_position_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_revision scene_revision_clone(const struct scene_revision *x) {
    struct scene_revision copy = *x;
    copy.nodes = scene_node_list_clone(copy.nodes);
    copy.texts = scene_text_list_clone(copy.texts);
    copy.labels = scene_label_list_clone(copy.labels);
    copy.roles = scene_authored_list_clone(copy.roles);
    copy.fonts = scene_font_list_clone(copy.fonts);
    copy.slops = slop_list_clone(copy.slops);
    copy.entries = scene_entry_list_clone(copy.entries);
    copy.sites = scene_site_list_clone(copy.sites);
    copy.paints = scene_paint_list_clone(copy.paints);
    copy.stacking = scene_paint_order_list_clone(copy.stacking);
    copy.colours = text_colour_list_clone(copy.colours);
    copy.clips = clip_rect_list_clone(copy.clips);
    copy.headings = heading_list_clone(copy.headings);
    copy.typography = scene_text_style_list_clone(copy.typography);
#if EXACT_CANVAS_IMAGES
    copy.images = image_source_list_clone(copy.images);
    copy.imagery = image_style_list_clone(copy.imagery);
#endif
#if EXACT_NATIVE
    copy.fields = field_hints_list_clone(copy.fields);
    copy.dialogs = scene_dialog_list_clone(copy.dialogs);
    copy.dialogparts = dialog_part_list_clone(copy.dialogparts);
    copy.invocations = scene_invocation_list_clone(copy.invocations);
    copy.effects = scene_effect_list_clone(copy.effects);
    copy.snapports = snap_port_list_clone(copy.snapports);
    copy.snapareas = snap_area_list_clone(copy.snapareas);
    copy.hrefs = scene_href_list_clone(copy.hrefs);
    copy.gestures = gesture_list_clone(copy.gestures);
    copy.reorders = reorder_list_clone(copy.reorders);
    copy.chrome = chrome_list_clone(copy.chrome);
    copy.chrome_items = chrome_item_list_clone(copy.chrome_items);
    copy.viewports = viewport_fit_list_clone(copy.viewports);
    copy.covered = scene_covered_list_clone(copy.covered);
    copy.videos = video_media_list_clone(copy.videos);
    copy.native_views = native_view_data_list_clone(copy.native_views);
    copy.materials = scene_material_list_clone(copy.materials);
    copy.tab_bars = tab_bar_list_clone(copy.tab_bars);
    copy.tab_bar_accessories = tab_bar_accessory_list_clone(copy.tab_bar_accessories);
    copy.tab_bar_items = tab_bar_item_list_clone(copy.tab_bar_items);
    copy.shadows = scene_box_shadow_list_clone(copy.shadows);
    copy.transforms = transform_list_items_clone(copy.transforms);
    copy.menu_commands = menu_command_list_clone(copy.menu_commands);
    copy.form_controls = form_control_list_clone(copy.form_controls);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    copy.shortcuts = shortcut_list_clone(copy.shortcuts);
#endif
#if EXACT_NATIVE
    copy.context_menus = context_menu_list_clone(copy.context_menus);
#endif
#if EXACT_SCENE_ADMISSION
    copy.titles = document_title_list_clone(copy.titles);
    copy.scopes = scene_colour_scope_list_clone(copy.scopes);
#endif
#if EXACT_VECTORS
    copy.vectors = vector_paint_list_clone(copy.vectors);
#endif
    copy.scroll_extents = scroll_extent_list_clone(copy.scroll_extents);
#if EXACT_TIER2_TEXT
    copy.glyph_lines = glyph_lines_list_clone(copy.glyph_lines);
#endif
#if EXACT_NATIVE
    copy.field_insets = field_insets_list_clone(copy.field_insets);
    copy.webview_sources = web_view_source_list_clone(copy.webview_sources);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    copy.advisory_titles = advisory_title_list_clone(copy.advisory_titles);
#endif
#if EXACT_NATIVE
    copy.pointer_targets = pointer_target_list_clone(copy.pointer_targets);
    copy.drag_offers = scene_drag_offer_list_clone(copy.drag_offers);
    copy.drop_targets = drop_target_list_clone(copy.drop_targets);
    copy.press_cues = press_cue_list_clone(copy.press_cues);
    copy.foreground_blurs = foreground_blur_list_clone(copy.foreground_blurs);
    copy.scroll_edges = scroll_edge_list_clone(copy.scroll_edges);
    copy.refreshes = scene_refresh_list_clone(copy.refreshes);
    copy.press_feedback = press_feedback_list_clone(copy.press_feedback);
    copy.keyframe_anims = keyframe_anim_list_clone(copy.keyframe_anims);
    copy.gradients = linear_gradient_list_clone(copy.gradients);
    copy.text_selections = text_selection_list_clone(copy.text_selections);
    copy.keyboard_hints = keyboard_hints_list_clone(copy.keyboard_hints);
    copy.scroll_placements = scroll_placement_list_clone(copy.scroll_placements);
#endif
    copy.border_patterns = border_pattern_list_clone(copy.border_patterns);
#if EXACT_NATIVE
    copy.system_bars = system_bars_list_clone(copy.system_bars);
    copy.scroll_policies = scene_scroll_policy_list_clone(copy.scroll_policies);
    copy.view_margins = view_margins_list_clone(copy.view_margins);
    copy.controller_margins = scene_controller_margins_list_clone(copy.controller_margins);
    copy.scroll_positions = scene_scroll_position_list_clone(copy.scroll_positions);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    copy.markdown_runs = scene_markdown_runs_list_clone(copy.markdown_runs);
#endif
#if EXACT_AUDIO
    copy.audio_playback = audio_playback_list_clone(copy.audio_playback);
#endif
#if EXACT_HATCHES
    copy.hatches = hatch_list_clone(copy.hatches);
#endif
#if EXACT_NATIVE
    copy.paragraph_links = paragraph_links_list_clone(copy.paragraph_links);
    copy.button_faces = button_face_list_clone(copy.button_faces);
#endif
#if EXACT_FIELD_DECORATIONS
    copy.field_decorations = field_decorations_list_clone(copy.field_decorations);
#endif
#if EXACT_NATIVE
    copy.route_sources = route_source_list_clone(copy.route_sources);
    copy.access_actions = access_actions_list_clone(copy.access_actions);
    copy.access_details = access_details_list_clone(copy.access_details);
#endif
#if EXACT_ACCESS_SETS
    copy.access_sets = access_set_list_clone(copy.access_sets);
#endif
    copy.children = u32_list_clone(copy.children);
    copy.removals = removal_list_clone(copy.removals);
    copy.utf8 = u8_list_clone(copy.utf8);
#if EXACT_SCENE_COLOURS
    copy.colour_roles = colour_roles_list_clone(copy.colour_roles);
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    copy.row_templates = row_template_list_clone(copy.row_templates);
    copy.runtime_vectors = runtime_vector_list_clone(copy.runtime_vectors);
    copy.vector_hit_targets = vector_hit_target_list_clone(copy.vector_hit_targets);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    copy.text_languages = scene_text_language_list_clone(copy.text_languages);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    copy.scroll_clips = scroll_clip_list_clone(copy.scroll_clips);
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    copy.hover_feedback = hover_feedback_list_clone(copy.hover_feedback);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    copy.scroll_zooms = scroll_zoom_list_clone(copy.scroll_zooms);
#endif
    copy.replaces = replace_list_clone(copy.replaces);
#if EXACT_NATIVE
    copy.positions = scene_position_list_clone(copy.positions);
#endif
    return copy;
}
bool scene_revision_equal(const struct scene_revision *a, const struct scene_revision *b) {
    return scene_header_equal(&a->header, &b->header)
        && scene_node_list_equal(a->nodes, b->nodes)
        && scene_text_list_equal(a->texts, b->texts)
        && scene_label_list_equal(a->labels, b->labels)
        && scene_authored_list_equal(a->roles, b->roles)
        && scene_font_list_equal(a->fonts, b->fonts)
        && slop_list_equal(a->slops, b->slops)
        && scene_entry_list_equal(a->entries, b->entries)
        && scene_site_list_equal(a->sites, b->sites)
        && scene_paint_list_equal(a->paints, b->paints)
        && scene_paint_order_list_equal(a->stacking, b->stacking)
        && text_colour_list_equal(a->colours, b->colours)
        && clip_rect_list_equal(a->clips, b->clips)
        && heading_list_equal(a->headings, b->headings)
        && scene_text_style_list_equal(a->typography, b->typography)
#if EXACT_CANVAS_IMAGES
        && image_source_list_equal(a->images, b->images)
        && image_style_list_equal(a->imagery, b->imagery)
#endif
#if EXACT_NATIVE
        && field_hints_list_equal(a->fields, b->fields)
        && scene_dialog_list_equal(a->dialogs, b->dialogs)
        && dialog_part_list_equal(a->dialogparts, b->dialogparts)
        && scene_invocation_list_equal(a->invocations, b->invocations)
        && scene_effect_list_equal(a->effects, b->effects)
        && snap_port_list_equal(a->snapports, b->snapports)
        && snap_area_list_equal(a->snapareas, b->snapareas)
        && scene_href_list_equal(a->hrefs, b->hrefs)
        && gesture_list_equal(a->gestures, b->gestures)
        && reorder_list_equal(a->reorders, b->reorders)
        && chrome_list_equal(a->chrome, b->chrome)
        && chrome_item_list_equal(a->chrome_items, b->chrome_items)
        && viewport_fit_list_equal(a->viewports, b->viewports)
        && scene_covered_list_equal(a->covered, b->covered)
        && video_media_list_equal(a->videos, b->videos)
        && native_view_data_list_equal(a->native_views, b->native_views)
        && scene_material_list_equal(a->materials, b->materials)
        && tab_bar_list_equal(a->tab_bars, b->tab_bars)
        && tab_bar_accessory_list_equal(a->tab_bar_accessories, b->tab_bar_accessories)
        && tab_bar_item_list_equal(a->tab_bar_items, b->tab_bar_items)
        && scene_box_shadow_list_equal(a->shadows, b->shadows)
        && transform_list_items_equal(a->transforms, b->transforms)
        && menu_command_list_equal(a->menu_commands, b->menu_commands)
        && form_control_list_equal(a->form_controls, b->form_controls)
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
        && shortcut_list_equal(a->shortcuts, b->shortcuts)
#endif
#if EXACT_NATIVE
        && context_menu_list_equal(a->context_menus, b->context_menus)
#endif
#if EXACT_SCENE_ADMISSION
        && document_title_list_equal(a->titles, b->titles)
        && scene_colour_scope_list_equal(a->scopes, b->scopes)
#endif
#if EXACT_VECTORS
        && vector_paint_list_equal(a->vectors, b->vectors)
#endif
        && scroll_extent_list_equal(a->scroll_extents, b->scroll_extents)
#if EXACT_TIER2_TEXT
        && glyph_lines_list_equal(a->glyph_lines, b->glyph_lines)
#endif
#if EXACT_NATIVE
        && field_insets_list_equal(a->field_insets, b->field_insets)
        && web_view_source_list_equal(a->webview_sources, b->webview_sources)
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
        && advisory_title_list_equal(a->advisory_titles, b->advisory_titles)
#endif
#if EXACT_NATIVE
        && pointer_target_list_equal(a->pointer_targets, b->pointer_targets)
        && scene_drag_offer_list_equal(a->drag_offers, b->drag_offers)
        && drop_target_list_equal(a->drop_targets, b->drop_targets)
        && press_cue_list_equal(a->press_cues, b->press_cues)
        && foreground_blur_list_equal(a->foreground_blurs, b->foreground_blurs)
        && scroll_edge_list_equal(a->scroll_edges, b->scroll_edges)
        && scene_refresh_list_equal(a->refreshes, b->refreshes)
        && press_feedback_list_equal(a->press_feedback, b->press_feedback)
        && keyframe_anim_list_equal(a->keyframe_anims, b->keyframe_anims)
        && linear_gradient_list_equal(a->gradients, b->gradients)
        && text_selection_list_equal(a->text_selections, b->text_selections)
        && keyboard_hints_list_equal(a->keyboard_hints, b->keyboard_hints)
        && scroll_placement_list_equal(a->scroll_placements, b->scroll_placements)
#endif
        && border_pattern_list_equal(a->border_patterns, b->border_patterns)
#if EXACT_NATIVE
        && system_bars_list_equal(a->system_bars, b->system_bars)
        && scene_scroll_policy_list_equal(a->scroll_policies, b->scroll_policies)
        && view_margins_list_equal(a->view_margins, b->view_margins)
        && scene_controller_margins_list_equal(a->controller_margins, b->controller_margins)
        && scene_scroll_position_list_equal(a->scroll_positions, b->scroll_positions)
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
        && scene_markdown_runs_list_equal(a->markdown_runs, b->markdown_runs)
#endif
#if EXACT_AUDIO
        && audio_playback_list_equal(a->audio_playback, b->audio_playback)
#endif
#if EXACT_HATCHES
        && hatch_list_equal(a->hatches, b->hatches)
#endif
#if EXACT_NATIVE
        && paragraph_links_list_equal(a->paragraph_links, b->paragraph_links)
        && button_face_list_equal(a->button_faces, b->button_faces)
#endif
#if EXACT_FIELD_DECORATIONS
        && field_decorations_list_equal(a->field_decorations, b->field_decorations)
#endif
#if EXACT_NATIVE
        && route_source_list_equal(a->route_sources, b->route_sources)
        && access_actions_list_equal(a->access_actions, b->access_actions)
        && access_details_list_equal(a->access_details, b->access_details)
#endif
#if EXACT_ACCESS_SETS
        && access_set_list_equal(a->access_sets, b->access_sets)
#endif
        && u32_list_equal(a->children, b->children)
        && removal_list_equal(a->removals, b->removals)
        && u8_list_equal(a->utf8, b->utf8)
#if EXACT_SCENE_COLOURS
        && colour_roles_list_equal(a->colour_roles, b->colour_roles)
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
        && row_template_list_equal(a->row_templates, b->row_templates)
        && runtime_vector_list_equal(a->runtime_vectors, b->runtime_vectors)
        && vector_hit_target_list_equal(a->vector_hit_targets, b->vector_hit_targets)
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
        && scene_text_language_list_equal(a->text_languages, b->text_languages)
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
        && scroll_clip_list_equal(a->scroll_clips, b->scroll_clips)
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
        && hover_feedback_list_equal(a->hover_feedback, b->hover_feedback)
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
        && scroll_zoom_list_equal(a->scroll_zooms, b->scroll_zooms)
#endif
        && replace_list_equal(a->replaces, b->replaces)
#if EXACT_NATIVE
        && scene_position_list_equal(a->positions, b->positions)
#endif
        ;
}
int scene_revision_compare(const struct scene_revision *a, const struct scene_revision *b) {
    int order = 0;
    if (!order) order = scene_header_compare(&a->header, &b->header);
    if (!order) order = scene_node_list_compare(a->nodes, b->nodes);
    if (!order) order = scene_text_list_compare(a->texts, b->texts);
    if (!order) order = scene_label_list_compare(a->labels, b->labels);
    if (!order) order = scene_authored_list_compare(a->roles, b->roles);
    if (!order) order = scene_font_list_compare(a->fonts, b->fonts);
    if (!order) order = slop_list_compare(a->slops, b->slops);
    if (!order) order = scene_entry_list_compare(a->entries, b->entries);
    if (!order) order = scene_site_list_compare(a->sites, b->sites);
    if (!order) order = scene_paint_list_compare(a->paints, b->paints);
    if (!order) order = scene_paint_order_list_compare(a->stacking, b->stacking);
    if (!order) order = text_colour_list_compare(a->colours, b->colours);
    if (!order) order = clip_rect_list_compare(a->clips, b->clips);
    if (!order) order = heading_list_compare(a->headings, b->headings);
    if (!order) order = scene_text_style_list_compare(a->typography, b->typography);
#if EXACT_CANVAS_IMAGES
    if (!order) order = image_source_list_compare(a->images, b->images);
    if (!order) order = image_style_list_compare(a->imagery, b->imagery);
#endif
#if EXACT_NATIVE
    if (!order) order = field_hints_list_compare(a->fields, b->fields);
    if (!order) order = scene_dialog_list_compare(a->dialogs, b->dialogs);
    if (!order) order = dialog_part_list_compare(a->dialogparts, b->dialogparts);
    if (!order) order = scene_invocation_list_compare(a->invocations, b->invocations);
    if (!order) order = scene_effect_list_compare(a->effects, b->effects);
    if (!order) order = snap_port_list_compare(a->snapports, b->snapports);
    if (!order) order = snap_area_list_compare(a->snapareas, b->snapareas);
    if (!order) order = scene_href_list_compare(a->hrefs, b->hrefs);
    if (!order) order = gesture_list_compare(a->gestures, b->gestures);
    if (!order) order = reorder_list_compare(a->reorders, b->reorders);
    if (!order) order = chrome_list_compare(a->chrome, b->chrome);
    if (!order) order = chrome_item_list_compare(a->chrome_items, b->chrome_items);
    if (!order) order = viewport_fit_list_compare(a->viewports, b->viewports);
    if (!order) order = scene_covered_list_compare(a->covered, b->covered);
    if (!order) order = video_media_list_compare(a->videos, b->videos);
    if (!order) order = native_view_data_list_compare(a->native_views, b->native_views);
    if (!order) order = scene_material_list_compare(a->materials, b->materials);
    if (!order) order = tab_bar_list_compare(a->tab_bars, b->tab_bars);
    if (!order) order = tab_bar_accessory_list_compare(a->tab_bar_accessories, b->tab_bar_accessories);
    if (!order) order = tab_bar_item_list_compare(a->tab_bar_items, b->tab_bar_items);
    if (!order) order = scene_box_shadow_list_compare(a->shadows, b->shadows);
    if (!order) order = transform_list_items_compare(a->transforms, b->transforms);
    if (!order) order = menu_command_list_compare(a->menu_commands, b->menu_commands);
    if (!order) order = form_control_list_compare(a->form_controls, b->form_controls);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    if (!order) order = shortcut_list_compare(a->shortcuts, b->shortcuts);
#endif
#if EXACT_NATIVE
    if (!order) order = context_menu_list_compare(a->context_menus, b->context_menus);
#endif
#if EXACT_SCENE_ADMISSION
    if (!order) order = document_title_list_compare(a->titles, b->titles);
    if (!order) order = scene_colour_scope_list_compare(a->scopes, b->scopes);
#endif
#if EXACT_VECTORS
    if (!order) order = vector_paint_list_compare(a->vectors, b->vectors);
#endif
    if (!order) order = scroll_extent_list_compare(a->scroll_extents, b->scroll_extents);
#if EXACT_TIER2_TEXT
    if (!order) order = glyph_lines_list_compare(a->glyph_lines, b->glyph_lines);
#endif
#if EXACT_NATIVE
    if (!order) order = field_insets_list_compare(a->field_insets, b->field_insets);
    if (!order) order = web_view_source_list_compare(a->webview_sources, b->webview_sources);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    if (!order) order = advisory_title_list_compare(a->advisory_titles, b->advisory_titles);
#endif
#if EXACT_NATIVE
    if (!order) order = pointer_target_list_compare(a->pointer_targets, b->pointer_targets);
    if (!order) order = scene_drag_offer_list_compare(a->drag_offers, b->drag_offers);
    if (!order) order = drop_target_list_compare(a->drop_targets, b->drop_targets);
    if (!order) order = press_cue_list_compare(a->press_cues, b->press_cues);
    if (!order) order = foreground_blur_list_compare(a->foreground_blurs, b->foreground_blurs);
    if (!order) order = scroll_edge_list_compare(a->scroll_edges, b->scroll_edges);
    if (!order) order = scene_refresh_list_compare(a->refreshes, b->refreshes);
    if (!order) order = press_feedback_list_compare(a->press_feedback, b->press_feedback);
    if (!order) order = keyframe_anim_list_compare(a->keyframe_anims, b->keyframe_anims);
    if (!order) order = linear_gradient_list_compare(a->gradients, b->gradients);
    if (!order) order = text_selection_list_compare(a->text_selections, b->text_selections);
    if (!order) order = keyboard_hints_list_compare(a->keyboard_hints, b->keyboard_hints);
    if (!order) order = scroll_placement_list_compare(a->scroll_placements, b->scroll_placements);
#endif
    if (!order) order = border_pattern_list_compare(a->border_patterns, b->border_patterns);
#if EXACT_NATIVE
    if (!order) order = system_bars_list_compare(a->system_bars, b->system_bars);
    if (!order) order = scene_scroll_policy_list_compare(a->scroll_policies, b->scroll_policies);
    if (!order) order = view_margins_list_compare(a->view_margins, b->view_margins);
    if (!order) order = scene_controller_margins_list_compare(a->controller_margins, b->controller_margins);
    if (!order) order = scene_scroll_position_list_compare(a->scroll_positions, b->scroll_positions);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    if (!order) order = scene_markdown_runs_list_compare(a->markdown_runs, b->markdown_runs);
#endif
#if EXACT_AUDIO
    if (!order) order = audio_playback_list_compare(a->audio_playback, b->audio_playback);
#endif
#if EXACT_HATCHES
    if (!order) order = hatch_list_compare(a->hatches, b->hatches);
#endif
#if EXACT_NATIVE
    if (!order) order = paragraph_links_list_compare(a->paragraph_links, b->paragraph_links);
    if (!order) order = button_face_list_compare(a->button_faces, b->button_faces);
#endif
#if EXACT_FIELD_DECORATIONS
    if (!order) order = field_decorations_list_compare(a->field_decorations, b->field_decorations);
#endif
#if EXACT_NATIVE
    if (!order) order = route_source_list_compare(a->route_sources, b->route_sources);
    if (!order) order = access_actions_list_compare(a->access_actions, b->access_actions);
    if (!order) order = access_details_list_compare(a->access_details, b->access_details);
#endif
#if EXACT_ACCESS_SETS
    if (!order) order = access_set_list_compare(a->access_sets, b->access_sets);
#endif
    if (!order) order = u32_list_compare(a->children, b->children);
    if (!order) order = removal_list_compare(a->removals, b->removals);
    if (!order) order = u8_list_compare(a->utf8, b->utf8);
#if EXACT_SCENE_COLOURS
    if (!order) order = colour_roles_list_compare(a->colour_roles, b->colour_roles);
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    if (!order) order = row_template_list_compare(a->row_templates, b->row_templates);
    if (!order) order = runtime_vector_list_compare(a->runtime_vectors, b->runtime_vectors);
    if (!order) order = vector_hit_target_list_compare(a->vector_hit_targets, b->vector_hit_targets);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    if (!order) order = scene_text_language_list_compare(a->text_languages, b->text_languages);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    if (!order) order = scroll_clip_list_compare(a->scroll_clips, b->scroll_clips);
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    if (!order) order = hover_feedback_list_compare(a->hover_feedback, b->hover_feedback);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    if (!order) order = scroll_zoom_list_compare(a->scroll_zooms, b->scroll_zooms);
#endif
    if (!order) order = replace_list_compare(a->replaces, b->replaces);
#if EXACT_NATIVE
    if (!order) order = scene_position_list_compare(a->positions, b->positions);
#endif
    return order;
}
struct u64_scene_text_slice_pair_map u64_scene_text_slice_pair_map_clone(struct u64_scene_text_slice_pair_map x) {
    struct u64_scene_text_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_text_slice_pair_map_equal(struct u64_scene_text_slice_pair_map a, struct u64_scene_text_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_text_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_text_slice_pair_map_compare(struct u64_scene_text_slice_pair_map a, struct u64_scene_text_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_text_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_label_slice_pair_map u64_scene_label_slice_pair_map_clone(struct u64_scene_label_slice_pair_map x) {
    struct u64_scene_label_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_label_slice_pair_map_equal(struct u64_scene_label_slice_pair_map a, struct u64_scene_label_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_label_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_label_slice_pair_map_compare(struct u64_scene_label_slice_pair_map a, struct u64_scene_label_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_label_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_authored_slice_pair_map u64_scene_authored_slice_pair_map_clone(struct u64_scene_authored_slice_pair_map x) {
    struct u64_scene_authored_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_authored_slice_pair_map_equal(struct u64_scene_authored_slice_pair_map a, struct u64_scene_authored_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_authored_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_authored_slice_pair_map_compare(struct u64_scene_authored_slice_pair_map a, struct u64_scene_authored_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_authored_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_font_slice_pair_map u64_scene_font_slice_pair_map_clone(struct u64_scene_font_slice_pair_map x) {
    struct u64_scene_font_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_font_slice_pair_map_equal(struct u64_scene_font_slice_pair_map a, struct u64_scene_font_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_font_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_font_slice_pair_map_compare(struct u64_scene_font_slice_pair_map a, struct u64_scene_font_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_font_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_slop_slice_pair_map u64_slop_slice_pair_map_clone(struct u64_slop_slice_pair_map x) {
    struct u64_slop_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_slop_slice_pair_map_equal(struct u64_slop_slice_pair_map a, struct u64_slop_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && slop_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_slop_slice_pair_map_compare(struct u64_slop_slice_pair_map a, struct u64_slop_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = slop_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_entry_slice_pair_map u64_scene_entry_slice_pair_map_clone(struct u64_scene_entry_slice_pair_map x) {
    struct u64_scene_entry_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_entry_slice_pair_map_equal(struct u64_scene_entry_slice_pair_map a, struct u64_scene_entry_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_entry_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_entry_slice_pair_map_compare(struct u64_scene_entry_slice_pair_map a, struct u64_scene_entry_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_entry_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_site_slice_pair_map u64_scene_site_slice_pair_map_clone(struct u64_scene_site_slice_pair_map x) {
    struct u64_scene_site_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_site_slice_pair_map_equal(struct u64_scene_site_slice_pair_map a, struct u64_scene_site_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_site_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_site_slice_pair_map_compare(struct u64_scene_site_slice_pair_map a, struct u64_scene_site_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_site_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_paint_slice_pair_map u64_scene_paint_slice_pair_map_clone(struct u64_scene_paint_slice_pair_map x) {
    struct u64_scene_paint_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_paint_slice_pair_map_equal(struct u64_scene_paint_slice_pair_map a, struct u64_scene_paint_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_paint_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_paint_slice_pair_map_compare(struct u64_scene_paint_slice_pair_map a, struct u64_scene_paint_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_paint_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_paint_order_slice_pair_map u64_scene_paint_order_slice_pair_map_clone(struct u64_scene_paint_order_slice_pair_map x) {
    struct u64_scene_paint_order_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_paint_order_slice_pair_map_equal(struct u64_scene_paint_order_slice_pair_map a, struct u64_scene_paint_order_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_paint_order_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_paint_order_slice_pair_map_compare(struct u64_scene_paint_order_slice_pair_map a, struct u64_scene_paint_order_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_paint_order_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_text_colour_slice_pair_map u64_text_colour_slice_pair_map_clone(struct u64_text_colour_slice_pair_map x) {
    struct u64_text_colour_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_text_colour_slice_pair_map_equal(struct u64_text_colour_slice_pair_map a, struct u64_text_colour_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && text_colour_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_text_colour_slice_pair_map_compare(struct u64_text_colour_slice_pair_map a, struct u64_text_colour_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = text_colour_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_clip_rect_slice_pair_map u64_clip_rect_slice_pair_map_clone(struct u64_clip_rect_slice_pair_map x) {
    struct u64_clip_rect_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_clip_rect_slice_pair_map_equal(struct u64_clip_rect_slice_pair_map a, struct u64_clip_rect_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && clip_rect_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_clip_rect_slice_pair_map_compare(struct u64_clip_rect_slice_pair_map a, struct u64_clip_rect_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = clip_rect_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_heading_slice_pair_map u64_heading_slice_pair_map_clone(struct u64_heading_slice_pair_map x) {
    struct u64_heading_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_heading_slice_pair_map_equal(struct u64_heading_slice_pair_map a, struct u64_heading_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && heading_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_heading_slice_pair_map_compare(struct u64_heading_slice_pair_map a, struct u64_heading_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = heading_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_text_style_slice_pair_map u64_scene_text_style_slice_pair_map_clone(struct u64_scene_text_style_slice_pair_map x) {
    struct u64_scene_text_style_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_text_style_slice_pair_map_equal(struct u64_scene_text_style_slice_pair_map a, struct u64_scene_text_style_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_text_style_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_text_style_slice_pair_map_compare(struct u64_scene_text_style_slice_pair_map a, struct u64_scene_text_style_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_text_style_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_image_source_slice_pair_map u64_image_source_slice_pair_map_clone(struct u64_image_source_slice_pair_map x) {
    struct u64_image_source_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_image_source_slice_pair_map_equal(struct u64_image_source_slice_pair_map a, struct u64_image_source_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && image_source_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_image_source_slice_pair_map_compare(struct u64_image_source_slice_pair_map a, struct u64_image_source_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = image_source_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_image_style_slice_pair_map u64_image_style_slice_pair_map_clone(struct u64_image_style_slice_pair_map x) {
    struct u64_image_style_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_image_style_slice_pair_map_equal(struct u64_image_style_slice_pair_map a, struct u64_image_style_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && image_style_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_image_style_slice_pair_map_compare(struct u64_image_style_slice_pair_map a, struct u64_image_style_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = image_style_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_field_hints_slice_pair_map u64_field_hints_slice_pair_map_clone(struct u64_field_hints_slice_pair_map x) {
    struct u64_field_hints_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_field_hints_slice_pair_map_equal(struct u64_field_hints_slice_pair_map a, struct u64_field_hints_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && field_hints_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_field_hints_slice_pair_map_compare(struct u64_field_hints_slice_pair_map a, struct u64_field_hints_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = field_hints_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_dialog_slice_pair_map u64_scene_dialog_slice_pair_map_clone(struct u64_scene_dialog_slice_pair_map x) {
    struct u64_scene_dialog_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_dialog_slice_pair_map_equal(struct u64_scene_dialog_slice_pair_map a, struct u64_scene_dialog_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_dialog_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_dialog_slice_pair_map_compare(struct u64_scene_dialog_slice_pair_map a, struct u64_scene_dialog_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_dialog_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_dialog_part_slice_pair_map u64_dialog_part_slice_pair_map_clone(struct u64_dialog_part_slice_pair_map x) {
    struct u64_dialog_part_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_dialog_part_slice_pair_map_equal(struct u64_dialog_part_slice_pair_map a, struct u64_dialog_part_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && dialog_part_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_dialog_part_slice_pair_map_compare(struct u64_dialog_part_slice_pair_map a, struct u64_dialog_part_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = dialog_part_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_invocation_slice_pair_map u64_scene_invocation_slice_pair_map_clone(struct u64_scene_invocation_slice_pair_map x) {
    struct u64_scene_invocation_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_invocation_slice_pair_map_equal(struct u64_scene_invocation_slice_pair_map a, struct u64_scene_invocation_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_invocation_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_invocation_slice_pair_map_compare(struct u64_scene_invocation_slice_pair_map a, struct u64_scene_invocation_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_invocation_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_effect_slice_pair_map u64_scene_effect_slice_pair_map_clone(struct u64_scene_effect_slice_pair_map x) {
    struct u64_scene_effect_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_effect_slice_pair_map_equal(struct u64_scene_effect_slice_pair_map a, struct u64_scene_effect_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_effect_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_effect_slice_pair_map_compare(struct u64_scene_effect_slice_pair_map a, struct u64_scene_effect_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_effect_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_snap_port_slice_pair_map u64_snap_port_slice_pair_map_clone(struct u64_snap_port_slice_pair_map x) {
    struct u64_snap_port_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_snap_port_slice_pair_map_equal(struct u64_snap_port_slice_pair_map a, struct u64_snap_port_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && snap_port_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_snap_port_slice_pair_map_compare(struct u64_snap_port_slice_pair_map a, struct u64_snap_port_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = snap_port_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_snap_area_slice_pair_map u64_snap_area_slice_pair_map_clone(struct u64_snap_area_slice_pair_map x) {
    struct u64_snap_area_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_snap_area_slice_pair_map_equal(struct u64_snap_area_slice_pair_map a, struct u64_snap_area_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && snap_area_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_snap_area_slice_pair_map_compare(struct u64_snap_area_slice_pair_map a, struct u64_snap_area_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = snap_area_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_href_slice_pair_map u64_scene_href_slice_pair_map_clone(struct u64_scene_href_slice_pair_map x) {
    struct u64_scene_href_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_href_slice_pair_map_equal(struct u64_scene_href_slice_pair_map a, struct u64_scene_href_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_href_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_href_slice_pair_map_compare(struct u64_scene_href_slice_pair_map a, struct u64_scene_href_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_href_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_gesture_slice_pair_map u64_gesture_slice_pair_map_clone(struct u64_gesture_slice_pair_map x) {
    struct u64_gesture_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_gesture_slice_pair_map_equal(struct u64_gesture_slice_pair_map a, struct u64_gesture_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && gesture_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_gesture_slice_pair_map_compare(struct u64_gesture_slice_pair_map a, struct u64_gesture_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = gesture_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_reorder_slice_pair_map u64_reorder_slice_pair_map_clone(struct u64_reorder_slice_pair_map x) {
    struct u64_reorder_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_reorder_slice_pair_map_equal(struct u64_reorder_slice_pair_map a, struct u64_reorder_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && reorder_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_reorder_slice_pair_map_compare(struct u64_reorder_slice_pair_map a, struct u64_reorder_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = reorder_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_chrome_slice_pair_map u64_chrome_slice_pair_map_clone(struct u64_chrome_slice_pair_map x) {
    struct u64_chrome_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_chrome_slice_pair_map_equal(struct u64_chrome_slice_pair_map a, struct u64_chrome_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && chrome_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_chrome_slice_pair_map_compare(struct u64_chrome_slice_pair_map a, struct u64_chrome_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = chrome_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_chrome_item_slice_pair_map u64_chrome_item_slice_pair_map_clone(struct u64_chrome_item_slice_pair_map x) {
    struct u64_chrome_item_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_chrome_item_slice_pair_map_equal(struct u64_chrome_item_slice_pair_map a, struct u64_chrome_item_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && chrome_item_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_chrome_item_slice_pair_map_compare(struct u64_chrome_item_slice_pair_map a, struct u64_chrome_item_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = chrome_item_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_viewport_fit_slice_pair_map u64_viewport_fit_slice_pair_map_clone(struct u64_viewport_fit_slice_pair_map x) {
    struct u64_viewport_fit_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_viewport_fit_slice_pair_map_equal(struct u64_viewport_fit_slice_pair_map a, struct u64_viewport_fit_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && viewport_fit_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_viewport_fit_slice_pair_map_compare(struct u64_viewport_fit_slice_pair_map a, struct u64_viewport_fit_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = viewport_fit_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_covered_slice_pair_map u64_scene_covered_slice_pair_map_clone(struct u64_scene_covered_slice_pair_map x) {
    struct u64_scene_covered_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_covered_slice_pair_map_equal(struct u64_scene_covered_slice_pair_map a, struct u64_scene_covered_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_covered_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_scene_covered_slice_pair_map_compare(struct u64_scene_covered_slice_pair_map a, struct u64_scene_covered_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_covered_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_video_media_slice_pair_map u64_video_media_slice_pair_map_clone(struct u64_video_media_slice_pair_map x) {
    struct u64_video_media_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_video_media_slice_pair_map_equal(struct u64_video_media_slice_pair_map a, struct u64_video_media_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && video_media_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_video_media_slice_pair_map_compare(struct u64_video_media_slice_pair_map a, struct u64_video_media_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = video_media_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_native_view_data_slice_pair_map u64_native_view_data_slice_pair_map_clone(struct u64_native_view_data_slice_pair_map x) {
    struct u64_native_view_data_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_native_view_data_slice_pair_map_equal(struct u64_native_view_data_slice_pair_map a, struct u64_native_view_data_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && native_view_data_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_native_view_data_slice_pair_map_compare(struct u64_native_view_data_slice_pair_map a, struct u64_native_view_data_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = native_view_data_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_material_slice_pair_map u64_scene_material_slice_pair_map_clone(struct u64_scene_material_slice_pair_map x) {
    struct u64_scene_material_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_material_slice_pair_map_equal(struct u64_scene_material_slice_pair_map a, struct u64_scene_material_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_material_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_material_slice_pair_map_compare(struct u64_scene_material_slice_pair_map a, struct u64_scene_material_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_material_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_tab_bar_slice_pair_map u64_tab_bar_slice_pair_map_clone(struct u64_tab_bar_slice_pair_map x) {
    struct u64_tab_bar_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_tab_bar_slice_pair_map_equal(struct u64_tab_bar_slice_pair_map a, struct u64_tab_bar_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && tab_bar_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_tab_bar_slice_pair_map_compare(struct u64_tab_bar_slice_pair_map a, struct u64_tab_bar_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = tab_bar_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_tab_bar_accessory_slice_pair_map u64_tab_bar_accessory_slice_pair_map_clone(struct u64_tab_bar_accessory_slice_pair_map x) {
    struct u64_tab_bar_accessory_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_tab_bar_accessory_slice_pair_map_equal(struct u64_tab_bar_accessory_slice_pair_map a, struct u64_tab_bar_accessory_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && tab_bar_accessory_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_tab_bar_accessory_slice_pair_map_compare(struct u64_tab_bar_accessory_slice_pair_map a, struct u64_tab_bar_accessory_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = tab_bar_accessory_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_tab_bar_item_slice_pair_map u64_tab_bar_item_slice_pair_map_clone(struct u64_tab_bar_item_slice_pair_map x) {
    struct u64_tab_bar_item_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_tab_bar_item_slice_pair_map_equal(struct u64_tab_bar_item_slice_pair_map a, struct u64_tab_bar_item_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && tab_bar_item_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_tab_bar_item_slice_pair_map_compare(struct u64_tab_bar_item_slice_pair_map a, struct u64_tab_bar_item_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = tab_bar_item_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_box_shadow_slice_pair_map u64_scene_box_shadow_slice_pair_map_clone(struct u64_scene_box_shadow_slice_pair_map x) {
    struct u64_scene_box_shadow_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_box_shadow_slice_pair_map_equal(struct u64_scene_box_shadow_slice_pair_map a, struct u64_scene_box_shadow_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_box_shadow_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_scene_box_shadow_slice_pair_map_compare(struct u64_scene_box_shadow_slice_pair_map a, struct u64_scene_box_shadow_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_box_shadow_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_transform_slice_pair_map u64_transform_slice_pair_map_clone(struct u64_transform_slice_pair_map x) {
    struct u64_transform_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_transform_slice_pair_map_equal(struct u64_transform_slice_pair_map a, struct u64_transform_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && transform_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_transform_slice_pair_map_compare(struct u64_transform_slice_pair_map a, struct u64_transform_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = transform_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_menu_command_slice_pair_map u64_menu_command_slice_pair_map_clone(struct u64_menu_command_slice_pair_map x) {
    struct u64_menu_command_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_menu_command_slice_pair_map_equal(struct u64_menu_command_slice_pair_map a, struct u64_menu_command_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && menu_command_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_menu_command_slice_pair_map_compare(struct u64_menu_command_slice_pair_map a, struct u64_menu_command_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = menu_command_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_form_control_slice_pair_map u64_form_control_slice_pair_map_clone(struct u64_form_control_slice_pair_map x) {
    struct u64_form_control_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_form_control_slice_pair_map_equal(struct u64_form_control_slice_pair_map a, struct u64_form_control_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && form_control_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_form_control_slice_pair_map_compare(struct u64_form_control_slice_pair_map a, struct u64_form_control_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = form_control_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_shortcut_slice_pair_map u64_shortcut_slice_pair_map_clone(struct u64_shortcut_slice_pair_map x) {
    struct u64_shortcut_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_shortcut_slice_pair_map_equal(struct u64_shortcut_slice_pair_map a, struct u64_shortcut_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && shortcut_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_shortcut_slice_pair_map_compare(struct u64_shortcut_slice_pair_map a, struct u64_shortcut_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = shortcut_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_context_menu_slice_pair_map u64_context_menu_slice_pair_map_clone(struct u64_context_menu_slice_pair_map x) {
    struct u64_context_menu_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_context_menu_slice_pair_map_equal(struct u64_context_menu_slice_pair_map a, struct u64_context_menu_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && context_menu_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_context_menu_slice_pair_map_compare(struct u64_context_menu_slice_pair_map a, struct u64_context_menu_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = context_menu_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_document_title_slice_pair_map u64_document_title_slice_pair_map_clone(struct u64_document_title_slice_pair_map x) {
    struct u64_document_title_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_document_title_slice_pair_map_equal(struct u64_document_title_slice_pair_map a, struct u64_document_title_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && document_title_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_document_title_slice_pair_map_compare(struct u64_document_title_slice_pair_map a, struct u64_document_title_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = document_title_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_colour_scope_slice_pair_map u64_scene_colour_scope_slice_pair_map_clone(struct u64_scene_colour_scope_slice_pair_map x) {
    struct u64_scene_colour_scope_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_colour_scope_slice_pair_map_equal(struct u64_scene_colour_scope_slice_pair_map a, struct u64_scene_colour_scope_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_colour_scope_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_colour_scope_slice_pair_map_compare(struct u64_scene_colour_scope_slice_pair_map a, struct u64_scene_colour_scope_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_colour_scope_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_vector_paint_slice_pair_map u64_vector_paint_slice_pair_map_clone(struct u64_vector_paint_slice_pair_map x) {
    struct u64_vector_paint_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_vector_paint_slice_pair_map_equal(struct u64_vector_paint_slice_pair_map a, struct u64_vector_paint_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && vector_paint_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_vector_paint_slice_pair_map_compare(struct u64_vector_paint_slice_pair_map a, struct u64_vector_paint_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = vector_paint_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scroll_extent_slice_pair_map u64_scroll_extent_slice_pair_map_clone(struct u64_scroll_extent_slice_pair_map x) {
    struct u64_scroll_extent_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scroll_extent_slice_pair_map_equal(struct u64_scroll_extent_slice_pair_map a, struct u64_scroll_extent_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scroll_extent_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scroll_extent_slice_pair_map_compare(struct u64_scroll_extent_slice_pair_map a, struct u64_scroll_extent_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scroll_extent_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_glyph_lines_slice_pair_map u64_glyph_lines_slice_pair_map_clone(struct u64_glyph_lines_slice_pair_map x) {
    struct u64_glyph_lines_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_glyph_lines_slice_pair_map_equal(struct u64_glyph_lines_slice_pair_map a, struct u64_glyph_lines_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && glyph_lines_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_glyph_lines_slice_pair_map_compare(struct u64_glyph_lines_slice_pair_map a, struct u64_glyph_lines_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = glyph_lines_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_field_insets_slice_pair_map u64_field_insets_slice_pair_map_clone(struct u64_field_insets_slice_pair_map x) {
    struct u64_field_insets_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_field_insets_slice_pair_map_equal(struct u64_field_insets_slice_pair_map a, struct u64_field_insets_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && field_insets_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_field_insets_slice_pair_map_compare(struct u64_field_insets_slice_pair_map a, struct u64_field_insets_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = field_insets_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_web_view_source_slice_pair_map u64_web_view_source_slice_pair_map_clone(struct u64_web_view_source_slice_pair_map x) {
    struct u64_web_view_source_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_web_view_source_slice_pair_map_equal(struct u64_web_view_source_slice_pair_map a, struct u64_web_view_source_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && web_view_source_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_web_view_source_slice_pair_map_compare(struct u64_web_view_source_slice_pair_map a, struct u64_web_view_source_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = web_view_source_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_advisory_title_slice_pair_map u64_advisory_title_slice_pair_map_clone(struct u64_advisory_title_slice_pair_map x) {
    struct u64_advisory_title_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_advisory_title_slice_pair_map_equal(struct u64_advisory_title_slice_pair_map a, struct u64_advisory_title_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && advisory_title_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_advisory_title_slice_pair_map_compare(struct u64_advisory_title_slice_pair_map a, struct u64_advisory_title_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = advisory_title_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_pointer_target_slice_pair_map u64_pointer_target_slice_pair_map_clone(struct u64_pointer_target_slice_pair_map x) {
    struct u64_pointer_target_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_pointer_target_slice_pair_map_equal(struct u64_pointer_target_slice_pair_map a, struct u64_pointer_target_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && pointer_target_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_pointer_target_slice_pair_map_compare(struct u64_pointer_target_slice_pair_map a, struct u64_pointer_target_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = pointer_target_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_drag_offer_slice_pair_map u64_scene_drag_offer_slice_pair_map_clone(struct u64_scene_drag_offer_slice_pair_map x) {
    struct u64_scene_drag_offer_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_drag_offer_slice_pair_map_equal(struct u64_scene_drag_offer_slice_pair_map a, struct u64_scene_drag_offer_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_drag_offer_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_drag_offer_slice_pair_map_compare(struct u64_scene_drag_offer_slice_pair_map a, struct u64_scene_drag_offer_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_drag_offer_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_drop_target_slice_pair_map u64_drop_target_slice_pair_map_clone(struct u64_drop_target_slice_pair_map x) {
    struct u64_drop_target_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_drop_target_slice_pair_map_equal(struct u64_drop_target_slice_pair_map a, struct u64_drop_target_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && drop_target_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_drop_target_slice_pair_map_compare(struct u64_drop_target_slice_pair_map a, struct u64_drop_target_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = drop_target_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_press_cue_slice_pair_map u64_press_cue_slice_pair_map_clone(struct u64_press_cue_slice_pair_map x) {
    struct u64_press_cue_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_press_cue_slice_pair_map_equal(struct u64_press_cue_slice_pair_map a, struct u64_press_cue_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && press_cue_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_press_cue_slice_pair_map_compare(struct u64_press_cue_slice_pair_map a, struct u64_press_cue_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = press_cue_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_foreground_blur_slice_pair_map u64_foreground_blur_slice_pair_map_clone(struct u64_foreground_blur_slice_pair_map x) {
    struct u64_foreground_blur_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_foreground_blur_slice_pair_map_equal(struct u64_foreground_blur_slice_pair_map a, struct u64_foreground_blur_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && foreground_blur_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_foreground_blur_slice_pair_map_compare(struct u64_foreground_blur_slice_pair_map a, struct u64_foreground_blur_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = foreground_blur_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scroll_edge_slice_pair_map u64_scroll_edge_slice_pair_map_clone(struct u64_scroll_edge_slice_pair_map x) {
    struct u64_scroll_edge_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scroll_edge_slice_pair_map_equal(struct u64_scroll_edge_slice_pair_map a, struct u64_scroll_edge_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scroll_edge_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scroll_edge_slice_pair_map_compare(struct u64_scroll_edge_slice_pair_map a, struct u64_scroll_edge_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scroll_edge_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_refresh_slice_pair_map u64_scene_refresh_slice_pair_map_clone(struct u64_scene_refresh_slice_pair_map x) {
    struct u64_scene_refresh_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_refresh_slice_pair_map_equal(struct u64_scene_refresh_slice_pair_map a, struct u64_scene_refresh_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_refresh_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_refresh_slice_pair_map_compare(struct u64_scene_refresh_slice_pair_map a, struct u64_scene_refresh_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_refresh_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_press_feedback_slice_pair_map u64_press_feedback_slice_pair_map_clone(struct u64_press_feedback_slice_pair_map x) {
    struct u64_press_feedback_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_press_feedback_slice_pair_map_equal(struct u64_press_feedback_slice_pair_map a, struct u64_press_feedback_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && press_feedback_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_press_feedback_slice_pair_map_compare(struct u64_press_feedback_slice_pair_map a, struct u64_press_feedback_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = press_feedback_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_keyframe_anim_slice_pair_map u64_keyframe_anim_slice_pair_map_clone(struct u64_keyframe_anim_slice_pair_map x) {
    struct u64_keyframe_anim_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_keyframe_anim_slice_pair_map_equal(struct u64_keyframe_anim_slice_pair_map a, struct u64_keyframe_anim_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && keyframe_anim_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_keyframe_anim_slice_pair_map_compare(struct u64_keyframe_anim_slice_pair_map a, struct u64_keyframe_anim_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = keyframe_anim_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_linear_gradient_slice_pair_map u64_linear_gradient_slice_pair_map_clone(struct u64_linear_gradient_slice_pair_map x) {
    struct u64_linear_gradient_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_linear_gradient_slice_pair_map_equal(struct u64_linear_gradient_slice_pair_map a, struct u64_linear_gradient_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && linear_gradient_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_linear_gradient_slice_pair_map_compare(struct u64_linear_gradient_slice_pair_map a, struct u64_linear_gradient_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = linear_gradient_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_text_selection_slice_pair_map u64_text_selection_slice_pair_map_clone(struct u64_text_selection_slice_pair_map x) {
    struct u64_text_selection_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_text_selection_slice_pair_map_equal(struct u64_text_selection_slice_pair_map a, struct u64_text_selection_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && text_selection_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_text_selection_slice_pair_map_compare(struct u64_text_selection_slice_pair_map a, struct u64_text_selection_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = text_selection_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_keyboard_hints_slice_pair_map u64_keyboard_hints_slice_pair_map_clone(struct u64_keyboard_hints_slice_pair_map x) {
    struct u64_keyboard_hints_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_keyboard_hints_slice_pair_map_equal(struct u64_keyboard_hints_slice_pair_map a, struct u64_keyboard_hints_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && keyboard_hints_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_keyboard_hints_slice_pair_map_compare(struct u64_keyboard_hints_slice_pair_map a, struct u64_keyboard_hints_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = keyboard_hints_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scroll_placement_slice_pair_map u64_scroll_placement_slice_pair_map_clone(struct u64_scroll_placement_slice_pair_map x) {
    struct u64_scroll_placement_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scroll_placement_slice_pair_map_equal(struct u64_scroll_placement_slice_pair_map a, struct u64_scroll_placement_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scroll_placement_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scroll_placement_slice_pair_map_compare(struct u64_scroll_placement_slice_pair_map a, struct u64_scroll_placement_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scroll_placement_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_border_pattern_slice_pair_map u64_border_pattern_slice_pair_map_clone(struct u64_border_pattern_slice_pair_map x) {
    struct u64_border_pattern_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_border_pattern_slice_pair_map_equal(struct u64_border_pattern_slice_pair_map a, struct u64_border_pattern_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && border_pattern_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_border_pattern_slice_pair_map_compare(struct u64_border_pattern_slice_pair_map a, struct u64_border_pattern_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = border_pattern_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_system_bars_slice_pair_map u64_system_bars_slice_pair_map_clone(struct u64_system_bars_slice_pair_map x) {
    struct u64_system_bars_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_system_bars_slice_pair_map_equal(struct u64_system_bars_slice_pair_map a, struct u64_system_bars_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && system_bars_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_system_bars_slice_pair_map_compare(struct u64_system_bars_slice_pair_map a, struct u64_system_bars_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = system_bars_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_scroll_policy_slice_pair_map u64_scene_scroll_policy_slice_pair_map_clone(struct u64_scene_scroll_policy_slice_pair_map x) {
    struct u64_scene_scroll_policy_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_scroll_policy_slice_pair_map_equal(struct u64_scene_scroll_policy_slice_pair_map a, struct u64_scene_scroll_policy_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_scroll_policy_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_scroll_policy_slice_pair_map_compare(struct u64_scene_scroll_policy_slice_pair_map a, struct u64_scene_scroll_policy_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_scroll_policy_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_view_margins_slice_pair_map u64_view_margins_slice_pair_map_clone(struct u64_view_margins_slice_pair_map x) {
    struct u64_view_margins_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_view_margins_slice_pair_map_equal(struct u64_view_margins_slice_pair_map a, struct u64_view_margins_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && view_margins_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_view_margins_slice_pair_map_compare(struct u64_view_margins_slice_pair_map a, struct u64_view_margins_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = view_margins_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_controller_margins_slice_pair_map u64_scene_controller_margins_slice_pair_map_clone(struct u64_scene_controller_margins_slice_pair_map x) {
    struct u64_scene_controller_margins_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_controller_margins_slice_pair_map_equal(struct u64_scene_controller_margins_slice_pair_map a, struct u64_scene_controller_margins_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_controller_margins_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_controller_margins_slice_pair_map_compare(struct u64_scene_controller_margins_slice_pair_map a, struct u64_scene_controller_margins_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_controller_margins_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_scroll_position_slice_pair_map u64_scene_scroll_position_slice_pair_map_clone(struct u64_scene_scroll_position_slice_pair_map x) {
    struct u64_scene_scroll_position_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_scroll_position_slice_pair_map_equal(struct u64_scene_scroll_position_slice_pair_map a, struct u64_scene_scroll_position_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_scroll_position_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_scroll_position_slice_pair_map_compare(struct u64_scene_scroll_position_slice_pair_map a, struct u64_scene_scroll_position_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_scroll_position_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_scene_markdown_runs_slice_pair_map u64_scene_markdown_runs_slice_pair_map_clone(struct u64_scene_markdown_runs_slice_pair_map x) {
    struct u64_scene_markdown_runs_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_scene_markdown_runs_slice_pair_map_equal(struct u64_scene_markdown_runs_slice_pair_map a, struct u64_scene_markdown_runs_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_markdown_runs_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_scene_markdown_runs_slice_pair_map_compare(struct u64_scene_markdown_runs_slice_pair_map a, struct u64_scene_markdown_runs_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_markdown_runs_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_audio_playback_slice_pair_map u64_audio_playback_slice_pair_map_clone(struct u64_audio_playback_slice_pair_map x) {
    struct u64_audio_playback_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_audio_playback_slice_pair_map_equal(struct u64_audio_playback_slice_pair_map a, struct u64_audio_playback_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && audio_playback_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_audio_playback_slice_pair_map_compare(struct u64_audio_playback_slice_pair_map a, struct u64_audio_playback_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = audio_playback_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_hatch_slice_pair_map u64_hatch_slice_pair_map_clone(struct u64_hatch_slice_pair_map x) {
    struct u64_hatch_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_hatch_slice_pair_map_equal(struct u64_hatch_slice_pair_map a, struct u64_hatch_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && hatch_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_hatch_slice_pair_map_compare(struct u64_hatch_slice_pair_map a, struct u64_hatch_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = hatch_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_paragraph_links_slice_pair_map u64_paragraph_links_slice_pair_map_clone(struct u64_paragraph_links_slice_pair_map x) {
    struct u64_paragraph_links_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_paragraph_links_slice_pair_map_equal(struct u64_paragraph_links_slice_pair_map a, struct u64_paragraph_links_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && paragraph_links_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_paragraph_links_slice_pair_map_compare(struct u64_paragraph_links_slice_pair_map a, struct u64_paragraph_links_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = paragraph_links_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_button_face_slice_pair_map u64_button_face_slice_pair_map_clone(struct u64_button_face_slice_pair_map x) {
    struct u64_button_face_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_button_face_slice_pair_map_equal(struct u64_button_face_slice_pair_map a, struct u64_button_face_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && button_face_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_button_face_slice_pair_map_compare(struct u64_button_face_slice_pair_map a, struct u64_button_face_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = button_face_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_field_decorations_slice_pair_map u64_field_decorations_slice_pair_map_clone(struct u64_field_decorations_slice_pair_map x) {
    struct u64_field_decorations_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_field_decorations_slice_pair_map_equal(struct u64_field_decorations_slice_pair_map a, struct u64_field_decorations_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && field_decorations_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_field_decorations_slice_pair_map_compare(struct u64_field_decorations_slice_pair_map a, struct u64_field_decorations_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = field_decorations_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_route_source_slice_pair_map u64_route_source_slice_pair_map_clone(struct u64_route_source_slice_pair_map x) {
    struct u64_route_source_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_route_source_slice_pair_map_equal(struct u64_route_source_slice_pair_map a, struct u64_route_source_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && route_source_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_route_source_slice_pair_map_compare(struct u64_route_source_slice_pair_map a, struct u64_route_source_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = route_source_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_access_actions_slice_pair_map u64_access_actions_slice_pair_map_clone(struct u64_access_actions_slice_pair_map x) {
    struct u64_access_actions_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_access_actions_slice_pair_map_equal(struct u64_access_actions_slice_pair_map a, struct u64_access_actions_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && access_actions_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_access_actions_slice_pair_map_compare(struct u64_access_actions_slice_pair_map a, struct u64_access_actions_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = access_actions_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_access_details_slice_pair_map u64_access_details_slice_pair_map_clone(struct u64_access_details_slice_pair_map x) {
    struct u64_access_details_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_access_details_slice_pair_map_equal(struct u64_access_details_slice_pair_map a, struct u64_access_details_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && access_details_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_access_details_slice_pair_map_compare(struct u64_access_details_slice_pair_map a, struct u64_access_details_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = access_details_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_access_set_slice_pair_map u64_access_set_slice_pair_map_clone(struct u64_access_set_slice_pair_map x) {
    struct u64_access_set_slice_pair_map copy = COPY(x);
    return copy;
}
bool u64_access_set_slice_pair_map_equal(struct u64_access_set_slice_pair_map a, struct u64_access_set_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && access_set_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_access_set_slice_pair_map_compare(struct u64_access_set_slice_pair_map a, struct u64_access_set_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = access_set_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_sides scene_sides_clone(const struct scene_sides *x) {
    struct scene_sides copy = *x;
    copy.texts = u64_scene_text_slice_pair_map_clone(copy.texts);
    copy.labels = u64_scene_label_slice_pair_map_clone(copy.labels);
    copy.roles = u64_scene_authored_slice_pair_map_clone(copy.roles);
    copy.fonts = u64_scene_font_slice_pair_map_clone(copy.fonts);
    copy.slops = u64_slop_slice_pair_map_clone(copy.slops);
    copy.entries = u64_scene_entry_slice_pair_map_clone(copy.entries);
    copy.sites = u64_scene_site_slice_pair_map_clone(copy.sites);
    copy.paints = u64_scene_paint_slice_pair_map_clone(copy.paints);
    copy.stacking = u64_scene_paint_order_slice_pair_map_clone(copy.stacking);
    copy.colours = u64_text_colour_slice_pair_map_clone(copy.colours);
    copy.clips = u64_clip_rect_slice_pair_map_clone(copy.clips);
    copy.headings = u64_heading_slice_pair_map_clone(copy.headings);
    copy.typography = u64_scene_text_style_slice_pair_map_clone(copy.typography);
#if EXACT_CANVAS_IMAGES
    copy.images = u64_image_source_slice_pair_map_clone(copy.images);
    copy.imagery = u64_image_style_slice_pair_map_clone(copy.imagery);
#endif
#if EXACT_NATIVE
    copy.fields = u64_field_hints_slice_pair_map_clone(copy.fields);
    copy.dialogs = u64_scene_dialog_slice_pair_map_clone(copy.dialogs);
    copy.dialogparts = u64_dialog_part_slice_pair_map_clone(copy.dialogparts);
    copy.invocations = u64_scene_invocation_slice_pair_map_clone(copy.invocations);
    copy.effects = u64_scene_effect_slice_pair_map_clone(copy.effects);
    copy.snapports = u64_snap_port_slice_pair_map_clone(copy.snapports);
    copy.snapareas = u64_snap_area_slice_pair_map_clone(copy.snapareas);
    copy.hrefs = u64_scene_href_slice_pair_map_clone(copy.hrefs);
    copy.gestures = u64_gesture_slice_pair_map_clone(copy.gestures);
    copy.reorders = u64_reorder_slice_pair_map_clone(copy.reorders);
    copy.chrome = u64_chrome_slice_pair_map_clone(copy.chrome);
    copy.chrome_items = u64_chrome_item_slice_pair_map_clone(copy.chrome_items);
    copy.viewports = u64_viewport_fit_slice_pair_map_clone(copy.viewports);
    copy.covered = u64_scene_covered_slice_pair_map_clone(copy.covered);
    copy.videos = u64_video_media_slice_pair_map_clone(copy.videos);
    copy.native_views = u64_native_view_data_slice_pair_map_clone(copy.native_views);
    copy.materials = u64_scene_material_slice_pair_map_clone(copy.materials);
    copy.tab_bars = u64_tab_bar_slice_pair_map_clone(copy.tab_bars);
    copy.tab_bar_accessories = u64_tab_bar_accessory_slice_pair_map_clone(copy.tab_bar_accessories);
    copy.tab_bar_items = u64_tab_bar_item_slice_pair_map_clone(copy.tab_bar_items);
    copy.shadows = u64_scene_box_shadow_slice_pair_map_clone(copy.shadows);
    copy.transforms = u64_transform_slice_pair_map_clone(copy.transforms);
    copy.menu_commands = u64_menu_command_slice_pair_map_clone(copy.menu_commands);
    copy.form_controls = u64_form_control_slice_pair_map_clone(copy.form_controls);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    copy.shortcuts = u64_shortcut_slice_pair_map_clone(copy.shortcuts);
#endif
#if EXACT_NATIVE
    copy.context_menus = u64_context_menu_slice_pair_map_clone(copy.context_menus);
#endif
#if EXACT_SCENE_ADMISSION
    copy.titles = u64_document_title_slice_pair_map_clone(copy.titles);
    copy.scopes = u64_scene_colour_scope_slice_pair_map_clone(copy.scopes);
#endif
#if EXACT_VECTORS
    copy.vectors = u64_vector_paint_slice_pair_map_clone(copy.vectors);
#endif
    copy.scroll_extents = u64_scroll_extent_slice_pair_map_clone(copy.scroll_extents);
#if EXACT_TIER2_TEXT
    copy.glyph_lines = u64_glyph_lines_slice_pair_map_clone(copy.glyph_lines);
#endif
#if EXACT_NATIVE
    copy.field_insets = u64_field_insets_slice_pair_map_clone(copy.field_insets);
    copy.webview_sources = u64_web_view_source_slice_pair_map_clone(copy.webview_sources);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    copy.advisory_titles = u64_advisory_title_slice_pair_map_clone(copy.advisory_titles);
#endif
#if EXACT_NATIVE
    copy.pointer_targets = u64_pointer_target_slice_pair_map_clone(copy.pointer_targets);
    copy.drag_offers = u64_scene_drag_offer_slice_pair_map_clone(copy.drag_offers);
    copy.drop_targets = u64_drop_target_slice_pair_map_clone(copy.drop_targets);
    copy.press_cues = u64_press_cue_slice_pair_map_clone(copy.press_cues);
    copy.foreground_blurs = u64_foreground_blur_slice_pair_map_clone(copy.foreground_blurs);
    copy.scroll_edges = u64_scroll_edge_slice_pair_map_clone(copy.scroll_edges);
    copy.refreshes = u64_scene_refresh_slice_pair_map_clone(copy.refreshes);
    copy.press_feedback = u64_press_feedback_slice_pair_map_clone(copy.press_feedback);
    copy.keyframe_anims = u64_keyframe_anim_slice_pair_map_clone(copy.keyframe_anims);
    copy.gradients = u64_linear_gradient_slice_pair_map_clone(copy.gradients);
    copy.text_selections = u64_text_selection_slice_pair_map_clone(copy.text_selections);
    copy.keyboard_hints = u64_keyboard_hints_slice_pair_map_clone(copy.keyboard_hints);
    copy.scroll_placements = u64_scroll_placement_slice_pair_map_clone(copy.scroll_placements);
#endif
    copy.border_patterns = u64_border_pattern_slice_pair_map_clone(copy.border_patterns);
#if EXACT_NATIVE
    copy.system_bars = u64_system_bars_slice_pair_map_clone(copy.system_bars);
    copy.scroll_policies = u64_scene_scroll_policy_slice_pair_map_clone(copy.scroll_policies);
    copy.view_margins = u64_view_margins_slice_pair_map_clone(copy.view_margins);
    copy.controller_margins = u64_scene_controller_margins_slice_pair_map_clone(copy.controller_margins);
    copy.scroll_positions = u64_scene_scroll_position_slice_pair_map_clone(copy.scroll_positions);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    copy.markdown_runs = u64_scene_markdown_runs_slice_pair_map_clone(copy.markdown_runs);
#endif
#if EXACT_AUDIO
    copy.audio_playback = u64_audio_playback_slice_pair_map_clone(copy.audio_playback);
#endif
#if EXACT_HATCHES
    copy.hatches = u64_hatch_slice_pair_map_clone(copy.hatches);
#endif
#if EXACT_NATIVE
    copy.paragraph_links = u64_paragraph_links_slice_pair_map_clone(copy.paragraph_links);
    copy.button_faces = u64_button_face_slice_pair_map_clone(copy.button_faces);
#endif
#if EXACT_FIELD_DECORATIONS
    copy.field_decorations = u64_field_decorations_slice_pair_map_clone(copy.field_decorations);
#endif
#if EXACT_NATIVE
    copy.route_sources = u64_route_source_slice_pair_map_clone(copy.route_sources);
    copy.access_actions = u64_access_actions_slice_pair_map_clone(copy.access_actions);
    copy.access_details = u64_access_details_slice_pair_map_clone(copy.access_details);
#endif
#if EXACT_ACCESS_SETS
    copy.access_sets = u64_access_set_slice_pair_map_clone(copy.access_sets);
#endif
#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
    copy.sparse = scene_sparse_clone(&copy.sparse);
#endif
    return copy;
}
bool scene_sides_equal(const struct scene_sides *a, const struct scene_sides *b) {
    return u64_scene_text_slice_pair_map_equal(a->texts, b->texts)
        && u64_scene_label_slice_pair_map_equal(a->labels, b->labels)
        && u64_scene_authored_slice_pair_map_equal(a->roles, b->roles)
        && u64_scene_font_slice_pair_map_equal(a->fonts, b->fonts)
        && u64_slop_slice_pair_map_equal(a->slops, b->slops)
        && u64_scene_entry_slice_pair_map_equal(a->entries, b->entries)
        && u64_scene_site_slice_pair_map_equal(a->sites, b->sites)
        && u64_scene_paint_slice_pair_map_equal(a->paints, b->paints)
        && u64_scene_paint_order_slice_pair_map_equal(a->stacking, b->stacking)
        && u64_text_colour_slice_pair_map_equal(a->colours, b->colours)
        && u64_clip_rect_slice_pair_map_equal(a->clips, b->clips)
        && u64_heading_slice_pair_map_equal(a->headings, b->headings)
        && u64_scene_text_style_slice_pair_map_equal(a->typography, b->typography)
#if EXACT_CANVAS_IMAGES
        && u64_image_source_slice_pair_map_equal(a->images, b->images)
        && u64_image_style_slice_pair_map_equal(a->imagery, b->imagery)
#endif
#if EXACT_NATIVE
        && u64_field_hints_slice_pair_map_equal(a->fields, b->fields)
        && u64_scene_dialog_slice_pair_map_equal(a->dialogs, b->dialogs)
        && u64_dialog_part_slice_pair_map_equal(a->dialogparts, b->dialogparts)
        && u64_scene_invocation_slice_pair_map_equal(a->invocations, b->invocations)
        && u64_scene_effect_slice_pair_map_equal(a->effects, b->effects)
        && u64_snap_port_slice_pair_map_equal(a->snapports, b->snapports)
        && u64_snap_area_slice_pair_map_equal(a->snapareas, b->snapareas)
        && u64_scene_href_slice_pair_map_equal(a->hrefs, b->hrefs)
        && u64_gesture_slice_pair_map_equal(a->gestures, b->gestures)
        && u64_reorder_slice_pair_map_equal(a->reorders, b->reorders)
        && u64_chrome_slice_pair_map_equal(a->chrome, b->chrome)
        && u64_chrome_item_slice_pair_map_equal(a->chrome_items, b->chrome_items)
        && u64_viewport_fit_slice_pair_map_equal(a->viewports, b->viewports)
        && u64_scene_covered_slice_pair_map_equal(a->covered, b->covered)
        && u64_video_media_slice_pair_map_equal(a->videos, b->videos)
        && u64_native_view_data_slice_pair_map_equal(a->native_views, b->native_views)
        && u64_scene_material_slice_pair_map_equal(a->materials, b->materials)
        && u64_tab_bar_slice_pair_map_equal(a->tab_bars, b->tab_bars)
        && u64_tab_bar_accessory_slice_pair_map_equal(a->tab_bar_accessories, b->tab_bar_accessories)
        && u64_tab_bar_item_slice_pair_map_equal(a->tab_bar_items, b->tab_bar_items)
        && u64_scene_box_shadow_slice_pair_map_equal(a->shadows, b->shadows)
        && u64_transform_slice_pair_map_equal(a->transforms, b->transforms)
        && u64_menu_command_slice_pair_map_equal(a->menu_commands, b->menu_commands)
        && u64_form_control_slice_pair_map_equal(a->form_controls, b->form_controls)
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
        && u64_shortcut_slice_pair_map_equal(a->shortcuts, b->shortcuts)
#endif
#if EXACT_NATIVE
        && u64_context_menu_slice_pair_map_equal(a->context_menus, b->context_menus)
#endif
#if EXACT_SCENE_ADMISSION
        && u64_document_title_slice_pair_map_equal(a->titles, b->titles)
        && u64_scene_colour_scope_slice_pair_map_equal(a->scopes, b->scopes)
#endif
#if EXACT_VECTORS
        && u64_vector_paint_slice_pair_map_equal(a->vectors, b->vectors)
#endif
        && u64_scroll_extent_slice_pair_map_equal(a->scroll_extents, b->scroll_extents)
#if EXACT_TIER2_TEXT
        && u64_glyph_lines_slice_pair_map_equal(a->glyph_lines, b->glyph_lines)
#endif
#if EXACT_NATIVE
        && u64_field_insets_slice_pair_map_equal(a->field_insets, b->field_insets)
        && u64_web_view_source_slice_pair_map_equal(a->webview_sources, b->webview_sources)
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
        && u64_advisory_title_slice_pair_map_equal(a->advisory_titles, b->advisory_titles)
#endif
#if EXACT_NATIVE
        && u64_pointer_target_slice_pair_map_equal(a->pointer_targets, b->pointer_targets)
        && u64_scene_drag_offer_slice_pair_map_equal(a->drag_offers, b->drag_offers)
        && u64_drop_target_slice_pair_map_equal(a->drop_targets, b->drop_targets)
        && u64_press_cue_slice_pair_map_equal(a->press_cues, b->press_cues)
        && u64_foreground_blur_slice_pair_map_equal(a->foreground_blurs, b->foreground_blurs)
        && u64_scroll_edge_slice_pair_map_equal(a->scroll_edges, b->scroll_edges)
        && u64_scene_refresh_slice_pair_map_equal(a->refreshes, b->refreshes)
        && u64_press_feedback_slice_pair_map_equal(a->press_feedback, b->press_feedback)
        && u64_keyframe_anim_slice_pair_map_equal(a->keyframe_anims, b->keyframe_anims)
        && u64_linear_gradient_slice_pair_map_equal(a->gradients, b->gradients)
        && u64_text_selection_slice_pair_map_equal(a->text_selections, b->text_selections)
        && u64_keyboard_hints_slice_pair_map_equal(a->keyboard_hints, b->keyboard_hints)
        && u64_scroll_placement_slice_pair_map_equal(a->scroll_placements, b->scroll_placements)
#endif
        && u64_border_pattern_slice_pair_map_equal(a->border_patterns, b->border_patterns)
#if EXACT_NATIVE
        && u64_system_bars_slice_pair_map_equal(a->system_bars, b->system_bars)
        && u64_scene_scroll_policy_slice_pair_map_equal(a->scroll_policies, b->scroll_policies)
        && u64_view_margins_slice_pair_map_equal(a->view_margins, b->view_margins)
        && u64_scene_controller_margins_slice_pair_map_equal(a->controller_margins, b->controller_margins)
        && u64_scene_scroll_position_slice_pair_map_equal(a->scroll_positions, b->scroll_positions)
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
        && u64_scene_markdown_runs_slice_pair_map_equal(a->markdown_runs, b->markdown_runs)
#endif
#if EXACT_AUDIO
        && u64_audio_playback_slice_pair_map_equal(a->audio_playback, b->audio_playback)
#endif
#if EXACT_HATCHES
        && u64_hatch_slice_pair_map_equal(a->hatches, b->hatches)
#endif
#if EXACT_NATIVE
        && u64_paragraph_links_slice_pair_map_equal(a->paragraph_links, b->paragraph_links)
        && u64_button_face_slice_pair_map_equal(a->button_faces, b->button_faces)
#endif
#if EXACT_FIELD_DECORATIONS
        && u64_field_decorations_slice_pair_map_equal(a->field_decorations, b->field_decorations)
#endif
#if EXACT_NATIVE
        && u64_route_source_slice_pair_map_equal(a->route_sources, b->route_sources)
        && u64_access_actions_slice_pair_map_equal(a->access_actions, b->access_actions)
        && u64_access_details_slice_pair_map_equal(a->access_details, b->access_details)
#endif
#if EXACT_ACCESS_SETS
        && u64_access_set_slice_pair_map_equal(a->access_sets, b->access_sets)
#endif
#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
        && scene_sparse_equal(&a->sparse, &b->sparse)
#endif
        ;
}
int scene_sides_compare(const struct scene_sides *a, const struct scene_sides *b) {
    int order = 0;
    if (!order) order = u64_scene_text_slice_pair_map_compare(a->texts, b->texts);
    if (!order) order = u64_scene_label_slice_pair_map_compare(a->labels, b->labels);
    if (!order) order = u64_scene_authored_slice_pair_map_compare(a->roles, b->roles);
    if (!order) order = u64_scene_font_slice_pair_map_compare(a->fonts, b->fonts);
    if (!order) order = u64_slop_slice_pair_map_compare(a->slops, b->slops);
    if (!order) order = u64_scene_entry_slice_pair_map_compare(a->entries, b->entries);
    if (!order) order = u64_scene_site_slice_pair_map_compare(a->sites, b->sites);
    if (!order) order = u64_scene_paint_slice_pair_map_compare(a->paints, b->paints);
    if (!order) order = u64_scene_paint_order_slice_pair_map_compare(a->stacking, b->stacking);
    if (!order) order = u64_text_colour_slice_pair_map_compare(a->colours, b->colours);
    if (!order) order = u64_clip_rect_slice_pair_map_compare(a->clips, b->clips);
    if (!order) order = u64_heading_slice_pair_map_compare(a->headings, b->headings);
    if (!order) order = u64_scene_text_style_slice_pair_map_compare(a->typography, b->typography);
#if EXACT_CANVAS_IMAGES
    if (!order) order = u64_image_source_slice_pair_map_compare(a->images, b->images);
    if (!order) order = u64_image_style_slice_pair_map_compare(a->imagery, b->imagery);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_field_hints_slice_pair_map_compare(a->fields, b->fields);
    if (!order) order = u64_scene_dialog_slice_pair_map_compare(a->dialogs, b->dialogs);
    if (!order) order = u64_dialog_part_slice_pair_map_compare(a->dialogparts, b->dialogparts);
    if (!order) order = u64_scene_invocation_slice_pair_map_compare(a->invocations, b->invocations);
    if (!order) order = u64_scene_effect_slice_pair_map_compare(a->effects, b->effects);
    if (!order) order = u64_snap_port_slice_pair_map_compare(a->snapports, b->snapports);
    if (!order) order = u64_snap_area_slice_pair_map_compare(a->snapareas, b->snapareas);
    if (!order) order = u64_scene_href_slice_pair_map_compare(a->hrefs, b->hrefs);
    if (!order) order = u64_gesture_slice_pair_map_compare(a->gestures, b->gestures);
    if (!order) order = u64_reorder_slice_pair_map_compare(a->reorders, b->reorders);
    if (!order) order = u64_chrome_slice_pair_map_compare(a->chrome, b->chrome);
    if (!order) order = u64_chrome_item_slice_pair_map_compare(a->chrome_items, b->chrome_items);
    if (!order) order = u64_viewport_fit_slice_pair_map_compare(a->viewports, b->viewports);
    if (!order) order = u64_scene_covered_slice_pair_map_compare(a->covered, b->covered);
    if (!order) order = u64_video_media_slice_pair_map_compare(a->videos, b->videos);
    if (!order) order = u64_native_view_data_slice_pair_map_compare(a->native_views, b->native_views);
    if (!order) order = u64_scene_material_slice_pair_map_compare(a->materials, b->materials);
    if (!order) order = u64_tab_bar_slice_pair_map_compare(a->tab_bars, b->tab_bars);
    if (!order) order = u64_tab_bar_accessory_slice_pair_map_compare(a->tab_bar_accessories, b->tab_bar_accessories);
    if (!order) order = u64_tab_bar_item_slice_pair_map_compare(a->tab_bar_items, b->tab_bar_items);
    if (!order) order = u64_scene_box_shadow_slice_pair_map_compare(a->shadows, b->shadows);
    if (!order) order = u64_transform_slice_pair_map_compare(a->transforms, b->transforms);
    if (!order) order = u64_menu_command_slice_pair_map_compare(a->menu_commands, b->menu_commands);
    if (!order) order = u64_form_control_slice_pair_map_compare(a->form_controls, b->form_controls);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    if (!order) order = u64_shortcut_slice_pair_map_compare(a->shortcuts, b->shortcuts);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_context_menu_slice_pair_map_compare(a->context_menus, b->context_menus);
#endif
#if EXACT_SCENE_ADMISSION
    if (!order) order = u64_document_title_slice_pair_map_compare(a->titles, b->titles);
    if (!order) order = u64_scene_colour_scope_slice_pair_map_compare(a->scopes, b->scopes);
#endif
#if EXACT_VECTORS
    if (!order) order = u64_vector_paint_slice_pair_map_compare(a->vectors, b->vectors);
#endif
    if (!order) order = u64_scroll_extent_slice_pair_map_compare(a->scroll_extents, b->scroll_extents);
#if EXACT_TIER2_TEXT
    if (!order) order = u64_glyph_lines_slice_pair_map_compare(a->glyph_lines, b->glyph_lines);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_field_insets_slice_pair_map_compare(a->field_insets, b->field_insets);
    if (!order) order = u64_web_view_source_slice_pair_map_compare(a->webview_sources, b->webview_sources);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    if (!order) order = u64_advisory_title_slice_pair_map_compare(a->advisory_titles, b->advisory_titles);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_pointer_target_slice_pair_map_compare(a->pointer_targets, b->pointer_targets);
    if (!order) order = u64_scene_drag_offer_slice_pair_map_compare(a->drag_offers, b->drag_offers);
    if (!order) order = u64_drop_target_slice_pair_map_compare(a->drop_targets, b->drop_targets);
    if (!order) order = u64_press_cue_slice_pair_map_compare(a->press_cues, b->press_cues);
    if (!order) order = u64_foreground_blur_slice_pair_map_compare(a->foreground_blurs, b->foreground_blurs);
    if (!order) order = u64_scroll_edge_slice_pair_map_compare(a->scroll_edges, b->scroll_edges);
    if (!order) order = u64_scene_refresh_slice_pair_map_compare(a->refreshes, b->refreshes);
    if (!order) order = u64_press_feedback_slice_pair_map_compare(a->press_feedback, b->press_feedback);
    if (!order) order = u64_keyframe_anim_slice_pair_map_compare(a->keyframe_anims, b->keyframe_anims);
    if (!order) order = u64_linear_gradient_slice_pair_map_compare(a->gradients, b->gradients);
    if (!order) order = u64_text_selection_slice_pair_map_compare(a->text_selections, b->text_selections);
    if (!order) order = u64_keyboard_hints_slice_pair_map_compare(a->keyboard_hints, b->keyboard_hints);
    if (!order) order = u64_scroll_placement_slice_pair_map_compare(a->scroll_placements, b->scroll_placements);
#endif
    if (!order) order = u64_border_pattern_slice_pair_map_compare(a->border_patterns, b->border_patterns);
#if EXACT_NATIVE
    if (!order) order = u64_system_bars_slice_pair_map_compare(a->system_bars, b->system_bars);
    if (!order) order = u64_scene_scroll_policy_slice_pair_map_compare(a->scroll_policies, b->scroll_policies);
    if (!order) order = u64_view_margins_slice_pair_map_compare(a->view_margins, b->view_margins);
    if (!order) order = u64_scene_controller_margins_slice_pair_map_compare(a->controller_margins, b->controller_margins);
    if (!order) order = u64_scene_scroll_position_slice_pair_map_compare(a->scroll_positions, b->scroll_positions);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    if (!order) order = u64_scene_markdown_runs_slice_pair_map_compare(a->markdown_runs, b->markdown_runs);
#endif
#if EXACT_AUDIO
    if (!order) order = u64_audio_playback_slice_pair_map_compare(a->audio_playback, b->audio_playback);
#endif
#if EXACT_HATCHES
    if (!order) order = u64_hatch_slice_pair_map_compare(a->hatches, b->hatches);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_paragraph_links_slice_pair_map_compare(a->paragraph_links, b->paragraph_links);
    if (!order) order = u64_button_face_slice_pair_map_compare(a->button_faces, b->button_faces);
#endif
#if EXACT_FIELD_DECORATIONS
    if (!order) order = u64_field_decorations_slice_pair_map_compare(a->field_decorations, b->field_decorations);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_route_source_slice_pair_map_compare(a->route_sources, b->route_sources);
    if (!order) order = u64_access_actions_slice_pair_map_compare(a->access_actions, b->access_actions);
    if (!order) order = u64_access_details_slice_pair_map_compare(a->access_details, b->access_details);
#endif
#if EXACT_ACCESS_SETS
    if (!order) order = u64_access_set_slice_pair_map_compare(a->access_sets, b->access_sets);
#endif
#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
    if (!order) order = scene_sparse_compare(&a->sparse, &b->sparse);
#endif
    return order;
}
struct scene_shadow_shadow_layer scene_shadow_shadow_layer_clone(struct scene_shadow_shadow_layer x) {
    return x;
}
bool scene_shadow_shadow_layer_equal(struct scene_shadow_shadow_layer a, struct scene_shadow_shadow_layer b) {
    return a.inset == b.inset && a.drop == b.drop && a.glyph == b.glyph && a.offset_x == b.offset_x && a.offset_y == b.offset_y && a.blur == b.blur && a.spread == b.spread && a.light_rgba == b.light_rgba && a.dark_rgba == b.dark_rgba;
}
int scene_shadow_shadow_layer_compare(struct scene_shadow_shadow_layer a, struct scene_shadow_shadow_layer b) {
    int order = (a.inset > b.inset) - (a.inset < b.inset);
    if (!order) order = (a.drop > b.drop) - (a.drop < b.drop);
    if (!order) order = (a.glyph > b.glyph) - (a.glyph < b.glyph);
    if (!order) order = (a.offset_x > b.offset_x) - (a.offset_x < b.offset_x);
    if (!order) order = (a.offset_y > b.offset_y) - (a.offset_y < b.offset_y);
    if (!order) order = (a.blur > b.blur) - (a.blur < b.blur);
    if (!order) order = (a.spread > b.spread) - (a.spread < b.spread);
    if (!order) order = (a.light_rgba > b.light_rgba) - (a.light_rgba < b.light_rgba);
    return order ? order : (a.dark_rgba > b.dark_rgba) - (a.dark_rgba < b.dark_rgba);
}
struct document_title document_title_clone(struct document_title x) {
    return x;
}
bool document_title_equal(struct document_title a, struct document_title b) {
    return a.node == b.node && a.title_offset == b.title_offset && a.title_count == b.title_count;
}
int document_title_compare(struct document_title a, struct document_title b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.title_offset > b.title_offset) - (a.title_offset < b.title_offset);
    return order ? order : (a.title_count > b.title_count) - (a.title_count < b.title_count);
}
struct scene_colour_scope scene_colour_scope_clone(struct scene_colour_scope x) {
    return x;
}
bool scene_colour_scope_equal(struct scene_colour_scope a, struct scene_colour_scope b) {
    return a.node == b.node && a.scheme == b.scheme && a.accent == b.accent && a.light == b.light && a.dark == b.dark && a.caret == b.caret && a.caret_light == b.caret_light && a.caret_dark == b.caret_dark;
}
int scene_colour_scope_compare(struct scene_colour_scope a, struct scene_colour_scope b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.scheme > b.scheme) - (a.scheme < b.scheme);
    if (!order) order = (a.accent > b.accent) - (a.accent < b.accent);
    if (!order) order = (a.light > b.light) - (a.light < b.light);
    if (!order) order = (a.dark > b.dark) - (a.dark < b.dark);
    if (!order) order = (a.caret > b.caret) - (a.caret < b.caret);
    if (!order) order = (a.caret_light > b.caret_light) - (a.caret_light < b.caret_light);
    return order ? order : (a.caret_dark > b.caret_dark) - (a.caret_dark < b.caret_dark);
}
struct glyph_lines glyph_lines_clone(struct glyph_lines x) {
    return x;
}
bool glyph_lines_equal(struct glyph_lines a, struct glyph_lines b) {
    return a.node == b.node && a.flags == b.flags && a.wire_offset == b.wire_offset && a.wire_count == b.wire_count;
}
int glyph_lines_compare(struct glyph_lines a, struct glyph_lines b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    if (!order) order = (a.wire_offset > b.wire_offset) - (a.wire_offset < b.wire_offset);
    return order ? order : (a.wire_count > b.wire_count) - (a.wire_count < b.wire_count);
}
struct compact_map compact_map_clone(const struct compact_map *x) {
    struct compact_map copy = *x;
    copy.dense = u32_list_clone(copy.dense);
    copy.overflow = u32_u32_map_clone(copy.overflow);
    return copy;
}
bool compact_map_equal(const struct compact_map *a, const struct compact_map *b) {
    return u32_list_equal(a->dense, b->dense) && a->occupied == b->occupied && u32_u32_map_equal(a->overflow, b->overflow);
}
int compact_map_compare(const struct compact_map *a, const struct compact_map *b) {
    int order = u32_list_compare(a->dense, b->dense);
    if (!order) order = (a->occupied > b->occupied) - (a->occupied < b->occupied);
    return order ? order : u32_u32_map_compare(a->overflow, b->overflow);
}
struct compact_map_f64_x2 compact_map_f64_x2_clone(const struct compact_map_f64_x2 *x) {
    struct compact_map_f64_x2 copy = *x;
    copy.dense = f64_x2_list_clone(copy.dense);
    copy.overflow = u32_f64_x2_map_clone(copy.overflow);
    return copy;
}
bool compact_map_f64_x2_equal(const struct compact_map_f64_x2 *a, const struct compact_map_f64_x2 *b) {
    return f64_x2_list_equal(a->dense, b->dense) && a->occupied == b->occupied && u32_f64_x2_map_equal(a->overflow, b->overflow);
}
int compact_map_f64_x2_compare(const struct compact_map_f64_x2 *a, const struct compact_map_f64_x2 *b) {
    int order = f64_x2_list_compare(a->dense, b->dense);
    if (!order) order = (a->occupied > b->occupied) - (a->occupied < b->occupied);
    return order ? order : u32_f64_x2_map_compare(a->overflow, b->overflow);
}
struct entry_index_key entry_index_key_clone(struct entry_index_key x) {
    return x;
}
bool entry_index_key_equal(struct entry_index_key a, struct entry_index_key b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
struct small_u64_set small_u64_set_clone(const struct small_u64_set *x) {
    struct small_u64_set copy = *x;
    switch (copy.kind) {
    case SMALL_U64_SET_HEAP:
        copy.heap = u64_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool small_u64_set_equal(const struct small_u64_set *a, const struct small_u64_set *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SMALL_U64_SET_INLINE:
        return u64_x16_equal(&a->inline_.buf, &b->inline_.buf) && a->inline_.len == b->inline_.len;
    case SMALL_U64_SET_HEAP:
        return u64_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int small_u64_set_compare(const struct small_u64_set *a, const struct small_u64_set *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SMALL_U64_SET_INLINE: {
        int order = u64_x16_compare(&a->inline_.buf, &b->inline_.buf);
        return order ? order : (a->inline_.len > b->inline_.len) - (a->inline_.len < b->inline_.len);
    }
    case SMALL_U64_SET_HEAP: {
        return u64_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct entry_index_key_list entry_index_key_list_clone(struct entry_index_key_list x) {
    struct entry_index_key_list copy = COPY(x);
    return copy;
}
bool entry_index_key_list_equal(struct entry_index_key_list a, struct entry_index_key_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(entry_index_key_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int entry_index_key_list_compare(struct entry_index_key_list a, struct entry_index_key_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = entry_index_key_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct entry_index_key_set entry_index_key_set_clone(struct entry_index_key_set x) {
    struct entry_index_key_set copy = COPY(x);
    return copy;
}
bool entry_index_key_set_equal(struct entry_index_key_set a, struct entry_index_key_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(entry_index_key_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int entry_index_key_set_compare(struct entry_index_key_set a, struct entry_index_key_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = entry_index_key_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compact_keys compact_keys_clone(const struct compact_keys *x) {
    struct compact_keys copy = *x;
    switch (copy.kind) {
    case COMPACT_KEYS_VEC:
        copy.vec = entry_index_key_list_clone(copy.vec);
        break;
    case COMPACT_KEYS_TREE:
        copy.tree = entry_index_key_set_clone(copy.tree);
        break;
    default:
        break;
    }
    return copy;
}
int compact_keys_compare(const struct compact_keys *a, const struct compact_keys *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COMPACT_KEYS_VEC: {
        return entry_index_key_list_compare(a->vec, b->vec);
    }
    case COMPACT_KEYS_TREE: {
        return entry_index_key_set_compare(a->tree, b->tree);
    }
    default:
        return 0;
    }
}
struct entry_index_key_range entry_index_key_range_clone(struct entry_index_key_range x) {
    return x;
}
bool entry_index_key_range_equal(struct entry_index_key_range a, struct entry_index_key_range b) {
    return entry_index_key_equal(a.start, b.start) && entry_index_key_equal(a.end, b.end);
}
int entry_index_key_range_compare(struct entry_index_key_range a, struct entry_index_key_range b) {
    int order = entry_index_key_compare(a.start, b.start);
    return order ? order : entry_index_key_compare(a.end, b.end);
}
struct key_range key_range_clone(const struct key_range *x) {
    struct key_range copy = *x;
    switch (copy.kind) {
    case KEY_RANGE_SLICE:
        copy.slice = entry_index_key_list_clone(copy.slice);
        break;
    default:
        break;
    }
    return copy;
}
bool key_range_equal(const struct key_range *a, const struct key_range *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEY_RANGE_SLICE:
        return entry_index_key_list_equal(a->slice, b->slice);
    case KEY_RANGE_TREE:
        return entry_index_key_range_equal(a->tree, b->tree);
    default:
        return true;
    }
}
int key_range_compare(const struct key_range *a, const struct key_range *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEY_RANGE_SLICE: {
        return entry_index_key_list_compare(a->slice, b->slice);
    }
    case KEY_RANGE_TREE: {
        return entry_index_key_range_compare(a->tree, b->tree);
    }
    default:
        return 0;
    }
}
struct entry_index entry_index_clone(const struct entry_index *x) {
    struct entry_index copy = *x;
    copy.first = compact_keys_clone(&copy.first);
    return copy;
}
bool entry_index_equal(const struct entry_index *a, const struct entry_index *b) {
    return compact_keys_equal(&a->first, &b->first);
}
int entry_index_compare(const struct entry_index *a, const struct entry_index *b) {
    return compact_keys_compare(&a->first, &b->first);
}
struct entry_index entry_index_default(void) {
    return (struct entry_index){.first = compact_keys_default()};
}
struct later later_clone(const struct later *x) {
    struct later copy = *x;
    copy.nodes = u32_set_clone(copy.nodes);
    copy.rows = u32_u32_pair_list_clone(copy.rows);
    copy.opened = u32_list_clone(copy.opened);
    return copy;
}
bool later_equal(const struct later *a, const struct later *b) {
    return u32_set_equal(a->nodes, b->nodes) && u32_u32_pair_list_equal(a->rows, b->rows) && u32_list_equal(a->opened, b->opened) && a->idle == b->idle && a->hurry == b->hurry;
}
int later_compare(const struct later *a, const struct later *b) {
    int order = u32_set_compare(a->nodes, b->nodes);
    if (!order) order = u32_u32_pair_list_compare(a->rows, b->rows);
    if (!order) order = u32_list_compare(a->opened, b->opened);
    if (!order) order = (a->idle > b->idle) - (a->idle < b->idle);
    return order ? order : (a->hurry > b->hurry) - (a->hurry < b->hurry);
}
struct unplain unplain_clone(const struct unplain *x) {
    struct unplain copy = *x;
    copy.second = u32_set_clone(copy.second);
    return copy;
}
bool unplain_equal(const struct unplain *a, const struct unplain *b) {
    return (a->first == b->first || (a->first && b->first && scene_revision_equal(a->first, b->first))) && u32_set_equal(a->second, b->second);
}
int unplain_compare(const struct unplain *a, const struct unplain *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : scene_revision_compare(a->first, b->first));
    return order ? order : u32_set_compare(a->second, b->second);
}
struct without without_clone(const struct without *x) {
    struct without copy = *x;
    copy.second = u32_set_clone(copy.second);
    return copy;
}
bool without_equal(const struct without *a, const struct without *b) {
    return (a->first == b->first || (a->first && b->first && scene_revision_equal(a->first, b->first))) && u32_set_equal(a->second, b->second);
}
int without_compare(const struct without *a, const struct without *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : scene_revision_compare(a->first, b->first));
    return order ? order : u32_set_compare(a->second, b->second);
}
struct only only_clone(const struct only *x) {
    struct only copy = *x;
    copy.second = u32_set_clone(copy.second);
    copy.third = scene_sides_clone(&copy.third);
    return copy;
}
bool only_equal(const struct only *a, const struct only *b) {
    return (a->first == b->first || (a->first && b->first && scene_sides_equal(a->first, b->first))) && u32_set_equal(a->second, b->second) && scene_sides_equal(&a->third, &b->third);
}
int only_compare(const struct only *a, const struct only *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : scene_sides_compare(a->first, b->first));
    if (!order) order = u32_set_compare(a->second, b->second);
    return order ? order : scene_sides_compare(&a->third, &b->third);
}
struct page page_clone(const struct page *x) {
    struct page copy = *x;
    copy.at = u32_size_map_clone(copy.at);
    copy.unplain = u32_set_clone(copy.unplain);
    return copy;
}
bool page_equal(const struct page *a, const struct page *b) {
    return (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision))) && u32_size_map_equal(a->at, b->at) && u32_set_equal(a->unplain, b->unplain) && a->line == b->line;
}
int page_compare(const struct page *a, const struct page *b) {
    int order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    if (!order) order = u32_size_map_compare(a->at, b->at);
    if (!order) order = u32_set_compare(a->unplain, b->unplain);
    return order ? order : (a->line > b->line) - (a->line < b->line);
}
struct popover_target popover_target_clone(struct popover_target x) {
    return x;
}
bool popover_target_equal(struct popover_target a, struct popover_target b) {
    return a.generation == b.generation && u32_u32_pair_option_equal(a.source, b.source);
}
int popover_target_compare(struct popover_target a, struct popover_target b) {
    int order = (a.generation > b.generation) - (a.generation < b.generation);
    return order ? order : u32_u32_pair_option_compare(a.source, b.source);
}
struct popover_target_option popover_target_option_clone(struct popover_target_option x) {
    return x;
}
bool popover_target_option_equal(struct popover_target_option a, struct popover_target_option b) {
    return a.some == b.some && (!a.some || popover_target_equal(a.value, b.value));
}
int popover_target_option_compare(struct popover_target_option a, struct popover_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return popover_target_compare(a.value, b.value);
}
struct dialog_command dialog_command_clone(const struct dialog_command *x) {
    return *x;
}
bool dialog_command_equal(const struct dialog_command *a, const struct dialog_command *b) {
    return a->target == b->target && a->action == b->action && popover_target_option_equal(a->popover, b->popover);
}
int dialog_command_compare(const struct dialog_command *a, const struct dialog_command *b) {
    int order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    return order ? order : popover_target_option_compare(a->popover, b->popover);
}
struct pixel_grid pixel_grid_clone(const struct pixel_grid *x) {
    struct pixel_grid copy = *x;
    copy.origins = compact_map_f64_x2_clone(&copy.origins);
    copy.stack = u32_list_clone(copy.stack);
    copy.changed = u32_list_clone(copy.changed);
    return copy;
}
bool pixel_grid_equal(const struct pixel_grid *a, const struct pixel_grid *b) {
    return a->scale == b->scale && compact_map_f64_x2_equal(&a->origins, &b->origins) && u32_list_equal(a->stack, b->stack) && u32_list_equal(a->changed, b->changed);
}
int pixel_grid_compare(const struct pixel_grid *a, const struct pixel_grid *b) {
    int order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = compact_map_f64_x2_compare(&a->origins, &b->origins);
    if (!order) order = u32_list_compare(a->stack, b->stack);
    return order ? order : u32_list_compare(a->changed, b->changed);
}
struct scene_placement_placement scene_placement_placement_clone(const struct scene_placement_placement *x) {
    return *x;
}
bool scene_placement_placement_equal(const struct scene_placement_placement *a, const struct scene_placement_placement *b) {
    return f64_x2_equal(&a->origin, &b->origin) && f64_x4_equal(&a->axes, &b->axes);
}
int scene_placement_placement_compare(const struct scene_placement_placement *a, const struct scene_placement_placement *b) {
    int order = f64_x2_compare(&a->origin, &b->origin);
    return order ? order : f64_x4_compare(&a->axes, &b->axes);
}
struct scene_item_list scene_item_list_clone(struct scene_item_list x) {
    struct scene_item_list copy = COPY(x);
    EACH (item, copy) *item = scene_item_clone(item);
    return copy;
}
bool scene_item_list_equal(struct scene_item_list a, struct scene_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_item_list_compare(struct scene_item_list a, struct scene_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct item_store item_store_clone(const struct item_store *x) {
    struct item_store copy = *x;
    copy.dense = scene_item_list_clone(copy.dense);
    copy.index = compact_map_clone(&copy.index);
    return copy;
}
bool item_store_equal(const struct item_store *a, const struct item_store *b) {
    return scene_item_list_equal(a->dense, b->dense) && compact_map_equal(&a->index, &b->index);
}
int item_store_compare(const struct item_store *a, const struct item_store *b) {
    int order = scene_item_list_compare(a->dense, b->dense);
    return order ? order : compact_map_compare(&a->index, &b->index);
}
struct snapshot_snapshot snapshot_snapshot_clone(const struct snapshot_snapshot *x) {
    struct snapshot_snapshot copy = *x;
    copy.roots = u32_list_clone(copy.roots);
    copy.items = item_store_clone(&copy.items);
    copy.parents = compact_map_clone(&copy.parents);
    copy.sides = scene_sides_clone(&copy.sides);
    copy.covered = u32_set_clone(copy.covered);
    copy.modals = u32_set_clone(copy.modals);
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    copy.modal_panels = u32_u32_pair_list_clone(copy.modal_panels);
#endif
#if !EXACT_IOS || EXACT_NATIVE
    copy.entry_index = copy.entry_index ? BOX(entry_index_clone(copy.entry_index)) : nullptr;
#endif
    return copy;
}
bool snapshot_snapshot_equal(const struct snapshot_snapshot *a, const struct snapshot_snapshot *b) {
    return scene_header_equal(&a->header, &b->header)
        && u32_list_equal(a->roots, b->roots)
        && item_store_equal(&a->items, &b->items)
        && compact_map_equal(&a->parents, &b->parents)
        && scene_sides_equal(&a->sides, &b->sides)
        && u32_set_equal(a->covered, b->covered)
        && a->authored_inert == b->authored_inert
        && u32_set_equal(a->modals, b->modals)
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
        && u32_u32_pair_list_equal(a->modal_panels, b->modal_panels)
#endif
#if !EXACT_IOS || EXACT_NATIVE
        && (a->entry_index == b->entry_index || (a->entry_index && b->entry_index && entry_index_equal(a->entry_index, b->entry_index)))
#endif
#if EXACT_CANVAS_MEASURE
        && a->copied_side_rows == b->copied_side_rows
#endif
        ;
}
int snapshot_snapshot_compare(const struct snapshot_snapshot *a, const struct snapshot_snapshot *b) {
    int order = 0;
    if (!order) order = scene_header_compare(&a->header, &b->header);
    if (!order) order = u32_list_compare(a->roots, b->roots);
    if (!order) order = item_store_compare(&a->items, &b->items);
    if (!order) order = compact_map_compare(&a->parents, &b->parents);
    if (!order) order = scene_sides_compare(&a->sides, &b->sides);
    if (!order) order = u32_set_compare(a->covered, b->covered);
    if (!order) order = (a->authored_inert > b->authored_inert) - (a->authored_inert < b->authored_inert);
    if (!order) order = u32_set_compare(a->modals, b->modals);
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    if (!order) order = u32_u32_pair_list_compare(a->modal_panels, b->modal_panels);
#endif
#if !EXACT_IOS || EXACT_NATIVE
    if (!order) order = (!a->entry_index || !b->entry_index ? !!a->entry_index - !!b->entry_index : entry_index_compare(a->entry_index, b->entry_index));
#endif
#if EXACT_CANVAS_MEASURE
    if (!order) order = (a->copied_side_rows > b->copied_side_rows) - (a->copied_side_rows < b->copied_side_rows);
#endif
    return order;
}
struct scene_tables scene_tables_clone(const struct scene_tables *x) {
    struct scene_tables copy = *x;
    copy.roots = u32_list_clone(copy.roots);
    copy.items = scene_item_list_clone(copy.items);
    copy.sides = scene_sides_clone(&copy.sides);
    return copy;
}
bool scene_tables_equal(const struct scene_tables *a, const struct scene_tables *b) {
    return u32_list_equal(a->roots, b->roots) && scene_item_list_equal(a->items, b->items) && scene_sides_equal(&a->sides, &b->sides);
}
int scene_tables_compare(const struct scene_tables *a, const struct scene_tables *b) {
    int order = u32_list_compare(a->roots, b->roots);
    if (!order) order = scene_item_list_compare(a->items, b->items);
    return order ? order : scene_sides_compare(&a->sides, &b->sides);
}
struct scene_tables_option scene_tables_option_clone(struct scene_tables_option x) {
    struct scene_tables_option copy = x;
    if (copy.some) copy.value = scene_tables_clone(&copy.value);
    return copy;
}
bool scene_tables_option_equal(struct scene_tables_option a, struct scene_tables_option b) {
    return a.some == b.some && (!a.some || scene_tables_equal(&a.value, &b.value));
}
int scene_tables_option_compare(struct scene_tables_option a, struct scene_tables_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_tables_compare(&a.value, &b.value);
}
struct u64_scene_tables_option_pair u64_scene_tables_option_pair_clone(const struct u64_scene_tables_option_pair *x) {
    struct u64_scene_tables_option_pair copy = *x;
    copy.second = scene_tables_option_clone(copy.second);
    return copy;
}
bool u64_scene_tables_option_pair_equal(const struct u64_scene_tables_option_pair *a, const struct u64_scene_tables_option_pair *b) {
    return a->first == b->first && scene_tables_option_equal(a->second, b->second);
}
int u64_scene_tables_option_pair_compare(const struct u64_scene_tables_option_pair *a, const struct u64_scene_tables_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : scene_tables_option_compare(a->second, b->second);
}
struct u64_scene_tables_option_pair_option u64_scene_tables_option_pair_option_clone(struct u64_scene_tables_option_pair_option x) {
    struct u64_scene_tables_option_pair_option copy = x;
    if (copy.some) copy.value = u64_scene_tables_option_pair_clone(&copy.value);
    return copy;
}
bool u64_scene_tables_option_pair_option_equal(struct u64_scene_tables_option_pair_option a, struct u64_scene_tables_option_pair_option b) {
    return a.some == b.some && (!a.some || u64_scene_tables_option_pair_equal(&a.value, &b.value));
}
int u64_scene_tables_option_pair_option_compare(struct u64_scene_tables_option_pair_option a, struct u64_scene_tables_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_scene_tables_option_pair_compare(&a.value, &b.value);
}
struct scene_revision_option scene_revision_option_clone(struct scene_revision_option x) {
    struct scene_revision_option copy = x;
    if (copy.some) copy.value = scene_revision_clone(&copy.value);
    return copy;
}
bool scene_revision_option_equal(struct scene_revision_option a, struct scene_revision_option b) {
    return a.some == b.some && (!a.some || scene_revision_equal(&a.value, &b.value));
}
int scene_revision_option_compare(struct scene_revision_option a, struct scene_revision_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_revision_compare(&a.value, &b.value);
}
struct u64_scene_tables_option_scene_revision_option_triple u64_scene_tables_option_scene_revision_option_triple_clone(const struct u64_scene_tables_option_scene_revision_option_triple *x) {
    struct u64_scene_tables_option_scene_revision_option_triple copy = *x;
    copy.second = scene_tables_option_clone(copy.second);
    copy.third = scene_revision_option_clone(copy.third);
    return copy;
}
bool u64_scene_tables_option_scene_revision_option_triple_equal(const struct u64_scene_tables_option_scene_revision_option_triple *a, const struct u64_scene_tables_option_scene_revision_option_triple *b) {
    return a->first == b->first && scene_tables_option_equal(a->second, b->second) && scene_revision_option_equal(a->third, b->third);
}
int u64_scene_tables_option_scene_revision_option_triple_compare(const struct u64_scene_tables_option_scene_revision_option_triple *a, const struct u64_scene_tables_option_scene_revision_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = scene_tables_option_compare(a->second, b->second);
    return order ? order : scene_revision_option_compare(a->third, b->third);
}
struct u64_scene_tables_option_scene_revision_option_triple_option u64_scene_tables_option_scene_revision_option_triple_option_clone(struct u64_scene_tables_option_scene_revision_option_triple_option x) {
    struct u64_scene_tables_option_scene_revision_option_triple_option copy = x;
    if (copy.some) copy.value = u64_scene_tables_option_scene_revision_option_triple_clone(&copy.value);
    return copy;
}
bool u64_scene_tables_option_scene_revision_option_triple_option_equal(struct u64_scene_tables_option_scene_revision_option_triple_option a, struct u64_scene_tables_option_scene_revision_option_triple_option b) {
    return a.some == b.some && (!a.some || u64_scene_tables_option_scene_revision_option_triple_equal(&a.value, &b.value));
}
int u64_scene_tables_option_scene_revision_option_triple_option_compare(struct u64_scene_tables_option_scene_revision_option_triple_option a, struct u64_scene_tables_option_scene_revision_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_scene_tables_option_scene_revision_option_triple_compare(&a.value, &b.value);
}
struct producer producer_clone(const struct producer *x) {
    struct producer copy = *x;
    copy.walked = snapshot_snapshot_clone(&copy.walked);
    copy.acknowledged = u64_scene_tables_option_pair_option_clone(copy.acknowledged);
    copy.out = u64_scene_tables_option_scene_revision_option_triple_option_clone(copy.out);
    copy.pending = scene_tables_option_clone(copy.pending);
#if EXACT_LATER_ROWS
    copy.later = later_clone(&copy.later);
#endif
    return copy;
}
bool producer_equal(const struct producer *a, const struct producer *b) {
    return a->session == b->session
        && snapshot_snapshot_equal(&a->walked, &b->walked)
        && a->generation == b->generation
        && a->revision == b->revision
        && u64_scene_tables_option_pair_option_equal(a->acknowledged, b->acknowledged)
        && u64_scene_tables_option_scene_revision_option_triple_option_equal(a->out, b->out)
        && scene_tables_option_equal(a->pending, b->pending)
#if EXACT_LATER_ROWS
        && later_equal(&a->later, &b->later)
#endif
        ;
}
int producer_compare(const struct producer *a, const struct producer *b) {
    int order = 0;
    if (!order) order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = snapshot_snapshot_compare(&a->walked, &b->walked);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = u64_scene_tables_option_pair_option_compare(a->acknowledged, b->acknowledged);
    if (!order) order = u64_scene_tables_option_scene_revision_option_triple_option_compare(a->out, b->out);
    if (!order) order = scene_tables_option_compare(a->pending, b->pending);
#if EXACT_LATER_ROWS
    if (!order) order = later_compare(&a->later, &b->later);
#endif
    return order;
}
struct old_index old_index_clone(const struct old_index *x) {
    struct old_index copy = *x;
    switch (copy.kind) {
    case OLD_INDEX_DENSE:
        copy.dense.slots = u32_list_clone(copy.dense.slots);
        break;
    case OLD_INDEX_SPARSE:
        copy.sparse = u32_u32_map_clone(copy.sparse);
        break;
    default:
        break;
    }
    return copy;
}
bool old_index_equal(const struct old_index *a, const struct old_index *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OLD_INDEX_DENSE:
        return a->dense.base == b->dense.base && u32_list_equal(a->dense.slots, b->dense.slots);
    case OLD_INDEX_SPARSE:
        return u32_u32_map_equal(a->sparse, b->sparse);
    default:
        return true;
    }
}
int old_index_compare(const struct old_index *a, const struct old_index *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case OLD_INDEX_DENSE: {
        int order = (a->dense.base > b->dense.base) - (a->dense.base < b->dense.base);
        return order ? order : u32_list_compare(a->dense.slots, b->dense.slots);
    }
    case OLD_INDEX_SPARSE: {
        return u32_u32_map_compare(a->sparse, b->sparse);
    }
    default:
        return 0;
    }
}
struct scene_item_ref_u32_option_pair_option_list scene_item_ref_u32_option_pair_option_list_clone(struct scene_item_ref_u32_option_pair_option_list x) {
    struct scene_item_ref_u32_option_pair_option_list copy = COPY(x);
    return copy;
}
bool scene_item_ref_u32_option_pair_option_list_equal(struct scene_item_ref_u32_option_pair_option_list a, struct scene_item_ref_u32_option_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_item_ref_u32_option_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_item_ref_u32_option_pair_option_list_compare(struct scene_item_ref_u32_option_pair_option_list a, struct scene_item_ref_u32_option_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_item_ref_u32_option_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_scene_item_ref_u32_option_pair_map u32_scene_item_ref_u32_option_pair_map_clone(struct u32_scene_item_ref_u32_option_pair_map x) {
    struct u32_scene_item_ref_u32_option_pair_map copy = COPY(x);
    return copy;
}
bool u32_scene_item_ref_u32_option_pair_map_equal(struct u32_scene_item_ref_u32_option_pair_map a, struct u32_scene_item_ref_u32_option_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && scene_item_ref_u32_option_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_scene_item_ref_u32_option_pair_map_compare(struct u32_scene_item_ref_u32_option_pair_map a, struct u32_scene_item_ref_u32_option_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = scene_item_ref_u32_option_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct producer_placed producer_placed_clone(const struct producer_placed *x) {
    struct producer_placed copy = *x;
    switch (copy.kind) {
    case PRODUCER_PLACED_DENSE:
        copy.dense = scene_item_ref_u32_option_pair_option_list_clone(copy.dense);
        break;
    case PRODUCER_PLACED_SPARSE:
        copy.sparse = u32_scene_item_ref_u32_option_pair_map_clone(copy.sparse);
        break;
    default:
        break;
    }
    return copy;
}
bool producer_placed_equal(const struct producer_placed *a, const struct producer_placed *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PRODUCER_PLACED_DENSE:
        return scene_item_ref_u32_option_pair_option_list_equal(a->dense, b->dense);
    case PRODUCER_PLACED_SPARSE:
        return u32_scene_item_ref_u32_option_pair_map_equal(a->sparse, b->sparse);
    default:
        return true;
    }
}
int producer_placed_compare(const struct producer_placed *a, const struct producer_placed *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PRODUCER_PLACED_DENSE: {
        return scene_item_ref_u32_option_pair_option_list_compare(a->dense, b->dense);
    }
    case PRODUCER_PLACED_SPARSE: {
        return u32_scene_item_ref_u32_option_pair_map_compare(a->sparse, b->sparse);
    }
    default:
        return 0;
    }
}
struct stack_entry stack_entry_clone(const struct stack_entry *x) {
    return *x;
}
struct target_refusal target_refusal_clone(const struct target_refusal *x) {
    return *x;
}
bool target_refusal_equal(const struct target_refusal *a, const struct target_refusal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TARGET_REFUSAL_AHEAD:
        return a->ahead == b->ahead;
    case TARGET_REFUSAL_REBOUND:
        return a->rebound == b->rebound;
    default:
        return true;
    }
}
int target_refusal_compare(const struct target_refusal *a, const struct target_refusal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TARGET_REFUSAL_AHEAD: {
        return (a->ahead > b->ahead) - (a->ahead < b->ahead);
    }
    case TARGET_REFUSAL_REBOUND: {
        return (a->rebound > b->rebound) - (a->rebound < b->rebound);
    }
    default:
        return 0;
    }
}
struct title_choice title_choice_clone(const struct title_choice *x) {
    struct title_choice copy = *x;
    copy.rest = u32_set_clone(copy.rest);
    return copy;
}
bool title_choice_equal(const struct title_choice *a, const struct title_choice *b) {
    return a->depth == b->depth && u32_option_equal(a->first, b->first) && u32_set_equal(a->rest, b->rest);
}
int title_choice_compare(const struct title_choice *a, const struct title_choice *b) {
    int order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = u32_option_compare(a->first, b->first);
    return order ? order : u32_set_compare(a->rest, b->rest);
}
struct reorder_drop_payload reorder_drop_payload_clone(const struct reorder_drop_payload *x) {
    return *x;
}
bool reorder_drop_payload_equal(const struct reorder_drop_payload *a, const struct reorder_drop_payload *b) {
    return slice_equal(a->item_key, b->item_key) && slice_option_equal(a->before_key, b->before_key) && slice_equal(a->from_list_id, b->from_list_id) && slice_equal(a->to_list_id, b->to_list_id);
}
int reorder_drop_payload_compare(const struct reorder_drop_payload *a, const struct reorder_drop_payload *b) {
    int order = slice_compare(a->item_key, b->item_key);
    if (!order) order = slice_option_compare(a->before_key, b->before_key);
    if (!order) order = slice_compare(a->from_list_id, b->from_list_id);
    return order ? order : slice_compare(a->to_list_id, b->to_list_id);
}
struct scene_item scene_item_clone(const struct scene_item *x) {
    struct scene_item copy = *x;
    copy.children = u32_list_clone(copy.children);
    return copy;
}
bool scene_item_equal(const struct scene_item *a, const struct scene_item *b) {
    return scene_node_equal(&a->node, &b->node) && u32_list_equal(a->children, b->children);
}
int scene_item_compare(const struct scene_item *a, const struct scene_item *b) {
    int order = scene_node_compare(&a->node, &b->node);
    return order ? order : u32_list_compare(a->children, b->children);
}
struct shape_node shape_node_clone(struct shape_node x) {
    return x;
}
bool shape_node_equal(struct shape_node a, struct shape_node b) {
    return a.kind == b.kind && a.tier == b.tier && a.shape_flags == b.shape_flags && a.children == b.children;
}
int shape_node_compare(struct shape_node a, struct shape_node b) {
    int order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.tier > b.tier) - (a.tier < b.tier);
    if (!order) order = (a.shape_flags > b.shape_flags) - (a.shape_flags < b.shape_flags);
    return order ? order : (a.children > b.children) - (a.children < b.children);
}
struct row_slot row_slot_clone(struct row_slot x) {
    return x;
}
bool row_slot_equal(struct row_slot a, struct row_slot b) {
    return a.root == b.root && a.shape_start == b.shape_start && a.shape_end == b.shape_end && a.matched == b.matched;
}
int row_slot_compare(struct row_slot a, struct row_slot b) {
    int order = (a.root > b.root) - (a.root < b.root);
    if (!order) order = (a.shape_start > b.shape_start) - (a.shape_start < b.shape_start);
    if (!order) order = (a.shape_end > b.shape_end) - (a.shape_end < b.shape_end);
    return order ? order : (a.matched > b.matched) - (a.matched < b.matched);
}
struct u32_scene_node_ref_map u32_scene_node_ref_map_clone(struct u32_scene_node_ref_map x) {
    struct u32_scene_node_ref_map copy = COPY(x);
    return copy;
}
bool u32_scene_node_ref_map_equal(struct u32_scene_node_ref_map a, struct u32_scene_node_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && scene_node_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int u32_scene_node_ref_map_compare(struct u32_scene_node_ref_map a, struct u32_scene_node_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : scene_node_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rev_nodes rev_nodes_clone(const struct rev_nodes *x) {
    struct rev_nodes copy = *x;
    switch (copy.kind) {
    case REV_NODES_SORTED:
        copy.sorted.nodes = scene_node_list_clone(copy.sorted.nodes);
        break;
    case REV_NODES_INLINE:
        copy.inline_ = scene_node_list_clone(copy.inline_);
        break;
    case REV_NODES_HEAP:
        copy.heap = u32_scene_node_ref_map_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool rev_nodes_equal(const struct rev_nodes *a, const struct rev_nodes *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REV_NODES_SORTED:
        return scene_node_list_equal(a->sorted.nodes, b->sorted.nodes) && a->sorted.min == b->sorted.min && a->sorted.max == b->sorted.max;
    case REV_NODES_INLINE:
        return scene_node_list_equal(a->inline_, b->inline_);
    case REV_NODES_HEAP:
        return u32_scene_node_ref_map_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int rev_nodes_compare(const struct rev_nodes *a, const struct rev_nodes *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REV_NODES_SORTED: {
        int order = scene_node_list_compare(a->sorted.nodes, b->sorted.nodes);
        if (!order) order = (a->sorted.min > b->sorted.min) - (a->sorted.min < b->sorted.min);
        return order ? order : (a->sorted.max > b->sorted.max) - (a->sorted.max < b->sorted.max);
    }
    case REV_NODES_INLINE: {
        return scene_node_list_compare(a->inline_, b->inline_);
    }
    case REV_NODES_HEAP: {
        return u32_scene_node_ref_map_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct row_pairs_positions row_pairs_positions_clone(const struct row_pairs_positions *x) {
    struct row_pairs_positions copy = *x;
    switch (copy.kind) {
    case ROW_PAIRS_POSITIONS_SORTED:
        copy.sorted = u32_size_pair_list_clone(copy.sorted);
        break;
    default:
        break;
    }
    return copy;
}
bool row_pairs_positions_equal(const struct row_pairs_positions *a, const struct row_pairs_positions *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROW_PAIRS_POSITIONS_SORTED:
        return u32_size_pair_list_equal(a->sorted, b->sorted);
    case ROW_PAIRS_POSITIONS_INDEX:
        return a->index == b->index;
    default:
        return true;
    }
}
int row_pairs_positions_compare(const struct row_pairs_positions *a, const struct row_pairs_positions *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROW_PAIRS_POSITIONS_SORTED: {
        return u32_size_pair_list_compare(a->sorted, b->sorted);
    }
    case ROW_PAIRS_POSITIONS_INDEX: {
        return 0;
    }
    default:
        return 0;
    }
}
struct buckets buckets_clone(const struct buckets *x) {
    struct buckets copy = *x;
    copy.heads = u64_size_map_clone(copy.heads);
    copy.next = size_list_clone(copy.next);
    return copy;
}
bool buckets_equal(const struct buckets *a, const struct buckets *b) {
    return u64_size_pair_x16_equal(&a->inline_, &b->inline_) && a->inline_len == b->inline_len && u64_size_map_equal(a->heads, b->heads) && size_list_equal(a->next, b->next);
}
int buckets_compare(const struct buckets *a, const struct buckets *b) {
    int order = u64_size_pair_x16_compare(&a->inline_, &b->inline_);
    if (!order) order = (a->inline_len > b->inline_len) - (a->inline_len < b->inline_len);
    if (!order) order = u64_size_map_compare(a->heads, b->heads);
    return order ? order : size_list_compare(a->next, b->next);
}
struct selection_payload_plan_value selection_payload_plan_value_clone(const struct selection_payload_plan_value *x) {
    struct selection_payload_plan_value copy = *x;
    copy.fragments = plan_value_list_clone(copy.fragments);
    return copy;
}
bool selection_payload_plan_value_equal(const struct selection_payload_plan_value *a, const struct selection_payload_plan_value *b) {
    return slice_equal(a->text, b->text) && slice_option_equal(a->replacement, b->replacement) && u32_x2_equal(&a->offsets, &b->offsets) && slice_equal(a->direction, b->direction) && slice_option_equal(a->name, b->name) && plan_value_list_equal(a->fragments, b->fragments);
}
int selection_payload_plan_value_compare(const struct selection_payload_plan_value *a, const struct selection_payload_plan_value *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->replacement, b->replacement);
    if (!order) order = u32_x2_compare(&a->offsets, &b->offsets);
    if (!order) order = slice_compare(a->direction, b->direction);
    if (!order) order = slice_option_compare(a->name, b->name);
    return order ? order : plan_value_list_compare(a->fragments, b->fragments);
}
struct selection_payload_unit selection_payload_unit_clone(const struct selection_payload_unit *x) {
    return *x;
}
bool selection_payload_unit_equal(const struct selection_payload_unit *a, const struct selection_payload_unit *b) {
    return slice_equal(a->text, b->text) && slice_option_equal(a->replacement, b->replacement) && u32_x2_equal(&a->offsets, &b->offsets) && slice_equal(a->direction, b->direction) && slice_option_equal(a->name, b->name);
}
int selection_payload_unit_compare(const struct selection_payload_unit *a, const struct selection_payload_unit *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->replacement, b->replacement);
    if (!order) order = u32_x2_compare(&a->offsets, &b->offsets);
    if (!order) order = slice_compare(a->direction, b->direction);
    return order ? order : slice_option_compare(a->name, b->name);
}
struct sides_texts sides_texts_clone(const struct sides_texts *x) {
    struct sides_texts copy = *x;
    copy.utf8 = u8_list_clone(copy.utf8);
    return copy;
}
bool sides_texts_equal(const struct sides_texts *a, const struct sides_texts *b) {
    return u8_list_equal(a->utf8, b->utf8) && slice_option_equal(a->validated, b->validated);
}
int sides_texts_compare(const struct sides_texts *a, const struct sides_texts *b) {
    int order = u8_list_compare(a->utf8, b->utf8);
    return order ? order : slice_option_compare(a->validated, b->validated);
}
struct sides_runs sides_runs_clone(const struct sides_runs *x) {
    struct sides_runs copy = *x;
    switch (copy.kind) {
    case SIDES_RUNS_MANY:
        copy.many = u32_u32_pair_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool sides_runs_equal(const struct sides_runs *a, const struct sides_runs *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SIDES_RUNS_SINGLE:
        return u32_u32_pair_x1_equal(&a->single, &b->single);
    case SIDES_RUNS_MANY:
        return u32_u32_pair_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int sides_runs_compare(const struct sides_runs *a, const struct sides_runs *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SIDES_RUNS_SINGLE: {
        return u32_u32_pair_x1_compare(&a->single, &b->single);
    }
    case SIDES_RUNS_MANY: {
        return u32_u32_pair_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct gone_set gone_set_clone(const struct gone_set *x) {
    struct gone_set copy = *x;
    copy.sorted = u32_list_clone(copy.sorted);
    copy.runs = sides_runs_clone(&copy.runs);
    copy.bits = u64_list_clone(copy.bits);
    return copy;
}
bool gone_set_equal(const struct gone_set *a, const struct gone_set *b) {
    return u32_list_equal(a->sorted, b->sorted) && sides_runs_equal(&a->runs, &b->runs) && u64_list_equal(a->bits, b->bits);
}
int gone_set_compare(const struct gone_set *a, const struct gone_set *b) {
    int order = u32_list_compare(a->sorted, b->sorted);
    if (!order) order = sides_runs_compare(&a->runs, &b->runs);
    return order ? order : u64_list_compare(a->bits, b->bits);
}
struct sides_feed sides_feed_clone(const struct sides_feed *x) {
    return *x;
}
bool sides_feed_equal(const struct sides_feed *a, const struct sides_feed *b) {
    return (a->first == b->first || (a->first && b->first && scene_revision_equal(a->first, b->first))) && (a->second == b->second || (a->second && b->second && scene_sides_equal(a->second, b->second))) && unit_slice_result_equal(&a->third, &b->third);
}
int sides_feed_compare(const struct sides_feed *a, const struct sides_feed *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : scene_revision_compare(a->first, b->first));
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : scene_sides_compare(a->second, b->second));
    return order ? order : unit_slice_result_compare(&a->third, &b->third);
}
struct decode decode_clone(const struct decode *x) {
    struct decode copy = *x;
    copy.sides = scene_sides_clone(&copy.sides);
    return copy;
}
bool decode_equal(const struct decode *a, const struct decode *b) {
    return (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision))) && slice_option_equal(a->utf8_str, b->utf8_str) && scene_sides_equal(&a->sides, &b->sides) && unit_slice_result_equal(&a->result, &b->result);
}
int decode_compare(const struct decode *a, const struct decode *b) {
    int order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    if (!order) order = slice_option_compare(a->utf8_str, b->utf8_str);
    if (!order) order = scene_sides_compare(&a->sides, &b->sides);
    return order ? order : unit_slice_result_compare(&a->result, &b->result);
}
struct validate_sides validate_sides_clone(const struct validate_sides *x) {
    return *x;
}
bool validate_sides_equal(const struct validate_sides *a, const struct validate_sides *b) {
    return (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision))) && slice_option_equal(a->utf8_str, b->utf8_str) && a->present_mask == b->present_mask && unit_slice_result_equal(&a->result, &b->result);
}
int validate_sides_compare(const struct validate_sides *a, const struct validate_sides *b) {
    int order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    if (!order) order = slice_option_compare(a->utf8_str, b->utf8_str);
    if (!order) order = (a->present_mask > b->present_mask) - (a->present_mask < b->present_mask);
    return order ? order : unit_slice_result_compare(&a->result, &b->result);
}
struct diff_encode diff_encode_clone(const struct diff_encode *x) {
    struct diff_encode copy = *x;
    copy.wiped_runs = u32_u32_pair_list_clone(copy.wiped_runs);
    return copy;
}
bool diff_encode_equal(const struct diff_encode *a, const struct diff_encode *b) {
    return (a->old == b->old || (a->old && b->old && scene_sides_equal(a->old, b->old))) && (a->new == b->new || (a->new && b->new && scene_sides_equal(a->new, b->new))) && u32_u32_pair_list_equal(a->wiped_runs, b->wiped_runs) && (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision))) && unit_slice_result_equal(&a->result, &b->result);
}
int diff_encode_compare(const struct diff_encode *a, const struct diff_encode *b) {
    int order = (!a->old || !b->old ? !!a->old - !!b->old : scene_sides_compare(a->old, b->old));
    if (!order) order = (!a->new || !b->new ? !!a->new - !!b->new : scene_sides_compare(a->new, b->new));
    if (!order) order = u32_u32_pair_list_compare(a->wiped_runs, b->wiped_runs);
    if (!order) order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    return order ? order : unit_slice_result_compare(&a->result, &b->result);
}
struct sides_pass sides_pass_clone(const struct sides_pass *x) {
    struct sides_pass copy = *x;
    copy.removals = removal_list_clone(copy.removals);
    return copy;
}
bool sides_pass_equal(const struct sides_pass *a, const struct sides_pass *b) {
    return (a->held == b->held || (a->held && b->held && scene_sides_equal(a->held, b->held)))
        && (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision)))
        && slice_option_equal(a->utf8_str, b->utf8_str)
        && removal_list_equal(a->removals, b->removals)
        && a->removal_mask == b->removal_mask
        && a->active_mask == b->active_mask
        && (a->gone == b->gone || (a->gone && b->gone && gone_set_equal(a->gone, b->gone)))
        && a->after == b->after
        && a->commit == b->commit
        && unit_slice_result_equal(&a->result, &b->result)
#if EXACT_CANVAS_MEASURE
        && (a->touched == b->touched || (a->touched && b->touched && (*a->touched) == (*b->touched)))
#endif
        ;
}
int sides_pass_compare(const struct sides_pass *a, const struct sides_pass *b) {
    int order = 0;
    if (!order) order = (!a->held || !b->held ? !!a->held - !!b->held : scene_sides_compare(a->held, b->held));
    if (!order) order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    if (!order) order = slice_option_compare(a->utf8_str, b->utf8_str);
    if (!order) order = removal_list_compare(a->removals, b->removals);
    if (!order) order = (a->removal_mask > b->removal_mask) - (a->removal_mask < b->removal_mask);
    if (!order) order = (a->active_mask > b->active_mask) - (a->active_mask < b->active_mask);
    if (!order) order = (!a->gone || !b->gone ? !!a->gone - !!b->gone : gone_set_compare(a->gone, b->gone));
    if (!order) order = 0;
    if (!order) order = (a->commit > b->commit) - (a->commit < b->commit);
    if (!order) order = unit_slice_result_compare(&a->result, &b->result);
#if EXACT_CANVAS_MEASURE
    if (!order) order = (!a->touched || !b->touched ? !!a->touched - !!b->touched : ((*a->touched) > (*b->touched)) - ((*a->touched) < (*b->touched)));
#endif
    return order;
}
struct ancestry ancestry_clone(const struct ancestry *x) {
    return *x;
}
bool ancestry_equal(const struct ancestry *a, const struct ancestry *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ANCESTRY_SEEN_FROM:
        return a->seen_from == b->seen_from;
    default:
        return true;
    }
}
int ancestry_compare(const struct ancestry *a, const struct ancestry *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ANCESTRY_SEEN_FROM: {
        return (a->seen_from > b->seen_from) - (a->seen_from < b->seen_from);
    }
    default:
        return 0;
    }
}
struct in_place in_place_clone(const struct in_place *x) {
    return *x;
}
bool in_place_equal(const struct in_place *a, const struct in_place *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case IN_PLACE_INLINE:
        return u32_x32_equal(&a->inline_, &b->inline_);
    default:
        return true;
    }
}
int in_place_compare(const struct in_place *a, const struct in_place *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case IN_PLACE_INLINE: {
        return u32_x32_compare(&a->inline_, &b->inline_);
    }
    default:
        return 0;
    }
}
struct stacking stacking_clone(const struct stacking *x) {
    struct stacking copy = *x;
    copy.value = paint_order_own_potentials_pair_list_clone(copy.value);
    return copy;
}
bool stacking_equal(const struct stacking *a, const struct stacking *b) {
    return paint_order_own_potentials_pair_list_equal(a->value, b->value);
}
int stacking_compare(const struct stacking *a, const struct stacking *b) {
    return paint_order_own_potentials_pair_list_compare(a->value, b->value);
}
struct stacking_inputs stacking_inputs_clone(struct stacking_inputs x) {
    return x;
}
bool stacking_inputs_equal(struct stacking_inputs a, struct stacking_inputs b) {
    return paint_order_own_equal(a.first, b.first) && a.second == b.second;
}
int stacking_inputs_compare(struct stacking_inputs a, struct stacking_inputs b) {
    int order = paint_order_own_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct walk_facts walk_facts_clone(const struct walk_facts *x) {
    return *x;
}
bool walk_facts_equal(const struct walk_facts *a, const struct walk_facts *b) {
    return (a->work == b->work || (a->work && b->work && size_x3_equal(a->work, b->work)));
}
int walk_facts_compare(const struct walk_facts *a, const struct walk_facts *b) {
    return (!a->work || !b->work ? !!a->work - !!b->work : size_x3_compare(a->work, b->work));
}
struct history_swipe_payload history_swipe_payload_clone(const struct history_swipe_payload *x) {
    return *x;
}
bool history_swipe_payload_equal(const struct history_swipe_payload *a, const struct history_swipe_payload *b) {
    return a->x == b->x && a->y == b->y && a->amount == b->amount && slice_equal(a->phase, b->phase) && slice_equal(a->direction, b->direction);
}
int history_swipe_payload_compare(const struct history_swipe_payload *a, const struct history_swipe_payload *b) {
    int order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->amount > b->amount) - (a->amount < b->amount);
    if (!order) order = slice_compare(a->phase, b->phase);
    return order ? order : slice_compare(a->direction, b->direction);
}
struct wheel_payload wheel_payload_clone(const struct wheel_payload *x) {
    return *x;
}
bool wheel_payload_equal(const struct wheel_payload *a, const struct wheel_payload *b) {
    return a->x == b->x && a->y == b->y && a->dx == b->dx && a->dy == b->dy && a->mode == b->mode && a->flags == b->flags && slice_equal(a->phase, b->phase) && a->momentum == b->momentum;
}
int wheel_payload_compare(const struct wheel_payload *a, const struct wheel_payload *b) {
    int order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->y > b->y) - (a->y < b->y);
    if (!order) order = (a->dx > b->dx) - (a->dx < b->dx);
    if (!order) order = (a->dy > b->dy) - (a->dy < b->dy);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    if (!order) order = slice_compare(a->phase, b->phase);
    return order ? order : (a->momentum > b->momentum) - (a->momentum < b->momentum);
}
struct wheel_kind wheel_kind_clone(struct wheel_kind x) {
    return x;
}
bool wheel_kind_equal(struct wheel_kind a, struct wheel_kind b) {
    return a.discrete == b.discrete && a.mode == b.mode && a.flags == b.flags && a.momentum == b.momentum;
}
int wheel_kind_compare(struct wheel_kind a, struct wheel_kind b) {
    int order = (a.discrete > b.discrete) - (a.discrete < b.discrete);
    if (!order) order = (a.mode > b.mode) - (a.mode < b.mode);
    if (!order) order = (a.flags > b.flags) - (a.flags < b.flags);
    return order ? order : (a.momentum > b.momentum) - (a.momentum < b.momentum);
}
struct u32_transition_timing_pair_list u32_transition_timing_pair_list_clone(struct u32_transition_timing_pair_list x) {
    struct u32_transition_timing_pair_list copy = COPY(x);
    return copy;
}
bool u32_transition_timing_pair_list_equal(struct u32_transition_timing_pair_list a, struct u32_transition_timing_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_transition_timing_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_transition_timing_pair_list_compare(struct u32_transition_timing_pair_list a, struct u32_transition_timing_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_transition_timing_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_transition_timing_pair u32_transition_timing_pair_clone(const struct u32_transition_timing_pair *x) {
    return *x;
}
bool u32_transition_timing_pair_equal(const struct u32_transition_timing_pair *a, const struct u32_transition_timing_pair *b) {
    return a->first == b->first && transition_timing_equal(&a->second, &b->second);
}
int u32_transition_timing_pair_compare(const struct u32_transition_timing_pair *a, const struct u32_transition_timing_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : transition_timing_compare(&a->second, &b->second);
}
struct scene_text_slice_pair scene_text_slice_pair_clone(const struct scene_text_slice_pair *x) {
    return *x;
}
bool scene_text_slice_pair_equal(const struct scene_text_slice_pair *a, const struct scene_text_slice_pair *b) {
    return scene_text_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_text_slice_pair_compare(const struct scene_text_slice_pair *a, const struct scene_text_slice_pair *b) {
    int order = scene_text_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_label_slice_pair scene_label_slice_pair_clone(const struct scene_label_slice_pair *x) {
    return *x;
}
bool scene_label_slice_pair_equal(const struct scene_label_slice_pair *a, const struct scene_label_slice_pair *b) {
    return scene_label_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_label_slice_pair_compare(const struct scene_label_slice_pair *a, const struct scene_label_slice_pair *b) {
    int order = scene_label_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_authored_slice_pair scene_authored_slice_pair_clone(const struct scene_authored_slice_pair *x) {
    return *x;
}
bool scene_authored_slice_pair_equal(const struct scene_authored_slice_pair *a, const struct scene_authored_slice_pair *b) {
    return scene_authored_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_authored_slice_pair_compare(const struct scene_authored_slice_pair *a, const struct scene_authored_slice_pair *b) {
    int order = scene_authored_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_font_slice_pair scene_font_slice_pair_clone(const struct scene_font_slice_pair *x) {
    return *x;
}
bool scene_font_slice_pair_equal(const struct scene_font_slice_pair *a, const struct scene_font_slice_pair *b) {
    return scene_font_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_font_slice_pair_compare(const struct scene_font_slice_pair *a, const struct scene_font_slice_pair *b) {
    int order = scene_font_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct slop_slice_pair slop_slice_pair_clone(const struct slop_slice_pair *x) {
    return *x;
}
bool slop_slice_pair_equal(const struct slop_slice_pair *a, const struct slop_slice_pair *b) {
    return slop_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int slop_slice_pair_compare(const struct slop_slice_pair *a, const struct slop_slice_pair *b) {
    int order = slop_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_entry_slice_pair scene_entry_slice_pair_clone(const struct scene_entry_slice_pair *x) {
    return *x;
}
bool scene_entry_slice_pair_equal(const struct scene_entry_slice_pair *a, const struct scene_entry_slice_pair *b) {
    return scene_entry_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_entry_slice_pair_compare(const struct scene_entry_slice_pair *a, const struct scene_entry_slice_pair *b) {
    int order = scene_entry_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_site_slice_pair scene_site_slice_pair_clone(const struct scene_site_slice_pair *x) {
    return *x;
}
bool scene_site_slice_pair_equal(const struct scene_site_slice_pair *a, const struct scene_site_slice_pair *b) {
    return scene_site_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_site_slice_pair_compare(const struct scene_site_slice_pair *a, const struct scene_site_slice_pair *b) {
    int order = scene_site_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_paint_slice_pair scene_paint_slice_pair_clone(const struct scene_paint_slice_pair *x) {
    return *x;
}
bool scene_paint_slice_pair_equal(const struct scene_paint_slice_pair *a, const struct scene_paint_slice_pair *b) {
    return scene_paint_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_paint_slice_pair_compare(const struct scene_paint_slice_pair *a, const struct scene_paint_slice_pair *b) {
    int order = scene_paint_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_paint_order_slice_pair scene_paint_order_slice_pair_clone(const struct scene_paint_order_slice_pair *x) {
    return *x;
}
bool scene_paint_order_slice_pair_equal(const struct scene_paint_order_slice_pair *a, const struct scene_paint_order_slice_pair *b) {
    return scene_paint_order_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_paint_order_slice_pair_compare(const struct scene_paint_order_slice_pair *a, const struct scene_paint_order_slice_pair *b) {
    int order = scene_paint_order_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct text_colour_slice_pair text_colour_slice_pair_clone(const struct text_colour_slice_pair *x) {
    return *x;
}
bool text_colour_slice_pair_equal(const struct text_colour_slice_pair *a, const struct text_colour_slice_pair *b) {
    return text_colour_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int text_colour_slice_pair_compare(const struct text_colour_slice_pair *a, const struct text_colour_slice_pair *b) {
    int order = text_colour_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct clip_rect_slice_pair clip_rect_slice_pair_clone(const struct clip_rect_slice_pair *x) {
    return *x;
}
bool clip_rect_slice_pair_equal(const struct clip_rect_slice_pair *a, const struct clip_rect_slice_pair *b) {
    return clip_rect_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int clip_rect_slice_pair_compare(const struct clip_rect_slice_pair *a, const struct clip_rect_slice_pair *b) {
    int order = clip_rect_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct heading_slice_pair heading_slice_pair_clone(const struct heading_slice_pair *x) {
    return *x;
}
bool heading_slice_pair_equal(const struct heading_slice_pair *a, const struct heading_slice_pair *b) {
    return heading_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int heading_slice_pair_compare(const struct heading_slice_pair *a, const struct heading_slice_pair *b) {
    int order = heading_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_text_style_slice_pair scene_text_style_slice_pair_clone(const struct scene_text_style_slice_pair *x) {
    return *x;
}
bool scene_text_style_slice_pair_equal(const struct scene_text_style_slice_pair *a, const struct scene_text_style_slice_pair *b) {
    return scene_text_style_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_text_style_slice_pair_compare(const struct scene_text_style_slice_pair *a, const struct scene_text_style_slice_pair *b) {
    int order = scene_text_style_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct image_source_slice_pair image_source_slice_pair_clone(const struct image_source_slice_pair *x) {
    return *x;
}
bool image_source_slice_pair_equal(const struct image_source_slice_pair *a, const struct image_source_slice_pair *b) {
    return image_source_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int image_source_slice_pair_compare(const struct image_source_slice_pair *a, const struct image_source_slice_pair *b) {
    int order = image_source_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct image_style_slice_pair image_style_slice_pair_clone(const struct image_style_slice_pair *x) {
    return *x;
}
bool image_style_slice_pair_equal(const struct image_style_slice_pair *a, const struct image_style_slice_pair *b) {
    return image_style_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int image_style_slice_pair_compare(const struct image_style_slice_pair *a, const struct image_style_slice_pair *b) {
    int order = image_style_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct field_hints_slice_pair field_hints_slice_pair_clone(const struct field_hints_slice_pair *x) {
    return *x;
}
bool field_hints_slice_pair_equal(const struct field_hints_slice_pair *a, const struct field_hints_slice_pair *b) {
    return field_hints_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int field_hints_slice_pair_compare(const struct field_hints_slice_pair *a, const struct field_hints_slice_pair *b) {
    int order = field_hints_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_dialog_slice_pair scene_dialog_slice_pair_clone(const struct scene_dialog_slice_pair *x) {
    return *x;
}
bool scene_dialog_slice_pair_equal(const struct scene_dialog_slice_pair *a, const struct scene_dialog_slice_pair *b) {
    return scene_dialog_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_dialog_slice_pair_compare(const struct scene_dialog_slice_pair *a, const struct scene_dialog_slice_pair *b) {
    int order = scene_dialog_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct dialog_part_slice_pair dialog_part_slice_pair_clone(const struct dialog_part_slice_pair *x) {
    return *x;
}
bool dialog_part_slice_pair_equal(const struct dialog_part_slice_pair *a, const struct dialog_part_slice_pair *b) {
    return dialog_part_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int dialog_part_slice_pair_compare(const struct dialog_part_slice_pair *a, const struct dialog_part_slice_pair *b) {
    int order = dialog_part_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_invocation_slice_pair scene_invocation_slice_pair_clone(const struct scene_invocation_slice_pair *x) {
    return *x;
}
bool scene_invocation_slice_pair_equal(const struct scene_invocation_slice_pair *a, const struct scene_invocation_slice_pair *b) {
    return scene_invocation_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_invocation_slice_pair_compare(const struct scene_invocation_slice_pair *a, const struct scene_invocation_slice_pair *b) {
    int order = scene_invocation_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_effect_slice_pair scene_effect_slice_pair_clone(const struct scene_effect_slice_pair *x) {
    return *x;
}
bool scene_effect_slice_pair_equal(const struct scene_effect_slice_pair *a, const struct scene_effect_slice_pair *b) {
    return scene_effect_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_effect_slice_pair_compare(const struct scene_effect_slice_pair *a, const struct scene_effect_slice_pair *b) {
    int order = scene_effect_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct snap_port_slice_pair snap_port_slice_pair_clone(const struct snap_port_slice_pair *x) {
    return *x;
}
bool snap_port_slice_pair_equal(const struct snap_port_slice_pair *a, const struct snap_port_slice_pair *b) {
    return snap_port_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int snap_port_slice_pair_compare(const struct snap_port_slice_pair *a, const struct snap_port_slice_pair *b) {
    int order = snap_port_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct snap_area_slice_pair snap_area_slice_pair_clone(const struct snap_area_slice_pair *x) {
    return *x;
}
bool snap_area_slice_pair_equal(const struct snap_area_slice_pair *a, const struct snap_area_slice_pair *b) {
    return snap_area_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int snap_area_slice_pair_compare(const struct snap_area_slice_pair *a, const struct snap_area_slice_pair *b) {
    int order = snap_area_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_href_slice_pair scene_href_slice_pair_clone(const struct scene_href_slice_pair *x) {
    return *x;
}
bool scene_href_slice_pair_equal(const struct scene_href_slice_pair *a, const struct scene_href_slice_pair *b) {
    return scene_href_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_href_slice_pair_compare(const struct scene_href_slice_pair *a, const struct scene_href_slice_pair *b) {
    int order = scene_href_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct gesture_slice_pair gesture_slice_pair_clone(const struct gesture_slice_pair *x) {
    return *x;
}
bool gesture_slice_pair_equal(const struct gesture_slice_pair *a, const struct gesture_slice_pair *b) {
    return gesture_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int gesture_slice_pair_compare(const struct gesture_slice_pair *a, const struct gesture_slice_pair *b) {
    int order = gesture_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct reorder_slice_pair reorder_slice_pair_clone(const struct reorder_slice_pair *x) {
    return *x;
}
bool reorder_slice_pair_equal(const struct reorder_slice_pair *a, const struct reorder_slice_pair *b) {
    return reorder_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int reorder_slice_pair_compare(const struct reorder_slice_pair *a, const struct reorder_slice_pair *b) {
    int order = reorder_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct chrome_slice_pair chrome_slice_pair_clone(const struct chrome_slice_pair *x) {
    return *x;
}
bool chrome_slice_pair_equal(const struct chrome_slice_pair *a, const struct chrome_slice_pair *b) {
    return chrome_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int chrome_slice_pair_compare(const struct chrome_slice_pair *a, const struct chrome_slice_pair *b) {
    int order = chrome_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct chrome_item_slice_pair chrome_item_slice_pair_clone(const struct chrome_item_slice_pair *x) {
    return *x;
}
bool chrome_item_slice_pair_equal(const struct chrome_item_slice_pair *a, const struct chrome_item_slice_pair *b) {
    return chrome_item_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int chrome_item_slice_pair_compare(const struct chrome_item_slice_pair *a, const struct chrome_item_slice_pair *b) {
    int order = chrome_item_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct viewport_fit_slice_pair viewport_fit_slice_pair_clone(const struct viewport_fit_slice_pair *x) {
    return *x;
}
bool viewport_fit_slice_pair_equal(const struct viewport_fit_slice_pair *a, const struct viewport_fit_slice_pair *b) {
    return viewport_fit_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int viewport_fit_slice_pair_compare(const struct viewport_fit_slice_pair *a, const struct viewport_fit_slice_pair *b) {
    int order = viewport_fit_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_covered_slice_pair scene_covered_slice_pair_clone(struct scene_covered_slice_pair x) {
    return x;
}
bool scene_covered_slice_pair_equal(struct scene_covered_slice_pair a, struct scene_covered_slice_pair b) {
    return scene_covered_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int scene_covered_slice_pair_compare(struct scene_covered_slice_pair a, struct scene_covered_slice_pair b) {
    int order = scene_covered_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct video_media_slice_pair video_media_slice_pair_clone(const struct video_media_slice_pair *x) {
    return *x;
}
bool video_media_slice_pair_equal(const struct video_media_slice_pair *a, const struct video_media_slice_pair *b) {
    return video_media_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int video_media_slice_pair_compare(const struct video_media_slice_pair *a, const struct video_media_slice_pair *b) {
    int order = video_media_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct native_view_data_slice_pair native_view_data_slice_pair_clone(const struct native_view_data_slice_pair *x) {
    return *x;
}
bool native_view_data_slice_pair_equal(const struct native_view_data_slice_pair *a, const struct native_view_data_slice_pair *b) {
    return native_view_data_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int native_view_data_slice_pair_compare(const struct native_view_data_slice_pair *a, const struct native_view_data_slice_pair *b) {
    int order = native_view_data_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_material_slice_pair scene_material_slice_pair_clone(const struct scene_material_slice_pair *x) {
    return *x;
}
bool scene_material_slice_pair_equal(const struct scene_material_slice_pair *a, const struct scene_material_slice_pair *b) {
    return scene_material_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_material_slice_pair_compare(const struct scene_material_slice_pair *a, const struct scene_material_slice_pair *b) {
    int order = scene_material_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct tab_bar_slice_pair tab_bar_slice_pair_clone(const struct tab_bar_slice_pair *x) {
    return *x;
}
bool tab_bar_slice_pair_equal(const struct tab_bar_slice_pair *a, const struct tab_bar_slice_pair *b) {
    return tab_bar_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int tab_bar_slice_pair_compare(const struct tab_bar_slice_pair *a, const struct tab_bar_slice_pair *b) {
    int order = tab_bar_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct tab_bar_accessory_slice_pair tab_bar_accessory_slice_pair_clone(const struct tab_bar_accessory_slice_pair *x) {
    return *x;
}
bool tab_bar_accessory_slice_pair_equal(const struct tab_bar_accessory_slice_pair *a, const struct tab_bar_accessory_slice_pair *b) {
    return tab_bar_accessory_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int tab_bar_accessory_slice_pair_compare(const struct tab_bar_accessory_slice_pair *a, const struct tab_bar_accessory_slice_pair *b) {
    int order = tab_bar_accessory_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct tab_bar_item_slice_pair tab_bar_item_slice_pair_clone(const struct tab_bar_item_slice_pair *x) {
    return *x;
}
bool tab_bar_item_slice_pair_equal(const struct tab_bar_item_slice_pair *a, const struct tab_bar_item_slice_pair *b) {
    return tab_bar_item_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int tab_bar_item_slice_pair_compare(const struct tab_bar_item_slice_pair *a, const struct tab_bar_item_slice_pair *b) {
    int order = tab_bar_item_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_box_shadow_slice_pair scene_box_shadow_slice_pair_clone(struct scene_box_shadow_slice_pair x) {
    return x;
}
bool scene_box_shadow_slice_pair_equal(struct scene_box_shadow_slice_pair a, struct scene_box_shadow_slice_pair b) {
    return scene_box_shadow_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int scene_box_shadow_slice_pair_compare(struct scene_box_shadow_slice_pair a, struct scene_box_shadow_slice_pair b) {
    int order = scene_box_shadow_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct transform_slice_pair transform_slice_pair_clone(const struct transform_slice_pair *x) {
    return *x;
}
bool transform_slice_pair_equal(const struct transform_slice_pair *a, const struct transform_slice_pair *b) {
    return transform_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int transform_slice_pair_compare(const struct transform_slice_pair *a, const struct transform_slice_pair *b) {
    int order = transform_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct menu_command_slice_pair menu_command_slice_pair_clone(const struct menu_command_slice_pair *x) {
    return *x;
}
bool menu_command_slice_pair_equal(const struct menu_command_slice_pair *a, const struct menu_command_slice_pair *b) {
    return menu_command_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int menu_command_slice_pair_compare(const struct menu_command_slice_pair *a, const struct menu_command_slice_pair *b) {
    int order = menu_command_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct form_control_slice_pair form_control_slice_pair_clone(const struct form_control_slice_pair *x) {
    return *x;
}
bool form_control_slice_pair_equal(const struct form_control_slice_pair *a, const struct form_control_slice_pair *b) {
    return form_control_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int form_control_slice_pair_compare(const struct form_control_slice_pair *a, const struct form_control_slice_pair *b) {
    int order = form_control_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct shortcut_slice_pair shortcut_slice_pair_clone(const struct shortcut_slice_pair *x) {
    return *x;
}
bool shortcut_slice_pair_equal(const struct shortcut_slice_pair *a, const struct shortcut_slice_pair *b) {
    return shortcut_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int shortcut_slice_pair_compare(const struct shortcut_slice_pair *a, const struct shortcut_slice_pair *b) {
    int order = shortcut_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct context_menu_slice_pair context_menu_slice_pair_clone(const struct context_menu_slice_pair *x) {
    return *x;
}
bool context_menu_slice_pair_equal(const struct context_menu_slice_pair *a, const struct context_menu_slice_pair *b) {
    return context_menu_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int context_menu_slice_pair_compare(const struct context_menu_slice_pair *a, const struct context_menu_slice_pair *b) {
    int order = context_menu_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct document_title_slice_pair document_title_slice_pair_clone(const struct document_title_slice_pair *x) {
    return *x;
}
bool document_title_slice_pair_equal(const struct document_title_slice_pair *a, const struct document_title_slice_pair *b) {
    return document_title_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int document_title_slice_pair_compare(const struct document_title_slice_pair *a, const struct document_title_slice_pair *b) {
    int order = document_title_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_colour_scope_slice_pair scene_colour_scope_slice_pair_clone(const struct scene_colour_scope_slice_pair *x) {
    return *x;
}
bool scene_colour_scope_slice_pair_equal(const struct scene_colour_scope_slice_pair *a, const struct scene_colour_scope_slice_pair *b) {
    return scene_colour_scope_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_colour_scope_slice_pair_compare(const struct scene_colour_scope_slice_pair *a, const struct scene_colour_scope_slice_pair *b) {
    int order = scene_colour_scope_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct vector_paint_slice_pair vector_paint_slice_pair_clone(const struct vector_paint_slice_pair *x) {
    return *x;
}
bool vector_paint_slice_pair_equal(const struct vector_paint_slice_pair *a, const struct vector_paint_slice_pair *b) {
    return vector_paint_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int vector_paint_slice_pair_compare(const struct vector_paint_slice_pair *a, const struct vector_paint_slice_pair *b) {
    int order = vector_paint_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scroll_extent_slice_pair scroll_extent_slice_pair_clone(const struct scroll_extent_slice_pair *x) {
    return *x;
}
bool scroll_extent_slice_pair_equal(const struct scroll_extent_slice_pair *a, const struct scroll_extent_slice_pair *b) {
    return scroll_extent_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scroll_extent_slice_pair_compare(const struct scroll_extent_slice_pair *a, const struct scroll_extent_slice_pair *b) {
    int order = scroll_extent_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct glyph_lines_slice_pair glyph_lines_slice_pair_clone(const struct glyph_lines_slice_pair *x) {
    return *x;
}
bool glyph_lines_slice_pair_equal(const struct glyph_lines_slice_pair *a, const struct glyph_lines_slice_pair *b) {
    return glyph_lines_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int glyph_lines_slice_pair_compare(const struct glyph_lines_slice_pair *a, const struct glyph_lines_slice_pair *b) {
    int order = glyph_lines_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct field_insets_slice_pair field_insets_slice_pair_clone(const struct field_insets_slice_pair *x) {
    return *x;
}
bool field_insets_slice_pair_equal(const struct field_insets_slice_pair *a, const struct field_insets_slice_pair *b) {
    return field_insets_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int field_insets_slice_pair_compare(const struct field_insets_slice_pair *a, const struct field_insets_slice_pair *b) {
    int order = field_insets_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct web_view_source_slice_pair web_view_source_slice_pair_clone(const struct web_view_source_slice_pair *x) {
    return *x;
}
bool web_view_source_slice_pair_equal(const struct web_view_source_slice_pair *a, const struct web_view_source_slice_pair *b) {
    return web_view_source_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int web_view_source_slice_pair_compare(const struct web_view_source_slice_pair *a, const struct web_view_source_slice_pair *b) {
    int order = web_view_source_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct advisory_title_slice_pair advisory_title_slice_pair_clone(const struct advisory_title_slice_pair *x) {
    return *x;
}
bool advisory_title_slice_pair_equal(const struct advisory_title_slice_pair *a, const struct advisory_title_slice_pair *b) {
    return advisory_title_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int advisory_title_slice_pair_compare(const struct advisory_title_slice_pair *a, const struct advisory_title_slice_pair *b) {
    int order = advisory_title_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct pointer_target_slice_pair pointer_target_slice_pair_clone(const struct pointer_target_slice_pair *x) {
    return *x;
}
bool pointer_target_slice_pair_equal(const struct pointer_target_slice_pair *a, const struct pointer_target_slice_pair *b) {
    return pointer_target_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int pointer_target_slice_pair_compare(const struct pointer_target_slice_pair *a, const struct pointer_target_slice_pair *b) {
    int order = pointer_target_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_drag_offer_slice_pair scene_drag_offer_slice_pair_clone(const struct scene_drag_offer_slice_pair *x) {
    return *x;
}
bool scene_drag_offer_slice_pair_equal(const struct scene_drag_offer_slice_pair *a, const struct scene_drag_offer_slice_pair *b) {
    return scene_drag_offer_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_drag_offer_slice_pair_compare(const struct scene_drag_offer_slice_pair *a, const struct scene_drag_offer_slice_pair *b) {
    int order = scene_drag_offer_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct drop_target_slice_pair drop_target_slice_pair_clone(const struct drop_target_slice_pair *x) {
    return *x;
}
bool drop_target_slice_pair_equal(const struct drop_target_slice_pair *a, const struct drop_target_slice_pair *b) {
    return drop_target_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int drop_target_slice_pair_compare(const struct drop_target_slice_pair *a, const struct drop_target_slice_pair *b) {
    int order = drop_target_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct press_cue_slice_pair press_cue_slice_pair_clone(const struct press_cue_slice_pair *x) {
    return *x;
}
bool press_cue_slice_pair_equal(const struct press_cue_slice_pair *a, const struct press_cue_slice_pair *b) {
    return press_cue_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int press_cue_slice_pair_compare(const struct press_cue_slice_pair *a, const struct press_cue_slice_pair *b) {
    int order = press_cue_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct foreground_blur_slice_pair foreground_blur_slice_pair_clone(const struct foreground_blur_slice_pair *x) {
    return *x;
}
bool foreground_blur_slice_pair_equal(const struct foreground_blur_slice_pair *a, const struct foreground_blur_slice_pair *b) {
    return foreground_blur_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int foreground_blur_slice_pair_compare(const struct foreground_blur_slice_pair *a, const struct foreground_blur_slice_pair *b) {
    int order = foreground_blur_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scroll_edge_slice_pair scroll_edge_slice_pair_clone(const struct scroll_edge_slice_pair *x) {
    return *x;
}
bool scroll_edge_slice_pair_equal(const struct scroll_edge_slice_pair *a, const struct scroll_edge_slice_pair *b) {
    return scroll_edge_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scroll_edge_slice_pair_compare(const struct scroll_edge_slice_pair *a, const struct scroll_edge_slice_pair *b) {
    int order = scroll_edge_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_refresh_slice_pair scene_refresh_slice_pair_clone(const struct scene_refresh_slice_pair *x) {
    return *x;
}
bool scene_refresh_slice_pair_equal(const struct scene_refresh_slice_pair *a, const struct scene_refresh_slice_pair *b) {
    return scene_refresh_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_refresh_slice_pair_compare(const struct scene_refresh_slice_pair *a, const struct scene_refresh_slice_pair *b) {
    int order = scene_refresh_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct press_feedback_slice_pair press_feedback_slice_pair_clone(const struct press_feedback_slice_pair *x) {
    return *x;
}
bool press_feedback_slice_pair_equal(const struct press_feedback_slice_pair *a, const struct press_feedback_slice_pair *b) {
    return press_feedback_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int press_feedback_slice_pair_compare(const struct press_feedback_slice_pair *a, const struct press_feedback_slice_pair *b) {
    int order = press_feedback_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct keyframe_anim_slice_pair keyframe_anim_slice_pair_clone(struct keyframe_anim_slice_pair x) {
    return x;
}
bool keyframe_anim_slice_pair_equal(struct keyframe_anim_slice_pair a, struct keyframe_anim_slice_pair b) {
    return keyframe_anim_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int keyframe_anim_slice_pair_compare(struct keyframe_anim_slice_pair a, struct keyframe_anim_slice_pair b) {
    int order = keyframe_anim_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct linear_gradient_slice_pair linear_gradient_slice_pair_clone(const struct linear_gradient_slice_pair *x) {
    return *x;
}
bool linear_gradient_slice_pair_equal(const struct linear_gradient_slice_pair *a, const struct linear_gradient_slice_pair *b) {
    return linear_gradient_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int linear_gradient_slice_pair_compare(const struct linear_gradient_slice_pair *a, const struct linear_gradient_slice_pair *b) {
    int order = linear_gradient_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct text_selection_slice_pair text_selection_slice_pair_clone(const struct text_selection_slice_pair *x) {
    return *x;
}
bool text_selection_slice_pair_equal(const struct text_selection_slice_pair *a, const struct text_selection_slice_pair *b) {
    return text_selection_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int text_selection_slice_pair_compare(const struct text_selection_slice_pair *a, const struct text_selection_slice_pair *b) {
    int order = text_selection_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct keyboard_hints_slice_pair keyboard_hints_slice_pair_clone(const struct keyboard_hints_slice_pair *x) {
    return *x;
}
bool keyboard_hints_slice_pair_equal(const struct keyboard_hints_slice_pair *a, const struct keyboard_hints_slice_pair *b) {
    return keyboard_hints_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int keyboard_hints_slice_pair_compare(const struct keyboard_hints_slice_pair *a, const struct keyboard_hints_slice_pair *b) {
    int order = keyboard_hints_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scroll_placement_slice_pair scroll_placement_slice_pair_clone(const struct scroll_placement_slice_pair *x) {
    return *x;
}
bool scroll_placement_slice_pair_equal(const struct scroll_placement_slice_pair *a, const struct scroll_placement_slice_pair *b) {
    return scroll_placement_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scroll_placement_slice_pair_compare(const struct scroll_placement_slice_pair *a, const struct scroll_placement_slice_pair *b) {
    int order = scroll_placement_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct border_pattern_slice_pair border_pattern_slice_pair_clone(const struct border_pattern_slice_pair *x) {
    return *x;
}
bool border_pattern_slice_pair_equal(const struct border_pattern_slice_pair *a, const struct border_pattern_slice_pair *b) {
    return border_pattern_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int border_pattern_slice_pair_compare(const struct border_pattern_slice_pair *a, const struct border_pattern_slice_pair *b) {
    int order = border_pattern_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct system_bars_slice_pair system_bars_slice_pair_clone(const struct system_bars_slice_pair *x) {
    return *x;
}
bool system_bars_slice_pair_equal(const struct system_bars_slice_pair *a, const struct system_bars_slice_pair *b) {
    return system_bars_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int system_bars_slice_pair_compare(const struct system_bars_slice_pair *a, const struct system_bars_slice_pair *b) {
    int order = system_bars_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_scroll_policy_slice_pair scene_scroll_policy_slice_pair_clone(const struct scene_scroll_policy_slice_pair *x) {
    return *x;
}
bool scene_scroll_policy_slice_pair_equal(const struct scene_scroll_policy_slice_pair *a, const struct scene_scroll_policy_slice_pair *b) {
    return scene_scroll_policy_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int scene_scroll_policy_slice_pair_compare(const struct scene_scroll_policy_slice_pair *a, const struct scene_scroll_policy_slice_pair *b) {
    int order = scene_scroll_policy_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct view_margins_slice_pair view_margins_slice_pair_clone(const struct view_margins_slice_pair *x) {
    return *x;
}
bool view_margins_slice_pair_equal(const struct view_margins_slice_pair *a, const struct view_margins_slice_pair *b) {
    return view_margins_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int view_margins_slice_pair_compare(const struct view_margins_slice_pair *a, const struct view_margins_slice_pair *b) {
    int order = view_margins_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_controller_margins_slice_pair scene_controller_margins_slice_pair_clone(const struct scene_controller_margins_slice_pair *x) {
    return *x;
}
bool scene_controller_margins_slice_pair_equal(const struct scene_controller_margins_slice_pair *a, const struct scene_controller_margins_slice_pair *b) {
    return scene_controller_margins_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_controller_margins_slice_pair_compare(const struct scene_controller_margins_slice_pair *a, const struct scene_controller_margins_slice_pair *b) {
    int order = scene_controller_margins_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_scroll_position_slice_pair scene_scroll_position_slice_pair_clone(const struct scene_scroll_position_slice_pair *x) {
    return *x;
}
bool scene_scroll_position_slice_pair_equal(const struct scene_scroll_position_slice_pair *a, const struct scene_scroll_position_slice_pair *b) {
    return scene_scroll_position_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_scroll_position_slice_pair_compare(const struct scene_scroll_position_slice_pair *a, const struct scene_scroll_position_slice_pair *b) {
    int order = scene_scroll_position_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_markdown_runs_slice_pair scene_markdown_runs_slice_pair_clone(const struct scene_markdown_runs_slice_pair *x) {
    return *x;
}
bool scene_markdown_runs_slice_pair_equal(const struct scene_markdown_runs_slice_pair *a, const struct scene_markdown_runs_slice_pair *b) {
    return scene_markdown_runs_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_markdown_runs_slice_pair_compare(const struct scene_markdown_runs_slice_pair *a, const struct scene_markdown_runs_slice_pair *b) {
    int order = scene_markdown_runs_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct audio_playback_slice_pair audio_playback_slice_pair_clone(const struct audio_playback_slice_pair *x) {
    return *x;
}
bool audio_playback_slice_pair_equal(const struct audio_playback_slice_pair *a, const struct audio_playback_slice_pair *b) {
    return audio_playback_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int audio_playback_slice_pair_compare(const struct audio_playback_slice_pair *a, const struct audio_playback_slice_pair *b) {
    int order = audio_playback_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct hatch_slice_pair hatch_slice_pair_clone(const struct hatch_slice_pair *x) {
    return *x;
}
bool hatch_slice_pair_equal(const struct hatch_slice_pair *a, const struct hatch_slice_pair *b) {
    return hatch_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int hatch_slice_pair_compare(const struct hatch_slice_pair *a, const struct hatch_slice_pair *b) {
    int order = hatch_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct paragraph_links_slice_pair paragraph_links_slice_pair_clone(const struct paragraph_links_slice_pair *x) {
    return *x;
}
bool paragraph_links_slice_pair_equal(const struct paragraph_links_slice_pair *a, const struct paragraph_links_slice_pair *b) {
    return paragraph_links_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int paragraph_links_slice_pair_compare(const struct paragraph_links_slice_pair *a, const struct paragraph_links_slice_pair *b) {
    int order = paragraph_links_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct button_face_slice_pair button_face_slice_pair_clone(const struct button_face_slice_pair *x) {
    return *x;
}
bool button_face_slice_pair_equal(const struct button_face_slice_pair *a, const struct button_face_slice_pair *b) {
    return button_face_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int button_face_slice_pair_compare(const struct button_face_slice_pair *a, const struct button_face_slice_pair *b) {
    int order = button_face_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct field_decorations_slice_pair field_decorations_slice_pair_clone(const struct field_decorations_slice_pair *x) {
    return *x;
}
bool field_decorations_slice_pair_equal(const struct field_decorations_slice_pair *a, const struct field_decorations_slice_pair *b) {
    return field_decorations_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int field_decorations_slice_pair_compare(const struct field_decorations_slice_pair *a, const struct field_decorations_slice_pair *b) {
    int order = field_decorations_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct route_source_slice_pair route_source_slice_pair_clone(const struct route_source_slice_pair *x) {
    return *x;
}
bool route_source_slice_pair_equal(const struct route_source_slice_pair *a, const struct route_source_slice_pair *b) {
    return route_source_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int route_source_slice_pair_compare(const struct route_source_slice_pair *a, const struct route_source_slice_pair *b) {
    int order = route_source_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct access_actions_slice_pair access_actions_slice_pair_clone(const struct access_actions_slice_pair *x) {
    return *x;
}
bool access_actions_slice_pair_equal(const struct access_actions_slice_pair *a, const struct access_actions_slice_pair *b) {
    return access_actions_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int access_actions_slice_pair_compare(const struct access_actions_slice_pair *a, const struct access_actions_slice_pair *b) {
    int order = access_actions_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct access_details_slice_pair access_details_slice_pair_clone(const struct access_details_slice_pair *x) {
    return *x;
}
bool access_details_slice_pair_equal(const struct access_details_slice_pair *a, const struct access_details_slice_pair *b) {
    return access_details_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int access_details_slice_pair_compare(const struct access_details_slice_pair *a, const struct access_details_slice_pair *b) {
    int order = access_details_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct access_set_slice_pair access_set_slice_pair_clone(const struct access_set_slice_pair *x) {
    return *x;
}
bool access_set_slice_pair_equal(const struct access_set_slice_pair *a, const struct access_set_slice_pair *b) {
    return access_set_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int access_set_slice_pair_compare(const struct access_set_slice_pair *a, const struct access_set_slice_pair *b) {
    int order = access_set_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct colour_roles_slice_pair colour_roles_slice_pair_clone(const struct colour_roles_slice_pair *x) {
    return *x;
}
bool colour_roles_slice_pair_equal(const struct colour_roles_slice_pair *a, const struct colour_roles_slice_pair *b) {
    return colour_roles_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int colour_roles_slice_pair_compare(const struct colour_roles_slice_pair *a, const struct colour_roles_slice_pair *b) {
    int order = colour_roles_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct row_template_slice_pair row_template_slice_pair_clone(const struct row_template_slice_pair *x) {
    return *x;
}
bool row_template_slice_pair_equal(const struct row_template_slice_pair *a, const struct row_template_slice_pair *b) {
    return row_template_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int row_template_slice_pair_compare(const struct row_template_slice_pair *a, const struct row_template_slice_pair *b) {
    int order = row_template_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct runtime_vector_slice_pair runtime_vector_slice_pair_clone(const struct runtime_vector_slice_pair *x) {
    return *x;
}
bool runtime_vector_slice_pair_equal(const struct runtime_vector_slice_pair *a, const struct runtime_vector_slice_pair *b) {
    return runtime_vector_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int runtime_vector_slice_pair_compare(const struct runtime_vector_slice_pair *a, const struct runtime_vector_slice_pair *b) {
    int order = runtime_vector_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct vector_hit_target_slice_pair vector_hit_target_slice_pair_clone(const struct vector_hit_target_slice_pair *x) {
    return *x;
}
bool vector_hit_target_slice_pair_equal(const struct vector_hit_target_slice_pair *a, const struct vector_hit_target_slice_pair *b) {
    return vector_hit_target_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int vector_hit_target_slice_pair_compare(const struct vector_hit_target_slice_pair *a, const struct vector_hit_target_slice_pair *b) {
    int order = vector_hit_target_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scene_text_language_slice_pair scene_text_language_slice_pair_clone(const struct scene_text_language_slice_pair *x) {
    return *x;
}
bool scene_text_language_slice_pair_equal(const struct scene_text_language_slice_pair *a, const struct scene_text_language_slice_pair *b) {
    return scene_text_language_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scene_text_language_slice_pair_compare(const struct scene_text_language_slice_pair *a, const struct scene_text_language_slice_pair *b) {
    int order = scene_text_language_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scroll_clip_slice_pair scroll_clip_slice_pair_clone(const struct scroll_clip_slice_pair *x) {
    return *x;
}
bool scroll_clip_slice_pair_equal(const struct scroll_clip_slice_pair *a, const struct scroll_clip_slice_pair *b) {
    return scroll_clip_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scroll_clip_slice_pair_compare(const struct scroll_clip_slice_pair *a, const struct scroll_clip_slice_pair *b) {
    int order = scroll_clip_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct hover_feedback_slice_pair hover_feedback_slice_pair_clone(const struct hover_feedback_slice_pair *x) {
    return *x;
}
bool hover_feedback_slice_pair_equal(const struct hover_feedback_slice_pair *a, const struct hover_feedback_slice_pair *b) {
    return hover_feedback_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int hover_feedback_slice_pair_compare(const struct hover_feedback_slice_pair *a, const struct hover_feedback_slice_pair *b) {
    int order = hover_feedback_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct scroll_zoom_slice_pair scroll_zoom_slice_pair_clone(const struct scroll_zoom_slice_pair *x) {
    return *x;
}
bool scroll_zoom_slice_pair_equal(const struct scroll_zoom_slice_pair *a, const struct scroll_zoom_slice_pair *b) {
    return scroll_zoom_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int scroll_zoom_slice_pair_compare(const struct scroll_zoom_slice_pair *a, const struct scroll_zoom_slice_pair *b) {
    int order = scroll_zoom_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct transition_timing_x4 transition_timing_x4_clone(const struct transition_timing_x4 *x) {
    return *x;
}
bool transition_timing_x4_equal(const struct transition_timing_x4 *a, const struct transition_timing_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(transition_timing_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int transition_timing_x4_compare(const struct transition_timing_x4 *a, const struct transition_timing_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = transition_timing_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scene_shadow_shadow_layer_list scene_shadow_shadow_layer_list_clone(struct scene_shadow_shadow_layer_list x) {
    struct scene_shadow_shadow_layer_list copy = COPY(x);
    return copy;
}
bool scene_shadow_shadow_layer_list_equal(struct scene_shadow_shadow_layer_list a, struct scene_shadow_shadow_layer_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_shadow_shadow_layer_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scene_shadow_shadow_layer_list_compare(struct scene_shadow_shadow_layer_list a, struct scene_shadow_shadow_layer_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_shadow_shadow_layer_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_item_ref_list scene_item_ref_list_clone(struct scene_item_ref_list x) {
    struct scene_item_ref_list copy = COPY(x);
    return copy;
}
bool scene_item_ref_list_equal(struct scene_item_ref_list a, struct scene_item_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && scene_item_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int scene_item_ref_list_compare(struct scene_item_ref_list a, struct scene_item_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : scene_item_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_item_ref_list_removal_list_pair scene_item_ref_list_removal_list_pair_clone(const struct scene_item_ref_list_removal_list_pair *x) {
    struct scene_item_ref_list_removal_list_pair copy = *x;
    copy.first = scene_item_ref_list_clone(copy.first);
    copy.second = removal_list_clone(copy.second);
    return copy;
}
bool scene_item_ref_list_removal_list_pair_equal(const struct scene_item_ref_list_removal_list_pair *a, const struct scene_item_ref_list_removal_list_pair *b) {
    return scene_item_ref_list_equal(a->first, b->first) && removal_list_equal(a->second, b->second);
}
int scene_item_ref_list_removal_list_pair_compare(const struct scene_item_ref_list_removal_list_pair *a, const struct scene_item_ref_list_removal_list_pair *b) {
    int order = scene_item_ref_list_compare(a->first, b->first);
    return order ? order : removal_list_compare(a->second, b->second);
}
struct scene_item_ref_list_removal_list_pair_option scene_item_ref_list_removal_list_pair_option_clone(struct scene_item_ref_list_removal_list_pair_option x) {
    struct scene_item_ref_list_removal_list_pair_option copy = x;
    if (copy.some) copy.value = scene_item_ref_list_removal_list_pair_clone(&copy.value);
    return copy;
}
bool scene_item_ref_list_removal_list_pair_option_equal(struct scene_item_ref_list_removal_list_pair_option a, struct scene_item_ref_list_removal_list_pair_option b) {
    return a.some == b.some && (!a.some || scene_item_ref_list_removal_list_pair_equal(&a.value, &b.value));
}
int scene_item_ref_list_removal_list_pair_option_compare(struct scene_item_ref_list_removal_list_pair_option a, struct scene_item_ref_list_removal_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_item_ref_list_removal_list_pair_compare(&a.value, &b.value);
}
struct scene_covered_slice_pair_option scene_covered_slice_pair_option_clone(struct scene_covered_slice_pair_option x) {
    return x;
}
bool scene_covered_slice_pair_option_equal(struct scene_covered_slice_pair_option a, struct scene_covered_slice_pair_option b) {
    return a.some == b.some && (!a.some || scene_covered_slice_pair_equal(a.value, b.value));
}
int scene_covered_slice_pair_option_compare(struct scene_covered_slice_pair_option a, struct scene_covered_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_covered_slice_pair_compare(a.value, b.value);
}
struct scene_role_option scene_role_option_clone(struct scene_role_option x) {
    return x;
}
bool scene_role_option_equal(struct scene_role_option a, struct scene_role_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scene_role_option_compare(struct scene_role_option a, struct scene_role_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct reorder_drop_payload_option reorder_drop_payload_option_clone(struct reorder_drop_payload_option x) {
    return x;
}
bool reorder_drop_payload_option_equal(struct reorder_drop_payload_option a, struct reorder_drop_payload_option b) {
    return a.some == b.some && (!a.some || reorder_drop_payload_equal(&a.value, &b.value));
}
int reorder_drop_payload_option_compare(struct reorder_drop_payload_option a, struct reorder_drop_payload_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reorder_drop_payload_compare(&a.value, &b.value);
}
struct row_pairs_positions_option row_pairs_positions_option_clone(struct row_pairs_positions_option x) {
    struct row_pairs_positions_option copy = x;
    if (copy.some) copy.value = row_pairs_positions_clone(&copy.value);
    return copy;
}
bool row_pairs_positions_option_equal(struct row_pairs_positions_option a, struct row_pairs_positions_option b) {
    return a.some == b.some && (!a.some || row_pairs_positions_equal(&a.value, &b.value));
}
int row_pairs_positions_option_compare(struct row_pairs_positions_option a, struct row_pairs_positions_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_pairs_positions_compare(&a.value, &b.value);
}
struct shape_node_option shape_node_option_clone(struct shape_node_option x) {
    return x;
}
bool shape_node_option_equal(struct shape_node_option a, struct shape_node_option b) {
    return a.some == b.some && (!a.some || shape_node_equal(a.value, b.value));
}
int shape_node_option_compare(struct shape_node_option a, struct shape_node_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_node_compare(a.value, b.value);
}
struct shape_node_list shape_node_list_clone(struct shape_node_list x) {
    struct shape_node_list copy = COPY(x);
    return copy;
}
bool shape_node_list_equal(struct shape_node_list a, struct shape_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_node_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int shape_node_list_compare(struct shape_node_list a, struct shape_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_node_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_list_scene_item_list_pair u32_list_scene_item_list_pair_clone(const struct u32_list_scene_item_list_pair *x) {
    struct u32_list_scene_item_list_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    copy.second = scene_item_list_clone(copy.second);
    return copy;
}
bool u32_list_scene_item_list_pair_equal(const struct u32_list_scene_item_list_pair *a, const struct u32_list_scene_item_list_pair *b) {
    return u32_list_equal(a->first, b->first) && scene_item_list_equal(a->second, b->second);
}
int u32_list_scene_item_list_pair_compare(const struct u32_list_scene_item_list_pair *a, const struct u32_list_scene_item_list_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : scene_item_list_compare(a->second, b->second);
}
struct u64_u64_scene_entry_slice_pair_map_slice_option_triple u64_u64_scene_entry_slice_pair_map_slice_option_triple_clone(const struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *x) {
    struct u64_u64_scene_entry_slice_pair_map_slice_option_triple copy = *x;
    copy.second = u64_scene_entry_slice_pair_map_clone(copy.second);
    return copy;
}
bool u64_u64_scene_entry_slice_pair_map_slice_option_triple_equal(const struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *a, const struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *b) {
    return a->first == b->first && u64_scene_entry_slice_pair_map_equal(a->second, b->second) && slice_option_equal(a->third, b->third);
}
int u64_u64_scene_entry_slice_pair_map_slice_option_triple_compare(const struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *a, const struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u64_scene_entry_slice_pair_map_compare(a->second, b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct compact_map_u32_list_pair compact_map_u32_list_pair_clone(const struct compact_map_u32_list_pair *x) {
    struct compact_map_u32_list_pair copy = *x;
    copy.first = compact_map_clone(&copy.first);
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool compact_map_u32_list_pair_equal(const struct compact_map_u32_list_pair *a, const struct compact_map_u32_list_pair *b) {
    return compact_map_equal(&a->first, &b->first) && u32_list_equal(a->second, b->second);
}
int compact_map_u32_list_pair_compare(const struct compact_map_u32_list_pair *a, const struct compact_map_u32_list_pair *b) {
    int order = compact_map_compare(&a->first, &b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct compact_map_u32_list_pair_option compact_map_u32_list_pair_option_clone(struct compact_map_u32_list_pair_option x) {
    struct compact_map_u32_list_pair_option copy = x;
    if (copy.some) copy.value = compact_map_u32_list_pair_clone(&copy.value);
    return copy;
}
bool compact_map_u32_list_pair_option_equal(struct compact_map_u32_list_pair_option a, struct compact_map_u32_list_pair_option b) {
    return a.some == b.some && (!a.some || compact_map_u32_list_pair_equal(&a.value, &b.value));
}
int compact_map_u32_list_pair_option_compare(struct compact_map_u32_list_pair_option a, struct compact_map_u32_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return compact_map_u32_list_pair_compare(&a.value, &b.value);
}
struct u32_ancestry_map u32_ancestry_map_clone(struct u32_ancestry_map x) {
    struct u32_ancestry_map copy = COPY(x);
    return copy;
}
bool u32_ancestry_map_equal(struct u32_ancestry_map a, struct u32_ancestry_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && ancestry_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_ancestry_map_compare(struct u32_ancestry_map a, struct u32_ancestry_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = ancestry_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_entry_option_scene_entry_option_pair_list scene_entry_option_scene_entry_option_pair_list_clone(struct scene_entry_option_scene_entry_option_pair_list x) {
    struct scene_entry_option_scene_entry_option_pair_list copy = COPY(x);
    return copy;
}
bool scene_entry_option_scene_entry_option_pair_list_equal(struct scene_entry_option_scene_entry_option_pair_list a, struct scene_entry_option_scene_entry_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_entry_option_scene_entry_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_entry_option_scene_entry_option_pair_list_compare(struct scene_entry_option_scene_entry_option_pair_list a, struct scene_entry_option_scene_entry_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_entry_option_scene_entry_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_entry_option scene_entry_option_clone(struct scene_entry_option x) {
    return x;
}
bool scene_entry_option_equal(struct scene_entry_option a, struct scene_entry_option b) {
    return a.some == b.some && (!a.some || scene_entry_equal(&a.value, &b.value));
}
int scene_entry_option_compare(struct scene_entry_option a, struct scene_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_entry_compare(&a.value, &b.value);
}
struct scene_entry_option_scene_entry_option_pair scene_entry_option_scene_entry_option_pair_clone(const struct scene_entry_option_scene_entry_option_pair *x) {
    return *x;
}
bool scene_entry_option_scene_entry_option_pair_equal(const struct scene_entry_option_scene_entry_option_pair *a, const struct scene_entry_option_scene_entry_option_pair *b) {
    return scene_entry_option_equal(a->first, b->first) && scene_entry_option_equal(a->second, b->second);
}
int scene_entry_option_scene_entry_option_pair_compare(const struct scene_entry_option_scene_entry_option_pair *a, const struct scene_entry_option_scene_entry_option_pair *b) {
    int order = scene_entry_option_compare(a->first, b->first);
    return order ? order : scene_entry_option_compare(a->second, b->second);
}
struct scene_kind_option scene_kind_option_clone(struct scene_kind_option x) {
    return x;
}
bool scene_kind_option_equal(struct scene_kind_option a, struct scene_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scene_kind_option_compare(struct scene_kind_option a, struct scene_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct native_event_option native_event_option_clone(struct native_event_option x) {
    return x;
}
bool native_event_option_equal(struct native_event_option a, struct native_event_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int native_event_option_compare(struct native_event_option a, struct native_event_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct image_style_option image_style_option_clone(struct image_style_option x) {
    return x;
}
bool image_style_option_equal(struct image_style_option a, struct image_style_option b) {
    return a.some == b.some && (!a.some || image_style_equal(&a.value, &b.value));
}
int image_style_option_compare(struct image_style_option a, struct image_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return image_style_compare(&a.value, &b.value);
}
struct size_scene_item_pair_list size_scene_item_pair_list_clone(struct size_scene_item_pair_list x) {
    struct size_scene_item_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_scene_item_pair_clone(item);
    return copy;
}
bool size_scene_item_pair_list_equal(struct size_scene_item_pair_list a, struct size_scene_item_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_scene_item_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_scene_item_pair_list_compare(struct size_scene_item_pair_list a, struct size_scene_item_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_scene_item_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_scene_item_pair size_scene_item_pair_clone(const struct size_scene_item_pair *x) {
    struct size_scene_item_pair copy = *x;
    copy.second = scene_item_clone(&copy.second);
    return copy;
}
bool size_scene_item_pair_equal(const struct size_scene_item_pair *a, const struct size_scene_item_pair *b) {
    return a->first == b->first && scene_item_equal(&a->second, &b->second);
}
int size_scene_item_pair_compare(const struct size_scene_item_pair *a, const struct size_scene_item_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : scene_item_compare(&a->second, &b->second);
}
struct scene_item_ref_list_scene_sides_removal_list_triple scene_item_ref_list_scene_sides_removal_list_triple_clone(const struct scene_item_ref_list_scene_sides_removal_list_triple *x) {
    struct scene_item_ref_list_scene_sides_removal_list_triple copy = *x;
    copy.first = scene_item_ref_list_clone(copy.first);
    copy.second = scene_sides_clone(&copy.second);
    copy.third = removal_list_clone(copy.third);
    return copy;
}
bool scene_item_ref_list_scene_sides_removal_list_triple_equal(const struct scene_item_ref_list_scene_sides_removal_list_triple *a, const struct scene_item_ref_list_scene_sides_removal_list_triple *b) {
    return scene_item_ref_list_equal(a->first, b->first) && scene_sides_equal(&a->second, &b->second) && removal_list_equal(a->third, b->third);
}
int scene_item_ref_list_scene_sides_removal_list_triple_compare(const struct scene_item_ref_list_scene_sides_removal_list_triple *a, const struct scene_item_ref_list_scene_sides_removal_list_triple *b) {
    int order = scene_item_ref_list_compare(a->first, b->first);
    if (!order) order = scene_sides_compare(&a->second, &b->second);
    return order ? order : removal_list_compare(a->third, b->third);
}
struct size_u32_scene_node_u32_list_option_tuple_list size_u32_scene_node_u32_list_option_tuple_list_clone(struct size_u32_scene_node_u32_list_option_tuple_list x) {
    struct size_u32_scene_node_u32_list_option_tuple_list copy = COPY(x);
    EACH (item, copy) *item = size_u32_scene_node_u32_list_option_tuple_clone(item);
    return copy;
}
bool size_u32_scene_node_u32_list_option_tuple_list_equal(struct size_u32_scene_node_u32_list_option_tuple_list a, struct size_u32_scene_node_u32_list_option_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_u32_scene_node_u32_list_option_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_u32_scene_node_u32_list_option_tuple_list_compare(struct size_u32_scene_node_u32_list_option_tuple_list a, struct size_u32_scene_node_u32_list_option_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_u32_scene_node_u32_list_option_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_u32_scene_node_u32_list_option_tuple size_u32_scene_node_u32_list_option_tuple_clone(const struct size_u32_scene_node_u32_list_option_tuple *x) {
    struct size_u32_scene_node_u32_list_option_tuple copy = *x;
    copy.fourth = u32_list_option_clone(copy.fourth);
    return copy;
}
bool size_u32_scene_node_u32_list_option_tuple_equal(const struct size_u32_scene_node_u32_list_option_tuple *a, const struct size_u32_scene_node_u32_list_option_tuple *b) {
    return a->first == b->first && a->second == b->second && scene_node_equal(&a->third, &b->third) && u32_list_option_equal(a->fourth, b->fourth);
}
int size_u32_scene_node_u32_list_option_tuple_compare(const struct size_u32_scene_node_u32_list_option_tuple *a, const struct size_u32_scene_node_u32_list_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = scene_node_compare(&a->third, &b->third);
    return order ? order : u32_list_option_compare(a->fourth, b->fourth);
}
struct context_menu_list_option context_menu_list_option_clone(struct context_menu_list_option x) {
    struct context_menu_list_option copy = x;
    if (copy.some) copy.value = context_menu_list_clone(copy.value);
    return copy;
}
bool context_menu_list_option_equal(struct context_menu_list_option a, struct context_menu_list_option b) {
    return a.some == b.some && (!a.some || context_menu_list_equal(a.value, b.value));
}
int context_menu_list_option_compare(struct context_menu_list_option a, struct context_menu_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return context_menu_list_compare(a.value, b.value);
}
struct u64_scene_tables_ref_pair u64_scene_tables_ref_pair_clone(struct u64_scene_tables_ref_pair x) {
    return x;
}
bool u64_scene_tables_ref_pair_equal(struct u64_scene_tables_ref_pair a, struct u64_scene_tables_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && scene_tables_equal(a.second, b.second)));
}
int u64_scene_tables_ref_pair_compare(struct u64_scene_tables_ref_pair a, struct u64_scene_tables_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : scene_tables_compare(a.second, b.second));
}
struct u64_scene_tables_ref_pair_option u64_scene_tables_ref_pair_option_clone(struct u64_scene_tables_ref_pair_option x) {
    return x;
}
bool u64_scene_tables_ref_pair_option_equal(struct u64_scene_tables_ref_pair_option a, struct u64_scene_tables_ref_pair_option b) {
    return a.some == b.some && (!a.some || u64_scene_tables_ref_pair_equal(a.value, b.value));
}
int u64_scene_tables_ref_pair_option_compare(struct u64_scene_tables_ref_pair_option a, struct u64_scene_tables_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_scene_tables_ref_pair_compare(a.value, b.value);
}
struct scene_item_ref_u32_option_pair scene_item_ref_u32_option_pair_clone(struct scene_item_ref_u32_option_pair x) {
    return x;
}
bool scene_item_ref_u32_option_pair_equal(struct scene_item_ref_u32_option_pair a, struct scene_item_ref_u32_option_pair b) {
    return (a.first == b.first || (a.first && b.first && scene_item_equal(a.first, b.first))) && u32_option_equal(a.second, b.second);
}
int scene_item_ref_u32_option_pair_compare(struct scene_item_ref_u32_option_pair a, struct scene_item_ref_u32_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : scene_item_compare(a.first, b.first));
    return order ? order : u32_option_compare(a.second, b.second);
}
struct scene_item_ref_u32_option_pair_option scene_item_ref_u32_option_pair_option_clone(struct scene_item_ref_u32_option_pair_option x) {
    return x;
}
bool scene_item_ref_u32_option_pair_option_equal(struct scene_item_ref_u32_option_pair_option a, struct scene_item_ref_u32_option_pair_option b) {
    return a.some == b.some && (!a.some || scene_item_ref_u32_option_pair_equal(a.value, b.value));
}
int scene_item_ref_u32_option_pair_option_compare(struct scene_item_ref_u32_option_pair_option a, struct scene_item_ref_u32_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_item_ref_u32_option_pair_compare(a.value, b.value);
}
struct entry_index_key_option entry_index_key_option_clone(struct entry_index_key_option x) {
    return x;
}
bool entry_index_key_option_equal(struct entry_index_key_option a, struct entry_index_key_option b) {
    return a.some == b.some && (!a.some || entry_index_key_equal(a.value, b.value));
}
int entry_index_key_option_compare(struct entry_index_key_option a, struct entry_index_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return entry_index_key_compare(a.value, b.value);
}
struct slice_colour_role_pair_list slice_colour_role_pair_list_clone(struct slice_colour_role_pair_list x) {
    struct slice_colour_role_pair_list copy = COPY(x);
    return copy;
}
bool slice_colour_role_pair_list_equal(struct slice_colour_role_pair_list a, struct slice_colour_role_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_colour_role_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_colour_role_pair_list_compare(struct slice_colour_role_pair_list a, struct slice_colour_role_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_colour_role_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_colour_role_pair slice_colour_role_pair_clone(struct slice_colour_role_pair x) {
    return x;
}
bool slice_colour_role_pair_equal(struct slice_colour_role_pair a, struct slice_colour_role_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_colour_role_pair_compare(struct slice_colour_role_pair a, struct slice_colour_role_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct old_index_u32_u32_triple old_index_u32_u32_triple_clone(const struct old_index_u32_u32_triple *x) {
    struct old_index_u32_u32_triple copy = *x;
    copy.first = old_index_clone(&copy.first);
    return copy;
}
bool old_index_u32_u32_triple_equal(const struct old_index_u32_u32_triple *a, const struct old_index_u32_u32_triple *b) {
    return old_index_equal(&a->first, &b->first) && a->second == b->second && a->third == b->third;
}
int old_index_u32_u32_triple_compare(const struct old_index_u32_u32_triple *a, const struct old_index_u32_u32_triple *b) {
    int order = old_index_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct old_index_u32_u32_triple_option old_index_u32_u32_triple_option_clone(struct old_index_u32_u32_triple_option x) {
    struct old_index_u32_u32_triple_option copy = x;
    if (copy.some) copy.value = old_index_u32_u32_triple_clone(&copy.value);
    return copy;
}
bool old_index_u32_u32_triple_option_equal(struct old_index_u32_u32_triple_option a, struct old_index_u32_u32_triple_option b) {
    return a.some == b.some && (!a.some || old_index_u32_u32_triple_equal(&a.value, &b.value));
}
int old_index_u32_u32_triple_option_compare(struct old_index_u32_u32_triple_option a, struct old_index_u32_u32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return old_index_u32_u32_triple_compare(&a.value, &b.value);
}
struct array_option array_option_clone(struct array_option x) {
    return x;
}
bool array_option_equal(struct array_option a, struct array_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int array_option_compare(struct array_option a, struct array_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct scene_placement_placement_option scene_placement_placement_option_clone(struct scene_placement_placement_option x) {
    return x;
}
bool scene_placement_placement_option_equal(struct scene_placement_placement_option a, struct scene_placement_placement_option b) {
    return a.some == b.some && (!a.some || scene_placement_placement_equal(&a.value, &b.value));
}
int scene_placement_placement_option_compare(struct scene_placement_placement_option a, struct scene_placement_placement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_placement_placement_compare(&a.value, &b.value);
}
struct scene_item_option scene_item_option_clone(struct scene_item_option x) {
    struct scene_item_option copy = x;
    if (copy.some) copy.value = scene_item_clone(&copy.value);
    return copy;
}
bool scene_item_option_equal(struct scene_item_option a, struct scene_item_option b) {
    return a.some == b.some && (!a.some || scene_item_equal(&a.value, &b.value));
}
int scene_item_option_compare(struct scene_item_option a, struct scene_item_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_item_compare(&a.value, &b.value);
}
struct range_mode_option range_mode_option_clone(struct range_mode_option x) {
    return x;
}
bool range_mode_option_equal(struct range_mode_option a, struct range_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int range_mode_option_compare(struct range_mode_option a, struct range_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct selection_payload_plan_value_option selection_payload_plan_value_option_clone(struct selection_payload_plan_value_option x) {
    struct selection_payload_plan_value_option copy = x;
    if (copy.some) copy.value = selection_payload_plan_value_clone(&copy.value);
    return copy;
}
bool selection_payload_plan_value_option_equal(struct selection_payload_plan_value_option a, struct selection_payload_plan_value_option b) {
    return a.some == b.some && (!a.some || selection_payload_plan_value_equal(&a.value, &b.value));
}
int selection_payload_plan_value_option_compare(struct selection_payload_plan_value_option a, struct selection_payload_plan_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return selection_payload_plan_value_compare(&a.value, &b.value);
}
struct selection_payload_unit_option selection_payload_unit_option_clone(struct selection_payload_unit_option x) {
    return x;
}
bool selection_payload_unit_option_equal(struct selection_payload_unit_option a, struct selection_payload_unit_option b) {
    return a.some == b.some && (!a.some || selection_payload_unit_equal(&a.value, &b.value));
}
int selection_payload_unit_option_compare(struct selection_payload_unit_option a, struct selection_payload_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return selection_payload_unit_compare(&a.value, &b.value);
}
struct scene_observed_option scene_observed_option_clone(struct scene_observed_option x) {
    return x;
}
bool scene_observed_option_equal(struct scene_observed_option a, struct scene_observed_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scene_observed_option_compare(struct scene_observed_option a, struct scene_observed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct kernel_border_style_option kernel_border_style_option_clone(struct kernel_border_style_option x) {
    return x;
}
bool kernel_border_style_option_equal(struct kernel_border_style_option a, struct kernel_border_style_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int kernel_border_style_option_compare(struct kernel_border_style_option a, struct kernel_border_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct colour_role_option colour_role_option_clone(struct colour_role_option x) {
    return x;
}
bool colour_role_option_equal(struct colour_role_option a, struct colour_role_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int colour_role_option_compare(struct colour_role_option a, struct colour_role_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct wheel_payload_option wheel_payload_option_clone(struct wheel_payload_option x) {
    return x;
}
bool wheel_payload_option_equal(struct wheel_payload_option a, struct wheel_payload_option b) {
    return a.some == b.some && (!a.some || wheel_payload_equal(&a.value, &b.value));
}
int wheel_payload_option_compare(struct wheel_payload_option a, struct wheel_payload_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wheel_payload_compare(&a.value, &b.value);
}
struct wheel_kind_option wheel_kind_option_clone(struct wheel_kind_option x) {
    return x;
}
bool wheel_kind_option_equal(struct wheel_kind_option a, struct wheel_kind_option b) {
    return a.some == b.some && (!a.some || wheel_kind_equal(a.value, b.value));
}
int wheel_kind_option_compare(struct wheel_kind_option a, struct wheel_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wheel_kind_compare(a.value, b.value);
}
struct in_place_option in_place_option_clone(struct in_place_option x) {
    return x;
}
bool in_place_option_equal(struct in_place_option a, struct in_place_option b) {
    return a.some == b.some && (!a.some || in_place_equal(&a.value, &b.value));
}
int in_place_option_compare(struct in_place_option a, struct in_place_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return in_place_compare(&a.value, &b.value);
}
struct rev_nodes_option rev_nodes_option_clone(struct rev_nodes_option x) {
    struct rev_nodes_option copy = x;
    if (copy.some) copy.value = rev_nodes_clone(&copy.value);
    return copy;
}
bool rev_nodes_option_equal(struct rev_nodes_option a, struct rev_nodes_option b) {
    return a.some == b.some && (!a.some || rev_nodes_equal(&a.value, &b.value));
}
int rev_nodes_option_compare(struct rev_nodes_option a, struct rev_nodes_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rev_nodes_compare(&a.value, &b.value);
}
struct scene_table_option scene_table_option_clone(struct scene_table_option x) {
    return x;
}
bool scene_table_option_equal(struct scene_table_option a, struct scene_table_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scene_table_option_compare(struct scene_table_option a, struct scene_table_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct history_swipe_payload_option history_swipe_payload_option_clone(struct history_swipe_payload_option x) {
    return x;
}
bool history_swipe_payload_option_equal(struct history_swipe_payload_option a, struct history_swipe_payload_option b) {
    return a.some == b.some && (!a.some || history_swipe_payload_equal(&a.value, &b.value));
}
int history_swipe_payload_option_compare(struct history_swipe_payload_option a, struct history_swipe_payload_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return history_swipe_payload_compare(&a.value, &b.value);
}
struct scene_phase_option scene_phase_option_clone(struct scene_phase_option x) {
    return x;
}
bool scene_phase_option_equal(struct scene_phase_option a, struct scene_phase_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int scene_phase_option_compare(struct scene_phase_option a, struct scene_phase_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple_clone(const struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple *x) {
    struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple copy = *x;
    copy.first = u32_list_option_clone(copy.first);
    copy.second = scene_item_list_clone(copy.second);
    copy.fourth = u64_scene_entry_slice_pair_map_clone(copy.fourth);
    return copy;
}
bool u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple_equal(const struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple *a, const struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple *b) {
    return u32_list_option_equal(a->first, b->first) && scene_item_list_equal(a->second, b->second) && a->third == b->third && u64_scene_entry_slice_pair_map_equal(a->fourth, b->fourth) && slice_option_equal(a->fifth, b->fifth) && a->sixth == b->sixth;
}
int u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple_compare(const struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple *a, const struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple *b) {
    int order = u32_list_option_compare(a->first, b->first);
    if (!order) order = scene_item_list_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = u64_scene_entry_slice_pair_map_compare(a->fourth, b->fourth);
    if (!order) order = slice_option_compare(a->fifth, b->fifth);
    return order ? order : (a->sixth > b->sixth) - (a->sixth < b->sixth);
}
struct stacking_inputs_option stacking_inputs_option_clone(struct stacking_inputs_option x) {
    return x;
}
bool stacking_inputs_option_equal(struct stacking_inputs_option a, struct stacking_inputs_option b) {
    return a.some == b.some && (!a.some || stacking_inputs_equal(a.value, b.value));
}
int stacking_inputs_option_compare(struct stacking_inputs_option a, struct stacking_inputs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stacking_inputs_compare(a.value, b.value);
}
struct scene_entry_slice_pair_ref_list scene_entry_slice_pair_ref_list_clone(struct scene_entry_slice_pair_ref_list x) {
    struct scene_entry_slice_pair_ref_list copy = COPY(x);
    return copy;
}
bool scene_entry_slice_pair_ref_list_equal(struct scene_entry_slice_pair_ref_list a, struct scene_entry_slice_pair_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && scene_entry_slice_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int scene_entry_slice_pair_ref_list_compare(struct scene_entry_slice_pair_ref_list a, struct scene_entry_slice_pair_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : scene_entry_slice_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tier_option tier_option_clone(struct tier_option x) {
    return x;
}
bool tier_option_equal(struct tier_option a, struct tier_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int tier_option_compare(struct tier_option a, struct tier_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct target_refusal_option target_refusal_option_clone(struct target_refusal_option x) {
    return x;
}
bool target_refusal_option_equal(struct target_refusal_option a, struct target_refusal_option b) {
    return a.some == b.some && (!a.some || target_refusal_equal(&a.value, &b.value));
}
int target_refusal_option_compare(struct target_refusal_option a, struct target_refusal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return target_refusal_compare(&a.value, &b.value);
}
struct scene_observation_u8_list_pair scene_observation_u8_list_pair_clone(const struct scene_observation_u8_list_pair *x) {
    struct scene_observation_u8_list_pair copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool scene_observation_u8_list_pair_equal(const struct scene_observation_u8_list_pair *a, const struct scene_observation_u8_list_pair *b) {
    return scene_observation_equal(&a->first, &b->first) && u8_list_equal(a->second, b->second);
}
int scene_observation_u8_list_pair_compare(const struct scene_observation_u8_list_pair *a, const struct scene_observation_u8_list_pair *b) {
    int order = scene_observation_compare(&a->first, &b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct transition_timing_option transition_timing_option_clone(struct transition_timing_option x) {
    return x;
}
bool transition_timing_option_equal(struct transition_timing_option a, struct transition_timing_option b) {
    return a.some == b.some && (!a.some || transition_timing_equal(&a.value, &b.value));
}
int transition_timing_option_compare(struct transition_timing_option a, struct transition_timing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transition_timing_compare(&a.value, &b.value);
}
struct scene_revision_list scene_revision_list_clone(struct scene_revision_list x) {
    struct scene_revision_list copy = COPY(x);
    EACH (item, copy) *item = scene_revision_clone(item);
    return copy;
}
bool scene_revision_list_equal(struct scene_revision_list a, struct scene_revision_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scene_revision_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scene_revision_list_compare(struct scene_revision_list a, struct scene_revision_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scene_revision_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scene_target_u32_pair scene_target_u32_pair_clone(struct scene_target_u32_pair x) {
    return x;
}
bool scene_target_u32_pair_equal(struct scene_target_u32_pair a, struct scene_target_u32_pair b) {
    return scene_target_equal(a.first, b.first) && a.second == b.second;
}
int scene_target_u32_pair_compare(struct scene_target_u32_pair a, struct scene_target_u32_pair b) {
    int order = scene_target_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct scene_target_u32_pair_option scene_target_u32_pair_option_clone(struct scene_target_u32_pair_option x) {
    return x;
}
bool scene_target_u32_pair_option_equal(struct scene_target_u32_pair_option a, struct scene_target_u32_pair_option b) {
    return a.some == b.some && (!a.some || scene_target_u32_pair_equal(a.value, b.value));
}
int scene_target_u32_pair_option_compare(struct scene_target_u32_pair_option a, struct scene_target_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_target_u32_pair_compare(a.value, b.value);
}
struct u64_producer_box_pair u64_producer_box_pair_clone(const struct u64_producer_box_pair *x) {
    struct u64_producer_box_pair copy = *x;
    copy.second = copy.second ? BOX(producer_clone(copy.second)) : nullptr;
    return copy;
}
bool u64_producer_box_pair_equal(const struct u64_producer_box_pair *a, const struct u64_producer_box_pair *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && producer_equal(a->second, b->second)));
}
int u64_producer_box_pair_compare(const struct u64_producer_box_pair *a, const struct u64_producer_box_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : producer_compare(a->second, b->second));
}
struct u64_producer_box_pair_option u64_producer_box_pair_option_clone(struct u64_producer_box_pair_option x) {
    struct u64_producer_box_pair_option copy = x;
    if (copy.some) copy.value = u64_producer_box_pair_clone(&copy.value);
    return copy;
}
bool u64_producer_box_pair_option_equal(struct u64_producer_box_pair_option a, struct u64_producer_box_pair_option b) {
    return a.some == b.some && (!a.some || u64_producer_box_pair_equal(&a.value, &b.value));
}
int u64_producer_box_pair_option_compare(struct u64_producer_box_pair_option a, struct u64_producer_box_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_producer_box_pair_compare(&a.value, &b.value);
}
struct dialog_command_list dialog_command_list_clone(struct dialog_command_list x) {
    struct dialog_command_list copy = COPY(x);
    return copy;
}
bool dialog_command_list_equal(struct dialog_command_list a, struct dialog_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dialog_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dialog_command_list_compare(struct dialog_command_list a, struct dialog_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dialog_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct acknowledgement_dialog_command_list_pair acknowledgement_dialog_command_list_pair_clone(const struct acknowledgement_dialog_command_list_pair *x) {
    struct acknowledgement_dialog_command_list_pair copy = *x;
    copy.second = dialog_command_list_clone(copy.second);
    return copy;
}
bool acknowledgement_dialog_command_list_pair_equal(const struct acknowledgement_dialog_command_list_pair *a, const struct acknowledgement_dialog_command_list_pair *b) {
    return acknowledgement_equal(a->first, b->first) && dialog_command_list_equal(a->second, b->second);
}
int acknowledgement_dialog_command_list_pair_compare(const struct acknowledgement_dialog_command_list_pair *a, const struct acknowledgement_dialog_command_list_pair *b) {
    int order = acknowledgement_compare(a->first, b->first);
    return order ? order : dialog_command_list_compare(a->second, b->second);
}
struct acknowledgement_dialog_command_list_pair_option acknowledgement_dialog_command_list_pair_option_clone(struct acknowledgement_dialog_command_list_pair_option x) {
    struct acknowledgement_dialog_command_list_pair_option copy = x;
    if (copy.some) copy.value = acknowledgement_dialog_command_list_pair_clone(&copy.value);
    return copy;
}
bool acknowledgement_dialog_command_list_pair_option_equal(struct acknowledgement_dialog_command_list_pair_option a, struct acknowledgement_dialog_command_list_pair_option b) {
    return a.some == b.some && (!a.some || acknowledgement_dialog_command_list_pair_equal(&a.value, &b.value));
}
int acknowledgement_dialog_command_list_pair_option_compare(struct acknowledgement_dialog_command_list_pair_option a, struct acknowledgement_dialog_command_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return acknowledgement_dialog_command_list_pair_compare(&a.value, &b.value);
}
struct scene_paint_option scene_paint_option_clone(struct scene_paint_option x) {
    return x;
}
bool scene_paint_option_equal(struct scene_paint_option a, struct scene_paint_option b) {
    return a.some == b.some && (!a.some || scene_paint_equal(&a.value, &b.value));
}
int scene_paint_option_compare(struct scene_paint_option a, struct scene_paint_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_paint_compare(&a.value, &b.value);
}
struct form_control_option form_control_option_clone(struct form_control_option x) {
    return x;
}
bool form_control_option_equal(struct form_control_option a, struct form_control_option b) {
    return a.some == b.some && (!a.some || form_control_equal(a.value, b.value));
}
int form_control_option_compare(struct form_control_option a, struct form_control_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return form_control_compare(a.value, b.value);
}
struct scene_material_option scene_material_option_clone(struct scene_material_option x) {
    return x;
}
bool scene_material_option_equal(struct scene_material_option a, struct scene_material_option b) {
    return a.some == b.some && (!a.some || scene_material_equal(&a.value, &b.value));
}
int scene_material_option_compare(struct scene_material_option a, struct scene_material_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_material_compare(&a.value, &b.value);
}
struct button_face_option button_face_option_clone(struct button_face_option x) {
    return x;
}
bool button_face_option_equal(struct button_face_option a, struct button_face_option b) {
    return a.some == b.some && (!a.some || button_face_equal(&a.value, &b.value));
}
int button_face_option_compare(struct button_face_option a, struct button_face_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return button_face_compare(&a.value, &b.value);
}
struct scene_box_shadow_slice_pair_option scene_box_shadow_slice_pair_option_clone(struct scene_box_shadow_slice_pair_option x) {
    return x;
}
bool scene_box_shadow_slice_pair_option_equal(struct scene_box_shadow_slice_pair_option a, struct scene_box_shadow_slice_pair_option b) {
    return a.some == b.some && (!a.some || scene_box_shadow_slice_pair_equal(a.value, b.value));
}
int scene_box_shadow_slice_pair_option_compare(struct scene_box_shadow_slice_pair_option a, struct scene_box_shadow_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_box_shadow_slice_pair_compare(a.value, b.value);
}
struct transform_option transform_option_clone(struct transform_option x) {
    return x;
}
bool transform_option_equal(struct transform_option a, struct transform_option b) {
    return a.some == b.some && (!a.some || transform_equal(&a.value, &b.value));
}
int transform_option_compare(struct transform_option a, struct transform_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_compare(&a.value, &b.value);
}
struct scroll_edge_option scroll_edge_option_clone(struct scroll_edge_option x) {
    return x;
}
bool scroll_edge_option_equal(struct scroll_edge_option a, struct scroll_edge_option b) {
    return a.some == b.some && (!a.some || scroll_edge_equal(a.value, b.value));
}
int scroll_edge_option_compare(struct scroll_edge_option a, struct scroll_edge_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_edge_compare(a.value, b.value);
}
struct press_feedback_option press_feedback_option_clone(struct press_feedback_option x) {
    return x;
}
bool press_feedback_option_equal(struct press_feedback_option a, struct press_feedback_option b) {
    return a.some == b.some && (!a.some || press_feedback_equal(a.value, b.value));
}
int press_feedback_option_compare(struct press_feedback_option a, struct press_feedback_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return press_feedback_compare(a.value, b.value);
}
struct keyframe_anim_slice_pair_option keyframe_anim_slice_pair_option_clone(struct keyframe_anim_slice_pair_option x) {
    return x;
}
bool keyframe_anim_slice_pair_option_equal(struct keyframe_anim_slice_pair_option a, struct keyframe_anim_slice_pair_option b) {
    return a.some == b.some && (!a.some || keyframe_anim_slice_pair_equal(a.value, b.value));
}
int keyframe_anim_slice_pair_option_compare(struct keyframe_anim_slice_pair_option a, struct keyframe_anim_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return keyframe_anim_slice_pair_compare(a.value, b.value);
}
struct gradient_ramp_x2 gradient_ramp_x2_clone(const struct gradient_ramp_x2 *x) {
    return *x;
}
bool gradient_ramp_x2_equal(const struct gradient_ramp_x2 *a, const struct gradient_ramp_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(gradient_ramp_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int gradient_ramp_x2_compare(const struct gradient_ramp_x2 *a, const struct gradient_ramp_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = gradient_ramp_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_x4_gradient_ramp_x2_pair f32_x4_gradient_ramp_x2_pair_clone(const struct f32_x4_gradient_ramp_x2_pair *x) {
    return *x;
}
bool f32_x4_gradient_ramp_x2_pair_equal(const struct f32_x4_gradient_ramp_x2_pair *a, const struct f32_x4_gradient_ramp_x2_pair *b) {
    return f32_x4_equal(&a->first, &b->first) && gradient_ramp_x2_equal(&a->second, &b->second);
}
int f32_x4_gradient_ramp_x2_pair_compare(const struct f32_x4_gradient_ramp_x2_pair *a, const struct f32_x4_gradient_ramp_x2_pair *b) {
    int order = f32_x4_compare(&a->first, &b->first);
    return order ? order : gradient_ramp_x2_compare(&a->second, &b->second);
}
struct scene_target_option scene_target_option_clone(struct scene_target_option x) {
    return x;
}
bool scene_target_option_equal(struct scene_target_option a, struct scene_target_option b) {
    return a.some == b.some && (!a.some || scene_target_equal(a.value, b.value));
}
int scene_target_option_compare(struct scene_target_option a, struct scene_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_target_compare(a.value, b.value);
}
struct key_length_check key_length_check_clone(struct key_length_check x) {
    return x;
}
bool key_length_check_equal(struct key_length_check a, struct key_length_check b) {
    return a.call == b.call;
}
int key_length_check_compare(struct key_length_check a, struct key_length_check b) {
    return 0;
}
struct scene_revision_u32_list_pair scene_revision_u32_list_pair_clone(const struct scene_revision_u32_list_pair *x) {
    struct scene_revision_u32_list_pair copy = *x;
    copy.first = scene_revision_clone(&copy.first);
    copy.second = u32_list_clone(copy.second);
    return copy;
}
bool scene_revision_u32_list_pair_equal(const struct scene_revision_u32_list_pair *a, const struct scene_revision_u32_list_pair *b) {
    return scene_revision_equal(&a->first, &b->first) && u32_list_equal(a->second, b->second);
}
int scene_revision_u32_list_pair_compare(const struct scene_revision_u32_list_pair *a, const struct scene_revision_u32_list_pair *b) {
    int order = scene_revision_compare(&a->first, &b->first);
    return order ? order : u32_list_compare(a->second, b->second);
}
struct scene_revision_u32_list_pair_option scene_revision_u32_list_pair_option_clone(struct scene_revision_u32_list_pair_option x) {
    struct scene_revision_u32_list_pair_option copy = x;
    if (copy.some) copy.value = scene_revision_u32_list_pair_clone(&copy.value);
    return copy;
}
bool scene_revision_u32_list_pair_option_equal(struct scene_revision_u32_list_pair_option a, struct scene_revision_u32_list_pair_option b) {
    return a.some == b.some && (!a.some || scene_revision_u32_list_pair_equal(&a.value, &b.value));
}
int scene_revision_u32_list_pair_option_compare(struct scene_revision_u32_list_pair_option a, struct scene_revision_u32_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_revision_u32_list_pair_compare(&a.value, &b.value);
}
struct scene_item_list_option scene_item_list_option_clone(struct scene_item_list_option x) {
    struct scene_item_list_option copy = x;
    if (copy.some) copy.value = scene_item_list_clone(copy.value);
    return copy;
}
bool scene_item_list_option_equal(struct scene_item_list_option a, struct scene_item_list_option b) {
    return a.some == b.some && (!a.some || scene_item_list_equal(a.value, b.value));
}
int scene_item_list_option_compare(struct scene_item_list_option a, struct scene_item_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_item_list_compare(a.value, b.value);
}
struct snapshot_snapshot_ref_u64_set_pair snapshot_snapshot_ref_u64_set_pair_clone(const struct snapshot_snapshot_ref_u64_set_pair *x) {
    struct snapshot_snapshot_ref_u64_set_pair copy = *x;
    copy.second = u64_set_clone(copy.second);
    return copy;
}
bool snapshot_snapshot_ref_u64_set_pair_equal(const struct snapshot_snapshot_ref_u64_set_pair *a, const struct snapshot_snapshot_ref_u64_set_pair *b) {
    return (a->first == b->first || (a->first && b->first && snapshot_snapshot_equal(a->first, b->first))) && u64_set_equal(a->second, b->second);
}
int snapshot_snapshot_ref_u64_set_pair_compare(const struct snapshot_snapshot_ref_u64_set_pair *a, const struct snapshot_snapshot_ref_u64_set_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : snapshot_snapshot_compare(a->first, b->first));
    return order ? order : u64_set_compare(a->second, b->second);
}
struct chrome_item_slice_pair_option chrome_item_slice_pair_option_clone(struct chrome_item_slice_pair_option x) {
    return x;
}
bool chrome_item_slice_pair_option_equal(struct chrome_item_slice_pair_option a, struct chrome_item_slice_pair_option b) {
    return a.some == b.some && (!a.some || chrome_item_slice_pair_equal(&a.value, &b.value));
}
int chrome_item_slice_pair_option_compare(struct chrome_item_slice_pair_option a, struct chrome_item_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return chrome_item_slice_pair_compare(&a.value, &b.value);
}
struct hover_feedback_option hover_feedback_option_clone(struct hover_feedback_option x) {
    return x;
}
bool hover_feedback_option_equal(struct hover_feedback_option a, struct hover_feedback_option b) {
    return a.some == b.some && (!a.some || hover_feedback_equal(&a.value, &b.value));
}
int hover_feedback_option_compare(struct hover_feedback_option a, struct hover_feedback_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hover_feedback_compare(&a.value, &b.value);
}
struct context_menu_option context_menu_option_clone(struct context_menu_option x) {
    return x;
}
bool context_menu_option_equal(struct context_menu_option a, struct context_menu_option b) {
    return a.some == b.some && (!a.some || context_menu_equal(a.value, b.value));
}
int context_menu_option_compare(struct context_menu_option a, struct context_menu_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return context_menu_compare(a.value, b.value);
}
struct scene_kind_slice_pair scene_kind_slice_pair_clone(struct scene_kind_slice_pair x) {
    return x;
}
bool scene_kind_slice_pair_equal(struct scene_kind_slice_pair a, struct scene_kind_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int scene_kind_slice_pair_compare(struct scene_kind_slice_pair a, struct scene_kind_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct scene_kind_slice_pair_option scene_kind_slice_pair_option_clone(struct scene_kind_slice_pair_option x) {
    return x;
}
bool scene_kind_slice_pair_option_equal(struct scene_kind_slice_pair_option a, struct scene_kind_slice_pair_option b) {
    return a.some == b.some && (!a.some || scene_kind_slice_pair_equal(a.value, b.value));
}
int scene_kind_slice_pair_option_compare(struct scene_kind_slice_pair_option a, struct scene_kind_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_kind_slice_pair_compare(a.value, b.value);
}
struct natural_image_size_list natural_image_size_list_clone(struct natural_image_size_list x) {
    struct natural_image_size_list copy = COPY(x);
    return copy;
}
bool natural_image_size_list_equal(struct natural_image_size_list a, struct natural_image_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(natural_image_size_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int natural_image_size_list_compare(struct natural_image_size_list a, struct natural_image_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = natural_image_size_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct measure_paragraph_f32_pair measure_paragraph_f32_pair_clone(const struct measure_paragraph_f32_pair *x) {
    return *x;
}
bool measure_paragraph_f32_pair_equal(const struct measure_paragraph_f32_pair *a, const struct measure_paragraph_f32_pair *b) {
    return measure_paragraph_equal(&a->first, &b->first) && a->second == b->second;
}
int measure_paragraph_f32_pair_compare(const struct measure_paragraph_f32_pair *a, const struct measure_paragraph_f32_pair *b) {
    int order = measure_paragraph_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct measure_run_list measure_run_list_clone(struct measure_run_list x) {
    struct measure_run_list copy = COPY(x);
    return copy;
}
bool measure_run_list_equal(struct measure_run_list a, struct measure_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(measure_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int measure_run_list_compare(struct measure_run_list a, struct measure_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = measure_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct measure_run_list_measure_paragraph_u8_list_f32_tuple measure_run_list_measure_paragraph_u8_list_f32_tuple_clone(const struct measure_run_list_measure_paragraph_u8_list_f32_tuple *x) {
    struct measure_run_list_measure_paragraph_u8_list_f32_tuple copy = *x;
    copy.first = measure_run_list_clone(copy.first);
    copy.third = u8_list_clone(copy.third);
    return copy;
}
bool measure_run_list_measure_paragraph_u8_list_f32_tuple_equal(const struct measure_run_list_measure_paragraph_u8_list_f32_tuple *a, const struct measure_run_list_measure_paragraph_u8_list_f32_tuple *b) {
    return measure_run_list_equal(a->first, b->first) && measure_paragraph_equal(&a->second, &b->second) && u8_list_equal(a->third, b->third) && a->fourth == b->fourth;
}
int measure_run_list_measure_paragraph_u8_list_f32_tuple_compare(const struct measure_run_list_measure_paragraph_u8_list_f32_tuple *a, const struct measure_run_list_measure_paragraph_u8_list_f32_tuple *b) {
    int order = measure_run_list_compare(a->first, b->first);
    if (!order) order = measure_paragraph_compare(&a->second, &b->second);
    if (!order) order = u8_list_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct acknowledgement_option acknowledgement_option_clone(struct acknowledgement_option x) {
    return x;
}
bool acknowledgement_option_equal(struct acknowledgement_option a, struct acknowledgement_option b) {
    return a.some == b.some && (!a.some || acknowledgement_equal(a.value, b.value));
}
int acknowledgement_option_compare(struct acknowledgement_option a, struct acknowledgement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return acknowledgement_compare(a.value, b.value);
}
struct scene_metrics_option scene_metrics_option_clone(struct scene_metrics_option x) {
    return x;
}
bool scene_metrics_option_equal(struct scene_metrics_option a, struct scene_metrics_option b) {
    return a.some == b.some && (!a.some || scene_metrics_equal(a.value, b.value));
}
int scene_metrics_option_compare(struct scene_metrics_option a, struct scene_metrics_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_metrics_compare(a.value, b.value);
}
int entry_index_key_order(const void *a, const void *b) {
    return entry_index_key_compare((*(const struct entry_index_key *)a), (*(const struct entry_index_key *)b));
}
