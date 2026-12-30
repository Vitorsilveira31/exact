// Copies, equality and order of the types of canvas.h.
#include "canvas.h"

struct context_paint context_paint_clone(const struct context_paint *x) {
    return *x;
}
bool context_paint_equal(const struct context_paint *a, const struct context_paint *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CONTEXT_PAINT_COLOR:
        return rgba_equal(a->color.first, b->color.first) && slice_option_equal(a->color.second, b->color.second);
    case CONTEXT_PAINT_GRADIENT:
        return a->gradient == b->gradient;
    case CONTEXT_PAINT_PATTERN:
        return a->pattern == b->pattern;
    default:
        return true;
    }
}
int context_paint_compare(const struct context_paint *a, const struct context_paint *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CONTEXT_PAINT_COLOR: {
        int order = rgba_compare(a->color.first, b->color.first);
        return order ? order : slice_option_compare(a->color.second, b->color.second);
    }
    case CONTEXT_PAINT_GRADIENT: {
        return (a->gradient > b->gradient) - (a->gradient < b->gradient);
    }
    case CONTEXT_PAINT_PATTERN: {
        return (a->pattern > b->pattern) - (a->pattern < b->pattern);
    }
    default:
        return 0;
    }
}
struct env env_clone(const struct env *x) {
    return *x;
}
bool env_equal(const struct env *a, const struct env *b) {
    return a->canvas == b->canvas && a->text == b->text && a->images == b->images && rgba_option_equal(a->current_color, b->current_color) && a->rtl == b->rtl && a->p3 == b->p3;
}
int env_compare(const struct env *a, const struct env *b) {
    int order = (a->canvas > b->canvas) - (a->canvas < b->canvas);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = rgba_option_compare(a->current_color, b->current_color);
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    return order ? order : (a->p3 > b->p3) - (a->p3 < b->p3);
}
struct matrix matrix_clone(const struct matrix *x) {
    return *x;
}
bool matrix_equal(const struct matrix *a, const struct matrix *b) {
    return a->a == b->a && a->b == b->b && a->c == b->c && a->d == b->d && a->e == b->e && a->f == b->f;
}
int matrix_compare(const struct matrix *a, const struct matrix *b) {
    int order = (a->a > b->a) - (a->a < b->a);
    if (!order) order = (a->b > b->b) - (a->b < b->b);
    if (!order) order = (a->c > b->c) - (a->c < b->c);
    if (!order) order = (a->d > b->d) - (a->d < b->d);
    if (!order) order = (a->e > b->e) - (a->e < b->e);
    return order ? order : (a->f > b->f) - (a->f < b->f);
}
struct context_state context_state_clone(const struct context_state *x) {
    struct context_state copy = *x;
    copy.dash = f64_list_option_clone(copy.dash);
    copy.text = SHARE(copy.text);
    copy.font_sent = f64_list_option_clone(copy.font_sent);
    return copy;
}
bool context_state_equal(const struct context_state *a, const struct context_state *b) {
    return matrix_equal(&a->transform, &b->transform) && a->transform_invertible == b->transform_invertible && context_paint_equal(&a->fill, &b->fill) && context_paint_equal(&a->stroke, &b->stroke) && a->line_width == b->line_width && a->cap == b->cap && a->join == b->join && a->miter == b->miter && f64_list_option_equal(a->dash, b->dash) && a->dash_offset == b->dash_offset && a->alpha == b->alpha && a->composite == b->composite && rgba_slice_option_pair_equal(&a->shadow_color, &b->shadow_color) && a->shadow_blur == b->shadow_blur && f64_f64_pair_equal(a->shadow_offset, b->shadow_offset) && bool_u8_pair_equal(a->smoothing, b->smoothing) && (a->text == b->text || (a->text && b->text && text_state_equal(a->text, b->text))) && f64_list_option_equal(a->font_sent, b->font_sent) && a->font_dirty == b->font_dirty;
}
int context_state_compare(const struct context_state *a, const struct context_state *b) {
    int order = matrix_compare(&a->transform, &b->transform);
    if (!order) order = (a->transform_invertible > b->transform_invertible) - (a->transform_invertible < b->transform_invertible);
    if (!order) order = context_paint_compare(&a->fill, &b->fill);
    if (!order) order = context_paint_compare(&a->stroke, &b->stroke);
    if (!order) order = (a->line_width > b->line_width) - (a->line_width < b->line_width);
    if (!order) order = (a->cap > b->cap) - (a->cap < b->cap);
    if (!order) order = (a->join > b->join) - (a->join < b->join);
    if (!order) order = (a->miter > b->miter) - (a->miter < b->miter);
    if (!order) order = f64_list_option_compare(a->dash, b->dash);
    if (!order) order = (a->dash_offset > b->dash_offset) - (a->dash_offset < b->dash_offset);
    if (!order) order = (a->alpha > b->alpha) - (a->alpha < b->alpha);
    if (!order) order = (a->composite > b->composite) - (a->composite < b->composite);
    if (!order) order = rgba_slice_option_pair_compare(&a->shadow_color, &b->shadow_color);
    if (!order) order = (a->shadow_blur > b->shadow_blur) - (a->shadow_blur < b->shadow_blur);
    if (!order) order = f64_f64_pair_compare(a->shadow_offset, b->shadow_offset);
    if (!order) order = bool_u8_pair_compare(a->smoothing, b->smoothing);
    if (!order) order = (!a->text || !b->text ? !!a->text - !!b->text : text_state_compare(a->text, b->text));
    if (!order) order = f64_list_option_compare(a->font_sent, b->font_sent);
    return order ? order : (a->font_dirty > b->font_dirty) - (a->font_dirty < b->font_dirty);
}
struct context_state_list context_state_list_clone(struct context_state_list x) {
    struct context_state_list copy = COPY(x);
    EACH (item, copy) *item = context_state_clone(item);
    return copy;
}
bool context_state_list_equal(struct context_state_list a, struct context_state_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(context_state_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int context_state_list_compare(struct context_state_list a, struct context_state_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = context_state_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct list_writer list_writer_clone(const struct list_writer *x) {
    struct list_writer copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool list_writer_equal(const struct list_writer *a, const struct list_writer *b) {
    return u8_list_equal(a->bytes, b->bytes) && a->ops == b->ops;
}
int list_writer_compare(const struct list_writer *a, const struct list_writer *b) {
    int order = u8_list_compare(a->bytes, b->bytes);
    return order ? order : (a->ops > b->ops) - (a->ops < b->ops);
}
struct outline_outline outline_outline_clone(const struct outline_outline *x) {
    return *x;
}
bool outline_outline_equal(const struct outline_outline *a, const struct outline_outline *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OUTLINE_OUTLINE_LINES:
        return f32_x2_x5_equal(&a->lines.points, &b->lines.points) && a->lines.count == b->lines.count && a->lines.closed == b->lines.closed;
    default:
        return true;
    }
}
int outline_outline_compare(const struct outline_outline *a, const struct outline_outline *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case OUTLINE_OUTLINE_LINES: {
        int order = f32_x2_x5_compare(&a->lines.points, &b->lines.points);
        if (!order) order = (a->lines.count > b->lines.count) - (a->lines.count < b->lines.count);
        return order ? order : (a->lines.closed > b->lines.closed) - (a->lines.closed < b->lines.closed);
    }
    default:
        return 0;
    }
}
struct slice_font_font_shared_pair_list slice_font_font_shared_pair_list_clone(struct slice_font_font_shared_pair_list x) {
    struct slice_font_font_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_font_font_shared_pair_clone((*item));
    return copy;
}
bool slice_font_font_shared_pair_list_equal(struct slice_font_font_shared_pair_list a, struct slice_font_font_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_font_font_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_font_font_shared_pair_list_compare(struct slice_font_font_shared_pair_list a, struct slice_font_font_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_font_font_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inner inner_clone(const struct inner *x) {
    struct inner copy = *x;
    copy.state = context_state_clone(&copy.state);
    copy.stack = context_state_list_clone(copy.stack);
    copy.writer = list_writer_clone(&copy.writer);
    copy.sealed = u8_list_list_clone(copy.sealed);
    copy.image_ids = slice_u32_pair_list_clone(copy.image_ids);
    copy.notes = slice_list_clone(copy.notes);
    copy.colors = slice_rgba_slice_option_triple_list_clone(copy.colors);
    copy.fonts = slice_font_font_shared_pair_list_clone(copy.fonts);
    copy.font_records = f64_list_list_clone(copy.font_records);
    copy.last_dash = f64_list_option_clone(copy.last_dash);
    return copy;
}
bool inner_equal(const struct inner *a, const struct inner *b) {
    return context_state_equal(&a->state, &b->state) && context_state_list_equal(a->stack, b->stack) && list_writer_equal(&a->writer, &b->writer) && u8_list_list_equal(a->sealed, b->sealed) && f64_f64_pair_f64_f64_pair_pair_option_equal(a->subpath, b->subpath) && outline_outline_equal(&a->outline, &b->outline) && a->next_id == b->next_id && slice_u32_pair_list_equal(a->image_ids, b->image_ids) && env_equal(&a->env, &b->env) && slice_list_equal(a->notes, b->notes) && slice_rgba_slice_option_triple_list_equal(a->colors, b->colors) && slice_font_font_shared_pair_list_equal(a->fonts, b->fonts) && f64_list_list_equal(a->font_records, b->font_records) && f64_list_option_equal(a->last_dash, b->last_dash) && a->writer_warm == b->writer_warm;
}
int inner_compare(const struct inner *a, const struct inner *b) {
    int order = context_state_compare(&a->state, &b->state);
    if (!order) order = context_state_list_compare(a->stack, b->stack);
    if (!order) order = list_writer_compare(&a->writer, &b->writer);
    if (!order) order = u8_list_list_compare(a->sealed, b->sealed);
    if (!order) order = f64_f64_pair_f64_f64_pair_pair_option_compare(a->subpath, b->subpath);
    if (!order) order = outline_outline_compare(&a->outline, &b->outline);
    if (!order) order = (a->next_id > b->next_id) - (a->next_id < b->next_id);
    if (!order) order = slice_u32_pair_list_compare(a->image_ids, b->image_ids);
    if (!order) order = env_compare(&a->env, &b->env);
    if (!order) order = slice_list_compare(a->notes, b->notes);
    if (!order) order = slice_rgba_slice_option_triple_list_compare(a->colors, b->colors);
    if (!order) order = slice_font_font_shared_pair_list_compare(a->fonts, b->fonts);
    if (!order) order = f64_list_list_compare(a->font_records, b->font_records);
    if (!order) order = f64_list_option_compare(a->last_dash, b->last_dash);
    return order ? order : (a->writer_warm > b->writer_warm) - (a->writer_warm < b->writer_warm);
}
struct canvas_gradient canvas_gradient_clone(const struct canvas_gradient *x) {
    struct canvas_gradient copy = *x;
    copy.inner = SHARE(copy.inner);
    return copy;
}
int canvas_gradient_compare(const struct canvas_gradient *a, const struct canvas_gradient *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    return order ? order : (!a->inner || !b->inner ? !!a->inner - !!b->inner : inner_compare(a->inner, b->inner));
}
struct canvas_pattern canvas_pattern_clone(const struct canvas_pattern *x) {
    struct canvas_pattern copy = *x;
    copy.inner = SHARE(copy.inner);
    return copy;
}
int canvas_pattern_compare(const struct canvas_pattern *a, const struct canvas_pattern *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    return order ? order : (!a->inner || !b->inner ? !!a->inner - !!b->inner : inner_compare(a->inner, b->inner));
}
struct text_spacing text_spacing_clone(const struct text_spacing *x) {
    return *x;
}
bool text_spacing_equal(const struct text_spacing *a, const struct text_spacing *b) {
    return slice_equal(a->text, b->text) && a->px == b->px && a->em == b->em;
}
int text_spacing_compare(const struct text_spacing *a, const struct text_spacing *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = (a->px > b->px) - (a->px < b->px);
    return order ? order : (a->em > b->em) - (a->em < b->em);
}
struct text_state text_state_clone(const struct text_state *x) {
    struct text_state copy = *x;
    copy.font = SHARE(copy.font);
    return copy;
}
bool text_state_equal(const struct text_state *a, const struct text_state *b) {
    return (a->font == b->font || (a->font && b->font && font_font_equal(a->font, b->font))) && text_spacing_equal(&a->letter_spacing, &b->letter_spacing) && text_spacing_equal(&a->word_spacing, &b->word_spacing) && a->kerning == b->kerning && a->rendering == b->rendering && a->align == b->align && a->baseline == b->baseline && a->direction == b->direction;
}
int text_state_compare(const struct text_state *a, const struct text_state *b) {
    int order = (!a->font || !b->font ? !!a->font - !!b->font : font_font_compare(a->font, b->font));
    if (!order) order = text_spacing_compare(&a->letter_spacing, &b->letter_spacing);
    if (!order) order = text_spacing_compare(&a->word_spacing, &b->word_spacing);
    if (!order) order = (a->kerning > b->kerning) - (a->kerning < b->kerning);
    if (!order) order = (a->rendering > b->rendering) - (a->rendering < b->rendering);
    if (!order) order = (a->align > b->align) - (a->align < b->align);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    return order ? order : (a->direction > b->direction) - (a->direction < b->direction);
}
struct font_font font_font_clone(const struct font_font *x) {
    struct font_font copy = *x;
    copy.families = slice_list_clone(copy.families);
    copy.quoted_generics = size_list_clone(copy.quoted_generics);
    return copy;
}
bool font_font_equal(const struct font_font *a, const struct font_font *b) {
    return a->style == b->style && a->weight == b->weight && a->fractional_weight == b->fractional_weight && a->stretch == b->stretch && a->caps == b->caps && a->size == b->size && slice_list_equal(a->families, b->families) && size_list_equal(a->quoted_generics, b->quoted_generics);
}
int font_font_compare(const struct font_font *a, const struct font_font *b) {
    int order = (a->style > b->style) - (a->style < b->style);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->fractional_weight > b->fractional_weight) - (a->fractional_weight < b->fractional_weight);
    if (!order) order = (a->stretch > b->stretch) - (a->stretch < b->stretch);
    if (!order) order = (a->caps > b->caps) - (a->caps < b->caps);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = slice_list_compare(a->families, b->families);
    return order ? order : size_list_compare(a->quoted_generics, b->quoted_generics);
}
struct font_text_run font_text_run_clone(const struct font_text_run *x) {
    return *x;
}
bool font_text_run_equal(const struct font_text_run *a, const struct font_text_run *b) {
    return (a->font == b->font || (a->font && b->font && font_font_equal(a->font, b->font))) && slice_equal(a->text, b->text) && a->rtl == b->rtl && a->letter_spacing == b->letter_spacing && a->word_spacing == b->word_spacing && a->kerning == b->kerning;
}
int font_text_run_compare(const struct font_text_run *a, const struct font_text_run *b) {
    int order = (!a->font || !b->font ? !!a->font - !!b->font : font_font_compare(a->font, b->font));
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    if (!order) order = (a->letter_spacing > b->letter_spacing) - (a->letter_spacing < b->letter_spacing);
    if (!order) order = (a->word_spacing > b->word_spacing) - (a->word_spacing < b->word_spacing);
    return order ? order : (a->kerning > b->kerning) - (a->kerning < b->kerning);
}
struct raw_metrics raw_metrics_clone(const struct raw_metrics *x) {
    return *x;
}
bool raw_metrics_equal(const struct raw_metrics *a, const struct raw_metrics *b) {
    return a->width == b->width && a->left == b->left && a->right == b->right && a->ascent == b->ascent && a->descent == b->descent && a->font_ascent == b->font_ascent && a->font_descent == b->font_descent && a->em_ascent == b->em_ascent && a->em_descent == b->em_descent && a->hanging == b->hanging && a->ideographic == b->ideographic;
}
int raw_metrics_compare(const struct raw_metrics *a, const struct raw_metrics *b) {
    int order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = (a->ascent > b->ascent) - (a->ascent < b->ascent);
    if (!order) order = (a->descent > b->descent) - (a->descent < b->descent);
    if (!order) order = (a->font_ascent > b->font_ascent) - (a->font_ascent < b->font_ascent);
    if (!order) order = (a->font_descent > b->font_descent) - (a->font_descent < b->font_descent);
    if (!order) order = (a->em_ascent > b->em_ascent) - (a->em_ascent < b->em_ascent);
    if (!order) order = (a->em_descent > b->em_descent) - (a->em_descent < b->em_descent);
    if (!order) order = (a->hanging > b->hanging) - (a->hanging < b->hanging);
    return order ? order : (a->ideographic > b->ideographic) - (a->ideographic < b->ideographic);
}
struct causes causes_clone(struct causes x) {
    return x;
}
bool causes_equal(struct causes a, struct causes b) {
    return a.value == b.value;
}
int causes_compare(struct causes a, struct causes b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct path_seg path_seg_clone(const struct path_seg *x) {
    return *x;
}
bool path_seg_equal(const struct path_seg *a, const struct path_seg *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PATH_SEG_MOVE:
        return a->move.x == b->move.x && a->move.y == b->move.y;
    case PATH_SEG_LINE:
        return a->line.x == b->line.x && a->line.y == b->line.y;
    case PATH_SEG_QUAD:
        return a->quad.first == b->quad.first && a->quad.second == b->quad.second && a->quad.third == b->quad.third && a->quad.fourth == b->quad.fourth;
    case PATH_SEG_CUBIC:
        return a->cubic.x1 == b->cubic.x1 && a->cubic.y1 == b->cubic.y1 && a->cubic.x2 == b->cubic.x2 && a->cubic.y2 == b->cubic.y2 && a->cubic.x == b->cubic.x && a->cubic.y == b->cubic.y;
    default:
        return true;
    }
}
int path_seg_compare(const struct path_seg *a, const struct path_seg *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PATH_SEG_MOVE: {
        int order = (a->move.x > b->move.x) - (a->move.x < b->move.x);
        return order ? order : (a->move.y > b->move.y) - (a->move.y < b->move.y);
    }
    case PATH_SEG_LINE: {
        int order = (a->line.x > b->line.x) - (a->line.x < b->line.x);
        return order ? order : (a->line.y > b->line.y) - (a->line.y < b->line.y);
    }
    case PATH_SEG_QUAD: {
        int order = (a->quad.first > b->quad.first) - (a->quad.first < b->quad.first);
        if (!order) order = (a->quad.second > b->quad.second) - (a->quad.second < b->quad.second);
        if (!order) order = (a->quad.third > b->quad.third) - (a->quad.third < b->quad.third);
        return order ? order : (a->quad.fourth > b->quad.fourth) - (a->quad.fourth < b->quad.fourth);
    }
    case PATH_SEG_CUBIC: {
        int order = (a->cubic.x1 > b->cubic.x1) - (a->cubic.x1 < b->cubic.x1);
        if (!order) order = (a->cubic.y1 > b->cubic.y1) - (a->cubic.y1 < b->cubic.y1);
        if (!order) order = (a->cubic.x2 > b->cubic.x2) - (a->cubic.x2 < b->cubic.x2);
        if (!order) order = (a->cubic.y2 > b->cubic.y2) - (a->cubic.y2 < b->cubic.y2);
        if (!order) order = (a->cubic.x > b->cubic.x) - (a->cubic.x < b->cubic.x);
        return order ? order : (a->cubic.y > b->cubic.y) - (a->cubic.y < b->cubic.y);
    }
    default:
        return 0;
    }
}
struct path_seg_list path_seg_list_clone(struct path_seg_list x) {
    struct path_seg_list copy = COPY(x);
    return copy;
}
bool path_seg_list_equal(struct path_seg_list a, struct path_seg_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_seg_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_seg_list_compare(struct path_seg_list a, struct path_seg_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_seg_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_data path_data_clone(const struct path_data *x) {
    struct path_data copy = *x;
    copy.segs = path_seg_list_clone(copy.segs);
    return copy;
}
bool path_data_equal(const struct path_data *a, const struct path_data *b) {
    return path_seg_list_equal(a->segs, b->segs) && f64_f64_pair_f64_f64_pair_pair_option_equal(a->subpath, b->subpath) && outline_outline_equal(&a->outline, &b->outline);
}
int path_data_compare(const struct path_data *a, const struct path_data *b) {
    int order = path_seg_list_compare(a->segs, b->segs);
    if (!order) order = f64_f64_pair_f64_f64_pair_pair_option_compare(a->subpath, b->subpath);
    return order ? order : outline_outline_compare(&a->outline, &b->outline);
}
bool path2d_equal(const struct path2d *a, const struct path2d *b) {
    return path_data_equal(&a->data, &b->data);
}
int path2d_compare(const struct path2d *a, const struct path2d *b) {
    return path_data_compare(&a->data, &b->data);
}
struct slice_font_font_shared_pair slice_font_font_shared_pair_clone(struct slice_font_font_shared_pair x) {
    struct slice_font_font_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool slice_font_font_shared_pair_equal(struct slice_font_font_shared_pair a, struct slice_font_font_shared_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && font_font_equal(a.second, b.second)));
}
int slice_font_font_shared_pair_compare(struct slice_font_font_shared_pair a, struct slice_font_font_shared_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : font_font_compare(a.second, b.second));
}
