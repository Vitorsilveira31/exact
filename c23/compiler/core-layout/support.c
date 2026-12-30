// Copies, equality and order of the types of core-layout.h.
#include "core-layout.h"

struct aside aside_clone(const struct aside *x) {
    return *x;
}
bool aside_equal(const struct aside *a, const struct aside *b) {
    return slot_id_equal(a->id, b->id) && slot_id_equal(a->page, b->page) && layout_point_layout_size_pair_option_equal(a->held, b->held) && length_value_x2_equal(&a->room, &b->room);
}
int aside_compare(const struct aside *a, const struct aside *b) {
    int order = slot_id_compare(a->id, b->id);
    if (!order) order = slot_id_compare(a->page, b->page);
    if (!order) order = layout_point_layout_size_pair_option_compare(a->held, b->held);
    return order ? order : length_value_x2_compare(&a->room, &b->room);
}
struct button_flex button_flex_clone(const struct button_flex *x) {
    return *x;
}
bool button_flex_equal(const struct button_flex *a, const struct button_flex *b) {
    return a->frame == b->frame && a->spare == b->spare;
}
int button_flex_compare(const struct button_flex *a, const struct button_flex *b) {
    int order = 0;
    return order ? order : 0;
}
struct button_chrome button_chrome_clone(struct button_chrome x) {
    return x;
}
bool button_chrome_equal(struct button_chrome a, struct button_chrome b) {
    return a.standard == b.standard && a.horizontal == b.horizontal && a.one_side == b.one_side && a.vertical == b.vertical && a.column == b.column && a.gap == b.gap && a.symbol_extent == b.symbol_extent && a.wraps == b.wraps;
}
int button_chrome_compare(struct button_chrome a, struct button_chrome b) {
    int order = (a.standard > b.standard) - (a.standard < b.standard);
    if (!order) order = (a.horizontal > b.horizontal) - (a.horizontal < b.horizontal);
    if (!order) order = (a.one_side > b.one_side) - (a.one_side < b.one_side);
    if (!order) order = (a.vertical > b.vertical) - (a.vertical < b.vertical);
    if (!order) order = (a.column > b.column) - (a.column < b.column);
    if (!order) order = (a.gap > b.gap) - (a.gap < b.gap);
    if (!order) order = (a.symbol_extent > b.symbol_extent) - (a.symbol_extent < b.symbol_extent);
    return order ? order : (a.wraps > b.wraps) - (a.wraps < b.wraps);
}
struct late_shaper late_shaper_clone(const struct late_shaper *x) {
    return *x;
}
bool late_shaper_equal(const struct late_shaper *a, const struct late_shaper *b) {
    return a->value == b->value;
}
int late_shaper_compare(const struct late_shaper *a, const struct late_shaper *b) {
    return 0;
}
struct inline_state inline_state_clone(const struct inline_state *x) {
    struct inline_state copy = *x;
    copy.inline_box = SHARE(copy.inline_box);
    copy.lines = slot_id_lines_id_map_clone(copy.lines);
    copy.run_children = slot_id_node_key_list_map_clone(copy.run_children);
    return copy;
}
bool inline_state_equal(const struct inline_state *a, const struct inline_state *b) {
    return u16_option_equal(a->native_hyphens, b->native_hyphens) && a->shaper == b->shaper && a->glyph_lines == b->glyph_lines && a->tight_width == b->tight_width && a->env_revision == b->env_revision && (a->inline_box == b->inline_box || (a->inline_box && b->inline_box && style_box_style_equal(a->inline_box, b->inline_box))) && slot_id_lines_id_map_equal(a->lines, b->lines) && slot_id_node_key_list_map_equal(a->run_children, b->run_children);
}
int inline_state_compare(const struct inline_state *a, const struct inline_state *b) {
    int order = u16_option_compare(a->native_hyphens, b->native_hyphens);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = (a->env_revision > b->env_revision) - (a->env_revision < b->env_revision);
    if (!order) order = (!a->inline_box || !b->inline_box ? !!a->inline_box - !!b->inline_box : style_box_style_compare(a->inline_box, b->inline_box));
    if (!order) order = slot_id_lines_id_map_compare(a->lines, b->lines);
    return order ? order : slot_id_node_key_list_map_compare(a->run_children, b->run_children);
}
struct run_presentation run_presentation_clone(const struct run_presentation *x) {
    return *x;
}
bool run_presentation_equal(const struct run_presentation *a, const struct run_presentation *b) {
    return size_range_equal(a->range, b->range) && a->size == b->size && a->color_rgba == b->color_rgba && a->decorations == b->decorations;
}
int run_presentation_compare(const struct run_presentation *a, const struct run_presentation *b) {
    int order = size_range_compare(a->range, b->range);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->color_rgba > b->color_rgba) - (a->color_rgba < b->color_rgba);
    return order ? order : (a->decorations > b->decorations) - (a->decorations < b->decorations);
}
struct clamped_ellipsis clamped_ellipsis_clone(const struct clamped_ellipsis *x) {
    return *x;
}
bool clamped_ellipsis_equal(const struct clamped_ellipsis *a, const struct clamped_ellipsis *b) {
    return a->face == b->face && a->gid == b->gid && a->advance == b->advance && a->x_offset == b->x_offset && a->y_offset == b->y_offset && f32_option_equal(a->content_left, b->content_left) && a->width == b->width;
}
int clamped_ellipsis_compare(const struct clamped_ellipsis *a, const struct clamped_ellipsis *b) {
    int order = (a->face > b->face) - (a->face < b->face);
    if (!order) order = (a->gid > b->gid) - (a->gid < b->gid);
    if (!order) order = (a->advance > b->advance) - (a->advance < b->advance);
    if (!order) order = (a->x_offset > b->x_offset) - (a->x_offset < b->x_offset);
    if (!order) order = (a->y_offset > b->y_offset) - (a->y_offset < b->y_offset);
    if (!order) order = f32_option_compare(a->content_left, b->content_left);
    return order ? order : (a->width > b->width) - (a->width < b->width);
}
struct leaf_asked leaf_asked_clone(const struct leaf_asked *x) {
    return *x;
}
bool leaf_asked_equal(const struct leaf_asked *a, const struct leaf_asked *b) {
    return a->host == b->host && i32_x2_equal(&a->shrunk, &b->shrunk) && i32_option_equal(a->height, b->height);
}
int leaf_asked_compare(const struct leaf_asked *a, const struct leaf_asked *b) {
    int order = (a->host > b->host) - (a->host < b->host);
    if (!order) order = i32_x2_compare(&a->shrunk, &b->shrunk);
    return order ? order : i32_option_compare(a->height, b->height);
}
struct driver_text driver_text_clone(const struct driver_text *x) {
    struct driver_text copy = *x;
    switch (copy.kind) {
    case DRIVER_TEXT_SUMMARIZED:
        copy.summarized = SHARE(copy.summarized);
        break;
    default:
        break;
    }
    return copy;
}
bool driver_text_equal(const struct driver_text *a, const struct driver_text *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DRIVER_TEXT_PLAIN:
        return slice_equal(a->plain, b->plain);
    case DRIVER_TEXT_SUMMARIZED:
        return (a->summarized == b->summarized || (a->summarized && b->summarized && text_data_equal(a->summarized, b->summarized)));
    default:
        return true;
    }
}
int driver_text_compare(const struct driver_text *a, const struct driver_text *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DRIVER_TEXT_PLAIN: {
        return slice_compare(a->plain, b->plain);
    }
    case DRIVER_TEXT_SUMMARIZED: {
        return (!a->summarized || !b->summarized ? !!a->summarized - !!b->summarized : text_data_compare(a->summarized, b->summarized));
    }
    default:
        return 0;
    }
}
struct core_leaf core_leaf_clone(const struct core_leaf *x) {
    struct core_leaf copy = *x;
    copy.text = driver_text_clone(&copy.text);
    copy.extras = copy.extras ? BOX(*copy.extras) : nullptr;
    copy.measurer = SHARE(copy.measurer);
    copy.asked = SHARE(copy.asked);
    return copy;
}
bool core_leaf_equal(const struct core_leaf *a, const struct core_leaf *b) {
    return a->kind == b->kind && driver_text_equal(&a->text, &b->text) && (a->extras == b->extras || (a->extras && b->extras && leaf_extras_equal(a->extras, b->extras))) && font_size_equal(a->font, b->font) && (a->measurer == b->measurer || (a->measurer && b->measurer && text_source_equal(a->measurer, b->measurer))) && (a->asked == b->asked || (a->asked && b->asked && leaf_asked_equal(a->asked, b->asked))) && i32_measurement_pair_option_equal(a->at_width, b->at_width) && a->multiple_widths == b->multiple_widths && measurement_i32_option_pair_option_equal(a->intrinsic, b->intrinsic) && a->first_line == b->first_line;
}
int core_leaf_compare(const struct core_leaf *a, const struct core_leaf *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = driver_text_compare(&a->text, &b->text);
    if (!order) order = (!a->extras || !b->extras ? !!a->extras - !!b->extras : leaf_extras_compare(a->extras, b->extras));
    if (!order) order = font_size_compare(a->font, b->font);
    if (!order) order = (!a->measurer || !b->measurer ? !!a->measurer - !!b->measurer : text_source_compare(a->measurer, b->measurer));
    if (!order) order = (!a->asked || !b->asked ? !!a->asked - !!b->asked : leaf_asked_compare(a->asked, b->asked));
    if (!order) order = i32_measurement_pair_option_compare(a->at_width, b->at_width);
    if (!order) order = (a->multiple_widths > b->multiple_widths) - (a->multiple_widths < b->multiple_widths);
    if (!order) order = measurement_i32_option_pair_option_compare(a->intrinsic, b->intrinsic);
    return order ? order : (a->first_line > b->first_line) - (a->first_line < b->first_line);
}
struct button_leaf button_leaf_clone(const struct button_leaf *x) {
    struct button_leaf copy = *x;
    copy.metrics = SHARE(copy.metrics);
    return copy;
}
bool button_leaf_equal(const struct button_leaf *a, const struct button_leaf *b) {
    return (a->metrics == b->metrics || (a->metrics && b->metrics && button_metrics_equal(a->metrics, b->metrics))) && u32_x2_equal(&a->configuration, &b->configuration) && slice_equal(a->title, b->title) && slice_option_x1_equal(&a->titles, &b->titles) && i32_x2_equal(&a->symbol, &b->symbol) && a->first_line == b->first_line;
}
int button_leaf_compare(const struct button_leaf *a, const struct button_leaf *b) {
    int order = (!a->metrics || !b->metrics ? !!a->metrics - !!b->metrics : button_metrics_compare(a->metrics, b->metrics));
    if (!order) order = u32_x2_compare(&a->configuration, &b->configuration);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_option_x1_compare(&a->titles, &b->titles);
    if (!order) order = i32_x2_compare(&a->symbol, &b->symbol);
    return order ? order : (a->first_line > b->first_line) - (a->first_line < b->first_line);
}
struct typographic_leaf typographic_leaf_clone(const struct typographic_leaf *x) {
    struct typographic_leaf copy = *x;
    copy.base = core_leaf_clone(&copy.base);
    copy.runs = owned_text_run_list_option_clone(copy.runs);
    return copy;
}
bool typographic_leaf_equal(const struct typographic_leaf *a, const struct typographic_leaf *b) {
    return core_leaf_equal(&a->base, &b->base) && typography_rows_option_equal(a->typography, b->typography) && owned_text_run_list_option_equal(a->runs, b->runs);
}
int typographic_leaf_compare(const struct typographic_leaf *a, const struct typographic_leaf *b) {
    int order = core_leaf_compare(&a->base, &b->base);
    if (!order) order = typography_rows_option_compare(a->typography, b->typography);
    return order ? order : owned_text_run_list_option_compare(a->runs, b->runs);
}
struct typographic_leaf_option typographic_leaf_option_clone(struct typographic_leaf_option x) {
    struct typographic_leaf_option copy = x;
    if (copy.some) copy.value = typographic_leaf_clone(&copy.value);
    return copy;
}
bool typographic_leaf_option_equal(struct typographic_leaf_option a, struct typographic_leaf_option b) {
    return a.some == b.some && (!a.some || typographic_leaf_equal(&a.value, &b.value));
}
int typographic_leaf_option_compare(struct typographic_leaf_option a, struct typographic_leaf_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return typographic_leaf_compare(&a.value, &b.value);
}
struct sized_text sized_text_clone(const struct sized_text *x) {
    struct sized_text copy = *x;
    copy.drawn = typographic_leaf_clone(&copy.drawn);
    copy.whole = typographic_leaf_option_clone(copy.whole);
    return copy;
}
bool sized_text_equal(const struct sized_text *a, const struct sized_text *b) {
    return typographic_leaf_equal(&a->drawn, &b->drawn) && typographic_leaf_option_equal(a->whole, b->whole);
}
int sized_text_compare(const struct sized_text *a, const struct sized_text *b) {
    int order = typographic_leaf_compare(&a->drawn, &b->drawn);
    return order ? order : typographic_leaf_option_compare(a->whole, b->whole);
}
struct i32_x2_sized_text_shared_pair i32_x2_sized_text_shared_pair_clone(const struct i32_x2_sized_text_shared_pair *x) {
    struct i32_x2_sized_text_shared_pair copy = *x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool i32_x2_sized_text_shared_pair_equal(const struct i32_x2_sized_text_shared_pair *a, const struct i32_x2_sized_text_shared_pair *b) {
    return i32_x2_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && sized_text_equal(a->second, b->second)));
}
int i32_x2_sized_text_shared_pair_compare(const struct i32_x2_sized_text_shared_pair *a, const struct i32_x2_sized_text_shared_pair *b) {
    int order = i32_x2_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : sized_text_compare(a->second, b->second));
}
struct i32_x2_sized_text_shared_pair_option i32_x2_sized_text_shared_pair_option_clone(struct i32_x2_sized_text_shared_pair_option x) {
    struct i32_x2_sized_text_shared_pair_option copy = x;
    if (copy.some) copy.value = i32_x2_sized_text_shared_pair_clone(&copy.value);
    return copy;
}
bool i32_x2_sized_text_shared_pair_option_equal(struct i32_x2_sized_text_shared_pair_option a, struct i32_x2_sized_text_shared_pair_option b) {
    return a.some == b.some && (!a.some || i32_x2_sized_text_shared_pair_equal(&a.value, &b.value));
}
int i32_x2_sized_text_shared_pair_option_compare(struct i32_x2_sized_text_shared_pair_option a, struct i32_x2_sized_text_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return i32_x2_sized_text_shared_pair_compare(&a.value, &b.value);
}
struct i32_x2_sized_text_shared_pair_option_x2 i32_x2_sized_text_shared_pair_option_x2_clone(const struct i32_x2_sized_text_shared_pair_option_x2 *x) {
    struct i32_x2_sized_text_shared_pair_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = i32_x2_sized_text_shared_pair_option_clone(copy.at[i]);
    return copy;
}
bool i32_x2_sized_text_shared_pair_option_x2_equal(const struct i32_x2_sized_text_shared_pair_option_x2 *a, const struct i32_x2_sized_text_shared_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(i32_x2_sized_text_shared_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int i32_x2_sized_text_shared_pair_option_x2_compare(const struct i32_x2_sized_text_shared_pair_option_x2 *a, const struct i32_x2_sized_text_shared_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = i32_x2_sized_text_shared_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fitting_leaf fitting_leaf_clone(const struct fitting_leaf *x) {
    struct fitting_leaf copy = *x;
    copy.own = sized_text_clone(&copy.own);
    copy.shrunk = i32_x2_sized_text_shared_pair_option_x2_clone(&copy.shrunk);
    return copy;
}
bool fitting_leaf_equal(const struct fitting_leaf *a, const struct fitting_leaf *b) {
    return sized_text_equal(&a->own, &b->own) && font_start_equal(a->start, b->start) && a->least == b->least && i32_x2_sized_text_shared_pair_option_x2_equal(&a->shrunk, &b->shrunk);
}
int fitting_leaf_compare(const struct fitting_leaf *a, const struct fitting_leaf *b) {
    int order = sized_text_compare(&a->own, &b->own);
    if (!order) order = font_start_compare(a->start, b->start);
    if (!order) order = (a->least > b->least) - (a->least < b->least);
    return order ? order : i32_x2_sized_text_shared_pair_option_x2_compare(&a->shrunk, &b->shrunk);
}
struct button_chrome_option button_chrome_option_clone(struct button_chrome_option x) {
    return x;
}
bool button_chrome_option_equal(struct button_chrome_option a, struct button_chrome_option b) {
    return a.some == b.some && (!a.some || button_chrome_equal(a.value, b.value));
}
int button_chrome_option_compare(struct button_chrome_option a, struct button_chrome_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return button_chrome_compare(a.value, b.value);
}
struct subtitle subtitle_clone(const struct subtitle *x) {
    return *x;
}
bool subtitle_equal(const struct subtitle *a, const struct subtitle *b) {
    return slice_equal(a->text, b->text) && font_size_equal(a->font, b->font) && i32_x2_equal(&a->insets, &b->insets);
}
int subtitle_compare(const struct subtitle *a, const struct subtitle *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = font_size_compare(a->font, b->font);
    return order ? order : i32_x2_compare(&a->insets, &b->insets);
}
struct subtitle_option subtitle_option_clone(struct subtitle_option x) {
    return x;
}
bool subtitle_option_equal(struct subtitle_option a, struct subtitle_option b) {
    return a.some == b.some && (!a.some || subtitle_equal(&a.value, &b.value));
}
int subtitle_option_compare(struct subtitle_option a, struct subtitle_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return subtitle_compare(&a.value, &b.value);
}
struct leaf_extras leaf_extras_clone(const struct leaf_extras *x) {
    return *x;
}
bool leaf_extras_equal(const struct leaf_extras *a, const struct leaf_extras *b) {
    return slice_option_equal(a->reservation, b->reservation)
        && f32_f32_pair_option_equal(a->natural, b->natural)
        && layout_unit_option_equal(a->native_baseline, b->native_baseline)
        && button_chrome_option_equal(a->button_chrome, b->button_chrome)
        && f64_option_equal(a->authored_ratio, b->authored_ratio)
#if EXACT_HOST_APPKIT
        && i32_x2_equal(&a->field_padding, &b->field_padding)
#endif
        && subtitle_option_equal(a->subtitle, b->subtitle);
}
int leaf_extras_compare(const struct leaf_extras *a, const struct leaf_extras *b) {
    int order = 0;
    if (!order) order = slice_option_compare(a->reservation, b->reservation);
    if (!order) order = f32_f32_pair_option_compare(a->natural, b->natural);
    if (!order) order = layout_unit_option_compare(a->native_baseline, b->native_baseline);
    if (!order) order = button_chrome_option_compare(a->button_chrome, b->button_chrome);
    if (!order) order = f64_option_compare(a->authored_ratio, b->authored_ratio);
#if EXACT_HOST_APPKIT
    if (!order) order = i32_x2_compare(&a->field_padding, &b->field_padding);
#endif
    if (!order) order = subtitle_option_compare(a->subtitle, b->subtitle);
    return order;
}
struct published_delta published_delta_clone(const struct published_delta *x) {
    struct published_delta copy = *x;
    copy.interior = SHARE(copy.interior);
    return copy;
}
bool published_delta_equal(const struct published_delta *a, const struct published_delta *b) {
    return layout_seam_rect_equal(a->rect, b->rect) && a->baseline == b->baseline && a->first_line == b->first_line && a->shrunk == b->shrunk && (a->interior == b->interior || (a->interior && b->interior && layout_interior_equal(a->interior, b->interior))) && a->participates == b->participates && a->left == b->left;
}
int published_delta_compare(const struct published_delta *a, const struct published_delta *b) {
    int order = layout_seam_rect_compare(a->rect, b->rect);
    if (!order) order = (a->baseline > b->baseline) - (a->baseline < b->baseline);
    if (!order) order = (a->first_line > b->first_line) - (a->first_line < b->first_line);
    if (!order) order = (a->shrunk > b->shrunk) - (a->shrunk < b->shrunk);
    if (!order) order = (!a->interior || !b->interior ? !!a->interior - !!b->interior : layout_interior_compare(a->interior, b->interior));
    if (!order) order = (a->participates > b->participates) - (a->participates < b->participates);
    return order ? order : (a->left > b->left) - (a->left < b->left);
}
struct published_delta_option published_delta_option_clone(struct published_delta_option x) {
    struct published_delta_option copy = x;
    if (copy.some) copy.value = published_delta_clone(&copy.value);
    return copy;
}
bool published_delta_option_equal(struct published_delta_option a, struct published_delta_option b) {
    return a.some == b.some && (!a.some || published_delta_equal(&a.value, &b.value));
}
int published_delta_option_compare(struct published_delta_option a, struct published_delta_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return published_delta_compare(&a.value, &b.value);
}
struct node_meta node_meta_clone(const struct node_meta *x) {
    struct node_meta copy = *x;
    copy.style = SHARE(copy.style);
    copy.text = driver_text_clone(&copy.text);
    copy.root = copy.root ? BOX(*copy.root) : nullptr;
    copy.captions = SHARE(copy.captions);
    copy.interior = SHARE(copy.interior);
    copy.last_delta = published_delta_option_clone(copy.last_delta);
    return copy;
}
bool node_meta_equal(const struct node_meta *a, const struct node_meta *b) {
    return node_key_option_equal(a->key, b->key) && slot_id_option_equal(a->parent, b->parent) && a->kind == b->kind && (a->style == b->style || (a->style && b->style && computed_style_equal(a->style, b->style))) && driver_text_equal(&a->text, &b->text) && (a->root == b->root || (a->root && b->root && root_meta_equal((*a->root), (*b->root)))) && a->is_caption == b->is_caption && a->markdown == b->markdown && (a->captions == b->captions || (a->captions && b->captions && slot_id_list_equal((*a->captions), (*b->captions)))) && node_key_option_equal(a->placed_parent, b->placed_parent) && layout_point_equal(a->placed_offset, b->placed_offset) && layout_size_equal(a->size, b->size) && layout_unit_equal(a->baseline, b->baseline) && (a->interior == b->interior || (a->interior && b->interior && layout_interior_equal(a->interior, b->interior))) && a->participates == b->participates && a->first_baseline == b->first_baseline && a->leaf_stale == b->leaf_stale && layout_unit_option_equal(a->native_baseline, b->native_baseline) && published_delta_option_equal(a->last_delta, b->last_delta);
}
int node_meta_compare(const struct node_meta *a, const struct node_meta *b) {
    int order = node_key_option_compare(a->key, b->key);
    if (!order) order = slot_id_option_compare(a->parent, b->parent);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (!a->style || !b->style ? !!a->style - !!b->style : computed_style_compare(a->style, b->style));
    if (!order) order = driver_text_compare(&a->text, &b->text);
    if (!order) order = (!a->root || !b->root ? !!a->root - !!b->root : root_meta_compare((*a->root), (*b->root)));
    if (!order) order = (a->is_caption > b->is_caption) - (a->is_caption < b->is_caption);
    if (!order) order = (a->markdown > b->markdown) - (a->markdown < b->markdown);
    if (!order) order = (!a->captions || !b->captions ? !!a->captions - !!b->captions : slot_id_list_compare((*a->captions), (*b->captions)));
    if (!order) order = node_key_option_compare(a->placed_parent, b->placed_parent);
    if (!order) order = layout_point_compare(a->placed_offset, b->placed_offset);
    if (!order) order = layout_size_compare(a->size, b->size);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = (!a->interior || !b->interior ? !!a->interior - !!b->interior : layout_interior_compare(a->interior, b->interior));
    if (!order) order = (a->participates > b->participates) - (a->participates < b->participates);
    if (!order) order = (a->first_baseline > b->first_baseline) - (a->first_baseline < b->first_baseline);
    if (!order) order = (a->leaf_stale > b->leaf_stale) - (a->leaf_stale < b->leaf_stale);
    if (!order) order = layout_unit_option_compare(a->native_baseline, b->native_baseline);
    return order ? order : published_delta_option_compare(a->last_delta, b->last_delta);
}
struct driver_job driver_job_clone(const struct driver_job *x) {
    struct driver_job copy = *x;
    copy.value = live_job_simple_tree_layout_releases_option_clone(copy.value);
    return copy;
}
bool driver_job_equal(const struct driver_job *a, const struct driver_job *b) {
    return live_job_simple_tree_layout_releases_option_equal(a->value, b->value);
}
int driver_job_compare(const struct driver_job *a, const struct driver_job *b) {
    return live_job_simple_tree_layout_releases_option_compare(a->value, b->value);
}
struct pages_page_node_meta_box_box_list pages_page_node_meta_box_box_list_clone(struct pages_page_node_meta_box_box_list x) {
    struct pages_page_node_meta_box_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_node_meta_box_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_node_meta_box_box_list_equal(struct pages_page_node_meta_box_box_list a, struct pages_page_node_meta_box_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_node_meta_box_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_node_meta_box_box_list_compare(struct pages_page_node_meta_box_box_list a, struct pages_page_node_meta_box_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_node_meta_box_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_node_meta_box layout_pages_pages_node_meta_box_clone(const struct layout_pages_pages_node_meta_box *x) {
    struct layout_pages_pages_node_meta_box copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_node_meta_box_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_node_meta_box_equal(const struct layout_pages_pages_node_meta_box *a, const struct layout_pages_pages_node_meta_box *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_node_meta_box_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_node_meta_box_compare(const struct layout_pages_pages_node_meta_box *a, const struct layout_pages_pages_node_meta_box *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_node_meta_box_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct driver_undo_list_list driver_undo_list_list_clone(struct driver_undo_list_list x) {
    struct driver_undo_list_list copy = COPY(x);
    EACH (item, copy) *item = driver_undo_list_clone((*item));
    return copy;
}
bool driver_undo_list_list_equal(struct driver_undo_list_list a, struct driver_undo_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(driver_undo_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int driver_undo_list_list_compare(struct driver_undo_list_list a, struct driver_undo_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = driver_undo_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct driver_undo_list driver_undo_list_clone(struct driver_undo_list x) {
    struct driver_undo_list copy = COPY(x);
    EACH (item, copy) *item = driver_undo_clone(item);
    return copy;
}
bool driver_undo_list_equal(struct driver_undo_list a, struct driver_undo_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(driver_undo_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int driver_undo_list_compare(struct driver_undo_list a, struct driver_undo_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = driver_undo_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct undo_log undo_log_clone(const struct undo_log *x) {
    struct undo_log copy = *x;
    copy.full = driver_undo_list_list_clone(copy.full);
    copy.last = driver_undo_list_clone(copy.last);
    return copy;
}
bool undo_log_equal(const struct undo_log *a, const struct undo_log *b) {
    return driver_undo_list_list_equal(a->full, b->full) && driver_undo_list_equal(a->last, b->last);
}
int undo_log_compare(const struct undo_log *a, const struct undo_log *b) {
    int order = driver_undo_list_list_compare(a->full, b->full);
    return order ? order : driver_undo_list_compare(a->last, b->last);
}
struct text_edit text_edit_clone(const struct text_edit *x) {
    struct text_edit copy = *x;
    copy.copy = copy.copy ? BOX(text_copy_clone(copy.copy)) : nullptr;
    return copy;
}
bool text_edit_equal(const struct text_edit *a, const struct text_edit *b) {
    return a->compared == b->compared && (a->copy == b->copy || (a->copy && b->copy && text_copy_equal(a->copy, b->copy)));
}
int text_edit_compare(const struct text_edit *a, const struct text_edit *b) {
    int order = (a->compared > b->compared) - (a->compared < b->compared);
    return order ? order : (!a->copy || !b->copy ? !!a->copy - !!b->copy : text_copy_compare(a->copy, b->copy));
}
struct text_edit_option text_edit_option_clone(struct text_edit_option x) {
    struct text_edit_option copy = x;
    if (copy.some) copy.value = text_edit_clone(&copy.value);
    return copy;
}
bool text_edit_option_equal(struct text_edit_option a, struct text_edit_option b) {
    return a.some == b.some && (!a.some || text_edit_equal(&a.value, &b.value));
}
int text_edit_option_compare(struct text_edit_option a, struct text_edit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_edit_compare(&a.value, &b.value);
}
struct aside_list aside_list_clone(struct aside_list x) {
    struct aside_list copy = COPY(x);
    return copy;
}
bool aside_list_equal(struct aside_list a, struct aside_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(aside_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int aside_list_compare(struct aside_list a, struct aside_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = aside_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_tables_box_option table_tables_box_option_clone(struct table_tables_box_option x) {
    struct table_tables_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(table_tables_clone(copy.value)) : nullptr;
    return copy;
}
bool table_tables_box_option_equal(struct table_tables_box_option a, struct table_tables_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && table_tables_equal(a.value, b.value))));
}
int table_tables_box_option_compare(struct table_tables_box_option a, struct table_tables_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : table_tables_compare(a.value, b.value));
}
struct unmount_removing unmount_removing_clone(const struct unmount_removing *x) {
    struct unmount_removing copy = *x;
    copy.old = copy.old ? BOX(node_meta_clone(copy.old)) : nullptr;
    copy.orphans = node_key_list_clone(copy.orphans);
    return copy;
}
bool unmount_removing_equal(const struct unmount_removing *a, const struct unmount_removing *b) {
    return slot_id_equal(a->slot, b->slot) && (a->old == b->old || (a->old && b->old && node_meta_equal(a->old, b->old))) && size_option_equal(a->root_at, b->root_at) && a->was_abs == b->was_abs && bool_solver_pair_option_equal(a->old_button, b->old_button) && a->removed == b->removed && node_key_list_equal(a->orphans, b->orphans);
}
int unmount_removing_compare(const struct unmount_removing *a, const struct unmount_removing *b) {
    int order = slot_id_compare(a->slot, b->slot);
    if (!order) order = (!a->old || !b->old ? !!a->old - !!b->old : node_meta_compare(a->old, b->old));
    if (!order) order = size_option_compare(a->root_at, b->root_at);
    if (!order) order = (a->was_abs > b->was_abs) - (a->was_abs < b->was_abs);
    if (!order) order = bool_solver_pair_option_compare(a->old_button, b->old_button);
    if (!order) order = (a->removed > b->removed) - (a->removed < b->removed);
    return order ? order : node_key_list_compare(a->orphans, b->orphans);
}
struct unmounting unmounting_clone(const struct unmounting *x) {
    struct unmounting copy = *x;
    switch (copy.kind) {
    case UNMOUNTING_RESTORING:
        copy.restoring.second = slot_id_list_clone(copy.restoring.second);
        break;
    case UNMOUNTING_REMOVING:
        copy.removing = unmount_removing_clone(&copy.removing);
        break;
    default:
        break;
    }
    return copy;
}
bool unmounting_equal(const struct unmounting *a, const struct unmounting *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case UNMOUNTING_RESTORING:
        return slot_id_equal(a->restoring.first, b->restoring.first) && slot_id_list_equal(a->restoring.second, b->restoring.second);
    case UNMOUNTING_REMOVING:
        return unmount_removing_equal(&a->removing, &b->removing);
    default:
        return true;
    }
}
int unmounting_compare(const struct unmounting *a, const struct unmounting *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case UNMOUNTING_RESTORING: {
        int order = slot_id_compare(a->restoring.first, b->restoring.first);
        return order ? order : slot_id_list_compare(a->restoring.second, b->restoring.second);
    }
    case UNMOUNTING_REMOVING: {
        return unmount_removing_compare(&a->removing, &b->removing);
    }
    default:
        return 0;
    }
}
struct unmounting_option unmounting_option_clone(struct unmounting_option x) {
    struct unmounting_option copy = x;
    if (copy.some) copy.value = unmounting_clone(&copy.value);
    return copy;
}
bool unmounting_option_equal(struct unmounting_option a, struct unmounting_option b) {
    return a.some == b.some && (!a.some || unmounting_equal(&a.value, &b.value));
}
int unmounting_option_compare(struct unmounting_option a, struct unmounting_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return unmounting_compare(&a.value, &b.value);
}
struct core_layout_driver core_layout_driver_clone(const struct core_layout_driver *x) {
    struct core_layout_driver copy = *x;
    copy.job = driver_job_clone(&copy.job);
    copy.key_to_slot = layout_pages_pages_slot_id_clone(&copy.key_to_slot);
    copy.nodes = layout_pages_pages_node_meta_box_clone(&copy.nodes);
    copy.roots = slot_id_list_clone(copy.roots);
    copy.top_layer = slot_id_list_clone(copy.top_layer);
    copy.abs_nodes = slot_id_set_clone(copy.abs_nodes);
    copy.buttons = SHARE(copy.buttons);
    copy.measurer = SHARE(copy.measurer);
    copy.asked = SHARE(copy.asked);
    copy.releafed = slot_id_list_clone(copy.releafed);
    copy.root_specs = node_key_constraint_space_solver_triple_list_clone(copy.root_specs);
    copy.undo = undo_log_clone(&copy.undo);
    copy.text_edit = text_edit_option_clone(copy.text_edit);
    copy.meta_saved = node_marks_clone(&copy.meta_saved);
    copy.text_saved = node_marks_clone(&copy.text_saved);
    copy.dirty_seen = node_marks_clone(&copy.dirty_seen);
    copy.styled = layout_kind_computed_style_shared_style_box_style_shared_triple_list_clone(copy.styled);
    copy.styled_before = layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_clone(copy.styled_before);
    copy.default_viewport = SHARE(copy.default_viewport);
    copy.intrinsic = slot_id_f32_f32_pair_map_clone(copy.intrinsic);
    copy.reservations = slot_id_slice_map_clone(copy.reservations);
#if !EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES
    copy.face_rooms = slot_id_f32_i32_pair_map_x1_clone(&copy.face_rooms);
#endif
#if EXACT_CORE_PRODUCT && !EXACT_CANVAS_IMAGES
    copy.face_rooms = slot_id_f32_i32_pair_map_x0_clone(&copy.face_rooms);
#endif
    copy.text_runs = slot_id_owned_text_run_list_map_clone(copy.text_runs);
    copy.env = copy.env ? BOX(*copy.env) : nullptr;
    copy.env_before = env_layout_env_box_option_clone(copy.env_before);
    copy.covered = slot_id_set_clone(copy.covered);
#if EXACT_APPLE
    copy.spacing = copy.spacing ? BOX(spacing_spacing_clone(copy.spacing)) : nullptr;
#endif
    copy.asides = aside_list_clone(copy.asides);
    copy.math = copy.math ? BOX(box_math_clone(copy.math)) : nullptr;
    copy.inset_changes = inset_changes_clone(&copy.inset_changes);
    copy.observations = SHARE(copy.observations);
    copy.observations_before = SHARE(copy.observations_before);
    copy.tables = copy.tables ? BOX(table_tables_clone(copy.tables)) : nullptr;
    copy.tables_before = table_tables_box_option_clone(copy.tables_before);
    copy.dirty_buttons = slot_id_set_clone(copy.dirty_buttons);
    copy.unmounting = unmounting_option_clone(copy.unmounting);
    copy.inline_ = copy.inline_ ? BOX(inline_state_clone(copy.inline_)) : nullptr;
    return copy;
}
bool core_layout_driver_equal(const struct core_layout_driver *a, const struct core_layout_driver *b) {
    return driver_job_equal(&a->job, &b->job)
        && layout_pages_pages_slot_id_equal(&a->key_to_slot, &b->key_to_slot)
        && layout_pages_pages_node_meta_box_equal(&a->nodes, &b->nodes)
        && slot_id_list_equal(a->roots, b->roots)
        && slot_id_list_equal(a->top_layer, b->top_layer)
        && slot_id_set_equal(a->abs_nodes, b->abs_nodes)
        && (a->buttons == b->buttons || (a->buttons && b->buttons && node_key_bool_solver_pair_map_equal((*a->buttons), (*b->buttons))))
        && (a->measurer == b->measurer || (a->measurer && b->measurer && text_source_equal(a->measurer, b->measurer)))
        && (a->asked == b->asked || (a->asked && b->asked && leaf_asked_equal(a->asked, b->asked)))
        && a->txn_active == b->txn_active
        && size_option_equal(a->rollback_count, b->rollback_count)
        && slot_id_list_equal(a->releafed, b->releafed)
        && node_key_constraint_space_solver_triple_list_equal(a->root_specs, b->root_specs)
        && undo_log_equal(&a->undo, &b->undo)
        && text_edit_option_equal(a->text_edit, b->text_edit)
        && node_marks_equal(&a->meta_saved, &b->meta_saved)
        && node_marks_equal(&a->text_saved, &b->text_saved)
        && node_marks_equal(&a->dirty_seen, &b->dirty_seen)
        && layout_kind_computed_style_shared_style_box_style_shared_triple_list_equal(a->styled, b->styled)
        && layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_equal(a->styled_before, b->styled_before)
        && (a->default_viewport == b->default_viewport || (a->default_viewport && b->default_viewport && style_box_style_equal(a->default_viewport, b->default_viewport)))
        && slot_id_f32_f32_pair_map_equal(a->intrinsic, b->intrinsic)
        && slot_id_slice_map_equal(a->reservations, b->reservations)
#if !EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES
        && slot_id_f32_i32_pair_map_x1_equal(&a->face_rooms, &b->face_rooms)
#endif
#if EXACT_CORE_PRODUCT && !EXACT_CANVAS_IMAGES
        && slot_id_f32_i32_pair_map_x0_equal(&a->face_rooms, &b->face_rooms)
#endif
        && a->names_titles == b->names_titles
        && slot_id_owned_text_run_list_map_equal(a->text_runs, b->text_runs)
        && constraints_equal(a->viewport_space, b->viewport_space)
        && constraints_option_equal(a->viewport_space_before, b->viewport_space_before)
        && i32_x4_equal(&a->safe_area, &b->safe_area)
        && i32_x4_option_equal(a->safe_area_before, b->safe_area_before)
        && (a->env == b->env || (a->env && b->env && env_layout_env_equal(a->env, b->env)))
        && env_layout_env_box_option_equal(a->env_before, b->env_before)
        && slot_id_set_equal(a->covered, b->covered)
#if EXACT_APPLE
        && (a->spacing == b->spacing || (a->spacing && b->spacing && spacing_spacing_equal(a->spacing, b->spacing)))
#endif
        && aside_list_equal(a->asides, b->asides)
        && (a->math == b->math || (a->math && b->math && box_math_equal(a->math, b->math)))
        && slot_id_bool_pair_option_equal(a->math_slot, b->math_slot)
        && inset_changes_equal(&a->inset_changes, &b->inset_changes)
        && slot_id_core_fault_pair_option_equal(a->refused_style, b->refused_style)
        && (a->observations == b->observations || (a->observations && b->observations && observations_equal(a->observations, b->observations)))
        && (a->observations_before == b->observations_before || (a->observations_before && b->observations_before && observations_equal(a->observations_before, b->observations_before)))
        && (a->tables == b->tables || (a->tables && b->tables && table_tables_equal(a->tables, b->tables)))
        && table_tables_box_option_equal(a->tables_before, b->tables_before)
        && a->terminal_tables == b->terminal_tables
        && a->native_button_sizing == b->native_button_sizing
        && slot_id_set_equal(a->dirty_buttons, b->dirty_buttons)
        && a->title_insets == b->title_insets
        && unmounting_option_equal(a->unmounting, b->unmounting)
        && a->tracks == b->tracks
        && a->typography == b->typography
        && shaper_mut_option_equal(a->late_shaper, b->late_shaper)
        && (a->inline_ == b->inline_ || (a->inline_ && b->inline_ && inline_state_equal(a->inline_, b->inline_)));
}
int core_layout_driver_compare(const struct core_layout_driver *a, const struct core_layout_driver *b) {
    int order = 0;
    if (!order) order = driver_job_compare(&a->job, &b->job);
    if (!order) order = layout_pages_pages_slot_id_compare(&a->key_to_slot, &b->key_to_slot);
    if (!order) order = layout_pages_pages_node_meta_box_compare(&a->nodes, &b->nodes);
    if (!order) order = slot_id_list_compare(a->roots, b->roots);
    if (!order) order = slot_id_list_compare(a->top_layer, b->top_layer);
    if (!order) order = slot_id_set_compare(a->abs_nodes, b->abs_nodes);
    if (!order) order = (!a->buttons || !b->buttons ? !!a->buttons - !!b->buttons : node_key_bool_solver_pair_map_compare((*a->buttons), (*b->buttons)));
    if (!order) order = (!a->measurer || !b->measurer ? !!a->measurer - !!b->measurer : text_source_compare(a->measurer, b->measurer));
    if (!order) order = (!a->asked || !b->asked ? !!a->asked - !!b->asked : leaf_asked_compare(a->asked, b->asked));
    if (!order) order = (a->txn_active > b->txn_active) - (a->txn_active < b->txn_active);
    if (!order) order = size_option_compare(a->rollback_count, b->rollback_count);
    if (!order) order = slot_id_list_compare(a->releafed, b->releafed);
    if (!order) order = node_key_constraint_space_solver_triple_list_compare(a->root_specs, b->root_specs);
    if (!order) order = undo_log_compare(&a->undo, &b->undo);
    if (!order) order = text_edit_option_compare(a->text_edit, b->text_edit);
    if (!order) order = node_marks_compare(&a->meta_saved, &b->meta_saved);
    if (!order) order = node_marks_compare(&a->text_saved, &b->text_saved);
    if (!order) order = node_marks_compare(&a->dirty_seen, &b->dirty_seen);
    if (!order) order = layout_kind_computed_style_shared_style_box_style_shared_triple_list_compare(a->styled, b->styled);
    if (!order) order = layout_kind_computed_style_shared_style_box_style_shared_triple_list_option_compare(a->styled_before, b->styled_before);
    if (!order) order = (!a->default_viewport || !b->default_viewport ? !!a->default_viewport - !!b->default_viewport : style_box_style_compare(a->default_viewport, b->default_viewport));
    if (!order) order = slot_id_f32_f32_pair_map_compare(a->intrinsic, b->intrinsic);
    if (!order) order = slot_id_slice_map_compare(a->reservations, b->reservations);
#if !EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES
    if (!order) order = slot_id_f32_i32_pair_map_x1_compare(&a->face_rooms, &b->face_rooms);
#endif
#if EXACT_CORE_PRODUCT && !EXACT_CANVAS_IMAGES
    if (!order) order = slot_id_f32_i32_pair_map_x0_compare(&a->face_rooms, &b->face_rooms);
#endif
    if (!order) order = (a->names_titles > b->names_titles) - (a->names_titles < b->names_titles);
    if (!order) order = slot_id_owned_text_run_list_map_compare(a->text_runs, b->text_runs);
    if (!order) order = constraints_compare(a->viewport_space, b->viewport_space);
    if (!order) order = constraints_option_compare(a->viewport_space_before, b->viewport_space_before);
    if (!order) order = i32_x4_compare(&a->safe_area, &b->safe_area);
    if (!order) order = i32_x4_option_compare(a->safe_area_before, b->safe_area_before);
    if (!order) order = (!a->env || !b->env ? !!a->env - !!b->env : env_layout_env_compare(a->env, b->env));
    if (!order) order = env_layout_env_box_option_compare(a->env_before, b->env_before);
    if (!order) order = slot_id_set_compare(a->covered, b->covered);
#if EXACT_APPLE
    if (!order) order = (!a->spacing || !b->spacing ? !!a->spacing - !!b->spacing : spacing_spacing_compare(a->spacing, b->spacing));
#endif
    if (!order) order = aside_list_compare(a->asides, b->asides);
    if (!order) order = (!a->math || !b->math ? !!a->math - !!b->math : box_math_compare(a->math, b->math));
    if (!order) order = slot_id_bool_pair_option_compare(a->math_slot, b->math_slot);
    if (!order) order = inset_changes_compare(&a->inset_changes, &b->inset_changes);
    if (!order) order = slot_id_core_fault_pair_option_compare(a->refused_style, b->refused_style);
    if (!order) order = (!a->observations || !b->observations ? !!a->observations - !!b->observations : observations_compare(a->observations, b->observations));
    if (!order) order = (!a->observations_before || !b->observations_before ? !!a->observations_before - !!b->observations_before : observations_compare(a->observations_before, b->observations_before));
    if (!order) order = (!a->tables || !b->tables ? !!a->tables - !!b->tables : table_tables_compare(a->tables, b->tables));
    if (!order) order = table_tables_box_option_compare(a->tables_before, b->tables_before);
    if (!order) order = (a->terminal_tables > b->terminal_tables) - (a->terminal_tables < b->terminal_tables);
    if (!order) order = (a->native_button_sizing > b->native_button_sizing) - (a->native_button_sizing < b->native_button_sizing);
    if (!order) order = slot_id_set_compare(a->dirty_buttons, b->dirty_buttons);
    if (!order) order = (a->title_insets > b->title_insets) - (a->title_insets < b->title_insets);
    if (!order) order = unmounting_option_compare(a->unmounting, b->unmounting);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = shaper_mut_option_compare(a->late_shaper, b->late_shaper);
    if (!order) order = (!a->inline_ || !b->inline_ ? !!a->inline_ - !!b->inline_ : inline_state_compare(a->inline_, b->inline_));
    return order;
}
struct math_env math_env_clone(const struct math_env *x) {
    return *x;
}
bool math_env_equal(const struct math_env *a, const struct math_env *b) {
    return (a->document == b->document || (a->document && b->document && env_layout_env_equal(a->document, b->document))) && a->input_px == b->input_px && a->root_font == b->root_font && a->line == b->line && f32_font_calculation_mut_pair_option_equal(a->font, b->font) && i32_x5_equal(&a->local, &b->local) && (a->regional == b->regional || (a->regional && b->regional && i32_x4_x5_equal(a->regional, b->regional))) && i32_x4_equal(&a->extension, &b->extension) && (a->pane == b->pane || (a->pane && b->pane && pane_query_equal(a->pane, b->pane))) && a->rtl == b->rtl && (a->read == b->read || (a->read && b->read && inset_reads_equal((*a->read), (*b->read))));
}
int math_env_compare(const struct math_env *a, const struct math_env *b) {
    int order = (!a->document || !b->document ? !!a->document - !!b->document : env_layout_env_compare(a->document, b->document));
    if (!order) order = (a->input_px > b->input_px) - (a->input_px < b->input_px);
    if (!order) order = (a->root_font > b->root_font) - (a->root_font < b->root_font);
    if (!order) order = 0;
    if (!order) order = f32_font_calculation_mut_pair_option_compare(a->font, b->font);
    if (!order) order = i32_x5_compare(&a->local, &b->local);
    if (!order) order = (!a->regional || !b->regional ? !!a->regional - !!b->regional : i32_x4_x5_compare(a->regional, b->regional));
    if (!order) order = i32_x4_compare(&a->extension, &b->extension);
    if (!order) order = (!a->pane || !b->pane ? !!a->pane - !!b->pane : pane_query_compare(a->pane, b->pane));
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    return order ? order : (!a->read || !b->read ? !!a->read - !!b->read : inset_reads_compare((*a->read), (*b->read)));
}
struct inset_reads inset_reads_clone(struct inset_reads x) {
    return x;
}
bool inset_reads_equal(struct inset_reads a, struct inset_reads b) {
    return a.window == b.window && a.local_edges == b.local_edges && i32_x4_equal(&a.region_credit, &b.region_credit) && a.region_edges == b.region_edges && a.view_edges == b.view_edges && a.container == b.container;
}
int inset_reads_compare(struct inset_reads a, struct inset_reads b) {
    int order = (a.window > b.window) - (a.window < b.window);
    if (!order) order = (a.local_edges > b.local_edges) - (a.local_edges < b.local_edges);
    if (!order) order = i32_x4_compare(&a.region_credit, &b.region_credit);
    if (!order) order = (a.region_edges > b.region_edges) - (a.region_edges < b.region_edges);
    if (!order) order = (a.view_edges > b.view_edges) - (a.view_edges < b.view_edges);
    return order ? order : (a.container > b.container) - (a.container < b.container);
}
struct math_op math_op_clone(struct math_op x) {
    return x;
}
bool math_op_equal(struct math_op a, struct math_op b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MATH_OP_INPUT:
        return a.input == b.input;
    case MATH_OP_POINTS:
        return a.points == b.points;
    case MATH_OP_PERCENT:
        return a.percent == b.percent;
    case MATH_OP_NUMBER:
        return a.number == b.number;
    case MATH_OP_CALC:
        return a.calc.percent == b.calc.percent && a.calc.pixels == b.calc.pixels;
    case MATH_OP_ENV:
        return a.env.edge == b.env.edge && a.env.fallback == b.env.fallback;
    case MATH_OP_VIEWPORT:
        return a.viewport.unit == b.viewport.unit && a.viewport.value == b.viewport.value;
    case MATH_OP_REM:
        return a.rem == b.rem;
    case MATH_OP_LH:
        return a.lh == b.lh;
    case MATH_OP_PX:
        return a.px == b.px;
    case MATH_OP_PERCENT_F64:
        return a.percent_f64 == b.percent_f64;
    case MATH_OP_VIEWPORT_F64:
        return a.viewport_f64.first == b.viewport_f64.first && a.viewport_f64.second == b.viewport_f64.second;
    case MATH_OP_CONTAINER:
        return a.container.first == b.container.first && a.container.second == b.container.second;
    case MATH_OP_ENV_INSET:
        return a.env_inset == b.env_inset;
    case MATH_OP_LOCAL_INSET:
        return a.local_inset == b.local_inset;
    case MATH_OP_LOCAL_REGION:
        return a.local_region.region == b.local_region.region && a.local_region.edge == b.local_region.edge;
    case MATH_OP_WINDOW_INSET:
        return a.window_inset.maximum == b.window_inset.maximum && a.window_inset.edge == b.window_inset.edge && f32_option_equal(a.window_inset.floor, b.window_inset.floor);
    case MATH_OP_BAR:
        return a.bar == b.bar;
    case MATH_OP_REGION:
        return a.region.region == b.region.region && a.region.edge == b.region.edge;
    case MATH_OP_REGION_PLUS:
        return a.region_plus.first == b.region_plus.first && a.region_plus.second == b.region_plus.second && a.region_plus.third == b.region_plus.third;
    case MATH_OP_SEGMENT:
        return a.segment.first == b.segment.first && a.segment.second == b.segment.second && a.segment.third == b.segment.third;
    case MATH_OP_SEGMENT_PLUS:
        return a.segment_plus.first == b.segment_plus.first && a.segment_plus.second == b.segment_plus.second && a.segment_plus.third == b.segment_plus.third && a.segment_plus.fourth == b.segment_plus.fourth;
    case MATH_OP_TITLE_BAR:
        return a.title_bar.first == b.title_bar.first && f32_f32_pair_option_equal(a.title_bar.second, b.title_bar.second);
    case MATH_OP_SUM:
        return a.sum.first == b.sum.first && a.sum.second == b.sum.second;
    case MATH_OP_PRODUCT:
        return a.product.first == b.product.first && a.product.second == b.product.second;
    case MATH_OP_NEGATE:
        return a.negate == b.negate;
    case MATH_OP_INVERT:
        return a.invert == b.invert;
    case MATH_OP_MIN:
        return a.min.first == b.min.first && a.min.second == b.min.second;
    case MATH_OP_MAX:
        return a.max.first == b.max.first && a.max.second == b.max.second;
    case MATH_OP_CLAMP:
        return a.clamp.first == b.clamp.first && a.clamp.second == b.clamp.second && a.clamp.third == b.clamp.third;
    default:
        return true;
    }
}
int math_op_compare(struct math_op a, struct math_op b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MATH_OP_INPUT: {
        return (a.input > b.input) - (a.input < b.input);
    }
    case MATH_OP_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    case MATH_OP_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    case MATH_OP_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case MATH_OP_CALC: {
        int order = (a.calc.percent > b.calc.percent) - (a.calc.percent < b.calc.percent);
        return order ? order : (a.calc.pixels > b.calc.pixels) - (a.calc.pixels < b.calc.pixels);
    }
    case MATH_OP_ENV: {
        int order = (a.env.edge > b.env.edge) - (a.env.edge < b.env.edge);
        return order ? order : (a.env.fallback > b.env.fallback) - (a.env.fallback < b.env.fallback);
    }
    case MATH_OP_VIEWPORT: {
        int order = (a.viewport.unit > b.viewport.unit) - (a.viewport.unit < b.viewport.unit);
        return order ? order : (a.viewport.value > b.viewport.value) - (a.viewport.value < b.viewport.value);
    }
    case MATH_OP_REM: {
        return (a.rem > b.rem) - (a.rem < b.rem);
    }
    case MATH_OP_LH: {
        return (a.lh > b.lh) - (a.lh < b.lh);
    }
    case MATH_OP_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case MATH_OP_PERCENT_F64: {
        return (a.percent_f64 > b.percent_f64) - (a.percent_f64 < b.percent_f64);
    }
    case MATH_OP_VIEWPORT_F64: {
        int order = (a.viewport_f64.first > b.viewport_f64.first) - (a.viewport_f64.first < b.viewport_f64.first);
        return order ? order : (a.viewport_f64.second > b.viewport_f64.second) - (a.viewport_f64.second < b.viewport_f64.second);
    }
    case MATH_OP_CONTAINER: {
        int order = (a.container.first > b.container.first) - (a.container.first < b.container.first);
        return order ? order : (a.container.second > b.container.second) - (a.container.second < b.container.second);
    }
    case MATH_OP_ENV_INSET: {
        return (a.env_inset > b.env_inset) - (a.env_inset < b.env_inset);
    }
    case MATH_OP_LOCAL_INSET: {
        return (a.local_inset > b.local_inset) - (a.local_inset < b.local_inset);
    }
    case MATH_OP_LOCAL_REGION: {
        int order = (a.local_region.region > b.local_region.region) - (a.local_region.region < b.local_region.region);
        return order ? order : (a.local_region.edge > b.local_region.edge) - (a.local_region.edge < b.local_region.edge);
    }
    case MATH_OP_WINDOW_INSET: {
        int order = (a.window_inset.maximum > b.window_inset.maximum) - (a.window_inset.maximum < b.window_inset.maximum);
        if (!order) order = (a.window_inset.edge > b.window_inset.edge) - (a.window_inset.edge < b.window_inset.edge);
        return order ? order : f32_option_compare(a.window_inset.floor, b.window_inset.floor);
    }
    case MATH_OP_BAR: {
        return (a.bar > b.bar) - (a.bar < b.bar);
    }
    case MATH_OP_REGION: {
        int order = (a.region.region > b.region.region) - (a.region.region < b.region.region);
        return order ? order : (a.region.edge > b.region.edge) - (a.region.edge < b.region.edge);
    }
    case MATH_OP_REGION_PLUS: {
        int order = (a.region_plus.first > b.region_plus.first) - (a.region_plus.first < b.region_plus.first);
        if (!order) order = (a.region_plus.second > b.region_plus.second) - (a.region_plus.second < b.region_plus.second);
        return order ? order : (a.region_plus.third > b.region_plus.third) - (a.region_plus.third < b.region_plus.third);
    }
    case MATH_OP_SEGMENT: {
        int order = (a.segment.first > b.segment.first) - (a.segment.first < b.segment.first);
        if (!order) order = (a.segment.second > b.segment.second) - (a.segment.second < b.segment.second);
        return order ? order : (a.segment.third > b.segment.third) - (a.segment.third < b.segment.third);
    }
    case MATH_OP_SEGMENT_PLUS: {
        int order = (a.segment_plus.first > b.segment_plus.first) - (a.segment_plus.first < b.segment_plus.first);
        if (!order) order = (a.segment_plus.second > b.segment_plus.second) - (a.segment_plus.second < b.segment_plus.second);
        if (!order) order = (a.segment_plus.third > b.segment_plus.third) - (a.segment_plus.third < b.segment_plus.third);
        return order ? order : (a.segment_plus.fourth > b.segment_plus.fourth) - (a.segment_plus.fourth < b.segment_plus.fourth);
    }
    case MATH_OP_TITLE_BAR: {
        int order = (a.title_bar.first > b.title_bar.first) - (a.title_bar.first < b.title_bar.first);
        return order ? order : f32_f32_pair_option_compare(a.title_bar.second, b.title_bar.second);
    }
    case MATH_OP_SUM: {
        int order = (a.sum.first > b.sum.first) - (a.sum.first < b.sum.first);
        return order ? order : (a.sum.second > b.sum.second) - (a.sum.second < b.sum.second);
    }
    case MATH_OP_PRODUCT: {
        int order = (a.product.first > b.product.first) - (a.product.first < b.product.first);
        return order ? order : (a.product.second > b.product.second) - (a.product.second < b.product.second);
    }
    case MATH_OP_NEGATE: {
        return (a.negate > b.negate) - (a.negate < b.negate);
    }
    case MATH_OP_INVERT: {
        return (a.invert > b.invert) - (a.invert < b.invert);
    }
    case MATH_OP_MIN: {
        int order = (a.min.first > b.min.first) - (a.min.first < b.min.first);
        return order ? order : (a.min.second > b.min.second) - (a.min.second < b.min.second);
    }
    case MATH_OP_MAX: {
        int order = (a.max.first > b.max.first) - (a.max.first < b.max.first);
        return order ? order : (a.max.second > b.max.second) - (a.max.second < b.max.second);
    }
    case MATH_OP_CLAMP: {
        int order = (a.clamp.first > b.clamp.first) - (a.clamp.first < b.clamp.first);
        if (!order) order = (a.clamp.second > b.clamp.second) - (a.clamp.second < b.clamp.second);
        return order ? order : (a.clamp.third > b.clamp.third) - (a.clamp.third < b.clamp.third);
    }
    default:
        return 0;
    }
}
struct box_math box_math_clone(const struct box_math *x) {
    struct box_math copy = *x;
    copy.nodes = slot_id_set_clone(copy.nodes);
    return copy;
}
bool box_math_equal(const struct box_math *a, const struct box_math *b) {
    return a->resolve == b->resolve && a->lines == b->lines && font_size_option_equal(a->font, b->font) && body_font_equal(a->root, b->root) && body_font_option_equal(a->before, b->before) && slot_id_set_equal(a->nodes, b->nodes);
}
int box_math_compare(const struct box_math *a, const struct box_math *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = font_size_option_compare(a->font, b->font);
    if (!order) order = body_font_compare(a->root, b->root);
    if (!order) order = body_font_option_compare(a->before, b->before);
    return order ? order : slot_id_set_compare(a->nodes, b->nodes);
}
struct pane_query pane_query_clone(const struct pane_query *x) {
    return *x;
}
bool pane_query_equal(const struct pane_query *a, const struct pane_query *b) {
    return i32_option_x2_equal(&a->size, &b->size) && i32_x3_option_equal(a->minimum_margins, b->minimum_margins) && i32_x2_equal(&a->bar, &b->bar) && i32_x2_equal(&a->readable, &b->readable);
}
int pane_query_compare(const struct pane_query *a, const struct pane_query *b) {
    int order = i32_option_x2_compare(&a->size, &b->size);
    if (!order) order = i32_x3_option_compare(a->minimum_margins, b->minimum_margins);
    if (!order) order = i32_x2_compare(&a->bar, &b->bar);
    return order ? order : i32_x2_compare(&a->readable, &b->readable);
}
struct depths depths_clone(const struct depths *x) {
    struct depths copy = *x;
    copy.regions = SHARE(copy.regions);
    return copy;
}
bool depths_equal(const struct depths *a, const struct depths *b) {
    return i32_x5_equal(&a->insets, &b->insets) && (a->regions == b->regions || (a->regions && b->regions && i32_x4_x5_equal(a->regions, b->regions)));
}
int depths_compare(const struct depths *a, const struct depths *b) {
    int order = i32_x5_compare(&a->insets, &b->insets);
    return order ? order : (!a->regions || !b->regions ? !!a->regions - !!b->regions : i32_x4_x5_compare(a->regions, b->regions));
}
struct slot_id_expansion_map slot_id_expansion_map_clone(struct slot_id_expansion_map x) {
    struct slot_id_expansion_map copy = COPY(x);
    return copy;
}
bool slot_id_expansion_map_equal(struct slot_id_expansion_map a, struct slot_id_expansion_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && expansion_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_expansion_map_compare(struct slot_id_expansion_map a, struct slot_id_expansion_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expansion_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_pane_query_map slot_id_pane_query_map_clone(struct slot_id_pane_query_map x) {
    struct slot_id_pane_query_map copy = COPY(x);
    return copy;
}
bool slot_id_pane_query_map_equal(struct slot_id_pane_query_map a, struct slot_id_pane_query_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && pane_query_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_pane_query_map_compare(struct slot_id_pane_query_map a, struct slot_id_pane_query_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = pane_query_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_depths_map slot_id_depths_map_clone(struct slot_id_depths_map x) {
    struct slot_id_depths_map copy = COPY(x);
    EACH (item, copy) {
        item->value = depths_clone(&item->value);
    }
    return copy;
}
bool slot_id_depths_map_equal(struct slot_id_depths_map a, struct slot_id_depths_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && depths_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_depths_map_compare(struct slot_id_depths_map a, struct slot_id_depths_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = depths_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct observations observations_clone(const struct observations *x) {
    struct observations copy = *x;
    copy.expansions = slot_id_expansion_map_clone(copy.expansions);
    copy.card_ports = slot_id_i32_x2_map_clone(copy.card_ports);
    copy.readable_lists = slot_id_i32_x2_map_clone(copy.readable_lists);
    copy.padding = slot_id_i32_option_x4_map_clone(copy.padding);
    copy.containers = slot_id_i32_i32_option_pair_map_clone(copy.containers);
    copy.queries = slot_id_pane_query_map_clone(copy.queries);
    copy.owners = slot_id_owner_block_map_clone(copy.owners);
    copy.readers = slot_id_depths_map_clone(copy.readers);
    copy.views = slot_id_view_regions_map_clone(copy.views);
    return copy;
}
bool observations_equal(const struct observations *a, const struct observations *b) {
    return slot_id_expansion_map_equal(a->expansions, b->expansions) && slot_id_i32_x2_map_equal(a->card_ports, b->card_ports) && slot_id_i32_x2_map_equal(a->readable_lists, b->readable_lists) && slot_id_i32_option_x4_map_equal(a->padding, b->padding) && slot_id_i32_i32_option_pair_map_equal(a->containers, b->containers) && slot_id_pane_query_map_equal(a->queries, b->queries) && slot_id_owner_block_map_equal(a->owners, b->owners) && slot_id_depths_map_equal(a->readers, b->readers) && slot_id_view_regions_map_equal(a->views, b->views);
}
int observations_compare(const struct observations *a, const struct observations *b) {
    int order = slot_id_expansion_map_compare(a->expansions, b->expansions);
    if (!order) order = slot_id_i32_x2_map_compare(a->card_ports, b->card_ports);
    if (!order) order = slot_id_i32_x2_map_compare(a->readable_lists, b->readable_lists);
    if (!order) order = slot_id_i32_option_x4_map_compare(a->padding, b->padding);
    if (!order) order = slot_id_i32_i32_option_pair_map_compare(a->containers, b->containers);
    if (!order) order = slot_id_pane_query_map_compare(a->queries, b->queries);
    if (!order) order = slot_id_owner_block_map_compare(a->owners, b->owners);
    if (!order) order = slot_id_depths_map_compare(a->readers, b->readers);
    return order ? order : slot_id_view_regions_map_compare(a->views, b->views);
}
struct allocation_cache allocation_cache_clone(const struct allocation_cache *x) {
    struct allocation_cache copy = *x;
    copy.ancestors = slot_id_owner_block_ref_i64_i64_triple_option_map_clone(copy.ancestors);
    copy.chain = slot_id_layout_point_pair_list_clone(copy.chain);
    return copy;
}
bool allocation_cache_equal(const struct allocation_cache *a, const struct allocation_cache *b) {
    return slot_id_owner_block_ref_i64_i64_triple_option_map_equal(a->ancestors, b->ancestors) && slot_id_layout_point_pair_list_equal(a->chain, b->chain) && a->cache_ancestors == b->cache_ancestors;
}
int allocation_cache_compare(const struct allocation_cache *a, const struct allocation_cache *b) {
    int order = slot_id_owner_block_ref_i64_i64_triple_option_map_compare(a->ancestors, b->ancestors);
    if (!order) order = slot_id_layout_point_pair_list_compare(a->chain, b->chain);
    return order ? order : (a->cache_ancestors > b->cache_ancestors) - (a->cache_ancestors < b->cache_ancestors);
}
struct expansion expansion_clone(const struct expansion *x) {
    return *x;
}
bool expansion_equal(const struct expansion *a, const struct expansion *b) {
    return a->policy == b->policy && i32_x4_equal(&a->by, &b->by) && a->whole == b->whole && layout_unit_option_equal(a->basis, b->basis) && size_option_equal(a->main, b->main) && a->stretch == b->stretch;
}
int expansion_compare(const struct expansion *a, const struct expansion *b) {
    int order = (a->policy > b->policy) - (a->policy < b->policy);
    if (!order) order = i32_x4_compare(&a->by, &b->by);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
    if (!order) order = layout_unit_option_compare(a->basis, b->basis);
    if (!order) order = size_option_compare(a->main, b->main);
    return order ? order : (a->stretch > b->stretch) - (a->stretch < b->stretch);
}
struct spacing_spacing spacing_spacing_clone(const struct spacing_spacing *x) {
    struct spacing_spacing copy = *x;
    copy.stale = slot_id_set_clone(copy.stale);
    copy.taken = slot_id_f32_x2_map_clone(copy.taken);
    return copy;
}
bool spacing_spacing_equal(const struct spacing_spacing *a, const struct spacing_spacing *b) {
    return slot_id_set_equal(a->stale, b->stale) && slot_id_f32_x2_map_equal(a->taken, b->taken);
}
int spacing_spacing_compare(const struct spacing_spacing *a, const struct spacing_spacing *b) {
    int order = slot_id_set_compare(a->stale, b->stale);
    return order ? order : slot_id_f32_x2_map_compare(a->taken, b->taken);
}
struct flush_marks flush_marks_clone(const struct flush_marks *x) {
    struct flush_marks copy = *x;
    copy.first = node_marks_clone(&copy.first);
    copy.second = fragment_arena_clone(&copy.second);
    return copy;
}
bool flush_marks_equal(const struct flush_marks *a, const struct flush_marks *b) {
    return node_marks_equal(&a->first, &b->first) && fragment_arena_equal(&a->second, &b->second);
}
int flush_marks_compare(const struct flush_marks *a, const struct flush_marks *b) {
    int order = node_marks_compare(&a->first, &b->first);
    return order ? order : fragment_arena_compare(&a->second, &b->second);
}
struct root_meta root_meta_clone(struct root_meta x) {
    return x;
}
bool root_meta_equal(struct root_meta a, struct root_meta b) {
    return constraints_option_equal(a.space, b.space) && node_key_option_equal(a.viewport, b.viewport);
}
int root_meta_compare(struct root_meta a, struct root_meta b) {
    int order = constraints_option_compare(a.space, b.space);
    return order ? order : node_key_option_compare(a.viewport, b.viewport);
}
struct table_placed table_placed_clone(const struct table_placed *x) {
    return *x;
}
bool table_placed_equal(const struct table_placed *a, const struct table_placed *b) {
    return slot_id_equal(a->table, b->table) && table_area_equal(a->area, b->area) && u32_u32_pair_equal(a->spans, b->spans) && a->columns == b->columns && a->grid == b->grid && size_option_equal(a->cell, b->cell);
}
int table_placed_compare(const struct table_placed *a, const struct table_placed *b) {
    int order = slot_id_compare(a->table, b->table);
    if (!order) order = table_area_compare(a->area, b->area);
    if (!order) order = u32_u32_pair_compare(a->spans, b->spans);
    if (!order) order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = (a->grid > b->grid) - (a->grid < b->grid);
    return order ? order : size_option_compare(a->cell, b->cell);
}
struct table_anonymous table_anonymous_clone(const struct table_anonymous *x) {
    struct table_anonymous copy = *x;
    copy.parts = slot_id_list_clone(copy.parts);
    return copy;
}
bool table_anonymous_equal(const struct table_anonymous *a, const struct table_anonymous *b) {
    return a->columns == b->columns && a->cell == b->cell && slot_id_list_equal(a->parts, b->parts) && node_key_option_equal(a->node, b->node);
}
int table_anonymous_compare(const struct table_anonymous *a, const struct table_anonymous *b) {
    int order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = (a->cell > b->cell) - (a->cell < b->cell);
    if (!order) order = slot_id_list_compare(a->parts, b->parts);
    return order ? order : node_key_option_compare(a->node, b->node);
}
struct table_context_option table_context_option_clone(struct table_context_option x) {
    return x;
}
bool table_context_option_equal(struct table_context_option a, struct table_context_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int table_context_option_compare(struct table_context_option a, struct table_context_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct table_anonymous_list table_anonymous_list_clone(struct table_anonymous_list x) {
    struct table_anonymous_list copy = COPY(x);
    EACH (item, copy) *item = table_anonymous_clone(item);
    return copy;
}
bool table_anonymous_list_equal(struct table_anonymous_list a, struct table_anonymous_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(table_anonymous_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int table_anonymous_list_compare(struct table_anonymous_list a, struct table_anonymous_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = table_anonymous_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct formed formed_clone(const struct formed *x) {
    struct formed copy = *x;
    copy.parts = slot_id_list_clone(copy.parts);
    copy.anon = table_anonymous_list_clone(copy.anon);
    return copy;
}
bool formed_equal(const struct formed *a, const struct formed *b) {
    return a->columns == b->columns && table_context_option_equal(a->context, b->context) && slot_id_list_equal(a->parts, b->parts) && table_anonymous_list_equal(a->anon, b->anon) && a->nested == b->nested;
}
int formed_compare(const struct formed *a, const struct formed *b) {
    int order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = table_context_option_compare(a->context, b->context);
    if (!order) order = slot_id_list_compare(a->parts, b->parts);
    if (!order) order = table_anonymous_list_compare(a->anon, b->anon);
    return order ? order : (a->nested > b->nested) - (a->nested < b->nested);
}
struct slot_id_formed_map slot_id_formed_map_clone(struct slot_id_formed_map x) {
    struct slot_id_formed_map copy = COPY(x);
    EACH (item, copy) {
        item->value = formed_clone(&item->value);
    }
    return copy;
}
bool slot_id_formed_map_equal(struct slot_id_formed_map a, struct slot_id_formed_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && formed_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_formed_map_compare(struct slot_id_formed_map a, struct slot_id_formed_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = formed_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_table_placed_map slot_id_table_placed_map_clone(struct slot_id_table_placed_map x) {
    struct slot_id_table_placed_map copy = COPY(x);
    return copy;
}
bool slot_id_table_placed_map_equal(struct slot_id_table_placed_map a, struct slot_id_table_placed_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && table_placed_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_table_placed_map_compare(struct slot_id_table_placed_map a, struct slot_id_table_placed_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = table_placed_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct table_tables table_tables_clone(const struct table_tables *x) {
    struct table_tables copy = *x;
    copy.stale = slot_id_set_clone(copy.stale);
    copy.dirty_parts = slot_id_set_clone(copy.dirty_parts);
    copy.dom_children = slot_id_slot_id_list_map_clone(copy.dom_children);
    copy.formed = slot_id_formed_map_clone(copy.formed);
    copy.placed = slot_id_table_placed_map_clone(copy.placed);
    copy.spans = slot_id_u32_option_u32_option_pair_map_clone(copy.spans);
    copy.anon = node_key_layout_point_map_clone(copy.anon);
    return copy;
}
bool table_tables_equal(const struct table_tables *a, const struct table_tables *b) {
    return slot_id_set_equal(a->stale, b->stale) && slot_id_set_equal(a->dirty_parts, b->dirty_parts) && slot_id_slot_id_list_map_equal(a->dom_children, b->dom_children) && slot_id_formed_map_equal(a->formed, b->formed) && slot_id_table_placed_map_equal(a->placed, b->placed) && slot_id_u32_option_u32_option_pair_map_equal(a->spans, b->spans) && node_key_layout_point_map_equal(a->anon, b->anon);
}
int table_tables_compare(const struct table_tables *a, const struct table_tables *b) {
    int order = slot_id_set_compare(a->stale, b->stale);
    if (!order) order = slot_id_set_compare(a->dirty_parts, b->dirty_parts);
    if (!order) order = slot_id_slot_id_list_map_compare(a->dom_children, b->dom_children);
    if (!order) order = slot_id_formed_map_compare(a->formed, b->formed);
    if (!order) order = slot_id_table_placed_map_compare(a->placed, b->placed);
    if (!order) order = slot_id_u32_option_u32_option_pair_map_compare(a->spans, b->spans);
    return order ? order : node_key_layout_point_map_compare(a->anon, b->anon);
}
struct templates_length templates_length_clone(struct templates_length x) {
    return x;
}
bool templates_length_equal(struct templates_length a, struct templates_length b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TEMPLATES_LENGTH_LENGTH_PX:
        return a.length_px == b.length_px;
    case TEMPLATES_LENGTH_LENGTH_REM:
        return a.length_rem == b.length_rem;
    case TEMPLATES_LENGTH_LENGTH_PERCENT:
        return a.length_percent == b.length_percent;
    default:
        return true;
    }
}
int templates_length_compare(struct templates_length a, struct templates_length b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TEMPLATES_LENGTH_LENGTH_PX: {
        return (a.length_px > b.length_px) - (a.length_px < b.length_px);
    }
    case TEMPLATES_LENGTH_LENGTH_REM: {
        return (a.length_rem > b.length_rem) - (a.length_rem < b.length_rem);
    }
    case TEMPLATES_LENGTH_LENGTH_PERCENT: {
        return (a.length_percent > b.length_percent) - (a.length_percent < b.length_percent);
    }
    default:
        return 0;
    }
}
struct templates_breadth templates_breadth_clone(struct templates_breadth x) {
    return x;
}
bool templates_breadth_equal(struct templates_breadth a, struct templates_breadth b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TEMPLATES_BREADTH_PX:
        return a.px == b.px;
    case TEMPLATES_BREADTH_REM:
        return a.rem == b.rem;
    case TEMPLATES_BREADTH_PERCENT:
        return a.percent == b.percent;
    case TEMPLATES_BREADTH_FR:
        return a.fr == b.fr;
    case TEMPLATES_BREADTH_FIT_PX:
        return a.fit_px == b.fit_px;
    case TEMPLATES_BREADTH_FIT_REM:
        return a.fit_rem == b.fit_rem;
    case TEMPLATES_BREADTH_FIT_PERCENT:
        return a.fit_percent == b.fit_percent;
    case TEMPLATES_BREADTH_MIN:
        return templates_length_equal(a.min.first, b.min.first) && templates_length_equal(a.min.second, b.min.second);
    default:
        return true;
    }
}
int templates_breadth_compare(struct templates_breadth a, struct templates_breadth b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TEMPLATES_BREADTH_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case TEMPLATES_BREADTH_REM: {
        return (a.rem > b.rem) - (a.rem < b.rem);
    }
    case TEMPLATES_BREADTH_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    case TEMPLATES_BREADTH_FR: {
        return (a.fr > b.fr) - (a.fr < b.fr);
    }
    case TEMPLATES_BREADTH_FIT_PX: {
        return (a.fit_px > b.fit_px) - (a.fit_px < b.fit_px);
    }
    case TEMPLATES_BREADTH_FIT_REM: {
        return (a.fit_rem > b.fit_rem) - (a.fit_rem < b.fit_rem);
    }
    case TEMPLATES_BREADTH_FIT_PERCENT: {
        return (a.fit_percent > b.fit_percent) - (a.fit_percent < b.fit_percent);
    }
    case TEMPLATES_BREADTH_MIN: {
        int order = templates_length_compare(a.min.first, b.min.first);
        return order ? order : templates_length_compare(a.min.second, b.min.second);
    }
    default:
        return 0;
    }
}
struct templates_breadth_option templates_breadth_option_clone(struct templates_breadth_option x) {
    return x;
}
bool templates_breadth_option_equal(struct templates_breadth_option a, struct templates_breadth_option b) {
    return a.some == b.some && (!a.some || templates_breadth_equal(a.value, b.value));
}
int templates_breadth_option_compare(struct templates_breadth_option a, struct templates_breadth_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return templates_breadth_compare(a.value, b.value);
}
struct templates_track templates_track_clone(const struct templates_track *x) {
    return *x;
}
bool templates_track_equal(const struct templates_track *a, const struct templates_track *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TEMPLATES_TRACK_SIZE:
        return templates_breadth_equal(a->size, b->size);
    case TEMPLATES_TRACK_MIN_MAX:
        return templates_breadth_equal(a->min_max.minimum, b->min_max.minimum) && templates_breadth_equal(a->min_max.maximum, b->min_max.maximum);
    case TEMPLATES_TRACK_AUTO_FILL:
        return templates_breadth_equal(a->auto_fill.first, b->auto_fill.first) && templates_breadth_option_equal(a->auto_fill.second, b->auto_fill.second);
    case TEMPLATES_TRACK_AUTO_FIT:
        return templates_breadth_equal(a->auto_fit.first, b->auto_fit.first) && templates_breadth_option_equal(a->auto_fit.second, b->auto_fit.second);
    default:
        return true;
    }
}
int templates_track_compare(const struct templates_track *a, const struct templates_track *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TEMPLATES_TRACK_SIZE: {
        return templates_breadth_compare(a->size, b->size);
    }
    case TEMPLATES_TRACK_MIN_MAX: {
        int order = templates_breadth_compare(a->min_max.minimum, b->min_max.minimum);
        return order ? order : templates_breadth_compare(a->min_max.maximum, b->min_max.maximum);
    }
    case TEMPLATES_TRACK_AUTO_FILL: {
        int order = templates_breadth_compare(a->auto_fill.first, b->auto_fill.first);
        return order ? order : templates_breadth_option_compare(a->auto_fill.second, b->auto_fill.second);
    }
    case TEMPLATES_TRACK_AUTO_FIT: {
        int order = templates_breadth_compare(a->auto_fit.first, b->auto_fit.first);
        return order ? order : templates_breadth_option_compare(a->auto_fit.second, b->auto_fit.second);
    }
    default:
        return 0;
    }
}
struct terminal_layout_driver terminal_layout_driver_clone(const struct terminal_layout_driver *x) {
    struct terminal_layout_driver copy = *x;
    copy.value = core_layout_driver_clone(&copy.value);
    return copy;
}
bool terminal_layout_driver_equal(const struct terminal_layout_driver *a, const struct terminal_layout_driver *b) {
    return core_layout_driver_equal(&a->value, &b->value);
}
int terminal_layout_driver_compare(const struct terminal_layout_driver *a, const struct terminal_layout_driver *b) {
    return core_layout_driver_compare(&a->value, &b->value);
}
struct text_data text_data_clone(const struct text_data *x) {
    struct text_data copy = *x;
    copy.lengths = size_size_pair_list_clone(copy.lengths);
    return copy;
}
bool text_data_equal(const struct text_data *a, const struct text_data *b) {
    return slice_equal(a->value, b->value) && size_size_pair_list_equal(a->lengths, b->lengths) && a->collapsed == b->collapsed;
}
int text_data_compare(const struct text_data *a, const struct text_data *b) {
    int order = slice_compare(a->value, b->value);
    if (!order) order = size_size_pair_list_compare(a->lengths, b->lengths);
    return order ? order : (a->collapsed > b->collapsed) - (a->collapsed < b->collapsed);
}
struct mount_identity mount_identity_clone(const struct mount_identity *x) {
    return *x;
}
bool mount_identity_equal(const struct mount_identity *a, const struct mount_identity *b) {
    (void)a;
    (void)b;
    return true;
}
int mount_identity_compare(const struct mount_identity *a, const struct mount_identity *b) {
    (void)a;
    (void)b;
    return 0;
}
struct histogram histogram_clone(const struct histogram *x) {
    struct histogram copy = *x;
    copy.pending = size_size_map_clone(copy.pending);
    copy.lengths = size_size_pair_list_clone(copy.lengths);
    return copy;
}
bool histogram_equal(const struct histogram *a, const struct histogram *b) {
    return size_size_map_equal(a->pending, b->pending) && a->line_length == b->line_length && size_size_pair_list_equal(a->lengths, b->lengths) && collapsed_equal(a->collapsed, b->collapsed);
}
int histogram_compare(const struct histogram *a, const struct histogram *b) {
    int order = size_size_map_compare(a->pending, b->pending);
    if (!order) order = (a->line_length > b->line_length) - (a->line_length < b->line_length);
    if (!order) order = size_size_pair_list_compare(a->lengths, b->lengths);
    return order ? order : collapsed_compare(a->collapsed, b->collapsed);
}
struct histogram_option histogram_option_clone(struct histogram_option x) {
    struct histogram_option copy = x;
    if (copy.some) copy.value = histogram_clone(&copy.value);
    return copy;
}
bool histogram_option_equal(struct histogram_option a, struct histogram_option b) {
    return a.some == b.some && (!a.some || histogram_equal(&a.value, &b.value));
}
int histogram_option_compare(struct histogram_option a, struct histogram_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return histogram_compare(&a.value, &b.value);
}
struct text_copy text_copy_clone(const struct text_copy *x) {
    struct text_copy copy = *x;
    copy.histogram = histogram_option_clone(copy.histogram);
    return copy;
}
bool text_copy_equal(const struct text_copy *a, const struct text_copy *b) {
    return slice_equal(a->value, b->value) && histogram_option_equal(a->histogram, b->histogram);
}
int text_copy_compare(const struct text_copy *a, const struct text_copy *b) {
    int order = slice_compare(a->value, b->value);
    return order ? order : histogram_option_compare(a->histogram, b->histogram);
}
struct driver_undo driver_undo_clone(const struct driver_undo *x) {
    struct driver_undo copy = *x;
    switch (copy.kind) {
    case DRIVER_UNDO_TEXT:
        copy.text.text = driver_text_clone(&copy.text.text);
        break;
    case DRIVER_UNDO_META:
        copy.meta.old = copy.meta.old ? BOX(node_meta_clone(copy.meta.old)) : nullptr;
        break;
    case DRIVER_UNDO_REMOVE:
        copy.remove.old = copy.remove.old ? BOX(node_meta_clone(copy.remove.old)) : nullptr;
        break;
    case DRIVER_UNDO_RUN_CHILDREN:
        copy.run_children.second = node_key_list_option_clone(copy.run_children.second);
        break;
    case DRIVER_UNDO_TEXT_RUNS:
        copy.text_runs.second = owned_text_run_list_option_clone(copy.text_runs.second);
        break;
    case DRIVER_UNDO_ASIDES:
        copy.asides = aside_list_clone(copy.asides);
        break;
    default:
        break;
    }
    return copy;
}
bool driver_undo_equal(const struct driver_undo *a, const struct driver_undo *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DRIVER_UNDO_INSERT:
        return slot_id_equal(a->insert.slot, b->insert.slot) && node_key_option_equal(a->insert.key, b->insert.key) && a->insert.was_root == b->insert.was_root && a->insert.was_abs == b->insert.was_abs;
    case DRIVER_UNDO_TEXT:
        return slot_id_equal(a->text.slot, b->text.slot) && driver_text_equal(&a->text.text, &b->text.text) && a->text.stale == b->text.stale;
    case DRIVER_UNDO_META:
        return slot_id_equal(a->meta.slot, b->meta.slot) && (a->meta.old == b->meta.old || (a->meta.old && b->meta.old && node_meta_equal(a->meta.old, b->meta.old)));
    case DRIVER_UNDO_REMOVE:
        return slot_id_equal(a->remove.slot, b->remove.slot) && (a->remove.old == b->remove.old || (a->remove.old && b->remove.old && node_meta_equal(a->remove.old, b->remove.old))) && size_option_equal(a->remove.root_at, b->remove.root_at) && a->remove.was_abs == b->remove.was_abs && bool_solver_pair_option_equal(a->remove.old_button, b->remove.old_button);
    case DRIVER_UNDO_ROOT_ADDED:
        return slot_id_equal(a->root_added, b->root_added);
    case DRIVER_UNDO_ROOT_REMOVED:
        return slot_id_equal(a->root_removed.slot, b->root_removed.slot) && a->root_removed.at == b->root_removed.at;
    case DRIVER_UNDO_ABSOLUTE:
        return slot_id_equal(a->absolute.first, b->absolute.first) && a->absolute.second == b->absolute.second;
    case DRIVER_UNDO_MATH_READER:
        return slot_id_equal(a->math_reader.first, b->math_reader.first) && a->math_reader.second == b->math_reader.second;
    case DRIVER_UNDO_INLINE_LINES:
        return slot_id_equal(a->inline_lines.first, b->inline_lines.first) && lines_id_option_equal(a->inline_lines.second, b->inline_lines.second);
    case DRIVER_UNDO_RUN_CHILDREN:
        return slot_id_equal(a->run_children.first, b->run_children.first) && node_key_list_option_equal(a->run_children.second, b->run_children.second);
    case DRIVER_UNDO_INTRINSIC:
        return slot_id_equal(a->intrinsic.first, b->intrinsic.first) && f32_f32_pair_option_equal(a->intrinsic.second, b->intrinsic.second);
    case DRIVER_UNDO_RESERVATION:
        return slot_id_equal(a->reservation.first, b->reservation.first) && slice_option_equal(a->reservation.second, b->reservation.second);
    case DRIVER_UNDO_FACE_ROOM:
        return slot_id_equal(a->face_room.first, b->face_room.first) && f32_i32_pair_option_equal(a->face_room.second, b->face_room.second);
    case DRIVER_UNDO_TEXT_RUNS:
        return slot_id_equal(a->text_runs.first, b->text_runs.first) && owned_text_run_list_option_equal(a->text_runs.second, b->text_runs.second);
    case DRIVER_UNDO_COVERED:
        return slot_id_equal(a->covered.first, b->covered.first) && a->covered.second == b->covered.second;
#if EXACT_APPLE
    case DRIVER_UNDO_SPACED:
        return slot_id_equal(a->spaced.first, b->spaced.first) && f32_x2_option_equal(a->spaced.second, b->spaced.second);
#endif
    case DRIVER_UNDO_ASIDES:
        return aside_list_equal(a->asides, b->asides);
    case DRIVER_UNDO_DIRTY_BUTTON:
        return slot_id_equal(a->dirty_button.first, b->dirty_button.first) && a->dirty_button.second == b->dirty_button.second;
#if EXACT_IOS
    case DRIVER_UNDO_TITLE_INSETS:
        return a->title_insets == b->title_insets;
#endif
    case DRIVER_UNDO_BUTTON_CHANGED:
        return node_key_equal(a->button_changed.key, b->button_changed.key) && bool_solver_pair_option_equal(a->button_changed.old, b->button_changed.old);
    case DRIVER_UNDO_KEYED:
        return node_key_equal(a->keyed, b->keyed);
    default:
        return true;
    }
}
int driver_undo_compare(const struct driver_undo *a, const struct driver_undo *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DRIVER_UNDO_INSERT: {
        int order = slot_id_compare(a->insert.slot, b->insert.slot);
        if (!order) order = node_key_option_compare(a->insert.key, b->insert.key);
        if (!order) order = (a->insert.was_root > b->insert.was_root) - (a->insert.was_root < b->insert.was_root);
        return order ? order : (a->insert.was_abs > b->insert.was_abs) - (a->insert.was_abs < b->insert.was_abs);
    }
    case DRIVER_UNDO_TEXT: {
        int order = slot_id_compare(a->text.slot, b->text.slot);
        if (!order) order = driver_text_compare(&a->text.text, &b->text.text);
        return order ? order : (a->text.stale > b->text.stale) - (a->text.stale < b->text.stale);
    }
    case DRIVER_UNDO_META: {
        int order = slot_id_compare(a->meta.slot, b->meta.slot);
        return order ? order : (!a->meta.old || !b->meta.old ? !!a->meta.old - !!b->meta.old : node_meta_compare(a->meta.old, b->meta.old));
    }
    case DRIVER_UNDO_REMOVE: {
        int order = slot_id_compare(a->remove.slot, b->remove.slot);
        if (!order) order = (!a->remove.old || !b->remove.old ? !!a->remove.old - !!b->remove.old : node_meta_compare(a->remove.old, b->remove.old));
        if (!order) order = size_option_compare(a->remove.root_at, b->remove.root_at);
        if (!order) order = (a->remove.was_abs > b->remove.was_abs) - (a->remove.was_abs < b->remove.was_abs);
        return order ? order : bool_solver_pair_option_compare(a->remove.old_button, b->remove.old_button);
    }
    case DRIVER_UNDO_ROOT_ADDED: {
        return slot_id_compare(a->root_added, b->root_added);
    }
    case DRIVER_UNDO_ROOT_REMOVED: {
        int order = slot_id_compare(a->root_removed.slot, b->root_removed.slot);
        return order ? order : (a->root_removed.at > b->root_removed.at) - (a->root_removed.at < b->root_removed.at);
    }
    case DRIVER_UNDO_ABSOLUTE: {
        int order = slot_id_compare(a->absolute.first, b->absolute.first);
        return order ? order : (a->absolute.second > b->absolute.second) - (a->absolute.second < b->absolute.second);
    }
    case DRIVER_UNDO_MATH_READER: {
        int order = slot_id_compare(a->math_reader.first, b->math_reader.first);
        return order ? order : (a->math_reader.second > b->math_reader.second) - (a->math_reader.second < b->math_reader.second);
    }
    case DRIVER_UNDO_INLINE_LINES: {
        int order = slot_id_compare(a->inline_lines.first, b->inline_lines.first);
        return order ? order : lines_id_option_compare(a->inline_lines.second, b->inline_lines.second);
    }
    case DRIVER_UNDO_RUN_CHILDREN: {
        int order = slot_id_compare(a->run_children.first, b->run_children.first);
        return order ? order : node_key_list_option_compare(a->run_children.second, b->run_children.second);
    }
    case DRIVER_UNDO_INTRINSIC: {
        int order = slot_id_compare(a->intrinsic.first, b->intrinsic.first);
        return order ? order : f32_f32_pair_option_compare(a->intrinsic.second, b->intrinsic.second);
    }
    case DRIVER_UNDO_RESERVATION: {
        int order = slot_id_compare(a->reservation.first, b->reservation.first);
        return order ? order : slice_option_compare(a->reservation.second, b->reservation.second);
    }
    case DRIVER_UNDO_FACE_ROOM: {
        int order = slot_id_compare(a->face_room.first, b->face_room.first);
        return order ? order : f32_i32_pair_option_compare(a->face_room.second, b->face_room.second);
    }
    case DRIVER_UNDO_TEXT_RUNS: {
        int order = slot_id_compare(a->text_runs.first, b->text_runs.first);
        return order ? order : owned_text_run_list_option_compare(a->text_runs.second, b->text_runs.second);
    }
    case DRIVER_UNDO_COVERED: {
        int order = slot_id_compare(a->covered.first, b->covered.first);
        return order ? order : (a->covered.second > b->covered.second) - (a->covered.second < b->covered.second);
    }
#if EXACT_APPLE
    case DRIVER_UNDO_SPACED: {
        int order = slot_id_compare(a->spaced.first, b->spaced.first);
        return order ? order : f32_x2_option_compare(a->spaced.second, b->spaced.second);
    }
#endif
    case DRIVER_UNDO_ASIDES: {
        return aside_list_compare(a->asides, b->asides);
    }
    case DRIVER_UNDO_DIRTY_BUTTON: {
        int order = slot_id_compare(a->dirty_button.first, b->dirty_button.first);
        return order ? order : (a->dirty_button.second > b->dirty_button.second) - (a->dirty_button.second < b->dirty_button.second);
    }
#if EXACT_IOS
    case DRIVER_UNDO_TITLE_INSETS: {
        return (a->title_insets > b->title_insets) - (a->title_insets < b->title_insets);
    }
#endif
    case DRIVER_UNDO_BUTTON_CHANGED: {
        int order = node_key_compare(a->button_changed.key, b->button_changed.key);
        return order ? order : bool_solver_pair_option_compare(a->button_changed.old, b->button_changed.old);
    }
    case DRIVER_UNDO_KEYED: {
        return node_key_compare(a->keyed, b->keyed);
    }
    default:
        return 0;
    }
}
struct node_meta_box_list node_meta_box_list_clone(struct node_meta_box_list x) {
    struct node_meta_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(node_meta_clone((*item))) : nullptr;
    return copy;
}
bool node_meta_box_list_equal(struct node_meta_box_list a, struct node_meta_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && node_meta_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int node_meta_box_list_compare(struct node_meta_box_list a, struct node_meta_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : node_meta_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_node_meta_box pages_page_node_meta_box_clone(const struct pages_page_node_meta_box *x) {
    struct pages_page_node_meta_box copy = *x;
    copy.slots = node_meta_box_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_node_meta_box_equal(const struct pages_page_node_meta_box *a, const struct pages_page_node_meta_box *b) {
    return a->number == b->number && node_meta_box_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_node_meta_box_compare(const struct pages_page_node_meta_box *a, const struct pages_page_node_meta_box *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = node_meta_box_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct u128_node_meta_box_pair_list u128_node_meta_box_pair_list_clone(struct u128_node_meta_box_pair_list x) {
    struct u128_node_meta_box_pair_list copy = COPY(x);
    EACH (item, copy) *item = u128_node_meta_box_pair_clone(item);
    return copy;
}
bool u128_node_meta_box_pair_list_equal(struct u128_node_meta_box_pair_list a, struct u128_node_meta_box_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u128_node_meta_box_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u128_node_meta_box_pair_list_compare(struct u128_node_meta_box_pair_list a, struct u128_node_meta_box_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u128_node_meta_box_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u128_node_meta_box_pair u128_node_meta_box_pair_clone(const struct u128_node_meta_box_pair *x) {
    struct u128_node_meta_box_pair copy = *x;
    copy.second = copy.second ? BOX(node_meta_clone(copy.second)) : nullptr;
    return copy;
}
bool u128_node_meta_box_pair_equal(const struct u128_node_meta_box_pair *a, const struct u128_node_meta_box_pair *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && node_meta_equal(a->second, b->second)));
}
int u128_node_meta_box_pair_compare(const struct u128_node_meta_box_pair *a, const struct u128_node_meta_box_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : node_meta_compare(a->second, b->second));
}
struct run_presentation_list run_presentation_list_clone(struct run_presentation_list x) {
    struct run_presentation_list copy = COPY(x);
    return copy;
}
bool run_presentation_list_equal(struct run_presentation_list a, struct run_presentation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(run_presentation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int run_presentation_list_compare(struct run_presentation_list a, struct run_presentation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = run_presentation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct math_op_option math_op_option_clone(struct math_op_option x) {
    return x;
}
bool math_op_option_equal(struct math_op_option a, struct math_op_option b) {
    return a.some == b.some && (!a.some || math_op_equal(a.value, b.value));
}
int math_op_option_compare(struct math_op_option a, struct math_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return math_op_compare(a.value, b.value);
}
struct math_op_list math_op_list_clone(struct math_op_list x) {
    struct math_op_list copy = COPY(x);
    return copy;
}
bool math_op_list_equal(struct math_op_list a, struct math_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(math_op_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int math_op_list_compare(struct math_op_list a, struct math_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = math_op_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct templates_track_list templates_track_list_clone(struct templates_track_list x) {
    struct templates_track_list copy = COPY(x);
    return copy;
}
bool templates_track_list_equal(struct templates_track_list a, struct templates_track_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(templates_track_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int templates_track_list_compare(struct templates_track_list a, struct templates_track_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = templates_track_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_templates_track_list_map u32_templates_track_list_map_clone(struct u32_templates_track_list_map x) {
    struct u32_templates_track_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = templates_track_list_clone(item->value);
    }
    return copy;
}
bool u32_templates_track_list_map_equal(struct u32_templates_track_list_map a, struct u32_templates_track_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && templates_track_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_templates_track_list_map_compare(struct u32_templates_track_list_map a, struct u32_templates_track_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = templates_track_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expansion_option expansion_option_clone(struct expansion_option x) {
    return x;
}
bool expansion_option_equal(struct expansion_option a, struct expansion_option b) {
    return a.some == b.some && (!a.some || expansion_equal(&a.value, &b.value));
}
int expansion_option_compare(struct expansion_option a, struct expansion_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expansion_compare(&a.value, &b.value);
}
struct driver_undo_option driver_undo_option_clone(struct driver_undo_option x) {
    struct driver_undo_option copy = x;
    if (copy.some) copy.value = driver_undo_clone(&copy.value);
    return copy;
}
bool driver_undo_option_equal(struct driver_undo_option a, struct driver_undo_option b) {
    return a.some == b.some && (!a.some || driver_undo_equal(&a.value, &b.value));
}
int driver_undo_option_compare(struct driver_undo_option a, struct driver_undo_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return driver_undo_compare(&a.value, &b.value);
}
struct driver_text_option driver_text_option_clone(struct driver_text_option x) {
    struct driver_text_option copy = x;
    if (copy.some) copy.value = driver_text_clone(&copy.value);
    return copy;
}
bool driver_text_option_equal(struct driver_text_option a, struct driver_text_option b) {
    return a.some == b.some && (!a.some || driver_text_equal(&a.value, &b.value));
}
int driver_text_option_compare(struct driver_text_option a, struct driver_text_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return driver_text_compare(&a.value, &b.value);
}
struct table_part_option table_part_option_clone(struct table_part_option x) {
    return x;
}
bool table_part_option_equal(struct table_part_option a, struct table_part_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int table_part_option_compare(struct table_part_option a, struct table_part_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct slot_id_node_meta_ref_pair_list slot_id_node_meta_ref_pair_list_clone(struct slot_id_node_meta_ref_pair_list x) {
    struct slot_id_node_meta_ref_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_node_meta_ref_pair_list_equal(struct slot_id_node_meta_ref_pair_list a, struct slot_id_node_meta_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_node_meta_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slot_id_node_meta_ref_pair_list_compare(struct slot_id_node_meta_ref_pair_list a, struct slot_id_node_meta_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_node_meta_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_node_meta_ref_pair slot_id_node_meta_ref_pair_clone(struct slot_id_node_meta_ref_pair x) {
    return x;
}
bool slot_id_node_meta_ref_pair_equal(struct slot_id_node_meta_ref_pair a, struct slot_id_node_meta_ref_pair b) {
    return slot_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && node_meta_equal(a.second, b.second)));
}
int slot_id_node_meta_ref_pair_compare(struct slot_id_node_meta_ref_pair a, struct slot_id_node_meta_ref_pair b) {
    int order = slot_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : node_meta_compare(a.second, b.second));
}
struct depths_option depths_option_clone(struct depths_option x) {
    struct depths_option copy = x;
    if (copy.some) copy.value = depths_clone(&copy.value);
    return copy;
}
bool depths_option_equal(struct depths_option a, struct depths_option b) {
    return a.some == b.some && (!a.some || depths_equal(&a.value, &b.value));
}
int depths_option_compare(struct depths_option a, struct depths_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return depths_compare(&a.value, &b.value);
}
struct node_meta_ref_list node_meta_ref_list_clone(struct node_meta_ref_list x) {
    struct node_meta_ref_list copy = COPY(x);
    return copy;
}
bool node_meta_ref_list_equal(struct node_meta_ref_list a, struct node_meta_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && node_meta_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int node_meta_ref_list_compare(struct node_meta_ref_list a, struct node_meta_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : node_meta_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_table_placed_pair_list slot_id_table_placed_pair_list_clone(struct slot_id_table_placed_pair_list x) {
    struct slot_id_table_placed_pair_list copy = COPY(x);
    return copy;
}
bool slot_id_table_placed_pair_list_equal(struct slot_id_table_placed_pair_list a, struct slot_id_table_placed_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_table_placed_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_table_placed_pair_list_compare(struct slot_id_table_placed_pair_list a, struct slot_id_table_placed_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_table_placed_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct formed_slot_id_table_placed_pair_list_pair formed_slot_id_table_placed_pair_list_pair_clone(const struct formed_slot_id_table_placed_pair_list_pair *x) {
    struct formed_slot_id_table_placed_pair_list_pair copy = *x;
    copy.first = formed_clone(&copy.first);
    copy.second = slot_id_table_placed_pair_list_clone(copy.second);
    return copy;
}
bool formed_slot_id_table_placed_pair_list_pair_equal(const struct formed_slot_id_table_placed_pair_list_pair *a, const struct formed_slot_id_table_placed_pair_list_pair *b) {
    return formed_equal(&a->first, &b->first) && slot_id_table_placed_pair_list_equal(a->second, b->second);
}
int formed_slot_id_table_placed_pair_list_pair_compare(const struct formed_slot_id_table_placed_pair_list_pair *a, const struct formed_slot_id_table_placed_pair_list_pair *b) {
    int order = formed_compare(&a->first, &b->first);
    return order ? order : slot_id_table_placed_pair_list_compare(a->second, b->second);
}
struct slot_id_table_placed_pair slot_id_table_placed_pair_clone(const struct slot_id_table_placed_pair *x) {
    return *x;
}
bool slot_id_table_placed_pair_equal(const struct slot_id_table_placed_pair *a, const struct slot_id_table_placed_pair *b) {
    return slot_id_equal(a->first, b->first) && table_placed_equal(&a->second, &b->second);
}
int slot_id_table_placed_pair_compare(const struct slot_id_table_placed_pair *a, const struct slot_id_table_placed_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : table_placed_compare(&a->second, &b->second);
}
struct driver_text_option_option driver_text_option_option_clone(struct driver_text_option_option x) {
    struct driver_text_option_option copy = x;
    if (copy.some) copy.value = driver_text_option_clone(copy.value);
    return copy;
}
bool driver_text_option_option_equal(struct driver_text_option_option a, struct driver_text_option_option b) {
    return a.some == b.some && (!a.some || driver_text_option_equal(a.value, b.value));
}
int driver_text_option_option_compare(struct driver_text_option_option a, struct driver_text_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return driver_text_option_compare(a.value, b.value);
}
struct templates_track_list_option templates_track_list_option_clone(struct templates_track_list_option x) {
    struct templates_track_list_option copy = x;
    if (copy.some) copy.value = templates_track_list_clone(copy.value);
    return copy;
}
bool templates_track_list_option_equal(struct templates_track_list_option a, struct templates_track_list_option b) {
    return a.some == b.some && (!a.some || templates_track_list_equal(a.value, b.value));
}
int templates_track_list_option_compare(struct templates_track_list_option a, struct templates_track_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return templates_track_list_compare(a.value, b.value);
}
struct templates_track_option templates_track_option_clone(struct templates_track_option x) {
    return x;
}
bool templates_track_option_equal(struct templates_track_option a, struct templates_track_option b) {
    return a.some == b.some && (!a.some || templates_track_equal(&a.value, &b.value));
}
int templates_track_option_compare(struct templates_track_option a, struct templates_track_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return templates_track_compare(&a.value, &b.value);
}
struct u16_math_op_list_pair u16_math_op_list_pair_clone(const struct u16_math_op_list_pair *x) {
    struct u16_math_op_list_pair copy = *x;
    copy.second = math_op_list_clone(copy.second);
    return copy;
}
bool u16_math_op_list_pair_equal(const struct u16_math_op_list_pair *a, const struct u16_math_op_list_pair *b) {
    return a->first == b->first && math_op_list_equal(a->second, b->second);
}
int u16_math_op_list_pair_compare(const struct u16_math_op_list_pair *a, const struct u16_math_op_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : math_op_list_compare(a->second, b->second);
}
struct u16_math_op_list_pair_option u16_math_op_list_pair_option_clone(struct u16_math_op_list_pair_option x) {
    struct u16_math_op_list_pair_option copy = x;
    if (copy.some) copy.value = u16_math_op_list_pair_clone(&copy.value);
    return copy;
}
bool u16_math_op_list_pair_option_equal(struct u16_math_op_list_pair_option a, struct u16_math_op_list_pair_option b) {
    return a.some == b.some && (!a.some || u16_math_op_list_pair_equal(&a.value, &b.value));
}
int u16_math_op_list_pair_option_compare(struct u16_math_op_list_pair_option a, struct u16_math_op_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_math_op_list_pair_compare(&a.value, &b.value);
}
struct u16_math_op_list_pair_option_option u16_math_op_list_pair_option_option_clone(struct u16_math_op_list_pair_option_option x) {
    struct u16_math_op_list_pair_option_option copy = x;
    if (copy.some) copy.value = u16_math_op_list_pair_option_clone(copy.value);
    return copy;
}
bool u16_math_op_list_pair_option_option_equal(struct u16_math_op_list_pair_option_option a, struct u16_math_op_list_pair_option_option b) {
    return a.some == b.some && (!a.some || u16_math_op_list_pair_option_equal(a.value, b.value));
}
int u16_math_op_list_pair_option_option_compare(struct u16_math_op_list_pair_option_option a, struct u16_math_op_list_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_math_op_list_pair_option_compare(a.value, b.value);
}
#if EXACT_LAYOUT_DIAGNOSTICS
static struct slot_id_size_i32_i32_tuple_list core_layout_driver_as_layout_driver__inset_changes(void *self);
#endif
static struct slot_id_core_fault_slice_triple_option core_layout_driver_as_layout_driver__refused(void *self);
static struct pending_step core_layout_driver_as_layout_driver__retire(void *self);
static void core_layout_driver_as_layout_driver__set_text_source(void *self, const struct text_source *source);
static void core_layout_driver_as_layout_driver__settle(void *self);
static void core_layout_driver_as_layout_driver__begin(void *self);
static bool core_layout_driver_as_layout_driver__commit(void *self);
static struct u64_option core_layout_driver_as_layout_driver__rollback(void *self);
static bool core_layout_driver_as_layout_driver__mount(void *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind, const struct computed_style *style, struct slice text, struct constraints_option root_space, bool *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__unmount(void *self, struct slot_id id, bool *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__place_before(void *self, struct slot_id id, struct slot_id parent, struct slot_id_option before, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_style(void *self, struct slot_id id, const struct computed_style *style, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_and_retain_style(void *self, struct slot_id id, const struct computed_style *style, struct computed_style **out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_text(void *self, struct slot_id id, struct slice text, bool *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_markdown(void *self, struct slot_id id, bool enabled, bool *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_text_runs(void *self, struct slot_id id, struct owned_text_run_list_option runs, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_kind(void *self, struct slot_id id, enum layout_kind kind, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
static bool core_layout_driver_as_layout_driver__set_button_symbol(void *self, struct slot_id id, struct slice source, bool *out, struct core_fault *error);
#endif
static bool core_layout_driver_as_layout_driver__set_intrinsic_size(void *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
static bool core_layout_driver_as_layout_driver__set_native_baseline(void *self, struct slot_id id, struct f32_option baseline, struct core_fault *error);
#endif
static bool core_layout_driver_as_layout_driver__set_text_reservation(void *self, struct slot_id id, struct slice_option reservation, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_table_span(void *self, struct slot_id id, bool row, struct u32_option span, struct core_fault *error);
static struct slot_id_view_regions_map_option core_layout_driver_as_layout_driver__view_regions(void *self);
static void core_layout_driver_as_layout_driver__set_view_regions(void *self, struct slot_id id, struct view_report report);
static struct i32_x4_i32_option_x4_pair core_layout_driver_as_layout_driver__scroll_padding(void *self, struct slot_id id);
static bool core_layout_driver_as_layout_driver__set_root_font(void *self, struct body_font body, bool *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_insets(void *self, struct i32_x4 values, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_env(void *self, const struct env_layout_env *env, struct core_fault *error);
static void core_layout_driver_as_layout_driver__set_owner(void *self, struct slot_id id, struct owner_block_option owner, struct i32_i32_option_pair_option container);
static bool core_layout_driver_as_layout_driver__set_covered(void *self, struct slot_id id, bool covered, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__set_aside(void *self, struct slot_id page, bool aside, struct core_fault *error);
static void core_layout_driver_as_layout_driver__set_native_button_sizing(void *self, bool enabled);
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
static void core_layout_driver_as_layout_driver__remeasure_text(void *self);
#endif
static bool core_layout_driver_as_layout_driver__constrain_root(void *self, struct slot_id id, struct constraints space, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__flush(void *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *emit_context, struct driver_stats *out, struct core_fault *error);
static bool core_layout_driver_as_layout_driver__flush_sync(void *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *emit_context, struct driver_stats *out, struct core_fault *error);
static struct slice_option core_layout_driver_as_layout_driver__glyph_lines(void *self, struct slot_id id);
static struct slice_option core_layout_driver_as_layout_driver__glyph_lines_styled(void *self, struct slot_id id, uint8_t default_decorations);
static void core_layout_driver_as_layout_driver__set_env_revision(void *self, uint64_t rev);
static struct i32_option core_layout_driver_as_layout_driver__tight_text_width(void *self, struct slot_id id, int32_t max_width, int32_t precision);
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
static bool core_layout_driver_as_layout_driver__button_symbol_missing(void *self, struct slot_id id);
#endif

#if EXACT_LAYOUT_DIAGNOSTICS
static struct slot_id_size_i32_i32_tuple_list core_layout_driver_as_layout_driver__inset_changes(void *self) {
    return core_layout_driver_inset_changes(self);
}

#endif
static struct slot_id_core_fault_slice_triple_option core_layout_driver_as_layout_driver__refused(void *self) {
    return core_layout_driver_refused(self);
}

static struct pending_step core_layout_driver_as_layout_driver__retire(void *self) {
    (void)self;
    return (struct pending_step){};
}

static void core_layout_driver_as_layout_driver__set_text_source(void *self, const struct text_source *source) {
    core_layout_driver_set_text_source(self, source);
}

static void core_layout_driver_as_layout_driver__settle(void *self) {
    core_layout_driver_settle(self);
}

static void core_layout_driver_as_layout_driver__begin(void *self) {
    core_layout_driver_begin(self);
}

static bool core_layout_driver_as_layout_driver__commit(void *self) {
    return core_layout_driver_commit(self);
}

static struct u64_option core_layout_driver_as_layout_driver__rollback(void *self) {
    return core_layout_driver_rollback(self);
}

static bool core_layout_driver_as_layout_driver__mount(void *self, struct slot_id id, struct slot_id_option parent, enum layout_kind kind, const struct computed_style *style, struct slice text, struct constraints_option root_space, bool *out, struct core_fault *error) {
    return core_layout_driver_mount(self, id, parent, kind, style, text, root_space, out, error);
}

static bool core_layout_driver_as_layout_driver__unmount(void *self, struct slot_id id, bool *out, struct core_fault *error) {
    return core_layout_driver_unmount(self, id, out, error);
}

static bool core_layout_driver_as_layout_driver__place_before(void *self, struct slot_id id, struct slot_id parent, struct slot_id_option before, struct core_fault *error) {
    return core_layout_driver_place_before(self, id, parent, before, error);
}

static bool core_layout_driver_as_layout_driver__set_style(void *self, struct slot_id id, const struct computed_style *style, struct core_fault *error) {
    return core_layout_driver_set_style(self, id, style, error);
}

static bool core_layout_driver_as_layout_driver__set_and_retain_style(void *self, struct slot_id id, const struct computed_style *style, struct computed_style **out, struct core_fault *error) {
    return core_layout_driver_set_and_retain_style(self, id, style, out, error);
}

static bool core_layout_driver_as_layout_driver__set_text(void *self, struct slot_id id, struct slice text, bool *out, struct core_fault *error) {
    return core_layout_driver_set_text(self, id, text, out, error);
}

static bool core_layout_driver_as_layout_driver__set_markdown(void *self, struct slot_id id, bool enabled, bool *out, struct core_fault *error) {
    return core_layout_driver_set_markdown(self, id, enabled, out, error);
}

static bool core_layout_driver_as_layout_driver__set_text_runs(void *self, struct slot_id id, struct owned_text_run_list_option runs, struct core_fault *error) {
    return core_layout_driver_set_text_runs(self, id, runs, error);
}

static bool core_layout_driver_as_layout_driver__set_kind(void *self, struct slot_id id, enum layout_kind kind, struct core_fault *error) {
    return core_layout_driver_set_kind(self, id, kind, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
static bool core_layout_driver_as_layout_driver__set_button_symbol(void *self, struct slot_id id, struct slice source, bool *out, struct core_fault *error) {
    return core_layout_driver_set_button_symbol(self, id, source, out, error);
}

#endif
static bool core_layout_driver_as_layout_driver__set_intrinsic_size(void *self, struct slot_id id, struct f32_f32_pair_option size, struct core_fault *error) {
    return core_layout_driver_set_intrinsic_size(self, id, size, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
static bool core_layout_driver_as_layout_driver__set_native_baseline(void *self, struct slot_id id, struct f32_option baseline, struct core_fault *error) {
    return core_layout_driver_set_native_baseline(self, id, baseline, error);
}

#endif
static bool core_layout_driver_as_layout_driver__set_text_reservation(void *self, struct slot_id id, struct slice_option reservation, struct core_fault *error) {
    return core_layout_driver_set_text_reservation(self, id, reservation, error);
}

static bool core_layout_driver_as_layout_driver__set_table_span(void *self, struct slot_id id, bool row, struct u32_option span, struct core_fault *error) {
    return core_layout_driver_set_table_span(self, id, row, span, error);
}

static struct slot_id_view_regions_map_option core_layout_driver_as_layout_driver__view_regions(void *self) {
    return core_layout_driver_view_regions(self);
}

static void core_layout_driver_as_layout_driver__set_view_regions(void *self, struct slot_id id, struct view_report report) {
    core_layout_driver_set_view_regions(self, id, report);
}

static struct i32_x4_i32_option_x4_pair core_layout_driver_as_layout_driver__scroll_padding(void *self, struct slot_id id) {
    return core_layout_driver_scroll_padding(self, id);
}

static bool core_layout_driver_as_layout_driver__set_root_font(void *self, struct body_font body, bool *out, struct core_fault *error) {
    return core_layout_driver_set_root_font(self, body, out, error);
}

static bool core_layout_driver_as_layout_driver__set_insets(void *self, struct i32_x4 values, struct core_fault *error) {
    return core_layout_driver_set_insets(self, values, error);
}

static bool core_layout_driver_as_layout_driver__set_env(void *self, const struct env_layout_env *env, struct core_fault *error) {
    return core_layout_driver_set_env(self, env, error);
}

static void core_layout_driver_as_layout_driver__set_owner(void *self, struct slot_id id, struct owner_block_option owner, struct i32_i32_option_pair_option container) {
    core_layout_driver_set_owner(self, id, owner, container);
}

static bool core_layout_driver_as_layout_driver__set_covered(void *self, struct slot_id id, bool covered, struct core_fault *error) {
    return core_layout_driver_set_covered(self, id, covered, error);
}

static bool core_layout_driver_as_layout_driver__set_aside(void *self, struct slot_id page, bool aside, struct core_fault *error) {
    return core_layout_driver_set_aside(self, page, aside, error);
}

static void core_layout_driver_as_layout_driver__set_native_button_sizing(void *self, bool enabled) {
    core_layout_driver_set_native_button_sizing(self, enabled);
}

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
static void core_layout_driver_as_layout_driver__remeasure_text(void *self) {
    core_layout_driver_remeasure_text(self);
}

#endif
static bool core_layout_driver_as_layout_driver__constrain_root(void *self, struct slot_id id, struct constraints space, struct core_fault *error) {
    return core_layout_driver_constrain_root(self, id, space, error);
}

static bool core_layout_driver_as_layout_driver__flush(void *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *emit_context, struct driver_stats *out, struct core_fault *error) {
    return core_layout_driver_flush(self, text, emit, emit_context, out, error);
}

static bool core_layout_driver_as_layout_driver__flush_sync(void *self, const struct text_source *text, bool (*emit)(void *context, struct layout_delta, struct core_fault *error), void *emit_context, struct driver_stats *out, struct core_fault *error) {
    return core_layout_driver_flush_sync(self, text, emit, emit_context, out, error);
}

static struct slice_option core_layout_driver_as_layout_driver__glyph_lines(void *self, struct slot_id id) {
    return core_layout_driver_glyph_lines(self, id);
}

static struct slice_option core_layout_driver_as_layout_driver__glyph_lines_styled(void *self, struct slot_id id, uint8_t default_decorations) {
    return core_layout_driver_glyph_lines_styled(self, id, default_decorations);
}

static void core_layout_driver_as_layout_driver__set_env_revision(void *self, uint64_t rev) {
    core_layout_driver_set_env_revision(self, rev);
}

static struct i32_option core_layout_driver_as_layout_driver__tight_text_width(void *self, struct slot_id id, int32_t max_width, int32_t precision) {
    return core_layout_driver_tight_text_width(self, id, max_width, precision);
}

#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
static bool core_layout_driver_as_layout_driver__button_symbol_missing(void *self, struct slot_id id) {
    return core_layout_driver_button_symbol_missing(self, id);
}

#endif
struct layout_driver core_layout_driver_as_layout_driver(const struct core_layout_driver *self) {
    return (struct layout_driver){
        .self = (void *)self,
        .kind = ANY_CORE_LAYOUT_DRIVER,
#if EXACT_LAYOUT_DIAGNOSTICS
        .inset_changes = core_layout_driver_as_layout_driver__inset_changes,
#endif
        .refused = core_layout_driver_as_layout_driver__refused,
        .retire = core_layout_driver_as_layout_driver__retire,
        .set_text_source = core_layout_driver_as_layout_driver__set_text_source,
        .settle = core_layout_driver_as_layout_driver__settle,
        .begin = core_layout_driver_as_layout_driver__begin,
        .commit = core_layout_driver_as_layout_driver__commit,
        .rollback = core_layout_driver_as_layout_driver__rollback,
        .mount = core_layout_driver_as_layout_driver__mount,
        .unmount = core_layout_driver_as_layout_driver__unmount,
        .place_before = core_layout_driver_as_layout_driver__place_before,
        .set_style = core_layout_driver_as_layout_driver__set_style,
        .set_and_retain_style = core_layout_driver_as_layout_driver__set_and_retain_style,
        .set_text = core_layout_driver_as_layout_driver__set_text,
        .set_markdown = core_layout_driver_as_layout_driver__set_markdown,
        .set_text_runs = core_layout_driver_as_layout_driver__set_text_runs,
        .set_kind = core_layout_driver_as_layout_driver__set_kind,
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
        .set_button_symbol = core_layout_driver_as_layout_driver__set_button_symbol,
#endif
        .set_intrinsic_size = core_layout_driver_as_layout_driver__set_intrinsic_size,
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
        .set_native_baseline = core_layout_driver_as_layout_driver__set_native_baseline,
#endif
        .set_text_reservation = core_layout_driver_as_layout_driver__set_text_reservation,
        .set_table_span = core_layout_driver_as_layout_driver__set_table_span,
        .view_regions = core_layout_driver_as_layout_driver__view_regions,
        .set_view_regions = core_layout_driver_as_layout_driver__set_view_regions,
        .scroll_padding = core_layout_driver_as_layout_driver__scroll_padding,
        .set_root_font = core_layout_driver_as_layout_driver__set_root_font,
        .set_insets = core_layout_driver_as_layout_driver__set_insets,
        .set_env = core_layout_driver_as_layout_driver__set_env,
        .set_owner = core_layout_driver_as_layout_driver__set_owner,
        .set_covered = core_layout_driver_as_layout_driver__set_covered,
        .set_aside = core_layout_driver_as_layout_driver__set_aside,
        .set_native_button_sizing = core_layout_driver_as_layout_driver__set_native_button_sizing,
#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
        .remeasure_text = core_layout_driver_as_layout_driver__remeasure_text,
#endif
        .constrain_root = core_layout_driver_as_layout_driver__constrain_root,
        .flush = core_layout_driver_as_layout_driver__flush,
        .flush_sync = core_layout_driver_as_layout_driver__flush_sync,
        .glyph_lines = core_layout_driver_as_layout_driver__glyph_lines,
        .glyph_lines_styled = core_layout_driver_as_layout_driver__glyph_lines_styled,
        .set_env_revision = core_layout_driver_as_layout_driver__set_env_revision,
        .tight_text_width = core_layout_driver_as_layout_driver__tight_text_width,
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
        .button_symbol_missing = core_layout_driver_as_layout_driver__button_symbol_missing,
#endif
    };
}

static void button_flex_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool button_flex_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool button_flex_as_solver_frame__prepare_for_pool(void *self);
static bool button_flex_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option button_flex_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool button_flex_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option button_flex_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step button_flex_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void button_flex_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    (void)self;
    (void)arg1;
}

static bool button_flex_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    (void)self;
    (void)arg1;
    return false;
}

static bool button_flex_as_solver_frame__prepare_for_pool(void *self) {
    (void)self;
    return false;
}

static bool button_flex_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    (void)self;
    (void)node;
    (void)kind;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_flex_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static bool button_flex_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    (void)self;
    return false;
}

static struct frame_answer_layout_refusal_result_option button_flex_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)cold;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static struct frame_step button_flex_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return button_flex_step(self, ctx, budget);
}

struct solver_frame button_flex_as_solver_frame(const struct button_flex *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = button_flex_as_solver_frame__finished_children,
        .resume = button_flex_as_solver_frame__resume,
        .prepare_for_pool = button_flex_as_solver_frame__prepare_for_pool,
        .recycle = button_flex_as_solver_frame__recycle,
        .try_answer_inline = button_flex_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = button_flex_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = button_flex_as_solver_frame__try_answer_cold_inline,
        .step = button_flex_as_solver_frame__step,
    };
}

#if EXACT_BUTTON_METRICS
static bool button_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error);
static bool button_leaf_as_measure_leaf__text_can_overflow(void *self);
static bool button_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
static int32_t button_leaf_as_measure_leaf__first_line(void *self);
static bool button_leaf_as_measure_leaf__natural_block_is_final(void *self);
static bool button_leaf_as_measure_leaf__baseline_stays_in_box(void *self);
static struct layout_unit_option button_leaf_as_measure_leaf__width_invariant_from(void *self);
static void button_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1);
static bool button_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);

static bool button_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    (void)self;
    (void)arg1;
    (void)error;
    *out = (struct layout_unit_x3_option){};
    return true;
}

static bool button_leaf_as_measure_leaf__text_can_overflow(void *self) {
    (void)self;
    return false;
}

static bool button_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    (void)self;
    (void)error;
    *out = (struct layout_unit_x3_option){};
    return true;
}

static int32_t button_leaf_as_measure_leaf__first_line(void *self) {
    return button_leaf_first_line(self);
}

static bool button_leaf_as_measure_leaf__natural_block_is_final(void *self) {
    return button_leaf_natural_block_is_final(self);
}

static bool button_leaf_as_measure_leaf__baseline_stays_in_box(void *self) {
    (void)self;
    return true;
}

static struct layout_unit_option button_leaf_as_measure_leaf__width_invariant_from(void *self) {
    (void)self;
    return (struct layout_unit_option){};
}

static void button_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1) {
    (void)self;
    (void)arg1;
}

static bool button_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error) {
    return button_leaf_measure(self, known, out, error);
}

struct measure_leaf button_leaf_as_measure_leaf(const struct button_leaf *self) {
    return (struct measure_leaf){
        .self = (void *)self,
        .text_offer = button_leaf_as_measure_leaf__text_offer,
        .text_can_overflow = button_leaf_as_measure_leaf__text_can_overflow,
        .unwrapped_text = button_leaf_as_measure_leaf__unwrapped_text,
        .first_line = button_leaf_as_measure_leaf__first_line,
        .natural_block_is_final = button_leaf_as_measure_leaf__natural_block_is_final,
        .baseline_stays_in_box = button_leaf_as_measure_leaf__baseline_stays_in_box,
        .width_invariant_from = button_leaf_as_measure_leaf__width_invariant_from,
        .reused_at = button_leaf_as_measure_leaf__reused_at,
        .measure = button_leaf_as_measure_leaf__measure,
    };
}

#endif

static bool core_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error);
static bool core_leaf_as_measure_leaf__text_can_overflow(void *self);
static bool core_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
static int32_t core_leaf_as_measure_leaf__first_line(void *self);
static bool core_leaf_as_measure_leaf__natural_block_is_final(void *self);
static bool core_leaf_as_measure_leaf__baseline_stays_in_box(void *self);
static struct layout_unit_option core_leaf_as_measure_leaf__width_invariant_from(void *self);
static void core_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1);
static bool core_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);

static bool core_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    return core_leaf_text_offer(self, arg1, out, error);
}

static bool core_leaf_as_measure_leaf__text_can_overflow(void *self) {
    return core_leaf_text_can_overflow(self);
}

static bool core_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    return core_leaf_unwrapped_text(self, out, error);
}

static int32_t core_leaf_as_measure_leaf__first_line(void *self) {
    return core_leaf_first_line(self);
}

static bool core_leaf_as_measure_leaf__natural_block_is_final(void *self) {
    return core_leaf_natural_block_is_final(self);
}

static bool core_leaf_as_measure_leaf__baseline_stays_in_box(void *self) {
    return core_leaf_baseline_stays_in_box(self);
}

static struct layout_unit_option core_leaf_as_measure_leaf__width_invariant_from(void *self) {
    return core_leaf_width_invariant_from(self);
}

static void core_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1) {
    core_leaf_reused_at(self, arg1);
}

static bool core_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error) {
    return core_leaf_measure(self, known, out, error);
}

struct measure_leaf core_leaf_as_measure_leaf(const struct core_leaf *self) {
    return (struct measure_leaf){
        .self = (void *)self,
        .text_offer = core_leaf_as_measure_leaf__text_offer,
        .text_can_overflow = core_leaf_as_measure_leaf__text_can_overflow,
        .unwrapped_text = core_leaf_as_measure_leaf__unwrapped_text,
        .first_line = core_leaf_as_measure_leaf__first_line,
        .natural_block_is_final = core_leaf_as_measure_leaf__natural_block_is_final,
        .baseline_stays_in_box = core_leaf_as_measure_leaf__baseline_stays_in_box,
        .width_invariant_from = core_leaf_as_measure_leaf__width_invariant_from,
        .reused_at = core_leaf_as_measure_leaf__reused_at,
        .measure = core_leaf_as_measure_leaf__measure,
    };
}

static bool fitting_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error);
static bool fitting_leaf_as_measure_leaf__text_can_overflow(void *self);
static bool fitting_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
static int32_t fitting_leaf_as_measure_leaf__first_line(void *self);
static bool fitting_leaf_as_measure_leaf__natural_block_is_final(void *self);
static bool fitting_leaf_as_measure_leaf__baseline_stays_in_box(void *self);
static struct layout_unit_option fitting_leaf_as_measure_leaf__width_invariant_from(void *self);
static void fitting_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1);
static bool fitting_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);

static bool fitting_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    (void)self;
    (void)arg1;
    (void)error;
    *out = (struct layout_unit_x3_option){};
    return true;
}

static bool fitting_leaf_as_measure_leaf__text_can_overflow(void *self) {
    return fitting_leaf_text_can_overflow(self);
}

static bool fitting_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    (void)self;
    (void)error;
    *out = (struct layout_unit_x3_option){};
    return true;
}

static int32_t fitting_leaf_as_measure_leaf__first_line(void *self) {
    return fitting_leaf_first_line(self);
}

static bool fitting_leaf_as_measure_leaf__natural_block_is_final(void *self) {
    return fitting_leaf_natural_block_is_final(self);
}

static bool fitting_leaf_as_measure_leaf__baseline_stays_in_box(void *self) {
    return fitting_leaf_baseline_stays_in_box(self);
}

static struct layout_unit_option fitting_leaf_as_measure_leaf__width_invariant_from(void *self) {
    (void)self;
    return (struct layout_unit_option){};
}

static void fitting_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1) {
    (void)self;
    (void)arg1;
}

static bool fitting_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error) {
    return fitting_leaf_measure(self, known, out, error);
}

struct measure_leaf fitting_leaf_as_measure_leaf(const struct fitting_leaf *self) {
    return (struct measure_leaf){
        .self = (void *)self,
        .text_offer = fitting_leaf_as_measure_leaf__text_offer,
        .text_can_overflow = fitting_leaf_as_measure_leaf__text_can_overflow,
        .unwrapped_text = fitting_leaf_as_measure_leaf__unwrapped_text,
        .first_line = fitting_leaf_as_measure_leaf__first_line,
        .natural_block_is_final = fitting_leaf_as_measure_leaf__natural_block_is_final,
        .baseline_stays_in_box = fitting_leaf_as_measure_leaf__baseline_stays_in_box,
        .width_invariant_from = fitting_leaf_as_measure_leaf__width_invariant_from,
        .reused_at = fitting_leaf_as_measure_leaf__reused_at,
        .measure = fitting_leaf_as_measure_leaf__measure,
    };
}

static bool typographic_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error);
static bool typographic_leaf_as_measure_leaf__text_can_overflow(void *self);
static bool typographic_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error);
static int32_t typographic_leaf_as_measure_leaf__first_line(void *self);
static bool typographic_leaf_as_measure_leaf__natural_block_is_final(void *self);
static bool typographic_leaf_as_measure_leaf__baseline_stays_in_box(void *self);
static struct layout_unit_option typographic_leaf_as_measure_leaf__width_invariant_from(void *self);
static void typographic_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1);
static bool typographic_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error);

static bool typographic_leaf_as_measure_leaf__text_offer(void *self, struct layout_unit_option arg1, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    (void)self;
    (void)arg1;
    (void)error;
    *out = (struct layout_unit_x3_option){};
    return true;
}

static bool typographic_leaf_as_measure_leaf__text_can_overflow(void *self) {
    return typographic_leaf_text_can_overflow(self);
}

static bool typographic_leaf_as_measure_leaf__unwrapped_text(void *self, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    return typographic_leaf_unwrapped_text(self, out, error);
}

static int32_t typographic_leaf_as_measure_leaf__first_line(void *self) {
    return typographic_leaf_first_line(self);
}

static bool typographic_leaf_as_measure_leaf__natural_block_is_final(void *self) {
    return typographic_leaf_natural_block_is_final(self);
}

static bool typographic_leaf_as_measure_leaf__baseline_stays_in_box(void *self) {
    return typographic_leaf_baseline_stays_in_box(self);
}

static struct layout_unit_option typographic_leaf_as_measure_leaf__width_invariant_from(void *self) {
    return typographic_leaf_width_invariant_from(self);
}

static void typographic_leaf_as_measure_leaf__reused_at(void *self, struct layout_unit arg1) {
    typographic_leaf_reused_at(self, arg1);
}

static bool typographic_leaf_as_measure_leaf__measure(void *self, struct layout_unit_option_x2 known, struct leaf_metrics *out, enum leaf_failure *error) {
    return typographic_leaf_measure(self, known, out, error);
}

struct measure_leaf typographic_leaf_as_measure_leaf(const struct typographic_leaf *self) {
    return (struct measure_leaf){
        .self = (void *)self,
        .text_offer = typographic_leaf_as_measure_leaf__text_offer,
        .text_can_overflow = typographic_leaf_as_measure_leaf__text_can_overflow,
        .unwrapped_text = typographic_leaf_as_measure_leaf__unwrapped_text,
        .first_line = typographic_leaf_as_measure_leaf__first_line,
        .natural_block_is_final = typographic_leaf_as_measure_leaf__natural_block_is_final,
        .baseline_stays_in_box = typographic_leaf_as_measure_leaf__baseline_stays_in_box,
        .width_invariant_from = typographic_leaf_as_measure_leaf__width_invariant_from,
        .reused_at = typographic_leaf_as_measure_leaf__reused_at,
        .measure = typographic_leaf_as_measure_leaf__measure,
    };
}
